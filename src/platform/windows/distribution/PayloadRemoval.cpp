// CONTRACT owner=platform layer=platform
// invariant: only digest-bound files in a locked, reparse-free version tree may be deleted
// forbidden: recursive deletion, delete-by-unverified-path, unknown files or unchecked late references
// lifecycle: ancestor/directory locks precede file locks and gate; delete known handles then empty directories
// tests: managed_install_tests, version_gc_tests
// spec: docs/adr/0078-verified-version-garbage-collection.md
#include "Native.h"
#include "VerifiedRemoval.h"
#include <set>
namespace banapig::distribution {
RemovalResult removeVerifiedPayload(const fs::path& directory,const std::string& version,const std::string& digest,
                                    const std::function<RemovalDecision()>& gate,const std::function<bool()>& cancelled) {
    const auto stopped=[&] {return cancelled&&cancelled();};
    try {
        if(stopped())return {fail("Version collection cancelled"),false};
        const auto dir=fs::absolute(directory).lexically_normal();
        if(dir.filename().string()!=version||dir.parent_path().filename()!=L"versions")return {{},false};
        if(!verify(dir,version,digest))return {{},false};
        std::vector<Entry> entries;if(!payloadEntries(dir,version,entries))return {{},false};
        std::set<std::string> names{""};for(const auto& entry:entries)for(auto parent=fs::path(entry.path).parent_path();!parent.empty();parent=parent.parent_path())names.insert(parent.generic_string());
        if(names.size()>1024)return {{},false};
        auto identities=entries;identities.push_back({"payload.manifest",digest,fs::file_size(dir/L"payload.manifest")});
        VerifiedRemoval batch;const auto prepared=batch.prepare(dir,identities,cancelled);
        if(!prepared)return stopped()?RemovalResult{fail("Version collection cancelled"),false}:RemovalResult{{},false};
        if(stopped())return {fail("Version collection cancelled"),false};
        const auto decision=gate();if(!decision.result)return {decision.result,false};if(!decision.allowed)return {{},false};
        if(!payloadTree(dir,entries,true))return {{},false};
        const auto removed=batch.erase(true,cancelled);return {removed,removed.ok};
    }catch(...){return {fail("Version removal deferred"),false};}
}
}

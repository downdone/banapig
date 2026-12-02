// CONTRACT owner=platform layer=platform
// invariant: only digest-bound files in a locked, reparse-free version tree may be deleted
// forbidden: recursive deletion, delete-by-unverified-path, unknown files or unchecked late references
// lifecycle: ancestor/directory locks precede file locks and gate; delete known handles then empty directories
// tests: managed_install_tests, version_gc_tests
// spec: docs/adr/0078-verified-version-garbage-collection.md
#include "Native.h"
#include <algorithm>
#include <memory>
#include <set>
namespace banapig::distribution {
namespace {
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    ~Handle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    explicit Handle(HANDLE handle):value(handle){}
};
using Held=std::unique_ptr<Handle>;
Held openObject(const fs::path& path,bool directory,bool deleting) {
    const DWORD access=directory?FILE_READ_ATTRIBUTES:GENERIC_READ;
    const DWORD share=directory?(FILE_SHARE_READ|FILE_SHARE_WRITE):FILE_SHARE_READ;
    auto held=std::make_unique<Handle>(CreateFileW(path.c_str(),access|(deleting?DELETE:0),share,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
    if(held->value==INVALID_HANDLE_VALUE)return {};
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(held->value,&info)||(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||
       bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=directory||(!directory&&info.nNumberOfLinks!=1))return {};
    return held;
}
bool dispose(const Held& held){FILE_DISPOSITION_INFO disposition{TRUE};return SetFileInformationByHandle(held->value,FileDispositionInfo,&disposition,sizeof(disposition));}
}
RemovalResult removeVerifiedPayload(const fs::path& directory,const std::string& version,const std::string& digest,
                                    const std::function<RemovalDecision()>& gate,const std::function<bool()>& cancelled) {
    const auto stopped=[&] {return cancelled&&cancelled();};
    try {
        if(stopped())return {fail("Version collection cancelled"),false};
        auto dir=fs::absolute(directory).lexically_normal();
        if(dir.filename().string()!=version||dir.parent_path().filename()!=L"versions")return {{},false};
        if(!verify(dir,version,digest))return {{},false};
        std::vector<Entry> entries;if(!payloadEntries(dir,version,entries))return {{},false};
        // Deny rename of each ancestor so subsequent child opens stay under this same installation.
        std::vector<Held> ancestors;auto current=dir.root_path();
        auto held=openObject(current,true,false);if(!held)return {{},false};ancestors.push_back(std::move(held));
        for(const auto& part:dir.parent_path().relative_path()) {
            current/=part;auto next=openObject(current,true,false);if(!next)return {{},false};ancestors.push_back(std::move(next));
        }
        std::set<std::string> directoryNames{""};
        for(const auto& entry:entries)for(auto parent=fs::path(entry.path).parent_path();!parent.empty();parent=parent.parent_path())directoryNames.insert(parent.generic_string());
        if(directoryNames.size()>1024)return {{},false};
        std::vector<std::string> names(directoryNames.begin(),directoryNames.end());
        std::sort(names.begin(),names.end(),[](const auto& a,const auto& b){return a.size()<b.size();});
        std::vector<Held> directories;
        for(const auto& name:names){auto object=openObject(name.empty()?dir:dir/name,true,true);if(!object)return {{},false};directories.push_back(std::move(object));}
        entries.push_back({"payload.manifest",digest,fs::file_size(dir/L"payload.manifest")});
        std::vector<Held> files;
        for(const auto& entry:entries) {
            if(stopped())return {fail("Version collection cancelled"),false};
            auto object=openObject(dir/entry.path,false,true);if(!object)return {{},false};
            LARGE_INTEGER size{};
            if(!GetFileSizeEx(object->value,&size)||uint64_t(size.QuadPart)!=entry.size||sha256Handle(object->value,cancelled)!=entry.sha)return {{},false};
            files.push_back(std::move(object));
        }
        if(stopped())return {fail("Version collection cancelled"),false};
        auto decision=gate();if(!decision.result)return {decision.result,false};if(!decision.allowed)return {{},false};
        // A late unknown file/directory is never added to the deletion set.
        entries.pop_back();if(!payloadTree(dir,entries,true))return {{},false};
        for(const auto& file:files){if(stopped())return {fail("Version collection cancelled"),false};if(!dispose(file))return {fail("Version removal deferred"),false};}
        files.clear();
        for(auto it=directories.rbegin();it!=directories.rend();++it){if(!dispose(*it))return {fail("Version directory removal deferred"),false};it->reset();}
        return {{},true};
    } catch (...) {return {fail("Version removal deferred"),false};}
}
}

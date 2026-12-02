// CONTRACT owner=platform layer=platform
// invariant: only confirmed older payloads without state/process/service references are eligible
// forbidden: infer missing confirmation, erase failed/unknown versions, recursive deletion or ignore query failure
// lifecycle: no-wait mutation lock; validated ledger and two reference observations; cancellation before mutation
// tests: version_gc_tests
// spec: docs/adr/0078-verified-version-garbage-collection.md
#include "Native.h"
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <cwchar>
namespace banapig::distribution {
namespace {
using Ledger=std::map<std::string,std::string>;
Outcome readLedger(const fs::path& root,Ledger& ledger) {
    ledger.clear();const auto file=root/L"config/confirmed-versions.ini";
    if(!safeTree(file))return fail("Unsafe confirmation ledger");
    if(!fs::exists(file))return {};
    if(!fs::is_regular_file(file)||fs::file_size(file)>32768)return fail("Invalid confirmation ledger");
    std::ifstream input(file,std::ios::binary);std::string line;
    if(!std::getline(input,line)||line!="BANAPIG-CONFIRMED-1")return fail("Unsupported confirmation ledger");
    while(std::getline(input,line)) {
        const auto split=line.find('\t');if(split==std::string::npos)return fail("Invalid confirmation entry");
        auto version=line.substr(0,split),digest=line.substr(split+1);
        if(!validVersion(version)||!std::regex_match(digest,std::regex("[0-9a-f]{64}"))||!ledger.emplace(version,digest).second||ledger.size()>256)return fail("Invalid confirmation entry");
    }
    return input.bad()?fail("Cannot read confirmation ledger"):Outcome{};
}
Outcome saveLedger(const fs::path& root,const Ledger& ledger) {
    if(ledger.size()>256)return fail("Confirmation history limit reached");
    std::string bytes="BANAPIG-CONFIRMED-1\n";
    for(const auto& [version,digest]:ledger)bytes+=version+'\t'+digest+'\n';
    auto saved=writeMetadata(root,"confirmed-versions.ini",bytes);if(!saved)return saved;
    Ledger actual;auto read=readLedger(root,actual);
    return read&&actual==ledger?Outcome{}:fail("Confirmation ledger readback failed");
}
std::wstring normalized(fs::path path) {
    auto value=path.wstring();
    if(value.starts_with(L"\\\\?\\"))value.erase(0,4);
    else if(value.starts_with(L"\\??\\"))value.erase(0,4);
    auto absolute=fs::absolute(fs::path(value)).lexically_normal();absolute.make_preferred();return absolute.wstring();
}
Outcome protectReferences(const fs::path& root,const VersionReferences& references,std::set<std::string>& protectedVersions) {
    if(!references.result)return references.result;
    auto prefix=normalized(root/L"versions");prefix+=L'\\';
    for(const auto& image:references.images) {
        if(!image.is_absolute())return fail("Incomplete version reference path");
        auto path=normalized(image);
        if(path.size()<=prefix.size()||CompareStringOrdinal(path.c_str(),int(prefix.size()),prefix.c_str(),int(prefix.size()),TRUE)!=CSTR_EQUAL)continue;
        const auto relative=path.substr(prefix.size());const auto end=relative.find(L'\\');
        if(end==std::wstring::npos)return fail("Ambiguous version reference");
        const auto name=fs::path(relative.substr(0,end)).string();
        if(!validVersion(name))return fail("Ambiguous version reference");
        protectedVersions.insert(name);
    }
    return {};
}
}
Outcome collectVersions(const fs::path& root,const ReferenceQuery& query,const std::function<bool()>& cancelled,std::vector<std::string>* removed) {
    const auto stopped=[&]{return cancelled&&cancelled();};
    if(removed)removed->clear();
    try {
        if(stopped())return fail("Version collection cancelled");
        Lock lock(root,L"Update",0);
        if(root.empty()||!root.is_absolute()||root==root.root_path()||!safeTree(root/L"versions")||!safeTree(root/L"config"))return fail("Unsafe collection root");
        State state;auto observed=readState(root,state);if(!observed)return observed;
        if(state.active.empty()||!state.trial.empty())return {};
        Ledger ledger;auto read=readLedger(root,ledger);if(!read)return read;
        bool ledgerChanged=false;
        for(auto it=ledger.begin();it!=ledger.end();) {
            if(it->first!=state.active&&it->first!=state.previous&&it->first!=state.pending&&it->first!=state.trial&&!fs::exists(root/L"versions"/it->first)){it=ledger.erase(it);ledgerChanged=true;}
            else ++it;
        }
        const auto active=root/L"versions"/state.active;const auto activeDigest=sha256(active/L"payload.manifest");
        if(activeDigest.size()!=64||!verify(active,state.active,activeDigest))return fail("Active payload cannot be confirmed for collection");
        if(stopped())return fail("Version collection cancelled");
        const auto existing=ledger.find(state.active);
        if(existing!=ledger.end()&&existing->second!=activeDigest)return fail("Confirmed active payload changed");
        if(existing==ledger.end()) {
            if(ledger.size()>=256)return fail("Confirmation history limit reached");
            ledger.emplace(state.active,activeDigest);ledgerChanged=true;
        }
        if(ledgerChanged){auto saved=saveLedger(root,ledger);if(!saved)return saved;}
        std::set<std::string> protectedVersions;
        for(const auto& version:{state.active,state.previous,state.pending,state.trial})if(!version.empty())protectedVersions.insert(version);
        const auto observe=[&]{return query?query():versionReferences();};
        auto references=observe();auto complete=protectReferences(root,references,protectedVersions);if(!complete)return complete;
        if(state.previous.empty())return {};
        auto next=ledger;bool changed=false;
        for(const auto& [version,digest]:ledger) {
            if(stopped())return fail("Version collection cancelled");
            if(protectedVersions.contains(version)||!versionLess(version,state.previous))continue;
            const auto directory=root/L"versions"/version;
            if(!fs::exists(directory))continue;
            auto gate=[&]() -> RemovalDecision {
                std::set<std::string> current=protectedVersions;
                auto snapshot=observe();auto result=protectReferences(root,snapshot,current);
                return {result,result.ok&&!current.contains(version)&&!stopped()};
            };
            auto result=removeVerifiedPayload(directory,version,digest,gate,cancelled);
            if(!result.result)return result.result;
            if(stopped())return fail("Version collection cancelled");
            if(result.removed){next.erase(version);changed=true;if(removed)removed->push_back(version);}
        }
        if(changed){auto saved=saveLedger(root,next);if(!saved)return saved;}
        return {};
    } catch (...) {return fail("Version collection deferred; existing payloads preserved");}
}
}

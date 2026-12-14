// CONTRACT owner=platform layer=platform
// invariant: prepared files bind identity and bytes under ancestor locks; unknown files are never opened for deletion
// forbidden: path-based removal or releasing locks before the final deletion decision
// lifecycle: RAII batch; partial deletion is reported so the owning intent remains durable
// tests: managed_install_tests, version_gc_tests, application_data_cleanup_tests
// spec: docs/adr/0087-owned-application-data-removal.md
#include "VerifiedRemoval.h"
#include "Native.h"
#include <algorithm>
#include <set>
namespace banapig::distribution {
namespace {
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE handle):value(handle){}
    ~Handle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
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
       bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=directory||
       (!directory&&(info.nNumberOfLinks!=1||(info.dwFileAttributes&FILE_ATTRIBUTE_READONLY))))return {};
    return held;
}
bool dispose(const Held& held){FILE_DISPOSITION_INFO disposition{TRUE};return SetFileInformationByHandle(held->value,FileDispositionInfo,&disposition,sizeof(disposition));}
}
struct VerifiedRemoval::Impl {
    std::vector<Held> ancestors,directories,files;
    bool ready=false,changed=false;
};
VerifiedRemoval::VerifiedRemoval():impl_(std::make_unique<Impl>()){}
VerifiedRemoval::~VerifiedRemoval()=default;
bool VerifiedRemoval::changed()const{return impl_->changed;}
Outcome VerifiedRemoval::prepare(const fs::path& directory,const std::vector<Entry>& entries,const std::function<bool()>& cancelled) {
    try {
        impl_=std::make_unique<Impl>();
        if(entries.empty()||entries.size()>20000)return fail("Invalid removal batch");
        const auto dir=fs::absolute(directory).lexically_normal();
        std::set<std::string> directoryNames{""},fileNames;uint64_t total=0;
        for(const auto& entry:entries) {
            if(!safePath(entry.path)||entry.sha.size()!=64||!fileNames.insert(entry.path).second||entry.size>uint64_t(2)*1024*1024*1024)return fail("Invalid removal identity");
            for(auto c:entry.sha)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return fail("Invalid removal digest");
            total+=entry.size;if(total>uint64_t(8)*1024*1024*1024)return fail("Removal batch exceeds limit");
            for(auto parent=fs::path(entry.path).parent_path();!parent.empty();parent=parent.parent_path())directoryNames.insert(parent.generic_string());
        }
        if(directoryNames.size()>20000)return fail("Too many removal directories");
        auto current=dir.root_path();auto root=openObject(current,true,false);if(!root)return fail("Cannot lock removal ancestors");impl_->ancestors.push_back(std::move(root));
        for(const auto& part:dir.parent_path().relative_path()) {
            current/=part;auto held=openObject(current,true,false);if(!held)return fail("Cannot lock removal ancestors");impl_->ancestors.push_back(std::move(held));
        }
        std::vector<std::string> names(directoryNames.begin(),directoryNames.end());
        std::sort(names.begin(),names.end(),[](const auto& a,const auto& b){return a.size()<b.size();});
        for(const auto& name:names) {
            auto held=openObject(name.empty()?dir:dir/name,true,true);if(!held)return fail("Cannot lock removal directories");impl_->directories.push_back(std::move(held));
        }
        for(const auto& entry:entries) {
            if(cancelled&&cancelled())return fail("Removal cancelled");
            auto held=openObject(dir/entry.path,false,true);if(!held)return fail("File is linked, read-only or in use");
            LARGE_INTEGER size{};
            if(!GetFileSizeEx(held->value,&size)||uint64_t(size.QuadPart)!=entry.size||sha256Handle(held->value,cancelled)!=entry.sha)return fail("File changed during removal preparation");
            impl_->files.push_back(std::move(held));
        }
        impl_->ready=true;return {};
    }catch(...){return fail("Cannot prepare verified removal");}
}
Outcome VerifiedRemoval::erase(bool strict,const std::function<bool()>& cancelled) {
    if(!impl_->ready)return fail("Removal batch is not prepared");
    impl_->ready=false;
    // A mapped image can briefly outlive its process. Share one retry budget
    // across the batch and keep the verified handles locked throughout.
    unsigned retries=0;
    for(const auto& file:impl_->files) {
        if(cancelled&&cancelled())return fail("Removal cancelled");
        while(!dispose(file)) {
            const auto error=GetLastError();
            if((error!=ERROR_SHARING_VIOLATION && error!=ERROR_ACCESS_DENIED && error!=ERROR_USER_MAPPED_FILE) || retries>=5)
                return {false,"Verified file removal incomplete (Win32 "+std::to_string(error)+")"};
            Sleep(40u << retries++);
            if(cancelled&&cancelled())return fail("Removal cancelled");
        }
        impl_->changed=true;
    }
    impl_->files.clear();
    for(auto it=impl_->directories.rbegin();it!=impl_->directories.rend();++it) {
        if(!dispose(*it)&&strict)return fail("Verified directory removal incomplete");it->reset();
    }
    return {};
}
}

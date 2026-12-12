#include "Native.h"
#include "platform/DistributionTestSupport.h"
#include <winioctl.h>
#include <cstring>
namespace banapig::distribution::testing {
namespace {
bool inTemp(fs::path path) {
    path=fs::absolute(path).lexically_normal();path.make_preferred();
    auto base=fs::absolute(fs::temp_directory_path()).lexically_normal();base.make_preferred();
    auto prefix=base.wstring();if(prefix.back()!=L'\\')prefix+=L'\\';auto value=path.wstring();
    return value.size()>prefix.size()&&CompareStringOrdinal(value.c_str(),int(prefix.size()),prefix.c_str(),int(prefix.size()),TRUE)==CSTR_EQUAL;
}
}
Outcome withMaintenanceLock(const fs::path& root,const std::function<Outcome()>& work){
 if(!inTemp(root)||!safeTree(root))return fail("Unsafe maintenance fixture");
 try{Lock hold(root,L"Maintenance",0);return work();}
 catch(const std::exception& e){return {false,e.what()};}
}
Outcome withReadLease(const fs::path& file,const std::function<Outcome()>& work) {
 if(!inTemp(file)||!safeTree(file))return fail("Unsafe lease fixture");
 HANDLE held=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(held==INVALID_HANDLE_VALUE)return fail("Cannot hold fixture lease");
 try {auto result=work();CloseHandle(held);return result;} catch(...){CloseHandle(held);throw;}
}
Outcome makeFileHardLink(const fs::path& link,const fs::path& target) {
    try {
        if(!inTemp(link)||!inTemp(target)||!safeTree(link.parent_path())||!safeTree(target)||fs::exists(link)||!fs::is_regular_file(target))return fail("Unsafe hard link fixture");
        return CreateHardLinkW(link.c_str(),target.c_str(),nullptr)?Outcome{}:fail("Cannot create hard link fixture");
    }catch(...){return fail("Cannot create isolated hard link fixture");}
}
Outcome makeDirectoryRedirect(const fs::path& link,const fs::path& target) {
    try {
        if(!inTemp(link)||!inTemp(target)||!safeTree(link.parent_path())||!safeTree(target)||fs::exists(link)||!fs::is_directory(target))return fail("Unsafe redirect fixture");
        auto print=fs::absolute(target).lexically_normal();print.make_preferred();
        auto substitute=std::wstring(L"\\??\\")+print.wstring();
        const auto substituteBytes=substitute.size()*sizeof(wchar_t),printBytes=print.wstring().size()*sizeof(wchar_t);
        const auto namesSize=substituteBytes+sizeof(wchar_t)+printBytes+sizeof(wchar_t);
        struct Header {DWORD tag;USHORT length,reserved,substituteOffset,substituteLength,printOffset,printLength;};
        static_assert(sizeof(Header)==16);
        if(namesSize+sizeof(Header)>16384)return fail("Redirect fixture path too long");
        Header header{IO_REPARSE_TAG_MOUNT_POINT,USHORT(8+namesSize),0,0,USHORT(substituteBytes),USHORT(substituteBytes+sizeof(wchar_t)),USHORT(printBytes)};
        std::vector<unsigned char> bytes(sizeof(Header)+namesSize,0);std::memcpy(bytes.data(),&header,sizeof(header));
        std::memcpy(bytes.data()+sizeof(Header),substitute.data(),substituteBytes);
        std::memcpy(bytes.data()+sizeof(Header)+substituteBytes+sizeof(wchar_t),print.c_str(),printBytes);
        if(!CreateDirectoryW(link.c_str(),nullptr))return fail("Cannot create redirect fixture directory");
        HANDLE directory=CreateFileW(link.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        if(directory==INVALID_HANDLE_VALUE){RemoveDirectoryW(link.c_str());return fail("Cannot open redirect fixture");}
        DWORD count=0;const bool set=DeviceIoControl(directory,FSCTL_SET_REPARSE_POINT,bytes.data(),DWORD(bytes.size()),nullptr,0,&count,nullptr);
        CloseHandle(directory);
        if(!set){RemoveDirectoryW(link.c_str());return fail("Cannot set redirect fixture");}
        return {};
    } catch (...) {return fail("Cannot create isolated redirect fixture");}
}
}

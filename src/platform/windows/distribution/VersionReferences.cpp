// CONTRACT owner=platform layer=platform
// invariant: cleanup requires a complete process and configured-service image snapshot
// forbidden: stop processes/services, request elevation, or treat inaccessible references as absent
// lifecycle: read-only bounded worker query; all native handles close before returning
// tests: version_gc_tests
// spec: docs/adr/0078-verified-version-garbage-collection.md
#include "Native.h"
#include <tlhelp32.h>
#include <shellapi.h>
#include <cwchar>
namespace banapig::distribution {
namespace {
struct ProcessHandle { HANDLE value; ~ProcessHandle(){if(value!=INVALID_HANDLE_VALUE&&value)CloseHandle(value);} };
struct ServiceHandle { SC_HANDLE value; ~ServiceHandle(){if(value)CloseServiceHandle(value);} };
}
bool distributionImageName(const wchar_t* name) {
    for(auto expected:{L"Banapig.exe",L"BanapigUpdater.exe",L"BanapigLauncher.exe",L"BanapigTunService.exe",L"BanapigWireGuard.exe",L"mihomo.exe"})if(_wcsicmp(name,expected)==0)return true;
    return false;
}
VersionReferences versionReferences() {
    VersionReferences result;
    const auto failure=[&] { result.result=fail("Cannot establish complete version references");return result; };
    ProcessHandle snapshot{CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0)};
    if(snapshot.value==INVALID_HANDLE_VALUE)return failure();
    PROCESSENTRY32W entry{};entry.dwSize=sizeof(entry);
    if(!Process32FirstW(snapshot.value,&entry)&&GetLastError()!=ERROR_NO_MORE_FILES)return failure();
    do {
        if(!entry.th32ProcessID||!distributionImageName(entry.szExeFile))continue;
        ProcessHandle process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,entry.th32ProcessID)};
        if(!process.value){if(GetLastError()!=ERROR_INVALID_PARAMETER)result.result=fail("Cannot establish complete version references");continue;}
        std::vector<wchar_t> image(32768);DWORD count=DWORD(image.size());
        if(!QueryFullProcessImageNameW(process.value,0,image.data(),&count)){result.result=fail("Cannot establish complete version references");continue;}
        result.images.emplace_back(std::wstring(image.data(),count));
        if(result.images.size()>1024)return failure();
    } while(Process32NextW(snapshot.value,&entry));
    if(GetLastError()!=ERROR_NO_MORE_FILES)return failure();
    ServiceHandle manager{OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT)};
    if(!manager.value)return failure();
    ServiceHandle service{OpenServiceW(manager.value,L"BanapigTun",SERVICE_QUERY_CONFIG)};
    if(!service.value){if(GetLastError()==ERROR_SERVICE_DOES_NOT_EXIST)return result;return failure();}
    DWORD size=0;QueryServiceConfigW(service.value,nullptr,0,&size);
    if(size<sizeof(QUERY_SERVICE_CONFIGW)||size>65536)return failure();
    std::vector<unsigned char> bytes(size);
    if(!QueryServiceConfigW(service.value,reinterpret_cast<QUERY_SERVICE_CONFIGW*>(bytes.data()),size,&size))return failure();
    const auto* config=reinterpret_cast<QUERY_SERVICE_CONFIGW*>(bytes.data());
    if(!config->lpBinaryPathName||!config->lpBinaryPathName[0])return failure();
    int count=0;auto arguments=CommandLineToArgvW(config->lpBinaryPathName,&count);
    if(!arguments)return failure();
    fs::path image=count>0?fs::path(arguments[0]):fs::path{};LocalFree(arguments);
    if(!image.is_absolute()||_wcsicmp(image.extension().c_str(),L".exe")!=0)return failure();
    result.images.push_back(std::move(image));return result;
}
}

// CONTRACT owner=platform layer=platform
// invariant: while the installer holds the root gate, replace only the two stable bootstrap files after checking occupants
// forbidden: touch an active payload, terminate processes, follow reparse points or overwrite a locked image
// lifecycle: enumerate own-root images; prepare replacement and rollback files before publishing either executable
// tests: managed_install_tests
// spec: docs/design/running-install-protection.md
#include "Native.h"
#include <tlhelp32.h>
#include <shellapi.h>
#include <array>
#include <map>
#include <set>

namespace banapig::distribution {
namespace {
struct Handle {
    HANDLE value;
    ~Handle(){if(value&&value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};

std::wstring finalPath(const fs::path& path) {
    constexpr auto shared=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
    Handle file{CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,shared,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr)};
    if(file.value==INVALID_HANDLE_VALUE)return {};
    std::wstring text(32768,L'\0');
    const auto length=GetFinalPathNameByHandleW(file.value,text.data(),DWORD(text.size()),FILE_NAME_NORMALIZED);
    if(!length||length>=text.size())return {};
    text.resize(length);
    return text;
}

struct ServiceHandle {
    SC_HANDLE value;
    ~ServiceHandle(){if(value)CloseServiceHandle(value);}
};
struct ServiceImage {
    Outcome result;
    fs::path path;
    DWORD pid=0;
};

ServiceImage registeredTunImage(){
    ServiceHandle manager{OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT)};
    if(!manager.value)return {fail("Cannot inspect service ownership")};
    ServiceHandle statusAccess{OpenServiceW(manager.value,L"BanapigTun",SERVICE_QUERY_STATUS)};
    if(!statusAccess.value){
        return GetLastError()==ERROR_SERVICE_DOES_NOT_EXIST?ServiceImage{}:ServiceImage{fail("Cannot inspect TUN service")};
    }
    SERVICE_STATUS_PROCESS status{};DWORD read=0;
    if(!QueryServiceStatusEx(statusAccess.value,SC_STATUS_PROCESS_INFO,reinterpret_cast<BYTE*>(&status),sizeof(status),&read))
        return {fail("Cannot inspect TUN service status")};

    std::wstring command;
    ServiceHandle configAccess{OpenServiceW(manager.value,L"BanapigTun",SERVICE_QUERY_CONFIG)};
    if(configAccess.value){
        DWORD bytes=0;QueryServiceConfigW(configAccess.value,nullptr,0,&bytes);
        if(bytes>=sizeof(QUERY_SERVICE_CONFIGW)&&bytes<=65536){
            std::vector<BYTE> buffer(bytes);
            auto* config=reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buffer.data());
            if(QueryServiceConfigW(configAccess.value,config,bytes,&bytes)&&config->lpBinaryPathName)command=config->lpBinaryPathName;
        }
    }else if(GetLastError()==ERROR_ACCESS_DENIED){
        // The service DACL may grant status but restrict config. Read the registered SCM image without changing it.
        wchar_t value[32768];DWORD bytes=sizeof(value);
        if(RegGetValueW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Services\\BanapigTun",L"ImagePath",
                       RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,nullptr,value,&bytes)==ERROR_SUCCESS)command=value;
    }
    if(command.empty())return {fail("Cannot inspect TUN service image")};
    int count=0;auto arguments=CommandLineToArgvW(command.c_str(),&count);
    if(!arguments)return {fail("Cannot resolve TUN service image")};
    auto path=count>0?fs::path(arguments[0]):fs::path{};
    LocalFree(arguments);
    if(!path.is_absolute()||_wcsicmp(path.filename().c_str(),L"BanapigTunService.exe")!=0)
        return {fail("Cannot establish TUN service ownership")};
    return {{},std::move(path),status.dwProcessId};
}

bool insideRoot(const std::wstring& image,const std::wstring& prefix){
    return image.size()>prefix.size()&&_wcsnicmp(image.c_str(),prefix.c_str(),prefix.size())==0;
}

struct Replacement {
    fs::path target,prepared,backup;
    bool existed=false;
    bool madePrepared=false,madeBackup=false;
    ~Replacement(){
        if(madePrepared)DeleteFileW(prepared.c_str());
        if(madeBackup)DeleteFileW(backup.c_str());
    }
};
}

bool installerGateHeld(const fs::path& root) {
    const auto name=lockName(root,L"Maintenance");
    Handle mutex{OpenMutexW(SYNCHRONIZE|MUTEX_MODIFY_STATE,FALSE,name.c_str())};
    if(!mutex.value)return false;
    const auto result=WaitForSingleObject(mutex.value,0);
    if(result==WAIT_OBJECT_0||result==WAIT_ABANDONED)ReleaseMutex(mutex.value);
    return result==WAIT_TIMEOUT;
}

Outcome checkInstallationImages(const fs::path& root,bool checkRegisteredService){
    if(!safeTree(root/L"config/install-proof.ini"))return fail("Unsafe installation root");
    if(!fs::exists(root))return {};
    auto prefix=finalPath(root);
    if(prefix.empty())return fail("Cannot resolve installation root");
    if(prefix.back()!=L'\\')prefix+=L'\\';
    ServiceImage service;
    if(checkRegisteredService){
        service=registeredTunImage();
        if(!service.result)return service.result;
        if(!service.path.empty()){
            const auto registered=finalPath(service.path);
            if(registered.empty())return fail("Cannot resolve registered TUN service image");
            if(insideRoot(registered,prefix))return fail("Remove the Banapig TUN service in Settings before uninstalling");
        }
    }

    Handle snapshot{CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0)};
    if(snapshot.value==INVALID_HANDLE_VALUE)return fail("Cannot inspect running applications");
    PROCESSENTRY32W entry{};entry.dwSize=sizeof(entry);
    if(!Process32FirstW(snapshot.value,&entry))return fail("Cannot inspect running applications");
    std::map<DWORD,DWORD> parents;
    std::vector<std::pair<DWORD,std::wstring>> candidates;
    do {
        parents.emplace(entry.th32ProcessID,entry.th32ParentProcessID);
        if(entry.th32ProcessID&&distributionImageName(entry.szExeFile))candidates.emplace_back(entry.th32ProcessID,entry.szExeFile);
    } while(Process32NextW(snapshot.value,&entry));
    if(GetLastError()!=ERROR_NO_MORE_FILES)return fail("Cannot complete application check");

    // The uninstaller invokes the verified GUI command through its own launcher.
    std::set<DWORD> ancestors;
    for(auto id=GetCurrentProcessId();id&&ancestors.insert(id).second;){
        const auto parent=parents.find(id);
        id=parent==parents.end()?0:parent->second;
    }
    for(const auto& [pid,name]:candidates){
        if(ancestors.contains(pid))continue;
        Handle process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid)};
        if(!process.value){
            const auto error=GetLastError();
            if(error==ERROR_INVALID_PARAMETER)continue;
            if(error==ERROR_ACCESS_DENIED&&_wcsicmp(name.c_str(),L"BanapigTunService.exe")==0){
                // Only the SCM-observed PID of the registered external service is exempt.
                if(!checkRegisteredService)service=registeredTunImage();
                if(service.result&&service.pid==pid&&!service.path.empty()){
                    const auto registered=finalPath(service.path);
                    if(!registered.empty()&&!insideRoot(registered,prefix))continue;
                }
            }
            return fail("Cannot inspect a running Banapig component");
        }
        wchar_t image[32768];DWORD length=DWORD(std::size(image));
        if(!QueryFullProcessImageNameW(process.value,0,image,&length)){
            if(WaitForSingleObject(process.value,0)==WAIT_OBJECT_0)continue;
            return fail("Cannot resolve a running Banapig component");
        }
        const auto actual=finalPath(fs::path(std::wstring(image,length)));
        if(actual.empty()){
            if(WaitForSingleObject(process.value,0)==WAIT_OBJECT_0)continue;
            return fail("Cannot resolve a running Banapig component");
        }
        if(insideRoot(actual,prefix))
            return fail("Exit Banapig from the tray and retry installation or removal");
    }
    return {};
}

Outcome replaceBootstraps(const fs::path& root,const fs::path& bootstrap) {
    const auto suffix=L".install-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    std::array<Replacement,2> entries;
    size_t index=0;
    for(const auto* name:{L"BanapigUpdater.exe",L"Banapig.exe"}){
        auto& entry=entries[index++];
        const auto source=bootstrap/name;
        entry.target=root/name;
        entry.prepared=entry.target.native()+suffix+L".new";
        entry.backup=entry.target.native()+suffix+L".bak";
        if(!safeTree(source)||!safeTree(entry.target)||!safeTree(entry.prepared)||!safeTree(entry.backup))
            return fail("Unsafe bootstrap file path");
        if(!CopyFileW(source.c_str(),entry.prepared.c_str(),TRUE))return fail("Cannot prepare bootstrap replacement");
        entry.madePrepared=true;
        entry.existed=fs::exists(entry.target);
        if(entry.existed){
            if(!CopyFileW(entry.target.c_str(),entry.backup.c_str(),TRUE))return fail("Cannot preserve the existing bootstrap");
            entry.madeBackup=true;
        }
    }
    const auto idle=checkInstallationImages(root,false);
    if(!idle)return idle;
    constexpr DWORD flags=MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH;
    for(size_t i=0;i<entries.size();++i){
        auto& entry=entries[i];
        if(MoveFileExW(entry.prepared.c_str(),entry.target.c_str(),flags)){
            entry.madePrepared=false;
            continue;
        }
        // Keep the original backup on disk if an external file holder prevents rollback.
        if(i>0){
            auto& previous=entries.front();
            const bool restored=previous.existed?MoveFileExW(previous.backup.c_str(),previous.target.c_str(),flags):DeleteFileW(previous.target.c_str());
            previous.madeBackup=false;
            if(!restored)return fail("Cannot restore the previous updater; retry with the installer");
        }
        return fail("Cannot replace the bootstrap; close file users and retry");
    }
    return {};
}
}

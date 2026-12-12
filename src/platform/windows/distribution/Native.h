#pragma once
#include "platform/Distribution.h"
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <stdexcept>
#include <iterator>
#include <string_view>
namespace banapig::distribution {
// Keep existing Session/Update names compatible with installed bootstraps.
inline std::wstring lockName(const fs::path& root,const wchar_t* kind) {
  auto path=fs::absolute(root).lexically_normal();
  if(std::wstring_view(kind)==L"Maintenance"){
    if(path.filename().empty()&&path.has_relative_path())path=path.parent_path();
    fs::path existing=path,tail;
    while(existing.has_relative_path()&&!fs::exists(existing)){
      tail=tail.empty()?existing.filename():existing.filename()/tail;
      existing=existing.parent_path();
    }
    wchar_t expanded[32768];
    const auto length=GetLongPathNameW(existing.c_str(),expanded,DWORD(std::size(expanded)));
    if(length&&length<std::size(expanded)){
      path=fs::path(std::wstring(expanded,length));
      if(!tail.empty())path/=tail;
    }
  }
  uint64_t hash=1469598103934665603ULL;
  for(auto c:path.wstring()){hash^=towlower(c);hash*=1099511628211ULL;}
  return std::wstring(L"Local\\Banapig.")+kind+L"."+std::to_wstring(hash);
}
struct Lock {
 HANDLE handle=nullptr;
 explicit Lock(const fs::path& root,const wchar_t* kind=L"Update",DWORD timeout=30000) {
  const auto name=lockName(root,kind);
  handle=CreateMutexW(nullptr,FALSE,name.c_str()); if(!handle) throw std::runtime_error("Cannot create installation lock");
  auto wait=WaitForSingleObject(handle,timeout); if(wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED) {CloseHandle(handle);handle=nullptr;throw std::runtime_error("Installation is busy");}
 }
 void release(){if(handle){ReleaseMutex(handle);CloseHandle(handle);handle=nullptr;}}
 ~Lock(){release();}
 Lock(const Lock&)=delete;
};
bool installerGateHeld(const fs::path& root);
bool distributionImageName(const wchar_t* name);
Outcome checkInstallationImages(const fs::path& root,bool checkRegisteredService);
Outcome replaceBootstraps(const fs::path& root,const fs::path& bootstrap);
Outcome installRoot(const fs::path& root,const fs::path& source,const std::string& version,const std::string& digest);
Outcome applyInstallerOptions(const fs::path& root,const std::vector<std::wstring>& options);
inline Outcome fail(const char* message){return {false,message};}
Outcome saveState(const fs::path&,const State&);
Outcome writeMetadata(const fs::path& root,const std::string& leaf,const std::string& bytes);
Outcome payloadEntries(const fs::path& directory,const std::string& version,std::vector<Entry>& entries);
std::string sha256Handle(HANDLE handle,const std::function<bool()>& cancelled={});
Outcome payloadTree(const fs::path& directory,const std::vector<Entry>& entries,bool exactDirectories=false);
struct RemovalDecision { Outcome result; bool allowed=false; };
struct RemovalResult { Outcome result; bool removed=false; };
RemovalResult removeVerifiedPayload(const fs::path& directory,const std::string& version,const std::string& digest,
    const std::function<RemovalDecision()>& gate,const std::function<bool()>& cancelled={});
std::wstring quote(const std::wstring& value);
}

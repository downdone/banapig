#pragma once
#include "platform/Distribution.h"
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <stdexcept>
namespace banapig::distribution {
struct Lock {
 HANDLE handle=nullptr;
 explicit Lock(const fs::path& root,const wchar_t* kind=L"Update",DWORD timeout=30000) {
  auto key=fs::absolute(root).lexically_normal().wstring(); uint64_t hash=1469598103934665603ULL;
  for(auto c:key) {hash^=towlower(c);hash*=1099511628211ULL;}
  auto name=std::wstring(L"Local\\Banapig.")+kind+L"."+std::to_wstring(hash);
  handle=CreateMutexW(nullptr,FALSE,name.c_str()); if(!handle) throw std::runtime_error("Cannot create installation lock");
  auto wait=WaitForSingleObject(handle,timeout); if(wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED) {CloseHandle(handle);handle=nullptr;throw std::runtime_error("Installation is busy");}
 }
 ~Lock(){if(handle){ReleaseMutex(handle);CloseHandle(handle);}}
 Lock(const Lock&)=delete;
};
inline Outcome fail(const char* message){return {false,message};}
Outcome saveState(const fs::path&,const State&);
std::wstring quote(const std::wstring& value);
}

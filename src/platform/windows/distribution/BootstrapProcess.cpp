// CONTRACT owner=platform layer=platform
// invariant: launcher serializes activation; only explicit GUI health confirmation ends a trial
// forbidden: acknowledge via exit code; discard installation read/write failure; kill user processes
// lifecycle: session lock spans supervised GUI; failed child rolls back previous with checked readback
// tests: managed_install_tests
// spec: docs/adr/0077-explicit-update-startup-health.md
// CONTRACT owner=platform layer=platform
// invariant: wait for graceful old-process exit; one launcher session per install root
// forbidden: terminate application or service, promote while another GUI is running
// lifecycle: launcher supervises GUI; updater waits old PID before launching stable root
// tests: managed_install_tests
// spec: docs/design/managed-installation-update.md
#include "Native.h"
#include <tlhelp32.h>
#include <shellapi.h>
namespace banapig::distribution {
std::wstring quote(const std::wstring& value){std::wstring out=L"\"";size_t slashes=0;for(auto c:value){if(c==L'\\'){++slashes;continue;}if(c==L'\"')out.append(slashes*2+1,L'\\');else out.append(slashes,L'\\');slashes=0;out+=c;}out.append(slashes*2,L'\\');return out+L"\"";}
static fs::path processPath(DWORD id){HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,id);if(!h)return {};std::vector<wchar_t>b(32768);DWORD n=DWORD(b.size());bool ok=QueryFullProcessImageNameW(h,0,b.data(),&n);CloseHandle(h);return ok?fs::path(std::wstring(b.data(),n)):fs::path{};}
static bool beneath(const fs::path& path,const fs::path& root){auto p=fs::absolute(path).lexically_normal().wstring(),r=fs::absolute(root).lexically_normal().wstring()+L"\\";return p.size()>r.size()&&_wcsnicmp(p.c_str(),r.c_str(),r.size())==0;}
static fs::path running(const fs::path& root){HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snapshot==INVALID_HANDLE_VALUE)return {};PROCESSENTRY32W entry{sizeof(entry)};fs::path found;
 if(Process32FirstW(snapshot,&entry))do{if(entry.th32ProcessID!=GetCurrentProcessId()&&_wcsicmp(entry.szExeFile,L"Banapig.exe")==0){auto p=processPath(entry.th32ProcessID);if(!p.empty()&&beneath(p,root/L"versions")){found=p;break;}}}while(Process32NextW(snapshot,&entry));CloseHandle(snapshot);return found;}
Outcome checkIdle(const fs::path& root,bool services){
 if(!safeTree(root))return fail("Unsafe installation root");
 if(!running(root).empty())return fail("Exit Banapig before installation or removal");
 if(services){auto manager=OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT);if(!manager)return fail("Cannot inspect service ownership");
  auto service=OpenServiceW(manager,L"BanapigTun",SERVICE_QUERY_CONFIG);if(service){DWORD size=0;QueryServiceConfigW(service,nullptr,0,&size);std::vector<unsigned char>bytes(size);if(size&&QueryServiceConfigW(service,reinterpret_cast<QUERY_SERVICE_CONFIGW*>(bytes.data()),size,&size)){auto command=std::wstring(reinterpret_cast<QUERY_SERVICE_CONFIGW*>(bytes.data())->lpBinaryPathName);auto prefix=root.wstring();for(auto&c:command)c=towlower(c);for(auto&c:prefix)c=towlower(c);if(command.find(prefix)!=std::wstring::npos){CloseServiceHandle(service);CloseServiceHandle(manager);return fail("Remove the Banapig TUN service in Settings before uninstalling");}}else{CloseServiceHandle(service);CloseServiceHandle(manager);return fail("Cannot inspect TUN service");}CloseServiceHandle(service);}else if(GetLastError()!=ERROR_SERVICE_DOES_NOT_EXIST){CloseServiceHandle(manager);return fail("Cannot inspect TUN service");}CloseServiceHandle(manager);
 }return {};
}
static int spawn(const fs::path& exe,const std::vector<std::wstring>& args,bool wait){
 std::wstring command=quote(exe.wstring());for(const auto&a:args)command+=L" "+quote(a);STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 auto output=GetStdHandle(STD_OUTPUT_HANDLE);bool inherit=output&&output!=INVALID_HANDLE_VALUE;
 if(inherit){si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=GetStdHandle(STD_INPUT_HANDLE);si.hStdOutput=output;si.hStdError=GetStdHandle(STD_ERROR_HANDLE);}
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,inherit,0,nullptr,exe.parent_path().c_str(),&si,&pi))return 120;
 CloseHandle(pi.hThread);DWORD code=0;if(wait){WaitForSingleObject(pi.hProcess,INFINITE);GetExitCodeProcess(pi.hProcess,&code);}CloseHandle(pi.hProcess);return int(code);
}
int launch(const fs::path& root,const std::vector<std::wstring>& args){
 const bool installer=!args.empty()&&(args.front()==L"--installer-options"||args.front()==L"--installer-clear-data");
 try{
  // A second launcher forwards through the already running GUI's authenticated local inbox.
  auto existing=running(root);if(!existing.empty())return installer?124:spawn(existing,args,true);
  Lock session(root,L"Session",5000);existing=running(root);if(!existing.empty())return installer?124:spawn(existing,args,true);
  bool diagnostic=installer;for(const auto&a:args)if(a==L"--version"||a==L"--help"||a==L"--smoke-test"||a==L"--qualification-seconds"||a.starts_with(L"--qualification-seconds="))diagnostic=true;
  std::string v;auto selected=select(root,v,diagnostic,installer);if(!selected){if(!installer)MessageBoxA(nullptr,selected.error.c_str(),"Banapig",MB_OK|MB_ICONERROR);return 121;}
  auto code=spawn(root/L"versions"/v/L"Banapig.exe",args,true);
  if(!diagnostic){
   Lock mutation(root);State s;auto read=readState(root,s);
   if(!read){MessageBoxA(nullptr,read.error.c_str(),"Banapig",MB_OK|MB_ICONERROR);return 123;}
   // Exit code zero is not a substitute for the GUI's explicit health acknowledgement.
   if(s.trial==v&&code!=0&&!s.previous.empty()){
    s.active=s.previous;s.previous.clear();s.trial.clear();auto saved=saveState(root,s);
    if(!saved){MessageBoxA(nullptr,saved.error.c_str(),"Banapig",MB_OK|MB_ICONERROR);return 123;}
   }
  }
  return code;
 }catch(const std::exception&e){if(!installer)MessageBoxA(nullptr,e.what(),"Banapig",MB_OK|MB_ICONERROR);return 122;}
}
Outcome restartAfter(const fs::path& root,unsigned long pid,const std::vector<std::wstring>& args){
 auto image=processPath(pid);if(image.empty()) { auto idle=checkIdle(root); if(!idle)return idle; return spawn(root/L"Banapig.exe",args,false)==0?Outcome{}:fail("Cannot restart Banapig"); }
 if(!beneath(image,root/L"versions"))return fail("Restart PID does not belong to this installation");
 HANDLE old=OpenProcess(SYNCHRONIZE,FALSE,pid);if(!old)return fail("Cannot wait for current application");auto wait=WaitForSingleObject(old,180000);CloseHandle(old);if(wait!=WAIT_OBJECT_0)return fail("Application has not exited; update remains pending");
 return spawn(root/L"Banapig.exe",args,false)==0?Outcome{}:fail("Cannot restart Banapig");
}
}

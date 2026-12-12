// CONTRACT owner=platform layer=platform
// invariant: installer commands use the explicitly bound root; staged application updates acquire their own maintenance gate
// forbidden: read or write user configuration directly, start a visible app or override active version state
// lifecycle: native subprocess commands return bounded evidence through stdout and exit code
// tests: managed_install_tests
// spec: docs/design/running-install-protection.md
#include "Native.h"
#include <shellapi.h>
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
 using namespace banapig::distribution;int count=0;auto raw=CommandLineToArgvW(GetCommandLineW(),&count);std::vector<std::wstring>a;for(int i=1;i<count;++i)a.emplace_back(raw[i]);LocalFree(raw);auto root=ownExecutable().parent_path();Outcome r{false,"Invalid updater command"};
 const auto write=[](const std::string& text){DWORD written=0;const auto output=GetStdHandle(STD_OUTPUT_HANDLE);
  if(output&&output!=INVALID_HANDLE_VALUE)WriteFile(output,text.data(),DWORD(text.size()),&written,nullptr);};
 try{
  if(a.size()==2&&a[0]==L"--gate-name"){
   if(!safeTree(a[1]))r=fail("Unsafe installation root");
   else{const auto name=lockName(a[1],L"Maintenance");write(std::string(name.begin(),name.end()));return 0;}
  }
  else if(a.size()==2&&(a[0]==L"--check-app"||a[0]==L"--check-uninstall"))r=checkIdle(a[1],a[0]==L"--check-uninstall");
  else if(a.size()==5&&a[0]==L"--install-root")r=installRoot(a[1],a[2],fs::path(a[3]).string(),fs::path(a[4]).string());
  else if(a.size()==4&&a[0]==L"--apply-install-options")r=applyInstallerOptions(a[1],{a[2],a[3]});
  else if(a.size()==2&&a[0]==L"--check-root")r=checkIdle(a[1],true);
  else if(a.size()==3&&a[0]==L"--cleanup-root")r=cleanup(a[1],fs::path(a[2]).string());
  else if(a.size()==3&&a[0]==L"--register")r=registerVersion(root,fs::path(a[1]).string(),fs::path(a[2]).string());
  else if(a.size()==5&&a[0]==L"--stage-root")r=stage(a[1],a[2],fs::path(a[3]).string(),fs::path(a[4]).string());
  else if(a.size()==4&&a[0]==L"--stage")r=stage(root,a[1],fs::path(a[2]).string(),fs::path(a[3]).string());
  else if(a.size()==2&&a[0]==L"--confirm")r=confirm(root,fs::path(a[1]).string());
  else if(a.size()==1&&(a[0]==L"--check-idle"||a[0]==L"--check-uninstall"))r=checkIdle(root,a[0]==L"--check-uninstall");
  else if(a.size()>=2&&a[0]==L"--restart-after"){auto pid=std::stoul(a[1]);r=restartAfter(root,pid,{a.begin()+2,a.end()});}
 }catch(...){r={false,"Invalid updater arguments"};}
 // Installer and application receive an exit status; unattended errors never block on a modal dialog.
 if(!r.ok){
  // nsExec captures this fixed diagnostic; unattended failure must remain observable without a modal.
  const bool maintenance=!a.empty()&&(a[0]==L"--cleanup-root"||a[0]==L"--check-root"||a[0]==L"--check-app"||a[0]==L"--check-uninstall"||a[0]==L"--install-root"||a[0]==L"--apply-install-options");
  write((maintenance?r.error:std::string("Updater operation failed"))+"\r\n");
 }
 return r.ok?0:1;
}

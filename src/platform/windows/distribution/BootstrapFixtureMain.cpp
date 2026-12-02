// Test double for the version GUI. Never accesses OS configuration or user data.
#include "Native.h"
#include <shellapi.h>
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
 using namespace banapig::distribution;int count=0;auto args=CommandLineToArgvW(GetCommandLineW(),&count);bool fail=false,ack=false,holdInput=false;for(int i=1;i<count;++i){if(std::wstring(args[i])==L"--fail")fail=true;if(std::wstring(args[i])==L"--confirm")ack=true;if(std::wstring(args[i])==L"--hold-input")holdInput=true;if(std::wstring(args[i])==L"--hold")Sleep(1500);}LocalFree(args);
 if(holdInput){DWORD count=0;WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),"waiting\n",8,&count,nullptr);char byte;ReadFile(GetStdHandle(STD_INPUT_HANDLE),&byte,1,&count,nullptr);}
 if(ack){auto exe=ownExecutable();if(!confirm(managedRoot(exe),exe.parent_path().filename().string()))return 8;}
 return fail?7:0;
}

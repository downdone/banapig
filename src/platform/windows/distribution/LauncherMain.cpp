#include "Native.h"
#include <shellapi.h>
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){int count=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&count);std::vector<std::wstring>args;for(int i=1;i<count;++i)args.emplace_back(argv[i]);LocalFree(argv);return banapig::distribution::launch(banapig::distribution::ownExecutable().parent_path(),args);}

#include "platform/HelperIdentity.h"
#include <cwchar>
namespace banapig::helperIdentity {
std::wstring tunCommand(const std::filesystem::path& root) {
    auto path=(root/TunExecutable).lexically_normal();path.make_preferred();
    return L"\""+path.wstring()+L"\" --service";
}
bool matchesTunCommand(const std::filesystem::path& root,const std::wstring& command) {
    return _wcsicmp(command.c_str(),tunCommand(root).c_str())==0;
}
}

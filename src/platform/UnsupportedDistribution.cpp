#include "Distribution.h"
namespace banapig::distribution {
static Outcome unsupported(){return {false,"Managed installation is unsupported on this platform"};}
bool validVersion(const std::string&){return false;}
bool versionLess(const std::string&,const std::string&){return false;}
VersionReferences versionReferences(){return {unsupported(),{}};}
Outcome collectVersions(const fs::path&,const ReferenceQuery&,const std::function<bool()>&,std::vector<std::string>*){return unsupported();} bool safePath(const std::string&){return false;}
Outcome safeTree(const fs::path&){return unsupported();}std::string sha256(const fs::path&){return {};}
Outcome verify(const fs::path&,const std::string&,const std::string&){return unsupported();}
Outcome readState(const fs::path&,State&){return unsupported();}Outcome writeState(const fs::path&,const State&){return unsupported();}
Outcome stage(const fs::path&,const fs::path&,const std::string&,const std::string&,const std::function<bool()>&){return unsupported();}
Outcome registerVersion(const fs::path&,const std::string&,const std::string&){return unsupported();}
DataRemovalResult removeApplicationData(const fs::path&,const std::vector<Entry>&,const std::function<Outcome()>&){return {unsupported(),false};}
Outcome confirm(const fs::path&,const std::string&){return unsupported();}Outcome select(const fs::path&,std::string&,bool,bool){return unsupported();}
Outcome cleanup(const fs::path&,const std::string&){return unsupported();}
Outcome checkIdle(const fs::path&,bool){return unsupported();}fs::path ownExecutable(){return {}; }fs::path managedRoot(const fs::path&){return {};}
int launch(const fs::path&,const std::vector<std::wstring>&){return 1;}Outcome restartAfter(const fs::path&,unsigned long,const std::vector<std::wstring>&){return unsupported();}
}

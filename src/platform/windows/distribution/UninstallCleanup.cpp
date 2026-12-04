// CONTRACT owner=platform layer=platform
// invariant: post-installer cleanup requires matching proof and absent stable launcher
// forbidden: remove unknown payloads, user data, services or redirected paths
// lifecycle: copied updater runs after launcher is held aside for uninstall
// tests: managed_install_tests
// spec: docs/design/managed-installation-update.md
#include "Native.h"
#include <fstream>
#include <regex>
namespace banapig::distribution {
Outcome cleanup(const fs::path& root,const std::string& product){
 const char* phase="preflight";
 try{
  Lock lock(root);if(!safeTree(root)||root==root.root_path()||fs::exists(root/L"Banapig.exe")||!std::regex_match(product,std::regex("\\{[0-9A-Fa-f-]{36}\\}")))return fail("Uninstall cleanup precondition failed");
  auto proof=root/L"config/install-proof.ini";if(!safeTree(proof)||!fs::exists(proof)||fs::file_size(proof)>1024)return fail("Missing install proof");
  std::ifstream input(proof);std::string line;bool matched=false;while(std::getline(input,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line=="Product="+product)matched=true;}input.close();if(!matched)return fail("Install proof mismatch");
  auto idle=checkIdle(root,true);if(!idle)return idle;
  auto versions=root/L"versions";if(!safeTree(versions)||!fs::is_directory(versions))return fail("Invalid versions directory");
  phase="enumerate-versions";
  for(const auto&e:fs::directory_iterator(versions)){
   auto version=e.path().filename().string();if(!e.is_directory()||!validVersion(version)||!safeTree(e.path()))continue;
   if(verify(e.path(),version)){
    phase="remove-verified-payload";
    auto removed=removeVerifiedPayload(e.path(),version,sha256(e.path()/L"payload.manifest"),[&]() -> RemovalDecision { auto idle=checkIdle(root,true);return {idle,idle.ok}; });
    if(!removed.result)return removed.result;
    if(!removed.removed)return fail("Uninstall payload is locked or changed; retry after closing file users");
   }
   else{ // A partial installation may have already lost immutable files; remove empty directories only.
    std::vector<fs::path> emptyCandidates;
    for(const auto&d:fs::recursive_directory_iterator(e.path()))if(d.is_directory()&&safeTree(d.path()))emptyCandidates.push_back(d.path());
    std::sort(emptyCandidates.rbegin(),emptyCandidates.rend());for(const auto&d:emptyCandidates)if(fs::is_empty(d))fs::remove(d);if(fs::is_empty(e.path()))fs::remove(e.path());
   }
  }
  phase="remove-install-metadata";
  if(fs::is_empty(versions)){fs::remove(versions);for(auto name:{L"install-state.ini",L"install-state.tmp",L"install-proof.ini",L"confirmed-versions.ini",L"confirmed-versions.tmp"}){auto f=root/L"config"/name;if(safeTree(f)&&fs::is_regular_file(f))fs::remove(f);}auto config=root/L"config";if(fs::is_empty(config))fs::remove(config);if(fs::is_empty(root))fs::remove(root);}
  return {};
 }catch(const fs::filesystem_error& error){
  // Keep native stage/code for installer evidence, never publish a private filesystem path.
  return {false,std::string("Uninstall ")+phase+" failed; native="+std::to_string(error.code().value())};
 }catch(...){return {false,std::string("Uninstall ")+phase+" failed; files preserved"};}
}
}

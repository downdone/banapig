// CONTRACT owner=platform layer=platform
// invariant: atomic state under named mutex; version directories immutable after publication
// forbidden: modifying running payload, downgrading active, acknowledging another version
// lifecycle: stage -> pending -> trial active -> confirmed or previous rollback
// tests: managed_install_tests
// spec: docs/design/managed-installation-update.md
#include "Native.h"
#include <fstream>
#include <map>
#include <regex>
namespace banapig::distribution {
Outcome readState(const fs::path& root,State& state){
 try{
  if(!safeTree(root))return fail("Unsafe installation root");auto path=root/L"config/install-state.ini";
  if(!fs::exists(path)){state={};return {};}
  if(!safeTree(path)||fs::file_size(path)>1024)return fail("Invalid install state");
  std::ifstream input(path,std::ios::binary);std::map<std::string,std::string> values;std::string line;
  while(std::getline(input,line)){auto pos=line.find('=');if(pos==std::string::npos||!values.emplace(line.substr(0,pos),line.substr(pos+1)).second)return fail("Invalid/duplicate state field");}
  if(values.size()!=5||values["schema"]!="1")return fail("Unsupported install state");
  for(auto key:{"active","previous","pending","trial"})if(!values.contains(key)||(!values[key].empty()&&!validVersion(values[key])))return fail("Invalid state version");
  state={values["active"],values["previous"],values["pending"],values["trial"]};return {};
 }catch(...){return fail("Cannot read install state");}
}
Outcome saveState(const fs::path& root,const State& s){
 try{
  for(const auto& v:{s.active,s.previous,s.pending,s.trial})if(!v.empty()&&!validVersion(v))return fail("Invalid state version");
  if(!safeTree(root/L"config"))return fail("Unsafe state directory");fs::create_directories(root/L"config");
  auto path=root/L"config/install-state.ini",tmp=root/L"config/install-state.tmp";
  if(!safeTree(path)||!safeTree(tmp))return fail("Unsafe state file");
  auto bytes="schema=1\nactive="+s.active+"\nprevious="+s.previous+"\npending="+s.pending+"\ntrial="+s.trial+"\n";
  HANDLE out=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(out==INVALID_HANDLE_VALUE)return fail("Cannot write install state");
  DWORD count=0;bool ok=WriteFile(out,bytes.data(),DWORD(bytes.size()),&count,nullptr)&&count==bytes.size()&&FlushFileBuffers(out);CloseHandle(out);
  if(!ok||!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return fail("Cannot commit install state");
  State actual;auto result=readState(root,actual);if(!result||actual.active!=s.active||actual.previous!=s.previous||actual.pending!=s.pending||actual.trial!=s.trial)return fail("State readback failed");return {};
 }catch(...){return fail("Cannot commit installation state");}
}
Outcome writeState(const fs::path& root,const State& state){try{Lock lock(root);return saveState(root,state);}catch(const std::exception&e){return {false,e.what()};}}
static bool newer(const std::string& a,const std::string& b){int aa[3]{},bb[3]{};sscanf(a.c_str(),"%d.%d.%d",&aa[0],&aa[1],&aa[2]);sscanf(b.c_str(),"%d.%d.%d",&bb[0],&bb[1],&bb[2]);return std::lexicographical_compare(bb,bb+3,aa,aa+3);}
static Outcome publish(const fs::path& root,const std::string& version,const std::string& digest){
 auto checked=verify(root/L"versions"/version,version,digest);if(!checked)return checked;State state;auto read=readState(root,state);if(!read)return read;
 if(state.active==version)return {};if(!state.active.empty()&&!newer(version,state.active))return fail("Downgrade rejected");
 if(!state.pending.empty()&&state.pending!=version&&newer(state.pending,version))return fail("A newer update is already pending");
 state.pending=version;return saveState(root,state);
}
Outcome registerVersion(const fs::path& root,const std::string& v,const std::string& digest){try{Lock lock(root);return publish(root,v,digest);}catch(const std::exception&e){return {false,e.what()};}}
Outcome stage(const fs::path& root,const fs::path& source,const std::string& v,const std::string& digest,const std::function<bool()>& cancelled){
 try{
  Lock lock(root);if(digest.size()!=64||!validVersion(v)||!safeTree(root/L"versions"))return fail("Invalid update transaction");
  auto checked=verify(source,v,digest);if(!checked)return checked;
  if(cancelled&&cancelled())return fail("Update cancelled");
  auto target=root/L"versions"/v;
  if(!fs::exists(target)){
   fs::create_directories(root/L"versions");auto temp=root/L"versions"/(".staging-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
   fs::create_directory(temp);
   // Only this transaction's freshly created directory is a cleanup target.
   try{
    for(const auto&e:fs::recursive_directory_iterator(source)){
     if(cancelled&&cancelled())throw std::runtime_error("Update cancelled");
     if(!safeTree(e.path()))throw std::runtime_error("Unsafe source payload");auto to=temp/fs::relative(e.path(),source);
     if(e.is_directory())fs::create_directories(to);else{fs::create_directories(to.parent_path());fs::copy_file(e.path(),to);}
    }
    checked=verify(temp,v,digest);if(!checked)throw std::runtime_error(checked.error);
    if(cancelled&&cancelled())throw std::runtime_error("Update cancelled");fs::rename(temp,target);
   }catch(...){if(safeTree(temp))fs::remove_all(temp);throw;}
  }
  if(cancelled&&cancelled())return fail("Update cancelled");return publish(root,v,digest);
 }catch(const std::exception&e){return {false,e.what()};}
}
Outcome confirm(const fs::path& root,const std::string& v){try{Lock lock(root);State s;auto r=readState(root,s);if(!r)return r;if(s.active!=v)return fail("Another version is active");if(s.trial==v){s.trial.clear();return saveState(root,s);}return {};}catch(const std::exception&e){return {false,e.what()};}}
Outcome select(const fs::path& root,std::string& version,bool diagnostic){
 try{Lock lock(root);State s;auto r=readState(root,s);if(!r)return r;
  auto valid=[&](const std::string& v){return !v.empty()&&bool(verify(root/L"versions"/v,v));};
  if(diagnostic){version=valid(s.active)?s.active:valid(s.pending)?s.pending:std::string{};return version.empty()?fail("No valid application version"):Outcome{};}
  if(!s.trial.empty()) {if(valid(s.previous)){s.active=s.previous;s.previous.clear();}s.trial.clear();}
  if(!s.pending.empty()){
   if(valid(s.pending)){s.previous=s.active;s.active=s.pending;s.trial=s.active;}s.pending.clear();
  }
  if(!valid(s.active)){if(valid(s.previous)){s.active=s.previous;s.previous.clear();s.trial.clear();}else return fail("No valid application version");}
  r=saveState(root,s);if(r)version=s.active;return r;
 }catch(const std::exception&e){return {false,e.what()};}
}
}

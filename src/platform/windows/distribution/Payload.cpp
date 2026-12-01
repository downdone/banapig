// CONTRACT owner=platform layer=platform
// invariant: complete manifest binds every payload file; no filesystem redirection
// forbidden: trust ZIP paths, unchecked sizes, extra files or symlink traversal
// lifecycle: bounded worker and bootstrap validation before publish/launch
// tests: managed_install_tests
// spec: docs/design/managed-installation-update.md
#include "Native.h"
#include <bcrypt.h>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <array>
namespace banapig::distribution {
bool validVersion(const std::string& v){return std::regex_match(v,std::regex("(0|[1-9][0-9]{0,3})\\.(0|[1-9][0-9]{0,3})\\.(0|[1-9][0-9]{0,3})"));}
bool safePath(const std::string& s){
 if(s.empty()||s.size()>240||s.front()=='/'||s.back()=='/')return false;
 std::istringstream parts(s);std::string part;
 while(std::getline(parts,part,'/')){
  if(part.empty()||part=="."||part==".."||part.back()=='.'||part.back()==' ')return false;
  for(unsigned char c:part)if(c<32||c>126||std::string("\\:*?\"<>|").find(c)!=std::string::npos)return false;
  auto stem=part.substr(0,part.find('.'));for(auto&c:stem)c=char(toupper(c));
  if(stem=="CON"||stem=="PRN"||stem=="AUX"||stem=="NUL"||std::regex_match(stem,std::regex("(COM|LPT)[1-9]")))return false;
 }return true;
}
Outcome safeTree(const fs::path& input){
 try{auto absolute=fs::absolute(input).lexically_normal();fs::path current;
 for(const auto& part:absolute){current/=part;auto a=GetFileAttributesW(current.c_str());if(a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_REPARSE_POINT))return fail("Reparse point in installation path");}
 return {};}catch(...){return fail("Invalid installation path");}
}
std::string sha256(const fs::path& file){
 if(!safeTree(file))return {};BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
 DWORD n=0,got=0;BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&n),sizeof(n),&got,0);
 std::vector<unsigned char> object(n);std::array<unsigned char,32> digest{};std::string result;
 if(BCryptCreateHash(alg,&hash,object.data(),n,nullptr,0,0)>=0){
  std::ifstream in(file,std::ios::binary);std::array<char,65536> buffer{};bool okay=in.good();
  while(in){in.read(buffer.data(),buffer.size());auto count=in.gcount();if(count&&BCryptHashData(hash,reinterpret_cast<PUCHAR>(buffer.data()),ULONG(count),0)<0){okay=false;break;}}
  if(in.bad())okay=false;
  if(okay&&BCryptFinishHash(hash,digest.data(),digest.size(),0)>=0){static const char* hex="0123456789abcdef";for(auto b:digest){result+=hex[b>>4];result+=hex[b&15];}}
  BCryptDestroyHash(hash);
 }BCryptCloseAlgorithmProvider(alg,0);return result;
}
Outcome verify(const fs::path& dir,const std::string& version,const std::string& manifestHash){
 try{
  if(!validVersion(version)||!safeTree(dir)||!fs::is_directory(dir))return fail("Invalid payload directory/version");
  auto manifest=dir/L"payload.manifest";if(!fs::is_regular_file(manifest)||fs::file_size(manifest)>256*1024||!safeTree(manifest))return fail("Missing payload manifest");
  if(!manifestHash.empty()&&sha256(manifest)!=manifestHash)return fail("Manifest digest mismatch");
  std::ifstream in(manifest,std::ios::binary);std::string line;std::getline(in,line);if(line!="BANAPIG-PAYLOAD-2")return fail("Unsupported payload format");
  std::getline(in,line);if(line!="version\t"+version)return fail("Payload version mismatch");
  std::set<std::string> expected;uint64_t total=0;
  while(std::getline(in,line)){
   auto a=line.find('\t'),b=line.find('\t',a==std::string::npos?a:a+1);if(a!=64||b==std::string::npos)return fail("Invalid manifest entry");
   auto hash=line.substr(0,a),size=line.substr(a+1,b-a-1),name=line.substr(b+1);if(!safePath(name)||name=="payload.manifest"||!std::regex_match(hash,std::regex("[0-9a-f]{64}"))||!std::regex_match(size,std::regex("[0-9]{1,10}")))return fail("Invalid manifest path/digest");
   auto lower=name;for(auto&c:lower)c=char(tolower(c));if(!expected.insert(lower).second||expected.size()>512)return fail("Duplicate/excess payload files");
   auto count=std::stoull(size);total+=count;if(count>256ULL*1024*1024||total>512ULL*1024*1024)return fail("Payload exceeds limit");
   auto path=dir/fs::path(name);if(!safeTree(path)||!fs::is_regular_file(path)||fs::file_size(path)!=count||sha256(path)!=hash)return fail("Payload file integrity mismatch");
  }
  for(const auto& e:fs::recursive_directory_iterator(dir)){
   if(!safeTree(e.path()))return fail("Payload contains reparse point");
   if(e.is_directory())continue;if(!e.is_regular_file())return fail("Special payload file");
   auto relative=fs::relative(e.path(),dir).generic_string();for(auto&c:relative)c=char(tolower(c));
   if(relative!="payload.manifest"&&!expected.contains(relative))return fail("Unexpected payload file");
  }
  for(auto required:{"banapig.exe","qt6core.dll","platforms/qwindows.dll","qt.conf","cores/mihomo.exe"})if(!expected.contains(required))return fail("Incomplete application payload");
  if(!expected.contains("banapigtunservice.exe")||!expected.contains("banapigwireguard.exe"))return fail("Incomplete helper roles");
  return {};
 }catch(...){return fail("Cannot validate application payload");}
}
fs::path ownExecutable(){std::vector<wchar_t>b(32768);auto n=GetModuleFileNameW(nullptr,b.data(),DWORD(b.size()));return n&&n<b.size()?fs::path(std::wstring(b.data(),n)):fs::path{};}
fs::path managedRoot(const fs::path& exe){auto version=exe.parent_path();auto versions=version.parent_path();if(exe.filename()==L"Banapig.exe"&&versions.filename()==L"versions"&&validVersion(version.filename().string()))return versions.parent_path();return {};}
}

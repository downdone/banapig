// CONTRACT owner=platform layer=platform
// invariant: complete manifest binds every payload file; no filesystem redirection
// forbidden: trust ZIP paths, unchecked sizes, extra files or symlink traversal
// lifecycle: bounded worker and bootstrap validation before publish/launch
// tests: managed_install_tests, version_gc_tests
// spec: docs/design/managed-installation-update.md
#include "Native.h"
#include <bcrypt.h>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <array>
#include <cstdio>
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
bool versionLess(const std::string& left,const std::string& right) {
    if (!validVersion(left)||!validVersion(right)) return false;
    std::array<int,3> a{},b{};
    std::sscanf(left.c_str(),"%d.%d.%d",&a[0],&a[1],&a[2]);
    std::sscanf(right.c_str(),"%d.%d.%d",&b[0],&b[1],&b[2]);
    return a<b;
}
std::string sha256Handle(HANDLE file,const std::function<bool()>& cancelled) {
    LARGE_INTEGER start{};
    if (!SetFilePointerEx(file,start,nullptr,FILE_BEGIN)) return {};
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
    if (BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0) return {};
    DWORD size=0,got=0;std::string result;
    if (BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof(size),&got,0)>=0) {
        std::vector<unsigned char> object(size);std::array<unsigned char,32> digest{};
        if (BCryptCreateHash(alg,&hash,object.data(),size,nullptr,0,0)>=0) {
            std::array<unsigned char,65536> buffer{};bool okay=true;
            for (;;) {
                if (cancelled && cancelled()) { okay=false;break; }
                DWORD count=0;
                if (!ReadFile(file,buffer.data(),DWORD(buffer.size()),&count,nullptr)) { okay=false;break; }
                if (!count) break;
                if (BCryptHashData(hash,buffer.data(),count,0)<0) { okay=false;break; }
            }
            if (okay && BCryptFinishHash(hash,digest.data(),DWORD(digest.size()),0)>=0) {
                static const char* hex="0123456789abcdef";
                for (auto byte:digest) { result+=hex[byte>>4];result+=hex[byte&15]; }
            }
            BCryptDestroyHash(hash);
        }
    }
    BCryptCloseAlgorithmProvider(alg,0);return result;
}
std::string sha256(const fs::path& file) {
    if (!safeTree(file)) return {};
    HANDLE input=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if (input==INVALID_HANDLE_VALUE) return {};
    BY_HANDLE_FILE_INFORMATION info{};
    const auto result=GetFileInformationByHandle(input,&info) && !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ? sha256Handle(input) : std::string{};
    CloseHandle(input);return result;
}
Outcome payloadEntries(const fs::path& dir,const std::string& version,std::vector<Entry>& entries) {
    entries.clear();
    try {
        if (!validVersion(version)||!safeTree(dir)||!fs::is_directory(dir)) return fail("Invalid payload directory/version");
        const auto manifest=dir/L"payload.manifest";
        if (!safeTree(manifest)||!fs::is_regular_file(manifest)||fs::file_size(manifest)>256*1024) return fail("Missing payload manifest");
        std::ifstream input(manifest,std::ios::binary);std::string line;
        if (!std::getline(input,line)||line!="BANAPIG-PAYLOAD-2") return fail("Unsupported payload format");
        if (!std::getline(input,line)||line!="version\t"+version) return fail("Payload version mismatch");
        std::set<std::string> names;uint64_t total=0;
        while (std::getline(input,line)) {
            const auto a=line.find('\t'),b=line.find('\t',a==std::string::npos?a:a+1);
            if (a!=64||b==std::string::npos) return fail("Invalid manifest entry");
            const auto digest=line.substr(0,a),size=line.substr(a+1,b-a-1),name=line.substr(b+1);
            auto lower=name;for (auto& c:lower)c=char(tolower(c));
            if (!safePath(name)||lower=="payload.manifest"||!std::regex_match(digest,std::regex("[0-9a-f]{64}"))||!std::regex_match(size,std::regex("[0-9]{1,10}"))) return fail("Invalid manifest path/digest");
            if (!names.insert(lower).second||names.size()>512) return fail("Duplicate/excess payload files");
            const auto count=std::stoull(size);total+=count;
            if (count>256ULL*1024*1024||total>512ULL*1024*1024) return fail("Payload exceeds limit");
            entries.push_back({name,digest,count});
        }
        if (input.bad()) return fail("Cannot read payload manifest");
        for (auto required:{"banapig.exe","qt6core.dll","platforms/qwindows.dll","qt.conf","cores/mihomo.exe","banapigtunservice.exe","banapigwireguard.exe"})
            if (!names.contains(required)) return fail("Incomplete application payload");
        return {};
    } catch (...) { entries.clear();return fail("Cannot read payload manifest"); }
}
Outcome payloadTree(const fs::path& dir,const std::vector<Entry>& entries,bool exactDirectories) {
    try {
        std::set<std::string> files{"payload.manifest"},directories;
        for (const auto& entry:entries) {
            auto name=entry.path;for(auto& c:name)c=char(tolower(c));files.insert(name);
            for(auto parent=fs::path(name).parent_path();!parent.empty();parent=parent.parent_path())directories.insert(parent.generic_string());
        }
        size_t visited=0;
        for (const auto& object:fs::recursive_directory_iterator(dir)) {
            if (++visited>4096||!safeTree(object.path())) return fail("Payload traversal budget or reparse point");
            auto relative=object.path().lexically_relative(dir).generic_string();for(auto& c:relative)c=char(tolower(c));
            if (object.is_directory()) { if(exactDirectories&&!directories.contains(relative))return fail("Unexpected payload directory");continue; }
            if (!object.is_regular_file()||!files.contains(relative)) return fail("Unexpected payload file");
        }
        return {};
    } catch (...) { return fail("Cannot inspect payload tree"); }
}
Outcome verify(const fs::path& dir,const std::string& version,const std::string& manifestHash) {
    try {
        std::vector<Entry> entries;auto parsed=payloadEntries(dir,version,entries);if(!parsed)return parsed;
        if (!manifestHash.empty()&&sha256(dir/L"payload.manifest")!=manifestHash) return fail("Manifest digest mismatch");
        std::set<std::string> expected;
        for (const auto& entry:entries) {
            auto name=entry.path;for(auto& c:name)c=char(tolower(c));expected.insert(name);
            auto file=dir/fs::path(entry.path);
            if (!safeTree(file)||!fs::is_regular_file(file)||fs::file_size(file)!=entry.size||sha256(file)!=entry.sha) return fail("Payload file integrity mismatch");
        }
        auto tree=payloadTree(dir,entries);if(!tree)return tree;
        return {};
    } catch (...) { return fail("Cannot validate application payload"); }
}
fs::path ownExecutable(){std::vector<wchar_t>b(32768);auto n=GetModuleFileNameW(nullptr,b.data(),DWORD(b.size()));return n&&n<b.size()?fs::path(std::wstring(b.data(),n)):fs::path{};}
fs::path managedRoot(const fs::path& exe){auto version=exe.parent_path();auto versions=version.parent_path();if(exe.filename()==L"Banapig.exe"&&versions.filename()==L"versions"&&validVersion(version.filename().string()))return versions.parent_path();return {};}
}

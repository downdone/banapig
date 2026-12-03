#pragma once
// CONTRACT owner=platform layer=platform
// invariant: immutable payloads; only launcher promotes pending; state is atomic and serialized
// forbidden: overwrite active files, follow reparse points, remove user data
// lifecycle: worker transactions and native bootstrap; current-user root
// tests: managed_install_tests, version_gc_tests
// spec: docs/design/managed-installation-update.md
#include <filesystem>
#include <string>
#include <vector>
#include <functional>
namespace banapig::distribution {
namespace fs=std::filesystem;
struct Outcome { bool ok=true; std::string error; explicit operator bool() const { return ok; } };
struct State { std::string active,previous,pending,trial; };
struct Entry { std::string path,sha; uint64_t size=0; };
struct DataRemovalResult { Outcome result; bool changed=false; };
DataRemovalResult removeApplicationData(const fs::path& root,const std::vector<Entry>& entries,const std::function<Outcome()>& guard);
bool validVersion(const std::string& value);
bool safePath(const std::string& value);
bool versionLess(const std::string& left,const std::string& right);
struct VersionReferences { Outcome result; std::vector<fs::path> images; };
using ReferenceQuery = std::function<VersionReferences()>;
VersionReferences versionReferences();
Outcome collectVersions(const fs::path& root,const ReferenceQuery& query={},const std::function<bool()>& cancelled={},std::vector<std::string>* removed=nullptr);
Outcome safeTree(const fs::path& path);
std::string sha256(const fs::path& file);
Outcome verify(const fs::path& directory,const std::string& version,const std::string& manifestHash={});
Outcome readState(const fs::path& root,State& state);
Outcome writeState(const fs::path& root,const State& state);
Outcome stage(const fs::path& root,const fs::path& source,const std::string& version,const std::string& digest,const std::function<bool()>& cancelled={});
Outcome registerVersion(const fs::path& root,const std::string& version,const std::string& digest);
Outcome confirm(const fs::path& root,const std::string& version);
Outcome select(const fs::path& root,std::string& version,bool diagnostic=false,bool preferPending=false);
Outcome cleanup(const fs::path& root,const std::string& product);
Outcome checkIdle(const fs::path& root,bool services=false);
fs::path ownExecutable();
fs::path managedRoot(const fs::path& executable);
int launch(const fs::path& root,const std::vector<std::wstring>& args);
Outcome restartAfter(const fs::path& root,unsigned long pid,const std::vector<std::wstring>& args);
}

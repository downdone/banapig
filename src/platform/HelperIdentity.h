#pragma once
// CONTRACT owner=platform layer=platform
// invariant: only exact current protected service commands are trusted
// forbidden: accept arbitrary sibling EXEs or extra command-line arguments
// lifecycle: names are distribution roles; only current product commands are accepted
// tests: managed_install_tests
// spec: docs/adr/0074-banapig-clean-identity.md
#include <filesystem>
#include <string>
namespace banapig::helperIdentity {
inline constexpr const char* TunExecutable="BanapigTunService.exe";
inline constexpr const char* WireGuardExecutable="BanapigWireGuard.exe";
std::wstring tunCommand(const std::filesystem::path& root);
bool matchesTunCommand(const std::filesystem::path& root,const std::wstring& command);
}

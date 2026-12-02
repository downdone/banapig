// CONTRACT owner=platform layer=platform
// invariant: known config metadata is flushed then atomically replaced under caller mutation lock
// forbidden: arbitrary leaves, reparse traversal, direct-write fallback or user data writes
// lifecycle: install state and confirmed ledger callers validate semantic readback
// tests: managed_install_tests, version_gc_tests
// spec: docs/adr/0078-verified-version-garbage-collection.md
#include "Native.h"
namespace banapig::distribution {
Outcome writeMetadata(const fs::path& root,const std::string& leaf,const std::string& bytes) {
    try {
        if ((leaf!="install-state.ini" && leaf!="confirmed-versions.ini") || bytes.size()>32768) return fail("Invalid metadata transaction");
        if (!safeTree(root/L"config")) return fail("Unsafe metadata directory");
        fs::create_directories(root/L"config");
        auto path=root/L"config"/leaf; auto temp=path; temp.replace_extension(L".tmp");
        if (!safeTree(path)||!safeTree(temp)) return fail("Unsafe metadata file");
        HANDLE output=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (output==INVALID_HANDLE_VALUE) return fail("Cannot write installation metadata");
        DWORD count=0;
        const bool written=WriteFile(output,bytes.data(),DWORD(bytes.size()),&count,nullptr) && count==bytes.size() && FlushFileBuffers(output);
        CloseHandle(output);
        if (!written || !MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return fail("Cannot commit installation metadata");
        return {};
    } catch (...) { return fail("Cannot commit installation metadata"); }
}
}

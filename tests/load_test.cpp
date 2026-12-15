// Run from the folder holding the built DLL, under a compatibility layer that loads AcGenral:
// the game imports the DLL the same way and must get the local copy.
#include <stdio.h>
#include <wchar.h>
#include <windows.h>
extern "C" {
#include <errorrep.h>
}

int main() {
    void* volatile import = reinterpret_cast<void*>(&ReportFault);  // keeps the import from being dropped
    (void)import;
    if (!GetModuleHandleW(L"AcGenral.dll")) {
        printf("load_test: FAILED, the shim was not applied\n");
        return 1;
    }
    wchar_t exe[MAX_PATH], dll[MAX_PATH];
    HMODULE module = GetModuleHandleW(L"faultrep.dll");
    if (!module) {
        printf("load_test: FAILED, faultrep.dll is not imported\n");
        return 1;
    }
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    GetModuleFileNameW(module, dll, MAX_PATH);
    const size_t folder = size_t(wcsrchr(exe, L'\\') - exe) + 1;
    const bool local = _wcsnicmp(exe, dll, folder) == 0;
    printf("load_test: %s (%ls)\n", local ? "ok" : "FAILED", dll);
    return !local;
}

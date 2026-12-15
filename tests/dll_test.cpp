// dll_test <faultrep.dll> <TombRaider.exe>: forwarders against the system DLL, and the build check.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "game.h"
#include "kills.h"
#include "models.h"

static int failures;

static void Check(bool ok, const char* what) {
    if (!ok) {
        printf("%s\n", what);
        failures++;
    }
}

static void Forwarders(const char* path) {
    HMODULE mod = LoadLibraryA(path);
    char system[MAX_PATH];
    GetSystemDirectoryA(system, MAX_PATH);
    strcat(system, "\\faultrep.dll");
    HMODULE real = LoadLibraryA(system);
    Check(mod && real && mod != real, "load");
    if (!mod || !real) return;

    // Every name the system DLL exports must exist here too.
    const BYTE* base = reinterpret_cast<const BYTE*>(real);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
        base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto* exports = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(
        base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress);
    const DWORD* names = reinterpret_cast<const DWORD*>(base + exports->AddressOfNames);
    for (DWORD i = 0; i < exports->NumberOfNames; i++) {
        const char* name = reinterpret_cast<const char*>(base + names[i]);
        if (!GetProcAddress(mod, name)) {
            printf("missing export %s\n", name);
            failures++;
        }
    }

    for (WORD ordinal = 1; ordinal <= 2; ordinal++)
        Check(GetProcAddress(mod, MAKEINTRESOURCEA(ordinal)) != nullptr, "missing ordinal export");

    // A harmless export with arguments and a result, to see both pass through the forwarder.
    using ClassFn = HRESULT(WINAPI*)(const GUID&, const GUID&, void**);
    auto get = [](HMODULE from) {
        return reinterpret_cast<ClassFn>(reinterpret_cast<void*>(GetProcAddress(from, "DllGetClassObject")));
    };
    if (!get(mod) || !get(real)) return;
    const GUID unknown = {1, 2, 3, {4}};
    void *mine = nullptr, *theirs = nullptr;
    const HRESULT expected = get(real)(unknown, unknown, &theirs);
    Check(FAILED(expected) && get(mod)(unknown, unknown, &mine) == expected, "forwarded call");
}

// Flips one byte the kill feature depends on and expects kills::Matches to notice.
static void KillsRejects(BYTE* base, uint32_t rva, const char* what) {
    DWORD old, restored;
    VirtualProtect(base + rva, 1, PAGE_EXECUTE_READWRITE, &old);
    base[rva] ^= 1;
    Check(!kills::Matches(base), what);
    base[rva] ^= 1;
    VirtualProtect(base + rva, 1, old, &restored);
    Check(kills::Matches(base), "restored kill entry rejected");
}

static void BuildCheck(const char* exe) {
    HMODULE image = LoadLibraryExA(exe, nullptr, DONT_RESOLVE_DLL_REFERENCES);
    Check(image != nullptr, "cannot map the game exe");
    if (!image) return;
    BYTE* base = reinterpret_cast<BYTE*>(image);
    Check(game::Matches(base), "installed exe not recognised");
    Check(models::Matches(base), "installed exe model entry points not recognised");
    Check(kills::Matches(base), "installed exe kill entry points not recognised");
    const uint32_t killRvas[] = {0x2f3240, 0xdd8d0, 0x33f340, 0x1d7270, 0x1c17c0, 0x13ff90,
#ifdef TRCOOP_DEV
                                 0x1d88f0,
#endif
                                 0x97c550, 0x97c554, 0x97c558, 0x97c55c};
    for (uint32_t rva : killRvas) KillsRejects(base, rva, "changed kill entry accepted");
    DWORD old;
    VirtualProtect(base + 0x3203c0, 1, PAGE_EXECUTE_READWRITE, &old);
    base[0x3203c0] ^= 1;
    Check(!models::Matches(base), "changed model birth entry accepted");
    base[0x3203c0] ^= 1;
    DWORD restored;
    VirtualProtect(base + 0x3203c0, 1, old, &restored);
    Check(models::Matches(base), "restored model birth entry rejected");
    VirtualProtect(base + 0x313d30, 1, PAGE_EXECUTE_READWRITE, &old);
    base[0x313d30] ^= 1;
    Check(!models::Matches(base), "changed trigger removal entry accepted");
    base[0x313d30] ^= 1;
    VirtualProtect(base + 0x313d30, 1, old, &restored);
    VirtualProtect(base + 0x97c524, sizeof(uintptr_t), PAGE_READWRITE, &old);
    auto* removal = reinterpret_cast<uintptr_t*>(base + 0x97c524);
    const uintptr_t savedRemoval = *removal;
    *removal = 0;
    Check(!models::Matches(base), "changed removal callback table accepted");
    *removal = savedRemoval;
    VirtualProtect(base + 0x97c524, sizeof(uintptr_t), old, &restored);
    Check(models::Matches(base), "restored removal callback table rejected");
    VirtualProtect(base + 0x33fab2, 1, PAGE_EXECUTE_READWRITE, &old);
    base[0x33fab2] ^= 1;
    Check(!game::Matches(base), "changed base-area layout accepted");
    base[0x33fab2] ^= 1;
    DWORD unused;
    VirtualProtect(base + 0x33fab2, 1, old, &unused);
    Check(game::Matches(base), "restored base-area layout rejected");
    VirtualProtect(base + 0x43AE2F, 1, PAGE_EXECUTE_READWRITE, &old);
    base[0x43AE2F] ^= 1;
    Check(!game::Matches(base), "changed exe accepted");
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    Forwarders(argv[1]);
    BuildCheck(argv[2]);
    printf("dll_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

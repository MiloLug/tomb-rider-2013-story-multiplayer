// dll_test <faultrep.dll> <TombRaider.exe>: forwarders against the system DLL, and the build check.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "engine/game.h"
#include "features/costumes.h"
#include "features/hair.h"
#include "features/items.h"
#include "features/mesh_repair.h"
#include "features/scene_libraries.h"
#include "features/models.h"
#include "features/npcs.h"
#include "features/scenes.h"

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

// Flips one byte a feature depends on and expects its build check to notice.
static void Rejects(bool (*matches)(const uint8_t*), BYTE* base, uint32_t rva) {
    DWORD old, restored;
    VirtualProtect(base + rva, 1, PAGE_EXECUTE_READWRITE, &old);
    base[rva] ^= 1;
    const bool accepted = matches(base);
    base[rva] ^= 1;
    VirtualProtect(base + rva, 1, old, &restored);
    if (accepted || !matches(base)) {
        printf("entry %08x: change accepted or original rejected\n", rva);
        failures++;
    }
}

static void BuildCheck(const char* exe) {
    HMODULE image = LoadLibraryExA(exe, nullptr, DONT_RESOLVE_DLL_REFERENCES);
    Check(image != nullptr, "cannot map the game exe");
    if (!image) return;
    BYTE* base = reinterpret_cast<BYTE*>(image);
    Check(game::Matches(base), "installed exe not recognised");
    Check(models::Matches(base), "installed exe model entry points not recognised");
    Check(npcs::Matches(base), "installed exe NPC entry points not recognised");
    const uint32_t npcEntries[] = {0x2f3240, 0xdd8d0, 0x1d8770, 0x3ae370, 0x5393b0, 0x1d7270, 0x1c17c0, 0x1d7420, 0x2f96c0, 0x1c8f80,
                                   0x1cfae0, 0x48ddc0, 0x2f5760, 0x2f50c0, 0x2f10d0, 0x1137d0, 0x13ff90};
    for (uint32_t rva : npcEntries) Rejects(npcs::Matches, base, rva);
    Check(scenes::Matches(base), "installed exe scene entry points not recognised");
    const uint32_t sceneEntries[] = {0x6df160, 0x6f2c30, 0x2c4720, 0x195a90, 0x2f0b20, 0x190180, 0x196280, 0x342650, 0x342700,
                                     0x342950, 0x32a0a0, 0x32aa10, 0x535350, 0x58e9c0, 0x4ba410, 0x4b5530, 0x4b8870,
                                     0x9a1c98, 0x989094, 0x988344, 0x988fd8, 0x115be0, 0x117550, 0x2f7880, 0x2f97d0, 0x2f50c0,
                                     0x322790, 0x322ba0, 0x323060, 0x322e90, 0x316ad0, 0x33fd30, 0x2f0d50, 0x2f3450,
                                     0x2962b0, 0x1d55e0, 0x9646a8, 0x9646ac, 0x113480, 0x2eef70};
    for (uint32_t rva : sceneEntries) Rejects(scenes::Matches, base, rva);
    Check(items::Matches(base), "installed exe item entry points not recognised");
    const uint32_t itemEntries[] = {0x43fcf0, 0x4474a0, 0x44d600, 0x56df00, 0x574730, 0x56fba0, 0x4aeb30, 0x987afc};
    for (uint32_t rva : itemEntries) Rejects(items::Matches, base, rva);
    Check(mesh_repair::Matches(base), "installed exe collision mesh entry points not recognised");
    const uint32_t meshEntries[] = {0x28fcf0, 0x28f500, 0x28c300, 0x9762f4, 0x976304, 0x976314};
    for (uint32_t rva : meshEntries) Rejects(mesh_repair::Matches, base, rva);
    Check(hair::MatchesDelete(base), "installed exe deletion of drawn meshes not recognised");
    const uint32_t deleteEntries[] = {0x219810, 0x218bb6, 0x2e61e0, 0x96f818, 0x96f84c};
    for (uint32_t rva : deleteEntries) Rejects(hair::MatchesDelete, base, rva);
    Check(scene_libraries::Matches(base), "installed exe resource counts not recognised");
    const uint32_t countEntries[] = {0x28d180, 0x291870, 0x293490};
    for (uint32_t rva : countEntries) Rejects(scene_libraries::Matches, base, rva);
    // Another type of data has a table of the same functions. A table's run-time type stands in front of its first slot.
    const uintptr_t locator = *reinterpret_cast<const uintptr_t*>(base + 0x9762f4 - 0x10);
    const uintptr_t type = *reinterpret_cast<const uintptr_t*>(locator + 12);
    Check(strstr(reinterpret_cast<const char*>(type + 8), "CollisionMesh") != nullptr, "the slots belong to another type");
    Check(costumes::Matches(base), "installed exe costume entry points not recognised");
    const uint32_t costumeEntries[] = {0x3485b0, 0x348620, 0x3485a0, 0x330140, 0x32e9e5, 0x3c9e90, 0x3c9d50, 0x1c8f80, 0x1cfae0, 0x1d55e0};
    for (uint32_t rva : costumeEntries) Rejects(costumes::Matches, base, rva);
    const uint32_t gearEntries[] = {0x2f49f0, 0x2f9140, 0x2fee00, 0x2f99f0, 0x22afc0, 0x23b040, 0x23b046, 0x1223c0, 0x118f10, 0x241af0};
    for (uint32_t rva : gearEntries) Rejects(models::Matches, base, rva);
    Rejects(models::Matches, base, 0x3485b0);
    Rejects(models::Matches, base, 0x2fe2a0);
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

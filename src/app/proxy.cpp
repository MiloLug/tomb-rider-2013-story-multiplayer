// Loaded as faultrep.dll from the game folder: forwards to the system DLL and hooks the game's tick.
// Not version.dll or winmm.dll: a Windows compatibility shim on TombRaider.exe loads the system
// copies of those before the game's imports are bound.
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "features/hair.h"
#include "features/items.h"
#include "features/mesh_repair.h"
#include "platform/log.h"
#include "app/mod.h"
#include "features/scenes.h"
#ifdef TRCOOP_AUTOTEST
#include "selftest/background.h"
#include "selftest/crash.h"
#include "selftest/selftest.h"
#endif

// Index, stub name, name in the system DLL. The first column is the FORWARD index.
#define FAULTREP_EXPORTS(X)                                                                          \
    X(0, ordinal1, MAKEINTRESOURCEA(1))                                                              \
    X(1, ordinal2, MAKEINTRESOURCEA(2))                                                              \
    X(2, BasepReportFault, "BasepReportFault")                                                       \
    X(3, CheckForReadOnlyResourceFilter, "CheckForReadOnlyResourceFilter")                           \
    X(4, CheckPerUserCrossProcessThrottle, "CheckPerUserCrossProcessThrottle")                       \
    X(5, DllCanUnloadNow, "DllCanUnloadNow")                                                         \
    X(6, DllGetClassObject, "DllGetClassObject")                                                     \
    X(7, UpdatePerUserLastCrossProcessCollectionTime, "UpdatePerUserLastCrossProcessCollectionTime") \
    X(8, AddERExcludedApplicationA, "AddERExcludedApplicationA")                                     \
    X(9, AddERExcludedApplicationW, "AddERExcludedApplicationW")                                     \
    X(10, CancelHangReporting, "CancelHangReporting")                                                \
    X(11, ReportCoreHang, "ReportCoreHang")                                                          \
    X(12, ReportFault, "ReportFault")                                                                \
    X(13, ReportHang, "ReportHang")                                                                  \
    X(14, WerReportHang, "WerReportHang")                                                            \
    X(15, WerpGetDebugger, "WerpGetDebugger")                                                        \
    X(16, WerpInitiateCrashReporting, "WerpInitiateCrashReporting")                                  \
    X(17, WerpLaunchAeDebug, "WerpLaunchAeDebug")

extern "C" __attribute__((used)) FARPROC g_real[18] = {};

// A bare jump keeps the caller's arguments and calling convention, so no signature is needed.
#define FORWARD(index, name, source) \
    extern "C" __attribute__((naked)) void forward_##name() { __asm__("jmpl *_g_real+4*" #index); }
FAULTREP_EXPORTS(FORWARD)
#undef FORWARD

namespace {

void LoadReal() {
    wchar_t path[MAX_PATH];
    const UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n + 14 >= MAX_PATH) return;
    wcscat(path, L"\\faultrep.dll");
    HMODULE real = LoadLibraryW(path);
    if (!real) return;
#define RESOLVE(index, name, source) g_real[index] = GetProcAddress(real, source);
    FAULTREP_EXPORTS(RESOLVE)
#undef RESOLVE
}

using RunCallbacksFn = void (*)();
RunCallbacksFn g_runCallbacks;

void TickedRunCallbacks() {
    g_runCallbacks();
    static bool inside = false;  // the mod's own window calls must not tick it again
    if (inside) return;
    inside = true;
    mod::Tick();
    inside = false;
}

bool HookImport(const char* dllName, const char* function, void* replacement, void** original) {
    auto* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;
    for (auto* dll = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); dll->Name; dll++) {
        if (_stricmp(reinterpret_cast<char*>(base + dll->Name), dllName) || !dll->OriginalFirstThunk) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + dll->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + dll->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto* name = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (strcmp(reinterpret_cast<const char*>(name->Name), function)) continue;
            DWORD old;
            if (!VirtualProtect(slots, sizeof *slots, PAGE_READWRITE, &old)) return false;
            *original = reinterpret_cast<void*>(slots->u1.Function);
            slots->u1.Function = reinterpret_cast<ULONG_PTR>(replacement);
            VirtualProtect(slots, sizeof *slots, old, &old);
            return true;
        }
    }
    return false;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        LoadReal();
        LogOpen(module);
        mesh_repair::Install();
        hair::Install();
        scenes::Install();
        items::Install();
#ifdef TRCOOP_AUTOTEST
        selftest::Open(module);
        background::Install();
        crash::Install();
#endif
        const bool hooked = HookImport("steam_api.dll", "SteamAPI_RunCallbacks",
                                       reinterpret_cast<void*>(&TickedRunCallbacks),
                                       reinterpret_cast<void**>(&g_runCallbacks));
        Log("load: %s", hooked ? "tick hooked" : "no SteamAPI_RunCallbacks import, mod idle");
    }
    return TRUE;
}

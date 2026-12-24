// Read-only live validation of the SAME reader used by the DLL. No injection or writes.
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include "engine/game.h"
#include "core/animation_capture.h"

int main() {
    DWORD pid = 0;
    HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (list == INVALID_HANDLE_VALUE) return 2;
    PROCESSENTRY32W process{}; process.dwSize = sizeof process;
    if (Process32FirstW(list, &process)) do {
        if (_wcsicmp(process.szExeFile, L"TombRaider.exe") == 0) { pid = process.th32ProcessID; break; }
    } while (Process32NextW(list, &process));
    CloseHandle(list);
    if (!pid) { puts("capture_probe: game not running/visible"); return 2; }
    list = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (list == INVALID_HANDLE_VALUE) { printf("module snapshot failed: %lu\n", GetLastError()); return 2; }
    MODULEENTRY32W module{}; module.dwSize = sizeof module;
    bool found = false;
    if (Module32FirstW(list, &module)) do {
        if (_wcsicmp(module.szModule, L"TombRaider.exe") == 0) { found = true; break; }
    } while (Module32NextW(list, &module));
    CloseHandle(list);
    if (!found) { puts("capture_probe: no game module"); return 2; }
    HMODULE image = LoadLibraryExW(module.szExePath, nullptr, DONT_RESOLVE_DLL_REFERENCES);
    const bool known = image && game::Matches(reinterpret_cast<const uint8_t*>(image));
    if (image) FreeLibrary(image);
    if (!known) { puts("capture_probe: unsupported executable/layout"); return 2; }
    HANDLE target = OpenProcess(PROCESS_VM_READ, FALSE, pid);
    if (!target) { printf("OpenProcess failed: %lu\n", GetLastError()); return 2; }
    coop::Snapshot s;
    game::CaptureInfo info;
    const auto reader = [](void* ctx, uint32_t address, void* dst, size_t size) {
        SIZE_T got = 0;
        return ReadProcessMemory(static_cast<HANDLE>(ctx), reinterpret_cast<void*>(uintptr_t(address)),
                                 dst, size, &got) && got == size;
    };
    const bool ok = game::Capture(reader, target, uint32_t(reinterpret_cast<uintptr_t>(module.modBaseAddr)), &s, &info);
    if (ok) {
        animation::Frame frame;
        const char* reason = "";
        const bool pose = animation::Capture(reader, target, uint32_t(reinterpret_cast<uintptr_t>(module.modBaseAddr)), s, frame, &reason);
        printf("animation_probe: %s (%s), object %u model %u bones %u\n", pose ? "ok" : "unavailable", reason,
               frame.object, frame.model, frame.count);
    }
    CloseHandle(target);
    printf("capture_probe: %s read-failure 0x%08x main %u levelDone %u mode %u\n",
           info.reason, info.failedAddress, info.mainState, info.levelDone, info.mode);
    if (ok) printf("area %s instance %u flags %u XYZ %.3f %.3f %.3f yaw %.3f checkpoint %d:%d\n",
                   s.area, s.instance, s.flags, s.position[0], s.position[1], s.position[2],
                   s.yaw, s.checkpointUnit, s.checkpoint);
    return ok ? 0 : 1;
}

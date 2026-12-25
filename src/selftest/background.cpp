#include "selftest/background.h"

#include <windows.h>

#include <initializer_list>

#include "engine/engine.h"
#include "platform/log.h"
#include "selftest/selftest.h"

namespace background {
namespace {

using namespace engine;

constexpr int kWidth = 1280, kHeight = 720;  // the game draws in the window's size, whatever its settings say
bool g_on;

HWND Window() { return reinterpret_cast<HWND>(uintptr_t(Get<uint32_t>(Base() + at::kWindow))); }

void Fit(int& w, int& h) { if (w > kWidth || h > kHeight) { w = kWidth; h = kHeight; } }

// The game suspends itself while this is not its own window.
HWND WINAPI Foreground() { return Window() ? Window() : GetForegroundWindow(); }
BOOL WINAPI ToForeground(HWND) { return TRUE; }
HWND WINAPI Activate(HWND) { return nullptr; }
HWND WINAPI Create(DWORD extended, LPCWSTR type, LPCWSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE instance, LPVOID data) {
    Fit(w, h);
    HWND window = CreateWindowExW(extended | WS_EX_NOACTIVATE, type, title, style & ~WS_VISIBLE, x, y, w, h, parent, menu, instance, data);
    if (window && (style & WS_VISIBLE)) SetWindowPos(window, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    return window;
}
BOOL WINAPI Place(HWND window, HWND, int x, int y, int w, int h, UINT flags) {
    Fit(w, h);
    return SetWindowPos(window, HWND_BOTTOM, x, y, w, h, (flags & ~SWP_NOZORDER) | SWP_NOACTIVATE);
}
BOOL WINAPI Show(HWND window, int how) {
    if (how == SW_HIDE) return ShowWindow(window, how);
    MONITORINFO monitor{sizeof(MONITORINFO), {}, {}, 0};
    if (how == SW_MAXIMIZE && GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) {
        const RECT& r = monitor.rcMonitor;
        return Place(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_SHOWWINDOW);
    }
    return SetWindowPos(window, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
BOOL WINAPI Restore(HWND window, const WINDOWPLACEMENT* at) {
    const RECT& r = at->rcNormalPosition;
    return Place(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_SHOWWINDOW);
}
BOOL WINAPI MoveCursor(int, int) { return TRUE; }
BOOL WINAPI Clip(const RECT*) { return TRUE; }
int WINAPI Cursor(BOOL show) { return show ? 0 : -1; }

bool Replace(uint32_t slot, const char* name, void* replacement) {
    void* original = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), name));
    auto* entry = reinterpret_cast<void**>(Base() + slot);
    DWORD old;
    if (!original || *entry != original || !VirtualProtect(entry, sizeof *entry, PAGE_READWRITE, &old)) {
        Log("background: %s is not where it was expected", name);
        return false;
    }
    *entry = replacement;
    VirtualProtect(entry, sizeof *entry, old, &old);
    return true;
}

}  // namespace

void Install() {
    if (!selftest::Option("background", 0)) return;
    const struct { uint32_t slot; const char* name; void* replacement; } calls[] = {
        {slot::kGetForegroundWindow, "GetForegroundWindow", reinterpret_cast<void*>(&Foreground)},
        {slot::kSetForegroundWindow, "SetForegroundWindow", reinterpret_cast<void*>(&ToForeground)},
        {slot::kSetActiveWindow, "SetActiveWindow", reinterpret_cast<void*>(&Activate)},
        {slot::kSetFocus, "SetFocus", reinterpret_cast<void*>(&Activate)},
        {slot::kCreateWindow, "CreateWindowExW", reinterpret_cast<void*>(&Create)},
        {slot::kSetWindowPos, "SetWindowPos", reinterpret_cast<void*>(&Place)},
        {slot::kSetWindowPlacement, "SetWindowPlacement", reinterpret_cast<void*>(&Restore)},
        {slot::kShowWindow, "ShowWindow", reinterpret_cast<void*>(&Show)},
        {slot::kSetCursorPos, "SetCursorPos", reinterpret_cast<void*>(&MoveCursor)},
        {slot::kClipCursor, "ClipCursor", reinterpret_cast<void*>(&Clip)},
        {slot::kShowCursor, "ShowCursor", reinterpret_cast<void*>(&Cursor)},
    };
    g_on = true;
    for (const auto& c : calls) g_on &= Replace(c.slot, c.name, c.replacement);
    Log("background: %s", g_on ? "on" : "not possible, the test needs the window in front");
}
bool On() { return g_on; }
void Mute() {
    if (!g_on || !Get<uint32_t>(Get<uint32_t>(Base() + at::kSound) + 0x2c)) return;
    for (const auto& volume : {fn::MusicVolume, fn::EffectsVolume, fn::SpeechVolume}) volume(0);
}

}  // namespace background

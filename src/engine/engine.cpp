#include "engine/engine.h"

namespace engine {

uintptr_t LaraPlayer() {
    const uintptr_t manager = Get<uint32_t>(Base() + 0x20c96d8);
    const uintptr_t array = Get<uint32_t>(manager ? manager + 8 : 0);
    return Get<uint32_t>(array);
}

uintptr_t LaraInstance() {
    const uintptr_t player = LaraPlayer();
    const uintptr_t instance = Get<uint32_t>(player ? player + 0x230c : 0);
    return instance && (Get<uint16_t>(instance + 0x5e) & kPlayer) ? instance : 0;
}

uintptr_t FindInstance(uint32_t id) { return Function<uintptr_t (__cdecl*)(int)>(0x2f3240)(int(id)); }

uintptr_t Health(uintptr_t instance) { return Function<uintptr_t (__cdecl*)(uintptr_t)>(0xdd8d0)(instance); }

void Place(uintptr_t instance, Vector to) { Function<void (__thiscall*)(void*, Vector*)>(0x2f96c0)(reinterpret_cast<void*>(instance), &to); }

void KeepFromSave(uintptr_t instance) {
    // SAVE_WhatShouldSave skips objects with this bit.
    const uintptr_t component = Function<uintptr_t (__thiscall*)(void*)>(0x2f50c0)(reinterpret_cast<void*>(instance));
    if (component) *reinterpret_cast<uint32_t*>(component + 0x38) |= 0x400;
}

uint8_t* KeptSave(size_t& size) {
    const uintptr_t save = Get<uint32_t>(Base() + 0x1cdec40);
    size = save ? Get<uint32_t>(save + 0x2148) : 0;
    if (size > 1294000) size = 0;
    return reinterpret_cast<uint8_t*>(save + 0x214c);
}
void WriteSaveAgain() {
    if (const uintptr_t manager = Get<uint32_t>(Base() + 0x1ddbc2c)) Function<void (__thiscall*)(uintptr_t, bool)>(0x33fd30)(manager, true);
}
bool SceneRuns() { return Function<bool (__cdecl*)()>(0x1137d0)(); }
uintptr_t SceneHandler() { return Get<uint32_t>(Base() + 0x1ddbf7c); }
bool SceneIsRead(uintptr_t handler) { return handler && Get<uint8_t>(handler + 0xf8); }
bool SceneTakesPlayer(uintptr_t handler) {
    return Function<bool (__thiscall*)(uintptr_t)>(0x115be0)(handler) || (Get<int>(handler + 0x6c) && Get<uint8_t>(handler + 0x114));
}

void CallEveryUpdate(Callback& callback) { Function<void (__thiscall*)(Callback*)>(0x13ff90)(&callback); }

bool KnownObject(uint32_t id) {
    const uintptr_t manager = Get<uint32_t>(Base() + 0x11e1ed8);
    const uintptr_t list = Get<uint32_t>(manager ? manager + 0x14 : 0);
    return id && id <= Get<uint32_t>(list) && Get<uint32_t>(list + 4 + id * 4);
}

bool SwapSlot(uint32_t slotRva, uint32_t expectedRva, void* replacement) {
    auto* entry = reinterpret_cast<void* volatile*>(Base() + slotRva);
    void* expected = reinterpret_cast<void*>(Base() + expectedRva);
    if (*entry != expected) return false;
    DWORD protection;
    if (!VirtualProtect(const_cast<void**>(entry), sizeof(void*), PAGE_READWRITE, &protection)) return false;
    const void* previous = InterlockedCompareExchangePointer(entry, replacement, expected);
    DWORD ignored;
    VirtualProtect(const_cast<void**>(entry), sizeof(void*), protection, &ignored);
    return previous == expected;
}

}  // namespace engine

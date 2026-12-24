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

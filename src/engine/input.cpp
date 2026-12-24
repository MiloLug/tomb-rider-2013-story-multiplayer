#include "engine/input.h"

namespace engine {

uintptr_t Controller() {
    const uintptr_t player = LaraPlayer();
    return Get<uint32_t>(player ? player + 0x2338 : 0);
}

bool WalkingLocked() {
    constexpr uint32_t kMoveRate = 205;
    const uintptr_t player = LaraPlayer(), control = Get<uint32_t>(player ? player + 0x2330 : 0);
    if (control && !Get<uint8_t>(control)) return true;
    if (const uintptr_t c = Controller(); c && !(Get<uint8_t>(c + 0x30 + kMoveRate * 0x40 + 0x34) & 2)) return true;
    // Each group of actions is open (negative), or closed but for one action.
    const uintptr_t results = Get<uint32_t>(Get<uint32_t>(Get<uint32_t>(Base() + 0x107fa14) + 0x94));
    const uint32_t group = Get<uint32_t>(results ? results + kMoveRate * 0xd0 + 0x94 : 0);
    const int allowed = results && group < 21 ? Get<int>(Base() + 0x107fa38 + group * 4) : -1;
    return allowed >= 0 && allowed != int(kMoveRate);
}

void TakeControls(uintptr_t controller, bool take) {
    auto enable = Function<void (__thiscall*)(void*, int)>(0x32aa10), disable = Function<void (__thiscall*)(void*, int)>(0x32a0a0);
    void* c = reinterpret_cast<void*>(controller);
    if (take) { enable(c, kNetworkSource); disable(c, kOwnDevice); }
    else { disable(c, kNetworkSource); enable(c, kOwnDevice); }
}

void SetAnalog(uintptr_t controller, int action, float value) {
    Function<void (__thiscall*)(void*, int, int, float)>(0x342700)(reinterpret_cast<void*>(controller), kNetworkSource, action, value);
}

void SetDirection(uintptr_t controller, int action, Vector direction) {
    Function<void (__thiscall*)(void*, int, int, Vector*, bool)>(0x342950)(reinterpret_cast<void*>(controller), kNetworkSource, action, &direction, false);
}

void SetPressed(uintptr_t controller, int action, bool down) {
    Function<void (__thiscall*)(void*, int, int, bool)>(0x342650)(reinterpret_cast<void*>(controller), kNetworkSource, action, down);
}

}  // namespace engine

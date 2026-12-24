#include "engine/input.h"

namespace engine {

uintptr_t Controller() {
    const uintptr_t player = LaraPlayer();
    return Get<uint32_t>(player ? player + 0x2338 : 0);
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

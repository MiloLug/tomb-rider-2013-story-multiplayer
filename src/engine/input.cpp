#include "engine/input.h"

namespace engine {

uintptr_t Controller() {
    // When a level goes, the player still names a controller that is freed.
    if (Get<uint32_t>(Base() + at::kMainState) != 1) return 0;
    const uintptr_t player = LaraPlayer();
    return Get<uint32_t>(player ? player + 0x2338 : 0);
}

bool WalkingLocked() {
    constexpr uint32_t kMoveRate = 205;
    const uintptr_t player = LaraPlayer(), control = Get<uint32_t>(player ? player + 0x2330 : 0);
    if (control && !Get<uint8_t>(control)) return true;
    if (const uintptr_t c = Controller(); c && !(Get<uint8_t>(c + 0x30 + kMoveRate * 0x40 + 0x34) & 2)) return true;
    // Each group of actions is open (negative), or closed but for one action.
    const uintptr_t results = Get<uint32_t>(Get<uint32_t>(Get<uint32_t>(Base() + at::kInput) + 0x94));
    const uint32_t group = Get<uint32_t>(results ? results + kMoveRate * 0xd0 + 0x94 : 0);
    const int allowed = results && group < 21 ? Get<int>(Base() + at::kActionLimits + group * 4) : -1;
    return allowed >= 0 && allowed != int(kMoveRate);
}

void TakeControls(uintptr_t controller, bool take) {
    if (take) { fn::SourceOn(controller, kNetworkSource); fn::SourceOff(controller, kOwnDevice); }
    else { fn::SourceOff(controller, kNetworkSource); fn::SourceOn(controller, kOwnDevice); }
}

void SetAnalog(uintptr_t controller, int action, float value) {
    fn::PushAction(controller, kNetworkSource, action, value);
}

void SetDirection(uintptr_t controller, int action, Vector direction) {
    fn::PointAction(controller, kNetworkSource, action, &direction, false);
}

void SetPressed(uintptr_t controller, int action, bool down) {
    fn::PressAction(controller, kNetworkSource, action, down);
}

}  // namespace engine

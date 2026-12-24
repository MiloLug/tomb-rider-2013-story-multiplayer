#pragma once
#include "engine/engine.h"

// The controller object the game reads the player's actions from. It mixes several sources; one of them can stand in for
// the player's own device.
namespace engine {

constexpr int kOwnDevice = 0, kNetworkSource = 2;

uintptr_t Controller();  // 0 outside gameplay
bool WalkingLocked();    // the level's script has switched off walking, or all input
// Lets the network source act in place of the own device, or gives the device back.
void TakeControls(uintptr_t controller, bool take);
void SetAnalog(uintptr_t controller, int action, float value);
void SetDirection(uintptr_t controller, int action, Vector direction);
// SetAnalog also writes the pressed state, so this goes last.
void SetPressed(uintptr_t controller, int action, bool down);

}  // namespace engine

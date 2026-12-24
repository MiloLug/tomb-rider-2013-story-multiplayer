#pragma once
#include <stdint.h>
#include "core/world.h"

namespace mod {

// One step of the mod, on the game's thread that pumps Steam callbacks.
void Tick();

#ifdef TRCOOP_DEV
// What the F10 and F11 keys do; the in-game self-test calls them too.
void SetModels(bool on);
void SetPreview(bool on);
#endif

#ifdef TRCOOP_AUTOTEST
// For the in-game self-test: the state the mod runs on, and a simulated friend in place of a Steam one.
coop::World& World();
const coop::Snapshot& Local();
void ConnectSimulated(bool decides);
void DisconnectSimulated();
#endif

}  // namespace mod

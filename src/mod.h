#pragma once

namespace mod {

// One step of the mod, on the game's thread that pumps Steam callbacks.
void Tick();

#ifdef TRCOOP_DEV
// What the F10 and F11 keys do; the in-game self-test calls them too.
void SetModels(bool on);
void SetPreview(bool on);
#endif

}  // namespace mod

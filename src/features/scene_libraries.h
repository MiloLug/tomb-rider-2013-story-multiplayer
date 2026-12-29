#pragma once
#include <stdint.h>

// The files of some scenes hold materials without the shader libraries these need: the game expects them from an object of
// the scene. If that object goes first, the material keeps a dead pointer, and drawing it crashes the game.
namespace scene_libraries {

bool Matches(const uint8_t* base);
// Holds the libraries for as long as the scene's file is loaded. On the game thread, also between levels.
void Tick();
#ifdef TRCOOP_AUTOTEST
void Hold(bool on);
#endif

}  // namespace scene_libraries

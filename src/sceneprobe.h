#pragma once
#include <stdint.h>
#include <windows.h>

// Autotest builds: writes what the running scene's actors look like to trcoop-selftest-bones.csv next to the DLL, for
// tools/scene_compare.py. Only reads the game.
namespace sceneprobe {

void Open(HMODULE module);
// Called from the tick and from Present; each takes its own samples.
enum class Place { tick, present };
void Sample(Place place);
// Scenes that scripts of the loaded levels refer to, to the log.
void LogReferences();
// The scene about to play: the engine's scene handler does not know its name.
void Expect(uint32_t unit, uint32_t cine);
// Of the scene on screen; false when there is none.
bool Frame(int* frame, int* count);

}  // namespace sceneprobe

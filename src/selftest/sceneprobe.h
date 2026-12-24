#pragma once
#include <stdint.h>
#include <windows.h>
#include "core/scene.h"

// Autotest builds: writes what the running scene's actors look like to trcoop-selftest-bones.csv next to the DLL, for
// tools/scene_compare.py. Only reads the game.
namespace sceneprobe {

void Open(HMODULE module);
// Called from the tick and from Present; each takes its own samples.
enum class Place { tick, present };
void Sample(Place place);
// Scenes that scripts of the loaded levels refer to, to the log.
void LogReferences();
// The scene on screen; the engine's scene handler knows neither its number nor its name.
bool Running(coop::SceneKey* key);
constexpr uint32_t Length(int frames) { return uint32_t(frames) * 1000 / 30; }  // in ms
int Actors();  // of the scene that plays, Lara and what she holds included
int Deformed();  // since load: actors that began a scene with the joint places of another model
// Of the scene on screen; false when there is none.
bool Frame(int* frame, int* count);

}  // namespace sceneprobe

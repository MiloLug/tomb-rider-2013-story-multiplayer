#pragma once
#include <stdint.h>
#include "core/scene.h"

// A scene the mod starts itself, because the player's own script did not ask for it: loads its actors, adds those the
// save leaves out and ends it when nobody watches any more.
namespace forced {

// Takes over the reference to the scene and keeps it to the end: the game stops a scene nobody refers to.
void Begin(coop::SceneKey key, uintptr_t scene, uint32_t now);
void ScriptAsks(coop::SceneKey key);  // the own script asks for the same scene after all
void Update(const coop::SceneInput& in, bool watching, bool acting);
bool active();
// The engine's handler of that scene, 0 while it is not the current one.
uintptr_t Current(coop::SceneKey key);
uintptr_t Playing(coop::SceneKey key);  // the same, 0 also when only the own script started it or has asked for it since
bool pending();  // asked for, first frame not shown yet
void Release(uintptr_t scene);  // one reference to a scene

bool __fastcall OnReadyToPlay(void* self, void*);  // in place of the engine's 0x117550

#ifdef TRCOOP_AUTOTEST
struct Counts { uint32_t begun, stopped, missing; };  // since load, and actors they lacked
Counts Counted();
#endif

}  // namespace forced

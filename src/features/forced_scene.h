#pragma once
#include <stdint.h>
#include "core/scene.h"

// A scene the mod starts itself, because the player's own script did not ask for it: loads its actors, adds those the
// save leaves out and ends it when nobody watches any more.
namespace forced {

// Reads a scene the player is about to watch, without playing it. Every frame; nullptr: no longer wanted.
// begun: the one told to play instead, or nullptr. replaces: a scene on screen makes way for it.
void Prepare(const coop::SceneKey* key, const coop::SceneKey* begun, bool replaces);
// Takes over the reference to the scene and keeps it to the end: the game stops a scene nobody refers to.
// shown: for a friend's scene, not one the self-test asks for.
void Begin(coop::SceneKey key, uintptr_t scene, bool shown, uint32_t now);
// Before the own script's call: what is left of a scene the mod played would swallow it.
void MakeRoom(uintptr_t scene, bool loadIfNeeded);
void HandToScript(coop::SceneKey key);  // the own script asks for the same scene after all
// next: a friend's start that takes the place of any other, or nullptr
void Update(const coop::SceneInput& in, bool watching, bool acting, const coop::SceneKey* next);
bool active();
// The friend's scene that is about to be shown here or is, unless the own script has asked for it since; else nullptr.
const coop::SceneKey* Shown();
// Once after such a scene was shown to its end.
bool TakeCompleted(coop::SceneKey& key);
// The engine's handler of that scene, 0 while it is not the current one.
uintptr_t Current(coop::SceneKey key);
uintptr_t Playing(coop::SceneKey key);  // the same, 0 also when only the own script started it or has asked for it since
uintptr_t Lacking();  // the reference to that scene while the mod has to bring what its script would have; or 0
coop::SceneKey Key();  // of the scene started last
uint32_t Starts();  // so many scenes were started
bool pending();  // asked for, first frame not shown yet
void Release(uintptr_t scene);  // one reference to a scene
// Loads its file; call it until it is there. Without `waits` it takes the place of a scene that plays or is about to.
void Read(uintptr_t scene, bool waits);

bool __fastcall OnReadyToPlay(void* self, void*);  // in place of the engine's SceneCanPlay

#ifdef TRCOOP_AUTOTEST
struct Counts { uint32_t begun, stopped, missing; };  // since load, and actors they lacked
Counts Counted();
#endif

}  // namespace forced

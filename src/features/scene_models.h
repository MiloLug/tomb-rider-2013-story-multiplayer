#pragma once
#include <stdint.h>

// Lets every actor of a scene look right on the model the level gives it: an actor whose scene was made for another man
// keeps its own joint places and only turns as the scene says.
namespace scene_models {

// Before a scene takes its actors. False while a leftover of one goes; always true once the scene runs.
bool Ready(uintptr_t handler, uint32_t now);
// The actor a scene took; 0 when it is gone. Also one the game is about to remove: it stays until the scene is over.
uintptr_t Playing(uintptr_t handler, int index);
// The same, or before the scene's first frame the object that will be it. id: negative for one that is born with the scene, and
// for Lara and what she holds; the actor is 0 then.
uintptr_t ActorOf(uintptr_t handler, int index, int* id);
uintptr_t WithId(uintptr_t handler, uint32_t id);  // 0 when the scene has no such actor
void Tick(bool playing);  // every frame

bool __fastcall OnIsOver(void* self, void*);  // in place of the engine's SceneFramesOver, asked right after each frame is read

#ifdef TRCOOP_AUTOTEST
int JointsOff(uintptr_t handler, int index);  // of a scene that has just begun; -1 with too few joints to tell
int OwnPlaces();  // since load: actors that kept their own joint places
#endif

}  // namespace scene_models

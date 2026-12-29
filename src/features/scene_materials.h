#pragma once
#include <stdint.h>
#include "core/world.h"

// Materials that scripts put in place of a mesh's own, such as a wounded face: read, lent for a scene, given back.
namespace scene_materials {

bool Matches(const uint8_t* base);
uint32_t IdOf(uintptr_t material);  // its resource id, 0 for none
uintptr_t Find(uint32_t id);        // 0 while it is not loaded
void Collect(uintptr_t instance, uint32_t id, coop::SwapsEvent& out);
// Shows the swaps told for this id and takes back lent ones that are told no more. Call it every frame.
// alike: both games show the same mesh, so a swap of this game that is not told goes for the scene.
void Show(uintptr_t instance, uint32_t id, const coop::SwapsEvent& theirs, bool alike);
void ReturnAll();
void Return(uintptr_t instance);
void PutBack(uintptr_t instance, const coop::SwapsEvent& own);  // onto a new mesh instance, what Collect found on the old one
int Lent();

#ifdef TRCOOP_AUTOTEST
uint32_t First(uintptr_t instance, int number);  // id of the mesh's own material of this number, 0 for none
bool Refused(uintptr_t instance);  // the friend's material is not loaded here, or her mesh has no such part
void Put(uintptr_t instance, int number, int other);  // the other one in its place, as a script does; the same: its own
#endif

}  // namespace scene_materials

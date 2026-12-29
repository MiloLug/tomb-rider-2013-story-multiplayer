#pragma once
#include <stdint.h>
#include "engine/engine.h"

// Instances that are only seen: a friend's Lara and what hangs on her. For the game thread, after models::Matches.
namespace visual {

constexpr int kFamily = 0x54524350; // private TRCP family; no Player callbacks

void __cdecl Init(void* instance, void*);  // the family's own
void SetUp(uintptr_t instance);  // the same, again after birth, which can reset flags
uintptr_t Spawn(uintptr_t object, int model, engine::Vector position, engine::Vector turn, int streamId);  // model -1: the object's first; 0: failed
void Retire(uintptr_t instance);
void SetSolid(uintptr_t instance, bool solid);
uint64_t Handle(uintptr_t instance);
uintptr_t Resolve(uint64_t handle);  // 0 once it is gone
bool Owns(uintptr_t instance);

// Only the drawable instances given to Install get this vtable; the game's global table stays untouched.
class DrawTable {
public:
    using BeforeFn = bool (__thiscall*)(void* drawable, void* matrix, void* info);
    using DrawFn = void (__thiscall*)(void* drawable, void* matrix, void* info);
    bool Install(uintptr_t instance, BeforeFn before, DrawFn draw);
    bool On(uintptr_t drawable) const;
    void Remove(uintptr_t drawable) const;  // nothing happens when it has another table by now
private:
    void* storage_[22]{}; // RTTI locator plus 21 primary virtual methods
};
// The two for what is there and is not drawn.
bool __thiscall DrawsNothing(void*, void*, void*);
void __thiscall DrawNothing(void*, void*, void*);
// What the engine does in the place of the two.
bool EngineBefore(void* drawable, void* matrix, void* info);
void EngineDraw(void* drawable, void* matrix, void* info);

}  // namespace visual

#pragma once
#include <stdint.h>
#include "core/world.h"

// Engine side of the shared enemies: reads the live NPC pool every frame and carries out the book's orders.
namespace npcs {

// True if the image mapped at base has every entry point this module calls.
bool Matches(const uint8_t* base);

// Steam thread, once per tick. world and peers must outlive the game: the engine callback keeps using them.
void Publish(coop::World& world, const coop::Peers& peers, const coop::Snapshot& local);

int Alive();  // live NPCs seen in the last frame

// A scripted grapple with button mashing; instance is an NPC or the local Lara.
bool InStruggle(uintptr_t instance);

// Deals damage through the engine as if the local Lara had done it; a fatal amount leaves a lootable body.
void Hurt(uintptr_t instance, int amount);

#ifdef TRCOOP_DEV
// The nearest live NPC, 0 when none. The caller must be on the game's thread.
uintptr_t Nearest(float maxDistance);
void KillNearest();
#endif
#ifdef TRCOOP_AUTOTEST
uint32_t Undone();  // pulls that a wall or the engine took back
void Driving(bool on);
// Creates an NPC near the local Lara for a level that has none loaded.
void Create(uint32_t object);
#endif

}  // namespace npcs

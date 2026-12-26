#pragma once
#include <stdint.h>
#include "core/world.h"

// What hangs on the friends' models: weapons, tools and hair, as on their own Laras.
// For the thread the game updates on, except what the draw hook inside does.
namespace attachments {

// Of an object that can hang on somebody: birth and removal of a player, or of what wears costumes, change the game's
// own player, and the engine writes through a null pointer at the birth of a disabled object.
bool Harmless(uint32_t object);
bool Matches(const uint8_t* base);
bool Own(coop::GearEvent& out);  // what is seen on the local Lara; false outside play
// Every frame while the slot has a model.
void Hang(int slot, uintptr_t model, const coop::GearEvent& told, int streamId, uint32_t now);
// Draw groups of every Lara, which the engine hides on the player only, by the graphics setting of that game: plain hair,
// and what lies under the simulated one.
constexpr uint64_t kPlainHair = 0xc, kStrandsScalp = uint64_t(0x180) << 32;
uint64_t HiddenBy(int slot);     // the one of the two that the friend's model goes without from now on
void Clear(int slot);            // before the model goes
void Tick(uint32_t now);         // after the friends' models had their turn

#ifdef TRCOOP_AUTOTEST
int Drawn(int slot);                   // things of this friend's that the engine drew just now
// The largest difference, in units, between how far a thing is from each bone of the friend and of the local Lara,
// who hold the same pose. Of the things drawn on both; NAN when there are none.
float Off(int slot);
#endif

}  // namespace attachments

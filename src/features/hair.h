#pragma once
#include <stdint.h>
#include "engine/engine.h"

// Simulated hair (TressFX) of the friends. The engine keeps the simulation in the mesh, so every instance of one hair
// object would share a single one, Lara's; here each friend gets another. For the thread that draws.
namespace hair {

bool Matches(const uint8_t* base);
bool MatchesDelete(const uint8_t* base);
void Install();                // from then on a mesh of hair that goes leaves the buffers all hair shares alone
bool Simulated();              // the player has this hair switched on
bool Of(uint32_t mesh);        // the mesh is simulated hair
void Prepare(int slot, uint32_t object, uint32_t mesh, uint32_t now);  // every update while the friend in this slot has this hair
bool Has(int slot, uint32_t mesh);  // it can be drawn
void Tick(uint32_t now);       // every update, after all of them: frees what nobody has any more
// Draws the instance with the simulation of the friend in this slot. holder: the model it hangs on, as it is shown.
// place: of its root. False: not drawn.
bool Draw(int slot, uint32_t mesh, uintptr_t holder, const engine::Vector& place, void* drawable, void* matrix, void* info);

#ifdef TRCOOP_AUTOTEST
void Simulate(bool on);  // as the player's setting, until the game ends
int SharedLost();        // times these buffers went with a mesh
int Held();              // simulations of friends in memory
float Off(int slot);     // units between where the engine last simulated this friend's hair and where the head is; NAN: not lately
#endif

}  // namespace hair

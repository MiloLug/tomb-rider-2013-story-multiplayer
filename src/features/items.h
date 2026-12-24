#pragma once
#include <stdint.h>
#include "core/peers.h"
#include "core/world.h"

// Shares story weapons, tools and script-given abilities; ordinary loot stays with the player who takes it.
namespace items {

bool Matches(const uint8_t* base);
// From DllMain. Changes nothing in an unknown exe.
void Install();
// Steam thread, once per tick, which is also the game's thread.
void Tick(coop::World& world, const coop::Peers& peers, const coop::Snapshot& local, uint32_t now);
bool Has(uint32_t type);  // false outside a level

}  // namespace items

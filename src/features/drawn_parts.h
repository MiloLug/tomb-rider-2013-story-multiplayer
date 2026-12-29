#pragma once
#include <stdint.h>

// Draws an instance without the draw groups the acting player's game hides on it. What its own mesh hides, and a save
// may keep, stays as it is.
namespace drawn_parts {

enum class Whose : uint8_t { actor, thing };

// Until it is given back. True when that changed what is drawn.
bool Lend(Whose whose, uintptr_t instance, uint64_t hidden);
void GiveBack(uintptr_t instance);
void GiveBackAll(Whose whose);
uint64_t Own(uintptr_t instance);     // what its mesh hides
uint64_t Hidden(uintptr_t instance);  // what it is drawn without
bool Lends(uintptr_t instance);  // it is drawn through this module
int Lent(Whose whose);

}  // namespace drawn_parts

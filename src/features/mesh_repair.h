#pragma once
#include <stdint.h>

// When a level goes, the game frees a collision mesh once per mention, although it keeps it once. That damages the heap of
// a level with a doubled mesh; here the memory goes with the last mention.
namespace mesh_repair {

bool Matches(const uint8_t* base);
// From DllMain, before the game loads its first mesh. Changes nothing in an unknown exe.
void Install();

}  // namespace mesh_repair

#pragma once
#include <stdint.h>
#include "core/world.h"

// The nodes of the level scripts. Nothing here is kept over a frame: a node goes with its level unit.
namespace script_nodes {

// The place of a node in the level. False for a script of something born in play, whose number each game gives itself.
bool KeyOf(uintptr_t node, coop::NodeKey& out);
// The own copy of that node, 0 when it is not loaded or of another class. slot: the message entry of the class.
uintptr_t Find(const coop::NodeKey& key, uint32_t slot);
// visit(node) of every loaded node of that class; true once it says so.
bool Any(uint32_t slot, bool (*visit)(uintptr_t node, void* context), void* context);

}  // namespace script_nodes

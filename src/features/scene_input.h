#pragma once
#include <stdint.h>
#include "core/peers.h"
#include "core/world.h"

// While a scene is watched, the acting player's inputs drive this game's Lara, prompts and struggles included.
namespace scene_input {

void Receive(const coop::EventMessage& event);  // input and struggle events of the acting friend
// Once a frame with Lara in the level.
void Update(coop::World& world, const coop::Peers& peers, uint32_t now, uintptr_t lara, bool watching, bool acting);

// In place of the engine's script prompts: 0x4ba410, 0x4b8870, 0x4b5530.
void __fastcall OnMiscInput(void* node, void*, int message, void* data);
void __fastcall OnAlternateAction(void* node, void*, int message, void* data);
void __fastcall OnTimedAction(void* node, void*, int message, void* data);

}  // namespace scene_input

#pragma once
#include <stdint.h>
#include "core/peers.h"
#include "core/world.h"

// While a scene is watched, the acting player's inputs drive this game's Lara, prompts and struggles included.
namespace scene_input {

void Receive(const coop::EventMessage& event);  // input and struggle events of the acting friend
// Once a frame with Lara in the level.
void Update(coop::World& world, const coop::Peers& peers, uint32_t now, uintptr_t lara, bool watching, bool acting);

// In place of the engine's script prompts.
void __fastcall OnMiscInput(void* node, void*, int message, void* data);
void __fastcall OnAlternateAction(void* node, void*, int message, void* data);
void __fastcall OnTimedAction(void* node, void*, int message, void* data);

#ifdef TRCOOP_AUTOTEST
int Returned();  // so many times the own controls came back
#endif

}  // namespace scene_input

#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core/animation.h"
#include "core/world.h"

// Autotest builds: a friend inside this process, connected through the mod's own packets, with a list of made-up NPCs.
namespace simpeer {

// decides: takes the lowest possible id, so its list rules; otherwise the highest, so the local game's does.
void Start(bool decides, uint64_t self);
void Stop();
uint64_t Id();  // 0 when off
void Deliver(int channel, const void* data, size_t size);
bool Take(int channel, void* out, size_t capacity, uint32_t* size);
void Tick(uint32_t now, const coop::Snapshot& local);
void Pose(uint32_t now, const animation::Frame& lara);  // it stands as Lara does, a quarter turn aside

void Delay(uint32_t ms);  // of its messages from now on; those that may get lost also change their order
const coop::Snapshot* Sees(uint32_t now);  // the local player as it sees them, nullptr when unknown
void Place(const float position[3]);  // stands there from now on; until then far from the local player
void Tell(coop::EventMessage message);
void Share(coop::ItemEvent item);
void PutNpc(uint32_t id, uint32_t object, const float position[3], int hp);
void DropNpc(uint32_t id);
coop::LocalNpc* Npc(uint32_t id);
uint32_t Paired(uint32_t localId);  // the simulated NPC that stands for this one of the local list, 0 for none
bool Deciding();   // it holds a claim to the area
bool Connected();
uint32_t Damages();                 // damage events received
coop::ScenePhase LastPhase();       // of the local player's scene messages

}  // namespace simpeer

#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core/peers.h"
#include "core/world.h"

// Engine side of the shared scenes: holds the script call that starts a scene, keeps the player off the spot meanwhile,
// and makes the watching player's Lara follow the acting player's inputs.
namespace scenes {

bool Matches(const uint8_t* base);
// From DllMain, before the game registers its script types. Changes nothing in an unknown exe.
void Install();
// Steam thread, once per tick. world and peers must outlive the game: the engine callback keeps using them.
void Publish(coop::World& world, const coop::Peers& peers, uint64_t self, const coop::Snapshot& local);
// Scene, input, struggle and reload events of a linked friend.
void Receive(uint64_t from, const coop::EventMessage& event, uint32_t now);

bool Playing();  // a scene is on screen
struct Status {
    bool holding;         // a scene waits here for friends
    uint64_t watching;    // the acting friend, 0 when not watching
    uint64_t invitedBy;   // a friend's scene waits for the local player, 0 for none
    float spot[3];        // where it waits, for holding and invitedBy
};
Status Current();

#ifdef TRCOOP_AUTOTEST
void Ask(uint32_t unit, uint32_t cine);  // as a level script would
void Drop();                             // the held calls, as after a reload
struct ForcedCounts { uint32_t begun, stopped, missing; };  // starts without a script since load, and actors they lacked
ForcedCounts Forced();
bool ShownLayers(uint32_t unit, coop::LayerSet& out);
#endif

}  // namespace scenes

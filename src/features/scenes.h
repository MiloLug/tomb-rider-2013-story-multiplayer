#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core/peers.h"
#include "core/scene.h"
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
bool TakesPlayer();  // and it directs Lara or the camera
bool Busy();     // the living local player is in a struggle or a scripted move
struct Status {
    bool holding;         // a scene waits here for friends
    uint64_t watching;    // the acting friend, 0 when not watching
    bool follows;         // a friend's scene plays here or is about to, watched or not
    bool loose;           // a scene plays, or a friend's one is about to, and the player walks freely
    uint64_t invitedBy;   // a friend's scene waits for the local player, 0 for none
    float invitedFrom;    // how far away that friend is, below 0 when not known
    float spot[3];        // where it waits, for holding
    struct Waits { uint64_t id; coop::Wait why; float away; } waits[coop::kMaxPeers];  // for holding: the friends it waits for; id 0: no more
    bool behind;          // a friend's scene waits, and her own story has not come to it
};
Status Current();

#ifdef TRCOOP_AUTOTEST
enum class How { noScript, script, loaded };  // loaded: a script that has loaded the scene itself
void Ask(uint32_t unit, uint32_t cine, How how = How::noScript);
coop::Cast Cast(coop::SceneKey key);     // unread as well while it is not the game's current scene
int Caught();                            // how often she was put to the friend after a scene
void Drop();                             // the held calls, as after a reload
void Draw(int number);                   // who acts in the next held scene: 0 this player, 1 the first friend
struct AskedFor { coop::SceneKey key; uint32_t times; bool refused; coop::NodeKey play; };  // refused: the script had not loaded it; play: the node that asked
AskedFor Asked();                        // the latest a script or the test asked for
#endif

}  // namespace scenes

#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core/animation.h"
#include "core/scene.h"
#include "core/world.h"

// Autotest builds: up to three friends inside this process, linked to the mod and to each other through the mod's own
// packets, each with a list of made-up NPCs. Every function without an id means the chosen friend.
namespace simpeer {

constexpr int kFriends = 3;
void Choose(int friendIndex);
int Chosen();

// decides: takes the lowest possible id, so its list rules; otherwise the highest, so the local game's does.
void Start(bool decides, uint64_t self);
void Leave();    // hangs up and goes
void StopAll();  // gone without a word
uint64_t Id();   // 0 when off

// The wire to the mod.
bool Deliver(uint64_t to, int channel, const void* data, size_t size);  // false: no such friend
bool Take(int channel, void* out, size_t capacity, uint32_t* size, uint64_t* from);
uint64_t TakeCall();   // a friend the mod has to call now, 0 for none
void Tick(uint32_t now, const coop::Snapshot& local);
void Pose(uint32_t now, const animation::Frame& lara);  // they stand as Lara does, a quarter turn aside

void Quiet(uint32_t ms);  // its connection stalls: nothing arrives from it, and what may not get lost comes afterwards
void Die();
void Climb(bool on);  // or stops climbing
void Walk(float angle, uint32_t ms);  // at her pace, until it touches Lara as this friend sees her
void Reload();  // from the checkpoint; its NPCs stay as they are
// Its level script asks for the scene. From then on this friend holds, starts and watches scenes by the mod's own rules.
// waits: for the others; else it starts at once. play: the node that asked, which Lara's game then looks for in its own script.
void AskScene(coop::SceneKey key, bool waits, const coop::NodeKey* play = nullptr);
enum class Point { same, behind, passed };  // where its story stands towards a scene Lara waits with
void Stand(Point point);
void Draw(uint32_t number);  // whom it picks to act when it is the one that picks
enum class Away { no, menu, level };
void GoAway(Away where);
bool SaidBehind();  // Lara's game told it so since the latest AskScene
void FollowScenes();  // from now on it holds, starts and watches scenes by the mod's own rules, as after AskScene
void EndScene();  // the scene it acts in is over
// What it wears; without this the same as Lara. object 0: the same again.
void Wear(const coop::CostumeEvent& costume);
void Hold(const coop::GearEvent& gear);  // what hangs on it in a scene; unit 0: the same as on Lara again
const coop::CostumeEvent* LaraWears();  // as it heard of her; nullptr before
void Lock(bool on);  // its level script keeps it from walking
void Struggle(bool on);  // as if it did: what it asks for then does not wait for the others
bool Locked();
bool Loose();     // the scene it acts in or follows by those rules leaves it free
void Delay(uint32_t ms);  // of what all friends send to this game from now on; those that may get lost also change their order
const coop::Snapshot* Own();  // its own state, nullptr when off
const coop::Snapshot* Sees(uint32_t now);  // the local player as it sees them, nullptr when unknown
void Place(const float position[3]);  // stands there from now on; until then far from the local player
void Tell(coop::EventMessage message);
void TellReloaded(uint32_t area);  // as when its Lara died there
void Share(coop::ItemEvent item);
void PutNpc(uint32_t id, uint32_t object, const float position[3], int hp);
void DropNpc(uint32_t id);
coop::LocalNpc* Npc(uint32_t id);
int Alive();  // how many of its NPCs live
uint32_t Paired(uint32_t localId);  // the simulated NPC that stands for this one of the local list, 0 for none
bool Deciding();   // it holds a claim to the area
bool Connected();
uint32_t Damages();                 // damage events received
constexpr int kLargeHit = 100;
uint32_t LargeHits();               // of these, as large as what the friend does itself; an enemy's own fire takes less
const coop::PiecesEvent* Pieces();  // the latest it heard of the local player's level, nullptr when off
int Swaps();  // swapped materials it was told of last
const coop::SkinEvent& Skin();  // the latest uneven one of an actor
int Looks();  // actors in the latest message about how the local player's scene looks
const coop::NodesEvent& Nodes();  // the latest about what scripts have done to the actors
const coop::PropsEvent& Props();      // and about what Lara holds in it
const coop::GiftEvent& Gift();        // the latest, amount 0 for none
const coop::PictureEvent& Picture();  // the latest about how the local player's scene looks
coop::ScenePhase LastPhase();       // of the local player's scene messages

}  // namespace simpeer

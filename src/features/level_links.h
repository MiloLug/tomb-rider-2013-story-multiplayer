#pragma once
#include "core/scene.h"

// The engine keeps how a thing sits on what it was hung on as it was at that moment. Parts of a wreck hung on a scene's actor
// while it stood in another pose stay off for the whole scene, so a friend's scene shows them as in the acting player's game.
namespace level_links {

void Receive(const coop::LinksEvent& links);  // of the acting friend
void ForgetFriends();
// Once a frame, before their namesakes of level_things.
void Send(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again);
void Update(uintptr_t shown, coop::SceneKey key, bool between);

bool Level(uintptr_t instance);                    // a thing of the level that hangs on an actor of a scene in this way
const coop::HungThing* Theirs(uint32_t id);        // in the scene shown here; nullptr: it does not hang so there
bool HolderIsHere(const coop::HungThing& as);
bool HangsAs(uintptr_t instance, const coop::HungThing& as);  // whatever its seat
bool Hang(uintptr_t made, const coop::HungThing& as);

#ifdef TRCOOP_AUTOTEST
bool Hung(uintptr_t instance, float (&seat)[3]);  // on which actor and bone and how, as a point; false for others
int Lent();
#endif

}  // namespace level_links

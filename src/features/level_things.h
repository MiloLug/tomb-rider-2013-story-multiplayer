#pragma once
#include "core/scene.h"

// A friend's game does not run the script that changes the level for a scene, so it draws the level's things as the acting
// player sees them. Only the drawing changes, and in `level_links` the seat of what hangs on an actor.
namespace level_things {

void Receive(const coop::ThingsEvent& things);  // of the acting friend
void Receive(uint64_t from, const coop::PoseEvent& pose);
void Receive(const coop::PlacesEvent& places);
void Receive(const coop::PartsEvent& parts);
void Begins(uint64_t from, coop::SceneKey key);  // a friend starts this scene, maybe again
void ForgetFriends();
// Once a frame while a friend is there. acted: the scene this game leads, nullptr for none; again: tell also what is unchanged.
void Send(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again);
// Of the last Send or Update: jointed things that have left their place, and those with more joints than a PoseEvent holds.
void EachRoaming(void (*visit)(uintptr_t instance));
// While a scene is awaited: what rests in the own level has to be known when it begins.
void Watch();
// shown: the handler of the friend's scene that plays here, or 0. between: the next one of a row is about to follow.
void Update(uintptr_t shown, coop::SceneKey key, uint64_t from, bool between);

#ifdef TRCOOP_AUTOTEST
bool Loading(uint32_t object);  // not there, or not yet
const float (*StandsAs(uintptr_t instance, int* joints))[16];  // the pose a stand-in is drawn in, nullptr for its first one
uint32_t StandsFor(uintptr_t instance);  // the id of the placed object, 0 for none
int Lent();  // things shown otherwise than the player's own game has them
#endif

}  // namespace level_things

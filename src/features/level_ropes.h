#pragma once
#include "core/scene.h"

// Ropes and cables, which the engine draws apart from the objects they hold. While a friend's scene plays, the level shows
// those of the acting player's: a body that does not hang there must not leave its rope behind. Only the drawing changes.
namespace level_ropes {

bool Matches(const uint8_t* base);
bool Install();  // before the first level: a rope is noticed as the game switches it on
void Receive(const coop::RopesEvent& ropes);  // of the acting friend
void ForgetFriends();
// Once a frame; see level_things.
void Send(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again);
void Update(uintptr_t shown, coop::SceneKey key, bool between);

#ifdef TRCOOP_AUTOTEST
bool Shown(coop::RopesEvent& out);  // as they are drawn now; false when there are more than fit
bool Refused();                     // one of the acting player's could not be shown, its material is not loaded here
int Lent();                         // ropes shown otherwise than the player's own game has them
#endif

}  // namespace level_ropes

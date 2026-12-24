#pragma once
#include <stdint.h>
#include "core/scene.h"

// A level script swaps a man's whole head for the wounded one by hiding draw groups of his mesh. A scene the mod starts has
// no such script, so its actors look as in the acting player's game, and get their own look back afterwards.
namespace scene_looks {

void Receive(const coop::LooksEvent& looks);  // of the acting friend
void ForgetFriends();  // a scene that shows their looks keeps them to its end
void GiveBack();       // the own script has asked for the scene and sets the looks itself from now on
// Once a frame. acted: the scene this game leads, nullptr for none: its looks go to the friends, with `again` also
// unchanged ones.
void Update(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again);

#ifdef TRCOOP_AUTOTEST
int Lent();  // actors that show another look than their own now
#endif

}  // namespace scene_looks

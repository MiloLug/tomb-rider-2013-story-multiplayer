#pragma once
#include <stdint.h>
#include "core/scene.h"

// A level script swaps a man's whole head for the wounded one by hiding draw groups of his mesh. A scene the mod starts has
// no such script, so its actors look as in the acting player's game, and get their own look back afterwards. The same goes
// for swapped materials, and for Lara's hidden parts, dirt and blood.
namespace scene_looks {

void Receive(const coop::LooksEvent& looks);  // of the acting friend
void Receive(const coop::SwapsEvent& swaps);
void Receive(const coop::SkinEvent& skin);
void ForgetFriends();  // a scene that shows their looks keeps them to its end
void GiveBack();       // the own script has asked for the scene and sets the looks itself from now on
// Once a frame. acted: the scene this game leads, nullptr for none: its looks go to the friends, with `again` also
// unchanged ones. follows: the acting friend, 0 for none.
void Update(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again, uint64_t follows);
bool LaraLends();  // what is seen on her is not all her own now

#ifdef TRCOOP_AUTOTEST
int Lent();  // actors that show another look than their own now
uintptr_t Actor(uint32_t id);  // the instance that plays it in the scene that runs here, 0 for none
double DirtOf(uintptr_t instance, int bone);  // of one bone
void Soil(uintptr_t instance, int bone, float percent);  // as play does
double Dirt(uintptr_t instance);  // of the first layer in the game's drawable, in percent, the mean of all bones
uint64_t Hidden(uintptr_t instance);
bool Hide(uintptr_t instance, uint64_t groups);  // as a level script does
#endif

}  // namespace scene_looks

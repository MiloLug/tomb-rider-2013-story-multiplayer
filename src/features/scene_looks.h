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
// The scene she acts in now, for the friends.
void NameScene(coop::CostumeEvent& own);
void NameScene(coop::GearEvent& own);
bool LaraLends();  // what is seen on her is not all her own now

// Of an instance's clothes, as in coop::LookEntry. False when the game gave it none.
bool Colours(uintptr_t instance, uint16_t (&out)[4][3]);
void Wear(uintptr_t instance, uint64_t hidden, const uint16_t (&colours)[4][3]);
uint64_t HiddenGroups(uintptr_t instance);  // its draw groups that are not drawn, with clothes or without
uint64_t DrawnWithout(uintptr_t instance);  // the same while a friend's are lent

#ifdef TRCOOP_AUTOTEST
int Lent();  // actors that show another look than their own now
uintptr_t Actor(uint32_t id);  // the instance that plays it in the scene that runs here, 0 for none
double DirtOf(uintptr_t instance, int bone);  // of one bone
void Soil(uintptr_t instance, int bone, float percent);  // as play does
double Dirt(uintptr_t instance);  // of the first layer in the game's drawable, in percent, the mean of all bones
bool Hide(uintptr_t instance, uint64_t groups);  // as a level script does
#endif

}  // namespace scene_looks

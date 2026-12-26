#pragma once
#include <stdint.h>
#include "core/scene.h"

// Scripts change the picture during a scene: colours, blur, fog. A scene the mod starts has no such script, so it is
// shown with the picture of the acting player, and the own one comes back afterwards.
namespace scene_picture {

bool Matches(const uint8_t* base);
bool Install();
void Receive(const coop::PictureEvent& picture);  // of the acting friend
void ForgetFriends();  // a scene that shows theirs keeps it to its end
void GiveBack();
// Every frame. The scene this game leads; with `again` it is told also when nothing has changed.
void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, int frame, bool again);
void Show(coop::SceneKey key, int frame);  // the scene that runs here for a friend, and takes the player
// Every frame of play: takes off what a scene of the mod left over the picture. starts: how many the mod has started.
void WatchBlack(coop::BlackLeft::Shows scene, uint32_t starts, bool loading);
void ForgetBlack();
void Stopped();                 // this game leads no scene

#ifdef TRCOOP_AUTOTEST
uint32_t Block(int kind, int priority);  // what stands in the game's record; 0 when it does not show
double Strength(int kind, int priority);
double Sum();                            // one number for all that shows, to compare two moments
int Lent();
uintptr_t Target(int priority);          // whom the blur follows
uint32_t Kinds(uint32_t block, int* priority);  // a bit per kind of a loaded block; 0: not loaded
void Put(uint32_t block, float seconds);        // as an own script does; 0 seconds: at once
void TakeOff(uint32_t block);
void Colour(int kind, int priority, bool on);  // as a menu does: without a block
#endif

}  // namespace scene_picture

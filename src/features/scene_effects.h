#pragma once
#include <stdint.h>
#include "core/scene.h"

// Level scripts put blood, smoke, sparks, light and sound on the characters of a scene, shake the controller, or give somebody
// another mesh. In a scene the mod starts, what only the acting player's scripts do is done here too, from the own copy of the
// same script node, and ended with the scene.
namespace scene_effects {

bool Matches(const uint8_t* base);
bool Install();
void Receive(const coop::NodesEvent& nodes);  // of the acting friend
void ForgetFriends();
void GiveBack();
void Listen(bool on);  // every frame: whether what own scripts do may be of use to a friend
void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, uintptr_t handler, bool again);
void Show(coop::SceneKey key, uintptr_t handler, bool paused);  // the scene that runs here for a friend, and takes the player
void Stopped();        // this game leads no scene

#ifdef TRCOOP_AUTOTEST
int Lent();                             // plays of the friend that are shown here
int Emitters(uintptr_t instance, bool lent);  // that live on it, all or only the lent ones
int Lights(uintptr_t instance, bool lent);
int Rumbles();                          // lent ones that still go on
int Mesh(uintptr_t instance);           // 0 its own, 1 one a script gave it, 2 a lent one
bool NodeAt(int actor, uint32_t index, coop::NodeKey* out, coop::NodeKind* kind);  // number index of its script, made for this actor
bool PlayOwn(const coop::NodeKey& key);  // as the level's script does
#endif

}  // namespace scene_effects

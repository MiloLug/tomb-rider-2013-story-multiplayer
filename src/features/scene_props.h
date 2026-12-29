#pragma once
#include <stdint.h>
#include "core/peers.h"
#include "core/scene.h"
#include "core/world.h"

// Things a scene puts in Lara's hands. The game takes them from what she owns and waits for a scene while one is missing.
// In a scene the mod starts, a stand-in takes the place of one that is missing or another one: the same object as in the acting player's game,
// made for the scene. It is never hers and never saved, and her own story hands out the real one as ever.
namespace scene_props {

bool Matches(const uint8_t* base);
void Install();  // in play: the game sets its pointer after the mod is loaded
void Receive(const coop::PropsEvent& props);  // of the acting friend
void ForgetFriends();
// Every frame. The scene this game leads; with `again` it is told also when nothing has changed.
void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, uintptr_t handler, bool again);
void Stopped();  // this game leads no scene
// Every frame. scene: the reference to the one the mod started and that lacks things; 0: none.
void Update(coop::SceneKey key, uintptr_t scene, uint32_t now);

bool Ready(coop::SceneKey key, uint32_t now);  // each thing of the acting player's has its stand-in, or will not get one

// While the game asks whether a scene can play: only that scene's stand-ins count. 0: it is none of the mod's, and none count.
class Question {
public:
    explicit Question(uint32_t stream);
    ~Question();
};

#ifdef TRCOOP_AUTOTEST
int StandIns();
int Taken();  // of them, those a scene has been given
#endif

}  // namespace scene_props

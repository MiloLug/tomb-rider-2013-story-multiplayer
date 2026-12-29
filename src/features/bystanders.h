#pragma once
#include <stdint.h>
#include "core/peers.h"
#include "core/scene.h"

// People and animals beside the actors of a friend's scene, drawn as the acting player sees them: the own story may have
// others here, or an actor's double. For the game thread, except ApplyPose.
namespace bystanders {

void Receive(const coop::CrowdEvent& crowd);  // of the acting friend
void Receive(uint64_t from, const coop::FigureEvent& figure);
void Begins(uint64_t from, coop::SceneKey key);  // the friend plays it from the start: nothing of the last time counts
void ForgetFriends();
bool ApplyPose(void* drawable);     // of a stand-in, before it is drawn; false when it is not to be
uintptr_t InPlaceOf(uint32_t id);   // the stand-in for this instance of the acting player's game, 0 for none
constexpr int kToldMax = 4;
int Told(uint32_t (&ids)[kToldMax], uintptr_t (&instances)[kToldMax]);  // the own ones a friend is shown exactly

// acted: the scene the local player acts in, or nullptr. again: also what was told before.
void Send(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again);
// shown: the friend's scene on screen, 0 for none. between: the friend's next scene is awaited.
void Update(uintptr_t shown, coop::SceneKey key, uint64_t from, bool between);

#ifdef TRCOOP_AUTOTEST
void Shown(coop::CrowdEvent& out, coop::CrowdEvent& hidden, uint64_t& chosen, uint64_t& inView, uint64_t (&dress)[coop::kCrowdMax]);  // without the actors. Bits: whom Told gives, and people in view
bool Stands(uintptr_t instance);    // for one of theirs
int Lent();                         // parts not drawn for a scene
#endif

}  // namespace bystanders

#pragma once
#include <stdint.h>
#include "core/scene.h"
#include "core/world.h"

// Asks the player's own level script for a scene that a friend's script has asked for: fires the event of the placed object
// that leads to it, as if the player had touched it. All conditions between the event and the scene stay the script's own.
namespace own_script {

bool Matches(const uint8_t* base);

enum class Result {
    fired,     // the script has some seconds to ask for the scene
    loading,   // the scene's file is not there yet: call again
    absent,    // the level or the script is not there, the object is not made yet or switched off, or Lara lacks a thing of the scene: the story has not come to it
    used,      // the object broke or died: the player is past this
    noSource,  // no event the mod may fire leads to it
};
// play: the node that asked in the friend's game. at: where the friend stands.
Result Ask(const coop::NodeKey& play, coop::SceneKey scene, const float at[3]);
constexpr uint32_t kAnswerMs = 5000;
bool Waits();  // for the answer to an event it fired
void Asked(coop::SceneKey scene);  // the script asks for this scene
// Every frame. True once when the script has not asked in time: what the event used up is given back then.
bool Refused(uint32_t now);
void Forget();  // the level goes

#ifdef TRCOOP_AUTOTEST
void Choose(int how);  // among several events: 0 the nearest to the scene in the script, 1 that of the object nearest to the friend
#endif

}  // namespace own_script

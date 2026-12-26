#pragma once
#include <stdint.h>
#include "core/scene.h"

// The experience a level's script gives for a scene also goes to the friends who were shown it. What was given is marked in
// the player's own save, so that neither the mod nor the own script gives it once more.
namespace scene_gifts {

bool Matches(const uint8_t* base);
bool Install();

struct Now {
    bool playing;                 // the local player
    const coop::SceneKey* acted;  // her scene on screen that the friends watch, or nullptr
    const coop::SceneKey* shown;  // the friend's scene the mod is about to show or shows here, or nullptr
};
void Update(coop::World& world, const coop::Peers& peers, const Now& now);
void Completed(coop::SceneKey scene);
void OwnScript(coop::SceneKey scene);  // plays that scene after all
void Receive(const coop::GiftEvent& gift);
void Reset();  // the player died or play stopped

#ifdef TRCOOP_AUTOTEST
int Heard();
int Mark();  // of the gift heard last
void Unmark();  // the last gift heard, as if never given
int Experience();
#endif

}  // namespace scene_gifts

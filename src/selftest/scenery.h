#pragma once
#include <stdint.h>
#include "core/scene.h"

// The level pieces the scenes were made for, and the rules every shown scene has to keep: it stands among its pieces and
// ends in time.
namespace scenery {

bool Known(coop::SceneKey key);            // run.ps1 read its pieces from the game's files
coop::LayerSet LayersOf(coop::SceneKey key);  // what a friend at the scene's place in the story has; none when unknown
// What the level showed before the mod or the test played a scene.
bool OwnShown();

// Asks for a scene as the level's script does, which has switched on its pieces before. The own ones return after it.
void Play(coop::SceneKey key);
bool Asked(uint32_t ms);  // the ask of the latest Play went through so long ago

void Tick();       // with Lara in the level
void Died();
void LevelLeft();
const char* Problem();  // the rule a shown scene broke, nullptr for none
bool ShownRight();      // the latest scene was compared, and stood among its pieces

}  // namespace scenery

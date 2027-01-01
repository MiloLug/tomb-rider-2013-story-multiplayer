#pragma once
#include "core/scene.h"

// Scenes the player's own script has played, kept in the own save: they go when an older save is loaded.
namespace story_marks {

// Leaves a value in the save even when there was none, so ask only when a friend does. Game thread, in play.
bool Passed(coop::SceneKey scene);
void Set(coop::SceneKey scene, bool passed);

}  // namespace story_marks

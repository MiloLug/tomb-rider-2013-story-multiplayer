#pragma once
#include <stdint.h>
#include "core/scene.h"

// The level pieces a borrowed scene needs: the acting player's ones are shown for its length, then the own ones return,
// and neither reaches the save.
namespace pieces {

void SetFriends(uint32_t unit, const coop::LayerSet& layers);  // what the acting player's level shows
void ForgetFriends();
// The scene that is about to run. wanted: it moves Lara; without her the ground stays as it is.
void Prepare(uint32_t unit, bool wanted, uint32_t now);
// Every piece is there, or none is awaited any longer. The ones not needed go off with this.
bool Ready(uint32_t now);

void PlayStopped();  // the level may be loaded again
void PlayGoesOn(uint32_t now);
void CorrectSave(bool playing);  // every frame, first
struct State { bool forced, pending, watching; };  // forced: a borrowed scene is there; pending: and has not begun
void Update(const coop::SceneInput& in, State state);

bool Shown(uint32_t unit, coop::LayerSet& out);

}  // namespace pieces

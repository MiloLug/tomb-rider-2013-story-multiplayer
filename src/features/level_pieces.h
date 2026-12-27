#pragma once
#include <stdint.h>
#include "core/scene.h"

// The level pieces a borrowed scene needs: the acting player's ones are shown for its length, in every unit both games
// have loaded, then the own ones return, and neither reaches the save.
namespace pieces {

void Send(coop::World& world, const coop::Peers& peers, bool again);  // again: also when nothing changed
void Begins(uint64_t from, coop::SceneKey scene);  // what this friend tells from now on is for this scene
void Receive(uint64_t from, const coop::PiecesEvent& theirs);
void Follow(uint64_t peer, coop::SceneKey scene);  // whose pieces count now, and of which scene; peer 0: nobody's
void ForgetFriends();
// The scene that is about to run. start: another number for each start. wanted: it moves Lara; without her the ground stays as it is.
void Prepare(bool wanted, uint32_t start, uint32_t now);
// Every piece is there, or none is awaited any longer. The ones not needed go off with this.
bool Ready(uint32_t now);

void PlayStopped();  // the level may be loaded again
void PlayGoesOn(uint32_t now);
void CorrectSave(bool playing);  // every frame, first
struct State { bool forced, pending, watching; };  // forced: a borrowed scene is there, or the next may follow; pending: and has not begun
void Update(const coop::SceneInput& in, State state);

// The level itself, for any unit that is loaded.
enum class Kind : uint32_t { shown = 0xd0, ready = 0xd4, loaded = 0xd8 };  // offset in the unit
bool ReadLayers(uint32_t unit, Kind which, coop::LayerSet& out);
int Count(uint32_t unit);
void Switch(uint32_t unit, int layer, coop::LayerLoan::Do what);
void ReadAll(coop::PiecesEvent& out);  // what is shown in every loaded unit

}  // namespace pieces

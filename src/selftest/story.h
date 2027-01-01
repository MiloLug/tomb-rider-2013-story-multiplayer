#pragma once
#include <stdint.h>
#include "core/scene.h"

// Plays a scene in the state of its place in the story and judges the level's pieces meanwhile. The way in comes from
// tools/scene_story.py.
namespace story {

struct Try { uint32_t checkpoint, owner; int events; struct { uint16_t node, output, next; bool hers; } event[16]; };
struct Other { uint32_t checkpoint, differs; bool after; };
struct Entry { coop::SceneKey key; char level[48], found[12]; coop::LayerSet actors; int things; struct { uint32_t type, object; } thing[7]; int looks; int tries, others; Try at[3]; Other other[2]; };
const Entry* Find(const char* level, uint32_t cine);  // nullptr: not in the list

// Before the level is left: the next one begins at this checkpoint, with nothing of the story so far. Returns the kind of leaving.
int LeaveFor(uint32_t checkpoint);
bool Clean();  // the level Lara is in was entered so
// Once Lara is there. False: the level has no such checkpoint, and began elsewhere.
bool Arrived();

// Fires the events until the scene plays or is held. False while it goes on.
enum class End { goesOn, asked, never };
void Begin(const Entry& entry, int attempt, bool shortWay);  // shortWay: the event nearest to the scene first
End Fire();
void SkipFilm();  // some follow a scene for minutes, and no level is left while one runs
void Guard();     // every frame while she waits in the level: nobody hurts her, and who holds her is beaten
void Unguard();
bool Approach(const Entry& entry, int attempt, int step);  // fires one of the events before the last that the player causes; false: that was all
void GiveThings(const Entry& entry);  // what the scene puts in Lara's hands and she does not own
void ShowActors(const Entry& entry);  // the pieces of the scene's actors, when what the player did before decides about them and a clean start does not know it
void LogMissing();  // what a scene that is asked for and does not play waits for

// A node of a level's script switches a piece.
void Switched(uint32_t unit, int layer, bool on);
void Tick(bool paused);
void LevelLeft();
// The own pieces stand again as the own story has them, or their difference is told as a fault.
bool PiecesBack();
int Faults();  // rules the level broke since the latest LeaveFor; the log names them

}  // namespace story

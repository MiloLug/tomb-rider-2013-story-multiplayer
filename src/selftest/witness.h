#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core/scene.h"

// What a scene showed while Lara acted in it, frame by frame, with the messages the mod sent to the simulated friend; and
// the same scene in another state of the level, with that friend sending them back. Read from the engine's own memory.
namespace witness {

void Record(coop::SceneKey key);   // from this scene's start on
void Control(coop::SceneKey key);  // the same play once more, compared with the record: there must be no difference
void Heard(const void* data, size_t size);  // the mod sent this to the friend
void Tick();
bool Shown();                      // its first frame was seen
bool Over();                       // the scene has shown, and is over
void StartsNow();                  // the scene waited for the test alone until now
const float* Spot();               // where she stood at the record's start, nullptr without a record

// The friend plays the record back, standing here beside Lara; nothing of the level moves any more.
void Replay(const float at[3]);
bool Steady();                     // the units and pieces have not changed for a while
bool ReplayOver();                 // the scene is over here and her own state was compared with the one before it
void Stop();

int Messages();
int Frames();   // recorded
int Seen();     // frames compared
int Faults();   // differences that are no one's but the mod's; the log names them
int NotHere();  // what cannot be the same: a unit that is not loaded here, another mesh; the log gives the reasons

}  // namespace witness

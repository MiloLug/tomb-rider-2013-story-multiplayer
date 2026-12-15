#pragma once
#include <stddef.h>
#include <stdint.h>
#include "killlog.h"
#include "snapshot.h"

// Shared kills of level-placed NPCs: detects the local player's kills and replays remote ones.
namespace kills {

// True if the image mapped at base has the entry points and listener table this feature calls.
bool Matches(const uint8_t* base);

// Steam thread, once per tick. Ids of NPCs the local player killed since the last call.
size_t Drain(uint32_t* ids, size_t max);
// Steam thread, once per tick. Hands pending remote kills to the game thread and takes results back.
void Publish(coop::KillLog& log, const coop::Snapshot& local);

uint32_t Applied();
uint32_t RuntimeBorn();  // local kills not shared: the NPC was born at runtime

#ifdef TRCOOP_DEV
// Nearest live NPC within maxDistance of the local player that is not in skip; false when none.
// includeRuntime also accepts NPCs born at runtime, which the network never carries; the self-test uses them.
bool NearestNpc(uint32_t* id, uint32_t* flags, float maxDistance, bool includeRuntime = false,
                const uint32_t* skip = nullptr, size_t skipCount = 0);

// For the in-game self-test.
void LogCensus();  // pool summary in the log: instance, NPC and placed-NPC counts
bool ListenerReady();
void AsLocal(bool on);  // replays are not hidden from the listener, as if the local player made them
uint32_t ListenerCalls();  // every death the game reported to the listener, replays included
uint32_t LastVictim();
uint32_t LocalQueued();    // local kills queued for sending
// Taken around the replay on the engine thread: health, the Lara kill counter and XP.
struct ReplayInfo { uint32_t id; int hpBefore, hpAfter; uint32_t flags; int killsBefore, killsAfter, xpBefore, xpAfter; };
uint32_t LastReplay(ReplayInfo* out);  // returns a sequence number that rises with each replay
bool LaraXp(int* xp);
#endif

}  // namespace kills

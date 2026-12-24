#pragma once
#include "core/peers.h"
#include "core/animation.h"

namespace models {
// Publishes desired poses. Engine mutation happens only in GameShell's update callback.
// local: with the flags this game sends to the others.
void Publish(const coop::Peers& peers, const coop::Snapshot& local, uint32_t now, bool enabled);
#ifdef TRCOOP_DEV
void SetPreview(bool on);  // a copy of the local player beside them, without a friend
#endif
void ReceivePose(const coop::Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now);
bool LocalPose(uint32_t now, animation::Frame& out);
bool Matches(const uint8_t* base);
int Visible();
int Animated();
#ifdef TRCOOP_AUTOTEST
// Draw-side pose applications, created actors and finished removals since load.
uint32_t Drawn();
uint32_t Spawned();
uint32_t Removed();
uint32_t LetThrough();  // times a missile met a friend model and was not stopped
int SolidNow();        // friend models that stand in the way
uint32_t BoneFaults();  // deformed bones drawn on friend models since load
#endif
const char* Status();
} // namespace models

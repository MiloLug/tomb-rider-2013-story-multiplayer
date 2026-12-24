#pragma once
#include "core/peers.h"
#include "core/animation.h"

namespace models {
// Publishes desired poses. Engine mutation happens only in GameShell's update callback.
void Publish(const coop::Peers& peers, uint32_t now, bool enabled, bool preview);
void ReceivePose(const coop::Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now);
bool LocalPose(uint32_t now, animation::Frame& out);
bool Matches(const uint8_t* base);
int Visible();
int Animated();
// Draw-side pose applications, created actors and finished removals since load.
uint32_t Drawn();
uint32_t Spawned();
uint32_t Removed();
#ifdef TRCOOP_AUTOTEST
uint32_t BoneFaults();  // deformed bones drawn on friend models since load
#endif
const char* Status();
} // namespace models

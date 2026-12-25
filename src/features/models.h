#pragma once
#include "core/peers.h"
#include "core/animation.h"
#include "core/world.h"

namespace models {
// Publishes desired poses. Engine mutation happens only in GameShell's update callback.
// local: with the flags this game sends to the others.
void Publish(const coop::Peers& peers, const coop::World& world, const coop::Snapshot& local, uint32_t now, bool enabled);
void ShareLook(coop::World& world, const coop::Peers& peers, const coop::Snapshot& local, uint32_t now);
#ifdef TRCOOP_DEV
void SetPreview(bool on);  // a copy of the local player beside them, without a friend
#endif
bool ApplyBones(void* drawable);  // puts the shown pose on a friend's model right before it is drawn; false: not to be drawn
void ReceivePose(const coop::Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now);
bool LocalPose(uint32_t now, animation::Frame& out);
bool Matches(const uint8_t* base);
int Visible();
int Animated();
#ifdef TRCOOP_AUTOTEST
int SlotOf(uint64_t peer);  // -1 without a model
uint64_t Hidden(uint64_t peer);  // the draw groups this friend's model was last drawn without; all without a model
uint32_t Costume(uint64_t peer);  // the object this friend's model wears; 0 without a model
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

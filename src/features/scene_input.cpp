#include "features/scene_input.h"

#include <string.h>

#include "engine/engine.h"
#include "engine/input.h"
#include "features/npcs.h"
#include "platform/log.h"

namespace scene_input {
namespace {

using namespace engine;
using coop::EventMessage;
using coop::EventType;

constexpr uint32_t kInputEveryMs = 33, kInputRefreshMs = 250, kStruggleSilentMs = 1000;
constexpr uint32_t kResultStride = 0xd0, kTrackStride = 0x40;
constexpr uint32_t kTracked = 1, kRequested = 2;  // InputEntry::down

bool g_pressed[coop::kActionCount];  // requested on the device since the last message
// The acting player's inputs on the watching machine.
struct Remote { bool down, requested, pulseDown, pulseRequested, applied; float analog; Vector direction; } g_remote[coop::kActionCount];
uintptr_t g_controller;  // the controller taken over; 0 when the player has control
coop::StruggleEvent g_struggle;
bool g_haveStruggle, g_struggleTold;
uint32_t g_struggleAt;
coop::InputEvent g_sent;
uint32_t g_sentAt;
#ifdef TRCOOP_AUTOTEST
int g_returned;
#endif

void SetAction(uintptr_t controller, int action, bool down, float analog, Vector direction) {
    SetAnalog(controller, action, analog);
    SetDirection(controller, action, direction);
    SetPressed(controller, action, down);
}

void Follow(uintptr_t controller) {
    if (g_controller != controller) {
        memset(g_remote, 0, sizeof g_remote);
        g_haveStruggle = false;
        g_controller = controller;
        TakeControls(controller, true);
        Log("scenes: watching, own controls off");
    }
    for (uint32_t action = 0; action < coop::kActionCount; ++action) {
        Remote& r = g_remote[action];
        const bool down = r.down || r.pulseDown;
        r.pulseDown = false;
        const bool active = down || r.analog != 0 || r.direction.x != 0 || r.direction.y != 0 || r.direction.z != 0;
        if (active || r.applied) SetAction(controller, int(action), down, r.analog, r.direction);
        r.applied = active;
    }
}

void GiveBack() {
    if (!g_controller) return;
    if (Controller() == g_controller) {
        for (uint32_t action = 0; action < coop::kActionCount; ++action)
            if (g_remote[action].applied) SetAction(g_controller, int(action), false, 0, {});
        TakeControls(g_controller, false);
    }
    g_controller = 0;
#ifdef TRCOOP_AUTOTEST
    ++g_returned;
#endif
    memset(g_remote, 0, sizeof g_remote);
    Log("scenes: own controls back");
}

// Script prompts read the device's results directly, past the controller object.
uintptr_t Results() {
    const uintptr_t input = Get<uint32_t>(Base() + at::kInput);
    return Get<uint32_t>(Get<uint32_t>(input + 0x94));
}
void Prompt(const Thiscall<void(void*, int, void*)>& original, void* node, int message, void* data) {
    const uintptr_t results = g_controller ? Results() : 0;
    if (!results) { original(node, message, data); return; }
    static bool own[coop::kActionCount];
    for (uint32_t action = 0; action < coop::kActionCount; ++action) {
        bool& requested = *reinterpret_cast<bool*>(results + action * kResultStride + 0x1c);
        own[action] = requested;
        requested = g_remote[action].requested || g_remote[action].pulseRequested;
    }
    original(node, message, data);
    for (uint32_t action = 0; action < coop::kActionCount; ++action)
        *reinterpret_cast<bool*>(results + action * kResultStride + 0x1c) = own[action];
}

void SendInputs(coop::World& world, const coop::Peers& peers, uint32_t now, uintptr_t controller, uintptr_t lara) {
    const uintptr_t results = Results();
    if (!results) return;
    // A press lasts one frame there, less than the time between two messages.
    for (uint32_t action = 0; action < coop::kActionCount; ++action)
        g_pressed[action] |= *reinterpret_cast<const bool*>(results + action * kResultStride + 0x1c);
    if (now - g_sentAt < kInputEveryMs) return;
    static uint8_t tracks[coop::kActionCount * kTrackStride];
    if (!Read(controller + 0x30, tracks)) return;
    EventMessage m{};
    m.type = EventType::input;
    for (uint32_t action = 0; action < coop::kActionCount && m.input.count < coop::kInputMax; ++action) {
        const uint8_t* t = tracks + action * kTrackStride;
        coop::InputEntry e{};
        e.action = uint16_t(action);
        if (t[0x34] & 4) e.down |= kTracked;
        if (g_pressed[action]) e.down |= kRequested;
        memcpy(&e.analog, t + 0x20, sizeof e.analog);
        memcpy(e.direction, t, sizeof e.direction);
        if (e.down || e.analog != 0 || e.direction[0] != 0 || e.direction[1] != 0 || e.direction[2] != 0)
            m.input.entries[m.input.count++] = e;
    }
    memset(g_pressed, 0, sizeof g_pressed);
    if (now - g_sentAt < kInputRefreshMs && !memcmp(&m.input, &g_sent, sizeof g_sent)) return;
    g_sentAt = now;
    g_sent = m.input;
    world.SendToAll(peers, m);
    if (!npcs::InStruggle(lara)) return;
    const uintptr_t session = fn::StruggleOf(lara);
    m = {};
    m.type = EventType::struggle;
    if (Read(session + 0xc, m.struggle.meter) && Read(session + 0x10, m.struggle.state)) world.SendToAll(peers, m);
}

// Button mashing depends on the frame rate, so the meter itself is copied while both fight.
void FollowStruggle(uintptr_t lara) {
    constexpr uint32_t kFighting = 3;
    if (!g_haveStruggle || g_struggle.state != kFighting || !npcs::InStruggle(lara)) return;
    const uintptr_t session = fn::StruggleOf(lara);
    if (session && Get<uint32_t>(session + 0x10) == kFighting) *reinterpret_cast<float*>(session + 0xc) = g_struggle.meter;
}

}  // namespace

void __fastcall OnMiscInput(void* node, void*, int message, void* data) { Prompt(fn::RunMiscInput, node, message, data); }
void __fastcall OnAlternateAction(void* node, void*, int message, void* data) { Prompt(fn::RunAlternateAction, node, message, data); }
void __fastcall OnTimedAction(void* node, void*, int message, void* data) {
    // This node also looks for wrong buttons on the own device; those must not fail the watcher's copy.
    auto* checks = g_controller ? reinterpret_cast<uint8_t*>(uintptr_t(Get<uint32_t>(reinterpret_cast<uintptr_t>(node) + 0x2c))) : nullptr;
    uint8_t saved[6];
    if (checks) { memcpy(saved, checks + 0x11, sizeof saved); memset(checks + 0x11, 0, sizeof saved); }
    Prompt(fn::RunTimedAction, node, message, data);
    if (checks) memcpy(checks + 0x11, saved, sizeof saved);
}

void Receive(const EventMessage& e) {
    if (e.type == EventType::struggle) { g_struggle = e.struggle; g_haveStruggle = g_struggleTold = true; }
    if (e.type != EventType::input) return;
    for (auto& r : g_remote) { r.down = r.requested = false; r.analog = 0; r.direction = {}; }
    for (size_t i = 0; i < e.input.count; ++i) {
        const auto& in = e.input.entries[i];
        Remote& r = g_remote[in.action];
        // A press and its release can arrive within one frame: the pulse keeps the press for that frame.
        r.down = r.pulseDown = (in.down & kTracked) != 0;
        r.requested = r.pulseRequested = (in.down & kRequested) != 0;
        r.analog = in.analog;
        r.direction = {in.direction[0], in.direction[1], in.direction[2], 0};
    }
}

void Update(coop::World& world, const coop::Peers& peers, uint32_t now, uintptr_t lara, bool watching, bool acting) {
    const uintptr_t controller = Controller();
    // The friend's struggle ends without a word, and its last meter would hold hers in place.
    if (g_struggleTold) g_struggleAt = now;
    g_struggleTold = false;
    if (now - g_struggleAt > kStruggleSilentMs) g_haveStruggle = false;
    if (watching && controller) { Follow(controller); FollowStruggle(lara); }
    else GiveBack();
    for (auto& r : g_remote) r.pulseRequested = false;
    if (acting && peers.connected() && controller) SendInputs(world, peers, now, controller, lara);
    else memset(g_pressed, 0, sizeof g_pressed);
}

#ifdef TRCOOP_AUTOTEST
int Returned() { return g_returned; }
#endif

}  // namespace scene_input

#include "app/mod.h"

#include <windows.h>

#include "app/panel.h"
#include "engine/engine.h"
#include "engine/game.h"
#include "features/items.h"
#include "core/link.h"
#include "core/peers.h"
#include "platform/log.h"
#include "core/model_state.h"
#include "features/models.h"
#include "features/npcs.h"
#include "features/scene_libraries.h"
#include "platform/overlay.h"
#include "features/scenes.h"
#include "platform/steam.h"
#include "core/world.h"
#ifdef TRCOOP_AUTOTEST
#include "selftest/selftest.h"
#include "selftest/sharedtest.h"
#include "selftest/simpeer.h"
#endif

namespace mod {
namespace {

constexpr int kMaxFriends = 64;
constexpr int kReadsPerTick = 32, kEventsPerTick = 64;

#ifdef TRCOOP_AUTOTEST
bool ToSimulated(uint64_t to, int channel, const void* data, size_t size) { return simpeer::Deliver(to, channel, data, size); }
#else
bool ToSimulated(uint64_t, int, const void*, size_t) { return false; }
#endif

void SendPacket(void*, uint64_t to, const coop::Packet& packet) {
    if (ToSimulated(to, int(steam::Channel::control), &packet, sizeof packet)) return;
    steam::Send(steam::Channel::control, to, &packet, sizeof packet, packet.type == coop::Msg::hangup);
}

void SendWorld(void*, uint64_t to, coop::Lane lane, const void* data, size_t size) {
    const auto channel = lane == coop::Lane::npcs ? steam::Channel::npcs : steam::Channel::event;
    if (!ToSimulated(to, int(channel), data, size)) steam::Send(channel, to, data, uint32_t(size), lane == coop::Lane::sure);
}

coop::Peers g_peers(SendPacket, nullptr);
coop::World g_world(SendWorld, nullptr);
bool g_full;
bool g_details = true;
bool g_models = true;
#ifdef TRCOOP_DEV
bool g_preview = false;
#endif
coop::Snapshot g_local;
game::CaptureInfo g_capture;
game::ShotDetector g_shots;
steam::Friend g_friends[kMaxFriends];
int g_friendCount;
int g_selected = -1;  // -1: friend list closed

bool Pressed(int key, bool* down) {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    const bool now = pid == GetCurrentProcessId() && (GetAsyncKeyState(key) & 0x8000);
    const bool pressed = now && !*down;
    *down = now;
    return pressed;
}

void Keys(uint32_t now) {
    static bool f6, f7, f8, f9;
    if (Pressed(VK_F9, &f9)) g_details = !g_details;
#ifdef TRCOOP_DEV
    static bool f4, f10, f11;
    if (Pressed(VK_F4, &f4)) npcs::KillNearest();
    if (Pressed(VK_F10, &f10)) SetModels(!g_models);
    if (Pressed(VK_F11, &f11)) SetPreview(!g_preview);
#endif
    if (Pressed(VK_F6, &f6)) {
        if (g_selected < 0) {
            g_friendCount = steam::ListFriends(g_friends, kMaxFriends);
            g_selected = 0;
            Log("keys: friend list, %d entries", g_friendCount);
        } else if (++g_selected >= g_friendCount) {
            g_selected = -1;
        }
    }
    if (Pressed(VK_F7, &f7)) {
        if (auto* link = g_peers.Ringing()) {
            Log("keys: accept");
            steam::Accept(link->peer());
            link->Accept(now);
            g_selected = -1;
        } else if (g_selected >= 0 && g_selected < g_friendCount) {
            Log("keys: call %llu", static_cast<unsigned long long>(g_friends[g_selected].id));
            g_full = !g_peers.Call(g_friends[g_selected].id, now);
            g_selected = -1;
        }
    }
    if (Pressed(VK_F8, &f8)) {
        Log("keys: hang up");
        g_peers.HangUp(now);
        g_full = false;
        g_selected = -1;
    }
}

void ReceiveEvent(uint64_t from, const void* data, size_t size, uint32_t now) {
    coop::EventMessage message;
    if (!g_world.ReceiveEvent(g_peers, from, data, size, now, message)) return;
    scenes::Receive(from, message, now);
}

void Receive(uint32_t now) {
    for (uint64_t caller; (caller = steam::TakeRequest()) != 0;) {
        Log("link: session request from %llu", static_cast<unsigned long long>(caller));
        if (steam::IsFriend(caller)) {
            auto* link = g_peers.Incoming(caller, now);
            // The peer we are already talking to needs no second confirmation.
            if (link && link->state() != coop::State::ringing) steam::Accept(caller);
        }
    }
    unsigned char buffer[sizeof(coop::Packet)];
    uint64_t from = 0;
    uint32_t size = 0;
    for (int i = 0; i < kReadsPerTick && steam::Read(steam::Channel::control, &from, buffer, sizeof buffer, &size); i++)
        if (steam::IsFriend(from)) g_peers.Receive(from, buffer, size, now);
    unsigned char pose[sizeof(animation::Chunk)];
    for (int i = 0; i < 64 && steam::Read(steam::Channel::pose, &from, pose, sizeof pose, &size); ++i)
        if (steam::IsFriend(from)) models::ReceivePose(g_peers, from, pose, size, now);
    unsigned char list[sizeof(coop::NpcMessage)];
    for (int i = 0; i < kEventsPerTick && steam::Read(steam::Channel::npcs, &from, list, sizeof list, &size); ++i)
        if (steam::IsFriend(from)) g_world.ReceiveNpcs(g_peers, from, list, size, now);
    unsigned char event[sizeof(coop::EventMessage)];
    for (int i = 0; i < kEventsPerTick && steam::Read(steam::Channel::event, &from, event, sizeof event, &size); ++i)
        if (steam::IsFriend(from)) ReceiveEvent(from, event, size, now);
}

#ifdef TRCOOP_AUTOTEST
void ReceiveSimulated(uint32_t now) {
    simpeer::Tick(now, g_local);
    static animation::Frame pose;
    if (models::LocalPose(now, pose)) simpeer::Pose(now, pose);
    while (const uint64_t id = simpeer::TakeCall()) g_peers.Call(id, now);
    unsigned char buffer[sizeof(coop::NpcMessage) > sizeof(coop::EventMessage) ? sizeof(coop::NpcMessage) : sizeof(coop::EventMessage)];
    uint32_t size = 0;
    uint64_t from = 0;
    while (simpeer::Take(7, buffer, sizeof buffer, &size, &from)) g_peers.Receive(from, buffer, size, now);
    unsigned char chunk[sizeof(animation::Chunk)];
    while (simpeer::Take(8, chunk, sizeof chunk, &size, &from)) models::ReceivePose(g_peers, from, chunk, size, now);
    while (simpeer::Take(9, buffer, sizeof buffer, &size, &from)) ReceiveEvent(from, buffer, size, now);
    while (simpeer::Take(10, buffer, sizeof buffer, &size, &from)) g_world.ReceiveNpcs(g_peers, from, buffer, size, now);
}
#endif

void SendPose(uint32_t now) {
    static uint32_t sentAt = now - animation::kEveryMs, sequence = 0;
    if (now - sentAt < animation::kEveryMs || !g_peers.connected()) return;
    sentAt = now;
    animation::Frame frame;
    if (!models::LocalPose(now, frame) || !animation::SameActor(frame.state, g_local)) return;
    ++sequence;
    for (int i = 0; i < coop::kMaxPeers; ++i) {
        const auto& link = g_peers.at(i);
        const auto* remote = link.peerSnapshot(now);
        if (!remote || !coop::NeedsPoses(g_local, *remote)) continue;
        float distance = 0;
        for (int axis = 0; axis < 3; ++axis) {
            const float d = remote->position[axis] - frame.state.position[axis]; distance += d*d;
        }
        if (distance > models::kKeepRange*models::kKeepRange) continue;
        animation::Chunk chunk;
        for (int part = 0; part < animation::Parts(frame.count); ++part)
            if (animation::MakeChunk(frame, sequence, part, chunk)) steam::Send(steam::Channel::pose, link.peer(), &chunk, sizeof chunk, false);
    }
}

// False: another exe, of which nothing may be read.
bool KnownBuild() {
    static const bool known = [] {
        const bool ok = game::Matches(reinterpret_cast<const uint8_t*>(engine::Base()));
        Log("game: %s", ok ? "known build, shot detection on" : "unknown build, shot detection off");
        return ok;
    }();
    return known;
}

void LogCapture() {
    static game::CaptureInfo last;
    if (!strcmp(last.reason, g_capture.reason) && last.failedAddress == g_capture.failedAddress &&
        last.mainState == g_capture.mainState && last.levelDone == g_capture.levelDone && last.mode == g_capture.mode) return;
    Log("capture: %s read-failure 0x%08x main %u levelDone %u mode %u", g_capture.reason,
        g_capture.failedAddress, g_capture.mainState, g_capture.levelDone, g_capture.mode);
    last = g_capture;
}

void LogLocal(uint32_t now) {
    static coop::Snapshot last;
    static uint32_t loggedAt;
    static bool first = true;
    if (!first && last.flags == g_local.flags && last.instance == g_local.instance &&
        last.checkpoint == g_local.checkpoint && last.checkpointUnit == g_local.checkpointUnit &&
        !strcmp(last.area, g_local.area) && last.unit == g_local.unit && !((g_local.flags & coop::Playing) && now - loggedAt >= 5000)) return;
    Log("snapshot: flags %u area %s instance %u pos %.1f %.1f %.1f yaw %.3f checkpoint %d:%d unit %u at %.0f %.0f %.0f",
        g_local.flags, g_local.area, g_local.instance, g_local.position[0], g_local.position[1],
        g_local.position[2], g_local.yaw, g_local.checkpointUnit, g_local.checkpoint,
        g_local.unit, g_local.origin[0], g_local.origin[1], g_local.origin[2]);
    first = false; last = g_local; loggedAt = now;
}

void SampleLocal(uint32_t now) {
    static uint32_t sampledAt = now - coop::kSendEveryMs;
    if (now - sampledAt < coop::kSendEveryMs) return;
    sampledAt = now;
    if (game::ReadSnapshot(reinterpret_cast<const uint8_t*>(engine::Base()), &g_local, &g_capture) && (g_local.flags & coop::Playing)) {
        if (scenes::TakesPlayer()) g_local.flags |= coop::InScene;
        if (!(g_local.flags & coop::Dead) && scenes::Busy()) g_local.flags |= coop::Busy;
    }
    LogCapture();
    LogLocal(now);
}

void LogRenderer() {
    static int renderer = -2;
    const int current = game::Renderer();
    if (current == renderer) return;
    renderer = current;
    Log("game: renderer %s", current == 1 ? "DirectX 11" : current == 0 ? "DirectX 9" : "unknown");
}

// Lara fires a weapon, or did a moment ago.
bool Shooting(uint32_t now) {
    uint32_t owner = 0, count = 0;
    if (!game::ReadShots(&owner, &count)) owner = count = 0;
    if (owner && owner == g_shots.owner && count != g_shots.count) Log("game: shot counter %u", count);
    return g_shots.Update(owner, count, now);
}

void LogChanges(bool ready) {
    static coop::State states[coop::kMaxPeers]{};
    static uint64_t peers[coop::kMaxPeers]{};
    static int routes[coop::kMaxPeers] = {-1, -1, -1};
    const char* names[] = {"idle", "calling", "ringing", "connected", "lost", "no answer"};
    for (int i = 0; i < coop::kMaxPeers; ++i) {
        const auto& link = g_peers.at(i);
        if (link.peer() != peers[i]) routes[i] = -1;
        if (link.state() != states[i] || link.peer() != peers[i]) {
            states[i] = link.state();
            peers[i] = link.peer();
            Log("link: slot %d peer %llu %s", i, static_cast<unsigned long long>(peers[i]), names[int(states[i])]);
        }
        steam::Session session{};
        if (ready && link.peer() && steam::GetSession(link.peer(), &session) && session.active &&
            session.relay != routes[i]) {
            routes[i] = session.relay;
            Log("link: slot %d steam route %s, error %u", i, routes[i] ? "relay" : "direct", session.error);
        }
    }
}

void LogWorld() {
    static uint64_t decider;
    static uint32_t area;
    static size_t deaths;
    const auto& claim = g_world.claim();
    if (claim.decider() != decider || claim.area() != area) {
        decider = claim.decider();
        area = claim.area();
        Log("world: area %08x, %s", area, !decider ? "waiting" : claim.deciding() ? "this game decides" : "a friend's game decides");
    }
    if (g_world.deaths().size() != deaths) {
        deaths = g_world.deaths().size();
        Log("world: %u deaths on record", unsigned(deaths));
    }
}

// Shows whether ticks keep their rate, also while the window is unfocused.
void LogRate(uint32_t now) {
    static uint32_t start, ticks, last = ~0u;
    if (!start) {
        start = now;
        Log("tick: first, thread %lu", GetCurrentThreadId());
    }
    ticks++;
    if (now - start < 5000) return;
    const uint32_t rate = ticks * 1000 / (now - start);
    // Only when the rate halves or doubles, or the log would fill with it.
    if (last == ~0u || rate > last * 2 || rate * 2 < last) {
        Log("tick: %u per second, %lu frames drawn", rate, overlay::Frames());
        last = rate;
    }
    start = now;
    ticks = 0;
}

}  // namespace

#ifdef TRCOOP_DEV
void SetModels(bool on) {
    g_models = on;
    Log("keys: models %s", on ? "on" : "off");
}

void SetPreview(bool on) {
    g_preview = on;
    models::SetPreview(on);
    if (on) g_models = true;
    Log("keys: local model preview %s", on ? "on" : "off");
}
#endif

#ifdef TRCOOP_AUTOTEST
coop::World& World() { return g_world; }
const coop::Snapshot& Local() { return g_local; }
void DisconnectSimulated() {
    g_peers.HangUp(GetTickCount());
    simpeer::StopAll();
}
void AddSimulated(bool decides) { simpeer::Start(decides, steam::Self()); }
void ConnectSimulated(bool decides) {
    DisconnectSimulated();
    AddSimulated(decides);
}
bool SeesSimulated() {
    const coop::Link* link = g_peers.Find(simpeer::Id());
    return simpeer::Connected() && link && link->peerSnapshot(GetTickCount());
}
#endif

void Tick() {
    static const bool installed = overlay::Install();
    const uint32_t now = GetTickCount();
    LogRate(now);

    const bool ready = steam::Init();
    if (ready) {
        Keys(now);
        Receive(now);
#ifdef TRCOOP_AUTOTEST
        ReceiveSimulated(now);
#endif
    }
    bool shooting = false;
    if (KnownBuild()) {
        scene_libraries::Tick();
        SampleLocal(now);
        LogRenderer();
        shooting = Shooting(now);
    } else {
        g_local = {};
        g_capture.reason = "unsupported-build";
    }
#ifdef TRCOOP_AUTOTEST
    selftest::Tick(now, (g_local.flags & coop::Playing) && !strcmp(g_capture.reason, "ok"), g_peers.at(0).peer() != 0);
#endif
    if (ready) g_peers.Tick(now, shooting, g_local);
    if (ready) {
        g_world.SetSelf(steam::Self());
        g_world.Tick(now, g_peers, g_local, g_capture.savedAt);
    }
    LogWorld();
    npcs::Publish(g_world, g_peers, g_local);
    scenes::Publish(g_world, g_peers, steam::Self(), g_local);
    items::Tick(g_world, g_peers, g_local, now);
    models::ShareLook(g_world, g_peers, g_local, now);
    models::Publish(g_peers, g_world, g_local, now, g_models && !scenes::TakesPlayer());
    if (ready) SendPose(now);
    LogChanges(ready);

    if (!installed) return;
    bool preview = false;
#ifdef TRCOOP_DEV
    preview = g_preview;
#endif
    panel::Show({ready, shooting, g_details, g_full, g_models, preview, g_peers, g_peers.Ringing(), g_world, g_local, g_capture.reason, g_friends, g_friendCount, g_selected}, now);
}

}  // namespace mod

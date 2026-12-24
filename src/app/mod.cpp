#include "app/mod.h"

#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

#include "engine/game.h"
#include "features/items.h"
#include "core/link.h"
#include "core/peers.h"
#include "platform/log.h"
#include "core/model_state.h"
#include "features/models.h"
#include "features/npcs.h"
#include "platform/overlay.h"
#include "features/scenes.h"
#include "platform/steam.h"
#include "core/world.h"
#include "platform/build_id.h"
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
bool ToSimulated(uint64_t to, int channel, const void* data, size_t size) {
    if (!simpeer::Id() || to != simpeer::Id()) return false;
    simpeer::Deliver(channel, data, size);
    return true;
}
#else
bool ToSimulated(uint64_t, int, const void*, size_t) { return false; }
#endif

void SendPacket(void*, uint64_t to, const coop::Packet& packet) {
    if (ToSimulated(to, 7, &packet, sizeof packet)) return;
    steam::Send(to, &packet, sizeof packet, packet.type == coop::Msg::hangup);
}

void SendWorld(void*, uint64_t to, bool reliable, const void* data, size_t size) {
    if (ToSimulated(to, reliable ? 9 : 10, data, size)) return;
    if (reliable) steam::SendEvent(to, data, uint32_t(size));
    else steam::SendNpcs(to, data, uint32_t(size));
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
    for (int i = 0; i < kReadsPerTick && steam::Read(&from, buffer, sizeof buffer, &size); i++)
        if (steam::IsFriend(from)) g_peers.Receive(from, buffer, size, now);
    unsigned char pose[sizeof(animation::Chunk)];
    for (int i = 0; i < 64 && steam::ReadPose(&from, pose, sizeof pose, &size); ++i)
        if (steam::IsFriend(from)) models::ReceivePose(g_peers, from, pose, size, now);
    unsigned char list[sizeof(coop::NpcMessage)];
    for (int i = 0; i < kEventsPerTick && steam::ReadNpcs(&from, list, sizeof list, &size); ++i)
        if (steam::IsFriend(from)) g_world.ReceiveNpcs(g_peers, from, list, size, now);
    unsigned char event[sizeof(coop::EventMessage)];
    for (int i = 0; i < kEventsPerTick && steam::ReadEvent(&from, event, sizeof event, &size); ++i)
        if (steam::IsFriend(from)) ReceiveEvent(from, event, size, now);
}

#ifdef TRCOOP_AUTOTEST
bool g_simulatedCalled;
void ReceiveSimulated(uint32_t now) {
    const uint64_t from = simpeer::Id();
    if (!from) return;
    simpeer::Tick(now, g_local);
    static animation::Frame pose;
    if (models::LocalPose(now, pose)) simpeer::Pose(now, pose);
    // Called only once it decides on its own, since a newcomer follows whoever decides already, whatever its id.
    if (!g_simulatedCalled && simpeer::Deciding()) { g_simulatedCalled = true; g_peers.Call(from, now); }
    unsigned char buffer[sizeof(coop::NpcMessage)];
    uint32_t size = 0;
    while (simpeer::Take(7, buffer, sizeof buffer, &size)) g_peers.Receive(from, buffer, size, now);
    unsigned char chunk[sizeof(animation::Chunk)];
    while (simpeer::Take(8, chunk, sizeof chunk, &size)) models::ReceivePose(g_peers, from, chunk, size, now);
    while (simpeer::Take(9, buffer, sizeof buffer, &size)) ReceiveEvent(from, buffer, size, now);
    while (simpeer::Take(10, buffer, sizeof buffer, &size)) g_world.ReceiveNpcs(g_peers, from, buffer, size, now);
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
        if (!remote || !coop::SameArea(frame.state, *remote)) continue;
        float distance = 0;
        for (int axis = 0; axis < 3; ++axis) {
            const float d = remote->position[axis] - frame.state.position[axis]; distance += d*d;
        }
        if (distance > models::kKeepRange*models::kKeepRange) continue;
        animation::Chunk chunk;
        for (int part = 0; part < animation::Parts(frame.count); ++part)
            if (animation::MakeChunk(frame, sequence, part, chunk)) steam::SendPose(link.peer(), &chunk, sizeof chunk);
    }
}

bool Shooting(uint32_t now) {
    static const uint8_t* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
    static const bool supported = [] {
        const bool ok = game::Matches(base);
        Log("game: %s", ok ? "known build, shot detection on" : "unknown build, shot detection off");
        return ok;
    }();
    if (!supported) { g_local = {}; g_capture.reason = "unsupported-build"; return false; }
    static uint32_t sampledAt = now - coop::kSendEveryMs;
    if (now - sampledAt >= coop::kSendEveryMs) {
        sampledAt = now;
        game::ReadSnapshot(base, &g_local, &g_capture);
        static game::CaptureInfo lastCapture;
        if (strcmp(lastCapture.reason, g_capture.reason) || lastCapture.failedAddress != g_capture.failedAddress ||
            lastCapture.mainState != g_capture.mainState || lastCapture.levelDone != g_capture.levelDone ||
            lastCapture.mode != g_capture.mode) {
            Log("capture: %s read-failure 0x%08x main %u levelDone %u mode %u", g_capture.reason,
                g_capture.failedAddress, g_capture.mainState, g_capture.levelDone, g_capture.mode);
            lastCapture = g_capture;
        }
        static coop::Snapshot last;
        static uint32_t loggedAt;
        static bool first = true;
        if (first || last.flags != g_local.flags || last.instance != g_local.instance ||
            last.checkpoint != g_local.checkpoint || last.checkpointUnit != g_local.checkpointUnit ||
            strcmp(last.area, g_local.area) != 0 ||
            ((g_local.flags & coop::Playing) && now - loggedAt >= 5000)) {
            Log("snapshot: flags %u area %s instance %u pos %.1f %.1f %.1f yaw %.3f checkpoint %d:%d",
                g_local.flags, g_local.area, g_local.instance, g_local.position[0], g_local.position[1],
                g_local.position[2], g_local.yaw, g_local.checkpointUnit, g_local.checkpoint);
            first = false; last = g_local; loggedAt = now;
        }
    }

    static int renderer = -2;
    const int current = game::Renderer(base);
    if (current != renderer) {
        renderer = current;
        Log("game: renderer %s", current == 1 ? "DirectX 11" : current == 0 ? "DirectX 9" : "unknown");
    }

    uint32_t owner = 0, count = 0;
    if (!game::ReadShots(base, &owner, &count)) owner = count = 0;
    if (owner && owner == g_shots.owner && count != g_shots.count) Log("game: shot counter %u", count);
    return g_shots.Update(owner, count, now);
}

struct Text {
    overlay::Panel& panel;
    int line = 0;

    void Add(const wchar_t* format, ...) {
        if (line >= overlay::kLines) return;
        va_list args;
        va_start(args, format);
        _vsnwprintf(panel.lines[line], overlay::kLineChars - 1, format, args);
        va_end(args);
        line++;
    }
};

int Metres(const float a[3], const float b[3]) {
    return int(sqrtf((a[0]-b[0])*(a[0]-b[0]) + (a[1]-b[1])*(a[1]-b[1]) + (a[2]-b[2])*(a[2]-b[2])) / 100.f + .5f);
}

void SceneText(Text& text, uint32_t now) {
    const scenes::Status scene = scenes::Current();
    wchar_t name[64] = L"";
    if (scene.watching) {
        steam::Name(scene.watching, name, 64);
        text.Add(L"Watching %ls", name);
    } else if (scene.holding) {
        for (int i = 0; i < coop::kMaxPeers; ++i) {
            const auto* remote = g_peers.at(i).peerSnapshot(now, coop::kLostAfterMs);
            if (!remote || !coop::SameArea(g_local, *remote)) continue;
            steam::Name(g_peers.at(i).peer(), name, 64);
            text.Add(L"%ls is too far: %d m", name, Metres(remote->position, scene.spot));
        }
    } else if (scene.invitedBy) {
        steam::Name(scene.invitedBy, name, 64);
        text.Add(L"%ls waits for you: %d m", name, Metres(g_local.position, scene.spot));
    }
}

void Status(Text& text, bool ready, uint32_t now) {
    if (!ready) {
        text.Add(L"offline (Steam not ready)");
        return;
    }
    const wchar_t* shown = g_models ? L"on" : L"off";
#ifdef TRCOOP_DEV
    if (g_models && g_preview) shown = L"preview";
#endif
    text.Add(L"%d/4 connected | Models %d, animated %d (%ls)", g_peers.connected() + 1, models::Visible(), models::Animated(), shown);
    SceneText(text, now);
    const bool details = g_details && g_selected < 0;
    if (details) {
        if (g_local.flags & coop::Playing) {
            text.Add(L"You: %hs  XYZ %.0f %.0f %.0f", g_local.area,
                     g_local.position[0], g_local.position[1], g_local.position[2]);
            if (g_local.flags & coop::Checkpoint)
                text.Add(L"CP %d:%d | %hs", g_local.checkpointUnit, g_local.checkpoint, models::Status());
            else text.Add(L"Checkpoint unavailable | %hs", models::Status());
        } else text.Add(L"You: unavailable (%hs)", g_capture.reason);
        if (g_peers.connected() && npcs::Alive()) {
            const auto& claim = g_world.claim();
            if (claim.deciding()) text.Add(L"Enemies: %d, this game decides", npcs::Alive());
            else if (claim.decider()) text.Add(L"Enemies: %d, %u shared, %u could not be created", npcs::Alive(),
                                               unsigned(g_world.book().paired()), unsigned(g_world.book().missing()));
        }
    }
    if (g_full) text.Add(L"All 3 peer slots occupied; F8 disconnect");
    const auto* ringing = g_peers.Ringing();
    const wchar_t* states[] = {L"idle", L"calling", L"F7 accept / F8 dismiss",
                              L"connected", L"lost", L"no answer"};
    // Put the invitation F7 will accept first, then every other occupied slot.
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < coop::kMaxPeers; ++i) {
        const auto& link = g_peers.at(i);
        if (!link.peer() || ((&link == ringing) != (pass == 0))) continue;
        wchar_t name[64] = L"";
        steam::Name(link.peer(), name, 64);
        steam::Session session{};
        const bool known = steam::GetSession(link.peer(), &session);
        if (link.peerProtocol()) text.Add(L"%ls: incompatible v%u", name, link.peerProtocol());
        else if (known && session.error) text.Add(L"%ls: Steam error %u", name, session.error);
        else if (link.state() == coop::State::connected)
            text.Add(L"%d %ls: %ls, %d ms", i + 1, name,
                     known && session.active ? (session.relay ? L"relay" : L"direct") : L"connected",
                     link.pingMs());
        else text.Add(L"%ls: %ls", name, states[int(link.state())]);
        if (details && link.state() == coop::State::connected) {
            const auto* remote = link.peerSnapshot(now);
            if (!remote) text.Add(L"  menu/loading or stale state");
            else if (!coop::SameArea(g_local, *remote)) text.Add(L"  other area: %hs", remote->area);
            else {
                const float dx = remote->position[0] - g_local.position[0];
                const float dy = remote->position[1] - g_local.position[1];
                const float dz = remote->position[2] - g_local.position[2];
                text.Add(L"  %.0f units, Z %+.0f | %ls | CP %d:%d", sqrtf(dx*dx + dy*dy + dz*dz), dz,
                         remote->flags & coop::Dead ? L"dead" : remote->flags & coop::Paused ? L"paused" : L"alive",
                         remote->flags & coop::Checkpoint ? remote->checkpointUnit : -1,
                         remote->flags & coop::Checkpoint ? remote->checkpoint : -1);
            }
        }
    }
}
void FriendList(Text& text) {
    if (g_selected < 0) {
#ifdef TRCOOP_DEV
        text.Add(L"F4 kill F6 friends F8 hang up F9 details F10 models F11 preview");
#else
        text.Add(L"F6 friends F8 hang up F9 details");
#endif
        return;
    }
    if (!g_friendCount) {
        text.Add(L"no friends online (F6 close)");
        return;
    }
    text.Add(L"F6 next, F7 call:");
    const int first = g_selected > 1 ? g_selected - 1 : 0;
    for (int i = first; i < g_friendCount && text.line < overlay::kLines - 1; i++)
        text.Add(L"%ls %ls%ls", i == g_selected ? L"▶" : L"   ", g_friends[i].name,
                 g_friends[i].inGame ? L" (in Tomb Raider)" : L"");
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
    if (!simpeer::Id()) return;
    g_peers.HangUp(GetTickCount());
    simpeer::Stop();
}
void ConnectSimulated(bool decides) {
    DisconnectSimulated();
    simpeer::Start(decides, steam::Self());
    g_simulatedCalled = false;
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
    const bool shooting = Shooting(now);
#ifdef TRCOOP_AUTOTEST
    selftest::Tick(now, (g_local.flags & coop::Playing) && !strcmp(g_capture.reason, "ok"), g_peers.at(0).peer() != 0);
#endif
    if (ready) g_peers.Tick(now, shooting, g_local);
    if (ready) {
        g_world.SetSelf(steam::Self());
        g_world.Tick(now, g_peers, g_local);
    }
    LogWorld();
    npcs::Publish(g_world, g_peers, g_local);
    scenes::Publish(g_world, g_peers, steam::Self(), g_local);
    items::Tick(g_world, g_peers, g_local, now);
    models::Publish(g_peers, now, g_models && !scenes::Playing());
    if (ready) SendPose(now);
    LogChanges(ready);

    if (!installed) return;
    overlay::Panel panel;
    panel.color = shooting || g_peers.firing()             ? overlay::Color::blue
                  : g_peers.connected() > 0  ? overlay::Color::green
                                                              : overlay::Color::grey;
    Text text{panel};
    Status(text, ready, now);
    panel.radar = (g_local.flags & coop::Playing) != 0;
    for (int i = 0; i < coop::kMaxPeers; ++i) {
        const auto* remote = g_peers.at(i).peerSnapshot(now);
        if (!remote || !coop::SameArea(g_local, *remote)) continue;
        const float dx = (remote->position[0] - g_local.position[0]) / 2000.f;
        const float dy = (remote->position[1] - g_local.position[1]) / 2000.f;
        if (fabsf(dx) > 1 || fabsf(dy) > 1) continue;
        panel.blips[i] = {int(dx * 1000), int(dy * 1000), true, (remote->flags & coop::Dead) != 0};
    }
    if (ready) FriendList(text);
    text.Add(L"trcoop v%u %hs", coop::kProtocol, EXPANDED_TEXT_OF(BUILD_ID));
    overlay::Publish(panel);
}

}  // namespace mod

#include "mod.h"

#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

#include "game.h"
#include "killlog.h"
#include "kills.h"
#include "link.h"
#include "peers.h"
#include "log.h"
#include "models.h"
#include "overlay.h"
#include "steam.h"
#include "build_id.h"
#ifdef TRCOOP_AUTOTEST
#include "selftest.h"
#endif

namespace mod {
namespace {

constexpr int kMaxFriends = 64;
constexpr int kReadsPerTick = 32;

void SendPacket(void*, uint64_t to, const coop::Packet& packet) {
    steam::Send(to, &packet, sizeof packet, packet.type == coop::Msg::hangup);
}

void SendKillMessage(void*, uint64_t to, const void* data, size_t size) {
    steam::SendKill(to, data, uint32_t(size));
}

coop::Peers g_peers(SendPacket, nullptr);
coop::KillNet g_kills(SendKillMessage, nullptr);
bool g_full;
bool g_details = true;
bool g_models = true, g_preview = false;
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

#ifdef TRCOOP_DEV
// Replays a kill of the nearest NPC through the remote-kill path (the record also stays in the set).
void KillNearest() {
    static uint32_t tried[8];  // ids already replayed: a body may keep the NPC flag
    static unsigned triedCount;
    uint32_t id = 0, flags = 0;
    if (!(g_local.flags & coop::Playing) || !kills::NearestNpc(&id, &flags, 3000.f, false, tried, triedCount < 8 ? triedCount : 8)) {
        Log("keys: kill nearest: no NPC in range");
        return;
    }
    Log("keys: kill nearest: id %u flags 0x%04x area %s", id, flags, g_local.area);
    tried[triedCount++ % 8] = id;
    ReplayKill(id);
}
#endif

void Keys(uint32_t now) {
    static bool f6, f7, f8, f9;
    if (Pressed(VK_F9, &f9)) g_details = !g_details;
#ifdef TRCOOP_DEV
    static bool f4, f10, f11;
    if (Pressed(VK_F4, &f4)) KillNearest();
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
    unsigned char kill[sizeof(coop::KillMessage)];
    for (int i = 0; i < 16 && steam::ReadKill(&from, kill, sizeof kill, &size); ++i)
        if (steam::IsFriend(from)) {
            const size_t added = g_kills.Receive(g_peers, from, kill, size);
            if (added) Log("kills: %u new from %llu", unsigned(added), static_cast<unsigned long long>(from));
        }
}

void ShareKills() {
    uint32_t ids[16];
    for (size_t n = kills::Drain(ids, 16), i = 0; i < n; ++i) {
        if (!(g_local.flags & coop::Playing)) { Log("kills: dropped local kill %u, no level state", ids[i]); continue; }
        Log("kills: local kill id %u area %s", ids[i], g_local.area);
        g_kills.Local(g_peers, {ids[i], coop::AreaHash(g_local.area)});
    }
    g_kills.Tick(g_peers);
}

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
        if (distance > 2000.f*2000.f) continue;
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

void Status(Text& text, bool ready, uint32_t now) {
    if (!ready) {
        text.Add(L"offline (Steam not ready)");
        return;
    }
    text.Add(L"%d/4 connected | Models %d, animated %d (%ls)", g_peers.connected() + 1, models::Visible(), models::Animated(),
             g_models ? (g_preview ? L"preview" : L"on") : L"off");
    const bool details = g_details && g_selected < 0;
    if (details) {
        if (g_local.flags & coop::Playing) {
            text.Add(L"You: %hs  XYZ %.0f %.0f %.0f", g_local.area,
                     g_local.position[0], g_local.position[1], g_local.position[2]);
            if (g_local.flags & coop::Checkpoint)
                text.Add(L"CP %d:%d | %hs", g_local.checkpointUnit, g_local.checkpoint, models::Status());
            else text.Add(L"Checkpoint unavailable | %hs", models::Status());
        } else text.Add(L"You: unavailable (%hs)", g_capture.reason);
        if (g_kills.log().size() || kills::RuntimeBorn())
            text.Add(L"Kills: %u shared, %u replayed here, %u not shared", unsigned(g_kills.log().size()), kills::Applied(),
                     kills::RuntimeBorn());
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
    if (on) g_models = true;
    Log("keys: local model preview %s", on ? "on" : "off");
}

bool ReplayKill(uint32_t id) {
    if (!(g_local.flags & coop::Playing)) return false;
    return g_kills.log().Add({id, coop::AreaHash(g_local.area)}, false);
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
    }
    const bool shooting = Shooting(now);
#ifdef TRCOOP_AUTOTEST
    selftest::Tick(now, (g_local.flags & coop::Playing) && !strcmp(g_capture.reason, "ok"), g_peers.at(0).peer() != 0);
#endif
    if (ready) g_peers.Tick(now, shooting, g_local);
    if (ready) ShareKills();
    kills::Publish(g_kills.log(), g_local);
    models::Publish(g_peers, now, g_models, g_preview);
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

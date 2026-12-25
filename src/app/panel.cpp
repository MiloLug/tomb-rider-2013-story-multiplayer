#include "app/panel.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>

#include "core/scene.h"
#include "features/models.h"
#include "features/npcs.h"
#include "features/scenes.h"
#include "platform/build_id.h"
#include "platform/overlay.h"

namespace panel {
namespace {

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

float Distance(const float a[3], const float b[3]) {
    return sqrtf((a[0]-b[0])*(a[0]-b[0]) + (a[1]-b[1])*(a[1]-b[1]) + (a[2]-b[2])*(a[2]-b[2]));
}

void SceneText(Text& text, const View& v, uint32_t now) {
    const scenes::Status scene = scenes::Current();
    wchar_t name[64] = L"";
    if (scene.watching) {
        steam::Name(scene.watching, name, 64);
        text.Add(L"Watching %ls", name);
    } else if (scene.holding) {
        const coop::Snapshot* near[coop::kMaxPeers]{};
        int friends = 0;
        bool named = false, apart = false;
        for (int i = 0; i < coop::kMaxPeers; ++i) {
            const auto* remote = v.peers.at(i).peerSnapshot(now, coop::kLostAfterMs);
            if (!remote || (remote->flags & coop::Dead) || !coop::SameArea(v.local, *remote)) continue;
            const float away = Distance(remote->position, v.local.position);
            if (away <= coop::kSceneRadius) {
                for (int j = 0; j < friends; ++j) apart |= Distance(near[j]->position, remote->position) > coop::kSceneRadius;
                near[friends++] = remote;
                continue;
            }
            named = true;
            steam::Name(v.peers.at(i).peer(), name, 64);
            text.Add(L"%ls is too far: %.1f m", name, double(away / 100));
        }
        if (!named && apart) text.Add(L"Friends are too far from each other");
        else if (!named && Distance(v.local.position, scene.spot) > coop::kSceneSpotRange) text.Add(L"Go back to where the scene waits");
    } else if (scene.invitedBy) {
        for (int i = 0; i < coop::kMaxPeers; ++i) {
            const auto* remote = v.peers.at(i).peer() == scene.invitedBy ? v.peers.at(i).peerSnapshot(now, coop::kLostAfterMs) : nullptr;
            if (!remote) continue;
            steam::Name(scene.invitedBy, name, 64);
            text.Add(L"%ls waits for you: %.1f m", name, double(Distance(v.local.position, remote->position) / 100));
        }
    }
}

void OwnDetails(Text& text, const View& v) {
    if (v.local.flags & coop::Playing) {
        text.Add(L"You: %hs  XYZ %.0f %.0f %.0f", v.local.area,
                 v.local.position[0], v.local.position[1], v.local.position[2]);
        if (v.local.flags & coop::Checkpoint)
            text.Add(L"CP %d:%d | %hs", v.local.checkpointUnit, v.local.checkpoint, models::Status());
        else text.Add(L"Checkpoint unavailable | %hs", models::Status());
    } else text.Add(L"You: unavailable (%hs)", v.captureReason);
    if (v.peers.connected() && npcs::Alive()) {
        const auto& claim = v.world.claim();
        if (claim.deciding()) text.Add(L"Enemies: %d, this game decides", npcs::Alive());
        else if (claim.decider()) text.Add(L"Enemies: %d, %u shared, %u could not be created", npcs::Alive(),
                                           unsigned(v.world.book().paired()), unsigned(v.world.book().missing()));
    }
}

// A friend, and with details a second line of where they are.
void PeerLine(Text& text, const View& v, int i, bool details, uint32_t now) {
    const auto& link = v.peers.at(i);
    const wchar_t* states[] = {L"idle", L"calling", L"F7 accept / F8 dismiss",
                              L"connected", L"lost", L"no answer"};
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
        else if (!coop::SameArea(v.local, *remote)) text.Add(L"  other area: %hs", remote->area);
        else {
            text.Add(L"  %.0f units, Z %+.0f | %ls | CP %d:%d", Distance(remote->position, v.local.position), remote->position[2] - v.local.position[2],
                     remote->flags & coop::Dead ? L"dead" : remote->flags & coop::Paused ? L"paused" : L"alive",
                     remote->flags & coop::Checkpoint ? remote->checkpointUnit : -1,
                     remote->flags & coop::Checkpoint ? remote->checkpoint : -1);
        }
    }
}

void Status(Text& text, const View& v, uint32_t now) {
    if (!v.ready) {
        text.Add(L"offline (Steam not ready)");
        return;
    }
    const wchar_t* shown = v.models ? L"on" : L"off";
#ifdef TRCOOP_DEV
    if (v.models && v.preview) shown = L"preview";
#endif
    text.Add(L"%d/4 connected | Models %d, animated %d (%ls)", v.peers.connected() + 1, models::Visible(), models::Animated(), shown);
    SceneText(text, v, now);
    const bool details = v.details && v.selected < 0;
    if (details) OwnDetails(text, v);
    if (v.full) text.Add(L"All 3 peer slots occupied; F8 disconnect");
    // Put the invitation F7 will accept first, then every other occupied slot.
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < coop::kMaxPeers; ++i) {
        const auto& link = v.peers.at(i);
        if (!link.peer() || ((&link == v.ringing) != (pass == 0))) continue;
        PeerLine(text, v, i, details, now);
    }
}

void KeyHelp(Text& text) {
#ifdef TRCOOP_DEV
    text.Add(L"F4 kill F6 friends F8 hang up F9 details F10 models F11 preview");
#else
    text.Add(L"F6 friends F8 hang up F9 details");
#endif
}

void FriendList(Text& text, const View& v) {
    if (!v.friendCount) {
        text.Add(L"no friends online (F6 close)");
        return;
    }
    text.Add(L"F6 next, F7 call:");
    const int first = v.selected > 1 ? v.selected - 1 : 0;
    for (int i = first; i < v.friendCount && text.line < overlay::kLines - 1; i++)
        text.Add(L"%ls %ls%ls", i == v.selected ? L"▶" : L"   ", v.friends[i].name,
                 v.friends[i].inGame ? L" (in Tomb Raider)" : L"");
}

}  // namespace

void Show(const View& v, uint32_t now) {
    overlay::Panel panel;
    panel.color = v.shooting || v.peers.firing() ? overlay::Color::blue : v.peers.connected() ? overlay::Color::green : overlay::Color::grey;
    Text text{panel};
    Status(text, v, now);
    panel.radar = (v.local.flags & coop::Playing) != 0;
    for (int i = 0; i < coop::kMaxPeers; ++i) {
        const auto* remote = v.peers.at(i).peerSnapshot(now);
        if (!remote || !coop::SameArea(v.local, *remote)) continue;
        const float dx = (remote->position[0] - v.local.position[0]) / 2000.f;
        const float dy = (remote->position[1] - v.local.position[1]) / 2000.f;
        if (fabsf(dx) > 1 || fabsf(dy) > 1) continue;
        panel.blips[i] = {int(dx * 1000), int(dy * 1000), true, (remote->flags & coop::Dead) != 0};
    }
    if (v.ready && v.selected < 0) KeyHelp(text);
    else if (v.ready) FriendList(text, v);
    text.Add(L"trcoop v%u %hs", coop::kProtocol, EXPANDED_TEXT_OF(BUILD_ID));
    overlay::Publish(panel);
}

}  // namespace panel

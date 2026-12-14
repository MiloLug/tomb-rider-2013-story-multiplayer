#include "mod.h"

#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

#include "game.h"
#include "link.h"
#include "log.h"
#include "overlay.h"
#include "steam.h"

#ifndef BUILD_ID
#define BUILD_ID dev
#endif
#define TEXT_OF(x) #x
#define EXPANDED_TEXT_OF(x) TEXT_OF(x)

namespace mod {
namespace {

constexpr int kMaxFriends = 64;
constexpr int kReadsPerTick = 32;

void SendPacket(void*, uint64_t to, const coop::Packet& packet) {
    steam::Send(to, &packet, sizeof packet, packet.type == coop::Msg::hangup);
}

coop::Link g_link(SendPacket, nullptr);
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
    static bool f6, f7, f8;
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
        if (g_link.state() == coop::State::ringing) {
            Log("keys: accept");
            steam::Accept(g_link.peer());
            g_link.Accept(now);
            g_selected = -1;
        } else if (g_selected >= 0 && g_selected < g_friendCount) {
            Log("keys: call %llu", static_cast<unsigned long long>(g_friends[g_selected].id));
            g_link.Call(g_friends[g_selected].id, now);
            g_selected = -1;
        }
    }
    if (Pressed(VK_F8, &f8)) {
        Log("keys: hang up");
        g_link.HangUp(now);
        g_selected = -1;
    }
}

void Receive(uint32_t now) {
    const uint64_t caller = steam::TakeRequest();
    if (caller) {
        Log("link: session request from %llu", static_cast<unsigned long long>(caller));
        if (steam::IsFriend(caller)) {
            g_link.Incoming(caller, now);
            // The peer we are already talking to needs no second confirmation.
            if (caller == g_link.peer() && g_link.state() != coop::State::ringing) steam::Accept(caller);
        }
    }
    unsigned char buffer[64];
    uint64_t from = 0;
    uint32_t size = 0;
    for (int i = 0; i < kReadsPerTick && steam::Read(&from, buffer, sizeof buffer, &size); i++)
        if (steam::IsFriend(from)) g_link.Receive(from, buffer, size, now);
}

bool Shooting(uint32_t now) {
    static const uint8_t* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
    static const bool supported = [] {
        const bool ok = game::Matches(base);
        Log("game: %s", ok ? "known build, shot detection on" : "unknown build, shot detection off");
        return ok;
    }();
    if (!supported) return false;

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

void Status(Text& text, bool ready) {
    if (!ready) {
        text.Add(L"offline (Steam not ready)");
        return;
    }
    const coop::State state = g_link.state();
    wchar_t name[64] = L"";
    if (g_link.peer()) steam::Name(g_link.peer(), name, 64);
    steam::Session session{};
    const bool known = g_link.peer() && steam::GetSession(g_link.peer(), &session);
    const wchar_t* route = !known || !session.active ? L"" : session.relay ? L"relay" : L"direct";

    switch (state) {
        case coop::State::idle: text.Add(L"not connected"); break;
        case coop::State::calling:
            text.Add(g_link.isCaller() ? L"calling %ls" : L"connecting to %ls", name);
            break;
        case coop::State::ringing: text.Add(L"%ls wants to connect: F7 (F8 dismiss)", name); break;
        case coop::State::connected:
            if (g_link.pingMs() < 0) text.Add(L"connected: %ls", route);
            else text.Add(L"connected: %ls, %d ms", route, g_link.pingMs());
            text.Add(L"with %ls", name);
            break;
        case coop::State::lost: text.Add(L"connection lost: %ls", name); break;
        case coop::State::noAnswer: text.Add(L"no answer from %ls", name); break;
    }
    if (g_link.peerProtocol()) text.Add(L"friend runs another mod version (%u)", g_link.peerProtocol());
    if (known && session.error) text.Add(L"Steam P2P error %u", session.error);
}

void FriendList(Text& text) {
    if (g_selected < 0) {
        text.Add(L"F6 friends, F8 hang up");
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
    static coop::State state = coop::State::idle;
    static int relay = -1;
    if (g_link.state() != state) {
        state = g_link.state();
        const char* names[] = {"idle", "calling", "ringing", "connected", "lost", "no answer"};
        Log("link: %s", names[int(state)]);
    }
    steam::Session session{};
    if (ready && g_link.peer() && steam::GetSession(g_link.peer(), &session) && session.active &&
        session.relay != relay) {
        relay = session.relay;
        Log("link: steam route %s, error %u", relay ? "relay" : "direct", session.error);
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
    if (ready) g_link.Tick(now, shooting);
    LogChanges(ready);

    if (!installed) return;
    overlay::Panel panel;
    panel.color = shooting || g_link.peerFiring()             ? overlay::Color::blue
                  : g_link.state() == coop::State::connected  ? overlay::Color::green
                                                              : overlay::Color::grey;
    Text text{panel};
    Status(text, ready);
    if (ready) FriendList(text);
    text.Add(L"trcoop v%u %hs", coop::kProtocol, EXPANDED_TEXT_OF(BUILD_ID));
    overlay::Publish(panel);
}

}  // namespace mod

#include "features/scene_hair.h"

#include <string.h>

#include "core/scene.h"
#include "engine/engine.h"
#include "platform/log.h"

namespace scene_hair {
namespace {

using namespace engine;

constexpr uint32_t kLookSize = 0xd0;
constexpr uint32_t kFired = 2, kNodeSize = 0x114, kLearnEveryMs = 500;

struct State {
    uint8_t look[kLookSize];
    uint32_t number;
    uint8_t light[0x80];
};
static_assert(sizeof(State) == 0x154, "the engine's layout");
State& Now() { return *reinterpret_cast<State*>(Base() + at::kHairLook); }

State g_own, g_lent, g_default;
bool g_isLent, g_defaultKnown, g_differs, g_noted;
uint32_t g_shown, g_since, g_last, g_learntAt;
DWORD g_thread;

uintptr_t Looks(uint32_t& count) {
    const uintptr_t lara = LaraInstance(), data = Get<uint32_t>(lara ? lara + 0x64 : 0);
    count = Get<uint16_t>(data ? data + 0xc44 : 0);
    return Get<uint32_t>(data ? data + 0xc48 : 0);
}
bool LookOf(uint32_t number, uint8_t out[kLookSize]) {
    uint32_t count;
    const uintptr_t looks = Looks(count);
    return looks && number < count && ReadBytes(nullptr, uint32_t(looks + number * kLookSize), out, kLookSize);
}
bool Empty(const State& s) {
    for (const uint8_t b : s.look) if (b) return false;
    return true;
}
// kFading: neither the default nor one of Lara's data.
constexpr uint32_t kFading = UINT32_MAX;
uint32_t NameOf(const State& s) {
    if (Empty(s) || (g_defaultKnown && !memcmp(s.look, g_default.look, kLookSize))) return coop::kDefaultHair;
    uint8_t look[kLookSize];
    for (uint32_t i = 0; i < coop::kHairMax && LookOf(i, look); ++i) if (!memcmp(look, s.look, kLookSize)) return i + 1;
    return g_defaultKnown ? kFading : coop::kDefaultHair;
}
void RunNode(uint32_t number, float seconds) {
    alignas(16) uint8_t node[kNodeSize]{};
    node[0x14] = 1;
    memcpy(node + 0x20, &number, 4);
    memcpy(node + 0x24, &seconds, 4);
    fn::RunHairLook(node, int(kFired), nullptr);
}
// An own script meets its own look, and what it makes of that is kept for afterwards.
template<class Run> void AsOwn(Run run) {
    const bool lent = g_isLent && GetCurrentThreadId() == g_thread;
    if (lent) Now() = g_own;
    run();
    if (lent) { g_own = Now(); Now() = g_lent; }
}
void __fastcall OnNode(void* node, void*, int message, void* data) {
    AsOwn([&] { fn::RunHairLook(node, message, data); });
}

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {{fn::RunHairLook.rva, "\x55\x8b\xec\x8b\x45\x08\x83\xec\x1c\x53\x8b\xd9\x56\x57\x83\xf8", 16}};
    return SameBytes(base, signatures) && *reinterpret_cast<const uintptr_t*>(base + slot::kHairLook) == reinterpret_cast<uintptr_t>(base + fn::RunHairLook.rva);
}
bool Install() { return SwapSlot(slot::kHairLook, fn::RunHairLook.rva, reinterpret_cast<void*>(&OnNode)); }

uint32_t Look() {
    const uint32_t name = NameOf(g_isLent ? g_own : Now());
    if (name != kFading) g_last = name;
    return g_last;
}
void Learn() {
    const uint32_t now = GetTickCount();
    uint32_t count;
    if (g_defaultKnown || now - g_learntAt < kLearnEveryMs || !Looks(count) || Empty(Now())) return;
    g_learntAt = now;
    // At the start of the game it stands there until the first script changes it. A fade does not stand still.
    const bool still = !memcmp(&g_default, &Now(), sizeof g_default);
    g_default = Now();
    g_defaultKnown = still && NameOf(Now()) == coop::kDefaultHair;
}

void Show(uint32_t theirs, bool first, bool fresh, uint32_t now) {
    g_thread = GetCurrentThreadId();
    if (Look() == theirs) {
        GiveBack();
        g_differs = false;
        return;
    }
    if (!g_differs) { g_differs = true; g_since = now; }
    if (g_isLent ? g_shown == theirs : !first && (!fresh || now - g_since < coop::kPictureSettleMs)) return;
    uint8_t look[kLookSize];
    if (Empty(Now()) || (theirs == coop::kDefaultHair ? !g_defaultKnown : !LookOf(theirs - 1, look))) {
        if (!g_noted) Log("scenes: the acting player's hair look %u is not here", theirs);
        g_noted = true;
        return;
    }
    if (!g_isLent) g_own = Now();
    if (theirs == coop::kDefaultHair) Now() = g_default;
    else RunNode(theirs - 1, 0);
    g_lent = Now();
    g_isLent = true;
    g_shown = theirs;
    Log("scenes: hair looks as for the acting player: %u, own %u", theirs, g_last);
}
void GiveBack() {
    g_noted = false;
    if (!g_isLent) return;
    Now() = g_own;
    g_isLent = false;
    Log("scenes: hair has its own look again");
}

#ifdef TRCOOP_AUTOTEST
static constexpr uint32_t kWet = 0x2c, kGroupSize = 0x34;  // four groups of hair
bool Lent() { return g_isLent; }
int Drawn() { const uint32_t name = NameOf(Now()); return name == kFading ? -1 : int(name); }
double Wet() {
    int wet = 0;
    for (uint32_t i = 0; i < 4; ++i) wet += Now().look[i * kGroupSize + kWet] != 0;
    return wet * 25;
}
bool Set(uint32_t number, float seconds) {
    uint8_t look[kLookSize];
    if (!LookOf(number, look) || Empty(Now())) return false;
    AsOwn([&] { RunNode(number, seconds); });
    return true;
}
#endif

}  // namespace scene_hair

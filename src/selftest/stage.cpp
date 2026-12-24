#include "selftest/stage.h"

#include <stdio.h>
#include <string.h>

#include "app/mod.h"
#include "engine/engine.h"
#include "engine/input.h"
#include "features/level_pieces.h"
#include "features/npcs.h"
#include "features/scenes.h"
#include "platform/log.h"
#include "selftest/background.h"
#include "selftest/hands.h"
#include "selftest/sceneprobe.h"
#include "selftest/selftest.h"
#include "selftest/simpeer.h"

namespace stage {

using namespace engine;
using coop::EventMessage;
using coop::EventType;
using coop::ScenePhase;

uint32_t now;
float lara[3];
uint32_t target;
uint32_t unit = ~0u, sceneCount;
Pieces pieces;

namespace {
float g_home[3];  // beyond the ground around it are cliffs
bool g_haveHome, g_pickedScene;
constexpr int kKeptHealth = 5000;  // more than several hits within one tick
}  // namespace

bool Clock(uint32_t ticks, uint32_t* waited) {
    static uint32_t last = ticks, away;
    DWORD owner = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &owner);
    const uint32_t step = ticks - last;
    last = ticks;
    *waited = 0;
    if (!background::On() && owner != GetCurrentProcessId()) { away += step; return false; }
    *waited = away;
    away = 0;
    now += step;
    return true;
}

bool FindLara() {
    const uintptr_t instance = LaraInstance();
    Vector at;
    if (!instance || !Controller() || !Read(instance, at)) return false;
    lara[0] = at.x; lara[1] = at.y; lara[2] = at.z;
    if (!g_haveHome) { memcpy(g_home, lara, sizeof g_home); g_haveHome = true; }
    return true;
}
// The enemies the test creates would otherwise end it with a reload.
void KeepAlive() {
    const uintptr_t health = Health(LaraInstance());
    const int hp = health ? Get<int>(health + 0x18) : 0;
    if (hp > 0 && hp < kKeptHealth) Function<void (__thiscall*)(void*, int)>(0x1d7420)(reinterpret_cast<void*>(health), kKeptHealth);
}
void GoHome() {
    const float away = hands::Distance(lara, g_home);
    if (scenes::Playing() || scenes::Current().holding || scenes::Current().watching || away < 100) return;
    Log("stage: put back, she was %.0f away", double(away));
    Place(LaraInstance(), {g_home[0], g_home[1], g_home[2] + 5.f, 0});
    memcpy(lara, g_home, sizeof lara);
}
void ForgetHome() { g_haveHome = false; }
void ForgetLevel() { ForgetHome(); g_pickedScene = false; unit = ~0u; sceneCount = 0; }
void FromHome(float x, float y, float out[3]) { out[0] = g_home[0] + x; out[1] = g_home[1] + y; out[2] = g_home[2]; }

int Hp(uint32_t id) {
    const uintptr_t instance = id ? FindInstance(id) : 0, health = instance ? Health(instance) : 0;
    return health ? Get<int>(health + 0x18) : 0;
}
uint32_t ObjectOf(uint32_t id) {
    const uintptr_t instance = id ? FindInstance(id) : 0;
    return instance ? Get<uint32_t>(Get<uint32_t>(instance + 0x40) + 0xc) : 0;
}
bool PlaceOf(uint32_t id, float at[3]) {
    const uintptr_t instance = id ? FindInstance(id) : 0;
    if (!instance) return false;
    const Vector p = Get<Vector>(instance);
    at[0] = p.x; at[1] = p.y; at[2] = p.z;
    return true;
}
void PickTarget() {
    const uintptr_t instance = npcs::Nearest(1e6f);
    target = instance ? Get<uint32_t>(instance + 0x44) : 0;
}
bool PutMirror() {
    PickTarget();
    if (!target) { npcs::Create(kHuman); return false; }
    float at[3]{};
    PlaceOf(target, at);
    simpeer::DropNpc(kMirror);
    simpeer::PutNpc(kMirror, ObjectOf(target), at, Hp(target));
    return true;
}

bool PickScene() {
    if (g_pickedScene) return sceneCount != 0;
    // Units around the one she plays in are loaded too, and may have scenes of their own.
    for (int i = 0; i < 16; ++i) {
        char name[sizeof coop::Snapshot::area]{};
        const uintptr_t at = Base() + 0x1dc7c00 + i * 0xe4;
        if ((Get<uint8_t>(at + 8) & 0x7f) != 2) continue;
        if (!ReadBytes(nullptr, uint32_t(at + 0x14), name, sizeof name - 1) || _stricmp(name, mod::Local().area)) continue;
        const uintptr_t data = Get<uint32_t>(Get<uint32_t>(at + 0xc) + 0x2c);
        const uint32_t count = data ? Get<uint32_t>(data + 0x74) : 0;
        unit = Get<uint32_t>(at);
        sceneCount = count > 1000 ? 0 : count;
        g_pickedScene = true;
        sceneprobe::LogReferences();
        return sceneCount != 0;
    }
    return false;
}
void AskFor(uint32_t cine) { sceneprobe::Expect(unit, cine); scenes::Ask(unit, cine); }
void Tell(ScenePhase phase, uint32_t cine) {
    EventMessage m{};
    m.type = EventType::scene;
    m.scene = {0xffff, cine, phase, {lara[0], lara[1], lara[2]}, {}};
    simpeer::Tell(m);
}
void PlaceFriend(float x, float y) {
    const float at[3] = {lara[0] + x, lara[1] + y, lara[2]};
    simpeer::Place(at);
}

void ReadPieces() {
    char text[64];
    selftest::Option("layers", text, sizeof text);
    pieces = {};
    unsigned word[5]{};
    if (sscanf(text, "%x %x %x %x %u", &word[0], &word[1], &word[2], &word[3], &word[4]) == 5) memcpy(pieces.friends.bits, word, sizeof pieces.friends.bits);
    else Log("stage: the friend's level pieces are not known");
    pieces.sceneHasLara = word[4] != 0;
    ::pieces::Shown(unit, pieces.own);
}
bool Shows(const coop::LayerSet& wanted) {
    coop::LayerSet shown{};
    return ::pieces::Shown(unit, shown) && !memcmp(&shown, &wanted, sizeof shown);
}
void FriendScene(ScenePhase phase, uint32_t cine) {
    EventMessage m{};
    m.type = EventType::scene;
    m.scene = {unit, cine, phase, {lara[0], lara[1], lara[2]}, pieces.friends};
    simpeer::Tell(m);
}

}  // namespace stage

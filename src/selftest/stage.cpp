#include "selftest/stage.h"

#include <string.h>

#include "app/mod.h"
#include "engine/engine.h"
#include "engine/input.h"
#include "features/npcs.h"
#include "features/scenes.h"
#include "platform/log.h"
#include "selftest/background.h"
#include "selftest/hands.h"
#include "selftest/sceneprobe.h"
#include "selftest/scenery.h"
#include "selftest/simpeer.h"
#include "selftest/story.h"

namespace stage {

using namespace engine;
using coop::EventMessage;
using coop::EventType;
using coop::ScenePhase;

uint32_t now;
float lara[3];
uint32_t target;
uint32_t unit = ~0u, sceneCount;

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
    const int hp = health ? HitPoints(health) : 0;
    if (hp > 0 && hp < kKeptHealth) fn::PutHitPoints(health, kKeptHealth);
}
void GoHome() {
    const float away = hands::Distance(lara, g_home);
    if (scenes::Playing() || scenes::Current().holding || scenes::Current().follows || away < 100) return;
    Log("stage: put back, she was %.0f away", double(away));
    Place(LaraInstance(), {g_home[0], g_home[1], g_home[2] + 5.f, 0});
    memcpy(lara, g_home, sizeof lara);
}
void ForgetHome() { g_haveHome = false; }
void ForgetLevel() { scenery::LevelLeft(); story::LevelLeft(); ForgetHome(); g_pickedScene = false; unit = ~0u; sceneCount = 0; }
void FromHome(float x, float y, float out[3]) { out[0] = g_home[0] + x; out[1] = g_home[1] + y; out[2] = g_home[2]; }

int Hp(uint32_t id) {
    const uintptr_t instance = id ? FindInstance(id) : 0, health = instance ? Health(instance) : 0;
    return health ? HitPoints(health) : 0;
}
uint32_t ObjectOf(uint32_t id) {
    const uintptr_t instance = id ? FindInstance(id) : 0;
    return instance ? ObjectNumber(instance) : 0;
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
    target = instance ? InstanceId(instance) : 0;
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
    AnyUnit([](uintptr_t at) {
        char name[sizeof coop::Snapshot::area]{};
        if (!ReadBytes(nullptr, uint32_t(at + 0x14), name, sizeof name - 1) || _stricmp(name, mod::Local().area)) return false;
        const uintptr_t data = DataOfUnit(at);
        const uint32_t count = data ? Get<uint32_t>(data + 0x74) : 0;
        unit = Get<uint32_t>(at);
        sceneCount = count > 1000 ? 0 : count;
        g_pickedScene = true;
        sceneprobe::LogReferences();
        return true;
    });
    return sceneCount != 0;
}
bool LevelGone() {
    return g_pickedScene && !AnyUnit([](uintptr_t at) { return Get<uint32_t>(at) == unit; });
}
void AskFor(uint32_t cine, scenes::How how) { scenes::Ask(unit, cine, how); }
static void Tell(ScenePhase phase, coop::SceneKey key, const float at[3], bool locked) {
    EventMessage m{};
    m.type = EventType::scene;
    m.scene = {key.unit, key.cine, phase, {at[0], at[1], at[2]}, locked, 0, 0};
    simpeer::Tell(m);
}
void Tell(ScenePhase phase, uint32_t cine) { Tell(phase, {0xffff, cine}, lara, false); }
void PlaceFriend(float x, float y) {
    const float at[3] = {lara[0] + x, lara[1] + y, lara[2]};
    simpeer::Place(at);
}

void FriendScene(ScenePhase phase, coop::SceneKey key, const float* at, bool locked) {
    Tell(phase, key, at ? at : lara, locked);
    simpeer::Tell(scenery::PiecesFor(key));
}

}  // namespace stage

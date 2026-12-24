#include "selftest/sharedtest.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "selftest/background.h"
#include "engine/engine.h"
#include "features/items.h"
#include "platform/log.h"
#include "app/mod.h"
#include "features/models.h"
#include "features/npcs.h"
#include "selftest/sceneprobe.h"
#include "features/scenes.h"
#include "selftest/selftest.h"
#include "selftest/shared_steps.h"
#include "selftest/simpeer.h"
#include "platform/steam.h"

// Autotest builds: drives the shared-world steps against the running game and the simulated friend.
namespace sharedtest {
namespace {

using namespace engine;
using selftest::Act;
using coop::EventMessage;
using coop::EventType;
using coop::ScenePhase;

constexpr uint32_t kMirror = 5001, kExtra = 5002, kOffered = 7001;
constexpr uint32_t kHuman = 300, kAnimal = 146;
constexpr uint32_t kLookAwayMs = 4000;  // the camera turns first
constexpr int kMoveRate = 205, kMoveDirection = 208, kOwnSource = 0, kTestSource = 2;

selftest::SharedRunner& Runner() {
    static char set[16];
    static const bool moves = (selftest::Option("set", set, sizeof set), !strcmp(set, "moves"));
    static const bool one = !strcmp(set, "scene");
    static selftest::SharedRunner runner(one ? selftest::kSceneSteps : moves ? selftest::kMoveSteps : selftest::kSharedSteps,
                                         one ? selftest::kSceneStepCount : moves ? selftest::kMoveStepCount : selftest::kSharedStepCount);
    return runner;
}
Act g_act = Act::none;
uint32_t g_now, g_actAt;
uint32_t g_target;
float g_actFrom[3], g_moveFrom[3], g_moveTo[3], g_farEnd, g_lara[3], g_mostWalked, g_drift, g_wallAt[3];
bool g_atWall, g_walking, g_started, g_asked;
uint32_t g_unit = ~0u, g_cine;
coop::ItemEvent g_item{0, ~0u};

uintptr_t Find(uint32_t id) { return Function<uintptr_t (__cdecl*)(int)>(0x2f3240)(int(id)); }
uintptr_t Health(uintptr_t instance) { return Function<uintptr_t (__cdecl*)(uintptr_t)>(0xdd8d0)(instance); }
int Hp(uint32_t id) {
    const uintptr_t instance = id ? Find(id) : 0, health = instance ? Health(instance) : 0;
    return health ? Get<int>(health + 0x18) : 0;
}
float Distance(const float a[3], const float b[3], int axes = 3) {
    float sum = 0;
    for (int i = 0; i < axes; ++i) sum += (a[i] - b[i]) * (a[i] - b[i]);
    return sqrtf(sum);
}
uintptr_t Controller() { return Get<uint32_t>(LaraPlayer() + 0x2338); }

void Walk(float x, float y) {
    void* c = reinterpret_cast<void*>(Controller());
    auto enable = Function<void (__thiscall*)(void*, int)>(0x32aa10), disable = Function<void (__thiscall*)(void*, int)>(0x32a0a0);
    const bool on = x != 0 || y != 0;
    if (!on && !g_walking) return;
    if (on && !g_walking) { enable(c, kTestSource); disable(c, kOwnSource); }
    Vector direction{x, y, 0, 0}, none{};
    Function<void (__thiscall*)(void*, int, int, float)>(0x342700)(c, kTestSource, kMoveRate, on ? 1.f : 0.f);
    Function<void (__thiscall*)(void*, int, int, float)>(0x342700)(c, kTestSource, kMoveDirection, on ? 1.f : 0.f);
    Function<void (__thiscall*)(void*, int, int, Vector*, bool)>(0x342950)(c, kTestSource, kMoveDirection, on ? &direction : &none, false);
    if (!on) { disable(c, kTestSource); enable(c, kOwnSource); }
    g_walking = on;
}

bool PickScene() {
    for (int i = 0; i < 16; ++i) {
        const uintptr_t unit = Base() + 0x1dc7c00 + i * 0xe4;
        if ((Get<uint8_t>(unit + 8) & 0x7f) != 2) continue;
        const uintptr_t data = Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x2c);
        const uint32_t count = data ? Get<uint32_t>(data + 0x74) : 0;
        if (!count || count > 1000) continue;
        g_unit = Get<uint32_t>(unit);
        sceneprobe::LogReferences();
        const int wanted = selftest::Option("scene", -1);
        g_cine = wanted >= 0 && uint32_t(wanted) < count ? uint32_t(wanted) : 0;
        return true;
    }
    return false;
}
void Tell(ScenePhase phase, uint32_t cine) {
    EventMessage m{};
    m.type = EventType::scene;
    m.scene = {0xffff, cine, phase, {g_lara[0], g_lara[1], g_lara[2]}, {}};
    simpeer::Tell(m);
}

void PickTarget() {
    const uintptr_t instance = npcs::Nearest(1e6f);
    g_target = instance ? Get<uint32_t>(instance + 0x44) : 0;
}

constexpr float kDegrees = 57.29578f;
constexpr int kCameraSide = 34, kCameraUp = 33;

struct Moves {
    bool acted;
    const char* problem;
    float turned[2], yawError, cameraTurned[2];
    float lastYaw, lastCamera;
    int step;                    // of the turn on the spot
    uint32_t stepAt;
    float stepFrom;
    int half;                    // of the camera's way
    uint32_t drawnAt, drawnAfter;
    uint32_t walkTicks, unseenTicks;
    int lastFrame, frames;
    bool lost;                   // the cut happened
    uint32_t lostAt, backAfter;
    bool died, reloaded;
} g_moves;
bool g_cameraOn, g_deathWanted;
uint32_t g_forcedBefore;
uint32_t g_random = 1;

uint32_t Random(uint32_t below) { g_random = g_random * 1664525u + 1013904223u; return (g_random >> 8) % below; }
float Wrap(float degrees) { return degrees - 360.f * floorf((degrees + 180.f) / 360.f); }
bool Every(uint32_t& at, uint32_t ms) { if (g_now - at < ms) return false; at = g_now; return true; }

uintptr_t CameraComponent() {
    const uintptr_t manager = Get<uint32_t>(Base() + 0xed5a10);
    return manager ? Function<uintptr_t (__thiscall*)(uintptr_t, uint32_t)>(0xfe060)(manager, 0) : 0;
}
// Where the camera looks: from its place to Lara.
float CameraYaw() {
    const uintptr_t camera = CameraComponent();
    const Vector at = camera ? Get<Vector>(camera + 0x10 + 0x80) : Vector{};
    return atan2f(g_lara[1] - at.y, g_lara[0] - at.x) * kDegrees;
}
void TurnCamera(float side, float up) {
    const uintptr_t camera = CameraComponent(), controller = camera ? Get<uint32_t>(camera + 0xa00) : 0;
    if (!controller) return;
    void* c = reinterpret_cast<void*>(controller);
    const bool on = side != 0 || up != 0;
    if (!on && !g_cameraOn) return;
    auto enable = Function<void (__thiscall*)(void*, int)>(0x32aa10), disable = Function<void (__thiscall*)(void*, int)>(0x32a0a0);
    if (on && !g_cameraOn) { enable(c, kTestSource); disable(c, kOwnSource); }
    Function<void (__thiscall*)(void*, int, int, float)>(0x342700)(c, kTestSource, kCameraSide, side);
    Function<void (__thiscall*)(void*, int, int, float)>(0x342700)(c, kTestSource, kCameraUp, up);
    if (!on) { disable(c, kTestSource); enable(c, kOwnSource); }
    g_cameraOn = on;
}

void PlaceFriend(float x, float y) {
    const float at[3] = {g_lara[0] + x, g_lara[1] + y, g_lara[2]};
    simpeer::Place(at);
}
// The friend acts in a scene this game does not have and walks away from the camera; she has to follow.
void FriendActs() {
    static uint32_t sentAt;
    if (!Every(sentAt, 100)) return;
    Tell(ScenePhase::playing, 2);  // another scene than the announced one: keeps the watch alive, starts nothing
    EventMessage m{};
    m.type = EventType::input;
    m.input.count = 2;
    m.input.entries[0] = {uint16_t(kMoveRate), 1, 1.f, {}};
    m.input.entries[1] = {uint16_t(kMoveDirection), 1, 1.f, {0, -1.f, 0}};
    simpeer::Tell(m);
}
void AskFor(uint32_t cine) { sceneprobe::Expect(g_unit, cine); scenes::Ask(g_unit, cine); }

void Broken(const char* what) { if (!g_moves.problem) { g_moves.problem = what; Log("sharedtest: %s", what); } }

void TrackTurns() {
    Moves& m = g_moves;
    const float yaw = mod::Local().yaw * kDegrees, camera = CameraYaw();
    if (m.lastYaw == m.lastYaw) { const float d = Wrap(yaw - m.lastYaw); m.turned[d < 0] += fabsf(d); }
    if (m.lastCamera == m.lastCamera && m.half < 2) m.cameraTurned[m.half] += Wrap(camera - m.lastCamera);
    m.lastYaw = yaw;
    m.lastCamera = camera;
    int frame, frames;
    if (sceneprobe::Frame(&frame, &frames)) { m.lastFrame = frame; m.frames = frames; }
}

// A full circle, then around on the spot in eight steps, one way and back.
void Turn(uint32_t t, float& x, float& y) {
    constexpr uint32_t kCircle = 3000,  // small, or she leaves the ground around the save
                        kStep = 900;
    float degrees = 360.f * float(t) / kCircle;
    bool walk = true;
    if (t >= kCircle) {
        Moves& m = g_moves;
        uint32_t part = g_now - m.stepAt;
        if (!m.stepAt || (part >= kStep && (m.turned[m.step >= 8] - m.stepFrom > 30 || part > 2 * kStep))) {
            if (m.stepAt) ++m.step;
            m.stepAt = g_now;
            m.stepFrom = m.turned[m.step >= 8];
            part = 0;
        }
        if (m.step >= 16) { m.acted = true; return; }
        degrees = m.step < 8 ? 45.f * float(m.step + 1) : 315.f - 45.f * float(m.step - 8);
        walk = part % kStep < 300;  // once more if the ground kept her from turning
        if (part % kStep >= 750)
            if (const auto* seen = simpeer::Sees(g_now))
                g_moves.yawError = fmaxf(g_moves.yawError, fabsf(Wrap((seen->yaw - mod::Local().yaw) * kDegrees)));
    }
    if (walk) { x = cosf(degrees / kDegrees); y = sinf(degrees / kDegrees); }
}

void LookAround() {
    Moves& m = g_moves;
    static uint32_t since;
    if (m.half < 2) {
        if (!m.cameraTurned[0]) since = g_now;
        if (fabsf(m.cameraTurned[m.half]) >= 350.f || g_now - since > 10000) { ++m.half; since = g_now; }
        else TurnCamera(m.half ? -1.f : 1.f, 0);
        return;
    }
    const uint32_t t = g_now - since;
    if (t < 3000) { TurnCamera(0, t < 1000 ? 1.f : t < 2000 ? -1.f : 0.f); m.drawnAt = models::Drawn(); return; }
    m.drawnAfter = models::Drawn() - m.drawnAt;
    m.acted = t > 4000;
}

// Turns the camera until the test's enemy is behind it.
void LookAwayFromTarget(bool count) {
    const Vector at = Find(g_target) ? Get<Vector>(Find(g_target)) : Vector{};
    const float off = fabsf(Wrap(atan2f(at.y - g_lara[1], at.x - g_lara[0]) * kDegrees - CameraYaw()));
    TurnCamera(off < 130.f ? 1.f : 0.f, 0);
    if (count) { ++g_moves.walkTicks; g_moves.unseenTicks += off > 90.f; }
}

struct WallTest {
    enum Part { home, approach, ask, back, against, aside, around, leave } part;
    int order[8], at, good, blocked;
    uint32_t since;
    float origin[3], from[3], spot[3], way[2], stoodAt[3], past, drift, left;
    bool standing;
} g_wallTest;

void StartWallTest() {
    WallTest& w = g_wallTest;
    w = {};
    for (int i = 0; i < 8; ++i) w.order[i] = i;
    for (int i = 7; i > 0; --i) { const int j = int(Random(uint32_t(i + 1))), k = w.order[i]; w.order[i] = w.order[j]; w.order[j] = k; }
    memcpy(w.origin, g_lara, sizeof w.origin);
    w.since = g_now;
}
void WallAround(float& x, float& y) {
    WallTest& w = g_wallTest;
    if (g_moves.acted) return;
    const uint32_t t = g_now - w.since;
    auto next = [&](WallTest::Part part) { w.part = part; w.since = g_now; memcpy(w.from, g_lara, sizeof w.from); };
    auto walk = [&](float scale) { x = w.way[0] * scale; y = w.way[1] * scale; };
    if (w.part > WallTest::ask) {
        const auto status = scenes::Current();
        if (!status.holding) { Broken("the scene stopped waiting"); return; }
        w.past = fmaxf(w.past, (g_lara[0] - w.spot[0]) * w.way[0] + (g_lara[1] - w.spot[1]) * w.way[1]);
        if (w.past > 60) { Broken("she got past the wall"); return; }
    }
    switch (w.part) {
    case WallTest::home: {
        const float dx = w.origin[0] - g_lara[0], dy = w.origin[1] - g_lara[1], away = sqrtf(dx * dx + dy * dy);
        if (away > 60 && t < 4000) { x = dx / away; y = dy / away; return; }
        if (t < 300) return;
        if (w.at == 8 || w.good == 4) { g_moves.acted = true; return; }
        const float a = 45.f * float(w.order[w.at]) / kDegrees;
        w.way[0] = cosf(a); w.way[1] = sinf(a);
        next(WallTest::approach);
        return;
    }
    case WallTest::approach:
        if (t < 1000) { walk(1); return; }
        if (Distance(g_lara, w.from, 2) < 100) {
            Log("sharedtest: heading %d is not free", w.order[w.at] * 45);
            ++w.at; ++w.blocked;
            next(WallTest::home);
            return;
        }
        walk(1);
        AskFor(0);
        next(WallTest::ask);
        return;
    case WallTest::ask:
        walk(1);
        if (t < 100) return;
        if (!scenes::Current().holding) { Broken("the scene was not held"); return; }
        memcpy(w.spot, scenes::Current().spot, sizeof w.spot);
        next(WallTest::back);
        return;
    case WallTest::back: walk(-1); if (t >= 1000) { w.standing = false; next(WallTest::against); } return;
    case WallTest::against:
        walk(1);
        if (t >= 1800 && !w.standing) { w.standing = true; memcpy(w.stoodAt, g_lara, sizeof w.stoodAt); }
        if (w.standing) w.drift = fmaxf(w.drift, Distance(g_lara, w.stoodAt, 2));
        if (w.drift > 10) { Broken("she does not stand still at the wall"); return; }
        if (t >= 2700) next(WallTest::aside);
        return;
    case WallTest::aside:
        x = (w.way[0] - w.way[1]) * .7071f; y = (w.way[1] + w.way[0]) * .7071f;
        if (t >= 1000) next(WallTest::around);
        return;
    case WallTest::around: walk(t < 250 ? -1.f : 1.f); if (t >= 700) next(WallTest::leave); return;
    case WallTest::leave:
        walk(-1);
        if (t < 1200) return;
        w.left = Distance(g_lara, w.from, 2);
        if (w.left < 60) { Broken("the wall does not let her go"); return; }
        Log("sharedtest: heading %d held, %.0f past, drift %.1f", w.order[w.at] * 45, double(w.past), double(w.drift));
        scenes::Drop();
        ++w.at; ++w.good;
        next(WallTest::home);
        return;
    }
}

coop::LayerSet g_piecesBefore, g_friendPieces;
bool g_piecesShown, g_announced, g_sceneHasLara;
void ReadPieces() {
    char text[64];
    selftest::Option("layers", text, sizeof text);
    g_friendPieces = {};
    unsigned word[5]{};
    if (sscanf(text, "%x %x %x %x %u", &word[0], &word[1], &word[2], &word[3], &word[4]) == 5) memcpy(g_friendPieces.bits, word, sizeof g_friendPieces.bits);
    else Log("sharedtest: the friend's level pieces are not known, forced-start will fail");
    g_sceneHasLara = word[4] != 0;
    scenes::ShownLayers(g_unit, g_piecesBefore);
    g_piecesShown = false;
}
bool Shows(const coop::LayerSet& wanted) {
    coop::LayerSet now{};
    return scenes::ShownLayers(g_unit, now) && !memcmp(&now, &wanted, sizeof now);
}

// The friend starts a scene no script of this game asks for.
void FriendForces(uint32_t t) {
    static uint32_t sentAt;
    if (g_friendPieces.bits[0] && scenes::Playing() && Shows(g_sceneHasLara ? g_friendPieces : g_piecesBefore)) g_piecesShown = true;
    // A friend counts as present from the frame after the first position.
    if (t < 500 || !Every(sentAt, 500)) return;
    const bool over = scenes::Forced().begun != g_forcedBefore && !scenes::Playing();
    EventMessage m{};
    m.type = EventType::scene;
    m.scene = {g_unit, g_cine, !g_announced ? ScenePhase::start : over ? ScenePhase::ended : ScenePhase::playing, {g_lara[0], g_lara[1], g_lara[2]}, g_friendPieces};
    g_announced = true;
    simpeer::Tell(m);
}

void Cut() {
    mod::DisconnectSimulated();
    g_moves.lost = true;
    g_moves.lostAt = g_now;
}
bool OwnInput() { return Get<uint8_t>(Controller() + 0x18 + kOwnSource) && !Get<uint8_t>(Controller() + 0x18 + kTestSource); }

// Anything in any order. The rules are checked on every tick.
struct Chaos {
    uint32_t nextAt, hitAt, connectedAt, watchedAt, aloneAt, dropAt;
    float walk[2], camera;
    bool friendActs, copyWanted;
} g_chaos;
void Did(const char* what) { Log("sharedtest: random: %s; enemy health %d", what, Hp(g_target)); }

void PutMirror() {
    PickTarget();
    if (!g_target) { npcs::Create(kHuman); return; }
    const Vector p = Get<Vector>(Find(g_target));
    const float at[3] = {p.x, p.y, p.z};
    simpeer::DropNpc(kMirror);
    simpeer::PutNpc(kMirror, Get<uint32_t>(Get<uint32_t>(Find(g_target) + 0x40) + 0xc), at, Hp(g_target));
    g_chaos.hitAt = g_now;
}
void ChaosRules() {
    Chaos& c = g_chaos;
    const auto status = scenes::Current();
    if (status.holding && !simpeer::Connected()) { if (!c.aloneAt) c.aloneAt = g_now; if (g_now - c.aloneAt > 2000) Broken("a scene waits though nobody can come"); }
    else c.aloneAt = 0;
    if (status.watching || g_walking || g_cameraOn) c.watchedAt = g_now;
    if (!OwnInput() && g_now - c.watchedAt > 1000) Broken("own control did not come back");
    if (g_now - g_actAt > 5000 && simpeer::Connected() && g_now - c.connectedAt > 5000) {
        static coop::NpcEntry list[coop::kNpcMax];
        const size_t count = mod::World().book().List(list);
        bool copy = false;
        for (size_t i = 0; i < count; ++i) copy |= mod::World().book().SharedOf(list[i].id) == kExtra;
        if (copy && !c.copyWanted && g_now - c.dropAt > 5000) Broken("a copy stayed after the friend's enemy was gone");
        const auto* mirror = simpeer::Npc(kMirror);
        const bool paired = g_target && Find(g_target) && mod::World().book().SharedOf(g_target) == kMirror;
        if (mirror && paired && g_now - c.hitAt > 3000 && Hp(g_target) > 0 && Hp(g_target) != mirror->hp) {
            Log("sharedtest: enemy %u has %d health here, %d with the friend", g_target, Hp(g_target), mirror->hp);
            Broken("the two sides disagree on an enemy's health");
        }
    }
}
void ChaosStep(uint32_t t, float& x, float& y) {
    Chaos& c = g_chaos;
    ChaosRules();
    if (t > 60000) {
        if (scenes::Current().holding) scenes::Drop();
        TurnCamera(0, 0);
        c.friendActs = false;
        g_moves.acted = true;
        return;
    }
    if (c.friendActs) FriendActs();
    if (int32_t(g_now - c.nextAt) >= 0) {
        c.nextAt = g_now + 700 + Random(1800);
        if (c.friendActs) { c.friendActs = false; Tell(ScenePhase::ended, 1); Did("the friend's scene ends"); return; }
        const bool linked = simpeer::Connected();
        switch (Random(14)) {
        case 0: case 1: case 2: { const float a = 45.f * float(Random(8)) / kDegrees; c.walk[0] = cosf(a); c.walk[1] = sinf(a); Did("walk"); break; }
        case 3: c.walk[0] = c.walk[1] = 0; Did("stand"); break;
        case 4: c.camera = float(int(Random(3)) - 1); Did("camera"); break;
        case 5: if (auto* npc = simpeer::Npc(kMirror); npc && npc->hp > 120) { npc->hp -= 50; c.hitAt = g_now; Did("the friend hurts the enemy"); } break;
        case 6: if (Find(g_target) && Hp(g_target) > 120) { npcs::Hurt(Find(g_target), 40); c.hitAt = g_now; Did("Lara hurts the enemy"); } break;
        case 7: PlaceFriend(Random(2) ? 3000.f : 200.f, 100); Did("the friend moves"); break;
        case 8: if (linked && !scenes::Current().holding && !scenes::Current().watching) { AskFor(5); Did("a scene is asked for"); } break;
        case 9: if (scenes::Current().holding) { scenes::Drop(); Did("the scene is dropped"); } break;
        case 10:
            if (scenes::Current().holding) break;
            if (linked) { mod::DisconnectSimulated(); Did("the friend leaves"); }
            else { mod::ConnectSimulated(true); c.connectedAt = g_now; c.copyWanted = false; c.dropAt = g_now; PlaceFriend(300, 0); PutMirror(); Did("the friend is back"); }
            break;
        case 11: { const uint32_t ms = Random(4) * 100; simpeer::Delay(ms); Did(ms ? "messages come late" : "messages come at once"); break; }
        case 12:
            if (!linked) break;
            if (c.copyWanted) { simpeer::DropNpc(kExtra); c.dropAt = g_now; Did("the friend's other enemy goes"); }
            else { const float at[3] = {g_lara[0] + 500, g_lara[1], g_lara[2] + 20}; simpeer::PutNpc(kExtra, kHuman, at, 1000); Did("the friend has another enemy"); }
            c.copyWanted = !c.copyWanted;
            break;
        case 13:
            if (!linked || scenes::Current().holding) break;
            c.friendActs = true; c.walk[0] = c.walk[1] = 0; Tell(ScenePhase::start, 1); Did("the friend's scene starts");
            break;
        }
    }
    // There are cliffs further away.
    const float home[2] = {g_actFrom[0] - g_lara[0], g_actFrom[1] - g_lara[1]}, away = hypotf(home[0], home[1]);
    if (away > 200) { c.walk[0] = home[0] / away; c.walk[1] = home[1] / away; }
    if (!scenes::Current().watching && !c.friendActs) { x = c.walk[0]; y = c.walk[1]; }
    TurnCamera(c.camera, 0);
}

void BeginMove(Act act) {
    g_moves = {};
    g_moves.lastYaw = g_moves.lastCamera = NAN;
    g_moves.backAfter = ~0u;
    switch (act) {
    case Act::turnCamera: PlaceFriend(150, 0); break;
    case Act::wallAround: PlaceFriend(3000, 0); StartWallTest(); break;
    case Act::friendForces: {
        PlaceFriend(0, 0);
        g_forcedBefore = scenes::Forced().begun;
        ReadPieces();
        sceneprobe::Expect(g_unit, g_cine);
        g_announced = false;
        break;
    }
    case Act::cutWatch: case Act::actorDies: Tell(ScenePhase::start, 1); break;
    case Act::cutHold: PlaceFriend(3000, 0); AskFor(4); break;
    case Act::random: g_chaos = {}; g_chaos.connectedAt = g_chaos.nextAt = g_now; PlaceFriend(300, 0); PutMirror(); break;
    default: break;
    }
}
void ContinueMove(uint32_t t, float& x, float& y) {
    TrackTurns();
    Moves& m = g_moves;
    switch (g_act) {
    case Act::turn: Turn(t, x, y); break;
    case Act::turnCamera: LookAround(); break;
    case Act::moveNpcBehind: LookAwayFromTarget(t > kLookAwayMs); m.acted = t > kLookAwayMs + 8000; break;
    case Act::wallAround: WallAround(x, y); break;
    case Act::friendForces: FriendForces(t); break;
    case Act::cutWatch:
        if (t < 1500) FriendActs();
        else if (!m.lost) { if (!scenes::Current().watching || OwnInput()) Broken("she did not watch"); Cut(); }
        else if (OwnInput() && m.backAfter == ~0u) m.backAfter = g_now - m.lostAt;
        m.acted = m.lost;
        break;
    case Act::cutHold:
        if (t < 2000) break;
        if (!m.lost) { if (!scenes::Current().holding) Broken("the scene was not held"); Cut(); }
        else if (!scenes::Current().holding && m.backAfter == ~0u) m.backAfter = g_now - m.lostAt;
        m.acted = m.lost;
        break;
    case Act::actorDies:
        if (t < 1500) FriendActs();
        else if (!g_deathWanted && !m.reloaded) { if (!scenes::Current().watching) Broken("she did not watch"); g_deathWanted = true; Tell(ScenePhase::actorDied, 1); }
        break;
    case Act::random: ChaosStep(t, x, y); break;
    default: break;
    }
}
void LookAtMoves(selftest::Seen& s) {
    const Moves& m = g_moves;
    s.acted = m.acted;
    s.problem = m.problem;
    for (int i = 0; i < 2; ++i) { s.turned[i] = m.turned[i]; s.cameraTurned[i] = fabsf(m.cameraTurned[i]); }
    s.yawError = m.yawError;
    s.drawnAfter = m.drawnAfter;
    s.unseen = m.walkTicks ? float(m.unseenTicks) / float(m.walkTicks) : 0;
    s.wallsGood = g_wallTest.good;
    const auto forced = scenes::Forced();
    s.forced = forced.begun;
    s.missing = forced.missing;
    if (g_act == Act::friendForces) { s.piecesShown = g_piecesShown; s.piecesBack = Shows(g_piecesBefore); s.offHome = Distance(g_lara, g_actFrom, 2); s.fell = g_actFrom[2] - g_lara[2]; }
    s.lastFrame = m.frames > 0 && m.lastFrame >= m.frames - 5;
    s.backAfter = m.backAfter;
    s.reloaded = m.reloaded;
    if (models::BoneFaults()) s.problem = "deformed bones on the friend's model";
    switch (g_act) {
    case Act::turn: snprintf(s.detail, sizeof s.detail, "turned %.0f and %.0f degrees, friend's view off by %.0f", double(s.turned[0]), double(s.turned[1]), double(s.yawError)); break;
    case Act::turnCamera: snprintf(s.detail, sizeof s.detail, "camera went %.0f and %.0f degrees, model drawn %u times after", double(s.cameraTurned[0]), double(s.cameraTurned[1]), unsigned(s.drawnAfter)); break;
    case Act::moveNpcBehind: snprintf(s.detail, sizeof s.detail, "behind the camera %.0f%% of the time", double(s.unseen * 100)); break;
    case Act::wallAround: snprintf(s.detail, sizeof s.detail, "%d headings held, %d not free, %.0f past, drift %.1f", g_wallTest.good, g_wallTest.blocked, double(g_wallTest.past), double(g_wallTest.drift)); break;
    case Act::friendForces: case Act::cutHold: case Act::cutWatch:
        snprintf(s.detail, sizeof s.detail, "scene frame %d of %d, begun %u, given up %u, missing actors %u, right pieces %s, own pieces %s, %.0f beside and %.0f under where she stood, back after %d ms", m.lastFrame, m.frames, unsigned(forced.begun), unsigned(forced.stopped), unsigned(forced.missing), s.piecesShown ? "shown" : "NOT shown", s.piecesBack ? "back" : "NOT back", double(s.offHome), double(s.fell), int(s.backAfter));
        break;
    default: break;
    }
}

void Begin(Act act) {
    BeginMove(act);
    g_act = act;
    g_actAt = g_now;
    g_mostWalked = g_drift = 0;
    g_atWall = false;
    memcpy(g_actFrom, g_lara, sizeof g_actFrom);
    const uint32_t object = g_target && Find(g_target) ? Get<uint32_t>(Get<uint32_t>(Find(g_target) + 0x40) + 0xc) : kHuman;
    switch (act) {
    case Act::friendDecides: mod::ConnectSimulated(true); break;
    case Act::needNpc: if (!npcs::Nearest(1e6f)) npcs::Create(kHuman); break;
    case Act::mirrorNpc:
        if (const uintptr_t at = Find(g_target)) {
            const Vector p = Get<Vector>(at);
            const float where[3] = {p.x, p.y, p.z};
            memcpy(g_moveFrom, where, sizeof where);
            memcpy(g_moveTo, g_lara, sizeof g_moveTo);
            simpeer::PutNpc(kMirror, object, where, Hp(g_target));
        }
        break;
    case Act::hurtLocal: if (Find(g_target)) npcs::Hurt(Find(g_target), 50); break;
    case Act::hurtShared: if (auto* npc = simpeer::Npc(kMirror)) npc->hp -= 100; break;
    case Act::killShared: if (auto* npc = simpeer::Npc(kMirror)) npc->hp = -1; break;
    case Act::addShared: { const float at[3] = {g_lara[0] + 500, g_lara[1], g_lara[2] + 20}; simpeer::PutNpc(kExtra, object, at, 1000); break; }
    case Act::dropShared: simpeer::DropNpc(kExtra); break;
    case Act::friendFollows: mod::ConnectSimulated(false); g_target = 0; break;
    case Act::offerNpc: { const float at[3] = {g_lara[0] + 600, g_lara[1], g_lara[2] + 20}; simpeer::PutNpc(kOffered, kAnimal, at, 1000); break; }
    case Act::killByFriend: if (auto* npc = simpeer::Npc(kOffered)) npc->hp = -1; break;
    case Act::askScene: g_asked = false; break;
    case Act::friendActs: Tell(ScenePhase::start, 1); break;
    case Act::friendEnds: Tell(ScenePhase::ended, 1); break;
    case Act::giveItem: simpeer::Share(g_item); break;
    case Act::disconnect: mod::DisconnectSimulated(); break;
    default: break;
    }
}

// What an action does beyond its first tick.
void Continue() {
    uint32_t t = g_now - g_actAt;
    float x = 0, y = 0;
    ContinueMove(t, x, y);
    if (g_act == Act::moveNpcBehind) t = t > kLookAwayMs ? t - kLookAwayMs : 0;
    if (g_act == Act::moveNpc || g_act == Act::moveNpcBehind) {
        const Vector at = Find(g_target) ? Get<Vector>(Find(g_target)) : Vector{};
        if (auto* npc = simpeer::Npc(kMirror)) {
            // Toward Lara and back, over ground that is known to be free, with a stop at the far end.
            const float along = t < 5000 ? fminf(t / 3000.f, 1) : fmaxf(0, (8000.f - float(t)) / 3000.f);
            // Turning the camera takes so long that the enemy may have pushed her onto the path: stop well before her.
            const bool behind = g_act == Act::moveNpcBehind;
            if (behind && !t) memcpy(g_moveTo, g_lara, sizeof g_moveTo);
            for (int i = 0; i < 2; ++i) npc->position[i] = g_moveFrom[i] + (g_moveTo[i] - g_moveFrom[i]) * along * (behind ? .4f : .7f);
            npc->position[2] = at.z;
            const float here[3] = {at.x, at.y, at.z};
            if (t < 5000) g_farEnd = Distance(here, npc->position, 2);
        }
    }
    if (g_act == Act::askScene) {
        if (t < 1000) y = 1;
        else if (!g_asked) { g_asked = true; AskFor(g_cine); }
    }
    if (g_act == Act::walkAway) y = t < 1200 ? -1.f : t < 5000 ? 1.f : 0.f;
    if (g_act == Act::friendComes) simpeer::Place(g_lara);
    if (g_act == Act::friendActs) FriendActs();
    Walk(x, y);
}

selftest::Seen Look() {
    selftest::Seen s;
    s.now = g_now;
    auto& world = mod::World();
    s.connected = simpeer::Connected();
    s.modelThere = models::Visible() > 0;
    s.deciding = world.claim().deciding();
    s.following = world.claim().decider() && !s.deciding;
    s.alive = npcs::Alive();
    static coop::NpcEntry list[coop::kNpcMax];
    const size_t count = world.book().List(list);
    for (size_t i = 0; i < count; ++i) {
        s.copy |= world.book().SharedOf(list[i].id) == kExtra;
        if (list[i].originId == kOffered) { s.offered = true; g_target = list[i].id; }
    }
    if (!g_target && !s.offered) PickTarget();
    s.haveTarget = g_target && Find(g_target);
    s.paired = g_target && world.book().SharedOf(g_target) == kMirror;
    s.localHp = Hp(g_target);
    const auto* mirror = simpeer::Npc(s.offered ? kOffered : kMirror);
    if (mirror) {
        s.sharedHp = mirror->hp;
        if (s.haveTarget) { const Vector p = Get<Vector>(Find(g_target)); const float at[3] = {p.x, p.y, p.z}; s.error = Distance(at, mirror->position); }
    }
    s.farEnd = g_farEnd;
    s.undone = npcs::Undone();
    s.sinceAct = g_now - g_actAt;
    s.damages = simpeer::Damages();
    static const bool scene = PickScene();
    s.sceneAvailable = scene;
    const auto status = scenes::Current();
    s.holding = status.holding;
    s.watching = status.watching != 0;
    s.playing = scenes::Playing();
    g_started |= s.playing;
    s.startedScene = g_started;
    // The test walks along +Y, so the fence faces that way.
    s.pastFence = status.holding && g_lara[1] - status.spot[1] > 60;
    if (g_act == Act::walkAway && g_now - g_actAt > 4000 && g_now - g_actAt < 5000) {
        // Any movement counts, also along the wall.
        if (!g_atWall) { g_atWall = true; memcpy(g_wallAt, g_lara, sizeof g_wallAt); }
        g_drift = fmaxf(g_drift, Distance(g_lara, g_wallAt, 2));
    }
    s.drift = g_drift;
    g_mostWalked = fmaxf(g_mostWalked, Distance(g_lara, g_actFrom, 2));
    s.walked = g_mostWalked;
    s.ownInput = OwnInput();
    if (g_item.type == ~0u) {
        const coop::ItemEvent known[] = {{68, 0}, {71, 7}, {247, 2}, {15, 14}};
        for (const auto& item : known) if (!items::Has(item.type)) { g_item = item; s.itemMissing = true; break; }
        if (!s.itemMissing) g_item = {0, 31};
    } else s.itemMissing = g_item.object && !items::Has(g_item.type);
    s.itemOwned = g_item.object && items::Has(g_item.type);
    LookAtMoves(s);
    return s;
}

// The enemies the test creates would otherwise end it with a reload.
void KeepAlive(uintptr_t lara) {
    const uintptr_t health = Health(lara);
    const int hp = health ? Get<int>(health + 0x18) : 0;
    if (hp > 0 && hp < 300) Function<void (__thiscall*)(void*, int)>(0x1d7420)(reinterpret_cast<void*>(health), 300);
}

}  // namespace

// The clock of the steps. It stands still while another window is in front: the game then draws nothing and hardly runs.
bool Clock(uint32_t now) {
    static uint32_t last = now, away;
    DWORD owner = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &owner);
    const uint32_t step = now - last;
    last = now;
    if (background::On() || owner == GetCurrentProcessId()) {
        if (away >= 1000) {
            char text[80];
            snprintf(text, sizeof text, "waited %u s for the game window", unsigned(away / 1000));
            Runner().Note(text);
        }
        away = 0;
        g_now += step;
        return true;
    }
    away += step;
    return false;
}

void Tick(uint32_t now, const coop::Snapshot& local) {
    if (Runner().finished()) return;
    static uint32_t seed = 0;
    if (!seed) {
        seed = uint32_t(selftest::Option("seed", 1));
        g_random = seed;
        char text[48];
        snprintf(text, sizeof text, "seed %u", unsigned(seed));
        Runner().Note(text);
    }
    if (!Clock(now)) return;
    if (!(local.flags & coop::Playing) || (local.flags & coop::Dead)) {
        if (!g_moves.died) {
            g_moves.died = true;
            Log("sharedtest: Lara is dead or the level is gone");
            EventMessage m{};
            m.type = EventType::reloaded;
            m.reloaded = {coop::AreaHash(local.area), 0, 0};
            simpeer::Tell(m);
        }
        return;
    }
    const uintptr_t lara = LaraInstance();
    Vector at;
    if (!lara || !Controller() || !Read(lara, at)) return;
    g_lara[0] = at.x; g_lara[1] = at.y; g_lara[2] = at.z;
    if (g_moves.died) {
        g_moves.died = false;
        if (!g_deathWanted) Broken("Lara died");
        g_deathWanted = false;
        g_moves.reloaded = true;
        g_target = 0;
    }
    if (!g_deathWanted) KeepAlive(lara);
    const Act act = Runner().Step(Look());
    if (act != Act::none || Runner().finished()) { Walk(0, 0); TurnCamera(0, 0); }
    if (Runner().finished()) { mod::DisconnectSimulated(); return; }
    static const char* last = "";
    if (Runner().step() != last) {
        last = Runner().step();
        Log("sharedtest: %s", last);
        Begin(act);
    }
    Continue();
}
bool Finished() { return Runner().finished(); }
bool Failed() { return Runner().failed(); }
const char* Lines() { return Runner().lines(); }
const char* Failure() { return Runner().failure(); }

}  // namespace sharedtest

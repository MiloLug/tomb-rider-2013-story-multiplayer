#include "selftest/sharedtest.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "engine/engine.h"
#include "features/items.h"
#include "platform/log.h"
#include "app/mod.h"
#include "features/models.h"
#include "features/npcs.h"
#include "selftest/hands.h"
#include "selftest/sceneprobe.h"
#include "selftest/scenery.h"
#include "features/forced_scene.h"
#include "features/scenes.h"
#include "selftest/selftest.h"
#include "selftest/shared_steps.h"
#include "selftest/simpeer.h"
#include "selftest/stage.h"
#include "platform/steam.h"

// Autotest builds: drives the shared-world steps against the running game and the simulated friend.
namespace sharedtest {
namespace {

using namespace hands;
using selftest::Act;
using coop::EventMessage;
using coop::EventType;
using coop::ScenePhase;
using stage::kHuman;
using stage::kMirror;
using stage::PlaceFriend;
using stage::Tell;

constexpr uint32_t kExtra = 5002, kOffered = 7001, kAnimal = 146;
constexpr uint32_t kLookAwayMs = 4000;  // the camera turns first
constexpr int kMoveRate = 205, kMoveDirection = 208;

selftest::SharedRunner& Runner() {
    static char set[16];
    static const bool moves = (selftest::Option("set", set, sizeof set), !strcmp(set, "moves"));
    static const bool one = !strcmp(set, "scene");
    static selftest::SharedRunner runner(one ? selftest::kSceneSteps : moves ? selftest::kMoveSteps : selftest::kSharedSteps,
                                         one ? selftest::kSceneStepCount : moves ? selftest::kMoveStepCount : selftest::kSharedStepCount);
    return runner;
}
Act g_act = Act::none;
uint32_t g_actAt;
float g_actFrom[3], g_moveFrom[3], g_moveTo[3], g_farEnd, g_mostWalked, g_drift, g_wallAt[3];
bool g_atWall, g_started, g_asked;
uint32_t g_cine;
coop::ItemEvent g_item{0, ~0u};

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
bool g_deathWanted;
uint32_t g_forcedBefore;
uint32_t g_random = 1;

uint32_t Random(uint32_t below) { g_random = g_random * 1664525u + 1013904223u; return (g_random >> 8) % below; }
bool Every(uint32_t& at, uint32_t ms) { if (stage::now - at < ms) return false; at = stage::now; return true; }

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

void Broken(const char* what) { if (!g_moves.problem) { g_moves.problem = what; Log("sharedtest: %s", what); } }

void TrackTurns() {
    Moves& m = g_moves;
    const float yaw = mod::Local().yaw * kDegrees, camera = CameraYaw(stage::lara);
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
        uint32_t part = stage::now - m.stepAt;
        if (!m.stepAt || (part >= kStep && (m.turned[m.step >= 8] - m.stepFrom > 41.25f || part > 3 * kStep))) {
            if (m.stepAt) ++m.step;
            m.stepAt = stage::now;
            m.stepFrom = m.turned[m.step >= 8];
            part = 0;
        }
        if (m.step >= 16) { m.acted = true; return; }
        degrees = m.step < 8 ? 45.f * float(m.step + 1) : 315.f - 45.f * float(m.step - 8);
        walk = part % kStep < 300;  // once more if the ground kept her from turning
        if (part % kStep >= 750)
            if (const auto* seen = simpeer::Sees(stage::now))
                g_moves.yawError = fmaxf(g_moves.yawError, fabsf(Wrap((seen->yaw - mod::Local().yaw) * kDegrees)));
    }
    if (walk) { x = cosf(degrees / kDegrees); y = sinf(degrees / kDegrees); }
}

void LookAround() {
    Moves& m = g_moves;
    static uint32_t since;
    if (m.half < 2) {
        if (!m.cameraTurned[0]) since = stage::now;
        if (fabsf(m.cameraTurned[m.half]) >= 350.f || stage::now - since > 10000) { ++m.half; since = stage::now; }
        else TurnCamera(m.half ? -1.f : 1.f, 0);
        return;
    }
    const uint32_t t = stage::now - since;
    if (t < 3000) { TurnCamera(0, t < 1000 ? 1.f : t < 2000 ? -1.f : 0.f); m.drawnAt = models::Drawn(); return; }
    m.drawnAfter = models::Drawn() - m.drawnAt;
    m.acted = t > 4000;
}

// Turns the camera until the test's enemy is behind it.
void LookAwayFromTarget(bool count) {
    float at[3]{};
    stage::PlaceOf(stage::target, at);
    const float off = fabsf(Wrap(atan2f(at[1] - stage::lara[1], at[0] - stage::lara[0]) * kDegrees - CameraYaw(stage::lara)));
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
    memcpy(w.origin, stage::lara, sizeof w.origin);
    w.since = stage::now;
}
void WallAround(float& x, float& y) {
    WallTest& w = g_wallTest;
    if (g_moves.acted) return;
    const uint32_t t = stage::now - w.since;
    auto next = [&](WallTest::Part part) { w.part = part; w.since = stage::now; memcpy(w.from, stage::lara, sizeof w.from); };
    auto walk = [&](float scale) { x = w.way[0] * scale; y = w.way[1] * scale; };
    if (w.part > WallTest::ask) {
        const auto status = scenes::Current();
        if (!status.holding) { Broken("the scene stopped waiting"); return; }
        w.past = fmaxf(w.past, (stage::lara[0] - w.spot[0]) * w.way[0] + (stage::lara[1] - w.spot[1]) * w.way[1]);
        if (w.past > 60) { Broken("she got past the wall"); return; }
    }
    switch (w.part) {
    case WallTest::home: {
        const float dx = w.origin[0] - stage::lara[0], dy = w.origin[1] - stage::lara[1], away = sqrtf(dx * dx + dy * dy);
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
        if (Distance(stage::lara, w.from, 2) < 100) {
            Log("sharedtest: heading %d is not free", w.order[w.at] * 45);
            ++w.at; ++w.blocked;
            next(WallTest::home);
            return;
        }
        walk(1);
        stage::AskFor(0);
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
        if (t >= 1800 && !w.standing) { w.standing = true; memcpy(w.stoodAt, stage::lara, sizeof w.stoodAt); }
        if (w.standing) w.drift = fmaxf(w.drift, Distance(stage::lara, w.stoodAt, 2));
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
        w.left = Distance(stage::lara, w.from, 2);
        if (w.left < 60) { Broken("the wall does not let her go"); return; }
        Log("sharedtest: heading %d held, %.0f past, drift %.1f", w.order[w.at] * 45, double(w.past), double(w.drift));
        scenes::Drop();
        ++w.at; ++w.good;
        next(WallTest::home);
        return;
    }
}

bool g_announced;

// The friend starts a scene no script of this game asks for.
void FriendForces(uint32_t t) {
    static uint32_t sentAt;
    // A friend counts as present from the frame after the first position.
    if (t < 500 || !Every(sentAt, 500)) return;
    const bool over = forced::Counted().begun != g_forcedBefore && !scenes::Playing();
    stage::FriendScene(!g_announced ? ScenePhase::start : over ? ScenePhase::ended : ScenePhase::playing, {stage::unit, g_cine});
    g_announced = true;
}

void Cut() {
    mod::DisconnectSimulated();
    g_moves.lost = true;
    g_moves.lostAt = stage::now;
}

// Anything in any order. The rules are checked on every tick.
struct Chaos {
    uint32_t nextAt, hitAt, connectedAt, watchedAt, aloneAt, dropAt;
    float walk[2], camera;
    bool friendActs, copyWanted;
} g_chaos;
void Did(const char* what) { Log("sharedtest: random: %s; enemy health %d", what, stage::Hp(stage::target)); }

void PutMirror() { if (stage::PutMirror()) g_chaos.hitAt = stage::now; }
void ChaosRules() {
    Chaos& c = g_chaos;
    const auto status = scenes::Current();
    if (status.holding && !simpeer::Connected()) { if (!c.aloneAt) c.aloneAt = stage::now; if (stage::now - c.aloneAt > 2000) Broken("a scene waits though nobody can come"); }
    else c.aloneAt = 0;
    if (status.watching || Busy()) c.watchedAt = stage::now;
    if (!OwnInput() && stage::now - c.watchedAt > 1000) Broken("own control did not come back");
    if (stage::now - g_actAt > 5000 && simpeer::Connected() && stage::now - c.connectedAt > 5000) {
        static coop::NpcEntry list[coop::kNpcMax];
        const size_t count = mod::World().book().List(list);
        bool copy = false;
        for (size_t i = 0; i < count; ++i) copy |= mod::World().book().SharedOf(list[i].id) == kExtra;
        if (copy && !c.copyWanted && stage::now - c.dropAt > 5000) Broken("a copy stayed after the friend's enemy was gone");
        const auto* mirror = simpeer::Npc(kMirror);
        const bool paired = stage::target && engine::FindInstance(stage::target) && mod::World().book().SharedOf(stage::target) == kMirror;
        if (mirror && paired && stage::now - c.hitAt > 3000 && stage::Hp(stage::target) > 0 && stage::Hp(stage::target) != mirror->hp) {
            Log("sharedtest: enemy %u has %d health here, %d with the friend", stage::target, stage::Hp(stage::target), mirror->hp);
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
    if (int32_t(stage::now - c.nextAt) >= 0) {
        c.nextAt = stage::now + 700 + Random(1800);
        if (c.friendActs) { c.friendActs = false; Tell(ScenePhase::ended, 1); Did("the friend's scene ends"); return; }
        const bool linked = simpeer::Connected();
        switch (Random(14)) {
        case 0: case 1: case 2: { const float a = 45.f * float(Random(8)) / kDegrees; c.walk[0] = cosf(a); c.walk[1] = sinf(a); Did("walk"); break; }
        case 3: c.walk[0] = c.walk[1] = 0; Did("stand"); break;
        case 4: c.camera = float(int(Random(3)) - 1); Did("camera"); break;
        case 5: if (auto* npc = simpeer::Npc(kMirror); npc && npc->hp > 120) { npc->hp -= 50; c.hitAt = stage::now; Did("the friend hurts the enemy"); } break;
        case 6: if (engine::FindInstance(stage::target) && stage::Hp(stage::target) > 120) { npcs::Hurt(engine::FindInstance(stage::target), 40); c.hitAt = stage::now; Did("Lara hurts the enemy"); } break;
        case 7: PlaceFriend(Random(2) || scenes::Current().holding ? 3000.f : 200.f, 100); Did("the friend moves"); break;
        case 8: if (linked && !scenes::Current().holding && !scenes::Current().follows) { PlaceFriend(3000, 100); stage::AskFor(5); Did("a scene is asked for"); } break;
        case 9: if (scenes::Current().holding) { scenes::Drop(); Did("the scene is dropped"); } break;
        case 10:
            if (scenes::Current().holding) break;
            if (linked) { mod::DisconnectSimulated(); Did("the friend leaves"); }
            else { mod::ConnectSimulated(true); c.connectedAt = stage::now; c.copyWanted = false; c.dropAt = stage::now; PlaceFriend(300, 0); PutMirror(); Did("the friend is back"); }
            break;
        case 11: { const uint32_t ms = Random(4) * 100; simpeer::Delay(ms); Did(ms ? "messages come late" : "messages come at once"); break; }
        case 12:
            if (!linked) break;
            if (c.copyWanted) { simpeer::DropNpc(kExtra); c.dropAt = stage::now; Did("the friend's other enemy goes"); }
            else { const float at[3] = {stage::lara[0] + 500, stage::lara[1], stage::lara[2] + 20}; simpeer::PutNpc(kExtra, kHuman, at, 1000); Did("the friend has another enemy"); }
            c.copyWanted = !c.copyWanted;
            break;
        case 13:
            if (!linked || scenes::Current().holding) break;
            c.friendActs = true; c.walk[0] = c.walk[1] = 0; Tell(ScenePhase::start, 1); Did("the friend's scene starts");
            break;
        }
    }
    // There are cliffs further away.
    const float home[2] = {g_actFrom[0] - stage::lara[0], g_actFrom[1] - stage::lara[1]}, away = hypotf(home[0], home[1]);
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
        g_forcedBefore = forced::Counted().begun;
        g_announced = false;
        break;
    }
    case Act::cutWatch: case Act::actorDies: Tell(ScenePhase::start, 1); break;
    case Act::cutHold: PlaceFriend(3000, 0); scenery::Play({stage::unit, 4}); break;
    case Act::random: g_chaos = {}; g_chaos.connectedAt = g_chaos.nextAt = stage::now; PlaceFriend(300, 0); PutMirror(); break;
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
        else if (OwnInput() && m.backAfter == ~0u) m.backAfter = stage::now - m.lostAt;
        m.acted = m.lost;
        break;
    case Act::cutHold:
        if (!m.lost && !scenery::Asked(2000)) break;
        if (!m.lost) { if (!scenes::Current().holding) Broken("the scene was not held"); Cut(); }
        else if (!scenes::Current().holding && m.backAfter == ~0u) m.backAfter = stage::now - m.lostAt;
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
void ReportMoves(selftest::Seen& s) {
    const Moves& m = g_moves;
    s.acted = m.acted;
    s.problem = m.problem;
    for (int i = 0; i < 2; ++i) { s.turned[i] = m.turned[i]; s.cameraTurned[i] = fabsf(m.cameraTurned[i]); }
    s.yawError = m.yawError;
    s.drawnAfter = m.drawnAfter;
    s.unseen = m.walkTicks ? float(m.unseenTicks) / float(m.walkTicks) : 0;
    s.wallsGood = g_wallTest.good;
    const auto forced = forced::Counted();
    s.forced = forced.begun;
    s.missing = forced.missing;
    if (g_act == Act::friendForces) { s.piecesShown = scenery::ShownRight(); s.piecesBack = scenery::OwnShown(); s.offHome = Distance(stage::lara, g_actFrom, 2); s.fell = g_actFrom[2] - stage::lara[2]; }
    s.sceneMs = sceneprobe::Length(m.frames);
    s.lastFrame = m.frames > 0 && m.lastFrame >= m.frames - 5;
    s.backAfter = m.backAfter;
    s.reloaded = m.reloaded;
    if (scenery::Problem()) s.problem = scenery::Problem();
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
    stage::GoHome();
    BeginMove(act);
    g_act = act;
    g_actAt = stage::now;
    g_mostWalked = g_drift = 0;
    g_atWall = false;
    memcpy(g_actFrom, stage::lara, sizeof g_actFrom);
    const uint32_t object = stage::ObjectOf(stage::target) ? stage::ObjectOf(stage::target) : kHuman;
    switch (act) {
    case Act::friendDecides: mod::ConnectSimulated(true); break;
    case Act::needNpc: if (!npcs::Nearest(1e6f)) npcs::Create(kHuman); break;
    case Act::mirrorNpc:
        if (const uintptr_t at = engine::FindInstance(stage::target)) {
            const engine::Vector p = engine::Get<engine::Vector>(at);
            const float where[3] = {p.x, p.y, p.z};
            memcpy(g_moveFrom, where, sizeof where);
            memcpy(g_moveTo, stage::lara, sizeof g_moveTo);
            simpeer::PutNpc(kMirror, object, where, stage::Hp(stage::target));
        }
        break;
    case Act::hurtLocal: if (engine::FindInstance(stage::target)) npcs::Hurt(engine::FindInstance(stage::target), selftest::kTestHit); break;
    case Act::hurtShared: if (auto* npc = simpeer::Npc(kMirror)) npc->hp -= simpeer::kLargeHit; break;
    case Act::killShared: if (auto* npc = simpeer::Npc(kMirror)) npc->hp = -1; break;
    case Act::addShared: { const float at[3] = {stage::lara[0] + 500, stage::lara[1], stage::lara[2] + 20}; simpeer::PutNpc(kExtra, object, at, 1000); break; }
    case Act::dropShared: simpeer::DropNpc(kExtra); break;
    case Act::friendFollows: mod::ConnectSimulated(false); stage::target = 0; break;
    case Act::offerNpc: { const float at[3] = {stage::lara[0] + 600, stage::lara[1], stage::lara[2] + 20}; simpeer::PutNpc(kOffered, kAnimal, at, 1000); break; }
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
    uint32_t t = stage::now - g_actAt;
    float x = 0, y = 0;
    ContinueMove(t, x, y);
    if (g_act == Act::moveNpcBehind) t = t > kLookAwayMs ? t - kLookAwayMs : 0;
    if (g_act == Act::moveNpc || g_act == Act::moveNpcBehind) {
        const engine::Vector at = engine::FindInstance(stage::target) ? engine::Get<engine::Vector>(engine::FindInstance(stage::target)) : engine::Vector{};
        if (auto* npc = simpeer::Npc(kMirror)) {
            // Toward Lara and back, over ground that is known to be free, with a stop at the far end.
            const float along = t < 5000 ? fminf(t / 3000.f, 1) : fmaxf(0, (8000.f - float(t)) / 3000.f);
            // Turning the camera takes so long that the enemy may have pushed her onto the path: stop well before her.
            const bool behind = g_act == Act::moveNpcBehind;
            if (behind && !t) memcpy(g_moveTo, stage::lara, sizeof g_moveTo);
            for (int i = 0; i < 2; ++i) npc->position[i] = g_moveFrom[i] + (g_moveTo[i] - g_moveFrom[i]) * along * (behind ? .4f : .7f);
            npc->position[2] = at.z;
            const float here[3] = {at.x, at.y, at.z};
            if (t < 5000) g_farEnd = Distance(here, npc->position, 2);
        }
    }
    if (g_act == Act::askScene) {
        if (t < 1000) y = 1;
        else if (!g_asked) { g_asked = true; scenery::Play({stage::unit, g_cine}); }
    }
    if (g_act == Act::walkAway) y = t < 1200 ? -1.f : t < 5000 ? 1.f : 0.f;
    if (g_act == Act::friendComes) simpeer::Place(stage::lara);
    if (g_act == Act::friendActs) FriendActs();
    Walk(x, y);
}

// The scene the run asks for, -1 for any.
int WantedScene() {
    static const int wanted = selftest::Option("scene", -1);
    return wanted;
}

// The NPC of the local list that stands for the one the friend offered; 0 for none.
uint32_t Offered() {
    static coop::NpcEntry list[coop::kNpcMax];
    const size_t count = mod::World().book().List(list);
    uint32_t found = 0;
    for (size_t i = 0; i < count; ++i) if (list[i].originId == kOffered) found = list[i].id;
    return found;
}

// Picks what the steps work with: the enemy, the scene and the item.
void Prepare() {
    if (const uint32_t offered = Offered()) stage::target = offered;
    else if (!stage::target) stage::PickTarget();
    g_cine = WantedScene() > 0 ? uint32_t(WantedScene()) : 0;
    if (g_item.type != ~0u) return;
    g_item = {0, 31};
    const coop::ItemEvent known[] = {{68, 0}, {71, 7}, {247, 2}, {15, 14}};
    for (const auto& item : known) if (!items::Has(item.type)) { g_item = item; break; }
}

selftest::Seen Look() {
    selftest::Seen s;
    s.now = stage::now;
    auto& world = mod::World();
    s.connected = mod::SeesSimulated();
    s.modelThere = models::Visible() > 0;
    s.deciding = world.claim().deciding();
    s.following = world.claim().decider() && !s.deciding;
    s.alive = npcs::Alive();
    static coop::NpcEntry list[coop::kNpcMax];
    const size_t count = world.book().List(list);
    for (size_t i = 0; i < count; ++i) s.copy |= world.book().SharedOf(list[i].id) == kExtra;
    s.offered = Offered() != 0;
    s.haveTarget = stage::target && engine::FindInstance(stage::target);
    s.paired = stage::target && world.book().SharedOf(stage::target) == kMirror;
    s.localHp = stage::Hp(stage::target);
    const auto* mirror = simpeer::Npc(s.offered ? kOffered : kMirror);
    if (mirror) {
        s.sharedHp = mirror->hp;
        if (s.haveTarget) { const engine::Vector p = engine::Get<engine::Vector>(engine::FindInstance(stage::target)); const float at[3] = {p.x, p.y, p.z}; s.error = Distance(at, mirror->position); }
    }
    s.farEnd = g_farEnd;
    s.undone = npcs::Undone();
    s.sinceAct = stage::now - g_actAt;
    s.damages = simpeer::Damages();
    s.largeHits = simpeer::LargeHits();
    s.sceneAvailable = stage::sceneCount != 0;
    const auto status = scenes::Current();
    s.holding = status.holding;
    s.watching = status.watching != 0;
    s.playing = scenes::Playing();
    g_started |= s.playing;
    s.startedScene = g_started;
    // The test walks along +Y, so the fence faces that way.
    s.pastFence = status.holding && stage::lara[1] - status.spot[1] > 60;
    if (g_act == Act::walkAway && stage::now - g_actAt > 4000 && stage::now - g_actAt < 5000) {
        // Any movement counts, also along the wall.
        if (!g_atWall) { g_atWall = true; memcpy(g_wallAt, stage::lara, sizeof g_wallAt); }
        g_drift = fmaxf(g_drift, Distance(stage::lara, g_wallAt, 2));
    }
    s.drift = g_drift;
    g_mostWalked = fmaxf(g_mostWalked, Distance(stage::lara, g_actFrom, 2));
    s.walked = g_mostWalked;
    s.ownInput = OwnInput();
    s.itemMissing = g_item.object && !items::Has(g_item.type);
    s.itemOwned = g_item.object && items::Has(g_item.type);
    ReportMoves(s);
    if (WantedScene() >= 0 && (stage::unit != ~0u || s.connected) && g_cine >= stage::sceneCount) s.problem = "the level has no such scene";
    return s;
}

}  // namespace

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
    uint32_t away;
    if (!stage::Clock(now, &away)) return;
    if (away >= 1000) {
        char text[80];
        snprintf(text, sizeof text, "waited %u s for the game window", unsigned(away / 1000));
        Runner().Note(text);
    }
    if (!(local.flags & coop::Playing) || (local.flags & coop::Dead)) {
        if (!g_moves.died) {
            g_moves.died = true;
            if (local.flags & coop::Dead) scenery::Died(); else stage::ForgetLevel();
            Log("sharedtest: Lara is dead or the level is gone");
            simpeer::TellReloaded(coop::AreaHash(local.area));
        }
        return;
    }
    if (!stage::FindLara()) return;
    if (g_moves.died) {
        g_moves.died = false;
        if (!g_deathWanted) Broken("Lara died");
        g_deathWanted = false;
        g_moves.reloaded = true;
        stage::ForgetHome();
        stage::target = 0;
    }
    if (!g_deathWanted) stage::KeepAlive();
    stage::PickScene();
    scenery::Tick();
    Prepare();
    const Act act = Runner().Step(Look());
    if (act != Act::none || Runner().finished()) LetGo();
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

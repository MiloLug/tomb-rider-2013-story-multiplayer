#include "selftest/scenery.h"

#include <stdio.h>
#include <string.h>

#include "engine/engine.h"
#include "features/forced_scene.h"
#include "features/level_pieces.h"
#include "features/scenes.h"
#include "platform/log.h"
#include "selftest/sceneprobe.h"
#include "selftest/selftest.h"
#include "selftest/stage.h"

namespace scenery {
namespace {

using coop::LayerLoan;
using coop::LayerSet;
using coop::SceneKey;
using pieces::Kind;

constexpr uint32_t kLoadMs = 10000, kOverMs = 1000, kSwitchMs = 500, kSpareMs = 30000;

struct Entry { SceneKey key; LayerSet layers; bool hasLara; } g_list[200];
size_t g_count;

LayerSet g_own;
uint32_t g_ownUnit = ~0u;
bool g_ownFixed;  // a scene has been played, so what is shown may be borrowed

struct { uint32_t unit = ~0u; LayerSet own, theirs; } g_neighbour;

LayerLoan g_loan;  // the pieces of the scene the test asks for
SceneKey g_key, g_nextKey;
bool g_next;      // a scene to ask for as soon as the one before is over
bool g_again;     // it is held already, and only its pieces are due
bool g_early;     // it was let go before its pieces were back
enum class Part { none, loading, asked, returning } g_part = Part::none;
uint32_t g_partAt, g_askedAt;
float g_stood[3];
bool g_switched;

struct {
    bool on, ours, compared, right, haveGoal, noted;
    SceneKey key;
    LayerSet goal;
    uint32_t since, wrongSince;
    int frame;
} g_shown;
const char* g_problem;

void LoadList() {
    static bool loaded;
    if (loaded) return;
    loaded = true;
    static char text[16384];
    selftest::ReadBeside(L"trcoop-selftest-pieces.txt", text, sizeof text);
    for (const char* line = text; line && *line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : nullptr) {
        unsigned w[7];
        if (sscanf(line, "%u %u %x %x %x %x %u", &w[0], &w[1], &w[2], &w[3], &w[4], &w[5], &w[6]) != 7) continue;
        if (g_count == sizeof g_list / sizeof *g_list) { Log("scenery: too many scenes in the list"); break; }
        g_list[g_count++] = {{w[0], w[1]}, {{w[2], w[3], w[4], w[5]}}, w[6] != 0};
    }
    Log("scenery: pieces of %u scenes", unsigned(g_count));
}
const Entry* Find(SceneKey key) {
    LoadList();
    for (size_t i = 0; i < g_count; ++i) if (g_list[i].key == key) return &g_list[i];
    return nullptr;
}
bool Same(const LayerSet& a, const LayerSet& b) { return !memcmp(&a, &b, sizeof a); }

void Broken(const char* what) { if (!g_problem) { g_problem = what; Log("scenery: %s", what); } }
void Enter(Part part) { g_part = part; g_partAt = stage::now; }

void Order(bool off) {
    g_loan.Orders([](int layer, LayerLoan::Do what) {
        g_switched = true;
        Log("scenery: level piece %d %s", layer, what == LayerLoan::Do::on ? "on" : "off");
        pieces::Switch(g_loan.unit(), layer, what);
    }, off);
}
bool Done(bool (LayerLoan::*done)(const LayerSet&, const LayerSet&) const) {
    LayerSet shown{}, ready{};
    return pieces::ReadLayers(g_loan.unit(), Kind::shown, shown) && pieces::ReadLayers(g_loan.unit(), Kind::ready, ready) && (g_loan.*done)(shown, ready);
}
void Stand() { engine::Place(engine::LaraInstance(), {g_stood[0], g_stood[1], g_stood[2] + 5.f, 0}); }

// In a scene without her Lara stays on her own ground, so it is kept beside the scene's pieces.
LayerSet Goal(const Entry& e) {
    LayerSet goal = LayersOf(e.key);
    for (int i = 0; !e.hasLara && i < 4; ++i) goal.bits[i] |= g_own.bits[i];
    return goal;
}
void Load(const Entry& e) {
    if (!g_loan.active()) {
        LayerSet now{}, loaded{};
        if (!pieces::ReadLayers(e.key.unit, Kind::shown, now) || !pieces::ReadLayers(e.key.unit, Kind::loaded, loaded)) return;
        g_loan.Begin(e.key.unit, pieces::Count(e.key.unit), now, loaded, Goal(e));
        memcpy(g_stood, stage::lara, sizeof g_stood);
        g_switched = false;
    } else g_loan.Follow(Goal(e));
    Order(false);
}
void StepLoan(bool shown) {
    const bool holding = scenes::Current().holding, watching = scenes::Current().follows;
    const bool busy = shown || forced::active() || holding || watching;
    if (g_next && g_again && !watching && !holding) { g_next = g_again = false; g_early = true; }
    // The mod may still be putting back what it has borrowed.
    const bool own = g_part == Part::asked || !g_ownFixed || g_ownUnit != stage::unit || OwnShown();
    if (g_next && own && (g_again ? !watching && !shown : !busy) && g_part != Part::loading && g_part != Part::returning) {
        g_next = false;
        g_key = g_nextKey;
        if (Known(g_key)) Enter(Part::loading);
        else Broken("the level pieces of the scene are not known");
    }
    switch (g_part) {
    case Part::none: return;
    case Part::loading:
        if (watching && g_loan.active()) {  // that scene gets its pieces from the mod
            g_next = true;
            g_nextKey = g_key;
            g_loan.Return();
            Enter(Part::returning);
            return;
        }
        if (g_again && !holding) {
            g_again = false;
            g_early = true;
            if (!shown && !forced::active()) g_loan.Return();
            Enter(shown || forced::active() ? Part::asked : Part::returning);
            return;
        }
        if (shown || watching) { g_partAt = stage::now; return; }
        Load(*Find(g_key));
        if (g_loan.active() && Done(&LayerLoan::Arrived)) {
            Enter(Part::asked);
            g_ownFixed = true;
            if (!g_again) {
                g_askedAt = stage::now;
                scenes::Ask(g_key.unit, g_key.cine);
            }
            g_again = false;
        } else if (stage::now - g_partAt > kLoadMs) {
            Broken("the scene's level pieces do not load");
            g_loan.Return();
            Enter(Part::returning);
        }
        return;
    case Part::asked:
        if (watching) {  // even the same scene, when it is the friend's
            g_again = g_next = true;
            g_nextKey = g_key;
            g_loan.Return();
            Enter(Part::returning);
            return;
        }
        if (busy) g_partAt = stage::now;
        if (shown || forced::active()) Order(true);
        if (forced::pending() && g_switched) Stand();
        if (stage::now - g_partAt > kOverMs) { g_loan.Return(); Enter(Part::returning); }
        return;
    case Part::returning:
        Order(false);
        if (g_switched && !busy) Stand();
        if (Done(&LayerLoan::Arrived)) Order(true);
        if (!Done(&LayerLoan::Settled)) {
            if (stage::now - g_partAt <= kLoadMs) return;
            Broken("the own level pieces do not come back");
        }
        g_loan.Drop();
        g_part = Part::none;
        return;
    }
}

// A scene has begun: what it has to stand among.
void Began(int frame) {
    g_shown = {};
    g_shown.on = true;
    g_shown.since = stage::now;
    g_shown.frame = frame;
    if (!sceneprobe::Running(&g_shown.key)) { Broken("the scene on screen is not in the game's list"); return; }
    const bool asked = g_part == Part::asked && g_shown.key == g_key;
    g_shown.ours = asked || forced::active();
    if (!g_shown.ours) { g_ownFixed = false; return; }
    g_ownFixed = true;
    if (g_early && g_shown.key == g_key) { g_early = false; return; }
    const Entry* e = Find(g_shown.key);
    if (!e) { Broken("the level pieces of the scene are not known"); return; }
    if (asked) g_shown.goal = Goal(*e);
    else if (e->hasLara) g_shown.goal = LayersOf(e->key);
    else if (e->key.unit == g_ownUnit) g_shown.goal = g_own;
    else return;
    g_shown.haveGoal = true;
}
void Compare() {
    LayerSet shown{}, ready{};
    if (!pieces::ReadLayers(g_shown.key.unit, Kind::shown, shown) || !pieces::ReadLayers(g_shown.key.unit, Kind::ready, ready)) return;
    bool good = Same(shown, g_shown.goal);
    for (int k = 0; k < pieces::Count(g_shown.key.unit); ++k) if (g_shown.goal.Has(k)) good &= ready.Has(k);
    g_shown.compared = true;
    g_shown.right = good;
    if (good) { g_shown.wrongSince = 0; return; }
    if (!g_shown.wrongSince) g_shown.wrongSince = stage::now ? stage::now : 1;
    if (!g_shown.noted) {
        g_shown.noted = true;
        for (int k = 0; k < coop::kLayerMax; ++k) {
            if (shown.Has(k) != g_shown.goal.Has(k)) Log("scenery: scene %u:%u, level piece %d %s", g_shown.key.unit, g_shown.key.cine, k, shown.Has(k) ? "does not belong there" : "is missing");
            else if (g_shown.goal.Has(k) && !ready.Has(k)) Log("scenery: scene %u:%u, level piece %d is not loaded", g_shown.key.unit, g_shown.key.cine, k);
        }
    }
    if (stage::now - g_shown.wrongSince > kSwitchMs) Broken("the scene stands among the wrong level pieces");
}
void Watch(bool shown) {
    if (sceneprobe::Deformed()) Broken("an actor has the joints of another man");
    int frame = 0, count = 0;
    if (!shown || !sceneprobe::Frame(&frame, &count) || frame < 1) { g_shown.on = false; return; }
    SceneKey key;
    if (!g_shown.on || (frame < g_shown.frame && !(sceneprobe::Running(&key) && key == g_shown.key))) Began(frame);
    g_shown.frame = frame;
    if (count > 0 && stage::now - g_shown.since > sceneprobe::Length(count) + kSpareMs) Broken("the scene does not end in its own length and 30 s");
    if (g_shown.haveGoal) Compare();
}

}  // namespace

bool Known(SceneKey key) { return Find(key) != nullptr; }
LayerSet LayersOf(SceneKey key) {
    const Entry* e = Find(key);
    if (!e) return {};
    // Its actors stand in no piece, so that it fits everywhere.
    return e->layers.bits[0] ? e->layers : g_own;
}
coop::EventMessage PiecesFor(SceneKey key) {
    coop::EventMessage m{};
    m.type = coop::EventType::pieces;
    const LayerSet scene = LayersOf(key);
    if (scene.bits[0]) m.pieces.units[m.pieces.count++] = {key.unit, scene};
    if (g_neighbour.unit != ~0u && g_neighbour.unit != key.unit) m.pieces.units[m.pieces.count++] = {g_neighbour.unit, g_neighbour.theirs};
    return m;
}
bool Neighbour(uint32_t unit, int layer, bool on) {
    if (g_neighbour.unit != unit) {
        LayerSet now{};
        if (!pieces::ReadLayers(unit, Kind::shown, now)) return false;
        g_neighbour.unit = unit;
        g_neighbour.own = g_neighbour.theirs = now;
    }
    Log("scenery: piece %u:%d is %s here and %s in the friends' games", unit, layer, g_neighbour.own.Has(layer) ? "on" : "off", on ? "on" : "off");
    g_neighbour.theirs.Set(layer, on);
    return layer >= -1 && layer < pieces::Count(unit);
}
int NeighbourShows() {
    LayerSet shown{}, ready{};
    if (!pieces::ReadLayers(g_neighbour.unit, Kind::shown, shown) || !pieces::ReadLayers(g_neighbour.unit, Kind::ready, ready)) return -1;
    if (Same(shown, g_neighbour.own)) return 0;
    for (int k = -1; k < pieces::Count(g_neighbour.unit); ++k) if (shown.Has(k) && !g_neighbour.own.Has(k) && !ready.Has(k)) return -1;
    return Same(shown, g_neighbour.theirs) ? 1 : -1;
}
bool OwnShown() {
    LayerSet shown{};
    return g_ownUnit != ~0u && pieces::ReadLayers(g_ownUnit, Kind::shown, shown) && Same(shown, g_own);
}

void Play(SceneKey key) { g_nextKey = key; g_next = true; g_again = g_early = false; }
bool Asked(uint32_t ms) { return (g_again || (!g_next && g_part != Part::loading)) && stage::now - g_askedAt >= ms; }

void Tick() {
    static LayerSet before;
    LayerSet now{};
    if (pieces::ReadLayers(g_neighbour.unit, Kind::shown, now)) {
        LayerSet ready{};
        pieces::ReadLayers(g_neighbour.unit, Kind::ready, ready);
        static LayerSet readyBefore;
        if (!Same(now, before) || !Same(ready, readyBefore)) {
            const LayerSet* sets[] = {&now, &ready, &g_neighbour.own, &g_neighbour.theirs};
            const char* names[] = {"shown", "ready", "own", "friends'"};
            for (int i = 0; i < 4; ++i) Log("scenery: unit %u, %s pieces %08x %08x %08x %08x", g_neighbour.unit, names[i], sets[i]->bits[0], sets[i]->bits[1], sets[i]->bits[2], sets[i]->bits[3]);
        }
        before = now;
        readyBefore = ready;
    }
    const bool shown = scenes::Playing();
    g_ownFixed |= forced::active();
    if (!g_ownFixed && !shown) pieces::ReadLayers(g_neighbour.unit, Kind::shown, g_neighbour.own);
    if (!g_ownFixed && !shown && g_part == Part::none && stage::unit != ~0u && pieces::ReadLayers(stage::unit, Kind::shown, g_own)) g_ownUnit = stage::unit;
    StepLoan(shown);
    Watch(shown);
}
void Died() { g_loan.Drop(); g_part = Part::none; g_next = g_again = g_early = g_shown.on = false; }
void LevelLeft() { Died(); g_neighbour = {}; g_ownUnit = ~0u; g_ownFixed = false; }
const char* Problem() { return g_problem; }
bool ShownRight() { return g_shown.compared && g_shown.right; }

}  // namespace scenery

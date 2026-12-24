#include <initializer_list>
#include <stdio.h>
#include "selftest/selftest_steps.h"
#include "selftest/shared_steps.h"

using namespace selftest;

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

struct World {
    Observation o;
    Runner runner;
    Action last = Action::none;

    // Ticks every 100 ms; the game answers an action after `lag` ms and draws 3 times per tick while shown.
    void Run(uint32_t ms, uint32_t lag, bool draw = true) {
        for (uint32_t t = 0; t < ms && runner.verdict() == Verdict::running; t += 100) {
            o.now += 100;
            const Action a = runner.Step(o);
            if (a != Action::none) { pending = a; pendingAt = o.now + lag; last = a; }
            if (pending != Action::none && o.now >= pendingAt) Apply();
            if (o.visible && draw) o.drawn += 3;
        }
    }
    Action pending = Action::none;
    uint32_t pendingAt = 0;
    bool preview = false, models = true;
    void Apply() {
        const Action done = pending;
        pending = Action::none;
        if (done == ignore) return;
        if (done == Action::previewOn) preview = true;
        if (done == Action::previewOff) preview = false;
        if (done == Action::modelsOn) models = true;
        if (done == Action::modelsOff) models = false;
        const bool shown = preview && models;
        if (shown && !o.visible) { o.visible = 1; o.animated = animated; ++o.spawned; }
        if (!shown && o.visible) { o.visible = o.animated = 0; if (!orphan) ++o.removed; }
    }
    int animated = 1;
    Action ignore = Action::none;
    bool orphan = false;
};

static World Ready() {
    World w;
    w.o.captureOk = true;
    w.o.sharedFinished = true;
    return w;
}

// A game in which every shared-world action works; `broken` names the one that does nothing.
struct SharedWorld {
    Seen s;
    SharedRunner runner;
    Act broken{};
    bool breaks = false;
    bool echo = false;
    int lost = selftest::kTestHit;
    uint32_t burns = 0;  // hits by something else
    uint32_t shakes = 0;
    float farEnd = 100, drift = 1;

    void Do(Act a) {
        s.walked = 0;
        s.acted = s.lastFrame = s.reloaded = false;
        if (breaks && a == broken) return;
        switch (a) {
        case Act::friendDecides: s.connected = s.following = true; break;
        case Act::needNpc: s.alive = 1; s.haveTarget = true; s.localHp = 100; break;
        case Act::mirrorNpc: s.paired = true; s.sharedHp = 100; break;
        case Act::hurtLocal: s.damages += 1 + burns; s.localHp = s.sharedHp = 100 - lost - burns * 5; break;
        case Act::hurtShared: s.localHp = s.sharedHp = 20; s.damages += echo + burns; s.largeHits += echo; break;
        case Act::killShared: s.localHp = s.sharedHp = -1; break;
        case Act::addShared: s.copy = true; break;
        case Act::dropShared: s.copy = false; break;
        case Act::friendFollows: s.following = false; s.deciding = true; break;
        case Act::offerNpc: s.offered = true; s.localHp = 100; break;
        case Act::killByFriend: s.localHp = -1; break;
        case Act::askScene: s.holding = true; break;
        case Act::walkAway: s.walked = 200; s.sinceAct = 5100; s.drift = drift; break;
        case Act::friendComes: s.holding = false; s.playing = s.startedScene = true; break;
        case Act::none: s.playing = false; break;
        case Act::friendActs: s.watching = true; s.ownInput = false; s.walked = 200; break;
        case Act::friendEnds: s.watching = false; s.ownInput = true; break;
        case Act::giveItem: s.itemOwned = true; break;
        case Act::disconnect: s.connected = false; break;
        case Act::turn: s.acted = true; s.turned[0] = s.turned[1] = 360; break;
        case Act::turnCamera: s.acted = true; s.cameraTurned[0] = s.cameraTurned[1] = 350; s.drawnAfter = 60; break;
        case Act::moveNpcBehind: s.acted = true; s.unseen = .9f; s.farEnd = farEnd; s.undone += shakes; break;
        case Act::wallAround: s.acted = true; s.wallsGood = 4; break;
        case Act::friendForces: ++s.forced; s.lastFrame = true; break;
        case Act::cutWatch: s.acted = true; s.connected = s.following = false; s.backAfter = 100; break;
        case Act::cutHold: s.acted = true; s.connected = s.following = false; s.backAfter = 100; ++s.forced; s.lastFrame = true; break;
        case Act::actorDies: s.reloaded = true; break;
        case Act::random: s.acted = true; break;
        case Act::moveNpc: s.sinceAct = 8100; s.farEnd = farEnd; s.undone += shakes; break;
        }
    }
    void Run() {
        const char* last = "";
        for (int i = 0; i < 6000 && !runner.finished(); ++i) {
            s.now += 100;
            const Act a = runner.Step(s);
            if (!runner.finished() && runner.step() != last) { last = runner.step(); Do(a); }
        }
    }
};

static void SharedSteps() {
    {
        SharedWorld w;
        w.s.sceneAvailable = w.s.itemMissing = true;
        w.Run();
        CHECK(w.runner.finished() && !w.runner.failed());
        for (const auto& step : kSharedSteps) {
            char line[80];
            snprintf(line, sizeof line, "STEP %s PASS", step.name);
            CHECK(strstr(w.runner.lines(), line));
        }
    }
    {   // a level without scenes and a save that has everything
        SharedWorld w;
        w.Run();
        CHECK(w.runner.finished() && !w.runner.failed());
        CHECK(strstr(w.runner.lines(), "NOTE scene-held skipped") && strstr(w.runner.lines(), "NOTE item skipped"));
        CHECK(strstr(w.runner.lines(), "STEP watch PASS"));
    }
    for (const auto& step : kSharedSteps) {  // each action that does nothing fails its own step
        SharedWorld w;
        w.s.sceneAvailable = w.s.itemMissing = true;
        w.broken = step.act;
        w.breaks = true;
        w.Run();
        CHECK(w.runner.failed() && !strncmp(w.runner.failure(), step.name, strlen(step.name)));
    }
    {   // the enemy stays where it was
        SharedWorld w;
        w.s.error = 600;
        w.Run();
        CHECK(w.runner.failed() && strstr(w.runner.failure(), "npc-drive"));
    }
    {   // it comes back in time but never followed to the far end
        SharedWorld w;
        w.farEnd = 236;
        w.Run();
        CHECK(w.runner.failed() && strstr(w.runner.failure(), "npc-drive"));
    }
    {   // the enemy trembles against a wall
        SharedWorld w;
        w.shakes = 50;
        w.Run();
        CHECK(w.runner.failed() && strstr(w.runner.failure(), "npc-drive"));
    }
    {   // Lara does not stand still at the wall
        SharedWorld w;
        w.s.sceneAvailable = true;
        w.drift = 20;
        w.Run();
        CHECK(w.runner.failed() && strstr(w.runner.failure(), "scene-fence"));
    }
    {   // one hit counted twice
        SharedWorld w;
        w.lost = 2 * selftest::kTestHit - 10;
        w.Run();
        CHECK(w.runner.failed() && strstr(w.runner.failure(), "npc-damage-out"));
    }
    {   // the enemy burns as well
        SharedWorld w;
        w.burns = 2;
        w.Run();
        CHECK(w.runner.finished() && !w.runner.failed());
    }
    {   // copied health goes back as damage
        SharedWorld w;
        w.echo = true;
        w.Run();
        CHECK(w.runner.failed() && strstr(w.runner.failure(), "npc-damage-in"));
    }
}

static void MoveSteps() {
    auto world = [] {
        SharedWorld w;
        w.runner = SharedRunner(kMoveSteps, kMoveStepCount);
        w.s.sceneAvailable = true;
        return w;
    };
    {
        SharedWorld w = world();
        w.Run();
        CHECK(w.runner.finished() && !w.runner.failed());
        for (const auto& step : kMoveSteps) CHECK(strstr(w.runner.lines(), step.name));
    }
    for (const auto& step : kMoveSteps) {
        SharedWorld w = world();
        w.broken = step.act;
        w.breaks = true;
        w.Run();
        CHECK(w.runner.failed());
    }
    struct Case { const char* step; void (*spoil)(Seen&); };
    const Case cases[] = {
        {"turn", [](Seen& s) { s.turned[1] = 300; }}, {"turn", [](Seen& s) { s.yawError = 40; }},
        {"camera-turn", [](Seen& s) { s.cameraTurned[0] = 90; }}, {"camera-turn", [](Seen& s) { s.drawnAfter = 0; }},
        {"npc-behind", [](Seen& s) { s.unseen = .2f; }}, {"wall-around", [](Seen& s) { s.wallsGood = 1; }},
        {"forced-start", [](Seen& s) { ++s.missing; }}, {"forced-start", [](Seen& s) { s.lastFrame = false; }},
        {"forced-start", [](Seen& s) { s.piecesShown = false; }}, {"forced-start", [](Seen& s) { s.piecesBack = false; }}, {"forced-start", [](Seen& s) { s.offHome = 120; }}, {"forced-start", [](Seen& s) { s.fell = 122; }},
        {"cut-watch", [](Seen& s) { s.backAfter = 3000; }}, {"cut-hold", [](Seen& s) { s.backAfter = 3000; }},
        {"actor-dies", [](Seen& s) { s.modelThere = false; }},
    };
    for (const auto& c : cases) {
        SharedWorld w = world();
        const char* last = "";
        for (int i = 0; i < 6000 && !w.runner.finished(); ++i) {
            w.s.now += 100;
            const Act a = w.runner.Step(w.s);
            if (!w.runner.finished() && w.runner.step() != last) { last = w.runner.step(); w.Do(a); if (!strcmp(last, c.step)) c.spoil(w.s); }
        }
        CHECK(w.runner.failed() && !strncmp(w.runner.failure(), c.step, strlen(c.step)));
    }
    for (const uint32_t length : {0u, 47000u}) {  // a scene that never ends: its own length and the step's limit
        const SharedStep* step = Step("forced-start");
        SharedRunner r(step, 1);
        Seen s;
        s.sceneAvailable = true;
        s.sceneMs = length;
        s.playing = true;
        r.Step(s);
        s.now = length + step->limitMs;
        r.Step(s);
        CHECK(!r.finished());
        ++s.now;
        r.Step(s);
        CHECK(r.failed() && strstr(r.failure(), "forced-start"));
    }
    {   // a broken rule ends the test whatever the step
        SharedWorld w = world();
        w.s.problem = "deformed bones";
        w.Run();
        CHECK(w.runner.failed() && strstr(w.runner.failure(), "friend-connects: deformed bones"));
    }
    {   // a report too long for its buffer
        SharedRunner r;
        for (int i = 0; i < 400; ++i) r.Note("sixty characters of text that nobody needs to read, really not");
        CHECK(r.failed());
    }
}

int main() {
    SharedSteps(); MoveSteps();
    {
        World w = Ready();
        w.Run(60000, 300);
        CHECK(w.runner.verdict() == Verdict::pass);
        CHECK(!strcmp(w.runner.result(), "PASS"));
        CHECK(strstr(w.runner.steps(), "STEP lifecycle PASS spawned 2 removed 2"));
        CHECK(strstr(w.runner.steps(), "STEP hold PASS"));
    }
    {   // build 0111: visible and animated are set, nothing is drawn
        World w = Ready();
        w.Run(60000, 300, false);
        CHECK(w.runner.verdict() == Verdict::fail);
        CHECK(strstr(w.runner.result(), "FAIL preview-on"));
    }
    {   // pose data never arrives
        World w = Ready();
        w.animated = 0;
        w.Run(60000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL preview-on"));
    }
    {   // an actor left behind after removal
        World w = Ready();
        w.orphan = true;
        w.Run(60000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL lifecycle: spawned 2 removed 0"));
    }
    {   // drawing stops while the model stays "visible"
        World w = Ready();
        w.Run(4000, 300);
        CHECK(w.runner.verdict() == Verdict::running);
        w.Run(20000, 300, false);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL hold: draw counter stalled"));
    }
    {   // a shared-world step fails
        World w = Ready();
        w.o.sharedFailure = "npc-drive: error 600";
        w.Run(60000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && !strcmp(w.runner.result(), "FAIL npc-drive: error 600"));
    }
    {   // nothing happens after models off
        World w = Ready();
        w.ignore = Action::modelsOff;
        w.Run(60000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL models-off"));
    }
    {   // slot 0 taken by a real peer
        World w = Ready();
        w.o.slot0Busy = true;
        w.Run(10000, 300);
        CHECK(w.runner.verdict() == Verdict::skip && !strcmp(w.runner.result(), "SKIP slot 0 occupied"));
        CHECK(w.last == Action::none);
    }
    {   // waits for capture, and for it to stay ok through the settle time
        World w = Ready();
        w.o.captureOk = false;
        w.Run(30000, 300);
        CHECK(w.runner.verdict() == Verdict::running && w.last == Action::none);
        w.o.captureOk = true;
        w.Run(1000, 300);
        CHECK(w.last == Action::none);
        w.o.captureOk = false;
        w.Run(500, 300);
        w.o.captureOk = true;
        w.Run(1500, 300);
        CHECK(w.last == Action::none);
        w.Run(1000, 300);
        CHECK(w.last == Action::previewOn);
    }
    {   // a skip is final: later observations change nothing
        World w = Ready();
        w.runner.Skip("no save available");
        w.Run(10000, 300);
        CHECK(w.runner.verdict() == Verdict::skip && !strcmp(w.runner.result(), "SKIP no save available"));
        CHECK(w.last == Action::none);
    }
    printf(failures ? "selftest_test: FAILED\n" : "selftest_test: ok\n");
    return failures != 0;
}

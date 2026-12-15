#include <stdio.h>
#include "selftest_steps.h"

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
    return w;
}

int main() {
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

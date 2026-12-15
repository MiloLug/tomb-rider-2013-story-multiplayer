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
            o.npcId = runner.wantsNpc() && nextNpc < npcCount ? npcs[nextNpc] + (runtime ? 0x40000000u : 0) : 0;
            o.npcPlaced = !runtime;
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
        if (done == Action::killNpc || done == Action::killNpcAsLocal) {
            const uint32_t id = npcs[nextNpc++] + (runtime ? 0x40000000u : 0);
            if (done == Action::killNpcAsLocal && !noFilter) { if (runtime) ++o.runtimeBorn; else ++o.queued; }
            ++o.replaySeq;
            o.replayId = wrongId ? id + 1000 : id; o.replayHpBefore = 100; o.replayHpAfter = survive ? 5 : 0; o.replayFlags = 0x800;
            if (!silent) { ++o.listenerCalls; o.lastVictim = id; }
            o.replayKillsBefore = kills; o.replayKillsAfter = noCredit ? kills : ++kills;
            if (echo) { if (runtime) ++o.runtimeBorn; else ++o.queued; }
            return;
        }
        if (done == Action::previewOn) preview = true;
        if (done == Action::previewOff) preview = false;
        if (done == Action::modelsOn) models = true;
        if (done == Action::modelsOff) models = false;
        const bool shown = preview && models;
        if (shown && !o.visible) { o.visible = 1; o.animated = animated; ++o.spawned; }
        if (!shown && o.visible) { o.visible = o.animated = 0; if (!orphan) ++o.removed; }
    }
    int animated = 1;
    // Shared kills.
    uint32_t npcs[16] = {101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116};
    unsigned npcCount = 12, nextNpc = 0;
    bool survive = false, silent = false, echo = false, wrongId = false, noCredit = false, runtime = false, noFilter = false;
    int kills = 7;
    Action ignore = Action::none;
    bool orphan = false;
};

static World Ready() {
    World w;
    w.o.captureOk = true;
    w.o.listener = true;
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
    {   // the whole run with kills: replay, listener proof, no echo, burst of 10 more
        World w = Ready();
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::pass);
        CHECK(strstr(w.runner.steps(), "STEP kills-listener PASS"));
        CHECK(strstr(w.runner.steps(), "STEP kills-replay PASS id 101 hp 100 -> 0"));
        CHECK(strstr(w.runner.steps(), "STEP kills-listener-fired PASS"));
        CHECK(strstr(w.runner.steps(), "STEP kills-credit PASS kill counter 7 -> 8"));
        CHECK(strstr(w.runner.steps(), "STEP kills-no-echo PASS"));
        CHECK(strstr(w.runner.steps(), "NOTE xp 0 -> 0 after the replay of id 101"));
        CHECK(strstr(w.runner.steps(), "STEP kills-burst PASS 10 more replays, 10 died, 0 survived"));
        CHECK(strstr(w.runner.steps(), "STEP kills-local-filter PASS placed id 102: queue 0 -> 1, runtime-born 0 -> 0"));
        CHECK(w.nextNpc == 12);
    }
    {   // fewer NPCs than the burst size
        World w = Ready();
        w.npcCount = 3;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::pass && strstr(w.runner.steps(), "STEP kills-burst PASS 1 more replays"));
    }
    {   // nothing placed is loaded: the kill steps cannot run
        World w = Ready();
        w.npcCount = 0;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::skip && !strcmp(w.runner.result(), "SKIP no NPC loaded"));
        CHECK(strstr(w.runner.steps(), "STEP lifecycle PASS"));
    }
    {   // the replay leaves the NPC alive
        World w = Ready();
        w.survive = true;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-replay: id 101 hp 100 -> 5"));
    }
    {   // the engine never calls the listener for the replayed death
        World w = Ready();
        w.silent = true;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-listener-fired"));
    }
    {   // the listener sends the replay back out
        World w = Ready();
        w.echo = true;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-no-echo: local queue 0 -> 1"));
    }
    {   // the update callback never answers
        World w = Ready();
        w.ignore = Action::killNpc;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-replay: id 101: no result"));
    }
    {   // another record was replayed than the one asked for
        World w = Ready();
        w.wrongId = true;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-replay: replayed id 1101, expected 101"));
    }
    {   // the game never counts the kill for the local Lara
        World w = Ready();
        w.noCredit = true;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-credit: kill counter 7 -> 7"));
    }
    {   // runtime-born NPCs are counted, not queued
        World w = Ready();
        w.runtime = true;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::pass);
        CHECK(strstr(w.runner.steps(), "STEP kills-local-filter PASS runtime-born id 1073741926: queue 0 -> 0, runtime-born 0 -> 1"));
    }
    {   // the listener ignores the player's own kill
        World w = Ready();
        w.noFilter = true;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-local-filter: placed id 102"));
    }
    {   // the echo of a runtime-born victim shows only in the runtime-born counter
        World w = Ready();
        w.runtime = true;
        w.echo = true;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-no-echo: local queue 0 -> 0, runtime-born 0 -> 1"));
    }
    {   // the listener never registers
        World w = Ready();
        w.o.listener = false;
        w.Run(120000, 300);
        CHECK(w.runner.verdict() == Verdict::fail && strstr(w.runner.result(), "FAIL kills-listener: not registered"));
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

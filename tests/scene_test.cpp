#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/figures.h"
#include "core/poses.h"
#include "core/scene.h"

using namespace coop;
static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

constexpr SceneKey kBow{49, 2}, kWolves{49, 5}, kWalk{49, 1};  // kWalk leaves the player free

// Machines with a script each: a trigger asks for a scene, the scene runs for some time once let through.
struct Net;
struct Machine {
    uint64_t id = 0;
    SceneGate gate;
    float position[3]{};
    bool dead = false, playing = true, busy = false, linked = true, deaf = false, locked = false, paused = false, lost = false, hosted = false, reads = true;  // reads: a scene before it plays
    SceneKey trigger{}, asked[4]{}, running{};
    float triggerAt[3]{}, triggerRange = 60;
    bool armed = false;
    int area = 0, askedCount = 0, started = 0, direct = 0, moved = 0, deaths = 0;
    uint32_t runUntil = 0, startedAt = 0, sceneMs = 5000;
    uint32_t loadMs = 0, loadUntil = 0;  // from the start to the first frame, when the mod starts it
    uint32_t longs[10]{};                // length by scene number, 0: sceneMs
    struct { SceneKey key; uint32_t from, to; } shows[16]{};  // to: 0 while it runs
    int showCount = 0, letGo = 0;        // letGo: times its watching ended
    bool watched = false;
    enum { same, behind, passed, loads } point = same;  // of her own story towards any scene a friend waits with
    bool quick = false;   // her script can also be asked for a scene that did not wait
    int asks = 0;         // times it was asked
    SceneKey owed{};      // that her script asks for in a moment
    uint32_t owedAt = 0, chance = 0, story = 1;
    SceneKey shown[16]{};  // by the mod, since she died or left
    int shownCount = 0;
    // `n` scenes were on screen, in this order, and each to its end.
    bool Showed(std::initializer_list<uint32_t> cines) const {
        int i = 0;
        bool same = showCount == int(cines.size());
        for (uint32_t cine : cines) { if (same) same = shows[i].key.cine == cine && shows[i].to && shows[i].to - shows[i].from + 50 >= (longs[cine] ? longs[cine] : sceneMs); ++i; }
        return same;
    }
};
struct Net {
    Machine m[4];
    int players;
    uint32_t now = 100000, delay = 100, sampleLag = 0;
    struct Item { int from, to; uint32_t at; SceneEvent event; } queue[4096];
    int count = 0;
    float shown[4][3]{};
    uint32_t shownAt[4]{};

    explicit Net(int n) : players(n) {
        for (int i = 0; i < n; ++i) { m[i].id = uint64_t(i + 1); m[i].gate.SetSelf(m[i].id); m[i].position[0] = 1000.f * float(i); }
    }
    bool cut = false;  // between the second and the third
    bool Gap(int i, int j) const { return m[i].lost || m[j].lost || (cut && i && j && i + j == 3); }
    SceneInput Input(int i) {
        SceneInput in{};
        Machine& me = m[i];
        in.now = now; in.playing = me.playing; in.dead = me.dead; in.busy = me.busy;
        in.running = me.runUntil > now;
        in.locked = me.locked;
        in.hosted = me.hosted;
        in.paused = me.paused;
        const SceneKey own = me.gate.engaged() ? me.gate.scene() : me.running;
        if ((me.gate.engaged() && me.reads) || (in.running && own == me.running)) in.cast = own == kWalk ? Cast::open : Cast::taken;
        memcpy(in.position, me.position, sizeof in.position);
        int slot = 0;
        for (int j = 0; j < players; ++j) {
            if (j == i) continue;
            in.friends[slot++] = {m[j].linked && me.linked ? m[j].id : 0, m[j].linked && me.linked && !m[j].dead && m[j].playing && m[j].area == me.area,
                                  {shown[j][0], shown[j][1], shown[j][2]}, false,
                                  !m[j].playing || Gap(i, j) ? Where::away : m[j].dead ? Where::dead : m[j].area != me.area ? Where::elsewhere : Where::here, Gap(i, j)};
        }
        in.chance = me.chance;
        in.story = me.story;
        return in;
    }
    void Close(Machine& a) { if (a.showCount && !a.shows[a.showCount - 1].to) a.shows[a.showCount - 1].to = now < a.runUntil ? now : a.runUntil; }
    void Start(Machine& a, SceneKey key, uint32_t load = 0) {
        Close(a);
        ++a.started; a.running = key; a.startedAt = now; a.runUntil = now;
        a.loadUntil = now + load;
        if (!load) Show(a);
    }
    void Show(Machine& a) {
        a.loadUntil = 0;
        const uint32_t longs = a.running.cine < 10 ? a.longs[a.running.cine] : 0;
        a.runUntil = now + (longs ? longs : a.sceneMs);
        if (a.runUntil > now && a.showCount < 16) a.shows[a.showCount++] = {a.running, now, 0};
    }
    // True when the script's call was held.
    bool Ask(int i, SceneKey key, bool loading = false) {
        const bool held = m[i].gate.Ask(key, loading, Input(i));
        if (!held) Start(m[i], key);
        return held;
    }
    // A scene that cannot wait.
    void AskNow(int i, SceneKey key) {
        const bool busy = m[i].busy;
        m[i].busy = true;
        CHECK(!Ask(i, key));
        m[i].busy = busy;
    }
    void Reload(int i) {
        m[i].dead = false; m[i].runUntil = m[i].owedAt = 0;
        m[i].gate.Reset();
        for (int j = 0; j < players; ++j) if (j != i) m[j].gate.PeerReloaded(m[i].id);
    }
    int Acting() const { int n = 0; for (int i = 0; i < players; ++i) n += m[i].gate.acting(); return n; }
    template<class Until> bool RunUntil(uint32_t ms, Until until) { for (uint32_t t = 0; t < ms && !until(); t += 50) Run(50); return until(); }
    void Trigger(SceneKey key, float x) { for (int i = 0; i < players; ++i) { m[i].armed = true; m[i].trigger = key; m[i].triggerAt[0] = x; } }
    void Run(uint32_t ms) {
        for (uint32_t t = 0; t < ms; t += 50) {
            now += 50;
            for (int i = 0; i < players; ++i) if (now - shownAt[i] >= sampleLag) { shownAt[i] = now; memcpy(shown[i], m[i].position, sizeof shown[i]); }
            for (int i = 0; i < players; ++i) {
                Machine& a = m[i];
                if (a.loadUntil && now >= a.loadUntil) Show(a);
                if (a.runUntil <= now) Close(a);
                if (a.armed && !a.dead && fabsf(a.position[0] - a.triggerAt[0]) < a.triggerRange) { a.armed = false; Ask(i, a.trigger); }
                if (a.owedAt && now >= a.owedAt) { a.owedAt = 0; if (!a.dead && a.playing) Ask(i, a.owed); }
                SceneOrders out;
                a.gate.Update(Input(i), out);
                if (out.own) {
                    const bool may = a.point == Machine::same && (a.quick || !a.gate.follows());
                    ++a.asks;
                    if (a.point != Machine::loads) a.gate.OwnAnswer(out.ownKey, may ? Own::fired : a.point == Machine::passed ? Own::passed : Own::refused);
                    if (may) { a.owed = out.ownKey; a.owedAt = now + 100; }
                }
                for (size_t k = 0; k < out.releaseCount; ++k) Start(a, out.release[k]);
                if (a.dead || !a.playing) a.shownCount = 0;
                if (out.direct) {
                    for (int k = 0; k < a.shownCount; ++k) CHECK(!(a.shown[k] == out.scene));  // by the mod only once
                    if (a.shownCount < 16) a.shown[a.shownCount++] = out.scene;
                }
                if (out.direct) { ++a.direct; Start(a, out.scene, a.loadMs); }
                if (out.move) { ++a.moved; memcpy(a.position, out.to, sizeof a.position); }
                if (out.die) { a.dead = true; ++a.deaths; }
                const bool watches = a.gate.watching() != 0;
                a.letGo += a.watched && !watches;
                a.watched = watches;
                CHECK(out.sendCount < kSceneSendMax);
                for (size_t k = 0; k < out.sendCount; ++k)
                    for (int j = 0; j < players; ++j) if (j != i && a.linked && m[j].linked) queue[count++] = {i, j, now + delay, out.send[k].scene};
            }
            int kept = 0;
            for (int q = 0; q < count; ++q) {
                if (queue[q].at > now) { queue[kept++] = queue[q]; continue; }
                if (!m[queue[q].to].deaf) m[queue[q].to].gate.Receive(m[queue[q].from].id, queue[q].event, now);
            }
            count = kept;
        }
    }
};

static void TogetherWithOneActor() {
    Net n(2);
    n.Trigger(kBow, 500);
    n.m[0].position[0] = 500;
    n.Run(20000);
    CHECK(n.m[0].gate.holding() && !n.m[0].started && !n.m[1].started);  // no time limit
    uint64_t from;
    CHECK(n.m[1].gate.Invited(&from) && from == 1);
    n.m[0].position[0] = 0;  // walks around meanwhile
    n.m[1].position[0] = 20;
    n.Run(3000);
    CHECK(!n.m[0].started);  // together, but away from the spot
    n.m[0].position[0] = 480;
    n.m[1].position[0] = 480 + 175;
    n.Run(1000);
    CHECK(!n.m[0].started);  // too far
    n.m[1].armed = false;
    n.m[1].position[0] = 520;
    n.m[1].armed = true;
    n.Run(1500);
    CHECK(n.m[0].started == 1 && n.m[1].started == 1 && n.m[1].direct == 0 && n.m[1].moved == 1);
    CHECK(n.m[0].gate.acting() && n.m[1].gate.watching() == 1 && !n.m[0].gate.watching());
    CHECK(n.m[1].startedAt - n.m[0].startedAt <= 200);
    n.Run(3000);
    CHECK(n.m[1].gate.watching() == 1);
    n.Run(6000);
    CHECK(!n.m[1].gate.watching() && !n.m[0].gate.acting() && !n.m[0].gate.holding() && !n.m[1].gate.holding());
    CHECK(n.m[0].started == 1 && n.m[1].started == 1 && !n.m[1].gate.Invited(&from));
}

// Her script has not asked when the friend waits: it is asked, and then plays the scene itself.
static void HerOwnScriptIsAsked() {
    Net n(2);
    n.m[0].position[0] = 500;
    CHECK(n.Ask(0, kBow));
    n.m[1].position[0] = 500 + 165;
    n.Run(900);
    CHECK(!n.m[1].asks);  // it may be about to ask by itself
    n.Run(1600);
    CHECK(n.m[1].asks == 1 && n.m[0].gate.acting() && n.m[1].gate.watching() == 1);
    CHECK(n.m[0].started == 1 && n.m[1].started == 1 && n.m[1].direct == 0);
}

static void MovingTheWatcherFiresItsTrigger() {
    Net n(2);
    n.m[1].triggerRange = 20;
    n.Trigger(kBow, 500);
    n.m[1].position[0] = 540;
    n.m[0].position[0] = 500;
    n.Run(2000);
    CHECK(n.m[0].started == 1 && n.m[1].started == 1 && n.m[1].direct == 0 && n.m[1].moved == 1);
    CHECK(n.m[1].startedAt >= n.m[0].startedAt);
}

// Three games, and two or all of their scripts ask before any message has arrived.
static void SeveralAskAtOnce() {
    for (int asking = 2; asking <= 3; ++asking)
        for (uint32_t delay : {50u, 150u, 300u}) {
            Net n(3);
            n.delay = delay;
            for (auto& m : n.m) m.position[0] = 500;
            for (int i = 0; i < asking; ++i) CHECK(n.Ask(i, kBow));
            n.Run(4500);
            CHECK(n.m[0].gate.acting() && n.m[1].gate.watching() == 1 && n.m[2].gate.watching() == 1);
            n.Run(12000);
            for (int i = 0; i < 3; ++i) CHECK(n.m[i].started == 1 && !n.m[i].gate.watching() && !n.m[i].gate.acting());
        }
}

static void AnotherStartDoesNotTakeTheWatcher() {
    Net n(3);
    for (auto& m : n.m) m.position[0] = 500;
    n.m[1].sceneMs = n.m[2].sceneMs = 9000;
    n.m[0].linked = false;
    CHECK(n.Ask(1, kBow));
    n.Run(4500);
    CHECK(n.m[1].gate.acting() && n.m[2].gate.watching() == 2);
    const int moved = n.m[2].moved;
    n.m[0].linked = true;
    n.Run(100);
    n.m[2].gate.Receive(1, {kWolves.unit, kWolves.cine, ScenePhase::start, {900, 0, 0}, 0, 0, 0}, n.now);
    n.Run(1000);
    CHECK(n.m[2].gate.watching() == 2 && n.m[2].moved == moved);
}

static void ActorDiesBeforeTheScene() {
    Net n(3);
    for (auto& m : n.m) m.position[0] = 500;
    n.m[2].point = Machine::behind;
    CHECK(n.Ask(0, kBow) && n.Ask(1, kBow));
    n.Run(3000);
    CHECK(!n.m[0].started && !n.m[1].started);
    n.m[0].dead = true;
    n.m[0].gate.Reset();
    n.m[2].point = Machine::same;
    ++n.m[2].story;
    n.Run(20000);
    CHECK(!n.m[1].started && !n.m[2].started && n.m[1].gate.holding() && n.m[2].gate.holding());  // the dead one is waited for
    n.Reload(0);
    n.Run(3000);
    CHECK(n.Acting() == 1 && n.m[0].started == 1 && n.m[1].started == 1 && n.m[2].started == 1);
}




// The others answer a request for a scene they have seen; a watcher must not take that for a scene that goes on.
static void MissedEndWhileAnotherAsks() {
    Net n(4);
    n.m[2].linked = n.m[3].linked = false;
    n.m[0].position[0] = n.m[1].position[0] = 500;
    CHECK(n.Ask(0, kBow) && n.Ask(1, kBow));
    n.Run(3000);
    CHECK(n.m[0].gate.acting() && n.m[1].gate.watching() == 1);
    n.m[1].deaf = true;
    n.Run(3500);
    CHECK(!n.m[0].gate.acting() && n.m[1].gate.watching() == 1);
    n.m[1].deaf = false;
    n.m[2].linked = n.m[3].linked = true;
    CHECK(n.Ask(2, kBow));  // held, because the fourth has not seen it
    n.Run(8000);
    CHECK(!n.m[1].gate.watching());
}

// The first and the third have each seen a scene alone; the third asks for the one the first knows.
static void AskForASeenSceneMeanwhile() {
    for (bool whileActing : {false, true}) {
        Net n(3);
        for (auto& m : n.m) m.linked = false;
        CHECK(!n.Ask(0, kWolves) && !n.Ask(2, kBow));
        n.Run(9000);
        for (auto& m : n.m) m.linked = true;
        n.m[1].gate.Passed(kWolves);
        n.m[0].position[0] = n.m[1].position[0] = 500;
        n.m[2].position[0] = 3000;
        n.m[0].started = n.m[1].started = 0;
        if (whileActing) n.m[1].sceneMs = 500;  // its own copy must not be what keeps it watching
        if (!whileActing) CHECK(n.Ask(2, kWolves));
        n.Run(300);
        CHECK(n.Ask(0, kBow));
        if (whileActing) {
            n.Run(4000);
            CHECK(n.m[0].gate.acting() && n.m[1].gate.watching() == 1);
            n.Ask(2, kWolves);
            n.Run(1500);
            CHECK(n.m[0].gate.acting() && n.m[1].gate.watching() == 1);
        }
        n.Run(5000);
        CHECK(n.m[0].started == 1 && n.m[1].started == 1);
    }
}

static void ActorLeavesTheOthers() {
    Net n(3);
    n.m[0].position[0] = 500;
    CHECK(n.Ask(0, kBow));
    n.Run(500);
    n.m[1].position[0] = 500;
    CHECK(n.Ask(1, kBow));
    n.Run(500);
    n.m[0].linked = false;
    n.m[2].position[0] = 500;
    n.Run(4500);
    CHECK(n.m[1].gate.acting() && n.m[2].gate.watching() == 2);
}

static void BothAskAtOnce() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    CHECK(n.Ask(1, kBow) && n.Ask(0, kBow));
    n.Run(2000);
    CHECK(n.m[0].started == 1 && n.m[1].started == 1);
    CHECK(n.m[0].gate.acting() && !n.m[0].gate.watching() && n.m[1].gate.watching() == 1);
}

// The lowest id draws, whoever asked first, and everyone follows the one that was drawn.
static void TheDrawnOneActs() {
    for (int players = 2; players <= 4; ++players) for (int drawn = 0; drawn < players; ++drawn) for (uint32_t delay : {50u, 300u}) {
        Net n(players);
        n.delay = delay;
        for (auto& m : n.m) { m.position[0] = 500; m.chance = uint32_t(players + 3); }
        n.m[0].chance = uint32_t(drawn + players);
        CHECK(n.Ask(players - 1, kBow));
        n.Run(3500);
        CHECK(n.Acting() == 1 && n.m[drawn].gate.acting());
        for (int i = 0; i < players; ++i) CHECK(n.m[i].started == 1 && !n.m[i].direct && (i == drawn || n.m[i].gate.watching() == uint64_t(drawn + 1)));
        n.Run(9000);
        for (int i = 0; i < players; ++i) CHECK(n.m[i].started == 1 && !n.m[i].gate.follows() && !n.m[i].gate.holding() && !n.m[i].gate.acting());
    }
}

static void StartsAtOnce() {
    { Net n(1); CHECK(!n.Ask(0, kBow)); }
    { Net n(2); n.m[1].linked = false; n.Run(100); CHECK(!n.Ask(0, kBow)); }
    { Net n(2); n.Run(100); CHECK(!n.Ask(0, kBow, true)); }
    { Net n(2); n.Run(100); n.m[0].busy = true; CHECK(!n.Ask(0, kBow)); CHECK(!n.m[0].moved && !n.m[1].moved); }
    { Net n(2); n.Run(100); CHECK(n.Ask(0, kBow)); CHECK(n.Ask(0, kBow)); }
}

static void ChainedScenesGoOn() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.Ask(0, kBow);
    n.Run(4000);
    CHECK(n.m[0].gate.acting());
    n.m[0].runUntil = n.m[1].runUntil = n.now;
    n.Run(500);
    CHECK(!n.Ask(0, kWolves) && !n.Ask(1, kWolves));
    n.Run(3000);
    CHECK(n.m[0].gate.acting() && n.m[1].gate.watching() == 1);
    for (int i = 0; i < 80 && n.m[0].gate.acting(); ++i) n.Run(100);
    n.Run(1000);  // told, not found out by the silence
    CHECK(!n.m[0].gate.acting() && !n.m[1].gate.watching() && n.m[1].started == 2);
    n.Run(4000);
    n.m[0].runUntil = n.now + 1000;  // one the game ran without a script asking
    n.Run(2500);
    CHECK(!n.m[0].gate.acting() && !n.Ask(0, {49, 9}));
}

// Dead, in a menu or in another level: the friend is waited for, however long. Only hanging up ends it.
static void WaitsForAFriendWhoIsAway() {
    for (int way = 0; way < 3; ++way) for (bool hangsUp : {false, true}) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        b.dead = way == 0; b.playing = way != 1; b.area = way == 2;
        CHECK(n.Ask(0, kBow));
        n.Run(60000);
        CHECK(a.gate.holding() && !a.started && !b.started && !b.asks);
        CHECK(a.gate.WaitsFor(n.Input(0).friends[0], kBow, n.now) == (way == 0 ? Wait::dead : way == 1 ? Wait::away : Wait::elsewhere));
        if (hangsUp) { b.linked = false; n.Run(200); CHECK(a.started == 1 && !a.gate.holding() && !b.started); continue; }
        b.dead = false; b.playing = true; b.area = 0;
        n.Run(2000);
        CHECK(!a.started && a.gate.WaitsFor(n.Input(0).friends[0], kBow, n.now) == Wait::distant);
        b.position[0] = 100;
        n.Run(2000);
        CHECK(a.started == 1 && b.started == 1 && !b.direct && n.Acting() == 1);
    }
}
static void WaitsForAFriendWhoIsBehind() {
    for (int way = 0; way < 6; ++way) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = b.position[0] = 500;
        b.point = Machine::behind;
        CHECK(n.Ask(0, kBow));
        n.Run(60000);
        CHECK(a.gate.holding() && !a.started && !b.started && b.asks == 1 && b.gate.Behind());
        CHECK(a.gate.WaitsFor(n.Input(0).friends[0], kBow, n.now) == Wait::behind);
        b.point = Machine::same;
        n.Run(5000);
        CHECK(!a.started && b.asks == 1);  // nothing has changed for her
        if (way == 0) ++b.story;
        if (way == 1) { b.position[0] = 2000; n.Run(500); b.position[0] = 500; }
        if (way == 2) { b.busy = true; n.Run(500); CHECK(b.asks == 1); b.busy = false; }
        if (way == 3) { b.dead = true; n.Run(100); n.Reload(1); }
        if (way == 4) { a.dead = true; n.Run(100); n.Reload(0); CHECK(n.Ask(0, kBow)); ++b.story; }
        if (way == 5) CHECK(n.Ask(1, kBow));  // by itself
        n.Run(3000);
        CHECK(a.started == 1 && b.started == 1 && !b.direct && n.Acting() == 1 && b.asks == (way == 5 ? 1 : 2) && !b.gate.Behind());
    }
}
static void AFriendWhoPassedItIsNotWaitedFor() {
    for (int way = 0; way < 3; ++way) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = 500;
        if (way != 1) b.gate.Passed(kBow);  // the mark in her save
        if (way == 1) { b.point = Machine::passed; b.position[0] = 500; }
        if (way == 2) a.gate.Receive(2, {kBow.unit, kBow.cine, ScenePhase::ended, {}, 0, 0, 0}, n.now);
        if (way == 2) { CHECK(n.Ask(1, kBow)); n.Run(200); }  // but her own script asks for it: a checkpoint inside the scene, then a death
        CHECK(n.Ask(0, kBow));
        n.Run(2000);
        CHECK(a.started == (way != 2) && !b.started && !b.moved && a.gate.holding() == (way == 2));
        b.position[0] = 500;
        n.Run(2000);
        CHECK(a.started == 1 && b.started == (way == 2));
    }
}
// Two scenes wait and two players draw in the same moment, so each of the two drawn is told to follow the other.
static void TwoDrawnAtOnce() {
    Net n(3);
    for (auto& m : n.m) m.position[0] = 0;
    n.Run(100);
    for (int i = 1; i < 3; ++i) { n.Ask(i, kBow); n.Ask(i, kWolves); }
    n.m[1].gate.Receive(3, {kWolves.unit, kWolves.cine, ScenePhase::start, {}, 0, 0, 3}, n.now);
    n.m[1].gate.Receive(1, {kBow.unit, kBow.cine, ScenePhase::start, {}, 0, 0, 2}, n.now);
    n.m[2].gate.Receive(1, {kBow.unit, kBow.cine, ScenePhase::start, {}, 0, 0, 2}, n.now);
    n.Run(50);
    CHECK(n.m[1].gate.acting() && n.m[2].gate.follows() == 2);
}
// The one drawn is linked to the first, but not to the second, who must not wait for them for ever.
static void DrawnBeyondAGap() {
    Net n(3);
    for (auto& m : n.m) m.position[0] = 0;
    n.Run(100);
    n.Ask(1, kBow);
    n.cut = true;
    n.Run(100);
    n.m[1].gate.Receive(1, {kBow.unit, kBow.cine, ScenePhase::start, {}, 0, 0, 3}, n.now);
    n.Run(200);
    CHECK(!n.m[1].gate.holding() && n.m[1].started == 1);
}
// A gap in the connection does not start the scene without her.
static void AGapIsNoGoodbye() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    b.position[0] = 3000;
    CHECK(n.Ask(0, kBow));
    n.Run(1000);
    b.lost = true;
    n.Run(20000);
    CHECK(a.gate.holding() && !a.started);
    b.lost = false;
    b.position[0] = a.position[0];
    CHECK(n.RunUntil(6000, [&] { return a.started || b.started; }));
}
// She came back from a gap with an older save.
static void AGapForgetsWhatWasPlayed() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    n.Run(100);
    b.gate.Passed(kBow);
    a.gate.Receive(2, {kBow.unit, kBow.cine, ScenePhase::ended, {}, 0, 0, 0}, n.now);
    b.linked = false;
    n.Run(1000);
    b.gate.Reset();
    b.linked = true;
    n.Run(1000);
    CHECK(n.Ask(0, kBow));
}
// A lever or a camp elsewhere is no scripted move of the held scene.
static void ALockElsewhereReleasesNothing() {
    for (int way = 0; way < 4; ++way) {  // a lever elsewhere, one at the place, a script's lock elsewhere, and one at the place with a pause
        const bool atThePlace = way & 1;
        Net n(2);
        Machine& a = n.m[0];
        a.hosted = way != 2;
        n.m[1].playing = false;
        CHECK(n.Ask(0, kBow));
        n.Run(500);
        if (atThePlace) a.locked = true;
        n.Run(100);
        if (way == 3) { a.locked = false; a.paused = true; }
        a.position[0] += 900;
        n.Run(200);
        a.paused = false;
        a.locked = true;
        if (way == 2) {  // a menu closes
            n.Run(1500);
            a.locked = false;
            n.Run(50);
            a.locked = true;
            n.Run(1500);
            CHECK(a.gate.holding() && !a.started);
        }
        n.Run(2500);
        CHECK(a.gate.holding() == (way == 0) && a.started == int(way != 0));
    }
}
// She loads an older save from the menu, and no word of a reload reaches the friend.
static void AnOlderSaveIsAskedAnew() {
    for (bool older : {true, false}) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        b.gate.Passed(kBow);
        a.gate.Receive(2, {kBow.unit, kBow.cine, ScenePhase::ended, {}, 0, 0, 0}, n.now);
        b.playing = false;
        n.Run(1000);
        if (older) b.gate.Reset();
        b.playing = true;
        n.Run(1000);
        CHECK(n.Ask(0, kBow));
        n.Run(3000);
        CHECK(a.gate.holding() == older && a.started == !older && !b.started);
    }
}
// Every holder tells of its request, also of one it did not begin.
static void EveryAskerIsHeard() {
    for (int players = 2; players <= 4; ++players) for (int order = 0; order < 2; ++order) {
        Net n(players);
        for (auto& m : n.m) { m.position[0] = 500; m.point = Machine::behind; }
        for (int i = 0; i < players; ++i) {
            n.Run(1000);
            CHECK(n.Acting() == 0 && n.Ask(order ? i : players - 1 - i, kBow));
        }
        n.Run(1000);
        CHECK(n.Acting() == 1);
        for (int i = 0; i < players; ++i) CHECK(n.m[i].started == 1);
    }
}
// Asked without waiting: her script is asked at once, and what is borrowed is shown only when it says no.
static void AStartWithoutWaitingAsksHerScriptToo() {
    for (bool quick : {false, true}) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = b.position[0] = 500;
        b.quick = quick;
        n.Run(100);
        n.AskNow(0, kBow);
        n.Run(1500);
        CHECK(b.started == 1 && b.direct == !quick && b.asks == 1 && b.gate.watching() == 1);
        n.Run(10000);
        CHECK(b.started == 1 && b.asks == 1 && !b.gate.follows());  // never again once a copy has begun
    }
}
// She is drawn while her copy of an event she walks through still runs: she acts at its end.
static void DrawnDuringAWalkableEvent() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.m[1].longs[kWalk.cine] = 9000;
    n.Ask(0, kWalk);
    CHECK(n.RunUntil(4000, [&] { return n.m[1].gate.loose() && n.m[1].started; }));
    CHECK(n.RunUntil(9000, [&] { return !n.m[0].gate.engaged(); }) && n.m[1].gate.loose());
    n.m[0].chance = 1;
    CHECK(n.Ask(1, kBow) && n.Ask(0, kBow));
    CHECK(n.RunUntil(9000, [&] { return n.m[1].gate.acting(); }));
    CHECK(n.m[1].startedAt >= n.m[1].shows[0].to && n.m[1].startedAt - n.m[1].shows[0].to <= 1100);
    n.Run(500);
    CHECK(n.m[0].gate.watching() == 2 && n.m[0].started == 2 && n.m[1].started == 2);
}
// The scene's file is not there yet: that is no answer. What cannot wait is shown after a while all the same.
static void LoadingIsNoAnswer() {
    for (bool waits : {true, false}) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = b.position[0] = 500;
        b.point = Machine::loads;
        n.Run(100);
        if (waits) CHECK(n.Ask(0, kBow)); else n.AskNow(0, kBow);
        n.Run(4000);
        const int asks = b.asks;
        CHECK(asks > 5 && !b.gate.Behind() && a.started == !waits && b.started == !waits);
        n.Run(1000);
        CHECK((b.asks > asks) == waits);
        b.point = Machine::same;
        n.Run(10000);
        CHECK(a.started == 1 && b.started == 1 && b.direct == !waits);
    }
}
static void TheDrawnOneIsLost() {
    for (int way = 0; way < 2; ++way) {
        Net n(3);
        for (auto& m : n.m) m.position[0] = 500;
        n.m[0].chance = 1;
        n.m[1].deaf = true;  // never hears that it was drawn
        for (int i = 0; i < 3; ++i) CHECK(n.Ask(i, kBow));
        CHECK(n.RunUntil(3000, [&] { return n.m[0].gate.follows() == 2 && n.m[2].gate.follows() == 2; }));
        n.m[1].deaf = false;
        if (way) n.m[1].linked = false;
        n.m[0].chance = 0;
        CHECK(n.RunUntil(8000, [&] { return n.m[0].gate.acting() && n.m[2].started; }));
        n.Run(500);
        CHECK(n.m[2].gate.watching() == 1 && n.m[0].started == 1 && n.m[2].started == 1 && n.m[1].started == 1);
    }
}
// `playing` of the drawn one may come before the start that names it, or from one who only watches.
static void PlayingBeforeTheStart() {
    for (bool watcher : {false, true}) {
        Net n(3);
        for (auto& m : n.m) { m.position[0] = 500; m.point = Machine::behind; }
        CHECK(n.Ask(2, kBow));
        n.Run(200);
        n.m[2].gate.Receive(watcher ? 1 : 2, {kBow.unit, kBow.cine, ScenePhase::playing, {500, 0, 0}, 0, 0, watcher ? 2u : 0u}, n.now);
        CHECK(n.m[2].gate.follows() == 2);
        n.m[2].gate.Receive(2, {kBow.unit, kBow.cine, ScenePhase::playing, {500, 0, 0}, 0, 0, 0}, n.now);
        n.m[2].gate.Receive(1, {kBow.unit, kBow.cine, ScenePhase::playing, {500, 0, 0}, 0, 0, 2}, n.now);
        n.Run(100);
        CHECK(n.m[2].gate.follows() == 2 && n.m[2].started == 1);
        n.m[2].gate.Receive(1, {kBow.unit, kBow.cine, ScenePhase::start, {500, 0, 0}, 0, 0, 2}, n.now);
        n.m[2].gate.Receive(1, {kBow.unit, kBow.cine, ScenePhase::start, {500, 0, 0}, 0, 0, 3}, n.now);  // a late draw of herself
        n.Run(500);
        CHECK(n.m[2].gate.follows() == 2 && n.m[2].started == 1 && !n.m[2].gate.acting());
    }
}

static void FriendAlreadyPlayedIt() {
    Net n(2);
    n.m[1].linked = false;
    n.Run(100);
    CHECK(!n.Ask(0, kBow));
    n.Run(8000);
    n.m[1].linked = true;
    CHECK(n.Ask(1, kBow));  // the first player was not connected when it happened, so nobody told this one
    n.Reload(1);
    n.m[1].dead = true;
    n.Run(100);
    n.AskNow(0, kWolves);
    n.Run(8000);
    n.m[1].dead = false;
    n.Run(100);
    n.AskNow(1, kWolves);
    CHECK(n.m[0].moved == 0);
    n.Run(200);
    n.m[0].gate.Reset();
    n.m[1].gate.PeerReloaded(1);
    n.Run(8000);
    CHECK(n.Ask(1, kWolves));  // the friend went back before it, so both play it again
}

static void TwoDifferentScenes() {
    Net n(2);
    n.m[0].position[0] = 0;
    n.m[1].position[0] = 2000;
    CHECK(n.Ask(0, kBow) && n.Ask(1, kWolves));
    n.Run(5000);
    CHECK(!n.m[0].started && !n.m[1].started);
    n.m[0].position[0] = 2010;
    n.Run(4500);
    CHECK(n.Acting() == 1 && n.m[0].running == kWolves && n.m[0].started == 1);
    n.Run(9000);
    CHECK(n.m[0].gate.holding() && !n.m[1].gate.holding());
    n.m[0].position[0] = n.m[1].position[0] = 5;
    n.Run(4500);
    CHECK(n.Acting() == 1 && n.m[1].started == 2 && n.m[0].started == 2);
}

static void SameSpotTwoScenes() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    CHECK(n.Ask(0, kBow) && n.Ask(1, kWolves));
    n.Run(4000);
    CHECK(n.m[0].gate.acting() && n.m[1].gate.watching() == 1);
    CHECK(n.m[1].started == 1 && n.m[1].running == n.m[0].running && n.m[0].started == 1);
    n.Run(20000);
    CHECK(n.m[0].started == 2 && n.m[1].started == 2 && !n.m[0].gate.holding() && !n.m[1].gate.holding());
}

static void ActorDies() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.Ask(0, kBow);
    n.Run(4000);
    CHECK(n.m[1].gate.watching() == 1);
    n.m[0].dead = true;
    n.Run(500);
    CHECK(n.m[1].deaths == 1 && !n.m[1].gate.watching() && !n.m[0].gate.acting());
    for (int i = 0; i < 2; ++i) { n.m[i].dead = false; n.m[i].runUntil = 0; n.m[i].gate.Reset(); n.m[1 - i].gate.PeerReloaded(uint64_t(i + 1)); }
    n.Run(200);
    CHECK(n.Ask(0, kBow));  // again together
}

static void ControlComesBack() {
    for (int way = 0; way < 5; ++way) {
        Net n(2);
        n.m[0].position[0] = n.m[1].position[0] = 500;
        n.Ask(0, kBow);
        n.Run(4000);
        CHECK(n.m[1].gate.watching() == 1);
        if (way == 0) n.m[0].linked = false;
        if (way == 1) { n.m[1].dead = true; }
        if (way == 2) n.m[1].gate.Reset();
        if (way == 3) n.m[1].gate.PeerReloaded(1);
        if (way == 4) n.m[0].gate.Reset();
        n.Run(7000);
        CHECK(!n.m[1].gate.watching());
    }
}

static void StartNeverFollowed() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.Ask(0, kBow);
    n.Ask(1, kBow);
    CHECK(n.RunUntil(3000, [&] { return n.m[1].gate.watching() == 1; }) && !n.m[1].started);
    n.m[0].linked = false;  // gone between start and play
    n.Run(3000);
    CHECK(!n.m[1].gate.watching() && n.m[1].started == 1 && !n.m[1].gate.holding());
}

static void AbandonedStartBecomesARequest() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.Ask(0, kBow);
    n.Ask(1, kBow);
    CHECK(n.RunUntil(3000, [&] { return n.m[1].gate.watching() == 1; }) && !n.m[1].started);
    n.m[0].gate.Reset();  // the acting player's script is gone, the player is still there
    n.Run(15000);
    CHECK(n.m[1].started == 1 && !n.m[1].gate.holding() && !n.m[0].gate.holding());
}

static void WatchersCopyRunsLonger() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.m[0].sceneMs = 3000;
    n.m[1].sceneMs = 9000;
    n.Ask(0, kBow);
    n.Run(10000);
    CHECK(!n.m[0].gate.acting() && n.m[1].runUntil > n.now && n.m[1].gate.watching() == 1);
    n.Run(6000);
    CHECK(!n.m[1].gate.watching());
}

// The acting player's game loads for eight seconds in the middle of the scene.
static void SilenceDuringAScene() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.m[0].sceneMs = n.m[1].sceneMs = 20000;
    n.Ask(0, kBow);
    n.Run(5000);
    n.m[1].deaf = true;
    n.Run(8000);
    CHECK(n.m[1].gate.watching() == 1 && !n.m[1].letGo);
    n.Run(16000);  // the end is never heard
    CHECK(!n.m[1].gate.watching() && n.m[1].started == 1 && n.m[1].letGo == 1);
}

static void SceneThatNeverRuns() {
    Net n(2);
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.m[0].sceneMs = n.m[1].sceneMs = 0;
    n.Ask(0, kBow);
    n.Run(25000);
    CHECK(!n.m[0].gate.acting() && !n.m[1].gate.watching());
}

static void FourPlayers() {
    Net n(4);
    n.m[0].chance = 2;
    n.m[2].position[0] = 500;
    CHECK(n.Ask(2, kBow));
    n.m[0].position[0] = n.m[1].position[0] = 490;
    n.Run(3000);
    CHECK(!n.m[2].started);  // the fourth can come and has to
    n.m[3].position[0] = 600;
    n.m[1].position[0] = 400;
    n.Run(4500);
    CHECK(!n.m[2].started);  // everyone close to the first, two of them not to each other
    n.m[1].position[0] = 500;
    n.Run(4000);
    int watching = 0;
    for (auto& a : n.m) { CHECK(a.started == 1); watching += a.gate.watching() == 3; }
    CHECK(watching == 3 && n.m[2].gate.acting());
}

static void PositionsLag() {
    Net n(2);
    n.sampleLag = 500;
    n.m[0].position[0] = n.m[1].position[0] = 500;
    n.Ask(0, kBow);
    n.Run(4500);
    CHECK(n.m[0].started == 1 && n.m[1].started == 1);
}

// The friend's side of an event that leaves the players free, from its start until it is over for both.
static void WalkableEventLeavesTheFriendFree() {
    for (int late = 0; late < 2; ++late) {
        Net n(2);
        n.m[1].reads = !late;
        n.m[0].position[0] = 500;
        n.m[1].position[0] = 600;
        CHECK(n.Ask(0, kWalk));
        CHECK(n.RunUntil(3000, [&] { return n.m[1].gate.follows() == 1; }));
        n.Run(100);
        CHECK( !n.m[1].moved && (n.m[1].gate.watching() != 0) == (late != 0));  // held until it is known
        n.Run(late ? 3400 : 1000);
        CHECK(n.m[0].started == 1 && n.m[1].started == 1 && !n.m[1].moved);
        CHECK(n.m[1].gate.loose() && !n.m[1].gate.watching() && n.m[0].gate.loose());
        n.Run(9000);
        CHECK(!n.m[1].gate.follows() && !n.m[0].gate.acting() && !n.m[1].gate.loose() && !n.m[1].moved && !n.m[1].deaths);
    }
}
static void OtherScenesTakeTheFriend() {
    Net n(2);
    n.m[1].reads = false;
    n.m[0].position[0] = 500;
    n.m[1].position[0] = 600;
    n.Ask(0, kBow);
    CHECK(n.RunUntil(3000, [&] { return n.m[1].gate.watching() == 1; }) && !n.m[1].moved);
    n.Run(3500);
    CHECK(n.m[1].gate.watching() == 1 && n.m[1].moved == 1);  // read at last
}
static void LockedActorKeepsTheFriendWatching() {
    Net n(2);
    n.m[0].sceneMs = n.m[1].sceneMs = 9000;
    n.m[0].position[0] = 500;
    n.m[1].position[0] = 600;
    n.Ask(0, kWalk);
    n.Run(4500);
    CHECK(n.m[1].gate.loose());
    n.m[0].locked = true;
    n.Run(200);
    CHECK(n.m[1].gate.watching() == 1 && !n.m[1].moved && !n.m[0].gate.loose());  // told at once
    n.m[0].locked = false;
    n.m[1].locked = true;  // the friend's own lock says nothing about the event
    n.Run(200);
    CHECK(n.m[1].gate.loose() && !n.m[1].gate.watching());
}
// Locked or not, the others may be far away.
static void LockedEventStillHoldsTheNextScene() {
    for (int unlocked = 0; unlocked < 2; ++unlocked) {
        Net n(2);
        n.m[0].position[0] = 500;
        n.m[1].position[0] = 600;
        n.Ask(0, kWalk);
        n.Run(4000);
        n.m[0].locked = true;
        n.Run(500);
        if (unlocked) { n.m[0].locked = false; n.Run(100); }
        n.m[1].position[0] = 3000;
        CHECK(n.Ask(0, kBow));
        n.Run(9000);
        CHECK(n.m[0].gate.holding() && n.m[0].started == 1);
    }
}
// The one who asks is no longer part of the event, which goes on for the other.
static void SceneWaitsForAFriendInAnEvent() {
    for (int noShow = 0; noShow < 2; ++noShow) {
        Net n(2);
        n.m[0].sceneMs = 40000;
        if (noShow) n.m[1].sceneMs = 0;
        n.m[0].position[0] = 500;
        n.m[1].position[0] = 600;
        n.Ask(0, kWalk);
        n.Run(20000);
        n.m[1].sceneMs = 5000;
        if (!noShow) { n.m[1].dead = true; n.Run(500); n.m[1].dead = false; n.m[1].runUntil = 0; n.m[1].gate.Reset(); n.m[0].gate.PeerReloaded(2); n.Run(500); }
        CHECK(!n.m[1].gate.follows() && n.Ask(1, kBow));
        n.Run(8000);
        CHECK(n.m[1].gate.holding() && n.m[1].started == 1 && n.m[0].started == 1);
        n.Run(20000);
        CHECK(n.m[1].started == 2 && n.m[0].started == 2 && n.m[0].running == kBow);
    }
}
static void SlowFollowerSeesTheNextScene() {
  for (int asksToo = 0; asksToo < 2; ++asksToo) for (uint32_t longer = 0; longer <= 4000; longer += 50) {
    Net n(3);
    n.m[2].sceneMs = 5000 + longer;
    for (int i = 0; i < 3; ++i) n.m[i].position[0] = 500.f + 50.f * float(i);
    n.Ask(0, kWalk);
    n.Run(4000);
    CHECK(n.m[2].gate.loose() && n.Ask(1, kBow) && (!asksToo || n.Ask(2, kBow)));
    n.m[0].sceneMs = n.m[1].sceneMs = 9000;
    n.Run(12000);
    int acting = 0;
    for (auto& a : n.m) if (a.id) { CHECK(a.started == 2 && a.running == kBow); acting += a.gate.acting(); }
    CHECK(acting == 1);
  }
}
static void EventRightAfterASceneFreesTheFriend() {
    Net n(2);
    n.m[0].position[0] = 500;
    n.m[1].position[0] = 600;
    n.Ask(0, kBow);
    n.Run(4000);
    CHECK(n.m[1].gate.watching() == 1);
    n.m[0].sceneMs = n.m[1].sceneMs = 9000;
    CHECK(!n.Ask(0, kWalk) && !n.Ask(1, kWalk));
    n.Run(2000);
    CHECK(n.m[0].gate.loose() && n.m[1].gate.loose() && !n.m[1].gate.watching() && n.m[1].gate.follows() == 1);
    n.Run(12000);
    CHECK(!n.m[1].gate.follows() && !n.m[0].gate.acting());
}
static void StaysFreeWhileTheEventEnds() {
    Net n(2);
    n.m[0].sceneMs = 6000;
    n.m[0].position[0] = 500;
    n.m[1].position[0] = 600;
    n.Ask(0, kWalk);
    n.Run(4000);
    CHECK(!n.Ask(0, kWalk) && n.m[1].gate.loose());  // its script asks for the running event again
    n.m[0].reads = n.m[1].reads = false;  // the game forgets the actors at the end
    for (int i = 0; i < 200; ++i) { n.Run(50); CHECK(!n.m[1].gate.watching()); }
    CHECK(!n.m[1].gate.follows());
}
static void RunningEventIsNotHeldForALateFriend() {
    Net n(3);
    n.m[2].linked = false;
    n.m[0].sceneMs = 9000;
    n.m[1].position[0] = n.m[0].position[0];
    n.Ask(0, kWalk);
    n.Run(4000);
    n.m[2].linked = true;
    n.m[2].deaf = true;
    n.Run(200);
    CHECK(n.m[0].gate.loose() && !n.Ask(0, kWalk) && !n.m[0].gate.holding());
}
static void ActorLeavesWhileTheFreeFriendHolds() {
    Net n(2);
    n.m[0].sceneMs = n.m[1].sceneMs = 15000;
    n.m[1].position[0] = 100;
    n.Ask(0, kWalk);
    n.Run(4000);
    CHECK(n.Ask(1, kBow));
    n.m[0].linked = false;
    n.Run(500);
    CHECK(n.m[1].gate.acting() && !n.m[1].gate.follows() && n.m[1].running == kBow);
}
// The acting player is dragged into a cutscene during an event.
static void FreeFriendIsShownTheSceneTheActorGetsInto() {
    for (int seen = 0; seen < 2; ++seen) {
        Net n(2);
        if (seen) { n.m[0].linked = false; n.Run(100); n.Ask(1, kBow); n.Run(8000); n.m[0].linked = true; }
        const int before = n.m[1].started;
        n.m[0].sceneMs = 20000;
        n.m[1].position[0] = 100;
        n.Ask(0, kWalk);
        n.Run(4000);
        CHECK(n.m[1].gate.loose() && n.m[1].started == before + 1);
        n.m[0].busy = true;
        n.m[0].position[0] = 3000;
        const bool held = n.Ask(0, kBow);
        n.m[0].busy = false;
        CHECK(!held);
        n.Run(1000);
        CHECK(n.m[1].started == before + 2 - seen && (n.m[1].position[0] == 3000) == !seen);
        CHECK((n.m[1].gate.watching() == 1) == !seen);
        n.Run(30000);
        CHECK(!n.m[1].gate.follows());
    }
}
static void AnswerToAnotherLeavesTheWatcher() {
    Net n(3);
    n.m[1].linked = n.m[2].linked = false;
    n.Run(100);
    CHECK(!n.Ask(0, kWolves));
    n.Run(9000);
    n.m[1].linked = true;
    n.m[0].sceneMs = 20000;
    n.m[1].position[0] = 100;
    n.Run(100);
    n.Ask(0, kBow);
    n.Run(5000);
    n.m[2].linked = true;
    n.Run(100);
    CHECK(n.m[1].gate.watching() == 1 && n.Ask(2, kWolves));
    for (int i = 0; i < 300; ++i) { n.Run(50); CHECK(n.m[1].gate.watching() == 1 && n.m[1].gate.scene() == kBow); }
}
// The next scene of a chain never comes up here.
static void ChainThatIsNotShownGivesTheControlsBack() {
    Net n(2);
    n.m[1].position[0] = 100;
    n.m[1].reads = false;
    n.Ask(0, kBow);
    n.Run(5000);
    n.m[0].sceneMs = 60000;
    n.m[1].sceneMs = 0;
    CHECK(n.m[1].gate.watching() == 1 && !n.Ask(0, kWolves));
    n.Run(20000);
    CHECK(!n.m[1].gate.follows() && n.m[0].gate.acting());
}
// A request that nobody stands behind any more, as after a gap in the connection.
static void OldRequestDoesNotNameTheActor() {
    Net n(2);
    n.Run(100);
    n.m[1].position[0] = 100;
    n.m[0].gate.Receive(2, {kBow.unit, kBow.cine, ScenePhase::request, {0, 0, 0}, 0, 0, 0}, n.now);
    CHECK(n.Ask(0, kBow));
    n.Run(12000);
    CHECK(n.m[0].started == 1 && n.m[1].started == 1);
}
static void LockedFromTheStart() {
    Net n(2);
    n.m[0].locked = true;
    n.m[0].position[0] = 500;
    n.m[1].position[0] = 600;
    n.Ask(0, kWalk);
    n.Run(2000);
    CHECK(n.m[1].gate.watching() == 1 && n.m[1].moved == 1);
}
// Whoever asks during such an event waits for its end, then gathers the others as always.
static void SceneAskedForDuringAWalkableEvent() {
    for (int asker = 0; asker < 2; ++asker) {
        Net n(2);
        n.m[0].position[0] = 500;
        n.m[1].position[0] = 600;
        n.m[0].sceneMs = n.m[1].sceneMs = 15000;
        n.Ask(0, kWalk);
        n.Run(4000);
        CHECK(n.m[1].gate.loose() && n.Ask(asker, kBow));
        uint64_t from = 0;
        n.Run(10000);
        CHECK(n.m[0].started == 1 && n.m[1].started == 1 && n.m[1 - asker].gate.Invited(&from) && from == uint64_t(asker + 1));
        n.m[1 - asker].position[0] = 3000;
        n.Run(9000);
        CHECK(n.m[asker].gate.holding() && n.m[asker].started == 1);  // the event is over, the other is far away
        n.m[1 - asker].position[0] = n.m[asker].position[0] + 50;
        n.Run(4500);
        CHECK(n.m[0].started == 2 && n.m[1].started == 2 && n.Acting() == 1);
    }
}
static void DeathDuringAWalkableEvent() {
    for (int who = 0; who < 2; ++who) {
        Net n(2);
        n.m[0].position[0] = 500;
        n.m[1].position[0] = 600;
        n.Ask(0, kWalk);
        n.Run(4000);
        n.m[who].dead = true;
        n.Run(500);
        CHECK(n.m[1 - who].dead == (who == 0));
    }
}
// The friend's copy never begins, and the acting player's scene is a long one.
static void GivenUpStartGivesTheControlsBack() {
    Net n(2);
    n.m[0].sceneMs = 60000;
    n.m[1].sceneMs = 0;
    n.m[0].position[0] = 500;
    n.m[1].position[0] = 600;
    n.Ask(0, kBow);
    n.Run(5000);
    CHECK(n.m[1].gate.watching() == 1);
    n.Run(12000);
    CHECK(!n.m[1].gate.follows() && n.m[0].gate.acting());
    n.Run(3000);
    CHECK(!n.m[1].gate.follows() && n.m[1].started == 1);  // the news of the running scene does not take it again
}

// The friend goes from scene to scene; this copy begins `load` ms after it was told to, and nothing tells her what comes.
static void EverySceneOfARow() {
    for (uint32_t load = 0; load <= 4000; load += 250) for (uint32_t gap = 0; gap <= 1900; gap += 100) for (uint32_t middle : {1500u, 7000u}) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = 500; b.position[0] = 600;
        a.longs[2] = b.longs[2] = 5000;
        a.longs[3] = b.longs[3] = middle;
        a.longs[4] = b.longs[4] = 6000;
        b.loadMs = load;
        CHECK(n.Ask(0, {49, 2}));
        for (uint32_t cine = 3; cine <= 4; ++cine) {
            for (int i = 0; i < 400 && !(a.showCount == int(cine) - 2 && a.shows[a.showCount - 1].to); ++i) n.Run(50);
            n.Run(gap);
            CHECK(!n.Ask(0, {49, cine}));
        }
        n.Run(20000 + 3 * load);
        CHECK(a.showCount == 3 && b.Showed({2, 3, 4}) && b.direct == 2);
        // The friend is told of the end after a second; a gap longer than that may let her go.
        if (gap <= 900) CHECK(b.letGo == 1 && b.moved == 1);
        CHECK(!b.gate.follows() && !a.gate.acting());
        if (failures) { printf("load %u gap %u middle %u: %d shown, let go %d, moved %d\n", load, gap, middle, b.showCount, b.letGo, b.moved); return; }
    }
}
// Her own script asks for the next one: a little before the friend's word, after it, or when the mod is about to show it.
static void OwnScriptGoesOnInARow() {
    for (int first = 0; first < 2; ++first) for (int32_t later = -400; later <= 1200; later += 50) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = b.position[0] = 500;
        b.loadMs = 300;
        b.longs[2] = 5400;
        n.Ask(0, kBow);
        if (first) n.Ask(1, kBow);
        for (int i = 0; i < 400 && !(a.showCount && a.shows[0].to); ++i) n.Run(50);
        if (later < 0) { n.Run(400); n.Ask(1, {49, 3}); n.Run(uint32_t(-later)); n.Ask(0, {49, 3}); }
        else { n.Ask(0, {49, 3}); n.Run(uint32_t(later)); n.Ask(1, {49, 3}); }
        n.Run(20000);
        int thirds = 0;
        for (int i = 0; i < b.showCount; ++i) thirds += b.shows[i].key.cine == 3;
        CHECK(thirds == 1 || (later > 500 && thirds == 2));  // so late, her script needs a play of its own
        CHECK(b.letGo == 1 && !b.gate.follows() && !b.gate.acting());
        if (first && later >= 0 && later < 600) CHECK(b.direct == 0);
        if (failures) { printf("first %d later %d: %d times, let go %d, direct %d\n", first, later, thirds, b.letGo, b.direct); return; }
    }
}
// Her own script played the scene before and asks for the next once its own copy is over, later than the friend.
static void OwnScriptAsksAtTheEndOfItsCopy() {
    for (uint32_t later = 50; later <= 400; later += 50) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = b.position[0] = 500;
        b.longs[2] = 6000;
        n.Ask(0, kBow); n.Ask(1, kBow);
        for (int i = 0; i < 400 && !(a.showCount && a.shows[0].to); ++i) n.Run(50);
        n.Ask(0, {49, 3});
        for (int i = 0; i < 400 && !b.shows[0].to; ++i) n.Run(50);
        n.Run(later);
        CHECK(!n.Ask(1, {49, 3}));
        n.Run(20000);
        CHECK(b.Showed({2, 3}) && b.direct == 0 && b.letGo == 1 && !b.gate.follows());
        if (failures) { printf("later %u: %d shown, direct %d\n", later, b.showCount, b.direct); return; }
    }
}
// Her own script is faster and already in the next scene but one.
static void OwnScriptAheadInARow() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    a.position[0] = b.position[0] = 500;
    b.longs[2] = b.longs[3] = 3000;
    n.Ask(0, kBow); n.Ask(1, kBow);
    n.Run(4000);
    for (int i = 0; i < 100 && !b.shows[0].to; ++i) n.Run(50);
    n.Ask(1, {49, 3});
    for (int i = 0; i < 100 && !a.shows[0].to; ++i) n.Run(50);
    n.Ask(0, {49, 3});
    n.Run(1800);
    n.Ask(1, {49, 4});
    n.Run(20000);
    CHECK(b.Showed({2, 3, 4}) && b.direct == 0 && !b.gate.follows());
}
static void NextOfTheRowIsNotForHer() {
    for (int way = 0; way < 2; ++way) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        if (way == 0) { a.linked = false; n.Run(100); n.Ask(1, {49, 3}); n.Run(8000); a.linked = true; }
        const int before = b.started;
        a.position[0] = b.position[0] = 500;
        a.longs[3] = 30000;
        b.loadMs = 500;
        n.Ask(0, kBow);
        for (int i = 0; i < 400 && !(a.showCount && a.shows[0].to); ++i) n.Run(50);
        if (way == 1) { b.longs[2] = 5000; b.sceneMs = 0; }
        n.Ask(0, {49, 3});
        n.Run(2500);
        CHECK(way == 0 ? !b.gate.follows() && b.started == before + 1 : b.gate.watching() == 1);
        n.Run(16000);
        CHECK(!b.gate.follows() && a.gate.acting());
    }
}
// Her copy leads into a struggle, and the friend's script goes on from there: the next is shown after the struggle.
static void RowGoesOnInAStruggle() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    a.position[0] = b.position[0] = 500;
    a.longs[3] = 9000;
    n.Ask(0, kBow);
    for (int i = 0; i < 400 && !(a.showCount && a.shows[0].to); ++i) n.Run(50);
    a.busy = b.busy = true;
    n.Run(300);
    n.Ask(0, {49, 3});
    a.busy = false;
    n.Run(3000);
    CHECK(b.showCount == 1 && b.gate.watching() == 1);
    b.busy = false;
    n.Run(20000);
    CHECK(b.Showed({2, 3}) && b.letGo == 1 && b.moved == 1 && !b.gate.follows());
}
// Her struggle never ends: what is next comes all the same, and she is not kept without controls.
static void StruggleDoesNotHoldTheRowForEver() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    a.position[0] = b.position[0] = 500;
    n.Ask(0, kBow);
    for (int i = 0; i < 400 && !(a.showCount && a.shows[0].to); ++i) n.Run(50);
    b.busy = true;
    n.Run(300);
    n.Ask(0, {49, 3});
    n.Run(30000);
    CHECK(b.Showed({2, 3}) && !b.gate.follows());
}
// The friend answers a third player, and her copy is over while the friend still gathers for the next one.
static void AnswerAtTheEndOfHerCopy() {
    Net n(3);
    Machine &a = n.m[0], &b = n.m[1], &c = n.m[2];
    b.linked = c.linked = false;
    n.Run(100);
    CHECK(!n.Ask(0, kWolves) && !n.Ask(2, {49, 3}));
    n.Run(9000);
    b.linked = true;
    n.Run(100);
    a.position[0] = b.position[0] = 500;
    b.longs[2] = 9600;
    n.Ask(0, kBow);
    n.Run(11000);
    c.linked = true; c.position[0] = 5000;
    n.Run(100);
    CHECK(b.showCount == 1 && !b.shows[0].to && n.Ask(2, kWolves) && n.Ask(0, {49, 3}));
    n.Run(20000);
    CHECK(b.showCount >= 2 && b.shows[1].key.cine == 3);
}
// An event she walks through is in the row: she is taken to the cutscene behind it at once.
static void EventInARowGivesWay() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    a.position[0] = b.position[0] = 500;
    b.longs[2] = 9000;
    a.longs[kWalk.cine] = 2000; b.longs[kWalk.cine] = 30000;
    a.longs[5] = 12000;
    n.Ask(0, kBow);
    for (int i = 0; i < 400 && !(a.showCount && a.shows[0].to); ++i) n.Run(50);
    CHECK(!n.Ask(0, kWalk));
    n.Run(2100);
    a.position[0] = 900;
    a.busy = true; const bool held = n.Ask(0, kWolves); a.busy = false;
    CHECK(!held && b.showCount == 1);
    n.Run(4000);
    CHECK(b.running == kWolves && b.position[0] == 900 && b.gate.watching() == 1);
    n.Run(20000);
    CHECK(!b.gate.follows());
}
// More scenes than are kept, all while her copy of the first runs: the last is joined later.
static void RowIsFull() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    a.position[0] = b.position[0] = 500;
    a.sceneMs = b.sceneMs = 2000;
    b.longs[2] = 25000;
    a.longs[9] = 60000; b.longs[9] = 60000;
    n.Ask(0, kBow);
    for (uint32_t cine : {3u, 4u, 6u, 7u, 9u}) {
        for (int i = 0; i < 400 && !(a.showCount && a.shows[a.showCount - 1].to); ++i) n.Run(50);
        CHECK(!n.Ask(0, {49, cine}));
    }
    CHECK(b.showCount == 1 && kRowMax == 4);
    n.Run(100000);
    CHECK(b.Showed({2, 3, 4, 6, 7, 9}) && !b.gate.follows());
}
// The friend answers a third player while it gathers for the next scene of the row.
static void AnswerToAnotherLeavesTheRow() {
    for (int missed = 0; missed < 2; ++missed) {  // missed: she struggles meanwhile, so nothing is in the row
        Net n(3);
        Machine &a = n.m[0], &b = n.m[1], &c = n.m[2];
        b.linked = c.linked = false;
        n.Run(100);
        CHECK(!n.Ask(0, kWolves) && !n.Ask(2, {49, 3}));
        n.Run(9000);
        b.linked = true;
        n.Run(100);
        a.position[0] = b.position[0] = 500;
        b.longs[2] = 14000;
        a.longs[3] = 12000;
        if (missed) b.busy = true;
        else n.Ask(0, kBow);
        n.Run(10000);
        c.linked = true; c.position[0] = 5000;  // has seen that one
        n.Run(200);
        CHECK(n.Ask(2, kWolves) && n.Ask(0, {49, 3}));  // the request arrives after the start
        n.Run(6000);
        b.busy = false;
        n.Run(30000);
        bool third = false;
        for (int i = 0; i < b.showCount; ++i) third |= b.shows[i].key == SceneKey{49, 3};
        CHECK(third && !b.gate.follows());
    }
}
static void RowIsBrokenOff() {
    for (int way = 0; way < 4; ++way) for (int at = 0; at < 2; ++at) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = b.position[0] = 500;
        b.longs[2] = 12000;
        b.longs[3] = 9000; a.longs[3] = 30000;
        n.Ask(0, kBow);
        for (int i = 0; i < 400 && !(a.showCount && a.shows[0].to); ++i) n.Run(50);
        n.Ask(0, {49, 3});
        n.Run(at ? 9000 : 1000);  // its next one runs here, or still waits
        CHECK(b.showCount == 1 + at && b.gate.watching() == 1);
        if (way == 0) a.dead = true;
        if (way == 1) a.linked = false;
        if (way == 2) { a.gate.Reset(); b.gate.PeerReloaded(1); a.runUntil = n.now; }
        if (way == 3) a.playing = false;
        n.Run(way == 3 ? 40000 : 15000);
        CHECK(!b.gate.follows() && b.deaths == (way == 0));
        CHECK(b.showCount == (way == 3 ? 2 : 1 + at));
    }
}
// The friend goes on to one it has to gather for, while the last is still shown here.
static void GatheringWaitsInTheRow() {
    for (int calledOff = 0; calledOff < 2; ++calledOff) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = b.position[0] = 500;
        b.longs[2] = 14000;
        n.Ask(0, kBow);
        n.Run(10000);
        CHECK(!a.gate.acting() && b.gate.watching() == 1);
        n.Run(1000);
        a.position[0] = 580;
        CHECK(n.Ask(0, {49, 3}));
        n.Run(calledOff ? 1500 : 4000);
        if (calledOff) { a.gate.Reset(); a.position[0] = 5000; }
        const int moved = b.moved;
        n.Run(4000);
        CHECK(b.gate.watching() == 1);  // to the end of her copy
        n.Run(2000);
        if (calledOff) CHECK(!b.gate.follows() && b.moved == moved);  // and no longer
        n.Run(19000);
        CHECK(b.showCount == 2 - calledOff && b.shows[0].to - b.shows[0].from >= 13950 && !b.gate.follows() && !a.gate.holding());
        if (!calledOff) CHECK(b.position[0] == 580 && b.shows[1].key.cine == 3);
    }
}
// The acting player gets into a scene without waiting, and this friend follows nobody.
static void SceneWithoutWaitingIsShown() {
    for (int way = 0; way < 4; ++way) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = 4000;
        a.longs[2] = 9000;
        if (way == 1) b.busy = true;
        if (way == 2) b.area = 1;
        if (way == 3) { a.linked = false; n.Ask(1, kWolves); n.Run(100); a.linked = true; }
        a.busy = true;
        n.Run(50);
        CHECK(!n.Ask(0, kBow));
        a.busy = false;
        n.Run(4000);
        if (way == 1) { CHECK(!b.started && !b.moved); b.busy = false; }
        n.Run(5000);
        CHECK(way == 2 ? !b.started && !b.moved : b.running == kBow && b.moved == 1 && b.position[0] == 4000 && b.gate.watching() == 1);
        CHECK(a.showCount == 1);
        n.Run(15000);
        CHECK(!b.gate.follows() && !b.gate.acting());
        b.area = 0;
        n.Run(5000);
        CHECK(b.started == (way == 2 ? 0 : way == 3 ? 2 : 1));
    }
}
// The script asks for the scene and takes Lara away in the same moment, for a move that only the scene ends.
static void HeldSceneOfAScriptedMoveBegins() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    b.position[0] = 3000;
    n.Run(100);
    CHECK(n.Ask(0, kBow));
    n.Run(1000);
    CHECK(!a.started);
    a.locked = a.busy = true;
    n.Run(1000);
    CHECK(!a.started);  // still at the place, where the friend can come
    a.position[0] = 400;
    n.Run(1000);
    CHECK(a.running == kBow && a.started == 1);
    a.locked = a.busy = false;
    n.Run(3000);
    CHECK(b.running == kBow && b.moved == 1 && b.gate.watching() == 1);
    n.Run(20000);
    CHECK(a.started == 1 && b.started == 1 && !a.gate.acting() && !b.gate.follows() && !a.gate.holding());
}
// She hangs from a rope or is in a scene of her own level until the friend's scenes are long over.
static void ScenesMissedAreOwed() {
    for (int way = 0; way < 6; ++way) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = 4000;
        a.longs[2] = b.longs[2] = 3000;
        a.longs[3] = b.longs[3] = 3000;
        b.longs[5] = 20000;
        if (way == 1) { a.linked = false; n.Ask(1, kWolves); n.Run(200); a.linked = true; } else b.busy = true;
        a.busy = true;
        n.Run(100);
        CHECK(!n.Ask(0, kBow));
        a.busy = false;
        for (int i = 0; i < 400 && !(a.showCount && a.shows[0].to); ++i) n.Run(50);
        n.Ask(0, {49, 3});
        n.Run(9000);
        CHECK(a.showCount == 2 && !a.gate.acting() && !b.gate.follows() && b.showCount == (way == 1));
        if (way == 2) a.linked = false;
        if (way == 3) { a.gate.Reset(); b.gate.PeerReloaded(1); }
        if (way == 4) { b.dead = true; n.Run(100); b.gate.Reset(); b.dead = false; }
        if (way == 5) CHECK(!n.Ask(1, kBow));  // the move led her own script to it
        n.Run(way == 1 ? 14000 : 6000);
        b.busy = false;
        n.Run(30000);
        const int first = way == 1;
        CHECK(b.showCount == first + (way >= 2 && way <= 4 ? 0 : 2));
        if (way < 2) CHECK(b.shows[first].key == kBow && b.moved == 1);
        if (way < 2 || way == 5) CHECK(b.shows[first + 1].key == SceneKey({49, 3}));
        CHECK(!b.gate.follows() && !b.gate.acting());
    }
}
// Some levels begin with a scene, and their script asks for it before play has begun.
static void SceneOfAnArrivalIsShown() {
    Net n(2);
    Machine &a = n.m[0], &b = n.m[1];
    a.position[0] = 4000;
    a.longs[2] = 9000;
    a.playing = false;
    n.Run(500);
    CHECK(!n.Ask(0, kBow, true));
    n.Run(300);
    CHECK(!b.gate.follows());
    a.playing = true;
    n.Run(3000);
    CHECK(b.running == kBow && b.gate.watching() == 1);
    n.Run(20000);
    CHECK(!b.gate.follows() && !a.gate.acting() && b.started == 1);
}
static void RopesAreMatched() {
    const auto rope = [](float x, float end) { return RopeEntry{{x, 0, 0}, {x, 0, end}, 2, 100, 1}; };
    RopesEvent a{74, 4, 3, 1, {rope(0, -170), rope(100, -170), rope(130, -170)}}, b{74, 4, 3, 9, {rope(131, -170), rope(0, -170), rope(101, -170)}};
    uint8_t at[3];
    MatchRopes(a.ropes, 3, b.ropes, 3, at);
    CHECK(at[0] == 1 && at[1] == 2 && at[2] == 0 && SameList(a, b));
    b.ropes[1].to[0] = 120;  // what hangs on it swings
    b.ropes[1].to[2] = -120;
    CHECK(SameList(a, b));
    b.ropes[1].to[0] = 400;  // another one of the same post
    CHECK(!SameList(a, b));
    b.ropes[1].to[0] = 120;
    RopesEvent own = a, theirs = a;  // three of one post, as long as each other
    own.count = 1;
    theirs.count = 2;
    for (RopeEntry* r : {&own.ropes[0], &theirs.ropes[0], &theirs.ropes[1]}) for (int k = 0; k < 3; ++k) r->from[k] = r->to[k] = 0;
    own.ropes[0].to[0] = theirs.ropes[1].to[0] = 200;
    theirs.ropes[0].to[1] = 200;
    uint8_t which[kRopeMax];
    MatchRopes(own.ropes, own.count, theirs.ropes, theirs.count, which);
    CHECK(which[0] == 1);
    b.ropes[1].from[0] = 400;
    CHECK(!SameList(a, b));
    MatchRopes(a.ropes, 3, b.ropes, 3, at);
    CHECK(at[0] == kNoRope && at[1] == 2);
    a.count = 2;
    CHECK(!SameList(a, b));
    {   // the first one does not take the partner of the second
        const RopeEntry swung[]{rope(39, -170), rope(0, -170)}, there[]{rope(0, -170), rope(80, -170)};
        MatchRopes(swung, 2, there, 2, at);
        CHECK(at[0] == 1 && at[1] == 0);
    }
    MatchRopes(a.ropes, 1, b.ropes, 0, at);
    CHECK(at[0] == kNoRope);
}
// The same scene asked for in the first moments of play: she may hang in the air there, so she cannot wait for the friend.
static void OpeningSceneDoesNotWait() {
    for (uint32_t late : {0u, 300u, 700u}) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = 4000;
        a.playing = false;
        n.Run(500);
        a.playing = true;
        n.Run(late);
        CHECK(n.Ask(0, kBow) == (late > 500));
        n.Run(20000);
        CHECK(a.started == (late > 500 ? 0 : 1) && b.started == a.started);
    }
}
// A tutorial or a menu stopped her world: the scene waits for her, however long, also when the friend's is over by then.
static void StoppedWorldWaitsWithTheScene() {
    for (int pausedMs : {3000, 25000}) for (bool loads : {false, true}) {
        Net n(2);
        Machine &a = n.m[0], &b = n.m[1];
        a.position[0] = 4000;
        a.longs[2] = 9000;
        b.loadMs = loads ? 1000 : 0;
        b.paused = true;
        a.busy = true;
        n.Run(50);
        CHECK(!n.Ask(0, kBow));
        a.busy = false;
        n.Run(uint32_t(pausedMs));
        CHECK(b.gate.follows() == 1 && !b.started && !b.moved);
        b.paused = false;
        n.Run(3000);
        CHECK(b.started == 1 && b.moved == 1 && b.running == kBow);
        n.Run(30000);
        CHECK(!b.gate.follows() && b.started == 1);
    }
}
static void TwoActWithoutWaitingAndOneWatches() {
    for (int one = 0; one < 3; ++one) for (uint32_t apart = 0; apart <= 600; apart += 50) {
        const int two = (one + 1) % 3, third = (one + 2) % 3;
        Net n(3);
        n.m[one].longs[2] = 5000; n.m[two].longs[5] = 14000;
        n.m[one].busy = n.m[two].busy = true;
        n.Run(50);
        CHECK(!n.Ask(one, kBow));
        n.Run(apart);
        CHECK(!n.Ask(two, kWolves));
        n.m[one].busy = n.m[two].busy = false;
        n.Run(40000);
        const Machine& c = n.m[third];
        bool bow = false, wolves = false;
        for (int i = 0; i < c.showCount; ++i) { bow |= c.shows[i].key == kBow; wolves |= c.shows[i].key == kWolves; }
        CHECK(wolves && c.showCount <= 2);
        int twice = 0;
        for (auto& m : n.m) for (int i = 0; i < m.showCount; ++i) for (int k = 0; k < i; ++k) twice += m.shows[i].key == m.shows[k].key;
        CHECK(!twice);
        for (auto& m : n.m) CHECK(!m.gate.follows() && !m.gate.acting());
        if (failures) { printf("one %d apart %u: bow %d wolves %d\n", one, apart, bow, wolves); return; }
    }
}
// The scene that nobody waited for comes while another one gathers.
static void SceneWithoutWaitingMeetsAGathering() {
    for (int gathers = 0; gathers < 2; ++gathers) {
        Net n(2);
        n.m[0].position[0] = n.m[1].position[0] = 500;
        n.m[1 - gathers].longs[5] = 12000;
        CHECK(n.Ask(gathers, kBow));
        n.Run(50);
        n.m[1 - gathers].busy = true;
        CHECK(!n.Ask(1 - gathers, kWolves));
        n.m[1 - gathers].busy = false;
        n.Run(60000);
        bool wolves = false;
        for (int i = 0; i < n.m[gathers].showCount; ++i) wolves |= n.m[gathers].shows[i].key == kWolves;
        CHECK(wolves && !n.m[gathers].gate.holding() && !n.m[gathers].gate.follows());
    }
}

static uint32_t Random() { static uint32_t s = 12345; s = s * 1664525u + 1013904223u; return s >> 8; }
static void NothingStaysHeldAlone() {
    for (int round = 0; round < 300; ++round) {
        Net n(3);
        for (int step = 0; step < 40; ++step) {
            const int i = int(Random() % 3);
            Machine& a = n.m[i];
            switch (Random() % 10) {
            case 0: case 1: if (!a.dead && a.playing) n.Ask(i, {49, Random() % 3}); break;
            case 2: a.position[0] = float(Random() % 3) * 20.f; break;
            case 3: a.position[0] = 5000; break;
            case 4: a.dead = !a.dead; if (!a.dead) { a.gate.Reset(); for (int j = 0; j < 3; ++j) if (j != i) n.m[j].gate.PeerReloaded(a.id); } break;
            case 5: a.linked = !a.linked; break;
            case 6: a.playing = !a.playing; if (a.playing) a.gate.Reset(); break;
            case 7: a.busy = !a.busy; break;
            case 8: a.locked = !a.locked; break;
            case 9: a.reads = !a.reads; break;
            }
            n.Run(Random() % 1500);
        }
        n.m[1].linked = n.m[2].linked = false;
        n.m[0].dead = n.m[0].busy = false;
        n.m[0].playing = true;
        n.Run(20000);
        CHECK(!n.m[0].gate.holding() && !n.m[0].gate.follows() && !n.m[0].gate.acting());
        if (failures) return;
    }
}

// Whatever happened before: once everyone is alive and linked and comes to where a scene waits, it starts.
static void NothingStaysHeldTogether(int rounds = 1000) {
    for (int round = 0; round < rounds; ++round) {
        const int players = 2 + int(Random() % 3);
        Net n(players);
        for (int step = 0; step < 25; ++step) {
            const int i = int(Random() % uint32_t(players));
            Machine& a = n.m[i];
            switch (Random() % 8) {
            case 0: case 1: case 2: if (!a.dead) n.Ask(i, {49, Random() % 3}); break;
            case 3: a.position[0] = float(Random() % 3) * 100.f; break;
            case 4: a.position[0] = 5000; break;
            case 5: a.dead = !a.dead; if (!a.dead) { a.gate.Reset(); for (int j = 0; j < players; ++j) if (j != i) n.m[j].gate.PeerReloaded(a.id); } break;
            case 6: a.linked = !a.linked; break;
            case 7: a.locked = !a.locked; break;
            }
            n.Run(Random() % 1500);
        }
        n.Run(500);  // a death still on its way would kill the watchers after they are back
        for (int i = 0; i < players; ++i) { n.m[i].dead = n.m[i].locked = false; n.m[i].linked = true; }
        n.Run(15000);
        bool held = true;
        for (int visit = 0; visit < 16 && held; ++visit) {
            held = false;
            for (int i = 0; i < players; ++i) {
                if (!n.m[i].gate.holding()) continue;
                held = true;
                float spot[3];
                memcpy(spot, n.m[i].gate.spot(), sizeof spot);
                for (int j = 0; j < players; ++j) memcpy(n.m[j].position, spot, sizeof spot);
                n.Run(12000);
            }
        }
        CHECK(!held);
        if (held) return;
    }
}

static void WhoHasSeenItAloneIsLeftOut() {
    Net n(3);
    n.m[0].linked = n.m[1].linked = false;
    n.Run(100);
    CHECK(!n.Ask(2, kBow));
    n.Run(9000);
    n.m[0].linked = n.m[1].linked = true;
    n.m[0].position[0] = 500;
    CHECK(n.Ask(0, kBow));
    n.m[1].position[0] = 510;
    n.Run(4500);
    CHECK(n.m[0].gate.acting() && n.m[1].gate.watching() == 1);
    CHECK(!n.m[2].gate.watching() && !n.m[2].moved && n.m[2].started == 1);
}

static void Wall() {
    const float spot[3] = {100, 0, 0}, east[2] = {1, 0};
    float to[2]{};
    auto at = [&](SceneWall& w, float x, float y, float z = 0, SceneKey key = kBow) { const float p[3] = {x, y, z}; return w.Step(key, spot, east, p, to); };
    {   // she stops where she was, also when she walks into it at an angle
        SceneWall w;
        CHECK(!at(w, 100, 0) && !at(w, 97, 4));
        for (int i = 0; i < 5; ++i) CHECK(at(w, 105, 12) && to[0] == 97 && to[1] == 4);
        CHECK(!at(w, 80, 4) && !at(w, 60, 50) && at(w, 101, 60) && to[0] == 60);
    }
    {   // round it, from either side, and from above
        SceneWall w;
        CHECK(!at(w, 50, 0) && !at(w, 50, 1100) && !at(w, 150, 1100) && !at(w, 150, 900) && !at(w, 700, 0) && !at(w, 101, 0));
        CHECK(!at(w, 99, 0) && at(w, 101, 0));
        CHECK(!at(w, 101, 0, 600) && !at(w, 101, 0, 400));
    }
    {   // already past the spot of a second scene
        SceneWall w;
        CHECK(!at(w, 90, 0) && at(w, 110, 0));
        CHECK(!at(w, 600, 0, 0, kWolves) && !at(w, 150, 0, 0, kWolves));
        CHECK(at(w, 110, 0));  // a new wall, whatever the last one saw
    }
    {   // moved past it by the game
        SceneWall w;
        CHECK(!at(w, 50, 0) && !at(w, 350, 0) && !at(w, 90, 0) && at(w, 110, 0));
        CHECK(!at(w, 350, 0) && !at(w, 150, 0));
    }
    for (int i = 0; i < 72; ++i) for (const float aside : {-400.f, -40.f, 0.f, 40.f, 400.f}) {  // every direction, both sides
        const float angle = float(i) * 5 * 3.14159265f / 180, way[2] = {cosf(angle), sinf(angle)};
        SceneWall w;
        float p[3] = {0, 0, 0}, put[2];
        auto place = [&](float along, float side) { p[0] = 1000 + way[0]*along - way[1]*side; p[1] = -500 + way[1]*along + way[0]*side; };
        auto along = [&] { return (p[0] - 1000)*way[0] + (p[1] + 500)*way[1]; };
        const float centre[3] = {1000, -500, 0};
        place(-200, aside);
        for (int step = 0; step < 100; ++step) {  // straight on, then sliding along it
            const float slide = step < 60 ? 0.f : 3.f;
            p[0] += way[0]*5 - way[1]*slide; p[1] += way[1]*5 + way[0]*slide;
            if (w.Step(kBow, centre, way, p, put)) { p[0] = put[0]; p[1] = put[1]; }
            CHECK(along() < .1f);
        }
        CHECK(along() > -5.1f);
        for (int step = 0; step < 20; ++step) { p[0] -= way[0]*5; p[1] -= way[1]*5; CHECK(!w.Step(kBow, centre, way, p, put)); }
    }
    {   // the request came a step past the spot
        SceneWall w;
        CHECK(at(w, 110, 5) && to[0] == 100 && to[1] == 5);
    }
}

static void SeenBeforeConnecting() {
    Net n(2);
    n.m[1].linked = false;
    n.Run(100);
    CHECK(!n.Ask(1, kBow));
    n.Run(9000);
    n.m[1].linked = true;
    CHECK(n.Ask(0, kBow));
    n.Run(1000);
    CHECK(n.m[0].started == 1 && n.m[0].gate.acting() && n.m[1].started == 1 && !n.m[1].moved);
}

static void ActorsRequestIsGone() {
    for (int way = 0; way < 2; ++way) {
        Net n(2);
        n.m[0].position[0] = 500;
        CHECK(n.Ask(0, kBow));
        n.Run(500);
        n.m[1].position[0] = 700;
        CHECK(n.Ask(1, kBow));
        n.Run(500);
        n.m[0].gate.Reset();  // the first one reloaded and stands elsewhere, never having left the area
        if (way == 1) n.m[1].gate.PeerReloaded(1);
        n.Run(500);
        n.m[0].position[0] = 690;
        n.Run(5000);
        CHECK(n.Acting() == 1 && n.m[1].started == 1 && n.m[0].started == 1);
    }
}

static void RequestsThatCrossed() {
    Net n(2);
    n.Run(100);
    n.m[0].position[0] = 500; n.m[1].position[0] = 700;
    n.Run(100);
    CHECK(n.Ask(0, kBow) && n.Ask(1, kBow));
    n.Run(1000);
    n.m[1].position[0] = 520;
    n.Run(3000);
    CHECK(n.m[0].gate.acting() && !n.m[1].gate.acting() && n.m[1].gate.watching() == 1);
    CHECK(n.m[0].started == 1 && n.m[1].started == 1);
}

static void ForcedStarts() {
    using Do = ForcedStart::Do;
    const ForcedInput waiting{1000, true, false, true, false, false, false, true};
    auto with = [&](uint32_t now, auto change) { ForcedInput in = waiting; in.now = now; change(in); return in; };
    auto listed = [](ForcedInput& in) { in.listed = true; };
    auto ready = [](ForcedInput& in) { in.listed = in.ready = true; };
    auto begun = [](ForcedInput& in) { in.listed = in.begun = true; };
    {   // waits for its actors, loads them once, runs to its end
        ForcedStart f;
        CHECK(!f.active() && f.Update(waiting) == Do::nothing);
        f.Begin(kBow, 1000);
        CHECK(f.pending() && f.Update(waiting) == Do::nothing);
        CHECK(f.Update(with(1500, listed)) == Do::load && f.Update(with(2000, listed)) == Do::nothing && f.pending());
        CHECK(f.Update(with(8000, ready)) == Do::play && f.Update(with(8050, ready)) == Do::nothing && f.pending());
        CHECK(f.Update(with(9000, begun)) == Do::checkActors && f.active() && !f.pending());
        CHECK(f.Update(with(60000, begun)) == Do::nothing);
        CHECK(f.Update(with(60000, [&](ForcedInput& in) { begun(in); in.wanted = false; })) == Do::nothing);  // his copy ends first
        CHECK(f.Update(with(60050, [](ForcedInput& in) { in.running = false; })) == Do::finish && !f.active());
    }
    struct Case { void (*change)(ForcedInput&); uint32_t now; Do expected, owned; };
    const Case cases[] = {
        {[](ForcedInput&) {}, 11000, Do::nothing, Do::nothing},
        {[](ForcedInput&) {}, 11001, Do::stop, Do::finish},  // an actor that never loads
        {[](ForcedInput& in) { in.wanted = false; }, 2000, Do::stop, Do::finish},
        {[](ForcedInput& in) { in.dead = true; }, 2000, Do::stop, Do::finish},
        {[](ForcedInput& in) { in.playing = false; }, 2000, Do::finish, Do::finish},
    };
    for (const auto& c : cases) for (int own = 0; own < 2; ++own) {
        ForcedStart f;
        f.Begin(kBow, 1000);
        f.Update(with(1500, listed));
        CHECK(!f.owned());
        if (own) CHECK(!f.HandToScript(kBow) && f.owned());  // its own script came after all and goes on with it
        const Do expected = own ? c.owned : c.expected;
        CHECK(f.Update(with(c.now, c.change)) == expected && f.active() == (expected == Do::nothing));
    }
    {   // the own script asks before the mod has played it, and its call is the one that does
        ForcedStart f;
        f.Begin(kBow, 1000);
        CHECK(f.Update(with(1500, ready)) == Do::load && !f.HandToScript(kBow) && f.Update(with(1550, ready)) == Do::nothing);
    }
    {   // the game's script asks for another scene
        ForcedStart f;
        CHECK(!f.HandToScript(kWolves));
        f.Begin(kBow, 1000);
        CHECK(f.HandToScript(kWolves));
        f.Update(with(1500, begun));
        CHECK(!f.HandToScript(kWolves));  // running: the game itself replaces it
        f.Begin(kWolves, 5000);
        CHECK(f.pending() && f.Update(with(5050, listed)) == Do::load);  // nothing is left of the first
    }
}

coop::LayerSet Pieces(std::initializer_list<int> layers) {
    coop::LayerSet s{{1, 0, 0, 0}};
    for (int k : layers) s.Set(k, true);
    return s;
}
void SavedMeanwhile() {
    const auto own = Pieces({0, 31}), loaded = Pieces({0, 5, 31}), theirs = Pieces({0, 5, 6});
    coop::LayerLoan loan;
    loan.Begin(49, 60, own, loaded, theirs);
    loan.Orders([](int, coop::LayerLoan::Do) {});
    CHECK(loan.InPlace(theirs) && !loan.InPlace(own));
    // Another block, then the pieces of units 7 and 49.
    static uint32_t save[2 + (0xc10 + 2 * 0x3c) / 4];
    const uint32_t length = sizeof save / 4 - 2;
    save[0] = 2 << 8 | 4;
    save[2] = length << 8 | 11;
    save[2 + 0xc0c / 4] = 2;
    coop::LayerSet* unit[2];
    for (uint32_t i = 0; i < 2; ++i) {
        uint32_t* entry = save + 2 + (0xc10 + i * 0x3c) / 4;
        entry[1] = i ? 49 : 7;
        unit[i] = reinterpret_cast<coop::LayerSet*>(entry + 3);
        for (int k = 0; k < 3; ++k) { unit[i][k] = theirs; unit[i][k].Set(12, true); }
    }
    auto* bytes = reinterpret_cast<uint8_t*>(save);
    // Saved before the scene, when the story showed other pieces: stays as it is.
    loan.Remember(bytes, sizeof save);
    CHECK(!loan.Correct(bytes, sizeof save) && unit[1][0].Has(6));
    unit[1][0].Set(13, true);  // saved again
    CHECK(!loan.Correct(bytes, sizeof save - 4));  // cut short: untouched
    CHECK(loan.Correct(bytes, sizeof save));
    CHECK(!memcmp(&unit[0][0], &unit[0][1], sizeof(coop::LayerSet)) && unit[0][0].Has(6) && !unit[0][0].Has(31));
    const auto& shown = unit[1][0];
    CHECK(shown.Has(31) && !shown.Has(5) && !shown.Has(6) && shown.Has(12) && shown.Has(13));
    CHECK(unit[1][2].Has(5) && !unit[1][2].Has(6) && unit[1][2].Has(31));
    CHECK(!loan.Correct(bytes, sizeof save));
    save[0] = 0;
    CHECK(!loan.Correct(bytes, sizeof save));
    loan.Drop();
    save[0] = 2 << 8 | 4;
    unit[1][0] = theirs;
    CHECK(!loan.Correct(bytes, sizeof save));
}
void FloorFirst() {
    const auto own = Pieces({0, 31}), theirs = Pieces({0, 6}), both = Pieces({0, 6, 31});
    coop::LayerLoan loan;
    loan.Begin(49, 60, own, own, theirs);
    CHECK(!loan.Arrived(own, own));
    int on = 0, off = 0;
    auto count = [&](int, coop::LayerLoan::Do what) { ++(what == coop::LayerLoan::Do::on ? on : off); };
    loan.Orders(count, false);
    CHECK(on == 1 && off == 0 && !loan.Arrived(own, own) && !loan.Arrived(both, own) && loan.Arrived(both, both) && !loan.Settled(both, both));
    loan.Orders(count, true);
    CHECK(on == 1 && off == 1 && loan.Settled(theirs, theirs));
    loan.Return();
    loan.Orders(count, false);
    CHECK(on == 2 && off == 1 && !loan.Arrived(theirs, theirs) && loan.Arrived(both, both));
}
void Home() {
    const float stood[3] = {100, 100, 500}, fell[3] = {110, 95, 380}, moved[3] = {100, 400, 500};
    CHECK(coop::NearHome(stood, fell) && !coop::NearHome(stood, moved) && !coop::NearHome(fell, stood));
}
void BorrowedPieces() {
    using Do = coop::LayerLoan::Do;
    const auto own = Pieces({0, 31, 40}), loaded = Pieces({0, 5, 31, 40}), theirs = Pieces({0, 5, 6, 63});
    coop::LayerLoan loan;
    Do did[128]{};
    int orders = 0;
    auto note = [&](int layer, Do what) { did[layer] = what; ++orders; };
    loan.Begin(49, 60, own, loaded, theirs);
    CHECK(loan.active() && loan.unit() == 49 && !loan.Settled(own, loaded));
    loan.Orders(note);
    CHECK(orders == 4 && did[5] == Do::on && did[6] == Do::on && did[31] == Do::hide && did[40] == Do::hide);  // 63: not in this game
    loan.Orders(note);
    CHECK(orders == 4);
    const auto shown = Pieces({0, 5, 6});
    CHECK(!loan.Settled(own, theirs) && !loan.Settled(shown, Pieces({0, 5})) && loan.Settled(shown, shown));
    CHECK(loan.Added(6) && loan.Added(5) && !loan.Added(0) && !loan.Added(31));
    loan.Follow(Pieces({0, 5, 7}));  // the friend's story goes on
    loan.Orders(note);
    CHECK(orders == 6 && did[6] == Do::off && did[7] == Do::on && loan.Added(6));
    loan.Return();
    loan.Follow(theirs);  // a late message
    orders = 0;
    loan.Orders(note);
    CHECK(orders == 4 && did[31] == Do::on && did[40] == Do::on && did[5] == Do::hide && did[7] == Do::off);
    CHECK(loan.returning() && loan.Settled(own, own) && !loan.Settled(Pieces({0, 7, 31, 40}), own));
    CHECK(loan.Settled(Pieces({0, 12, 31, 40}), own));  // switched on meanwhile by the own story: stays
    loan.Drop();
    CHECK(!loan.active());
    loan.Orders(note);
    CHECK(orders == 4);
}
// The own level's script switches one of the lent pieces while the friend's scene shows.
void OwnStoryGoesOn() {
    const auto own = Pieces({0, 31}), theirs = Pieces({0, 6});
    coop::LayerLoan loan;
    int orders = 0, last = -1;
    auto note = [&](int layer, coop::LayerLoan::Do) { ++orders; last = layer; };
    loan.Begin(9, 60, own, own, theirs);
    CHECK(loan.Orders(note) == 2);
    loan.Heed(0, false, 2000);  // piece 0 goes
    loan.GoOn(2010);
    CHECK(loan.Orders(note) == 0);  // the friend may be about to say the same
    loan.GoOn(2000 + kHeedMs + 1);
    CHECK(loan.Orders(note) == 1 && last == 0);
    loan.Heed(12, true, 3000);
    loan.Follow(Pieces({0, 6, 12}));  // the same script in the friend's game
    loan.GoOn(4000);
    CHECK(loan.Orders(note) == 0);
    loan.Heed(6, true, 4100);  // lent already
    loan.Heed(60, true, 4100);
    CHECK(loan.Orders(note) == 0);
    loan.Return();
    CHECK(loan.Orders(note) == 2 && loan.Settled(Pieces({6, 12, 31}), Pieces({6, 12, 31})));  // 0 stays off, 6 and 12 on
    loan.Heed(31, false, 5000);
    CHECK(loan.Orders(note) == 0 && loan.Settled(Pieces({6, 12}), Pieces({6, 12})));
}
void FewAtATime() {
    const auto own = Pieces({0}), theirs = Pieces({0, 5, 6, 7});
    coop::LayerLoan loan;
    int orders = 0;
    auto note = [&](int, coop::LayerLoan::Do) { ++orders; };
    loan.Begin(49, 60, own, own, theirs);
    CHECK(loan.Orders(note, true, 0) == 0 && loan.Orders(note, true, -3) == 0 && orders == 0);
    CHECK(loan.Orders(note, true, 2) == 2 && !loan.Ordered() && !loan.Arrived(theirs, theirs));
    CHECK(loan.Orders(note, true, 2) == 1 && loan.Ordered() && loan.Arrived(theirs, theirs));
    coop::LayerSet base = own;
    base.Set(-1, false);
    coop::LayerLoan neighbour;  // the own story has switched all of that unit off
    neighbour.Begin(74, 60, base, base, theirs);
    CHECK(neighbour.Orders(note) == 4 && neighbour.Added(-1) && orders == 7);
    orders = 3;
    loan.Return();
    CHECK(loan.Orders(note) == 3 && !loan.Settled(Pieces({0, 6}), own));
    loan.Repeat(Pieces({0, 6, 12}));  // the game lost one of them; 12 is the own story's
    CHECK(loan.Orders(note) == 1 && loan.Settled(Pieces({0, 12}), own));
}

static void Skin() {
    static SkinLoan loan;
    float now[3][4] = {{.1f, .2f, 3, 4}, {.5f, 0, 5, 6}, {0, 0, 7, 8}};
    const uint8_t theirs[3][2] = {{255, 0}, {51, 0}, {0, 102}}, later[3][2] = {{0, 0}, {51, 0}, {0, 255}};
    CHECK(!loan.active());
    loan.Lend(now, 3, theirs);
    CHECK(loan.active() && now[0][0] == 1 && now[0][1] == 0 && now[1][0] == .2f && now[2][1] == .4f && now[0][2] == 3 && now[2][3] == 8);
    now[1][0] = .9f;  // the scene makes her bleed here too
    loan.Lend(now, 3, later);
    CHECK(now[1][0] == .2f && now[0][0] == 0 && now[2][1] == 1);
    loan.Return(now, 3);
    CHECK(!loan.active() && now[0][0] == .1f && now[0][1] == .2f && now[1][0] == .5f && now[2][1] == 0 && now[1][2] == 5);
    loan.Lend(now, 3, theirs);
    memset(now, 0, sizeof now);  // another mesh
    loan.Lend(now, 2, theirs);
    CHECK(now[0][0] == 1);
    loan.Return(now, 2);
    CHECK(now[0][0] == .1f && now[1][0] == .5f);
}
static void Clothes() {
    OutfitLoan loan;
    const Outfit own{0, 1, false}, theirs{0, 3, true};
    static uint32_t save[2 + 0x7cd8 / 4];
    save[0] = 2 << 8 | 4;
    save[2] = uint32_t(0x7cd8 / 4) << 8 | 7;
    uint32_t* const block = save + 2;
    uint32_t& time = block[0x9c / 4];
    int32_t* const worn = reinterpret_cast<int32_t*>(block + (0x374 + 0x424) / 4);
    int32_t* const second = worn + 0xf2c / 4;
    auto* bytes = reinterpret_cast<uint8_t*>(save);
    time = 5; block[0x374 / 4] = 1; worn[0] = 0; worn[1] = 3;  // saved long ago, in the very state the friend is in
    CHECK(!loan.active() && !loan.Correct(bytes, sizeof save));
    loan.Begin(own);
    loan.Remember(bytes, sizeof save);
    CHECK(loan.active() && loan.own() == own);
    loan.See(own);
    loan.Asked(theirs);
    CHECK(!loan.Correct(bytes, sizeof save) && worn[1] == 3);
    time = 6;
    CHECK(!loan.Correct(bytes, sizeof save - 4) && worn[1] == 3);  // cut short
    second[0] = 0; second[1] = 3;  // of nobody
    CHECK(loan.Correct(bytes, sizeof save) && worn[1] == 1 && second[1] == 3 && !loan.Correct(bytes, sizeof save));
    time = 7; worn[0] = 4; worn[1] = 3;  // another outfit
    CHECK(!loan.Correct(bytes, sizeof save) && worn[1] == 3);
    worn[0] = 0; worn[1] = 2;  // the own script's change: not a lent state
    time = 8;
    CHECK(!loan.Correct(bytes, sizeof save) && worn[1] == 2);
    save[0] = 0;
    time = 9; worn[1] = 3;
    CHECK(!loan.Correct(bytes, sizeof save) && worn[1] == 3);
    loan.See(theirs);
    CHECK(loan.own() == own);
    loan.See({0, 3, false});  // the script takes off the version for scenes and keeps the state it finds
    CHECK(loan.own() == own);
    loan.Asked({0, 3, false});
    loan.See({0, 3, true});  // it puts the version for scenes on itself
    CHECK(loan.own() == (Outfit{0, 1, true}));
    loan.See({0, 3, false});
    loan.Asked(theirs);
    loan.See({0, 2, true});  // it sets a state itself
    CHECK(loan.own() == (Outfit{0, 2, false}));
    loan.See({5, 0, false});  // another outfit altogether
    CHECK(loan.own() == (Outfit{5, 0, false}));
}
static void Looks() {
    LookLoan loan;
    CHECK(loan.Lend(0xf2, 0xf1) == 0xf1 && loan.lent() && loan.Own(0xf1) == 0xf2);
    CHECK(loan.Lend(0xf1, 0xf4) == 0xf4 && loan.Own(0xf4) == 0xf2);  // a second change
    CHECK(loan.Own(0x1f4) == 0x1f2);  // the own script hid another group meanwhile: that stays
    CHECK(loan.Own(0xf6) == 0xf2);    // it hid a lent one again itself
    CHECK(loan.Lend(0x1f4, 0xf4) == 0xf4 && loan.Own(0xf4) == 0x1f2);
    CHECK(loan.Lend(0xf4, 0x1f2) == 0x1f2 && !loan.lent());
}

struct Record { PictureSlot head; uint32_t values[14]; };
static Record RecordOf(uint32_t block, float target, uint32_t ms, uint32_t value) {
    Record r{};
    r.head.on = 1; r.head.block = block; r.head.source = block * 16;
    r.head.Fade(0, target, ms, 0);
    for (uint32_t& v : r.values) v = value;
    return r;
}
static void Picture() {
    const Record own = RecordOf(7, 1, 0, 70), theirs = RecordOf(9, 1, 0, 90);
    PictureLoan loan;
    Record there = own;
    loan.Return(&there);
    loan.Swap(&there);
    CHECK(!memcmp(&there, &own, sizeof own));  // nothing lent
    loan.Take(&there, sizeof there);
    there = theirs;
    loan.Lent(&there);
    CHECK(loan.active() && !loan.Overwritten(&there));
    there.head.on = 0;  // the engine's own doing once it has faded out
    CHECK(!loan.Overwritten(&there));
    loan.Return(&there);
    CHECK(!memcmp(&there, &own, sizeof own) && !loan.active());
    // An own script puts another block on meanwhile: seen by nobody now, there afterwards.
    loan.Take(&there, sizeof there);
    there = theirs;
    loan.Lent(&there);
    loan.Swap(&there);
    CHECK(!memcmp(&there, &own, sizeof own));
    const Record later = RecordOf(8, 1, 0, 80);
    there = later;
    loan.Swap(&there);
    CHECK(!memcmp(&there, &theirs, sizeof theirs) && !loan.Overwritten(&there));
    loan.Return(&there);
    CHECK(!memcmp(&there, &later, sizeof later));
    // Reset by the engine at a reload: nothing old comes back.
    loan.Take(&there, sizeof there);
    there = theirs;
    loan.Lent(&there);
    there.head = {};
    const Record reset = there;
    CHECK(loan.Overwritten(&there));
    loan.Return(&there);
    CHECK(!memcmp(&there, &reset, sizeof reset) && !loan.active());
    // The own fade goes on while it is not seen.
    there = RecordOf(7, 1, 2000, 70);
    loan.Take(&there, sizeof there);
    there = theirs;
    loan.Lent(&there);
    loan.Pass(1.5f);
    CHECK(loan.own()->FadeMs() > 490 && loan.own()->FadeMs() < 510);
    loan.Pass(1.f);
    loan.Return(&there);
    CHECK(there.head.t == 1 && !there.head.Fading() && there.head.Shows());
    PictureSlot out = theirs.head;
    out.Fade(1, 0, 500, 0);
    CHECK(out.Shows() && out.FadeMs() == 500);
    out.t = 1;
    CHECK(!out.Shows() && !out.FadeMs());
    const PictureEntry a{9, 1, 500, 0, 3, 0, 10, {}}, b{9, 1, 20, 0, 3, 0, 250, {}}, c{9, .5f, 20, 0, 3, 0, 250, {}};
    CHECK(SamePicture(a, b) && !SamePicture(b, c));
}
static void NetCatchesHer() {
    struct Try { bool taken, stands; float fall, far; bool present, busy, climbs; };
    // How often she is put to the friend within 15 s after a scene of 1 s, standing or falling as told until then.
    const auto moves = [](Try t, bool standsAfter, uint32_t* first) {
        SceneNet net;
        SceneFriend actor{1, t.present, {t.far, 0, 0}, t.busy, Where::here, false};
        float z = 0;
        int n = 0;
        for (uint32_t now = 1000; now < 17000; now += 50) {
            const bool scene = now < 2000;
            if (!scene && !t.stands && !(n && standsAfter)) z -= t.fall;
            NetInput in{now, true, scene, scene && t.taken, t.stands || (n && standsAfter), t.climbs, {n ? t.far : 0, 0, z}, &actor};
            if (net.Step(in)) { if (!n++) *first = now; z = 0; }
        }
        return n;
    };
    uint32_t at = 0;
    CHECK(moves({true, true, 0, 100, true, false, false}, true, &at) == 0);    // stands close
    CHECK(moves({true, false, 40, 100, true, false, false}, true, &at) == 1 && at >= 2500 && at < 3500);
    CHECK(moves({true, false, 40, 100, true, false, false}, false, &at) == kNetTries);
    CHECK(moves({true, true, 0, 5000, true, false, false}, true, &at) == 1);   // left behind
    CHECK(moves({false, false, 40, 100, true, false, false}, true, &at) == 0);  // the scene left her alone
    CHECK(moves({true, false, 40, 100, false, false, false}, true, &at) == 0);
    CHECK(moves({true, false, 40, 100, true, true, false}, true, &at) == 0);
    CHECK(moves({true, false, 40, 100, true, false, true}, true, &at) == 0);
    CHECK(moves({true, false, 0, 100, true, false, false}, true, &at) == 0);   // swims
    CHECK(moves({true, false, 10, 100, true, false, false}, true, &at) == 0);  // and dives
    // She walks away on her own afterwards, and jumps off somewhere.
    SceneNet net;
    SceneFriend actor{1, true, {0, 0, 0}, false, Where::here, false};
    bool moved = false;
    for (uint32_t now = 1000; now < 12000; now += 50) {
        const float x = now < 3000 ? 0 : float(now - 3000);
        moved |= net.Step({now, true, now < 2000, now < 2000, now < 5000, false, {x, 0, now < 5000 ? 0 : -float(now - 5000)}, &actor});
    }
    CHECK(!moved);
    // The friend is in the next scene at first, and she walks away from it; or she is far away, but back before she can be put there.
    for (const bool busy : {true, false}) {
        net = SceneNet();
        for (uint32_t now = 1000; now < 14000; now += 50) {
            actor.busy = busy && now < 3200;
            if (!busy) actor.position[2] = float(now);  // never at rest
            const float x = busy ? (now < 2000 ? 0.f : float(now - 2000) / 1.5f) : (now < 3000 ? 700.f : 0.f);
            moved |= net.Step({now, true, now < 2000, now < 2000, true, false, {x, 0, busy ? 0.f : float(now)}, &actor});
        }
    }
    CHECK(!moved);
}
static void BlackIsTakenOff() {
    using Shows = BlackLeft::Shows;
    // The script puts it on in the scene, or a moment after, and nobody takes it off.
    for (uint32_t onAt : {5000u, 6900u}) {
        BlackLeft b;
        uint32_t offAt = 0;
        for (uint32_t t = 1000; t <= 12000; t += 100) {
            const bool on = t >= onAt && !offAt;
            if (b.Step(t, t >= 2000 && t <= 6000 ? Shows::mods : Shows::nothing, 1, on ? 1273 : 0, false)) { CHECK(!offAt); offAt = t; }
        }
        CHECK(offAt == 9000);
    }
    // on: when it comes, gone: when a script takes it off, next: when another scene starts
    const auto offAt = [](uint32_t on, uint32_t gone, uint32_t next, Shows what, bool loading) {
        BlackLeft b;
        for (uint32_t t = 1000; t <= 12000; t += 100) {
            const bool first = t >= 2000 && t <= 6000, second = next && t >= next;
            if (b.Step(t, first ? Shows::mods : second ? what : Shows::nothing, second ? 2 : 1, t >= on && t < gone ? 1273 : 0, loading)) return t;
        }
        return 0u;
    };
    constexpr uint32_t kNever = ~0u;
    CHECK(offAt(1500, kNever, 0, Shows::nothing, false) == 0);   // the level's own, from before
    CHECK(offAt(7100, kNever, 0, Shows::nothing, false) == 0);   // and from after
    CHECK(offAt(5000, 8900, 0, Shows::nothing, false) == 0);
    CHECK(offAt(5000, kNever, 7000, Shows::mods, false) == 7000);
    CHECK(offAt(5000, kNever, 6100, Shows::mods, false) == 6100);  // no frame between the two
    CHECK(offAt(5000, kNever, 7000, Shows::others, false) == 7000);
    CHECK(offAt(5000, kNever, 0, Shows::nothing, true) == 0);
    CHECK(offAt(2000, kNever, 0, Shows::nothing, false) == 9000);  // with the first frame
    CHECK(offAt(6500, kNever, 6500, Shows::others, false) == 0);     // comes with the next scene
    CHECK(offAt(6500, kNever, 6500, Shows::mods, false) == 0);
    BlackLeft b;
    b.Step(0, Shows::mods, 1, 0, false);
    b.Step(100, Shows::mods, 1, 1273, false);
    CHECK(b.left() == 1273);
    b.Step(200, Shows::mods, 1, 1274, false);
    CHECK(b.left() == 1274);
    b.Forget();
    CHECK(!b.Step(9000, Shows::nothing, 1, 1274, false) && !b.left());
}
// A wound a script opens at frame 800 is not shown by a copy that begins a second late before its own frame 800.
static void SwitchOfTheLevel() {
    SwitchLoan loan(false);
    CHECK(loan.Lend(false, true) && loan.Lend(true, true) && !loan.own());
    CHECK(!loan.Return(true));
    loan = SwitchLoan(false);
    loan.Lend(false, true);
    loan.Lend(true, false);   // as the acting player's game changes it
    CHECK(!loan.own());
    CHECK(!loan.Lend(true, false) && loan.own());  // the own script did
    CHECK(loan.Return(false));
    loan = SwitchLoan(false);
    loan.Lend(false, false);
    CHECK(loan.Return(true));  // the own script, just before the end
    ThingsEvent things{67, 0, 1, 5, {{67, 32, 1, 0}}, {5}}, other = things;
    other.frame = 9;
    CHECK(SameList(things, other));
    other.seen[1] = 1;
    CHECK(!SameList(things, other));
}
// The level's things change ten times a second here, and the friend's copy is ten seconds behind.
static void FarBehind() {
    static SceneQueue<ThingsEvent> queue;
    ThingsEvent things{74, 4, 1, 0, {{74, 32, 0, 0}}, {}};
    for (uint32_t i = 0; i < 100; ++i) {
        things.frame = things.seen[0] = 1 + i * 3;
        queue.Add(things, 1000 + i * 100);
    }
    for (int i = 0; i < 100; ++i) {
        const ThingsEvent* now = queue.At({74, 4}, 1 + i * 3, 11000);
        CHECK(now && now->seen[0] == 1u + i * 3);
    }
}
// Crows fly up at frame 1900 of both copies, and this one is ahead.
static void AheadOfTheActor() {
    static OwnChanges changes;
    static uint32_t seen[kThingWords] = {2};
    changes.See(seen, 1);
    CHECK(changes.Known(0, 1, 1) && changes.Known(1, 1, 1));  // what the level had before is settled
    seen[0] = 3;
    changes.See(seen, 1900);
    CHECK(changes.Known(1, 1900, 1870) && !changes.Known(0, 1900, 1870) && !changes.Known(0, 1930, 1900));
    CHECK(changes.Known(0, 1940, 1910) && !changes.Known(0, 1901, 2500));
    changes.Begin();
    changes.See(seen, 5);
    CHECK(changes.Known(0, 5, 0));
    static SceneQueue<ThingsEvent> queue;
    ThingsEvent things{74, 4, 1, 7, {{74, 32, 0, 0}}, {}};
    CHECK(queue.heardFrame({74, 4}) == -1);
    queue.Add(things, 1000);
    things.frame = 37;
    queue.Add(things, 2000);  // the same list again
    CHECK(queue.heardFrame({74, 4}) == 37);
}
static void PiecesWaitForTheirFrame() {
    static SceneQueue<PiecesEvent, 32> queue;
    PiecesEvent told{52, 0, 1, 0, {{52, {{0x19c1}}}}};
    queue.Add(told, 1000);
    told.frame = 620; told.units[0].layers.bits[0] = 0x1901;
    queue.Add(told, 5000);  // the friend is far ahead
    CHECK(queue.Soonest({52, 0}, 15, 5000)->units[0].layers.bits[0] == 0x19c1);
    CHECK(queue.Soonest({52, 0}, 619, 5100)->units[0].layers.bits[0] == 0x19c1);
    CHECK(queue.Soonest({52, 0}, 620, 5200)->units[0].layers.bits[0] == 0x1901);
    CHECK(!queue.Soonest({52, 1}, 620, 5200));
}

static void LooksByFrame() {
    constexpr SceneKey kIt{49, 1};
    static SceneQueue<LooksEvent> queue;
    LooksEvent look{49, 1, 1, 1, 0, {{kLaraLook, 1132, 0, 1, {}, 0, 0, {}, {}}}};
    CHECK(!queue.Soonest(kIt, 0, 1000));
    look.frame = 2;
    queue.Add(look, 1000);
    CHECK(queue.Soonest(kIt, 0, 1100) && !queue.At(kIt, 0, 1100));  // the clothes are loaded before the scene begins
    look.frame = 800; look.entries[0].hidden = 2;
    queue.Add(look, 28000);
    CHECK(queue.Soonest(kIt, 0, 28100)->entries[0].hidden == 1 && queue.Soonest(kIt, 799, 28100)->entries[0].hidden == 1);
    CHECK(queue.Soonest(kIt, 800, 29000)->entries[0].hidden == 2);
    LooksEvent later = look;
    later.frame = 900;
    CHECK(SameList(look, later));
    later.sceneVersion = 0;
    CHECK(!SameList(look, later));
    SwapsEvent swaps{49, 1, 1, 5, {{10831, 7, 8}}}, other = swaps;
    other.frame = 6;
    CHECK(SameList(swaps, other));
    other.entries[0].to = 9;
    CHECK(!SameList(swaps, other));
    queue.Clear();
    CHECK(!queue.Soonest(kIt, 900, 30000));
    // The blood she gets as the scene ends there waits for the same frame here.
    static SceneQueue<CostumeEvent> worn;
    CostumeEvent c{1862, 0, 0, 3, 2, 0, {}};
    worn.Add(c, 1000);
    c.frame = 4461; c.skin[2][1] = 249;
    worn.Add(c, 150000);
    CHECK(worn.Soonest({3, 2}, 4400, 150100)->skin[2][1] == 0 && worn.Soonest({3, 2}, 4461, 151000)->skin[2][1] == 249);
}
static void PictureByFrame() {
    constexpr SceneKey kIt{49, 2}, kNext{49, 3};
    static PictureQueue queue;
    PictureEvent p{49, 2, 1, 0, 0, {}, {{9, 1, 0, 0, 3, 0, 255, {}}}};
    CHECK(!queue.At(kIt, 5, 0) && !queue.fresh(kIt, 0));
    queue.Add(p, 1000);
    CHECK(queue.At(kIt, 0, 1100) && queue.since(kIt) == 1100 && queue.fresh(kIt, 1100));
    p.frame = 300; p.entries[0].block = 10;
    queue.Add(p, 1200);
    p.frame = 400; p.entries[0].block = 11;
    queue.Add(p, 1300);
    CHECK(queue.At(kIt, 299, 1400)->entries[0].block == 9 && queue.since(kIt) == 1100);
    CHECK(queue.At(kIt, 300, 1500)->entries[0].block == 10 && queue.since(kIt) == 1500);
    p.frame = 900;  // told again
    queue.Add(p, 1600);
    CHECK(queue.At(kIt, 400, 1700)->entries[0].block == 11);
    CHECK(!queue.fresh(kIt, 1600 + kPictureFreshMs));
    PictureEvent wet = p; wet.hair = 2;
    CHECK(SamePicture(p, p) && !SamePicture(p, wet));
    p.frame = 950; p.entries[0].block = 12;
    queue.Add(p, 4000);
    p.frame = 10; p.entries[0].block = 13;  // reloaded there
    queue.Add(p, 5000);
    CHECK(queue.At(kIt, 10, 5000)->entries[0].block == 13 && queue.At(kIt, 950, 5100)->entries[0].block == 13);
    queue.Forget();
    CHECK(!queue.fresh(kIt, 5100) && queue.At(kIt, 950, 5200));
    for (uint32_t i = 0; i < 40; ++i) { p.frame = 1000 + i; p.entries[0].block = 100 + i; queue.Add(p, 6000); }
    CHECK(queue.At(kIt, 1039, 6000)->entries[0].block == 139);
    p.cine = 3; p.frame = 5000;
    queue.Add(p, 7000);
    CHECK(queue.At(kIt, 1039, 7000)->entries[0].block == 139 && !queue.At(kNext, 10, 7000));  // told early: this one goes on
    CHECK(queue.fresh(kNext, 7000 + kPictureFreshMs - 1) && !queue.fresh(kIt, 7000 + kPictureFreshMs - 1));
    queue.Clear(kIt);
    CHECK(!queue.At(kIt, 1039, 7100) && queue.At(kNext, 5000, 7100));
    p.cine = 4;
    queue.Add(p, 7200);
    CHECK(queue.At(kNext, 5000, 7200) && queue.At({49, 4}, 5000, 7200));
}

static void ToldPerScene() {
    static PerScene<int> told;
    told.Of({49, 0}) = 1;  // shown here; the others wait their turn
    for (uint32_t cine = 1; cine <= kRowMax; ++cine) told.Of({49, cine}) = int(cine) + 1;
    for (uint32_t cine = 0; cine <= kRowMax; ++cine) CHECK(told.Find({49, cine}) && *told.Find({49, cine}) == int(cine) + 1);
    CHECK(!told.Find({50, 0}) && !told.Find({49, kRowMax + 1}));
    CHECK(told.Of({50, 0}) == 0 && !told.Find({49, 0}) && *told.Find({49, 1}) == 2);
    told.Drop({49, 1});
    CHECK(!told.Find({49, 1}) && told.Find({49, 2}));
    told.Clear();
    CHECK(!told.Find({49, 2}) && !told.Find({50, 0}));

    static PictureQueue queue;
    PictureEvent p{49, 0, 1, 0, 0, {}, {{1, 1, 0, 0, 3, 0, 255, {}}}};
    for (uint32_t cine = 0; cine < 3; ++cine) { p.cine = cine; p.entries[0].block = cine + 1; queue.Add(p, 1000); }
    for (uint32_t cine = 0; cine < 3; ++cine) CHECK(queue.At({49, cine}, 5, 1100) && queue.At({49, cine}, 5, 1100)->entries[0].block == cine + 1);
}

static void Plays() {
    PlayLoans loans;
    NodesEvent list{49, 0, 2, 5, {}};
    list.plays[0] = {{49, 16, 30, 29, 0}, 10739, 0, 5000, 0, NodeKind::effect, 0, {}, {}, {}};
    list.plays[1] = {{49, 16, 30, 12, 0}, 10739, 1, 0, 0, NodeKind::effect, 0, {}, {}, {}};
    int began = 0, ended = 0, place = -1;
    uint32_t ownIndex = 12;
    bool possible = true;
    const auto step = [&](bool first, uint32_t now) {
        loans.Update(list, first, now, [&](const NodePlay& p) { return p.node.index == ownIndex; },
                     [&](int k, const NodePlay&) { ++began; place = k; return possible; }, [&](int k, const NodePlay&) { ++ended; CHECK(k == place || ended > 1); });
    };
    step(true, 1000);  // the old one at once, the other one the own script does
    CHECK(began == 1 && !ended && loans.shown(place));
    ownIndex = 99;  // the own one is over: not played late
    step(false, 5000);
    CHECK(began == 1);
    list.plays[1].nth = 2;  // the friend's node does it again, the own script only a moment later
    step(false, 5100); step(false, 5100 + kPlaySettleMs - 1);
    CHECK(began == 1);
    ownIndex = 12;
    step(false, 5100 + kPlaySettleMs);
    CHECK(began == 1);
    list.plays[1].nth = 3; ownIndex = 99;
    step(false, 6000); step(false, 6000 + kPlaySettleMs); step(false, 7000);
    CHECK(began == 2 && !ended);
    ownIndex = 12;  // and comes later still: not twice
    step(false, 7100); step(false, 7200);
    CHECK(began == 2 && ended == 1);
    list.count = 0;  // over there
    step(false, 7300);
    CHECK(ended == 2);
    list.count = 1; list.plays[0].nth = 4; possible = false;
    step(false, 8000); step(false, 9000); step(false, 9100);
    CHECK(began == 3);  // asked once
    list.plays[0].nth = 5; possible = true;
    step(false, 9200); step(false, 9600);
    loans.EndAll([&](int, const NodePlay&) { ++ended; });
    CHECK(began == 4 && ended == 3);
    loans.EndAll([&](int, const NodePlay&) { ++ended; });
    CHECK(ended == 3);
    list.count = kPlayMax;  // every place in turn, and all of them again
    for (uint32_t i = 0; i < kPlayMax; ++i) { list.plays[i] = list.plays[0]; list.plays[i].nth = uint16_t(10 + i); }
    began = ended = 0; ownIndex = 0; list.plays[0].node.index = 29;
    step(true, 10000);
    CHECK(began == int(kPlayMax));
    for (uint32_t i = 0; i < kPlayMax; ++i) list.plays[i].nth = uint16_t(100 + i);
    step(true, 10100);
    CHECK(began == 2 * int(kPlayMax) && ended == int(kPlayMax));
    NodesEvent aged = list;
    aged.plays[3].ageMs = 9; aged.frame = 77;
    CHECK(SamePlays(list, aged));
    aged.plays[3].marker = 1;
    CHECK(!SamePlays(list, aged));
}

PoseEvent PoseOf(uint32_t cine, uint32_t id, uint32_t frame, int16_t x, uint32_t count = 3) {
    PoseEvent p{74, cine, id, frame, count, {}};
    for (uint32_t i = 0; i < count; ++i) p.joints[i].values[9] = x;
    return p;
}
void Figures() {
    static FigureBook book;
    const auto tell = [](uint32_t id, uint32_t frame, uint32_t part, uint32_t bones, float at) {
        static FigureEvent e;
        e = {9, 1, frame, id, 526, uint16_t(bones), 0, uint8_t(part), 0, 0, {}, {}, {at, 0, 0}, {}};
        book.Add(5, e);
    };
    const FigureEvent* of[kFigureParts]{};
    uint32_t ids[FigureBook::kFigures];
    CHECK(!book.At(5, {9, 1}, 7, 100, of));
    tell(7, 10, 0, 90, 1); tell(7, 10, 1, 90, 1);
    CHECK(!book.At(5, {9, 1}, 7, 100, of));  // a third of him is still to come
    tell(7, 10, 2, 90, 1); tell(8, 10, 0, 30, 5);
    CHECK(book.At(5, {9, 1}, 7, 100, of) && of[0]->root[0] == 1 && of[2]->part == 2);
    CHECK(!book.At(5, {9, 1}, 7, 9, of) && !book.At(5, {9, 2}, 7, 100, of));
    CHECK(book.All(5, {9, 1}, ids) == 2 && book.All(5, {9, 2}, ids) == 0);
    tell(7, 13, 0, 90, 2); tell(7, 13, 1, 90, 2);
    CHECK(book.At(5, {9, 1}, 7, 100, of) && of[0]->root[0] == 1);  // the whole one before
    tell(7, 13, 2, 90, 2);
    CHECK(book.At(5, {9, 1}, 7, 12, of) && of[0]->root[0] == 1);
    CHECK(book.At(5, {9, 1}, 7, 13, of) && of[0]->root[0] == 2);
    tell(7, 20, 0, 0, 0);
    CHECK(book.At(5, {9, 1}, 7, 19, of) && !book.At(5, {9, 1}, 7, 20, of));
    tell(7, 3, 0, 30, 3);  // overtaken on the way
    CHECK(!book.At(5, {9, 1}, 7, 20, of));
    tell(7, 90, 0, 0, 0); tell(7, 3, 0, 30, 3);  // from the start again
    CHECK(book.At(5, {9, 1}, 7, 100, of) && of[0]->root[0] == 3);
    for (uint32_t frame = 11; frame < 2000; ++frame) tell(8, frame, 0, 30, float(frame));
    CHECK(book.At(5, {9, 1}, 8, 5000, of) && of[0]->root[0] == 1999);
    CHECK(!book.At(5, {9, 1}, 7, 100, of));  // the oldest made room
    FigureEvent other{9, 1, 50, 8, 526, 30, 0, 0, 0, 0, {}, {}, {44, 0, 0}, {}};
    book.Add(6, other);  // another friend acts in the same scene
    CHECK(book.At(5, {9, 1}, 8, 5000, of) && of[0]->root[0] == 1999 && book.At(6, {9, 1}, 8, 5000, of) && of[0]->root[0] == 44);
    book.Drop(5, {9, 1});
    CHECK(!book.All(5, {9, 1}, ids) && book.All(6, {9, 1}, ids) == 1);
    book.Clear();
    CHECK(!book.All(6, {9, 1}, ids));
}
void Poses() {
    const PoseEvent whole = PoseOf(4, 9, 1, 0), broken = PoseOf(4, 9, 30, 800);
    CHECK(PoseApart(whole.joints, broken.joints, 3) == 100);
    PoseEvent turned = whole;
    turned.joints[2].values[0] = 8192;  // the hinge of a door stays where it is
    CHECK(PoseApart(whole.joints, turned.joints, 3) == 50);

    PoseWatch swings;
    for (uint32_t t = 0; t < 3000; t += 100) { swings.See(PoseOf(4, 9, 0, int16_t(t % 200 / 4)).joints, 3, t); CHECK(swings.Due() == !t && !swings.rests(t)); swings.Told(); }
    PoseWatch rail;
    rail.See(whole.joints, 3, 1000);
    CHECK(rail.Due() && !rail.rests(1400));
    rail.Told();
    rail.See(whole.joints, 3, 1500);
    CHECK(!rail.Due() && rail.rests(1500));
    rail.See(whole.joints, 3, 1600);
    CHECK(!rail.Due());
    rail.See(broken.joints, 3, 1700);
    CHECK(rail.Due() && !rail.rests(1700));
    rail.Told();
    rail.Again();
    CHECK(rail.Due());
    const auto sway = [](PoseWatch& w, int16_t from, int16_t to, uint32_t now) {
        int said = 0;
        for (uint32_t t = 0; t < 20000; t += 100) { w.See(PoseOf(4, 9, 0, t / 100 % 2 ? to : from).joints, 3, now + t); if (w.Due()) { ++said; w.Told(); } }
        return said;
    };
    PoseWatch leaf = rail, bell = rail;
    CHECK(sway(leaf, 0, 40, 2000) <= 21 && !leaf.swings());
    CHECK(sway(leaf, 800, 840, 22000) >= 1 && !leaf.swings());  // blown to another place, and trembling on there
    CHECK(sway(bell, 0, 800, 2000) <= 40 && bell.swings());
    bell.See(whole.joints, 3, 30000);
    bell.See(whole.joints, 3, 30500);
    CHECK(!bell.swings() && !swings.swings());

    static PoseBook book;
    CHECK(!book.At({74, 4}, 1, 9, 1));
    book.Add(1, PoseOf(4, 9, 20, 1));
    book.Add(1, broken);
    book.Add(1, PoseOf(5, 9, 1, 7));
    CHECK(book.At({74, 4}, 1, 9, 1)->joints[0].values[9] == 1);
    CHECK(book.At({74, 4}, 1, 9, 29)->joints[0].values[9] == 1);
    CHECK(book.At({74, 4}, 1, 9, 30)->joints[0].values[9] == 800);
    CHECK(book.At({74, 5}, 1, 9, 30)->joints[0].values[9] == 7);
    CHECK(!book.At({74, 4}, 1, 8, 30));
    for (uint32_t f = 31; f < 60; ++f) book.Add(1, PoseOf(4, 9, f, int16_t(f)));
    CHECK(book.At({74, 4}, 1, 9, 59)->joints[0].values[9] == 59);
    CHECK(book.At({74, 4}, 1, 9, 0)->joints[0].values[9] == 1);
    book.Add(1, PoseOf(4, 9, 2, 3));  // the scene began again
    CHECK(book.At({74, 4}, 1, 9, 59)->joints[0].values[9] == 3);
    for (uint32_t id = 100; id < 400; ++id) book.Add(1, PoseOf(4, id, 1, 5));
    for (uint32_t f = 3; f < 900; ++f) book.Add(1, PoseOf(4, 9, f, int16_t(f)));  // only what moves makes room
    CHECK(book.At({74, 4}, 1, 100, 1) && book.At({74, 4}, 1, 399, 1));
    CHECK(book.At({74, 4}, 1, 9, 850)->joints[0].values[9] == 850 && !book.At({74, 4}, 1, 9, 1));
    book.Add(2, PoseOf(4, 9, 1, 77));  // another friend acts it too
    CHECK(book.At({74, 4}, 1, 9, 850)->joints[0].values[9] == 850 && book.At({74, 4}, 2, 9, 850)->joints[0].values[9] == 77);
    book.Drop({74, 4}, 1);
    CHECK(book.At({74, 4}, 2, 9, 850));
    CHECK(!book.At({74, 4}, 1, 9, 850) && book.At({74, 5}, 1, 9, 30));
}
// The acting player's Jonah is an actor there, so the friend's other one is a double.
static void NoDoubles() {
    const CrowdEvent there{9, 1, 3, 0, 24, {{201, 0, {0, 0, 0}}, {201, 1, {50, 0, 0}}, {656, 0, {9, 9, 9}}}};
    const CrowdOne here[] = {{201, 0, {500, 0, 0}}, {201, 0, {3, 0, 0}}, {526, 0, {0, 0, 0}}, {656, 0, {900, 0, 0}}, {201, 1, {0, 0, 0}}, {201, 1, {49, 0, 0}}};
    bool surplus[6];
    SurplusIn(here, 6, there, surplus);
    const bool wanted[] = {true, false, true, true, true, false};  // the only one of his kind stands far from where the other is
    CHECK(!memcmp(surplus, wanted, sizeof wanted));
    SurplusIn(here, 6, CrowdEvent{}, surplus);
    for (const bool s : surplus) CHECK(s);
    CrowdEvent later = there;
    later.frame = 30;
    later.people[0].at[0] = 10;
    CHECK(SameList(there, later));
    later.people[0].at[0] = 100;
    CHECK(!SameList(there, later));
    later = there;
    later.people[1].dead = 0;
    CHECK(!SameList(there, later));
}
int main(int argc, char** argv) {
    if (argc > 1) { NothingStaysHeldTogether(atoi(argv[1])); printf(failures ? "scene_test: FAILED\n" : "scene_test: ok\n"); return failures != 0; }  // more random rounds
    NoDoubles();
    BorrowedPieces();
    FewAtATime();
    OwnStoryGoesOn();
    Skin();
    Clothes();
    Looks();
    Picture();
    NetCatchesHer();
    BlackIsTakenOff();
    PictureByFrame();
    PiecesWaitForTheirFrame();
    LooksByFrame();
    ToldPerScene();
    Plays();
    Home();
    SavedMeanwhile();
    FloorFirst();
    ForcedStarts();
    Wall(); SeenBeforeConnecting(); ActorsRequestIsGone(); WhoHasSeenItAloneIsLeftOut(); RequestsThatCrossed();
    TogetherWithOneActor(); HerOwnScriptIsAsked(); MovingTheWatcherFiresItsTrigger(); ActorLeavesTheOthers();
    SeveralAskAtOnce(); AnotherStartDoesNotTakeTheWatcher(); ActorDiesBeforeTheScene(); MissedEndWhileAnotherAsks(); AskForASeenSceneMeanwhile();
    BothAskAtOnce(); TheDrawnOneActs(); LoadingIsNoAnswer(); TheDrawnOneIsLost(); DrawnDuringAWalkableEvent(); PlayingBeforeTheStart(); StartsAtOnce();
    ChainedScenesGoOn(); WaitsForAFriendWhoIsAway(); WaitsForAFriendWhoIsBehind(); AFriendWhoPassedItIsNotWaitedFor(); AnOlderSaveIsAskedAnew(); TwoDrawnAtOnce(); DrawnBeyondAGap(); AGapIsNoGoodbye(); AGapForgetsWhatWasPlayed(); ALockElsewhereReleasesNothing(); EveryAskerIsHeard(); AStartWithoutWaitingAsksHerScriptToo(); FriendAlreadyPlayedIt(); TwoDifferentScenes(); SameSpotTwoScenes();
    ActorDies(); ControlComesBack(); StartNeverFollowed(); AbandonedStartBecomesARequest();
    WatchersCopyRunsLonger(); SilenceDuringAScene(); SceneThatNeverRuns(); FourPlayers(); PositionsLag();
    WalkableEventLeavesTheFriendFree(); OtherScenesTakeTheFriend(); LockedActorKeepsTheFriendWatching();
    SceneAskedForDuringAWalkableEvent(); LockedEventStillHoldsTheNextScene(); SceneWaitsForAFriendInAnEvent(); SlowFollowerSeesTheNextScene();
    EventRightAfterASceneFreesTheFriend(); StaysFreeWhileTheEventEnds(); RunningEventIsNotHeldForALateFriend(); ActorLeavesWhileTheFreeFriendHolds(); FreeFriendIsShownTheSceneTheActorGetsInto();
    ChainThatIsNotShownGivesTheControlsBack(); AnswerToAnotherLeavesTheWatcher(); OldRequestDoesNotNameTheActor(); LockedFromTheStart(); DeathDuringAWalkableEvent(); GivenUpStartGivesTheControlsBack();
    EverySceneOfARow(); OwnScriptGoesOnInARow(); OwnScriptAsksAtTheEndOfItsCopy(); OwnScriptAheadInARow(); NextOfTheRowIsNotForHer(); RowGoesOnInAStruggle(); StruggleDoesNotHoldTheRowForEver(); AnswerAtTheEndOfHerCopy(); EventInARowGivesWay(); RowIsFull(); AnswerToAnotherLeavesTheRow(); RowIsBrokenOff(); GatheringWaitsInTheRow();
    SceneWithoutWaitingIsShown(); ScenesMissedAreOwed(); HeldSceneOfAScriptedMoveBegins();
    StoppedWorldWaitsWithTheScene(); SceneOfAnArrivalIsShown(); OpeningSceneDoesNotWait(); RopesAreMatched(); TwoActWithoutWaitingAndOneWatches(); SceneWithoutWaitingMeetsAGathering();
    SwitchOfTheLevel(); Poses(); Figures();
    FarBehind(); AheadOfTheActor();
    NothingStaysHeldAlone();
    NothingStaysHeldTogether();
    printf(failures ? "scene_test: FAILED\n" : "scene_test: ok\n");
    return failures != 0;
}

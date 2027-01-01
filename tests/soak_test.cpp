#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/scene.h"

// Random sessions of two to four games over a network that loses, delays and reorders, against the real link, world and
// scene code. Each session ends with a quiet time, after which everyone must agree. soak_test.exe <session> repeats one, <first> <last> a range.
using namespace coop;

static int failures;
static uint32_t session, g_seed;
#define CHECK(x) do { if (!(x)) { printf("session %u, line %d: %s\n", session, __LINE__, #x); ++failures; } } while (0)
static uint32_t Random(uint32_t below) { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) % below; }

constexpr float kEnemyAt[] = {0, 4000, 8000};

struct Net;
struct Machine {
    Net* net;
    int index;
    Peers peers;
    World world;
    SceneGate gate;
    PlayGap gap;
    Snapshot sample{};
    uint64_t savedAt = 0;
    LocalNpc npcs[64]{};
    size_t count = 0;
    uint32_t nextId, runUntil = 0, backAt = 0, aloneSince = 0, watchedAlone = 0, facingSince = 0;
    bool locked = false;
    enum { same, behind, passed } point = same;  // of her own story, towards any scene a friend waits with
    uint32_t story = 1, owedAt = 0;
    SceneKey owed{};  // that her own script asks for in a moment

    Machine(Net* n, int i);
    bool playing() const { return sample.flags & Playing; }
    bool dead() const { return sample.flags & Dead; }
    LocalNpc* Find(uint32_t id) { for (size_t i = 0; i < count; ++i) if (npcs[i].id == id) return &npcs[i]; return nullptr; }
    void Erase(uint32_t id) { if (auto* n = Find(id)) *n = npcs[--count]; }
    void Load();
    int Alive() const { int n = 0; for (size_t i = 0; i < count; ++i) n += npcs[i].hp > 0; return n; }
    void Engine();
    void Scenes();
    SceneInput Input();
};
struct Net {
    int players;
    uint32_t now = 100000, delay = 50, loss = 0;
    Machine m[4]{{this, 0}, {this, 1}, {this, 2}, {this, 3}};
    struct Item { int from, to, channel; uint32_t due; size_t size; uint8_t data[1200]; };
    Item* queue = new Item[4096];
    int count = 0;
    bool cut[4][4]{};
    uint32_t lastReliable[4][4]{};

    explicit Net(int n) : players(n) {}
    ~Net() { delete[] queue; }
    void Push(int from, uint64_t to, int channel, const void* data, size_t size) {
        const int target = int(to) - 1;
        if (target < 0 || target >= players || cut[from][target]) return;
        if (channel != 9 && loss && Random(100) < loss) return;
        CHECK(count < 4096 && size <= sizeof queue->data);
        if (count == 4096) return;
        Item& item = queue[count++];
        item.from = from; item.to = target; item.channel = channel; item.size = size;
        item.due = now + delay + (channel == 9 ? 0 : Random(delay + 1));
        if (channel == 9) {  // reliable and in order
            uint32_t& last = lastReliable[from][target];
            if (int32_t(item.due - last) < 0) item.due = last;
            last = item.due;
        }
        memcpy(item.data, data, size);
    }
    void Deliver(const Item& item) {
        Machine& to = m[item.to];
        const uint64_t from = uint64_t(item.from + 1);
        EventMessage e;
        if (item.channel == 7) to.peers.Receive(from, item.data, item.size, now);
        else if (item.channel == 10) to.world.ReceiveNpcs(to.peers, from, item.data, item.size, now);
        else if (to.world.ReceiveEvent(to.peers, from, item.data, item.size, now, e)) {
            if (e.type == EventType::scene) to.gate.Receive(from, e.scene, now);
            if (e.type == EventType::reloaded) to.gate.PeerReloaded(from);
        }
    }
    void Run(uint32_t ms) {
        for (uint32_t t = 0; t < ms; t += 50) {
            now += 50;
            for (int i = 0; i < players; ++i) {
                Machine& a = m[i];
                if (a.backAt && int32_t(now - a.backAt) >= 0) a.Load();
                a.peers.Tick(now, false, a.sample);
                while (Link* link = a.peers.Ringing()) link->Accept(now);
                a.world.Tick(now, a.peers, a.sample, a.savedAt);
                if (a.playing() && !a.dead() && !(a.sample.flags & Paused)) a.Engine();
                a.Scenes();
            }
            const int n = count;
            int kept = 0;
            for (int i = 0; i < n; ++i) {
                if (int32_t(now - queue[i].due) >= 0) Deliver(queue[i]);
                else { if (kept != i) queue[kept] = queue[i]; ++kept; }
            }
            for (int i = n; i < count; ++i) queue[kept++] = queue[i];  // sent while delivering
            count = kept;
        }
    }
    void Link2(int a, int b) { cut[a][b] = cut[b][a] = false; m[a].peers.Call(uint64_t(b + 1), now); }
};
static void SendLink(void* ctx, uint64_t to, const Packet& p) { auto* a = static_cast<Machine*>(ctx); a->net->Push(a->index, to, 7, &p, sizeof p); }
static void SendWorld(void* ctx, uint64_t to, Lane lane, const void* data, size_t size) {
    auto* a = static_cast<Machine*>(ctx);
    a->net->Push(a->index, to, lane == Lane::npcs ? 10 : 9, data, size);
}
Machine::Machine(Net* n, int i) : net(n), index(i), peers(SendLink, this), world(SendWorld, this), nextId(1000 * uint32_t(i + 1)) {
    world.SetSelf(uint64_t(i + 1));
    gate.SetSelf(uint64_t(i + 1));
}
void Machine::Load() {
    backAt = 0;
    sample = {};
    sample.flags = Playing | Checkpoint;
    sample.instance = 7;
    sample.checkpoint = 1;
    sample.unit = 1;
    owedAt = 0;
    strcpy(sample.area, "forest");
    count = 0;
    runUntil = 0;
    for (float x : kEnemyAt) { npcs[count++] = {nextId, 300, {x, 0, 0}, 0, 100, 0x800}; ++nextId; }
}
void Machine::Engine() {
    static NpcOrders o;
    o.driveCount = o.healthCount = o.killCount = o.removalCount = o.birthCount = o.eventCount = o.offerCount = 0;
    world.Step(net->now, peers, sample.position, npcs, count, o);
    for (size_t i = 0; i < o.driveCount; ++i) if (auto* n = Find(o.drives[i].local)) memcpy(n->position, o.drives[i].position, sizeof n->position);
    for (size_t i = 0; i < o.healthCount; ++i) if (auto* n = Find(o.healths[i].local)) n->hp = o.healths[i].hp;
    for (size_t i = 0; i < o.killCount; ++i) if (auto* n = Find(o.kills[i])) n->hp = -1;
    for (size_t i = 0; i < o.removalCount; ++i) Erase(o.removals[i]);
    for (size_t i = 0; i < o.birthCount; ++i) {
        if (count == 64) { CHECK(!"too many enemies"); return; }
        const auto& b = o.births[i];
        npcs[count++] = {nextId, b.object, {b.position[0], b.position[1], b.position[2]}, b.yaw, b.hp, 0x800};
        world.book().Born(b.key, nextId++, net->now);
    }
}
SceneInput Machine::Input() {
    SceneInput in{};
    in.now = net->now;
    in.playing = playing();
    in.dead = dead();
    in.running = int32_t(runUntil - net->now) > 0;
    in.locked = locked;
    if (gate.engaged()) in.cast = gate.scene().cine == 1 ? Cast::open : Cast::taken;  // one of them leaves the players free
    memcpy(in.position, sample.position, sizeof in.position);
    in.story = story;
    in.chance = Random(1000);
    UnitOrigins origins;
    origins.count = 1;
    origins.units[0] = {1, {0, 0, 0}};
    SeeFriends(peers, sample, origins, in);
    return in;
}
void Machine::Scenes() {
    static SceneOrders o;
    const SceneInput in = Input();
    if (gap.Left(in.playing, in.now)) gate.Reset();
    if (owedAt && int32_t(net->now - owedAt) >= 0) {
        owedAt = 0;
        if (in.playing && !in.dead && !gate.Ask(owed, false, in)) runUntil = net->now + 3000;
    }
    gate.Update(in, o);
    if (o.own) {
        gate.OwnAnswer(o.ownKey, point == same ? Own::fired : point == passed ? Own::passed : Own::refused);
        if (point == same) { owed = o.ownKey; owedAt = net->now + 100; }
    }
    if (o.releaseCount || o.direct) runUntil = net->now + 3000;
    if (o.move) memcpy(sample.position, o.to, sizeof o.to);
    if (o.die && playing()) sample.flags |= Dead;
    for (size_t i = 0; i < o.sendCount; ++i) world.SendToAll(peers, o.send[i]);
    if (in.dead) gate.Reset();
    // At any moment: nobody waits when nobody is linked, or is stuck in a scene of someone who is not there. Two held scenes
    // start one after the other.
    bool someone = false, actor = false;
    for (const auto& f : in.friends) { someone |= f.id != 0; actor |= f.id && f.id == gate.follows(); }
    const bool follows = gate.follows() && net->m[gate.follows() - 1].gate.acting();
    if (!gate.holding() || someone || follows || in.running || gate.acting() || !in.playing || in.dead) aloneSince = net->now;
    if (!gate.follows() || actor) watchedAlone = net->now;
    CHECK(net->now - aloneSince <= 2000);
    CHECK(net->now - watchedAlone <= 1000);
    const uint64_t actorId = gate.follows();
    if (!actorId || net->m[actorId - 1].gate.follows() != uint64_t(index + 1) || in.running || net->m[actorId - 1].gate.loose()) facingSince = net->now;
    CHECK(net->now - facingSince <= 1000);  // two who wait for each other; each may be shown the scene of the other that it missed
}

static void Session(int players) {
    Net* net = new Net(players);
    Net& n = *net;
    for (int i = 0; i < players; ++i) n.m[i].Load();
    for (int i = 0; i < players; ++i) for (int j = i + 1; j < players; ++j) n.Link2(i, j);
    n.Run(2000);
    for (int step = 0; step < 25; ++step) {
        const int i = int(Random(uint32_t(players))), j = (i + 1 + int(Random(uint32_t(players - 1)))) % players;
        Machine& a = n.m[i];
        const bool up = a.playing() && !a.dead();
        switch (Random(15)) {
        case 0: case 1:
            if (up && a.count) { auto& npc = a.npcs[Random(uint32_t(a.count))]; if (npc.hp > 0) npc.hp -= int(10 + Random(60)); if (npc.hp <= 0) npc.hp = -1; }
            break;
        case 2: a.sample.position[0] = up ? float(Random(3)) * 30.f : 0; break;
        case 3: if (up) a.sample.position[0] = 3000; break;
        case 4: {  // sometimes every script that can asks in the same moment
            const SceneKey key{49, Random(3)};
            const bool all = Random(2) != 0;
            for (int k = 0; k < players; ++k) {
                Machine& m = n.m[k];
                if ((k == i || all) && m.playing() && !m.dead() && !m.gate.Ask(key, false, m.Input())) m.runUntil = n.now + 3000;
            }
            break;
        }
        case 5: if (a.playing() && !a.backAt) { a.sample.flags |= Dead; a.backAt = 0; } break;
        case 6: if (!a.backAt) { a.sample = {}; a.count = 0; a.backAt = n.now + 1000 + Random(2000); } break;
        case 7: n.cut[i][j] = n.cut[j][i] = true; break;
        case 8: n.Link2(i, j); break;
        case 10: if (up) a.sample.flags ^= Paused; break;
        case 11: if (up) ++a.savedAt; break;
        case 12: a.locked = !a.locked; break;
        case 13: a.point = Random(3) == 0 ? Machine::behind : Random(4) == 0 ? Machine::passed : Machine::same; break;
        case 14: ++a.story; break;
        case 9: n.loss = Random(4) * 10; n.delay = Random(4) * 80; break;
        }
        n.Run(200 + Random(2500));
    }
    for (int i = 0; i < players; ++i) n.m[i].sample.flags &= ~uint32_t(Paused);
    n.loss = 0;
    n.delay = 50;
    for (int round = 0; round < 3; ++round) {
        for (int i = 0; i < players; ++i) if (!n.m[i].playing() || n.m[i].dead()) { n.m[i].sample = {}; n.m[i].count = 0; n.m[i].backAt = n.now + 1500; }
        for (int i = 0; i < players; ++i) for (int j = i + 1; j < players; ++j) if (n.m[i].peers.connected() < players - 1) n.Link2(i, j);
        n.Run(8000);
    }
    // Linked, alive, and at the same point of the story: whatever still waits starts within ten seconds of everyone's coming.
    for (int i = 0; i < players; ++i) { n.m[i].point = Machine::same; ++n.m[i].story; n.m[i].locked = false; }
    for (int visit = 0; visit < 16; ++visit) {
        int holder = -1;
        for (int i = 0; i < players; ++i) if (n.m[i].gate.holding()) holder = i;
        if (holder < 0) break;
        const SceneKey key = n.m[holder].gate.key();
        float spot[3];
        memcpy(spot, n.m[holder].gate.spot(), sizeof spot);
        n.Run(8000);  // a scene of before comes to its end
        for (int i = 0; i < players; ++i) memcpy(n.m[i].sample.position, spot, sizeof spot);
        const auto held = [&] { const auto& g = n.m[holder].gate; return g.holding() && g.key() == key; };
        for (uint32_t idle = 0; held() && idle <= 10000;) {
            n.Run(50);
            idle += 50;
            for (int i = 0; i < players; ++i) if (n.m[i].gate.engaged()) idle = 0;  // another scene goes first
        }
        CHECK(!held());
        CHECK(visit < 15);
    }
    for (int i = 0; i < players; ++i) n.m[i].sample.position[0] = 3500.f + 300.f * float(i);  // too far apart for a scene, near enough to create any enemy
    n.Run(12000);
    int deciding = 0, decider = 0;
    for (int i = 0; i < players; ++i) {
        CHECK(n.m[i].peers.connected() == players - 1);
        if (n.m[i].world.claim().deciding()) { ++deciding; decider = i; }
    }
    CHECK(deciding == 1);
    const Machine& d = n.m[decider];
    CHECK(d.Alive() <= int(sizeof kEnemyAt / sizeof *kEnemyAt));
    for (int i = 0; i < players; ++i) {
        Machine& a = n.m[i];
        CHECK(a.Alive() == d.Alive());
        for (size_t k = 0; i != decider && k < a.count; ++k) {
            if (a.npcs[k].hp <= 0) continue;
            const uint32_t shared = a.world.book().SharedOf(a.npcs[k].id);
            const LocalNpc* other = nullptr;
            for (size_t q = 0; q < d.count; ++q) if (d.npcs[q].id == shared) other = &d.npcs[q];
            CHECK(other && other->hp == a.npcs[k].hp);
        }
        CHECK(!a.gate.watching());
    }
    // Everyone else goes: what still waits has to start.
    for (int i = 0; i < players; ++i) for (int j = 0; j < players; ++j) n.cut[i][j] = i != j;
    n.Run(20000);
    for (int i = 0; i < players; ++i) CHECK(!n.m[i].gate.holding() && !n.m[i].gate.watching() && !n.m[i].gate.acting());
    delete net;
}

int main(int argc, char** argv) {
    const uint32_t first = argc > 1 ? uint32_t(atoi(argv[1])) : 1, last = argc > 2 ? uint32_t(atoi(argv[2])) : argc > 1 ? first : 2000;
    for (session = first; session <= last && failures < 10; ++session) {
        g_seed = session * 7919;
        Session(2 + int(session % 3));
    }
    printf(failures ? "soak_test: FAILED\n" : "soak_test: ok\n");
    return failures != 0;
}

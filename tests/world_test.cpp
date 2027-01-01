#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "core/gear_loan.h"
#include "core/world.h"

using namespace coop;
static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static NpcEntry Entry(uint32_t id, uint32_t object, float x, int hp = 100) {
    return {id, object, {x, 0, 0}, 0, hp, 0x800, 0, 0};
}
static LocalNpc Npc(uint32_t id, uint32_t object, float x, int hp = 100) { return {id, object, {x, 0, 0}, 0, hp, 0x800}; }

struct Net;
struct Machine {
    Net* net;
    int index;
    Peers peers;
    World world;
    LocalNpc npcs[64]{};
    size_t count = 0;
    uint32_t nextId;
    Snapshot sample{};
    uint64_t savedAt = 0;
    bool canCreate = true, bornDead = false;
    int reloadsHeard = 0;
    int kills = 0, births = 0, removals = 0, itemEvents = 0, damageSent = 0;

    Machine(Net* n, int i);
    uint32_t Add(uint32_t object, float x, int hp = 100) { npcs[count++] = Npc(nextId, object, x, hp); return nextId++; }
    LocalNpc* Find(uint32_t id) { for (size_t i = 0; i < count; ++i) if (npcs[i].id == id) return &npcs[i]; return nullptr; }
    void Erase(uint32_t id) { for (size_t i = 0; i < count; ++i) if (npcs[i].id == id) { npcs[i] = npcs[--count]; return; } }
    int Alive(uint32_t object = 0) { int n = 0; for (size_t i = 0; i < count; ++i) n += npcs[i].hp > 0 && (!object || npcs[i].object == object); return n; }
    void Engine(uint32_t now);
};
struct Net {
    Machine machines[4]{{this, 0}, {this, 1}, {this, 2}, {this, 3}};
    struct Item { int from, to; int channel; size_t size; uint8_t data[1200]; uint32_t due; } queue[2048];
    int count = 0, lossEvery = 0, sent = 0;
    uint32_t now = 100000, delay = 0;
    int players = 2;
    bool cut = false, stalls = false, pairCut[4][4]{};

    void Push(int from, uint64_t to, int channel, const void* data, size_t size) {
        const bool held = cut && stalls && channel == 9;  // a stall: what is reliable comes afterwards
        if ((cut && !held) || pairCut[from][to - 1]) return;
        CHECK(count < 2048 && size <= 1200);
        if (channel == 10 && lossEvery && ++sent % lossEvery == 0) return;
        Item& item = queue[count++];
        item = {from, int(to) - 1, channel, size, {}, held ? now + 1000000 : now + delay};
        if (channel == 9)  // reliable messages keep their order
            for (int i = 0; i < count - 1; ++i)
                if (queue[i].channel == 9 && queue[i].from == from && queue[i].to == item.to && int32_t(queue[i].due - item.due) > 0) item.due = queue[i].due;
        memcpy(item.data, data, size);
    }
    void EndStall(uint32_t ms) {
        cut = false;
        for (int i = 0; i < count; ++i) if (int32_t(queue[i].due - now) > 500000) queue[i].due = now + ms + 150;  // after all sent before the stall
    }
    void Run(uint32_t ms) {
        for (uint32_t t = 0; t < ms; t += 50) {
            now += 50;
            for (int i = 0; i < players; ++i) {
                Machine& m = machines[i];
                m.peers.Tick(now, false, m.sample);
                m.world.Tick(now, m.peers, m.sample, m.savedAt);
                if ((m.sample.flags & Playing) && !(m.sample.flags & (Dead | Paused))) m.Engine(now);
            }
            const int n = count;
            int kept = 0;
            for (int i = 0; i < n; ++i) {
                const Item item = queue[i];
                if (int32_t(now - item.due) < 0) { queue[kept++] = item; continue; }
                if (item.to >= players) continue;
                Machine& m = machines[item.to];
                EventMessage e;
                if (item.channel == 7) m.peers.Receive(item.from + 1, item.data, item.size, now);
                else if (item.channel == 10) m.world.ReceiveNpcs(m.peers, item.from + 1, item.data, item.size, now);
                else if (m.world.ReceiveEvent(m.peers, item.from + 1, item.data, item.size, now, e)) ++(e.type == EventType::reloaded ? m.reloadsHeard : m.itemEvents);
            }
            memmove(queue + kept, queue + n, (count - n) * sizeof *queue);
            count -= n - kept;
        }
    }
    void Connect(int n) {
        players = n;
        for (int i = 0; i < n; ++i) {
            machines[i].world.SetSelf(i + 1);
            for (int j = i + 1; j < n; ++j) machines[i].peers.Call(j + 1, now);
        }
        Run(100);
        for (int i = 0; i < n; ++i) while (Link* link = machines[i].peers.Ringing()) link->Accept(now);
        Run(300);
        for (int i = 0; i < n; ++i) CHECK(machines[i].peers.connected() == n - 1);
    }
    void Play(int i, const char* area = "forest", int checkpoint = 1) {
        Snapshot& s = machines[i].sample;
        s = {};
        s.flags = Playing | Checkpoint;
        s.instance = 7;
        s.checkpoint = checkpoint;
        strcpy(s.area, area);
    }
    void Reload(int i) {
        machines[i].sample = {};
        machines[i].count = 0;
        Run(1000);
        Play(i);
    }
};
static void SendLink(void* ctx, uint64_t to, const Packet& packet) {
    auto* m = static_cast<Machine*>(ctx);
    m->net->Push(m->index, to, 7, &packet, sizeof packet);
}
static void SendWorld(void* ctx, uint64_t to, Lane lane, const void* data, size_t size) {
    auto* m = static_cast<Machine*>(ctx);
    m->net->Push(m->index, to, lane == Lane::npcs ? 10 : 9, data, size);
}
Machine::Machine(Net* n, int i) : net(n), index(i), peers(SendLink, this), world(SendWorld, this), nextId(1000 * (i + 1)) {}
void Machine::Engine(uint32_t now) {
    static NpcOrders orders;
    orders.driveCount = orders.healthCount = orders.killCount = orders.removalCount = orders.birthCount = orders.eventCount = orders.offerCount = 0;
    const float lara[3]{};
    world.Step(now, peers, lara, npcs, count, orders);
    for (size_t i = 0; i < orders.eventCount; ++i) damageSent += orders.events[i].type == EventType::damage;
    for (size_t i = 0; i < orders.driveCount; ++i)
        if (LocalNpc* n = Find(orders.drives[i].local)) memcpy(n->position, orders.drives[i].position, sizeof n->position);
    for (size_t i = 0; i < orders.healthCount; ++i) {
        CHECK(orders.healths[i].hp > 0);  // a death has to go through a kill order
        if (LocalNpc* n = Find(orders.healths[i].local)) n->hp = orders.healths[i].hp;
    }
    for (size_t i = 0; i < orders.killCount; ++i) if (LocalNpc* n = Find(orders.kills[i])) { n->hp = -1; ++kills; }
    for (size_t i = 0; i < orders.removalCount; ++i) { Erase(orders.removals[i]); ++removals; }
    for (size_t i = 0; i < orders.birthCount; ++i) {
        const auto& b = orders.births[i];
        if (canCreate) ++births;
        world.book().Born(b.key, canCreate ? Add(b.object, b.position[0], bornDead ? -1 : b.hp) : 0, now);
    }
}
static Net& Fresh(int players) {
    static Net* net;
    delete net;
    net = new Net;
    net->Connect(players);
    for (int i = 0; i < players; ++i) net->Play(i);
    return *net;
}

static void NpcWire() {
    NpcEntry e[2] = {Entry(5, 300, 1), Entry(6, 301, 2)};
    NpcMessage m, out;
    const size_t n = EncodeNpcs(NpcKind::list, 9, 3, 0, 1, e, 2, nullptr, m);
    CHECK(n == kNpcHeader + 80 && kNpcHeader == 52 && DecodeNpcs(&m, n, out) && out.count == 2 && out.entries[1].id == 6 && out.sequence == 3);
    CHECK(EncodeNpcs(NpcKind::list, 0, 3, 0, 1, e, 2, nullptr, out) == 0);
    CHECK(EncodeNpcs(NpcKind::list, 9, 3, 1, 1, e, 2, nullptr, out) == 0);
    CHECK(EncodeNpcs(NpcKind::list, 9, 3, 0, 1, e, kNpcPerPart + 1, nullptr, out) == 0);
    const size_t empty = EncodeNpcs(NpcKind::list, 9, 3, 0, 1, nullptr, 0, nullptr, out);
    NpcMessage copy;
    CHECK(empty == kNpcHeader && DecodeNpcs(&out, empty, copy) && copy.count == 0);
    CHECK(!DecodeNpcs(&m, n - 1, out) && !DecodeNpcs(&m, n + 1, out) && !DecodeNpcs(nullptr, n, out) && !DecodeNpcs(&m, 3, out));
#define BAD(change) do { NpcMessage b = m; change; CHECK(!DecodeNpcs(&b, n, out)); } while (0)
    BAD(b.magic ^= 1);
    BAD(b.protocol = 4);
    BAD(b.kind = NpcKind(3));
    BAD(b.kind = NpcKind(0));
    BAD(b.parts = 0);
    BAD(b.parts = kNpcParts + 1);
    BAD(b.part = 1);
    BAD(b.count = 1);
    BAD(b.count = 200);
    BAD(b.area = 0);
    BAD(b.entries[1].id = 0);
    BAD(b.entries[1].id = 0x80000000u);
    BAD(b.entries[1].object = 0);
    BAD(b.entries[1].object = 0x10000);
    BAD(b.entries[1].position[2] = NAN);
    BAD(b.entries[1].position[0] = 1e9f);
    BAD(b.entries[1].yaw = INFINITY);
    BAD(b.entries[1].flags = 0x10000);
    BAD(b.entries[1].originId = 4);
    BAD(b.entries[1].originPeer = 4);
#undef BAD
}

static bool Valid(EventMessage m, int extra = 0) {
    EventMessage out;
    const size_t n = EncodeEvent(m);
    return n && DecodeEvent(&m, n + extra, out) && out.type == m.type;
}
static void EventWire() {
    EventMessage m{};
    m.type = EventType::damage;
    m.damage = {5, 10, 0, 7};
    CHECK(Valid(m) && !Valid(m, 1) && !Valid(m, -1));
    { EventMessage b = m, out; const size_t n = EncodeEvent(b);
      b.magic ^= 1; CHECK(!DecodeEvent(&b, n, out)); b.magic ^= 1;
      b.protocol = 4; CHECK(!DecodeEvent(&b, n, out)); b.protocol = kProtocol;
      b.reserved = 1; CHECK(!DecodeEvent(&b, n, out)); b.reserved = 0;
      CHECK(DecodeEvent(&b, n, out)); CHECK(!DecodeEvent(nullptr, n, out)); }
#define BAD(change) do { EventMessage b = m; change; CHECK(!Valid(b)); } while (0)
    BAD(b.type = EventType(0));
    BAD(b.type = EventType(200));
    BAD(b.damage.id = 0);
    BAD(b.damage.id = 0x80000000u);
    BAD(b.damage.amount = -1);
    BAD(b.damage.amount = 20000000);
    BAD(b.damage.amount = 0);
    BAD(b.damage.killed = 2);
    m = {}; m.type = EventType::death; m.death = {5, 300, {1, 2, 3}, 9, 0, 0, 0};
    CHECK(Valid(m));
    BAD(b.death.id = 0);
    BAD(b.death.object = 0);
    BAD(b.death.object = 0x10000);
    BAD(b.death.position[1] = NAN);
    BAD(b.death.area = 0);
    BAD(b.death.again = 2);
    BAD(b.death.open = 2);
    m = {}; m.type = EventType::alive; m.alive = {5};
    CHECK(Valid(m));
    BAD(b.alive.id = 0);
    BAD(b.alive.id = 0x80000000u);
    m = {}; m.type = EventType::item; m.item = {15, 14};
    CHECK(Valid(m));
    BAD(b.item.object = 0);
    BAD(b.item.object = 0x10000);
    BAD(b.item.type = 4);
    BAD(b.item.type = 99);
    m = {}; m.type = EventType::trait; m.trait = {255};
    CHECK(Valid(m));
    BAD(b.trait.id = 256);
    m = {}; m.type = EventType::scene; m.scene = {49, 2, ScenePhase::request, {1, 2, 3}, 1, 0, 0};
    CHECK(Valid(m));
    BAD(b.scene.unit = 0x10000);
    BAD(b.scene.cine = 0x10000);
    BAD(b.scene.position[0] = INFINITY);
    BAD(b.scene.locked = 2);
    m.scene.actor = 0x1100001234567890ull;
    { EventMessage b = m, out; const size_t n = EncodeEvent(b);
      CHECK(DecodeEvent(&b, n, out) && out.scene.actor == 0x1100001234567890ull); }
    BAD(b.scene.reserved = 1);
    m = {}; m.type = EventType::input; m.input.count = 2; m.input.entries[1] = {208, 1, 1.f, {0, 1, 0}};
    CHECK(Valid(m) && !Valid(m, 20));
    BAD(b.input.count = kInputMax + 1);
    BAD(b.input.entries[1].action = kActionCount);
    BAD(b.input.entries[1].down = 4);
    BAD(b.input.entries[1].analog = NAN);
    BAD(b.input.entries[1].direction[2] = 1e6f);
    m.input.count = 0;
    CHECK(Valid(m));
    m = {}; m.type = EventType::looks; m.looks = {49, 2, 2, 0, 812, {{10831, 271, 0, 0x310e01481001, {9, 0}, 1, 1, {}, {{4096, 0, 65535}}}, {kLaraLook, 5, 1, 0, {}, 0, 0, {}, {}}}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 2 * 48 && !Valid(m, 16) && !Valid(m, -16));
    BAD(b.looks.count = 0);
    BAD(b.looks.count = kLookMax + 1);
    BAD(b.looks.unit = 0x10000);
    BAD(b.looks.cine = 0x10000);
    BAD(b.looks.sceneVersion = 2);
    BAD(b.looks.frame = 0x80000000);
    BAD(b.looks.entries[1].reserved[3] = 1);
    BAD(b.looks.entries[1].evenSkin = 2);
    BAD(b.looks.entries[1].coloured = 2);
    BAD(b.looks.entries[1].id = 0x80000000);
    BAD(b.looks.entries[1].object = 0);
    m.looks.count = kLookMax;
    for (auto& e : m.looks.entries) e = {1, 1, 0, ~0ull, {}, 0, 0, {}, {}};
    CHECK(Valid(m));
    m = {}; m.type = EventType::swaps; m.swaps = {49, 2, 0, 0, {}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16);
    m.swaps.count = 2; m.swaps.entries[0] = {10831, 2376, 2383}; m.swaps.entries[1] = {kLaraLook, 7, 8};
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 2 * 12 && !Valid(m, -12) && !Valid(m, 12));
    BAD(b.swaps.count = kSwapMax + 1);
    BAD(b.swaps.unit = 0x10000);
    BAD(b.swaps.cine = 0x10000);
    BAD(b.swaps.frame = 0x80000000);
    BAD(b.swaps.entries[1].id = 0x80000000);
    BAD(b.swaps.entries[1].from = 0);
    BAD(b.swaps.entries[1].to = 0);
    BAD(b.swaps.entries[1].to = 7);  // no change
    BAD((b.swaps.entries[1] = {10831, 2376, 9}));  // the same one twice
    m = {}; m.type = EventType::pieces;
    CHECK(Valid(m) && EventSize(m) == 8 + 16);
    m.pieces.unit = 52; m.pieces.frame = 24; m.pieces.count = 2; m.pieces.units[0] = {49, {{1, 2, 3, 4}}}; m.pieces.units[1] = {113, {}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 2 * 20 && !Valid(m, -20));
    BAD(b.pieces.unit = 0x10000);
    BAD(b.pieces.cine = 0x10000);
    BAD(b.pieces.frame = 0x80000000);
    BAD(b.pieces.count = kUnitMax + 1);
    BAD(b.pieces.units[1].unit = 0x10000);
    BAD(b.pieces.units[1].unit = 49);  // twice
    m = {}; m.type = EventType::things; m.things = {67, 0, 2, 24, {{67, 669, 40, 0}, {68, 32, 0, 0}}, {5}};
    CHECK(WordsOf(m.things) == 21 + 2 + 1);
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 8 * kUnitMax + 24 * 4 && !Valid(m, -4) && !Valid(m, 4));
    BAD(b.things.count = 0);
    BAD(b.things.count = 1);  // more units than it says
    BAD(b.things.count = kUnitMax + 1);
    BAD(b.things.count = 0x7fffffff; for (uint32_t i = 2; i < kUnitMax; ++i) b.things.units[i].unit = uint16_t(100 + i));  // every place is taken
    BAD(b.things.unit = 0x10000);
    BAD(b.things.cine = 0x10000);
    BAD(b.things.frame = 0x80000000);
    BAD(b.things.units[1].unit = 67);  // twice
    BAD(b.things.units[1].reserved = 1);
    m.things.units[0].placed = 32 * (kThingWords - 3); m.things.units[0].groups = 64;
    CHECK(Valid(m) && EventSize(m) == sizeof(ThingsEvent) + 8);
    BAD(b.things.units[1].groups = 1);  // no room
    m = {}; m.type = EventType::crowd; m.crowd = {9, 1, 2, 0, 24, {{526, 0, {1, 2, 3}}, {526, 1, {4, 5, 6}}}};
    CHECK(EventSize(m) == 8 + 16 + 2 * 10);
    CHECK(Valid(m));
    BAD(b.crowd.count = kCrowdMax + 1);
    BAD(b.crowd.people[0].object = 0);
    BAD(b.crowd.tooMany = 1);
    BAD(b.crowd.people[1].dead = 2);
    BAD(b.crowd.unit = 0x10000);
    BAD(b.crowd.frame = 0x80000000);
    m = {}; m.type = EventType::figure; m.figure = {9, 1, 24, 77, 526, 90, 0, 2, 0, 0, {4, 0}, {}, {1, 2, 3}, {{{8192}}}};
    CHECK(Valid(m) && EventSize(m) == 8 + 68 + 10 * 24 && !Valid(m, -1));
    BAD(b.figure.part = 3);
    BAD(b.figure.bones = 1);
    BAD(b.figure.bones = kSkinBones + 1);
    BAD(b.figure.id = 0);
    BAD(b.figure.object = 0);
    BAD(b.figure.dead = 2);
    BAD(b.figure.coloured = 2);
    BAD(b.figure.root[1] = NAN);
    BAD(b.figure.unit = 0x10000);
    BAD(b.figure.frame = 0x80000000);
    m.figure.bones = 0; m.figure.part = 0;
    CHECK(Valid(m) && EventSize(m) == 8 + 68);
    m = {}; m.type = EventType::ropes; m.ropes = {74, 4, 2, 24, {{{1, 2, 3}, {4, 5, 6}, 2.5f, 100, 7}, {{9, 9, 9}, {8, 8, 8}, 3, 50, 0}}};
    CHECK(Valid(m) && EventSize(m) == 24 + 2 * 36 && !Valid(m, -1));
    BAD(b.ropes.count = kRopeMax + 1);
    BAD(b.ropes.ropes[0].from[1] = NAN);
    BAD(b.ropes.ropes[1].to[2] = INFINITY);
    BAD(b.ropes.ropes[1].thick = 0);
    BAD(b.ropes.ropes[1].length = -1);
    BAD(b.ropes.unit = 0x10000);
    BAD(b.ropes.frame = 0x80000000);
    m = {}; m.type = EventType::pose; m.pose = {74, 4, 9, 24, 3, {{{8192, 0, 0, 0, 8192, 0, 0, 0, 8192, 1, 2, 3}}}};
    CHECK(Valid(m) && EventSize(m) == 8 + 20 + 3 * 24 && !Valid(m, -1));
    BAD(b.pose.count = kJointMax + 1);
    BAD(b.pose.count = 1);
    BAD(b.pose.id = 0);
    BAD(b.pose.unit = 0x10000);
    BAD(b.pose.frame = 0x80000000);
    m = {}; m.type = EventType::places; m.places = {74, 4, 2, 24, {{36011, {1, 2, 3}, {0, 0, 1}, 0}, {7, {}, {}, 1}}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 2 * 32 && !Valid(m, -4) && !Valid(m, 4));
    BAD(b.places.count = kPlaceMax + 1);
    BAD(b.places.places[1].id = 0);
    BAD(b.places.places[1].id = 36011);  // twice
    BAD(b.places.places[1].roams = 3);
    BAD(b.places.places[0].at[2] = NAN);
    BAD(b.places.places[0].turn[0] = INFINITY);
    BAD(b.places.unit = 0x10000);
    BAD(b.places.cine = 0x10000);
    BAD(b.places.frame = 0x80000000);
    m = {}; m.type = EventType::links; m.links = {74, 4, 2, 24, {{14333, 10809, 1, 0, {}, {}, {}, {{8192, 0, 0, 0, 8192, 0, 0, 0, 8192, 536, -904, 448}}}, {14334, 10809, 1, 0xffff, {}, {}, {}, {}}}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 2 * 40 && !Valid(m, -4) && !Valid(m, 4));
    BAD(b.links.count = kLinkMax + 1);
    BAD(b.links.things[1].id = 0);
    BAD(b.links.things[1].id = 14333);  // twice
    BAD(b.links.things[1].reserved[1] = 1);
    BAD(b.links.things[1].holder = 0);
    BAD(b.links.things[1].at = 0xffff);
    BAD(b.links.things[1].by = 0xfffe);
    BAD(b.links.things[1].atKind = LinkKind(3));
    BAD(b.links.things[1].byKind = LinkKind(3));
    BAD(b.links.unit = 0x10000);
    BAD(b.links.cine = 0x10000);
    BAD(b.links.frame = 0x80000000);
    m = {}; m.type = EventType::parts; m.parts = {74, 4, 0, 0, 24, {}, {}};
    Hides(m.parts, 36011, 1ull << 32); Hides(m.parts, 7, 0x100f); Hides(m.parts, 7, 1); Hides(m.parts, 8, 0);
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 64 * 8 + 2 * 4 && !Valid(m, -4) && !Valid(m, 4));
    BAD(b.parts.count = kPartsMax + 1);
    BAD(b.parts.things[1] = 1u << kPartsIdBits);
    BAD(b.parts.things[1] = 1u << kPartsIdBits | 36011);  // twice
    BAD(b.parts.things[1] = 64u << kPartsIdBits | 7);
    BAD(b.parts.masks[1][0] = 0);
    BAD(b.parts.more = 2);
    BAD(b.parts.unit = 0x10000);
    BAD(b.parts.cine = 0x10000);
    BAD(b.parts.frame = 0x80000000);
    m = {}; m.type = EventType::skin; m.skin = {49, 2, 10831, 271, 148, {{1, 2}}};
    m.skin.skin[147][1] = 255;
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 2 * 148 && !Valid(m, -2) && !Valid(m, 2));
    BAD(b.skin.unit = 0x10000);
    BAD(b.skin.cine = 0x10000);
    BAD(b.skin.id = 0x80000000);
    BAD(b.skin.id = kLaraLook);  // hers is in the costume
    BAD(b.skin.object = 0);
    BAD(b.skin.bones = 0);
    BAD(b.skin.bones = kSkinBones + 1);
    m.skin.bones = kSkinBones;
    CHECK(Valid(m) && EventSize(m) <= 1012);
    m = {}; m.type = EventType::props; m.props = {5, 1, 0, 0, {}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16);  // nothing in her hands any more
    m.props.count = 2; m.props.entries[0] = {0, 17, 0, 0, {}}; m.props.entries[1] = {~0ull, 66, 1, 6, {}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 2 * 16 && !Valid(m, -16) && !Valid(m, 16));
    BAD(b.props.count = kPropMax + 1);
    BAD(b.props.unit = 0x10000);
    BAD(b.props.cine = 0x10000);
    BAD(b.props.reserved = 1);
    BAD(b.props.entries[1].object = 0);
    BAD(b.props.entries[1].model = 0x80);
    BAD(b.props.entries[1].thing = 7);
    BAD(b.props.entries[1].thing = 0);  // the same one twice
    BAD(b.props.entries[1].reserved[3] = 1);
    m = {}; m.type = EventType::gift; m.gift = {1, 0, {1, 16, 52, 7, 9}, 250};
    CHECK(Valid(m) && EventSize(m) == 8 + 24 && !Valid(m, -4) && !Valid(m, 4));
    BAD(b.gift.unit = 0x10000);
    BAD(b.gift.cine = 0x10000);
    BAD(b.gift.amount = 0);
    BAD(b.gift.amount = kGiftMost + 1);
    BAD(b.gift.node.index = 52);
    BAD(b.gift.node.owner = 0x80000000);
    m.gift.node = {0x853144a1, kObjectiveFlags, 0, 0, 0};
    CHECK(Valid(m));
    BAD(b.gift.node.owner = 0);
    BAD(b.gift.node.index = 1);
    m = {}; m.type = EventType::nodes; m.nodes = {49, 0, 0, 0, {}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16);
    m.nodes.count = 2;
    m.nodes.plays[0] = {{49, 16, 30, 29, 0}, 10739, 1, 65535, -3, NodeKind::effect, 15, {1, 2, 3}, {}, {}};
    m.nodes.plays[1] = {{49, 16, 30, 29, 0}, kLaraLook, 2, 0, 0, NodeKind::mesh, 0, {}, {}, {}};
    CHECK(Valid(m) && EventSize(m) == 8 + 16 + 2 * 60 && !Valid(m, -60) && !Valid(m, 60));
    BAD(b.nodes.count = kPlayMax + 1);
    BAD(b.nodes.unit = 0x10000);
    BAD(b.nodes.cine = 0x10000);
    BAD(b.nodes.frame = kFrameMax + 1);
    BAD(b.nodes.plays[0].node.owner = 0x80000000);
    BAD(b.nodes.plays[0].node.nodes = 0);
    BAD(b.nodes.plays[0].node.index = 30);
    BAD(b.nodes.plays[0].id = 0x80000000);
    BAD(b.nodes.plays[0].kind = NodeKind(0));
    BAD(b.nodes.plays[0].kind = NodeKind(3));
    BAD(b.nodes.plays[0].uses = 16);
    BAD(b.nodes.plays[1].uses = 1);  // a mesh takes none
    BAD(b.nodes.plays[0].place[2] = NAN);
    BAD(b.nodes.plays[0].turn[0] = INFINITY);
    BAD(b.nodes.plays[0].target[1] = 2 * kPlayFar);
    BAD(b.nodes.plays[1].nth = 1);  // the same play twice
    BAD(b.nodes.plays[0].id = kLaraLook; b.nodes.plays[0].kind = NodeKind::mesh; b.nodes.plays[0].uses = 0);  // two meshes on one
    m.nodes.count = kPlayMax;
    for (size_t i = 0; i < kPlayMax; ++i) { m.nodes.plays[i] = m.nodes.plays[0]; m.nodes.plays[i].nth = uint16_t(i); }
    CHECK(Valid(m) && EventSize(m) <= 1012);
    m = {}; m.type = EventType::picture; m.picture = {49, 2, 0, 0, kHairMax, {}, {}};
    CHECK(Valid(m) && EventSize(m) == 8 + 52);
    m.picture.count = 2;
    m.picture.entries[0] = {41590, .5f, 60000, 0, 3, 4, 255, {}};
    m.picture.entries[1] = {41531, 1.f, 0, kPictureFocus, 1, 0, 0, {}};
    m.picture.focus[1] = {10831, 12};
    CHECK(Valid(m) && EventSize(m) == 8 + 52 + 2 * 16 && !Valid(m, -16) && !Valid(m, 16));
    BAD(b.picture.count = kPictureMax + 1);
    BAD(b.picture.unit = 0x10000);
    BAD(b.picture.cine = 0x10000);
    BAD(b.picture.frame = kFrameMax + 1);
    BAD(b.picture.hair = kHairMax + 1);
    BAD(b.picture.entries[0].block = 0);
    BAD(b.picture.entries[0].strength = 1.1f);
    BAD(b.picture.entries[0].strength = -.1f);
    BAD(b.picture.entries[0].strength = NAN);
    BAD(b.picture.entries[0].fadeMs = 60001);
    BAD(b.picture.entries[0].kind = kPictureKinds);
    BAD(b.picture.entries[0].priority = kPicturePriorities);
    BAD(b.picture.entries[0].ease = kEaseMax + 1);
    BAD(b.picture.entries[0].reserved[1] = 1);
    BAD(b.picture.entries[1] = b.picture.entries[0]);  // the same one twice
    BAD(b.picture.focus[1].id = 0x80000000);
    BAD(b.picture.focus[1].bone = 0x8000);
    BAD((b.picture.focus[0] = {10831, 0}));  // follows somebody with nothing
    m.picture.count = kPictureMax;
    for (size_t i = 0; i < kPictureMax; ++i) m.picture.entries[i] = {1, 1.f, 0, uint8_t(i / kPicturePriorities), uint8_t(i % kPicturePriorities), 0, 0, {}};
    CHECK(Valid(m) && EventSize(m) <= 1012);  // the simulated friend's limit
    m = {}; m.type = EventType::costume; m.costume.object = 0xffff; m.costume.state = kCostumeStates - 1;
    CHECK(Valid(m) && EventSize(m) == 8 + 536 && !Valid(m, -1));
    BAD(b.costume.object = 0);
    BAD(b.costume.object = 0x10000);
    BAD(b.costume.state = kCostumeStates);
    BAD(b.costume.frame = 0x80000000);
    m = {}; m.type = EventType::gear;
    CHECK(Valid(m) && EventSize(m) == 24);
    m.gear.count = kGearMax;
    for (GearEntry& e : m.gear.entries) e.object = 247;
    m.gear.entries[1].on = 1;
    CHECK(Valid(m) && EventSize(m) == 24 + 24 * kGearMax && !Valid(m, -1));
    BAD(b.gear.count = kGearMax + 1);
    BAD(b.gear.entries[kGearMax - 1].object = 0);
    BAD(b.gear.entries[0].on = 1);  // on itself
    BAD(b.gear.entries[1].on = 3);  // on a later one
    BAD(b.gear.entries[2].atKind = LinkKind(3));
    BAD(b.gear.entries[2].byKind = LinkKind(3));
    BAD(b.gear.entries[2].at = 0x8000);
    BAD(b.gear.entries[2].by = 0x8000);
    BAD(b.gear.entries[2].model = 128);
    BAD(b.gear.entries[2].reserved[4] = 1);
    BAD(b.gear.actor = 1);  // of no scene
    { EventMessage b = m; b.gear.unit = 49; b.gear.actor = 10977; CHECK(Valid(b)); b.gear.actor = 0x80000000; CHECK(!Valid(b)); }
    BAD(b.gear.frame = 0x80000000);
    m = {}; m.type = EventType::struggle; m.struggle = {.5f, 3};
    CHECK(Valid(m));
    BAD(b.struggle.meter = NAN);
    BAD(b.struggle.state = kStruggleStates);
    m = {}; m.type = EventType::reloaded; m.reloaded = {9, 0, 30000};
    CHECK(Valid(m));
    BAD(b.reloaded.area = 0);
    BAD(b.reloaded.age = 30001);
#undef BAD
}

static void Assembly() {
    static NpcAssembler a;
    NpcEntry e[kNpcPerPart];
    for (size_t i = 0; i < kNpcPerPart; ++i) e[i] = Entry(uint32_t(i + 1), 300, 0);
    NpcMessage part[3];
    EncodeNpcs(NpcKind::list, 9, 10, 0, 2, e, kNpcPerPart, nullptr, part[0]);
    EncodeNpcs(NpcKind::list, 9, 10, 1, 2, e, 3, nullptr, part[1]);
    EncodeNpcs(NpcKind::list, 9, 11, 0, 1, e, 1, nullptr, part[2]);
    CHECK(!a.Receive(part[1], 1000) && a.count() == 0);      // out of order
    CHECK(a.Receive(part[0], 1000) && a.count() == kNpcPerPart + 3);
    CHECK(!a.Receive(part[0], 1000));                        // repeated
    CHECK(a.Receive(part[2], 1100) && a.count() == 1);
    CHECK(!a.Receive(part[0], 1100) && !a.Receive(part[1], 1100) && a.count() == 1);  // late list
    NpcMessage lost;
    EncodeNpcs(NpcKind::list, 9, 12, 0, 2, e, kNpcPerPart, nullptr, lost);
    CHECK(!a.Receive(lost, 1200) && a.count() == 1);         // the second part never comes
    EncodeNpcs(NpcKind::list, 9, 13, 0, 1, e, 2, nullptr, lost);
    CHECK(a.Receive(lost, 1300) && a.count() == 2);
    NpcMessage late, first, second;
    EncodeNpcs(NpcKind::list, 9, 14, 0, 2, e, kNpcPerPart, nullptr, late);
    EncodeNpcs(NpcKind::list, 9, 15, 0, 2, e, kNpcPerPart, nullptr, first);
    EncodeNpcs(NpcKind::list, 9, 15, 1, 2, e, 1, nullptr, second);
    CHECK(!a.Receive(first, 1310) && !a.Receive(late, 1320) && a.Receive(second, 1330) && a.count() == kNpcPerPart + 1);
    EncodeNpcs(NpcKind::list, 9, 1, 0, 1, e, 4, nullptr, lost);
    CHECK(!a.Receive(lost, 1400));
    CHECK(a.Receive(lost, 1330 + kClaimLostMs + 1) && a.count() == 4);  // the sender restarted
}

static void Claims() {
    AreaClaim c(5);
    c.Update(1000, 9);
    CHECK(!c.decider());
    c.Update(1999, 9);
    CHECK(!c.decider());
    c.Update(2000, 9);
    CHECK(c.deciding());
    c.Heard(7, 9, 2100);  // a later claim of a higher id changes nothing
    c.Update(2100, 9);
    CHECK(c.deciding());
    c.Heard(3, 9, 2200);  // tie: the lowest id decides
    c.Update(2200, 9);
    CHECK(c.decider() == 3);
    c.Heard(3, 9, 5000);
    c.Update(5000 + kClaimLostMs, 9);
    CHECK(c.decider() == 3);
    c.Update(5001 + kClaimLostMs, 9);
    CHECK(c.deciding());  // handover after silence

    AreaClaim f(5);
    f.Heard(7, 9, 1000);
    f.Update(1000, 9);
    CHECK(f.decider() == 7);  // an existing claim is followed whatever its id
    f.Heard(7, 8, 1100);
    f.Update(1200, 9);
    CHECK(f.deciding());  // the other one left for another area

    AreaClaim a(5);
    a.Update(1000, 9);
    a.Update(2000, 9);
    CHECK(a.deciding());
    a.Update(2100, 8);
    a.Update(5000, 8);
    CHECK(a.deciding() && a.area() == 9);  // a flip shorter than 3 s
    a.Update(5050, 9);
    a.Update(5100, 8);
    a.Update(8000, 8);
    CHECK(a.area() == 9);
    a.Update(8100, 8);
    CHECK(a.area() == 8 && !a.decider());
    a.Update(9100, 8);
    CHECK(a.deciding());
    a.Reload(9200);
    a.Update(9300, 8);
    CHECK(!a.decider());
    a.Update(10200, 8);
    CHECK(a.deciding());
    a.Update(10300, 0);
    CHECK(!a.decider() && !a.area());
}

static void Deaths() {
    static DeathLog log;
    const float here[3] = {0, 0, 0}, far[3] = {9000, 0, 0};
    log.Add({1, 300, {100, 0, 0}, 9, 0, 0, 0}, 1, false, 1000);
    log.Add({2, 300, {10, 0, 0}, 9, 0, 0, 0}, 1, false, 2000);
    log.Add({3, 300, {0, 0, 0}, 9, 0, 0, 0}, 1, true, 3000);
    CHECK(!log.Take(8, 300, here, 3000) && !log.Take(9, 301, here, 3000) && !log.Take(9, 300, far, 3000));
    CHECK(log.Take(9, 300, here, 3000) && log.Take(9, 300, here, 1500) && !log.Take(9, 300, here, 3000));
    log.Reopen(9, 2000);
    CHECK(log.Take(9, 300, here, 3000) && log.Take(9, 300, here, 3000) && !log.Take(9, 300, here, 3000));  // 2 and 3, not 1
    static DeathLog late;
    late.Add({1, 300, {0, 0, 0}, 9, 0, 0, 0}, 1, false, 1000);
    CHECK(late.Take(9, 300, here, 3000));
    late.Reopen(9, 2000);
    CHECK(late.Take(9, 300, here, 4000));  // died here after the checkpoint, whenever it died elsewhere
    log.Reopen(8, 0);
    CHECK(!log.Take(9, 300, here, 3000));
    log.Drop(8, 0, 0x7fffffff);
    CHECK(log.size() == 3);
    log.Drop(9, 0, 0x7fffffff);
    CHECK(log.size() == 0);
    for (uint32_t i = 0; i <= kDeathMax; ++i) log.Add({i + 1, 300, {0, 0, 0}, 9, 0, 0, 0}, 1, true, 1);
    CHECK(log.size() == kDeathMax && log.at(0).id == 2);
}

static void SameEnemies() {
    Net& n = Fresh(2);
    n.machines[0].Add(300, 0); n.machines[0].Add(300, 500); n.machines[0].Add(301, 900);
    n.machines[1].Add(300, 520); n.machines[1].Add(300, 20); n.machines[1].Add(301, 800);
    n.lossEvery = 3;
    n.Run(3000);
    Machine &a = n.machines[0], &b = n.machines[1];
    CHECK(a.world.claim().deciding() && b.world.claim().decider() == 1);
    CHECK(b.world.book().paired() == 3 && b.births == 0 && a.births == 0);
    CHECK(b.world.book().SharedOf(2000) == 1001 && b.world.book().SharedOf(2001) == 1000 && b.world.book().SharedOf(2002) == 1002);
    a.Find(1001)->position[0] = 700;
    n.Run(300);
    CHECK(b.Find(2000)->position[0] == 700);
    n.Run(10000);
    CHECK(b.count == 3 && a.count == 3 && a.Alive() == 3 && b.Alive() == 3);
}

static void TwinsKeepTheirPair() {
    Net& n = Fresh(2);
    n.machines[0].Add(300, 100); n.machines[0].Add(300, 100);
    n.machines[1].Add(300, 100); n.machines[1].Add(300, 100);
    n.Run(3000);
    Machine &a = n.machines[0], &b = n.machines[1];
    CHECK(b.world.book().paired() == 2);
    const uint32_t first = b.world.book().SharedOf(2000), second = b.world.book().SharedOf(2001);
    CHECK(first && second && first != second);
    a.Find(first)->position[0] = 900;  // they cross and part again
    n.Run(500);
    a.Find(first)->position[0] = 100;
    n.Run(500);
    CHECK(b.world.book().SharedOf(2000) == first && b.world.book().SharedOf(2001) == second);
    a.Find(second)->hp = -1;
    n.Run(500);
    CHECK(b.Find(2001)->hp <= 0 && b.Find(2000)->hp > 0);
    CHECK(b.damageSent == 0);  // a death ordered by the other game is not reported back
}

static void DamageBothWays() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0, 100); b.Add(300, 10, 100);
    n.Run(3000);
    b.Find(2000)->hp = 70;
    n.Run(300);
    CHECK(a.Find(1000)->hp == 70 && b.Find(2000)->hp == 70);
    a.Find(1000)->hp = 50;
    n.Run(300);
    CHECK(b.Find(2000)->hp == 50 && b.damageSent == 1);
    b.Find(2000)->hp -= 5; n.Run(50); b.Find(2000)->hp -= 5; a.Find(1000)->hp -= 10;
    n.Run(4000);
    CHECK(a.Find(1000)->hp == 30 && b.Find(2000)->hp == 30);
    // Copied health must not travel back as damage.
    n.Run(5000);
    CHECK(a.Find(1000)->hp == 30 && b.Find(2000)->hp == 30);
    b.Find(2000)->hp = -1;
    n.Run(500);
    CHECK(a.Find(1000)->hp <= 0 && a.kills == 1 && b.kills == 0);
    CHECK(a.world.deaths().size() == 1 && b.world.deaths().size() == 1);
    n.Run(20000);
    CHECK(a.births == 0 && b.births == 0);
}

static void MissingAreCreated() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0); a.Add(301, 100);
    b.Add(173, 50);  // only in the follower's game
    n.Run(4000);
    CHECK(b.births == 0 && a.births == 0);
    n.Run(5000);
    CHECK(b.births == 2 && b.Alive(300) == 1 && b.Alive(301) == 1);
    CHECK(a.births == 1 && a.Alive(173) == 1 && b.Alive(173) == 1);
    CHECK(b.world.book().paired() == 3);
    n.Run(20000);
    CHECK(a.count == 3 && b.count == 3 && a.births == 1 && b.births == 2);
    // The script's own enemy arrives late: the copy gives way.
    const uint32_t own = b.Add(300, 30);
    n.Run(1000);
    CHECK(b.removals == 1 && b.Alive(300) == 1 && b.Find(own) && b.world.book().SharedOf(own) == 1000);
    // The original of the offered one dies.
    b.Find(2000)->hp = -1;
    n.Run(1000);
    CHECK(a.Alive(173) == 0);
    n.Run(12000);
    CHECK(a.Alive(173) == 0 && b.Alive(173) == 0 && a.births == 1);
}

static void OwnEnemyTakesTheFreeOne() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0);
    n.Run(9000);
    CHECK(b.births == 1);
    a.Add(300, 900);
    n.Run(500);
    b.Add(300, 10);  // nearer to the one the copy stands for
    n.Run(500);
    CHECK(b.removals == 0 && b.world.book().paired() == 2 && b.count == 2);
}

static void OffersComeBackToTheirOriginals() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    b.Add(173, 0); b.Add(173, 40);
    for (int i = 0; i < 400 && a.births < 2; ++i) n.Run(50);
    b.Find(2000)->position[0] = 41;  // they changed places since the offer
    b.Find(2001)->position[0] = 1;
    n.Run(3000);
    CHECK(a.births == 2 && b.world.book().paired() == 2);
    NpcEntry list[kNpcMax];
    const size_t count = a.world.book().List(list);
    for (size_t i = 0; i < count; ++i) CHECK(b.world.book().SharedOf(list[i].originId) == list[i].id);
}

static void FarApartAreDifferent() {
    Net& n = Fresh(2);
    n.machines[0].Add(300, 0);
    n.machines[1].Add(300, kPairRange + 100);
    n.Run(4000);
    CHECK(n.machines[1].world.book().paired() == 0);
    n.Run(8000);
    CHECK(n.machines[0].Alive() == 2 && n.machines[1].Alive() == 2 && n.machines[1].world.book().paired() == 2);
}

static void TogetherTheyKill() {
    Net& n = Fresh(3);
    for (int i = 0; i < 3; ++i) n.machines[i].Add(300, 0);
    n.Run(3000);
    n.machines[1].Find(2000)->hp = n.machines[2].Find(3000)->hp = 40;
    n.Run(1000);
    for (int i = 0; i < 3; ++i) CHECK(n.machines[i].Alive() == 0);
}

static void CannotCreate() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0);
    a.Add(301, 50000);  // too far from the follower's Lara to create
    b.canCreate = false;
    n.Run(60000);
    CHECK(b.births == 0 && b.count == 0 && b.world.book().missing() == 1);
}

static void DespawnIsNoDeath() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0); a.Add(301, 100);
    b.Add(300, 0);
    n.Run(8000);
    CHECK(b.births == 1);
    a.Erase(1000); a.Erase(1001);
    n.Run(3000);
    CHECK(b.kills == 0 && b.removals == 1 && b.Find(2000) && b.Find(2000)->hp == 100);
    n.Run(6000);  // the script's own one is offered back
    CHECK(a.Alive(300) == 1 && a.births == 1);
}

static void FollowerReloads() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0); a.Add(300, 1000);
    b.Add(300, 0); b.Add(300, 1000);
    n.Run(3000);
    b.Find(2000)->hp = -1;
    n.Run(500);
    CHECK(a.Alive() == 1);
    n.Run(2000);
    a.Erase(1000);  // the body is gone
    b.nextId = 2000;  // the engine hands out the same ids again
    n.Reload(1);
    b.Add(300, 0); b.Add(300, 1000);
    n.Run(9000);
    CHECK(b.Alive() == 1 && a.Alive() == 1 && b.kills == 1 && b.births == 0);
    CHECK(b.world.deaths().size() == 1 && a.world.deaths().size() == 1);
}

static void DeciderReloads() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0); a.Add(300, 1000);
    b.Add(300, 0); b.Add(300, 1000);
    n.Run(3000);
    a.Find(1000)->hp = -1;
    n.Run(500);
    CHECK(b.Alive() == 1);
    a.sample = {}; a.count = 0;
    n.Run(4000);
    CHECK(b.world.claim().deciding());
    n.Play(0);
    a.Add(300, 0); a.Add(300, 1000);
    n.Run(9000);
    CHECK(a.world.claim().decider() == 2 && a.Alive() == 1 && b.Alive() == 1);
    CHECK(a.world.deaths().size() == 1 && b.world.deaths().size() == 1);
}

static void NewDeciderKillsWhatIsDead() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0); b.Add(300, 0);
    n.Run(3000);
    a.Find(1000)->hp = -1;
    n.Run(500);
    n.machines[1].sample = {};
    b.count = 0;
    n.Run(4000);
    n.machines[0].sample = {};  // the old deciding game leaves for good
    a.count = 0;
    n.Play(1);
    b.Add(300, 0);
    n.Run(9000);
    CHECK(b.world.claim().deciding() && b.Alive() == 0 && b.kills == 2 && b.world.deaths().size() == 1);
    CHECK(a.world.deaths().size() == 1);
}

static void BothReload() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0); b.Add(300, 0);
    n.Run(3000);
    a.Find(1000)->hp = -1;
    n.Run(500);
    a.sample = b.sample = {};
    a.count = b.count = 0;
    n.Run(1000);
    n.Play(0); n.Play(1);
    a.Add(300, 0); b.Add(300, 0);
    n.Run(12000);
    CHECK(a.world.deaths().size() == 0 && b.world.deaths().size() == 0);
    CHECK(a.Alive() == 1 && b.Alive() == 1 && b.world.book().paired() == 1);
}

static void EarlierCheckpointStays() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0); b.Add(300, 0);
    n.Run(3000);
    a.Find(1000)->hp = -1;
    n.Run(1000);
    n.Play(1, "forest", 2);  // the death is part of this checkpoint
    n.Run(1000);
    b.sample = {}; b.count = 0;
    n.Run(1000);
    n.Play(1, "forest", 2);
    b.Add(300, 0);
    n.Run(4500);
    CHECK(b.Alive() == 1 && b.kills == 1);
}

static void NothingBeforeAClaim() {
    static NpcOrders orders;
    Net& n = Fresh(2);
    const LocalNpc one = Npc(5, 300, 0);
    const float lara[3]{};
    World w(SendWorld, &n.machines[0]);
    w.Step(n.now, n.machines[0].peers, lara, &one, 1, orders);
    CHECK(!orders.killCount && !orders.birthCount && !orders.offerCount && !orders.eventCount && !orders.driveCount);
}

static void FourPlayers() {
    Net& n = Fresh(4);
    for (int i = 0; i < 4; ++i) for (int k = 0; k < 14; ++k) n.machines[i].Add(300 + k % 3, float(k * 200 + i * 7));
    n.lossEvery = 5;
    n.Run(4000);
    int deciders = 0;
    for (auto& m : n.machines) deciders += m.world.claim().deciding();
    CHECK(deciders == 1 && n.machines[0].world.claim().deciding());
    for (int i = 1; i < 4; ++i) CHECK(n.machines[i].world.book().paired() == 14);
    LocalNpc* victim = n.machines[3].Find(4003);
    victim->hp = -1;
    n.Run(1500);
    for (auto& m : n.machines) CHECK(m.Alive() == 13 && m.count == 14);
    n.machines[2].sample = {};
    n.machines[2].count = 0;
    n.Run(1000);
    n.Play(2);
    for (int k = 0; k < 14; ++k) n.machines[2].Add(300 + k % 3, float(k * 200));
    n.Run(9000);
    for (auto& m : n.machines) CHECK(m.Alive() == 13 && m.births == 0);
}

static void AskGoesRoundTheWire() {
    EventMessage m{}, out;
    m.type = EventType::ask;
    m.ask = {49, 2, {812, 1, 40, 39, 0xbeef}};
    const size_t n = EncodeEvent(m);
    CHECK(n == 8 + 20 && DecodeEvent(&m, n, out) && !memcmp(&out.ask, &m.ask, sizeof m.ask));
    CHECK(Valid(m) && !Valid(m, 1) && !Valid(m, -1));
#define BAD(change) do { EventMessage b = m; change; CHECK(!Valid(b)); } while (0)
    BAD(b.ask.unit = 0x10000);
    BAD(b.ask.cine = 0x10000);
    BAD(b.ask.play.owner = 0x80000000u);
    BAD(b.ask.play.index = 40);
    BAD(b.ask.play.nodes = 0);
#undef BAD
    m.ask.play = {};  // a node without a key another game could find
    CHECK(Valid(m));
}

static void UnknownPhaseIsRefused() {
    EventMessage m{};
    m.type = EventType::scene;
    m.scene = {49, 2, ScenePhase::behind, {1, 2, 3}, 0, 0, 0};
    CHECK(Valid(m));
    m.scene.phase = ScenePhase(0);
    CHECK(!Valid(m));
    m.scene.phase = ScenePhase(uint32_t(ScenePhase::behind) + 1);
    CHECK(!Valid(m));
}

static void OnlyLinkedSenders() {
    Net& n = Fresh(2);
    n.Run(2000);
    EventMessage m{}, out;
    m.type = EventType::scene;
    m.scene = {1, 1, ScenePhase::request, {}, 0, 0, 0};
    const size_t size = EncodeEvent(m);
    CHECK(n.machines[0].world.ReceiveEvent(n.machines[0].peers, 2, &m, size, n.now, out));
    CHECK(!n.machines[0].world.ReceiveEvent(n.machines[0].peers, 99, &m, size, n.now, out));
    CHECK(!n.machines[0].world.ReceiveEvent(n.machines[0].peers, 0, &m, size, n.now, out));
}

static void Items() {
    ItemWatch w;
    ItemEvent got[4];
    const ItemEvent start[] = {{144, 3}, {15, 14}}, more[] = {{144, 3}, {15, 14}, {247, 2}, {17, 17}, {90, 14}};
    CHECK(w.Update(start, 1, false, 1000, got, 4) == 0 && !w.baseline());  // still loading
    CHECK(w.Update(start, 2, true, 1500, got, 4) == 0 && w.baseline());
    CHECK(w.Update(start, 2, true, 1600, got, 4) == 0);
    CHECK(w.Update(more, 5, true, 1700, got, 4) == 1 && got[0].object == 247);  // no radio, no second bow
    CHECK(w.Update(more, 5, true, 1800, got, 4) == 0);
    ItemWatch slow;
    CHECK(slow.Update(start, 2, false, 1000, got, 4) == 0 && slow.Update(start, 2, false, 1000 + kInventoryWaitMs, got, 4) == 0);
    CHECK(slow.baseline());

    ItemSet s;
    CHECK(s.AddItem({247, 2}) && !s.AddItem({248, 2}) && !s.AddItem({17, 17}) && s.items() == 1);
    CHECK(s.AddTrait(7) && !s.AddTrait(7) && !s.AddTrait(kTraitCount) && s.traits() == 1);

    Net& n = Fresh(3);
    n.Run(500);
    n.machines[0].world.ShareItem(n.machines[0].peers, {247, 2});
    n.machines[0].world.ShareTrait(n.machines[0].peers, 9);
    n.Run(200);
    CHECK(n.machines[1].itemEvents == 2 && n.machines[2].itemEvents == 2 && n.machines[1].world.items().items() == 1);
    n.machines[0].world.ShareItem(n.machines[0].peers, {247, 2});
    n.Run(200);
    CHECK(n.machines[1].itemEvents == 2);
    // A partner who comes back gets the session set again.
    n.machines[1].peers.HangUp(n.now);
    n.Run(300);
    const int before = n.count;
    n.machines[1].peers.Call(1, n.now);
    n.Run(100);
    while (Link* link = n.machines[0].peers.Ringing()) link->Accept(n.now);
    n.machines[0].itemEvents = 0;
    n.Run(400);
    CHECK(before >= 0 && n.machines[0].peers.connected() == 2 && n.machines[1].world.items().items() == 1);
}

static uint32_t WornAs(Machine& m, uint64_t friendId) {
    for (int i = 0; i < kMaxPeers; ++i) if (m.peers.at(i).peer() == friendId) return m.world.costume(i).object;
    return 0;
}
static void CostumesAreTold() {
    Net& n = Fresh(3);
    auto wear = [&](int i, uint32_t object, uint8_t dirt) {
        CostumeEvent c{};
        c.object = object; c.skin[9][1] = dirt;
        n.machines[i].world.ShareCostume(n.machines[i].peers, c, n.now);
    };
    n.Run(500);
    CHECK(WornAs(n.machines[1], 1) == 0);
    wear(0, 1865, 0); wear(1, 1862, 0);
    n.Run(200);
    CHECK(WornAs(n.machines[1], 1) == 1865 && WornAs(n.machines[2], 1) == 1865 && WornAs(n.machines[0], 2) == 1862 && WornAs(n.machines[2], 2) == 1862);
    wear(0, 1864, 0);  // too soon after the last one: told once it is asked for again
    n.Run(100);
    CHECK(WornAs(n.machines[1], 1) == 1865);
    n.Run(kCostumeEveryMs);
    wear(0, 1864, 0);
    n.Run(200);
    CHECK(WornAs(n.machines[1], 1) == 1864);
    n.Run(kCostumeEveryMs);
    wear(0, 1864, 200);
    n.Run(200);
    CHECK(n.machines[1].world.costume(0).skin[9][1] == 200 || n.machines[1].world.costume(1).skin[9][1] == 200 || n.machines[1].world.costume(2).skin[9][1] == 200);
    {
        CostumeEvent c{}, later;
        c.object = 1864; c.unit = 3; c.cine = 2; c.frame = 10;
        later = c; later.frame = 11;
        CHECK(SameList(c, later));  // the frame alone is nothing new
        later.unit = 0;
        CHECK(!SameList(c, later));  // the end of the scene is
    }
    // In a scene the blood must show with the shot.
    const auto acts = [&](uint8_t dirt) {
        CostumeEvent c{};
        c.object = 1864; c.unit = 3; c.cine = 2; c.skin[9][1] = dirt;
        n.machines[0].world.ShareCostume(n.machines[0].peers, c, n.now);
    };
    const auto soiled = [&](uint8_t dirt) {
        for (int i = 0; i < kMaxPeers; ++i) if (n.machines[1].peers.at(i).peer() == 1) return n.machines[1].world.costume(i).skin[9][1] == dirt;
        return false;
    };
    acts(1);
    n.Run(kCostumeSceneMs);
    acts(2);
    n.Run(100);
    CHECK(soiled(2));
    n.Run(kCostumeEveryMs);
    wear(0, 1864, 200);
    // One who left is forgotten, and told again after the next call.
    n.machines[1].peers.HangUp(n.now);
    n.Run(300);
    for (int i = 0; i < kMaxPeers; ++i) CHECK(n.machines[0].world.costume(i).object != 1862);  // the slot may go to another
    n.machines[1].peers.Call(1, n.now);
    n.Run(100);
    while (Link* link = n.machines[0].peers.Ringing()) link->Accept(n.now);
    n.Run(400);
    CHECK(WornAs(n.machines[0], 2) == 1862 && WornAs(n.machines[1], 1) == 1864);
}

static uint32_t Holds(Machine& m, uint64_t friendId, size_t n) {
    for (int i = 0; i < kMaxPeers; ++i) if (m.peers.at(i).peer() == friendId) return m.world.gear(i).count > n ? m.world.gear(i).entries[n].object : 0;
    return 0;
}
static void GearIsTold() {
    Net& n = Fresh(3);
    auto take = [&](uint32_t count, uint16_t object) {
        GearEvent g{};
        g.count = count;
        for (uint32_t i = 0; i < count; ++i) g.entries[i].object = uint16_t(object + i);
        n.machines[0].world.ShareGear(n.machines[0].peers, g, n.now);
    };
    n.Run(500);
    take(2, 247);
    n.Run(50);
    CHECK(Holds(n.machines[1], 1, 0) == 247 && Holds(n.machines[2], 1, 1) == 248 && Holds(n.machines[1], 1, 2) == 0);
    take(1, 66);  // too soon after the last one: told once it is asked for again
    n.Run(50);
    CHECK(Holds(n.machines[1], 1, 0) == 247);
    n.Run(kGearEveryMs);
    take(1, 66);
    n.Run(60);
    CHECK(Holds(n.machines[1], 1, 0) == 66 && Holds(n.machines[1], 1, 1) == 0);
    n.machines[0].peers.HangUp(n.now);
    n.Run(300);
    for (int i = 0; i < kMaxPeers; ++i) CHECK(n.machines[1].world.gear(i).count == 0);  // the slot may go to another
    n.machines[0].peers.Call(2, n.now);
    n.Run(100);
    while (Link* link = n.machines[1].peers.Ringing()) link->Accept(n.now);
    n.Run(400);
    CHECK(Holds(n.machines[1], 1, 0) == 66);
    n.Run(kGearEveryMs);
    take(0, 0);
    n.Run(60);
    CHECK(Holds(n.machines[1], 1, 0) == 0);
}

// A level with hundreds of crates, each with parts drawn by lot.
static void PartsOfHundredsOfThings() {
    static PartsEvent p;
    p = {};
    p.unit = 38;
    for (uint32_t i = 0; i < 400; ++i) Hides(p, 9000 + i, 1ull << (i % 40));
    uint64_t hidden = 0;
    CHECK(p.count == 400 && HiddenOf(p, 9399, hidden) && hidden == 1ull << 39);
    CHECK(HiddenOf(p, 8999, hidden) && !hidden);  // hides none
    for (uint32_t i = 400; i < 500; ++i) Hides(p, 9000 + i, 1);
    CHECK(p.count == kPartsMax && HiddenOf(p, 9000, hidden) && !HiddenOf(p, 9499, hidden));
    p = {};
    p.unit = 38;
    for (uint32_t i = 0; i < 70; ++i) Hides(p, 9000 + i, i + 1);
    CHECK(p.count == 64 && p.more && !HiddenOf(p, 9069, hidden));
}
static void GearAsTheActingPlayers() {
    const auto entry = [](uint16_t object, uint16_t at, uint8_t on = 0, uint64_t hidden = 0) { GearEntry e{}; e.object = object; e.at = at; e.on = on; e.hidden = hidden; return e; };
    const auto list = [](std::initializer_list<GearEntry> entries) { GearEvent g{}; for (const GearEntry& e : entries) g.entries[g.count++] = e; return g; };
    const GearEvent none{}, bow = list({entry(144, 12), entry(247, 13), entry(16, 10, 2), entry(66, 16)});
    GearPlan p = PlanGear(bow, bow);
    CHECK(!p.lend.count && !p.hide);
    p = PlanGear(bow, none);
    CHECK(SameList(p.lend, bow) && !p.hide);
    p = PlanGear(none, bow);
    CHECK(!p.lend.count && p.hide == 0xf);
    // The arrow on the bow is missing: the bow goes and comes with it, and names its new number.
    p = PlanGear(bow, list({entry(66, 16), entry(247, 13), entry(144, 12)}));
    CHECK(p.hide == 2 && p.lend.count == 2 && p.lend.entries[0].object == 247 && p.lend.entries[1].object == 16 && p.lend.entries[1].on == 1);
    p = PlanGear(list({entry(247, 13)}), list({entry(247, 13), entry(16, 10, 1)}));  // one arrow too many
    CHECK(p.hide == 3 && p.lend.count == 1);
    p = PlanGear(list({entry(247, 13)}), list({entry(247, 7)}));  // in the hand, not on the back
    CHECK(p.hide == 1 && p.lend.count == 1);
    p = PlanGear(list({entry(66, 16, 0, 1)}), list({entry(66, 16, 0, 3)}));  // fewer arrows in the quiver
    CHECK(p.hide == 1 && p.lend.count == 1);
    p = PlanGear(list({entry(10, 1), entry(10, 1)}), list({entry(10, 1)}));  // a pair, and only one here
    CHECK(!p.hide && p.lend.count == 1);

    GearLoan loan;
    const GearPlan lends = PlanGear(bow, none), nothing{};
    CHECK(loan.Step(lends, 1000));  // from the first frame of the scene
    CHECK(!loan.Step(nothing, 1010) && loan.Step(lends, 1010 + GearLoan::kWaitMs + 40) == false);
    CHECK(loan.Step(lends, 1050 + 2 * GearLoan::kWaitMs));
    CHECK(!loan.Step(nothing, 2000) && loan.Step(nothing, 2000 + GearLoan::kWaitMs));
    // A wreck that sheds a part every few frames: the wait is for what hangs there, not for what shows of it.
    const auto wreck = [&](uint64_t hidden) { return PlanGear(list({entry(349, 1, 0, hidden)}), list({entry(349, 1, 0, 0xffff0000 | hidden)})); };
    CHECK(!loan.Step(wreck(1), 3000) && !loan.Step(wreck(3), 3000 + GearLoan::kWaitMs / 2));
    CHECK(loan.Step(wreck(7), 3000 + GearLoan::kWaitMs) && loan.Step(wreck(15), 3010 + GearLoan::kWaitMs));
}

static void LateJoiner() {
    static Net* net = nullptr;
    net = new Net;
    net->Connect(2);
    net->Play(0); net->Play(1);
    net->machines[0].Add(300, 0);
    net->Run(2500);
    net->machines[0].Find(1000)->hp = -1;
    net->Run(500);
    net->machines[0].world.ShareItem(net->machines[0].peers, {247, 2});
    net->players = 3;
    net->machines[2].world.SetSelf(3);
    for (int i = 0; i < 2; ++i) net->machines[i].peers.Call(3, net->now);
    net->Run(100);
    while (Link* link = net->machines[2].peers.Ringing()) link->Accept(net->now);
    net->Play(2);
    net->machines[2].Add(300, 0);
    net->Run(9000);
    CHECK(net->machines[2].world.items().items() == 1);
    CHECK(net->machines[2].Alive() == 0);
    delete net;
}

static void ReconnectKillsNobody() {
    static Net* net = nullptr;
    net = new Net;
    net->Connect(2);
    net->Play(0); net->Play(1);
    net->machines[0].Add(300, 0);
    net->machines[1].Add(300, 0);
    net->Run(2500);
    net->machines[0].Find(1000)->hp = -1;
    net->Run(1000);
    CHECK(net->machines[1].Alive() == 0);
    for (int round = 0; round < 2; ++round) {
        net->machines[0].peers.HangUp(net->now);
        net->machines[1].peers.HangUp(net->now);
        net->Run(500);
        net->machines[0].peers.Call(2, net->now);
        net->Run(100);
        while (Link* link = net->machines[1].peers.Ringing()) link->Accept(net->now);
        net->Run(500);
        CHECK(net->machines[0].peers.connected() == 1);
    }
    CHECK(net->machines[0].world.deaths().size() == 1 && net->machines[1].world.deaths().size() == 1);
    net->machines[0].Add(300, 0);
    net->machines[1].Add(300, 0);
    net->Run(9000);
    CHECK(net->machines[0].Alive() == 1 && net->machines[1].Alive() == 1);
    delete net;
}

static void APausedGameDoesNotDecide() {
    Net& n = Fresh(2);
    for (int i = 0; i < 2; ++i) n.machines[i].Add(300, 0);
    n.Run(2500);
    const int decider = n.machines[0].world.claim().deciding() ? 0 : 1;
    Machine &a = n.machines[decider], &b = n.machines[1 - decider];
    a.sample.flags |= Paused;
    n.Run(4000);
    CHECK(b.world.claim().deciding());
    b.npcs[0].hp = 40;
    n.Run(6000);
    CHECK(b.npcs[0].hp == 40);
    a.sample.flags &= ~uint32_t(Paused);
    n.Run(9000);
    CHECK(a.count == 1 && b.count == 1 && a.npcs[0].hp == 40 && b.npcs[0].hp == 40);
}

// Both die at about the same time, one of them while the connection is lost.
static void ReloadDuringAGap() {
    for (int first = 0; first < 2; ++first)
        for (int cut = 0; cut < 2; ++cut) {
            Net& n = Fresh(2);
            auto enemies = [&](int i) { for (int k = 0; k < 3; ++k) n.machines[i].Add(300, 4000.f * float(k)); };
            enemies(0); enemies(1);
            n.Run(2500);
            n.machines[0].npcs[0].hp = -1;
            n.Run(1000);
            CHECK(n.machines[0].Alive() == 2 && n.machines[1].Alive() == 2);
            n.cut = cut != 0;
            n.Run(4000);
            n.Reload(first);
            enemies(first);
            n.Run(1000);
            n.cut = false;
            n.Run(1500);
            n.Reload(1 - first);
            enemies(1 - first);
            n.Run(9000);
            CHECK(n.machines[0].Alive() == 3 && n.machines[1].Alive() == 3);
        }
}

static void ALostKillIsToldAgain() {
    Net& n = Fresh(2);
    for (int i = 0; i < 2; ++i) n.machines[i].Add(300, 0);
    n.Run(2500);
    const int follower = n.machines[0].world.claim().deciding() ? 1 : 0;
    n.cut = true;  // too short for the connection to count as lost
    n.machines[follower].npcs[0].hp = -1;
    n.Run(300);
    n.cut = false;
    n.Run(6000);
    CHECK(n.machines[0].Alive() == 0 && n.machines[1].Alive() == 0);
}

// The offers were made before the friend saw the first list of the reloaded game.
static void OffersFromBeforeTheListMakeNoTwin() {
    Net& n = Fresh(2);
    for (int i = 0; i < 2; ++i) n.machines[i].Add(300, 0);
    n.Run(2500);
    const int decider = n.machines[0].world.claim().deciding() ? 0 : 1;
    Machine &a = n.machines[decider], &b = n.machines[1 - decider];
    a.count = 0;  // gone from the list, so the other one offers its own
    a.canCreate = false;
    n.Run(8000);
    a.canCreate = true;
    n.Reload(decider);
    a.Add(300, 0);
    n.Run(9000);
    CHECK(a.Alive() == 1 && b.Alive() == 1);
}

static void HitsDuringAPauseCount() {
    for (uint32_t at = 200; at <= 2000; at += 600)
        for (uint32_t length = 2500; length <= 8000; length += 5500) {
            Net& n = Fresh(2);
            for (int i = 0; i < 2; ++i) n.machines[i].Add(300, 0);
            n.Run(2500);
            CHECK(n.machines[0].world.claim().deciding());
            n.machines[0].sample.flags |= Paused;
            n.Run(at);
            n.machines[1].npcs[0].hp = 60;
            n.Run(length - at);
            n.machines[0].sample.flags &= ~uint32_t(Paused);
            n.Run(8000);
            CHECK(n.machines[0].npcs[0].hp == 60 && n.machines[1].npcs[0].hp == 60);
        }
}

static void ADeathToldDuringAPauseIsSpent() {
    Net& n = Fresh(2);
    for (int i = 0; i < 2; ++i) { n.machines[i].Add(300, 0); n.machines[i].Add(300, 1500); }
    n.Run(2500);
    CHECK(n.machines[0].world.claim().deciding());
    n.machines[1].sample.flags |= Paused;
    n.Run(500);
    n.machines[0].npcs[0].hp = -1;
    n.Run(2000);
    n.machines[1].sample.flags &= ~uint32_t(Paused);
    n.Run(3000);
    n.machines[0].sample.flags |= Paused;
    n.Run(12000);
    CHECK(n.machines[0].Alive() == 1 && n.machines[1].Alive() == 1);
}

static void OneOfThreeWasCutOff() {
    for (int cut = 0; cut < 2; ++cut) {
        Net& n = Fresh(3);
        auto enemies = [&](int i) { for (int k = 0; k < 3; ++k) n.machines[i].Add(300, 4000.f * float(k)); };
        for (int i = 0; i < 3; ++i) enemies(i);
        n.Run(2500);
        n.machines[0].npcs[0].hp = -1;
        n.Run(1000);
        n.pairCut[0][1] = n.pairCut[1][0] = cut != 0;
        n.Run(4000);
        n.Reload(0); enemies(0); n.Run(500);
        n.Reload(2); enemies(2); n.Run(500);
        n.pairCut[0][1] = n.pairCut[1][0] = false;
        n.Run(1500);
        n.Reload(1); enemies(1);
        n.Run(12000);
        for (int i = 0; i < 3; ++i) CHECK(n.machines[i].Alive() == 3);
    }
}

// Only what died before both reloads is undone by them.
static void KillsAfterTheOwnReloadStay() {
    Net& n = Fresh(2);
    auto enemies = [&](int i) { n.machines[i].Add(300, 0); n.machines[i].Add(300, 4000); };
    n.machines[1].sample = {};
    enemies(0);
    n.Run(3000);
    n.Reload(0); enemies(0);
    n.Run(2500);
    n.machines[0].npcs[0].hp = -1;
    n.Run(500);
    n.Play(1); enemies(1);
    n.Run(8000);
    n.Reload(1); enemies(1);
    n.Run(12000);
    CHECK(n.machines[0].world.deaths().size() == 1 && n.machines[1].world.deaths().size() == 1);
    n.Run(28000);
    n.Reload(0); enemies(0);
    n.Run(14000);
    CHECK(n.machines[0].Alive() == 1 && n.machines[1].Alive() == 1);
}

static void AReloadElsewhereUndoesNothingHere() {
    Net& n = Fresh(2);
    n.Play(1, "village");
    n.machines[0].Add(300, 0); n.machines[1].Add(300, 0);
    n.Run(3000);
    n.machines[1].npcs[0].hp = -1;
    n.Run(1000);
    n.Reload(0);
    n.Run(1000);
    n.machines[0].count = 0;
    n.Play(0, "village");
    n.machines[0].Add(300, 0);
    n.Run(4000);
    n.machines[1].sample = {}; n.machines[1].count = 0;
    n.Run(1000);
    n.Play(1, "village"); n.machines[1].Add(300, 0);
    n.Run(12000);
    CHECK(n.machines[0].world.deaths().size() == 1 && n.machines[1].world.deaths().size() == 1);
    CHECK(n.machines[0].Alive() == 0 && n.machines[1].Alive() == 0);
}

static void AReloadToldAgainAfterACall() {
    Net& n = Fresh(2);
    auto enemies = [&](int i) { n.machines[i].Add(300, 0); n.machines[i].Add(300, 4000); };
    enemies(0); enemies(1);
    n.Run(2500);
    n.Reload(1); enemies(1); n.Run(200);
    n.Reload(0); enemies(0); n.Run(2500);
    n.machines[1].npcs[0].hp = -1;
    n.Run(1000);
    n.machines[0].peers.HangUp(n.now); n.machines[1].peers.HangUp(n.now);
    n.Run(500);
    n.machines[0].peers.Call(2, n.now);
    n.Run(100);
    while (Link* link = n.machines[1].peers.Ringing()) link->Accept(n.now);
    n.Run(3000);
    n.Reload(0); enemies(0);
    n.Run(14000);
    CHECK(n.machines[0].Alive() == 1 && n.machines[1].Alive() == 1);
}

static void AReloadIsHeardOnce() {
    Net& n = Fresh(2);
    n.Run(2500);
    n.Reload(1);
    n.Run(300);
    const int heard = n.machines[0].reloadsHeard;
    CHECK(heard > 0);
    n.cut = true;
    n.Run(4000);
    n.cut = false;
    n.Run(2000);
    CHECK(n.machines[0].peers.connected() == 1 && n.machines[0].reloadsHeard == heard);
}

static void ACopyBornDeadKillsNobody() {
    Net& n = Fresh(2);
    n.machines[1].bornDead = true;
    n.machines[0].Add(300, 0);
    n.Run(14000);
    CHECK(n.machines[0].Alive() == 1);
}

static void AloneAfterAReload() {
    Net& n = Fresh(1);
    Machine& a = n.machines[0];
    a.Add(300, 0); a.Add(301, 100);
    n.Run(2000);
    a.Find(1001)->hp = -1;
    n.Run(500);
    n.Play(0, "forest", 2);
    n.Run(500);
    a.Find(1000)->hp = -1;
    n.Run(500);
    CHECK(a.world.deaths().size() == 2);
    n.Reload(0);
    n.Play(0, "forest", 2);
    a.Add(300, 0);
    n.Run(9000);
    CHECK(a.Alive() == 1 && a.kills == 0);
    CHECK(a.world.deaths().size() == 1);  // what died before the checkpoint is still dead
}

static void FriendElsewhereDoesNotCount() {
    Net& n = Fresh(2);
    n.Play(1, "village");
    Machine& a = n.machines[0];
    a.Add(300, 0);
    n.Run(2500);
    a.Find(1000)->hp = -1;
    n.Run(500);
    n.Reload(0);
    a.Add(300, 0);
    n.Run(9000);
    CHECK(a.Alive() == 1 && a.kills == 0);
}

static void AFailedReadIsNoReload() {
    Net& n = Fresh(2);
    Machine& a = n.machines[0];
    n.Run(2500);
    const Snapshot whole = a.sample;
    a.sample = {};
    n.Run(150);
    a.sample = whole;
    n.Run(500);
    CHECK(a.world.reloads() == 0 && a.world.leaves() == 0);
    n.Reload(0);
    n.Run(200);
    CHECK(a.world.reloads() == 1 && a.world.leaves() == 1);
    a.sample = {};
    n.Run(1000);
    n.Play(0, "village");
    n.Run(200);
    CHECK(a.world.reloads() == 1 && a.world.leaves() == 2);
}

static void ALongFrameIsNoGap() {
    PlayGap gap;
    CHECK(!gap.Left(false, 100) && !gap.Left(false, 5000) && !gap.Left(true, 6000));
    CHECK(!gap.Left(true, 9000));
    CHECK(!gap.Left(false, 9100) && !gap.Left(true, 9200));
    CHECK(!gap.Left(false, 9300) && !gap.Left(false, 9600) && gap.Left(false, 9601) && !gap.Left(false, 20000) && !gap.Left(true, 20100));
    CHECK(!gap.Left(false, 20200) && gap.Left(true, 25000) && !gap.Left(true, 25016));  // a load that blocked the thread
}

static void AToldDeathIsSpent() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    n.Run(2500);
    b.Add(300, 0);
    n.Run(300);
    b.Find(2000)->hp = -1;
    n.Run(300);
    a.Add(300, 100);
    n.Run(2000);
    CHECK(a.Alive() == 0);
    b.Add(300, 100);
    a.peers.HangUp(n.now);
    n.Run(12000);
    CHECK(b.Alive() == 1);
}

static void FriendElsewhereForgetsToo() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0);
    n.Run(2500);
    a.Find(1000)->hp = -1;
    n.Run(500);
    n.Play(1, "village");
    n.Run(500);
    CHECK(b.world.deaths().size() == 1);
    n.Reload(0);
    n.Run(1000);
    CHECK(a.world.deaths().size() == 0 && b.world.deaths().size() == 0);
}

static void OldDeathsStayDeadElsewhere() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.peers.HangUp(n.now);
    a.Add(300, 0); a.Add(301, 0);
    n.Run(2500);
    a.Find(1000)->hp = -1;
    n.Run(3000);
    n.Play(0, "forest", 4);
    n.Run(1000);
    n.Play(1, "village");
    a.peers.Call(2, n.now);
    n.Run(100);
    while (Link* link = b.peers.Ringing()) link->Accept(n.now);
    n.Run(500);
    CHECK(b.world.deaths().size() == 1);
    a.Find(1001)->hp = -1;
    n.Run(500);
    CHECK(b.world.deaths().size() == 2);
    n.Reload(0);
    n.Play(0, "forest", 4);
    n.Run(1000);
    CHECK(a.world.deaths().size() == 1 && b.world.deaths().size() == 1 && b.world.deaths().at(0).object == 300);
}

static void ThirdOneHearsOfTheDrop() {
    Net& n = Fresh(3);
    Machine &a = n.machines[0], &b = n.machines[1], &c = n.machines[2];
    a.Add(300, 0); b.Add(300, 0);
    n.Play(2, "village");
    n.Run(2500);
    a.Find(1000)->hp = -1;
    n.Run(500);
    CHECK(c.world.deaths().size() == 1);
    // Both at once: neither has heard of the other's reload when it sends its own.
    for (int i = 0; i < 2; ++i) { n.machines[i].sample = {}; n.machines[i].count = 0; }
    n.Run(1000);
    n.Play(0); n.Play(1);
    n.Run(1000);
    CHECK(a.world.deaths().size() == 0 && b.world.deaths().size() == 0 && c.world.deaths().size() == 0);
}

static void KilledBeforeTheyMetDiesAgain() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.peers.HangUp(n.now);
    a.Add(300, 0); b.Add(300, 0);
    n.Run(2500);
    a.Find(1000)->hp = -1;
    n.Run(2000);
    n.Play(1, "forest", 4);  // saved while the enemy was alive there
    n.Run(1000);
    a.peers.Call(2, n.now);
    n.Run(100);
    while (Link* link = b.peers.Ringing()) link->Accept(n.now);
    n.Run(9000);
    CHECK(b.Alive() == 0 && b.kills == 1);
    b.sample = {};
    b.count = 0;
    n.Run(1000);
    n.Play(1, "forest", 4);
    b.Add(300, 0);
    n.Run(9000);
    CHECK(b.Alive() == 0 && b.kills == 2 && a.Alive() == 0);
}

static void DropsWhatItReopened() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(300, 0); b.Add(300, 0);
    n.Run(2500);
    a.Find(1000)->hp = -1;
    n.Run(500);
    CHECK(a.world.deaths().size() == 1 && b.world.deaths().size() == 1);
    n.Reload(0);
    n.Run(500);
    n.Play(0, "forest", 7);  // a new checkpoint before the friend reloads
    n.Run(500);
    n.Reload(1);
    n.Run(500);
    CHECK(a.world.deaths().size() == 0 && b.world.deaths().size() == 0);
}

// A connection lost for a while, not hung up: what died meanwhile is told when it is back.
static void DeathsOfAGapAreTold() {
    Net& n = Fresh(2);
    for (int i = 0; i < 2; ++i) n.machines[i].Add(300, 0);
    n.Run(2500);
    const int follower = n.machines[0].world.claim().deciding() ? 1 : 0;
    n.cut = true;
    n.Run(4000);
    Machine& a = n.machines[follower];
    CHECK(a.Alive() == 1 && a.peers.at(0).state() == State::lost);
    a.npcs[0].hp = -1;
    n.Run(500);
    n.cut = false;
    n.Run(9000);
    CHECK(n.machines[0].Alive() == 0 && n.machines[1].Alive() == 0);
}
static void TwoOffersOfOneEnemy() {
    Net& n = Fresh(4);
    n.Run(2500);
    int decider = 0;
    for (int i = 0; i < 4; ++i) if (n.machines[i].world.claim().deciding()) decider = i;
    for (int i = 0; i < 4; ++i) if (i != decider) n.machines[i].Add(300, 0);
    n.Run(12000);
    for (int i = 0; i < 4; ++i) CHECK(n.machines[i].Alive() == 1);
}

static void OfferedAnotherWithTheSameId() {
    static NpcBook book(1);
    static DeathLog deaths;
    static NpcOrders o;
    const float lara[3]{};
    LocalNpc copy = Npc(50, 300, 0);
    auto step = [&](uint32_t now, size_t count) { o.birthCount = o.eventCount = 0; book.Step(now, 9, true, lara, &copy, count, deaths, o); };
    step(1000, 0);
    book.Offer(2, {2000, 300, {0, 0, 0}, 0, 100, 0, 0, 0}, 1000);
    step(1100, 0);
    CHECK(o.birthCount == 1 && book.Born(o.births[0].key, 50, 1100));
    step(1200, 1);
    book.Offer(2, {2000, 300, {0, 0, 0}, 0, 100, 0, 0, 0}, 1300);
    step(1300, 1);
    CHECK(o.birthCount == 0);
    book.Offer(2, {2000, 301, {0, 0, 0}, 0, 100, 0, 0, 0}, 1400);
    step(1400, 1);
    CHECK(o.birthCount == 1 && o.births[0].object == 301);
    CHECK(book.Born(o.births[0].key, 0, 1400));
    book.PeerReloaded(2);
    book.Offer(2, {2000, 300, {0, 0, 0}, 0, 100, 0, 0, 0}, 1500);
    step(1500, 1);
    CHECK(o.birthCount == 1 && o.births[0].object == 300);  // the friend's ids start again
}

static void SceneActorsAreNotCopied() {
    for (int actor = 0; actor < 2; ++actor) for (int offered = 0; offered < 2; ++offered) {
        NpcBook book(1);
        static DeathLog deaths;
        static NpcOrders o;
        const float lara[3]{};
        const HitMark marks[kMarks]{};
        const NpcEntry e{77, 300, {500, 0, 0}, 0, 100, 0x800u | (actor ? kNpcSceneActor : 0), 0, 0};
        size_t births = 0;
        for (uint32_t now = 1000; now < 16000; now += 1000) {
            o.birthCount = o.eventCount = 0;
            if (offered) book.Offer(2, e, now); else book.SetShared(1, &e, 1, marks, 0, now);
            book.Step(now, 9, offered, lara, nullptr, 0, deaths, o);
            births += o.birthCount;
        }
        CHECK((births != 0) == !actor);
    }
    {   // it becomes one before the copy is there
        NpcBook book(1);
        static DeathLog deaths;
        static NpcOrders o;
        const float lara[3]{};
        NpcEntry e{77, 300, {500, 0, 0}, 0, 100, 0x800, 0, 0};
        book.Step(900, 9, true, lara, nullptr, 0, deaths, o);
        book.Offer(2, e, 1000);
        o.birthCount = o.eventCount = 0;
        book.Step(1000, 9, true, lara, nullptr, 0, deaths, o);
        CHECK(o.birthCount == 1 && book.Wanted(o.births[0].key));
        e.flags |= kNpcSceneActor;
        book.Offer(2, e, 1100);
        CHECK(!book.Wanted(o.births[0].key));
    }
}

static void LapsedBirth() {
    static NpcBook book;
    static DeathLog deaths;
    static NpcOrders o;
    auto step = [&](uint32_t now, bool listed) {
        o.birthCount = o.eventCount = 0;
        const float lara[3]{};
        const NpcEntry e{77, 300, {500, 0, 0}, 0, 100, 0, 0, 0};
        const HitMark marks[kMarks]{};
        book.SetShared(1, &e, listed, marks, 0, now);
        book.Step(now, 9, false, lara, nullptr, 0, deaths, o);
    };
    step(1000, true);
    step(7000, true);
    CHECK(o.birthCount == 1 && book.Wanted(o.births[0].key));
    const uint32_t key = o.births[0].key;
    step(7100, false);
    step(9000, false);
    CHECK(!book.Wanted(key) && !book.Born(key, 5000, 9000));
    CHECK(!book.Wanted(0));
}

static void KilledBeforeItsCopyWasListed() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    n.Run(2500);
    b.Add(300, 0);
    a.canCreate = false;
    n.Run(5300);  // offered, not created yet
    b.Find(2000)->hp = -1;
    a.canCreate = true;
    n.Run(20000);
    CHECK(a.births == 1 && a.Alive() == 0 && b.Alive() == 0 && b.births == 0);
}

static void KilledBeforePairing() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    n.Run(2500);
    b.Add(300, 0);
    n.Run(300);
    b.Find(2000)->hp = -1;
    n.Run(300);
    a.Add(300, 100);  // the same enemy, a moment later
    a.Add(301, 100);
    n.Run(9000);
    CHECK(a.Alive() == 1 && a.Alive(301) == 1 && b.Alive(300) == 0);
    a.Add(300, 100);  // a new one is not the dead one
    n.Run(9000);
    CHECK(a.Alive(300) == 1 && b.Alive(300) == 1);
}

static void AnOldKillIsNotTold() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    n.Run(2500);
    b.Add(300, 0);
    n.Run(300);
    b.Find(2000)->hp = -1;
    n.Run(8000);
    a.Add(300, 100);
    n.Run(9000);
    CHECK(a.Alive() == 1 && b.Alive() == 1);
}

static void OldOriginsAreForgotten() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    b.Add(300, 0);
    n.Run(9000);
    CHECK(a.births == 1 && b.world.book().paired() == 1);
    b.nextId = 2000;
    n.Reload(1);
    b.Add(301, 0);  // the old id, another animal
    n.Run(12000);
    CHECK(b.world.book().paired() == 2 && a.Alive(301) == 1 && a.Alive(300) == 1 && b.Alive(301) == 1);
}

static void OriginNeedsTypeAndPlace() {
    static NpcBook book(5);
    const HitMark marks[kMarks]{};
    static DeathLog deaths;
    static NpcOrders o;
    const float lara[3]{};
    const LocalNpc locals[] = {Npc(1, 300, 0), Npc(2, 301, 0)};
    const NpcEntry entries[] = {{70, 300, {kPairRange + 10, 0, 0}, 0, 100, 0, 1, 5}, {71, 302, {0, 0, 0}, 0, 100, 0, 2, 5}};
    book.SetShared(1, entries, 2, marks, 0, 1000);
    book.Step(1000, 9, false, lara, locals, 2, deaths, o);
    CHECK(!book.SharedOf(1) && !book.SharedOf(2));
}

static void ItemsBelongToSomeone() {
    ItemSet set;
    CHECK(set.AddItem({247, 2}) && set.AddTrait(7));
    CHECK(set.AddItem({15, 14}, 0) && !set.AddItem({15, 14}, 2) && set.AddTrait(9, 1));
    CHECK(set.ownItem(0) && !set.friendHasItem(0) && !set.ownItem(1) && set.friendHasItem(1));
    CHECK(set.ownTrait(0) && !set.friendHasTrait(0) && set.friendHasTrait(1) && !set.ownTrait(1));
    set.ForgetPeer(0);
    CHECK(set.items() == 2 && set.friendHasItem(1));  // slot 2 has it too
    set.ForgetPeer(2); set.ForgetPeer(1);
    CHECK(set.items() == 1 && set.traits() == 1 && set.item(0).type == 2 && set.trait(0) == 7);
    CHECK(!set.AddItem({247, 2}, 1) && set.friendHasItem(0));
    set.DisownItem(2); set.DisownTrait(7);
    CHECK(set.items() == 1 && !set.ownItem(0) && set.traits() == 0);

    Net& n = Fresh(2);
    n.machines[0].world.ShareItem(n.machines[0].peers, {15, 14});
    n.Run(300);
    CHECK(n.machines[1].world.items().items() == 1 && n.machines[1].world.items().friendHasItem(0));
    for (int i = 0; i < 2; ++i) n.machines[i].peers.HangUp(n.now);
    n.Run(300);
    CHECK(n.machines[1].world.items().items() == 0 && n.machines[0].world.items().items() == 1);

    n.players = 3;
    n.machines[2].world.SetSelf(3);
    n.Play(2);
    n.machines[1].world.items().AddItem({15, 14}, 0);
    n.machines[1].peers.Call(3, n.now);
    n.Run(100);
    while (Link* link = n.machines[2].peers.Ringing()) link->Accept(n.now);
    n.Run(300);
    CHECK(n.machines[2].peers.connected() == 1 && n.machines[2].world.items().items() == 0);  // only the owner tells
}

static void TwoEnemiesEach(Net& n, bool sameIds) {
    for (int i = 0; i < n.players; ++i) {
        if (sameIds) n.machines[i].nextId = 1000;
        n.machines[i].Add(300, 0);
        n.machines[i].Add(300, 4000);
    }
    n.Run(2500);
}

static void KillsEarlyInAPauseCount() {
    for (int players : {2, 3})
        for (int killer = 1; killer < players; ++killer)
            for (uint32_t at : {200, 2000, 5000}) {
                Net& n = Fresh(players);
                TwoEnemiesEach(n, false);
                n.machines[0].sample.flags |= Paused;
                n.Run(at);
                n.machines[killer].npcs[0].hp = -1;
                n.Run(8000 - at);
                n.machines[0].sample.flags &= ~uint32_t(Paused);
                n.Run(9000);
                for (int i = 0; i < players; ++i) CHECK(n.machines[i].Alive() == 1);
                n.Reload(killer);
                n.machines[killer].Add(300, 0);
                n.machines[killer].Add(300, 4000);
                n.Run(14000);
                for (int i = 0; i < players; ++i) CHECK(n.machines[i].Alive() == 1);
            }
}

// The paused game hears of the kill twice, as a hit and as a death; the neighbour of the same type must live.
static void AKillDuringAPauseTakesOne() {
    Net& n = Fresh(2);
    for (int i = 0; i < 2; ++i) for (float x : {0.f, 200.f}) n.machines[i].Add(300, x);
    n.Run(2500);
    n.machines[0].sample.flags |= Paused;
    n.Run(200);
    n.machines[1].npcs[0].hp = -1;
    n.Run(7800);
    n.machines[0].sample.flags &= ~uint32_t(Paused);
    n.Run(12000);
    CHECK(n.machines[0].Alive() == 1 && n.machines[1].Alive() == 1);
    n.machines[1].sample = {};
    n.machines[1].count = 0;
    n.Run(12000);
    CHECK(n.machines[0].world.claim().deciding() && n.machines[0].Alive() == 1);
}

// The paused game comes back just as the killer takes over, and both tell the death.
static void ADeathToldByTwoTakesOne() {
    for (uint32_t delay : {0, 100})
        for (int players : {2, 3})
            for (uint32_t at : {100, 1500})
                for (uint32_t length = 2850; length <= 3250; length += 50) {
                    const int killer = players - 1;
                    Net& n = Fresh(players);
                    n.delay = delay;
                    for (int i = 0; i < players; ++i) for (float x : {0.f, 1500.f}) n.machines[i].Add(300, x);
                    n.Run(2500);
                    n.machines[0].sample.flags |= Paused;
                    n.Run(at);
                    n.machines[killer].npcs[0].hp = -1;
                    n.Run(length - at);
                    n.machines[0].sample.flags &= ~uint32_t(Paused);
                    n.Run(14000);
                    for (int i = 0; i < players; ++i) CHECK(n.machines[i].Alive() == 1);
                    n.machines[0].sample = {};
                    n.machines[0].count = 0;
                    n.Run(16000);
                    for (int i = 1; i < players; ++i) CHECK(n.machines[i].Alive() == 1);
                }
}

// Run 20261224-011125: a friend returns with the one enemy that lives, takes over, and has the death of another on record.
static void TheLivingNeighbourOfADeadOneLives() {
    for (uint32_t alone : {1200, 9000}) {  // how long the friend decides for itself before they meet
        Net& n = Fresh(2);
        Machine &a = n.machines[0], &b = n.machines[1];
        a.peers.HangUp(n.now); b.peers.HangUp(n.now);
        n.Run(300);
        a.sample = {};
        b.Add(300, 0); b.Add(300, 500);
        n.Run(3000);
        b.Find(2000)->hp = -1;
        n.Run(5000);
        n.Play(0);
        a.Add(300, 500);
        n.Run(alone);
        b.peers.Call(1, n.now);
        n.Run(100);
        while (Link* link = a.peers.Ringing()) link->Accept(n.now);
        n.Run(12000);
        CHECK(a.world.claim().deciding() && a.world.deaths().size() == 1);
        CHECK(a.kills == 0 && a.births == 0 && a.Alive() == 1 && b.Alive() == 1 && b.Find(2001)->hp == 100);
        b.Find(2001)->hp = -1;  // what dies after that counts
        n.Run(9000);
        CHECK(a.Alive() == 0 && b.Alive() == 0);
    }
}

// The third one still has it dead, so the two who went back must lose it again.
static void TwoReloadsDoNotUndoTheThirdOnesKill() {
    Net& n = Fresh(3);
    for (int i = 0; i < 3; ++i) n.machines[i].Add(300, 0);
    n.Run(3000);
    n.machines[2].npcs[0].hp = -1;
    n.Run(1000);
    for (int i = 0; i < 2; ++i) { n.machines[i].sample = {}; n.machines[i].count = 0; }
    n.Run(1000);
    for (int i = 0; i < 2; ++i) { n.Play(i); n.machines[i].Add(300, 0); }
    n.Run(16000);
    for (auto& m : {&n.machines[0], &n.machines[1], &n.machines[2]}) CHECK(m->Alive() == 0);
}

// The follower came late and never had the dead one; its own enemy lived on in the deciding game.
static void WhatLivedWithTheLastDeciderLives() {
    for (uint32_t together : {2000, 4000, 9000}) {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.peers.HangUp(n.now);
    b.sample = {};
    a.Add(300, 0); a.Add(300, 500);
    n.Run(2500);
    a.Find(1000)->hp = -1;
    n.Run(1000);
    n.Play(1);
    a.peers.Call(2, n.now);
    n.Run(100);
    while (Link* link = b.peers.Ringing()) link->Accept(n.now);
    b.Add(300, 500);
    n.Run(together);
    CHECK(a.world.claim().deciding() && b.Alive() == 1 && b.world.book().paired() == 1);
    a.sample = {}; a.count = 0;
    n.Run(12000);
    CHECK(b.world.claim().deciding() && b.Alive() == 1);
    }
}

// Three games; the first decides, is paused and gives way. Every hit counts once, whichever lists were lost.
static void HitsAtAHandoverCountOnce() {
    for (bool lost : {false, true})
        for (uint32_t delay : {0, 100})
            for (uint32_t before : {50, 100, 150, 1000}) {
                Net& n = Fresh(3);
                n.delay = delay;
                for (int i = 0; i < 3; ++i) n.machines[i].Add(300, 0);
                n.Run(4000);
                CHECK(n.machines[0].world.claim().deciding());
                n.lossEvery = lost ? 1 : 0;
                n.machines[0].npcs[0].hp -= 30;
                n.machines[2].npcs[0].hp -= 20;
                n.Run(before);
                n.machines[0].sample.flags |= Paused;
                n.Run(100);
                n.machines[1].npcs[0].hp -= 7;
                n.machines[2].npcs[0].hp -= 5;
                n.Run(200);
                n.lossEvery = 0;
                n.Run(6000);
                CHECK(n.machines[1].world.claim().deciding());
                n.machines[0].sample.flags &= ~uint32_t(Paused);
                n.Run(6000);
                for (int i = 0; i < 3; ++i) CHECK(n.machines[i].npcs[0].hp == 38);
            }
}

// Run 20261224-012018: a friend with a lower id comes back and takes over just after the local player's hit.
static void AHitJustBeforeAFriendTakesOverCounts() {
    for (uint32_t since = 0; since <= 400; since += 50) {
        Net& n = Fresh(2);
        Machine &a = n.machines[0], &b = n.machines[1];
        a.peers.HangUp(n.now); b.peers.HangUp(n.now);
        n.Run(300);
        a.Add(300, 0); b.Add(300, 0);
        n.Run(2000);
        b.npcs[0].hp = 50;  // hits from before they met belong to another history
        n.Run(1000);
        b.npcs[0].hp = 100;
        n.Run(300);
        n.delay = 50;
        b.peers.Call(1, n.now);
        for (int i = 0; i < 40 && !b.peers.connected(); ++i) { n.Run(50); while (Link* link = a.peers.Ringing()) link->Accept(n.now); }
        CHECK(b.peers.connected() == 1);
        n.Run(since);
        b.npcs[0].hp -= 40;
        n.Run(5000);
        CHECK(a.world.claim().deciding() && a.npcs[0].hp == 60 && b.npcs[0].hp == 60);
    }
}

// The lists of the deciding game do not come through, so another one takes over; then the connection is back.
static void HitsOfALostConnectionCountOnce() {
    Net& n = Fresh(2);
    for (int i = 0; i < 2; ++i) n.machines[i].Add(300, 0);
    n.Run(3000);
    n.machines[1].npcs[0].hp -= 10;
    n.Run(1000);
    n.cut = true;
    n.Run(4000);
    CHECK(n.machines[1].world.claim().deciding());
    n.machines[0].npcs[0].hp -= 20;
    n.machines[1].npcs[0].hp -= 15;
    n.Run(1000);
    n.cut = false;
    n.Run(8000);
    CHECK(n.machines[0].npcs[0].hp == 55 && n.machines[1].npcs[0].hp == 55);
}

// The deciding game changes at every pause; lists get lost and messages come late. No hit may be lost or count twice.
static void EveryHitCountsOnce() {
    uint32_t seed = 1;
    auto random = [&](uint32_t below) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % below; };
    for (int session = 0; session < 150; ++session) {
        Net& n = Fresh(session % 2 ? 3 : 4);
        for (int i = 0; i < n.players; ++i) n.machines[i].Add(300, 0, 1000000);
        n.Run(4000);
        int left = 1000000;
        for (int step = 0; step < 30; ++step) {
            Machine& m = n.machines[random(uint32_t(n.players))];
            switch (random(6)) {
            case 5: n.stalls = n.cut = true; n.Run(500 + random(6000)); n.EndStall(random(2000)); break;
            case 0: n.lossEvery = int(random(4)); break;
            case 1: n.delay = random(4) * 50; break;
            case 2: m.sample.flags ^= Paused; break;
            default: if (!(m.sample.flags & Paused)) { const int hit = 1 + int(random(50)); m.npcs[0].hp -= hit; left -= hit; } break;
            }
            n.Run(50 + random(random(3) ? 200 : 4000));
        }
        n.lossEvery = 0;
        for (int i = 0; i < n.players; ++i) n.machines[i].sample.flags &= ~uint32_t(Paused);
        n.Run(8000);
        for (int i = 0; i < n.players; ++i) CHECK(n.machines[i].count == 1 && n.machines[i].npcs[0].hp == left);
        if (failures) { printf("EveryHitCountsOnce: session %d\n", session); return; }
    }
}

static void ASecondSaveAtOneCampCounts() {
    for (bool again : {false, true}) {
        Net& n = Fresh(2);
        Machine &a = n.machines[0], &b = n.machines[1];
        a.Add(300, 0); b.Add(300, 0);
        n.Run(1000);
        a.savedAt = b.savedAt = 70;  // known late, but no new save
        n.Run(2000);
        a.Find(1000)->hp = -1;
        n.Run(1000);
        CHECK(a.Alive() == 0 && b.Alive() == 0);
        if (again) a.savedAt = b.savedAt = 71;
        n.Run(500);
        a.savedAt = 0;  // not read
        n.Run(500);
        a.savedAt = again ? 71 : 70;
        for (int i = 0; i < 2; ++i) { n.machines[i].sample = {}; n.machines[i].count = 0; }
        n.Run(1000);
        for (int i = 0; i < 2; ++i) { n.Play(i); if (!again) n.machines[i].Add(300, 0); }  // the second save holds the death
        n.Run(14000);
        CHECK(a.Alive() == !again && b.Alive() == !again && a.world.deaths().size() == again);
        CHECK(a.world.checkpoints() == 1u + again);
    }
}

static void MarksOfThoseWhoLeftGoFirst() {
    static NpcBook book(1);
    static DeathLog deaths;
    static NpcOrders o;
    const float lara[3]{};
    const LocalNpc npc = Npc(50, 300, 0);
    book.Step(1000, 9, true, lara, &npc, 1, deaths, o);
    for (uint32_t number = 1; number <= 3; ++number) for (uint64_t from : {2, 3, 4}) if (from != 2 || number == 1) book.Damage(from, {50, 1, 0, number});
    const uint32_t friends[kMaxPeers] = {2, 4, 5};
    book.SetFriends(friends);
    book.Damage(5, {50, 1, 0, 8});
    HitMark marks[kMarks];
    book.Marks(marks);
    uint32_t of[6]{};
    for (const auto& mark : marks) if (mark.account < 6) of[mark.account] = mark.number;
    CHECK(of[1] && of[2] == 1 && !of[3] && of[4] == 3 && of[5] == 8);
}

static void APausedGameOfASilentFriendDecidesForGood() {
    AreaClaim claim;
    claim.SetSelf(2);
    claim.Heard(1, 9, 1000);
    for (uint32_t now = 500; now < 1000; now += 50) claim.Update(now, 9, false);
    claim.Heard(1, 9, 1100);
    unsigned changes = 0;
    uint64_t last = 0;
    for (uint32_t now = 1100; now < 9000; now += 50) {
        claim.Update(now, 9, true);
        changes += claim.decider() != last;
        last = claim.decider();
    }
    CHECK(last == 2 && changes == 2);
}

// Hits told before a stall arrive after it, when they were already told again.
static void AHitThatComesLateCountsOnce() {
    for (uint32_t late : {0, 300, 700, 1500})
        for (int kill = 0; kill < 2; ++kill) {
            Net& n = Fresh(2);
            n.stalls = true;
            for (int i = 0; i < 2; ++i) { n.machines[i].Add(300, 0, 1000); n.machines[i].Add(301, 100, 1000); }
            n.Run(3000);
            n.cut = true;
            n.machines[1].npcs[0].hp -= 100;
            if (kill) n.machines[1].npcs[1].hp = -1;
            n.Run(3300);
            CHECK(n.machines[0].world.claim().deciding() && n.machines[1].world.claim().deciding());
            n.EndStall(late);
            n.Run(9000);
            for (int i = 0; i < 2; ++i) CHECK(n.machines[i].Alive() == 2 - kill && n.machines[i].Find(n.machines[i].npcs[0].id)->hp == 900);
        }
}

// Each kills its own copy of the same enemy while they are apart, so each has a death on record that it never used.
static void KilledTwiceApartTakesOne() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    for (int i = 0; i < 2; ++i) { n.machines[i].Add(300, 0); n.machines[i].Add(300, 1500); }
    n.Run(3000);
    a.peers.HangUp(n.now); b.peers.HangUp(n.now);
    n.Run(4000);
    a.npcs[0].hp = -1;
    n.Run(7000);
    b.npcs[0].hp = -1;
    n.Run(3000);
    a.peers.Call(2, n.now);
    n.Run(100);
    while (Link* link = b.peers.Ringing()) link->Accept(n.now);
    n.Run(15000);
    for (int i = 0; i < 2; ++i) CHECK(n.machines[i].Alive() == 1 && n.machines[i].npcs[1].hp == 100 && n.machines[i].births == 0);
}

// Apart, each kills another one of three. Together both are dead, though the two left over pair up at first.
static void EachKillsAnotherApart() {
    for (uint32_t between : {500, 3000, 7000})
        for (int first = 0; first < 2; ++first) {
            Net& n = Fresh(2);
            n.stalls = first != 0;
            for (int i = 0; i < 2; ++i) for (float x : {0.f, 900.f, 1800.f}) n.machines[i].Add(300, x);
            n.Run(3000);
            n.cut = true;
            n.Run(4000);
            n.machines[first].npcs[first].hp = -1;
            n.Run(between);
            n.machines[1 - first].npcs[1 - first].hp = -1;
            for (int i = 0; i < 2; ++i) n.machines[i].npcs[1 - i].position[0] += 40;  // those who live walk on
            n.Run(1000);
            n.EndStall(0);
            n.Run(15000);
            for (int i = 0; i < 2; ++i) CHECK(n.machines[i].Alive() == 1 && n.machines[i].npcs[2].hp == 100 && n.machines[i].births == 0);
        }
}

// The deciding game hears of a kill at the reconnect and carries it out 5 s later. The killer must not make a copy meanwhile.
static void AKillerMakesNoCopyOfTheDead() {
    for (uint32_t delay : {50, 100, 300})
        for (int again = 0; again < 2; ++again) {
            Net& n = Fresh(2);
            n.delay = delay;
            for (int i = 0; i < 2; ++i) n.machines[i].Add(300, 0);
            n.Run(3000);
            n.cut = true;
            n.Run(4000);
            n.machines[1].npcs[0].hp = -1;
            n.machines[0].npcs[0].position[0] = 1000;  // it lives there and walks on
            n.Run(1000);
            n.cut = false;
            if (again) { n.Run(4300); n.cut = true; n.Run(8000); n.cut = false; }
            n.Run(15000);
            for (int i = 0; i < 2; ++i) CHECK(n.machines[i].Alive() == 0 && n.machines[i].births == 0);
        }
}

// The second game only has a copy, and has hit something. The first goes back to where its script has not made that enemy yet.
static void ACopyGoesWithTheDecidersReload() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    a.Add(301, 0, 1000); b.Add(301, 0, 1000);
    a.Add(300, 0);
    n.Run(9000);
    CHECK(b.births == 1 && b.Alive() == 2);
    b.npcs[0].hp -= 100;
    n.Run(1000);
    n.Reload(0);
    a.Add(301, 0, 1000);
    n.Run(8000);
    a.Add(300, 0);
    n.Run(8000);
    CHECK(a.births == 0 && a.Alive() == 2 && b.Alive() == 2 && a.npcs[0].hp == 900 && b.npcs[0].hp == 900);
}

// The deciding game passes on a death that its own reload undid: it will repeat it, and the friend's enemy proves nothing.
static void ADeathStillToComeIsNoOtherEnemys() {
    Net& n = Fresh(3);
    Machine &a = n.machines[0], &b = n.machines[1], &c = n.machines[2];
    a.Add(300, 0); c.Add(300, 0);
    b.peers.HangUp(n.now);
    n.Run(4000);
    c.npcs[0].hp = -1;
    n.Run(1000);
    CHECK(a.Alive() == 0 && b.world.deaths().size() == 0);
    n.Reload(0);
    a.Add(300, 0);
    c.sample = {}; c.count = 0;
    b.sample = {};
    n.Run(2500);
    n.Play(1);
    b.Add(300, 0);
    a.peers.Call(2, n.now);
    n.Run(100);
    while (Link* link = b.peers.Ringing()) link->Accept(n.now);
    n.Run(1000);
    CHECK(a.world.claim().deciding() && a.Alive() == 1 && b.world.book().paired() == 1);
    n.Run(12000);
    CHECK(a.Alive() == 0 && b.Alive() == 0);
}

// Fire hurts every frame. Those hits, counted long ago, must not push out one that still waits for its enemy.
static void AWaitingHitOutlastsAFire() {
    Net& n = Fresh(2);
    Machine &a = n.machines[0], &b = n.machines[1];
    for (int i = 0; i < 2; ++i) { n.machines[i].Add(300, 0, 5000); n.machines[i].Add(301, 0, 5000); }
    n.Run(3000);
    b.Add(302, 0, 1000);
    n.Run(100);
    b.npcs[2].hp -= 100;
    for (int i = 0; i < 60; ++i) { --b.npcs[0].hp; --b.npcs[1].hp; n.Run(50); }
    a.Add(302, 0, 1000);
    n.Run(3000);
    CHECK(a.npcs[0].hp == 4940 && b.npcs[1].hp == 4940 && a.npcs[2].hp == 900 && b.npcs[2].hp == 900);
}

// Three games; the second reloads and decides while the third one's enemy is still hurt.
static void AReloadedDeciderHearsOfOldHits() {
    Net& n = Fresh(3);
    for (int i = 0; i < 3; ++i) n.machines[i].Add(300, 0, 1000);
    n.Run(3000);
    n.machines[2].npcs[0].hp -= 300;
    n.Run(1000);
    n.machines[0].sample = {}; n.machines[0].count = 0;
    n.Reload(1);
    n.machines[2].sample.flags |= Paused;  // or it would decide first
    n.machines[1].Add(300, 0, 1000);
    n.Run(5000);
    CHECK(n.machines[1].world.claim().deciding());
    n.machines[2].sample.flags &= ~uint32_t(Paused);
    n.Run(5000);
    CHECK(n.machines[1].npcs[0].hp == 700 && n.machines[2].npcs[0].hp == 700);
}

// The deciding game goes back to its checkpoint: like kills, the hits of the others stay, and count once with the next one.
static void HitsOutliveTheDecidersReload() {
    Net& n = Fresh(3);
    for (int i = 0; i < 3; ++i) n.machines[i].Add(300, 0, 1000);
    n.Run(3000);
    n.machines[2].npcs[0].hp -= 300;
    n.Run(1000);
    n.Reload(0);
    n.machines[0].Add(300, 0, 1000);
    n.Run(5000);
    CHECK(n.machines[0].world.claim().deciding() && n.machines[2].npcs[0].hp == 700);
    n.machines[2].npcs[0].hp -= 50;
    n.Run(1000);
    n.machines[0].sample = {}; n.machines[0].count = 0;
    n.Run(8000);
    CHECK(n.machines[1].world.claim().deciding() && n.machines[1].npcs[0].hp == 650 && n.machines[2].npcs[0].hp == 650);
}

static void TwoDeathsStayTwo() {
    const DeathEvent x{100, 300, {0, 0, 0}, 7, 0, 0, 0}, xAgain{51, 300, {40, 0, 0}, 7, 0, 0, 0}, y{52, 300, {300, 0, 0}, 7, 0, 0, 0};
    const float at[3]{300, 0, 0};
    for (int order = 0; order < 3; ++order) {
        DeathLog log;
        if (order == 0) log.Add(x, 1, true, 10000);
        log.Add(xAgain, 2, true, 10000);
        if (order == 1) log.Add(x, 1, true, 10000);
        log.Add(y, 2, false, 12800);
        if (order == 2) log.Add(x, 1, true, 12800);
        for (int again = 0; again < 2; ++again) { log.Add(xAgain, 2, true, 13000); log.Add(x, 3, true, 13000); log.Add(y, 1, false, 13000); }
        CHECK(log.size() == 2);
        CHECK(log.Take(7, 300, at, 13000));
        CHECK(!log.Take(7, 300, at, 13000));
    }
}

static void DeciderChangesDuringAPause() {
    for (bool sameIds : {false, true}) {
        Net& n = Fresh(3);
        TwoEnemiesEach(n, sameIds);
        n.machines[2].sample.flags |= Paused;
        n.Run(500);
        n.machines[0].sample = {};
        n.machines[0].count = 0;
        n.Run(6000);
        CHECK(n.machines[1].world.claim().deciding());
        n.machines[1].npcs[0].hp = -1;
        n.Run(1500);
        n.machines[2].sample.flags &= ~uint32_t(Paused);
        n.Run(15000);
        CHECK(n.machines[1].Alive() == 1 && n.machines[2].Alive() == 1);
    }
}

int main() {
    NpcWire(); EventWire(); AskGoesRoundTheWire(); UnknownPhaseIsRefused(); Assembly(); Claims(); Deaths();
    SameEnemies(); TwinsKeepTheirPair(); DamageBothWays(); MissingAreCreated(); OwnEnemyTakesTheFreeOne();
    OffersComeBackToTheirOriginals(); FarApartAreDifferent(); TogetherTheyKill(); CannotCreate(); DespawnIsNoDeath();
    FollowerReloads(); DeciderReloads(); NewDeciderKillsWhatIsDead(); BothReload(); EarlierCheckpointStays();
    NothingBeforeAClaim(); FourPlayers(); OnlyLinkedSenders(); Items(); LateJoiner(); ReconnectKillsNobody();
    ALongFrameIsNoGap(); AToldDeathIsSpent(); FriendElsewhereForgetsToo(); DropsWhatItReopened(); KilledBeforeTheyMetDiesAgain(); OldDeathsStayDeadElsewhere(); ThirdOneHearsOfTheDrop(); OfferedAnotherWithTheSameId(); DeathsOfAGapAreTold(); TwoOffersOfOneEnemy();
    APausedGameDoesNotDecide(); ReloadDuringAGap(); HitsDuringAPauseCount(); ADeathToldDuringAPauseIsSpent(); OneOfThreeWasCutOff(); KillsEarlyInAPauseCount(); AKillDuringAPauseTakesOne(); ADeathToldByTwoTakesOne(); TwoDeathsStayTwo(); DeciderChangesDuringAPause();
    TheLivingNeighbourOfADeadOneLives(); TwoReloadsDoNotUndoTheThirdOnesKill(); WhatLivedWithTheLastDeciderLives(); HitsAtAHandoverCountOnce(); AHitJustBeforeAFriendTakesOverCounts(); HitsOfALostConnectionCountOnce();
    CostumesAreTold(); GearIsTold(); GearAsTheActingPlayers(); PartsOfHundredsOfThings(); EveryHitCountsOnce(); ASecondSaveAtOneCampCounts(); AHitThatComesLateCountsOnce(); APausedGameOfASilentFriendDecidesForGood(); KilledTwiceApartTakesOne(); EachKillsAnotherApart(); AKillerMakesNoCopyOfTheDead(); ACopyGoesWithTheDecidersReload(); ADeathStillToComeIsNoOtherEnemys(); AWaitingHitOutlastsAFire(); AReloadedDeciderHearsOfOldHits(); HitsOutliveTheDecidersReload(); MarksOfThoseWhoLeftGoFirst();
    KillsAfterTheOwnReloadStay(); AReloadElsewhereUndoesNothingHere(); AReloadToldAgainAfterACall(); AReloadIsHeardOnce(); ACopyBornDeadKillsNobody();
    ALostKillIsToldAgain(); OffersFromBeforeTheListMakeNoTwin(); AloneAfterAReload(); FriendElsewhereDoesNotCount(); AFailedReadIsNoReload(); LapsedBirth(); SceneActorsAreNotCopied(); KilledBeforeItsCopyWasListed();
    KilledBeforePairing(); AnOldKillIsNotTold(); OldOriginsAreForgotten(); OriginNeedsTypeAndPlace(); ItemsBelongToSomeone();
    printf(failures ? "world_test: FAILED\n" : "world_test: ok\n");
    return failures != 0;
}

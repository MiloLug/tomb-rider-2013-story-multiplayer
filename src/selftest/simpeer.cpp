#include "selftest/simpeer.h"

#include <string.h>

#include "core/peers.h"

namespace simpeer {
namespace {

constexpr int kFirstChannel = 7, kLastChannel = 10, kReliable = 9;
struct Message { int channel; uint32_t due; size_t size; uint8_t data[1200]; };
uint32_t g_now, g_delay, g_spread = 1;
struct Queue {
    Message items[256];
    size_t count = 0;
    void Push(int channel, const void* data, size_t size) {
        if (count == 256 || size > sizeof items[0].data || channel < kFirstChannel || channel > kLastChannel) return;
        items[count].channel = channel;
        g_spread = g_spread * 1664525u + 1013904223u;
        items[count].due = g_now + g_delay + (channel != kReliable && g_delay ? (g_spread >> 8) % g_delay : 0);
        items[count].size = size;
        memcpy(items[count++].data, data, size);
    }
};
Queue g_toMod, g_toPeer;

void SendLink(void*, uint64_t, const coop::Packet& packet) { g_toMod.Push(7, &packet, sizeof packet); }
void SendWorld(void*, uint64_t, bool reliable, const void* data, size_t size) { g_toMod.Push(reliable ? 9 : 10, data, size); }

struct Friend {
    coop::Peers peers{SendLink, nullptr};
    coop::World world{SendWorld, nullptr};
    coop::LocalNpc npcs[coop::kNpcMax]{};
    size_t count = 0;
    uint32_t nextId = 9000, damages = 0;
    float position[3]{};
    bool placed = false;
    coop::ScenePhase phase{};
    coop::Snapshot own{};
    uint32_t posedAt = 0, poses = 0;
};
Friend* g_friend;
uint64_t g_id, g_self;

void Step(uint32_t now, const float lara[3]) {
    static coop::NpcOrders o;
    o.driveCount = o.healthCount = o.killCount = o.removalCount = o.birthCount = o.eventCount = o.offerCount = 0;
    g_friend->world.Step(now, g_friend->peers, lara, g_friend->npcs, g_friend->count, o);
    for (size_t i = 0; i < o.driveCount; ++i) if (auto* n = Npc(o.drives[i].local)) memcpy(n->position, o.drives[i].position, sizeof n->position);
    for (size_t i = 0; i < o.healthCount; ++i) if (auto* n = Npc(o.healths[i].local)) n->hp = o.healths[i].hp;
    for (size_t i = 0; i < o.killCount; ++i) if (auto* n = Npc(o.kills[i])) n->hp = -1;
    for (size_t i = 0; i < o.removalCount; ++i) DropNpc(o.removals[i]);
    for (size_t i = 0; i < o.birthCount; ++i) {
        const auto& b = o.births[i];
        PutNpc(g_friend->nextId, b.object, b.position, b.hp);
        g_friend->world.book().Born(b.key, g_friend->nextId++, now);
    }
}

}  // namespace

void Start(bool decides, uint64_t self) {
    Stop();
    g_friend = new Friend;
    g_self = self;
    g_id = decides ? 1 : ~uint64_t(0) - 1;
    g_friend->world.SetSelf(g_id);
}
void Stop() {
    delete g_friend;
    g_friend = nullptr;
    g_id = 0;
    g_toMod.count = g_toPeer.count = 0;
    g_delay = 0;
}
uint64_t Id() { return g_id; }
void Deliver(int channel, const void* data, size_t size) { if (g_friend) g_toPeer.Push(channel, data, size); }
bool Take(int channel, void* out, size_t capacity, uint32_t* size) {
    for (size_t i = 0; i < g_toMod.count; ++i) {
        if (g_toMod.items[i].channel != channel) continue;
        if (int32_t(g_now - g_toMod.items[i].due) < 0) { if (channel == kReliable) return false; continue; }
        *size = uint32_t(g_toMod.items[i].size);
        const bool fits = *size <= capacity;
        if (fits) memcpy(out, g_toMod.items[i].data, *size);
        memmove(g_toMod.items + i, g_toMod.items + i + 1, (--g_toMod.count - i) * sizeof *g_toMod.items);
        return fits;
    }
    return false;
}

void Tick(uint32_t now, const coop::Snapshot& local) {
    g_now = now;
    if (!g_friend) return;
    Friend& f = *g_friend;
    for (size_t i = 0; i < g_toPeer.count; ++i) {
        const Message& m = g_toPeer.items[i];
        coop::EventMessage e;
        if (m.channel == 7) f.peers.Receive(g_self, m.data, m.size, now);
        else if (m.channel == 10) f.world.ReceiveNpcs(f.peers, g_self, m.data, m.size, now);
        else if (m.channel == 9) {
            if (coop::DecodeEvent(m.data, m.size, e) && e.type == coop::EventType::damage) ++f.damages;
            if (f.world.ReceiveEvent(f.peers, g_self, m.data, m.size, now, e) && e.type == coop::EventType::scene) f.phase = e.scene.phase;
        }
    }
    g_toPeer.count = 0;
    while (coop::Link* link = f.peers.Ringing()) link->Accept(now);
    coop::Snapshot own = local;
    if (own.flags & coop::Playing) {
        own.flags &= ~uint32_t(coop::Dead | coop::Paused);
        if (f.placed) memcpy(own.position, f.position, sizeof own.position);
        else own.position[0] += 1500.f;
    }
    f.own = own;
    f.peers.Tick(now, false, own);
    f.world.Tick(now, f.peers, own);
    if (own.flags & coop::Playing) Step(now, own.position);
}

void Pose(uint32_t now, const animation::Frame& lara) {
    if (!g_friend || now - g_friend->posedAt < animation::kEveryMs || !animation::SameActor(lara.state, g_friend->own)) return;
    g_friend->posedAt = now;
    static animation::Frame turned;
    turned = lara;
    turned.state = g_friend->own;
    for (int i = 0; i < turned.count; ++i)
        for (int column = 0; column < 4; ++column) {
            int16_t* v = turned.bones[i].values + column * 3;
            const int16_t x = v[0];
            v[0] = int16_t(-v[1]);
            v[1] = x;
        }
    animation::Chunk chunk;
    ++g_friend->poses;
    for (int part = 0; part < animation::Parts(turned.count); ++part)
        if (animation::MakeChunk(turned, g_friend->poses, part, chunk)) g_toMod.Push(8, &chunk, sizeof chunk);
}
void Delay(uint32_t ms) { g_delay = ms; }
const coop::Snapshot* Sees(uint32_t now) {
    for (int i = 0; g_friend && i < coop::kMaxPeers; ++i) if (g_friend->peers.at(i).peer() == g_self) return g_friend->peers.at(i).peerSnapshot(now);
    return nullptr;
}

void Place(const float position[3]) {
    if (!g_friend) return;
    memcpy(g_friend->position, position, sizeof g_friend->position);
    g_friend->placed = true;
}
void Tell(coop::EventMessage message) { if (g_friend) g_friend->world.SendToAll(g_friend->peers, message); }
void Share(coop::ItemEvent item) { if (g_friend) g_friend->world.ShareItem(g_friend->peers, item); }
void PutNpc(uint32_t id, uint32_t object, const float position[3], int hp) {
    if (g_friend && g_friend->count < coop::kNpcMax)
        g_friend->npcs[g_friend->count++] = {id, object, {position[0], position[1], position[2]}, 0, hp, 0x800};
}
coop::LocalNpc* Npc(uint32_t id) {
    for (size_t i = 0; g_friend && i < g_friend->count; ++i) if (g_friend->npcs[i].id == id) return &g_friend->npcs[i];
    return nullptr;
}
void DropNpc(uint32_t id) { if (auto* n = Npc(id)) *n = g_friend->npcs[--g_friend->count]; }
uint32_t Paired(uint32_t localId) {
    for (size_t i = 0; g_friend && i < g_friend->count; ++i)
        if (g_friend->world.book().SharedOf(g_friend->npcs[i].id) == localId) return g_friend->npcs[i].id;
    return 0;
}
bool Deciding() { return g_friend && g_friend->world.claim().deciding(); }
bool Connected() { return g_friend && g_friend->peers.connected() == 1; }
uint32_t Damages() { return g_friend ? g_friend->damages : 0; }
coop::ScenePhase LastPhase() { return g_friend ? g_friend->phase : coop::ScenePhase{}; }

}  // namespace simpeer

#include "selftest/simpeer.h"

#include <string.h>

#include "core/model_state.h"
#include "core/peers.h"
#include "engine/engine.h"
#include "features/scenes.h"
#include "platform/log.h"
#include "selftest/scenery.h"
#include "selftest/witness.h"

namespace simpeer {
namespace {

constexpr int kFirstChannel = 7, kLastChannel = 10, kReliable = 9;
constexpr uint32_t kReloadMs = 1500;
struct Message { int channel; uint32_t due; size_t size; uint64_t from; uint8_t data[sizeof(coop::EventMessage) > 1200 ? sizeof(coop::EventMessage) : 1200]; };
uint32_t g_now, g_delay, g_spread = 1;
struct Queue {
    static constexpr size_t kMax = 1024;
    Message items[kMax];
    size_t count = 0;
    void Push(uint64_t from, int channel, const void* data, size_t size, uint32_t delay = 0) {
        if (count == kMax || size > sizeof items[0].data) { Log("simpeer: FAULT, a message of %u bytes on channel %d is lost", unsigned(size), channel); return; }
        if (channel < kFirstChannel || channel > kLastChannel) return;
        items[count].channel = channel;
        items[count].from = from;
        g_spread = g_spread * 1664525u + 1013904223u;
        items[count].due = g_now + delay + (channel != kReliable && delay ? (g_spread >> 8) % delay : 0);
        items[count].size = size;
        memcpy(items[count++].data, data, size);
    }
    bool Due(size_t i) const { return int32_t(g_now - items[i].due) >= 0; }
};
Queue g_toMod;

void SendLink(void* sender, uint64_t to, const coop::Packet& packet);
void SendWorld(void* sender, uint64_t to, coop::Lane lane, const void* data, size_t size);

struct Friend {
    uint64_t id = 0;
    bool called = false;
    Queue inbox;
    coop::Peers peers{SendLink, this};
    coop::World world{SendWorld, this};
    coop::LocalNpc npcs[coop::kNpcMax]{};
    size_t count = 0;
    uint32_t nextId = 9000, damages = 0, largeHits = 0;
    float position[3]{};
    bool placed = false;
    coop::ScenePhase phase{};
    int looks = 0;
    coop::CostumeEvent wears{};
    coop::GearEvent holds{};
    coop::Snapshot own{};
    uint32_t posedAt = 0, poses = 0;
    uint32_t quietUntil = 0, playsAt = 0;  // playsAt: end of its reload
    float way[2]{}, laraShown[3]{};
    uint32_t walkedAt = 0, walksUntil = 0;
    models::Solid lara;  // Lara's model in this friend's game
    bool quiet = false, dead = false, loading = false, climbs = false;
    coop::SceneGate gate;
    coop::SceneKey wanted{};
    int swaps = 0;
    coop::PictureEvent picture{};
    coop::NodesEvent nodes{};
    coop::PropsEvent props{};
    coop::GiftEvent gift{};
    coop::SkinEvent skin{};
    coop::PiecesEvent pieces{};  // of the local player's level
    bool asks = false, askDue = false, inScene = false, wasDead = false, locked = false, busy = false;  // asks: the gate is in use
    Point point = Point::same;
    uint32_t draws = 0;
    bool askWaits = false, saidBehind = false;
    coop::NodeKey play{};
    Away away = Away::no;
};
Friend* g_friends[kFriends];
Friend* g_friend;  // the chosen one
int g_chosen;
uint64_t g_self;

Friend* Find(uint64_t id) {
    for (Friend* f : g_friends) if (f && f->id == id) return f;
    return nullptr;
}
void Send(void* sender, uint64_t to, int channel, const void* data, size_t size) {
    const Friend& own = *static_cast<Friend*>(sender);
    const uint64_t from = own.id;
    if (own.quiet && channel != kReliable) return;
    const uint32_t stalled = own.quiet ? own.quietUntil - g_now : 0;
    if (to == g_self) g_toMod.Push(from, channel, data, size, stalled > g_delay ? stalled : g_delay);
    else if (Friend* f = Find(to)) f->inbox.Push(from, channel, data, size, stalled);
}
void SendLink(void* sender, uint64_t to, const coop::Packet& packet) { Send(sender, to, 7, &packet, sizeof packet); }
void SendWorld(void* sender, uint64_t to, coop::Lane lane, const void* data, size_t size) { Send(sender, to, lane == coop::Lane::npcs ? 10 : kReliable, data, size); }

coop::LocalNpc* NpcOf(Friend& f, uint32_t id) {
    for (size_t i = 0; i < f.count; ++i) if (f.npcs[i].id == id) return &f.npcs[i];
    return nullptr;
}
void PutNpcOf(Friend& f, uint32_t id, uint32_t object, const float position[3], int hp) {
    if (f.count < coop::kNpcMax) f.npcs[f.count++] = {id, object, {position[0], position[1], position[2]}, 0, hp, 0x800};
}
void DropNpcOf(Friend& f, uint32_t id) { if (auto* n = NpcOf(f, id)) *n = f.npcs[--f.count]; }

void Step(Friend& f, uint32_t now, const float place[3]) {
    static coop::NpcOrders o;
    o.driveCount = o.healthCount = o.killCount = o.removalCount = o.birthCount = o.eventCount = o.offerCount = 0;
    f.world.Step(now, f.peers, place, f.npcs, f.count, o);
    for (size_t i = 0; i < o.driveCount; ++i) if (auto* n = NpcOf(f, o.drives[i].local)) memcpy(n->position, o.drives[i].position, sizeof n->position);
    for (size_t i = 0; i < o.healthCount; ++i) if (auto* n = NpcOf(f, o.healths[i].local)) n->hp = o.healths[i].hp;
    for (size_t i = 0; i < o.killCount; ++i) if (auto* n = NpcOf(f, o.kills[i])) n->hp = -1;
    for (size_t i = 0; i < o.removalCount; ++i) DropNpcOf(f, o.removals[i]);
    for (size_t i = 0; i < o.birthCount; ++i) {
        const auto& b = o.births[i];
        PutNpcOf(f, f.nextId, b.object, b.position, b.hp);
        f.world.book().Born(b.key, f.nextId++, now);
    }
}

coop::SceneInput SceneInput(const Friend& f, uint32_t now) {
    coop::SceneInput in{};
    in.now = now;
    in.playing = f.own.flags & coop::Playing;
    in.dead = in.playing && (f.own.flags & coop::Dead);
    in.running = f.inScene;
    in.locked = f.locked;
    in.busy = f.busy;
    if (f.gate.engaged()) in.cast = scenes::Cast(f.gate.scene());
    memcpy(in.position, f.own.position, sizeof in.position);
    coop::SeeFriends(f.peers, f.own, f.away == Away::level ? coop::UnitOrigins{} : engine::Origins(), in);
    return in;
}
void StartReload(Friend& f) {
    f.dead = false;
    f.loading = true;
    f.playsAt = g_now + kReloadMs;
}
void StepScenes(Friend& f, uint32_t now) {
    coop::SceneInput in = SceneInput(f, now);
    in.chance = f.draws;
    // Only here, so that a friend placed in the same tick asks from its new place.
    if (f.askDue) {
        coop::SceneInput asks = in;
        asks.busy |= !f.askWaits;
        if (!f.gate.Ask(f.wanted, false, asks)) f.inScene = true;  // not held: it starts at once
    }
    f.askDue = false;
    static coop::SceneOrders o;
    f.gate.Update(in, o);
    if (o.own) {
        f.gate.OwnAnswer(o.ownKey, f.point == Point::same ? coop::Own::fired : f.point == Point::passed ? coop::Own::passed : coop::Own::refused);
        if (f.point == Point::same) { f.askDue = f.askWaits = true; f.wanted = o.ownKey; }
    }
    if (o.releaseCount || o.direct) { f.inScene = true; Log("simpeer: the friend's copy of the scene plays"); }
    if (o.move) { memcpy(f.position, o.to, sizeof f.position); f.placed = true; }
    for (size_t i = 0; i < o.sendCount; ++i) {
        coop::EventMessage m = o.send[i];
        if (m.type == coop::EventType::scene && m.scene.phase == coop::ScenePhase::request && f.play.nodes) {
            coop::EventMessage ask{};
            ask.type = coop::EventType::ask;
            ask.ask = {m.scene.unit, m.scene.cine, f.play};
            f.world.SendToAll(f.peers, ask);
        }
        f.world.SendToAll(f.peers, m);
        if (m.type == coop::EventType::scene && (m.scene.phase == coop::ScenePhase::playing || m.scene.phase == coop::ScenePhase::start)) {
            coop::EventMessage pieces = scenery::PiecesFor({m.scene.unit, m.scene.cine});
            f.world.SendToAll(f.peers, pieces);
        }
    }
    const bool gone = in.dead || !in.playing;
    if (gone && !f.wasDead) { f.gate.Reset(); f.inScene = false; }
    f.wasDead = gone;
    if (o.die) StartReload(f);
}
void HearScene(Friend& f, uint64_t from, const coop::EventMessage& e, uint32_t now) {
    if (e.type == coop::EventType::reloaded) f.gate.PeerReloaded(from);
    if (e.type != coop::EventType::scene) return;
    // A watcher's copy ends with the acting player's.
    if (from == f.gate.follows() && (e.scene.phase == coop::ScenePhase::ended || e.scene.phase == coop::ScenePhase::actorDied)) f.inScene = false;
    f.gate.Receive(from, e.scene, now);
}

// A friend without the rules: its script asks for whatever Lara waits with, as soon as all of them stand beside her.
void Join(const coop::SceneEvent& e) {
    const auto absent = [&](const Friend& f) {
        float sum = 0;
        for (int i = 0; i < 3; ++i) sum += (f.own.position[i] - e.position[i]) * (f.own.position[i] - e.position[i]);
        return f.point != Point::same || !(f.own.flags & coop::Playing) || (f.own.flags & coop::Dead) || sum > coop::kSceneRadius * coop::kSceneRadius;
    };
    Friend* first = nullptr;
    for (Friend* f : g_friends) if (f) { if (f->asks || absent(*f)) return; if (!first || f->id < first->id) first = f; }
    if (!first) return;
    coop::EventMessage m{};
    m.type = coop::EventType::scene;
    m.scene = e;
    m.scene.phase = coop::ScenePhase::request;
    m.scene.locked = 0;
    for (Friend* f : g_friends) if (f) f->world.SendToAll(f->peers, m);
    if (first->id > g_self) return;
    m.scene.phase = coop::ScenePhase::start;  // the lowest id says who acts
    m.scene.actor = g_self;
    first->world.SendToAll(first->peers, m);
}

}  // namespace

void Choose(int friendIndex) { g_chosen = friendIndex; g_friend = g_friends[friendIndex]; }
int Chosen() { return g_chosen; }

void Start(bool decides, uint64_t self) {
    if (g_friend) return;
    g_self = self;
    g_friend = g_friends[g_chosen] = new Friend;
    Friend& f = *g_friend;
    f.id = decides ? uint64_t(g_chosen) + 1 : ~uint64_t(g_chosen) - 1;
    f.nextId += uint32_t(g_chosen) * 1000;
    size_t kept = 0;  // a late hangup from before would end the new link
    for (size_t i = 0; i < g_toMod.count; ++i) if (g_toMod.items[i].from != f.id) { if (kept != i) g_toMod.items[kept] = g_toMod.items[i]; ++kept; }
    g_toMod.count = kept;
    f.world.SetSelf(f.id);
    f.gate.SetSelf(f.id);
    for (Friend* other : g_friends) if (other && other != g_friend) f.peers.Call(other->id, g_now);
}
void Leave() {
    if (!g_friend) return;
    g_friend->peers.HangUp(g_now);
    delete g_friend;
    g_friend = g_friends[g_chosen] = nullptr;
}
void StopAll() {
    for (Friend*& f : g_friends) { delete f; f = nullptr; }
    g_toMod.count = 0;
    g_delay = 0;
    Choose(0);
}
void Quiet(uint32_t ms) { if (g_friend) { g_friend->quiet = true; g_friend->quietUntil = g_now + ms; } }
void Die() { if (g_friend) g_friend->dead = true; }
void Walk(float angle, uint32_t ms) {
    if (!g_friend) return;
    g_friend->way[0] = cosf(angle * .0174533f); g_friend->way[1] = sinf(angle * .0174533f);
    g_friend->lara.Reset(); g_friend->walkedAt = g_now; g_friend->walksUntil = g_now + ms;
}
void Climb(bool on) { if (g_friend) g_friend->climbs = on; }
void Reload() { if (g_friend) StartReload(*g_friend); }
void Stand(Point point) { if (g_friend) g_friend->point = point; }
void Draw(uint32_t number) { if (g_friend) g_friend->draws = number; }
void FollowScenes() { if (g_friend) g_friend->asks = true; }
void AskScene(coop::SceneKey key, bool waits, const coop::NodeKey* play) {
    if (!g_friend) return;
    g_friend->asks = g_friend->askDue = true;
    g_friend->askWaits = waits;
    g_friend->saidBehind = false;
    g_friend->wanted = key;
    g_friend->play = play ? *play : coop::NodeKey{};
}
void GoAway(Away where) { if (g_friend) g_friend->away = where; }
bool SaidBehind() { return g_friend && g_friend->saidBehind; }
void EndScene() { if (g_friend) g_friend->inScene = false; }
static const coop::CostumeEvent* Heard(const Friend& f) {
    for (int i = 0; i < coop::kMaxPeers; ++i)
        if (f.peers.at(i).peer() == g_self && f.world.costume(i).object) return &f.world.costume(i);
    return nullptr;
}
void Wear(const coop::CostumeEvent& costume) { if (g_friend) g_friend->wears = costume; }
void Hold(const coop::GearEvent& gear) { if (g_friend) g_friend->holds = gear; }
const coop::CostumeEvent* LaraWears() { return g_friend ? Heard(*g_friend) : nullptr; }
void Lock(bool on) { if (g_friend) g_friend->locked = on; }
void Struggle(bool on) { if (g_friend) g_friend->busy = on; }
bool Locked() { return g_friend && g_friend->locked; }
bool Loose() { return g_friend && g_friend->gate.loose(); }
uint64_t Id() { return g_friend ? g_friend->id : 0; }

bool Deliver(uint64_t to, int channel, const void* data, size_t size) {
    Friend* f = Find(to);
    if (f) f->inbox.Push(g_self, channel, data, size);
    if (f && f == g_friend && channel == kReliable) witness::Heard(data, size);
    return f || to <= kFriends || to >= ~uint64_t(kFriends);  // one that just left, too
}
bool Take(int channel, void* out, size_t capacity, uint32_t* size, uint64_t* from) {
    uint64_t stalled[kFriends]{};
    for (size_t i = 0; i < g_toMod.count; ++i) {
        const Message& m = g_toMod.items[i];
        if (m.channel != channel) continue;
        bool waits = !g_toMod.Due(i);
        for (uint64_t& s : stalled) {  // a reliable message never overtakes one of the same friend
            if (channel != kReliable) break;
            waits |= s == m.from;
            if (waits && (!s || s == m.from)) { s = m.from; break; }
        }
        if (waits) continue;
        *size = uint32_t(m.size);
        *from = m.from;
        const bool fits = *size <= capacity;
        if (fits) memcpy(out, m.data, *size);
        memmove(g_toMod.items + i, g_toMod.items + i + 1, (--g_toMod.count - i) * sizeof *g_toMod.items);
        return fits;
    }
    return false;
}
// The first is called only once it decides on its own, since a newcomer follows whoever decides already, whatever its id.
uint64_t TakeCall() {
    int others = 0;
    for (const Friend* f : g_friends) others += f && f->called;
    for (Friend* f : g_friends) if (f && !f->called && (others || f->world.claim().deciding())) { f->called = true; return f->id; }
    return 0;
}

static void WalkOn(Friend& f, uint32_t now) {
    if (!f.placed || int32_t(f.walksUntil - now) <= 0) return;
    constexpr float kPace = 240.f, kTouch = 45.f, kCatchUp = 15.f;
    const float dt = float(now - f.walkedAt) / 1000.f, step = kPace * dt;
    f.walkedAt = now;
    const float to[2] = {f.position[0] + f.way[0] * step, f.position[1] + f.way[1] * step};
    for (int i = 0; i < coop::kMaxPeers; ++i) if (f.peers.at(i).peer() == g_self)
        if (const auto* lara = f.peers.at(i).peerSnapshot(now)) {
            for (int k = 0; k < 3; ++k) f.laraShown[k] += (lara->position[k] - f.laraShown[k]) * (f.lara.solid() ? 1.f - expf(-dt * kCatchUp) : 1.f);
            const bool solid = f.lara.Update(f.position, lara->position, f.laraShown, false);
            const float x = f.laraShown[0] - to[0], y = f.laraShown[1] - to[1];
            if (solid && x * x + y * y < kTouch * kTouch && x * f.way[0] + y * f.way[1] > 0) return;
        }
    f.position[0] = to[0]; f.position[1] = to[1];
}
static void TickOne(Friend& f, int index, uint32_t now, const coop::Snapshot& local) {
    size_t later = 0;
    bool joins = false;
    coop::SceneEvent joined{};
    for (size_t i = 0; i < f.inbox.count; ++i) {
        const Message& m = f.inbox.items[i];
        if (!f.inbox.Due(i)) { if (later != i) f.inbox.items[later] = m; ++later; continue; }
        coop::EventMessage e;
        if (m.channel == 7) f.peers.Receive(m.from, m.data, m.size, now);
        else if (m.channel == 10) f.world.ReceiveNpcs(f.peers, m.from, m.data, m.size, now);
        else if (m.channel == kReliable) {
            if (coop::DecodeEvent(m.data, m.size, e) && e.type == coop::EventType::damage) { ++f.damages; f.largeHits += e.damage.amount >= kLargeHit; }
            if (f.world.ReceiveEvent(f.peers, m.from, m.data, m.size, now, e)) {
                if (e.type == coop::EventType::scene && m.from == g_self) { f.phase = e.scene.phase; f.saidBehind |= e.scene.phase == coop::ScenePhase::behind; }
                if (e.type == coop::EventType::looks && m.from == g_self) f.looks = int(e.looks.count);
                if (e.type == coop::EventType::swaps && m.from == g_self) f.swaps = int(e.swaps.count);
                if (e.type == coop::EventType::picture && m.from == g_self) f.picture = e.picture;
                if (e.type == coop::EventType::props && m.from == g_self) f.props = e.props;
                if (e.type == coop::EventType::gift && m.from == g_self) f.gift = e.gift;
                if (e.type == coop::EventType::nodes && m.from == g_self) f.nodes = e.nodes;
                if (e.type == coop::EventType::skin && m.from == g_self) f.skin = e.skin;
                if (e.type == coop::EventType::pieces && m.from == g_self) f.pieces = e.pieces;
                if (f.asks) HearScene(f, m.from, e, now);
                else if (e.type == coop::EventType::scene && e.scene.phase == coop::ScenePhase::request && m.from == g_self) { joins = true; joined = e.scene; }
            }
        }
    }
    f.inbox.count = later;
    if (joins) Join(joined);
    if (f.quiet && int32_t(now - f.quietUntil) >= 0) f.quiet = false;
    if (f.loading && int32_t(now - f.playsAt) >= 0) f.loading = false;
    while (coop::Link* link = f.peers.Ringing()) link->Accept(now);
    WalkOn(f, now);
    coop::Snapshot own = local;
    if (own.flags & coop::Playing) {
        own.flags &= ~uint32_t(coop::Dead | coop::Paused | coop::Busy);
        if (f.climbs) own.flags |= coop::Busy;
        if (f.dead) own.flags |= coop::Dead;
        if (f.placed) memcpy(own.position, f.position, sizeof own.position);
        else own.position[0] += 1500.f + 300.f * float(index);
    }
    if (f.loading || f.away == Away::menu) own.flags &= ~uint32_t(coop::Playing);
    if (f.away == Away::level) { memset(own.area, 0, sizeof own.area); strcpy(own.area, "elsewhere"); own.unit = 0xfff0; }
    f.own = own;
    f.peers.Tick(now, false, own);
    f.world.Tick(now, f.peers, own, 0);
    const coop::CostumeEvent* costume = f.wears.object ? &f.wears : Heard(f);
    if (costume) f.world.ShareCostume(f.peers, *costume, now);
    for (int i = 0; i < coop::kMaxPeers; ++i) if (f.peers.at(i).peer() == g_self) f.world.ShareGear(f.peers, f.holds.unit ? f.holds : f.world.gear(i), now);
    if (own.flags & coop::Playing) Step(f, now, own.position);
    if (f.asks) StepScenes(f, now);
}
void Tick(uint32_t now, const coop::Snapshot& local) {
    g_now = now;
    for (int i = 0; i < kFriends; ++i) if (g_friends[i]) TickOne(*g_friends[i], i, now, local);
}

void Pose(uint32_t now, const animation::Frame& lara) {
    static animation::Frame turned;
    for (Friend* f : g_friends) {
        if (!f || f->quiet || now - f->posedAt < animation::kEveryMs || !animation::SameActor(lara.state, f->own)) continue;
        f->posedAt = now;
        turned = lara;
        turned.state = f->own;
        for (int i = 0; i < turned.count; ++i)
            for (int column = 0; column < 4; ++column) {
                int16_t* v = turned.bones[i].values + column * 3;
                const int16_t x = v[0];
                v[0] = int16_t(-v[1]);
                v[1] = x;
            }
        animation::Chunk chunk;
        ++f->poses;
        for (int part = 0; part < animation::Parts(turned.count); ++part)
            if (animation::MakeChunk(turned, f->poses, part, chunk)) g_toMod.Push(f->id, 8, &chunk, sizeof chunk, g_delay);
    }
}
void Delay(uint32_t ms) { g_delay = ms; }
const coop::Snapshot* Own() { return g_friend ? &g_friend->own : nullptr; }
const coop::Snapshot* Sees(uint32_t now) {
    for (int i = 0; g_friend && i < coop::kMaxPeers; ++i) if (g_friend->peers.at(i).peer() == g_self) return g_friend->peers.at(i).peerSnapshot(now);
    return nullptr;
}

void Place(const float position[3]) {
    if (!g_friend) return;
    memcpy(g_friend->position, position, sizeof g_friend->position);
    memcpy(g_friend->own.position, position, sizeof g_friend->own.position);  // Own() may be asked before the next tick
    g_friend->placed = true;
}
void Tell(coop::EventMessage message) { if (g_friend) g_friend->world.SendToAll(g_friend->peers, message); }
void TellReloaded(uint32_t area) {
    coop::EventMessage m{};
    m.type = coop::EventType::reloaded;
    m.reloaded = {area, 0, 0};
    Tell(m);
}
void Share(coop::ItemEvent item) { if (g_friend) g_friend->world.ShareItem(g_friend->peers, item); }
void PutNpc(uint32_t id, uint32_t object, const float position[3], int hp) { if (g_friend) PutNpcOf(*g_friend, id, object, position, hp); }
void DropNpc(uint32_t id) { if (g_friend) DropNpcOf(*g_friend, id); }
coop::LocalNpc* Npc(uint32_t id) { return g_friend ? NpcOf(*g_friend, id) : nullptr; }
uint32_t Paired(uint32_t localId) {
    for (size_t i = 0; g_friend && i < g_friend->count; ++i)
        if (g_friend->world.book().SharedOf(g_friend->npcs[i].id) == localId) return g_friend->npcs[i].id;
    return 0;
}
bool Deciding() { return g_friend && g_friend->world.claim().deciding(); }
int Alive() {
    int alive = 0;
    for (size_t i = 0; g_friend && i < g_friend->count; ++i) alive += g_friend->npcs[i].hp > 0;
    return alive;
}
bool Connected() {
    const coop::Link* link = g_friend ? g_friend->peers.Find(g_self) : nullptr;
    return link && link->state() == coop::State::connected;
}
uint32_t LargeHits() { return g_friend ? g_friend->largeHits : 0; }
uint32_t Damages() { return g_friend ? g_friend->damages : 0; }
const coop::PiecesEvent* Pieces() { return g_friend ? &g_friend->pieces : nullptr; }
int Swaps() { return g_friend ? g_friend->swaps : 0; }
int Looks() { return g_friend ? g_friend->looks : 0; }
const coop::SkinEvent& Skin() { static const coop::SkinEvent kNone{}; return g_friend ? g_friend->skin : kNone; }
const coop::NodesEvent& Nodes() { static const coop::NodesEvent kNone{}; return g_friend ? g_friend->nodes : kNone; }
const coop::PropsEvent& Props() { static const coop::PropsEvent kNone{}; return g_friend ? g_friend->props : kNone; }
const coop::GiftEvent& Gift() { static const coop::GiftEvent kNone{}; return g_friend ? g_friend->gift : kNone; }
const coop::PictureEvent& Picture() { static const coop::PictureEvent kNone{}; return g_friend ? g_friend->picture : kNone; }
coop::ScenePhase LastPhase() { return g_friend ? g_friend->phase : coop::ScenePhase{}; }

}  // namespace simpeer

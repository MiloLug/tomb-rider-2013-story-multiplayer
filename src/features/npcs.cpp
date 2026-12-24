#include "features/npcs.h"

#include <math.h>
#include <string.h>

#include "engine/engine.h"
#include "engine/game.h"
#include "platform/log.h"

namespace npcs {
namespace {

using namespace engine;

constexpr float kLoose = 100.f, kJump = 1000.f;
constexpr float kPullPerSecond = 6.f;  // share of the distance beyond kLoose closed per second
constexpr float kFar = 200.f;          // the pull keeps up with a running enemy well within this
constexpr uint32_t kStuckMs = 1500, kStuckMaxMs = 12000, kRestMs = 1000, kFollowForgetMs = 5000;
constexpr int kMoveSync = 8;  // the engine's own position sync type
#ifdef TRCOOP_AUTOTEST
constexpr uint32_t kTestKeys = 0x80000000u;  // births of the self-test; the book counts up from 1
bool FromBook(uint32_t key) { return key < kTestKeys; }
#else
bool FromBook(uint32_t) { return true; }
#endif
constexpr int kKillTries = 3;
constexpr uint32_t kKillRetryMs = 1000, kLoadMs = 10000, kAppearMs = 5000;
constexpr int kDamageInstantKill = 21;

coop::World* g_world;
const coop::Peers* g_peers;
bool g_supported, g_registered;
uint32_t g_tickThread;
int g_alive;
coop::PlayGap g_gap;

// A copy being created: the object loads first, and a human's NPC instance follows its holder by some frames.
struct Pending { uint32_t key, object, holder, at; coop::NpcOrders::Birth birth; } g_pending[coop::kOpenMax];
struct Try { uint32_t id, at; int count; } g_tries[32];
unsigned g_nextTry;
struct Follow {
    uint32_t id, usedAt, farFrom, wait, restFrom;
    bool isFar, resting;
    Vector step, to;  // the last pull
} g_follow[coop::kNpcMax];
#ifdef TRCOOP_AUTOTEST
bool g_driving = true;
uint32_t g_undone;
#endif
coop::LocalNpc g_locals[coop::kNpcMax];
coop::NpcOrders g_orders;

uint32_t Id(uintptr_t instance) { return Get<uint32_t>(instance + 0x44); }
uint32_t ObjectOf(uintptr_t instance) { return Get<uint32_t>(Get<uint32_t>(instance + 0x40) + 0xc); }
uintptr_t Find(uint32_t id) {
    return reinterpret_cast<uintptr_t>(Function<void* (__cdecl*)(int)>(0x2f3240)(int(id)));
}
uintptr_t NpcComponent(uintptr_t instance) { return Function<uintptr_t (__cdecl*)(uintptr_t)>(0x1d8770)(instance); }
uintptr_t Health(uintptr_t instance) {
    return Function<uintptr_t (__cdecl*)(uintptr_t)>(0xdd8d0)(instance);
}
bool IsNpc(uint16_t flags) { return (flags & kNpc) && !(flags & (kPlayer | kRemoving)); }

// Mirrors the engine's DamageData constructor, then sets what the damage needs.
void BuildDamage(uint8_t (&dd)[0xb0], int amount, bool fatal, uint64_t lara) {
    memset(dd, 0, sizeof dd);
    auto put = [&](size_t at, auto value) { memcpy(dd + at, &value, sizeof value); };
    put(0x0, amount);
    if (fatal) put(0x4, kDamageInstantKill);
    put(0x8, 1);
    put(0x10, 1);
    put(0x14, -1.0f);
    // Attacker and blame must be the local Lara, else the death gives her no experience.
    put(0x60, lara);
    put(0x70, lara);
    put(0x78, ~uint64_t(0));
    const size_t hprims[] = {0x9c, 0x9e, 0xa0, 0xa2, 0xa8};
    for (size_t at : hprims) put(at, int16_t(-1));
    put(0x88, 300);
    dd[0xaa] = (1 << 1) | (1 << 4);  // IgnoreInvincibility, damageIgnoresHealthStates
    dd[0xab] = 1 << 1;               // canAwardHeadshotBonus, as the constructor sets
}

void Kill(uint32_t id, uint32_t now) {
    const uintptr_t instance = Find(id), health = instance ? Health(instance) : 0;
    if (!health || !IsNpc(Get<uint16_t>(instance + 0x5e))) return;
    Try* entry = nullptr;
    for (auto& t : g_tries) if (t.id == id) entry = &t;
    if (!entry) { entry = &g_tries[g_nextTry++ % 32]; *entry = {id, now, 0}; }
    if (entry->count >= kKillTries && now - entry->at < kKillRetryMs) return;
    entry->at = now;
    const int hp = Get<int>(health + 0x18);
    Hurt(instance, hp);
    const int after = Get<int>(health + 0x18);
    if (++entry->count <= kKillTries || after <= 0)
        Log("npcs: shared death of %u, object %u, hp %d -> %d, try %d", id, ObjectOf(instance), hp, after, entry->count);
}

Follow* FollowOf(uint32_t id, uint32_t now) {
    Follow* found = nullptr;
    for (auto& f : g_follow) {
        if (f.id == id) { found = &f; break; }
        if (!found && (!f.id || now - f.usedAt > kFollowForgetMs)) found = &f;
    }
    if (!found) return nullptr;
    if (found->id != id || now - found->usedAt > kFollowForgetMs) { *found = {}; found->id = id; found->wait = kStuckMs; }
    found->usedAt = now;
    return found;
}

void Drive(const coop::NpcOrders::Drive& order, float dt, uint32_t now) {
#ifdef TRCOOP_AUTOTEST
    if (!g_driving) return;
#endif
    const uintptr_t instance = Find(order.local);
    if (!instance || !IsNpc(Get<uint16_t>(instance + 0x5e)) || (Get<uint16_t>(instance + 0x5e) & kCinematicActor) || InStruggle(instance)) return;
    Vector at;
    Follow* f = FollowOf(order.local, now);
    if (!f || !Read(instance, at)) return;
    // Pushing into a wall every frame makes the enemy tremble, so an undone pull is followed by a rest.
    const float pulled = f->step.x * f->step.x + f->step.y * f->step.y;
    if (pulled > 4.f && (f->to.x - at.x) * f->step.x + (f->to.y - at.y) * f->step.y > pulled / 2) {
        f->restFrom = now;
        f->resting = true;
#ifdef TRCOOP_AUTOTEST
        ++g_undone;
#endif
    }
    f->step = {};
    if (f->resting && now - f->restFrom >= kRestMs) f->resting = false;

    const float off[3] = {order.position[0] - at.x, order.position[1] - at.y, order.position[2] - at.z};
    const float distance = sqrtf(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
    if (distance <= kLoose) f->wait = kStuckMs;
    if (distance <= kFar) f->isFar = false;
    else if (!f->isFar) { f->isFar = true; f->farFrom = now; }
    const bool stuck = f->isFar && now - f->farFrom >= f->wait;
    if (stuck) {  // place it; if that does not hold either, the next try comes later
        f->farFrom = now;
        f->wait = f->wait * 2 < kStuckMaxMs ? f->wait * 2 : kStuckMaxMs;
    }
    const bool place = stuck || (distance > kJump && !f->resting);
    if (distance <= kLoose || (f->resting && !place)) return;
    const float share = place ? 1.f : fminf(1.f, kPullPerSecond * dt) * (distance - kLoose) / distance;
    f->step = {off[0] * share, off[1] * share, off[2] * share, 0};
    f->to = {at.x + f->step.x, at.y + f->step.y, at.z + f->step.z, 0};
    // The first call moves the physics body. The second updates the motion control's own copy of the position, which
    // otherwise puts a walking enemy back in the same frame.
    Vector to = f->to;
    Function<void (__thiscall*)(void*, Vector*)>(0x2f96c0)(reinterpret_cast<void*>(instance), &to);
    if (const uintptr_t npc = NpcComponent(instance))
        Function<void (__thiscall*)(void*, Vector*, int, const char*)>(0x3ae370)(reinterpret_cast<void*>(npc), &to, kMoveSync, "trcoop");
}

void* LoadedObject(uint32_t object) { return Function<void* (__cdecl*)(int)>(0x1c8f80)(int(object)); }

// 0 when the engine refuses.
uintptr_t Birth(void* object, const float position[3], float yaw) {
    const uintptr_t lara = LaraInstance();
    void* stream = Function<void* (__thiscall*)(void*)>(0x2f5760)(reinterpret_cast<void*>(lara));
    const int unit = Get<uint16_t>(reinterpret_cast<uintptr_t>(stream) + 0x12);
    Vector at{position[0], position[1], position[2], 0}, rotation{0, 0, yaw, 0};
    void* born = Function<void* (__cdecl*)(void*, void*, uint32_t, int, Vector*, Vector*, int)>(0x48ddc0)(
        object, nullptr, 0, unit, &at, &rotation, 0);
    if (!born) return 0;
    // SAVE_WhatShouldSave skips objects with this bit: a copy must not reach the save file.
    void* component = Function<void* (__thiscall*)(void*)>(0x2f50c0)(born);
    if (component) *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(component) + 0x38) |= 0x400;
    return reinterpret_cast<uintptr_t>(born);
}

void Begin(const coop::NpcOrders::Birth& birth, uint32_t now) {
    Pending* free = nullptr;
    for (auto& p : g_pending) {
        if (p.key == birth.key) return;
        if (!p.key) free = &p;
    }
    if (!free) return;
    *free = {birth.key, birth.object, 0, now, birth};
    if (!LoadedObject(birth.object) && KnownObject(birth.object)) Function<bool (__cdecl*)(int)>(0x1cfae0)(int(birth.object));
}

// Runs before the book's step, so the book meets a new copy together with the news that it is one.
void Continue(uint32_t now) {
    for (auto& p : g_pending) {
        if (!p.key) continue;
        // Loading the object takes seconds; by then the NPC may have died in the deciding game.
        if (FromBook(p.key) && !g_world->book().Wanted(p.key)) {
            if (const uintptr_t holder = p.holder ? Find(p.holder) : 0)
                Function<void (__thiscall*)(void*)>(0x2f10d0)(reinterpret_cast<void*>(holder));
            p = {};
            continue;
        }
        if (!p.holder) {
            void* object = LoadedObject(p.object);
            if (!object && now - p.at < kLoadMs) continue;
            const uintptr_t born = object ? Birth(object, p.birth.position, p.birth.yaw) : 0;
            if (!born) {
                Log("npcs: cannot create object %u: %s", p.object, object ? "refused" : "not loaded");
                g_world->book().Born(p.key, 0, now);
                p = {};
                continue;
            }
            p.holder = Id(born);
            p.at = now;
        }
        const uintptr_t holder = Find(p.holder);
        uint32_t npc = 0;
        if (holder && (Get<uint16_t>(holder + 0x5e) & kNpc)) npc = p.holder;
        else if (holder) EachInstance([&](uintptr_t instance, uint16_t flags) {
            if (IsNpc(flags) && Get<uint32_t>(instance + 0x60) == holder) npc = Id(instance);
        });
        if (!npc && holder && now - p.at < kAppearMs) continue;
        if (!npc && holder) Function<void (__thiscall*)(void*)>(0x2f10d0)(reinterpret_cast<void*>(holder));
        Log("npcs: created object %u as %u", p.object, npc);
        g_world->book().Born(p.key, npc, now);
        p = {};
    }
}

void Remove(uint32_t id) {
    const uintptr_t instance = Find(id);
    if (!instance) return;
    const uintptr_t owner = Get<uint32_t>(instance + 0x60);
    // A human's NPC instance is a section of its holder; removing only the section leaves the rest behind.
    const bool holder = owner && !(Get<uint16_t>(owner + 0x5e) & (kPlayer | kNpc));
    Log("npcs: remove copy %u", id);
    Function<void (__thiscall*)(void*)>(0x2f10d0)(reinterpret_cast<void*>(holder ? owner : instance));
}

size_t Collect() {
    size_t count = 0;
    g_alive = 0;
    EachInstance([&](uintptr_t instance, uint16_t flags) {
        if (!IsNpc(flags) || count == coop::kNpcMax) return;
        const uintptr_t health = Health(instance);
        Vector at;
        coop::LocalNpc npc{};
        if (!health || !Read(instance, at) || !Read(health + 0x18, npc.hp)) return;
        if (!isfinite(at.x) || !isfinite(at.y) || !isfinite(at.z)) return;
        npc.id = Id(instance);
        npc.object = ObjectOf(instance);
        if (int32_t(npc.id) <= 0 || !npc.object) return;
        npc.position[0] = at.x; npc.position[1] = at.y; npc.position[2] = at.z;
        npc.yaw = Get<float>(instance + 0x28);
        npc.flags = flags;
        if (flags & kCorpse) npc.hp = -1;
        g_alive += npc.hp > 0;
        g_locals[count++] = npc;
    });
    return count;
}

struct Callback { void* const* table; };
void __fastcall Update(Callback*, void*) {
    const uint32_t now = GetTickCount();
    static uint32_t last = now;
    const float dt = float(now - last) / 1000.f;
    last = now;
    if (GetCurrentThreadId() != g_tickThread) {
        static bool logged = false;
        if (!logged) { logged = true; Log("npcs: the engine updates on another thread, enemy sharing off"); }
        return;
    }
    coop::Snapshot local;
    const bool playing = game::ReadSnapshot(reinterpret_cast<uint8_t*>(Base()), &local) && (local.flags & coop::Playing);
    if (g_gap.Left(playing, now)) {
        for (auto& p : g_pending) p = {};
        for (auto& t : g_tries) t = {};
        for (auto& f : g_follow) f = {};
    }
    if (!playing || (local.flags & (coop::Dead | coop::Paused))) return;
    const uintptr_t lara = LaraInstance();
    if (!lara) return;
    Continue(now);
    const size_t count = Collect();
    auto& o = g_orders;
    o.driveCount = o.healthCount = o.killCount = o.removalCount = o.birthCount = o.eventCount = o.offerCount = 0;
    g_world->Step(now, *g_peers, local.position, g_locals, count, o);

    // A running scene or struggle poses its actors itself.
    const bool scene = Function<bool (__cdecl*)()>(0x1137d0)() || InStruggle(lara);
    if (!scene) for (size_t i = 0; i < o.driveCount; ++i) Drive(o.drives[i], dt, now);
    for (size_t i = 0; i < o.healthCount; ++i)
        if (const uintptr_t instance = Find(o.healths[i].local))
            if (const uintptr_t health = Health(instance))
                Function<void (__thiscall*)(void*, int)>(0x1d7420)(reinterpret_cast<void*>(health), o.healths[i].hp);
    for (size_t i = 0; i < o.killCount; ++i) {
        const uintptr_t instance = Find(o.kills[i]);
        if (instance && !(Get<uint16_t>(instance + 0x5e) & kCinematicActor) && !InStruggle(instance)) Kill(o.kills[i], now);
    }
    if (scene) return;
    for (size_t i = 0; i < o.removalCount; ++i) Remove(o.removals[i]);
    for (size_t i = 0; i < o.birthCount; ++i) Begin(o.births[i], now);
}
void* const g_table[] = {reinterpret_cast<void*>(&Update)};
Callback g_callback{g_table};

}  // namespace

bool InStruggle(uintptr_t instance) {
    const uint16_t flags = Get<uint16_t>(instance + 0x5e);
    // The engine's check follows these pointers unguarded, and a new or dead NPC may lack them.
    if (!(flags & kPlayer)) {
        if (!Get<uint32_t>(Get<uint32_t>(NpcComponent(instance) + 0x108) + 0x14)) return false;
    }
    return Function<bool (__cdecl*)(void*)>(0x5393b0)(reinterpret_cast<void*>(instance));
}

void Hurt(uintptr_t instance, int amount) {
    const uintptr_t health = Health(instance), lara = LaraInstance();
    if (!health || !lara || amount <= 0) return;
    const bool fatal = amount >= Get<int>(health + 0x18);
    alignas(16) uint8_t dd[0xb0];
    BuildDamage(dd, amount, fatal, Get<uint64_t>(lara + 0x50));
    Function<void (__thiscall*)(void*, void*)>(0x1d7270)(reinterpret_cast<void*>(health), dd);
    Function<int (__thiscall*)(void*, int, bool, void*, bool)>(0x1c17c0)(reinterpret_cast<void*>(health), -amount, true, nullptr, false);
}

bool Matches(const uint8_t* base) {
    struct Signature { uint32_t rva; const char* bytes; size_t length; };
    const Signature signatures[] = {
        {0x2f3240, "\x55\x8b\xec\x8b\x4d\x08\x85\xc9", 8},
        {0xdd8d0, "\x55\x8b\xec\x8b\x45\x08\x85\xc0\x74\x10", 10},
        {0x1d8770, "\x55\x8b\xec\x8b\x4d\x08\x85\xc9", 8},
        {0x5393b0, "\x55\x8b\xec\xff\x75\x08\xe8", 7},
        {0x1d7270, "\x55\x8b\xec\x51\x8b\xc1\xb9\x2c\x00\x00\x00", 11},
        {0x1c17c0, "\x55\x8b\xec\x53\x56\x8b\xf1\x57\x8b\x46\x20", 11},
        {0x1d7420, "\x55\x8b\xec\x83\xec\x08\x56\x8b\xf1", 9},
        {0x3ae370, "\x55\x8b\xec\x56\x8b\xf1\xe8", 7},
        {0x2f96c0, "\x55\x8b\xec\x6a\x00\xff\x75\x08", 8},
        {0x1c8f80, "\x55\x8b\xec\x8b\x4d\x08\x33\xd2\x8b\xc1", 10},
        {0x1cfae0, "\x55\x8b\xec\x6a\x00\x6a\x03\x6a\x00\x6a\x00\x68", 12},
        {0x48ddc0, "\x55\x8b\xec\x83\xec\x10\x53\x56\x57", 9},
        {0x2f5760, "\x8b\x51\x50\x8b\x49\x54\x8b\xc1", 8},
        {0x2f50c0, "\x8b\x51\x50\x8b\x49\x54\x8b\xc1\x83\xc8\x00\x74\x21", 13},
        {0x2f10d0, "\x55\x8b\xec\x0f\xb7\x51\x5e", 7},
        {0x1137d0, "\xa1", 1},
        {0x1137d5, "\x85\xc0\x74\x18\x80\xb8\x0d\x01", 8},
        {0x13ff90, "\x55\x8b\xec\x51\x89\x4d\xfc", 7},
    };
    if (!game::Matches(base)) return false;
    for (const auto& s : signatures) if (memcmp(base + s.rva, s.bytes, s.length)) return false;
    return true;
}

void Publish(coop::World& world, const coop::Peers& peers, const coop::Snapshot& local) {
    if (!g_world) {
        g_world = &world;
        g_peers = &peers;
        g_tickThread = GetCurrentThreadId();
        g_supported = Matches(reinterpret_cast<const uint8_t*>(Base()));
        Log("npcs: %s", g_supported ? "known build, enemy sharing on" : "unknown build, enemy sharing off");
    }
    if (!g_supported || g_registered || !(local.flags & coop::Playing)) return;
    Function<void (__thiscall*)(Callback*)>(0x13ff90)(&g_callback);
    g_registered = true;
    Log("npcs: registered game update callback");
}

int Alive() { return g_alive; }

#ifdef TRCOOP_DEV
uintptr_t Nearest(float maxDistance) {
    const uintptr_t lara = LaraInstance();
    Vector from;
    if (!g_supported || !lara || !Read(lara, from)) return 0;
    float best = maxDistance * maxDistance;
    uintptr_t found = 0;
    EachInstance([&](uintptr_t instance, uint16_t flags) {
        Vector at;
        if (!IsNpc(flags) || (flags & kCorpse) || !Read(instance, at)) return;
        const uintptr_t health = Health(instance);
        if (!health || Get<int>(health + 0x18) <= 0) return;
        const float d = (at.x - from.x) * (at.x - from.x) + (at.y - from.y) * (at.y - from.y) + (at.z - from.z) * (at.z - from.z);
        if (d < best) { best = d; found = instance; }
    });
    return found;
}

void KillNearest() {
    const uintptr_t instance = Nearest(3000.f);
    if (!instance) { Log("keys: kill nearest: no NPC in range"); return; }
    Log("keys: kill nearest: id %u object %u", Id(instance), ObjectOf(instance));
    Hurt(instance, Get<int>(Health(instance) + 0x18));
}
#endif

#ifdef TRCOOP_AUTOTEST
void Driving(bool on) { g_driving = on; }
uint32_t Undone() { return g_undone; }
void Create(uint32_t object) {
    Vector at;
    if (!Read(LaraInstance(), at)) return;
    static uint32_t key = kTestKeys;
    Begin({key++, object, {at.x + 400, at.y, at.z + 20}, 0, 0}, GetTickCount());
}
#endif

}  // namespace npcs

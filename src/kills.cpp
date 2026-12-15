#include "kills.h"

#include <math.h>
#include <string.h>
#include <windows.h>

#include "game.h"
#include "log.h"

namespace kills {
namespace {

constexpr uint16_t kFlagRemoving = 0x1, kFlagPlayer = 0x400, kFlagNpc = 0x800, kFlagCorpse = 0x4000;
constexpr size_t kQueueMax = 64, kTodoMax = 64, kPerFrame = 8;
constexpr int kMaxAttempts = 3;
constexpr int kDamageInstantKill = 21;

const uint8_t* g_base;
bool g_supported, g_registered;
SRWLOCK g_lock = SRWLOCK_INIT;

struct Mailbox {
    coop::KillRecord todo[kTodoMax];
    size_t todoCount = 0;
    coop::KillRecord done[kTodoMax], failed[kTodoMax];
    size_t doneCount = 0, failedCount = 0;
} g_mail;
uint32_t g_queue[kQueueMax];
size_t g_queued;
char g_area[128];  // diagnostics only, written by Publish
volatile LONG g_applied, g_runtime;
// Diagnostics for the in-game self-test: every call the game makes into the listener, and the last replay.
volatile LONG g_listenerCalls, g_lastVictim, g_queuedTotal;
volatile bool g_listening;
struct Replay { uint32_t id; int hpBefore, hpAfter; uint32_t flags, seq; int killsBefore, killsAfter, xpBefore, xpAfter; } g_replay;
// Set while the replay runs on the engine thread so its deaths are not sent back out.
volatile bool g_applying;
// Self-test only: replays count as the local player's own kills, so the listener path runs.
volatile bool g_asLocal;

template<class Fn> Fn Function(uint32_t rva) { return reinterpret_cast<Fn>(const_cast<uint8_t*>(g_base + rva)); }
template<class T> bool Read(uintptr_t address, T& out) {
    SIZE_T got = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), &out, sizeof out,
                                       &got) && got == sizeof out;
}
template<class T> T Get(uintptr_t address) { T out{}; Read(address, out); return out; }

struct Listener { void* const* table; };
void* g_listenerTable[13];
Listener g_listener{g_listenerTable};

// Slot +8 of PlayerActionListener: Kills(Player*, Instance* victim, DamageData*, bool), callee pops 4 args.
void __thiscall OnKills(Listener*, void*, void* victim, void* damage, uint32_t) {
    const uintptr_t v = reinterpret_cast<uintptr_t>(victim);
    const uint16_t flags = Get<uint16_t>(v + 0x5e);
    const int id = Get<int>(v + 0x44);
    InterlockedIncrement(&g_listenerCalls);
    g_lastVictim = id;
    if (g_applying) return;
#ifdef TRCOOP_DEV
    Log("kills: death id %d flags 0x%04x damage type %d area %s", id, flags,
        Get<int>(reinterpret_cast<uintptr_t>(damage) + 4), g_area);
#else
    (void)damage;
#endif
    if (!(flags & kFlagNpc) || (flags & kFlagPlayer)) return;
    if (id <= 0 || uint32_t(id) >= coop::kPlacedIdLimit) {
        const LONG n = InterlockedIncrement(&g_runtime);
        if (n % 20 == 1) Log("kills: %ld kills of runtime-born NPCs not shared (last id %d)", n, id);
        return;
    }
    AcquireSRWLockExclusive(&g_lock);
    if (g_queued < kQueueMax) { g_queue[g_queued++] = uint32_t(id); ++g_queuedTotal; }
    ReleaseSRWLockExclusive(&g_lock);
}

uintptr_t LaraInstance() {
    const uintptr_t manager = Get<uint32_t>(reinterpret_cast<uintptr_t>(g_base) + 0x20c96d8);
    const uintptr_t array = Get<uint32_t>(manager + 8);
    const uintptr_t player = Get<uint32_t>(array);
    const uintptr_t instance = Get<uint32_t>(player + 0x230c);
    return instance && (Get<uint16_t>(instance + 0x5e) & kFlagPlayer) ? instance : 0;
}

#ifdef TRCOOP_DEV
bool ReadXp(int* xp) {
    const uintptr_t manager = Get<uint32_t>(reinterpret_cast<uintptr_t>(g_base) + 0x20c96d8);
    const uintptr_t array = Get<uint32_t>(manager + 8);
    return Read(Get<uint32_t>(array) + 0x2360, *xp);
}
#endif

enum class Result { wait, done, failed };

struct Attempt { coop::KillRecord record; int count; } g_attempts[32];
unsigned g_nextAttempt;
int& Attempts(coop::KillRecord record) {
    for (auto& a : g_attempts) if (a.record.id == record.id && a.record.area == record.area) return a.count;
    auto& slot = g_attempts[g_nextAttempt++ % 32];
    slot = {record, 0};
    return slot.count;
}

// Mirrors the engine's DamageData constructor, then sets what a kill needs.
void BuildDamage(uint8_t (&dd)[0xb0], int hp, uint64_t lara) {
    memset(dd, 0, sizeof dd);
    auto put = [&](size_t at, auto value) { memcpy(dd + at, &value, sizeof value); };
    put(0x0, hp);
    put(0x4, kDamageInstantKill);
    put(0x8, 1);
    put(0x10, 1);
    put(0x14, -1.0f);
    // Attacker and blame must be the local Lara, else the death never reaches the listener or her kill counter.
    put(0x60, lara);
    put(0x70, lara);
    put(0x78, ~uint64_t(0));
    const size_t hprims[] = {0x9c, 0x9e, 0xa0, 0xa2, 0xa8};
    for (size_t at : hprims) put(at, int16_t(-1));
    put(0x88, 300);
    dd[0xaa] = (1 << 1) | (1 << 4);  // IgnoreInvincibility, damageIgnoresHealthStates
    dd[0xab] = 1 << 1;               // canAwardHeadshotBonus, as the constructor sets
}

// Self-test counters around a replay; Release does not read them.
struct Sample { int kills = -1, xp = 0; };
Sample Take(uintptr_t laraInstance) {
    Sample s;
#ifdef TRCOOP_DEV
    void* stats = Function<void* (__cdecl*)(void*)>(0x1d88f0)(reinterpret_cast<void*>(laraInstance));
    if (stats) s.kills = Get<int>(reinterpret_cast<uintptr_t>(stats) + 0x20);
    ReadXp(&s.xp);
#else
    (void)laraInstance;
#endif
    return s;
}

Result Apply(coop::KillRecord record, uint64_t lara, uintptr_t laraInstance) {
    void* found = Function<void* (__cdecl*)(int)>(0x2f3240)(int(record.id));
    if (!found) return Result::wait;
    const uintptr_t instance = reinterpret_cast<uintptr_t>(found);
    const uint16_t flags = Get<uint16_t>(instance + 0x5e);
    // A corpse stays lootable; anything that is not a live NPC is not ours to touch.
    if (!(flags & kFlagNpc) || (flags & (kFlagPlayer | kFlagCorpse | kFlagRemoving))) return Result::done;
    void* health = Function<void* (__cdecl*)(void*)>(0xdd8d0)(found);
    if (!health) return Result::wait;
    const uintptr_t h = reinterpret_cast<uintptr_t>(health);
    const int hp = Get<int>(h + 0x18);
    if (hp <= 0) return Result::done;
    alignas(16) uint8_t dd[0xb0];
    BuildDamage(dd, hp, lara);
    const Sample before = Take(laraInstance);
    g_applying = !g_asLocal;
    Function<void (__thiscall*)(void*, void*)>(0x1d7270)(health, dd);
    Function<int (__thiscall*)(void*, int, bool, void*, bool)>(0x1c17c0)(health, -hp, true, nullptr, false);
    g_applying = false;
    const int after = Get<int>(h + 0x18);
    const Sample afterSample = Take(laraInstance);
    AcquireSRWLockExclusive(&g_lock);
    g_replay = {record.id, hp, after, flags, g_replay.seq + 1, before.kills, afterSample.kills, before.xp, afterSample.xp};
    ReleaseSRWLockExclusive(&g_lock);
    Log("kills: replay id %u hp %d -> %d flags 0x%04x", record.id, hp, after, flags);
    if (after <= 0) { InterlockedIncrement(&g_applied); return Result::done; }
    if (++Attempts(record) < kMaxAttempts) return Result::wait;
    Log("kills: id %u survived %d replays, flags 0x%04x health state 0x%x", record.id, kMaxAttempts, flags,
        Get<uint32_t>(h + 0x19c));
    return Result::failed;
}

struct Callback { void* const* table; };
void __thiscall Update(Callback*) {
    static bool first = true;
    bool listening = g_listening;
    if (first) { Log("kills: first engine update, thread %lu", GetCurrentThreadId()); first = false; }
    if (!listening) {
        memcpy(g_listenerTable, g_base + 0x97c550, sizeof g_listenerTable);
        g_listenerTable[2] = reinterpret_cast<void*>(&OnKills);
        listening = Function<bool (__cdecl*)(void*)>(0x33f340)(&g_listener);
        g_listening = listening;
        Log("kills: listener %s", listening ? "registered" : "refused");
    }
    coop::KillRecord todo[kTodoMax];
    size_t count;
    AcquireSRWLockShared(&g_lock);
    count = g_mail.todoCount;
    memcpy(todo, g_mail.todo, count * sizeof *todo);
    ReleaseSRWLockShared(&g_lock);
    if (!count) return;

    coop::Snapshot local;
    if (!game::ReadSnapshot(g_base, &local) || (local.flags & (coop::Dead | coop::Paused))) return;
    const uint32_t area = coop::AreaHash(local.area);
    const uintptr_t lara = LaraInstance();
    if (!lara) return;
    const uint64_t handle = Get<uint64_t>(lara + 0x50);

    coop::KillRecord done[kTodoMax], failed[kTodoMax];
    size_t doneCount = 0, failedCount = 0, applied = 0;
    for (size_t i = 0; i < count && applied < kPerFrame; ++i) {
        if (todo[i].area != area) continue;
        switch (Apply(todo[i], handle, lara)) {
        case Result::wait: break;
        case Result::done: done[doneCount++] = todo[i]; ++applied; break;
        case Result::failed: failed[failedCount++] = todo[i]; ++applied; break;
        }
    }
    if (!doneCount && !failedCount) return;
    AcquireSRWLockExclusive(&g_lock);
    for (size_t i = 0; i < doneCount && g_mail.doneCount < kTodoMax; ++i) g_mail.done[g_mail.doneCount++] = done[i];
    for (size_t i = 0; i < failedCount && g_mail.failedCount < kTodoMax; ++i)
        g_mail.failed[g_mail.failedCount++] = failed[i];
    // The next frame must not see the records just handled.
    size_t kept = 0;
    for (size_t i = 0; i < g_mail.todoCount; ++i) {
        bool handled = false;
        for (size_t j = 0; j < doneCount; ++j) handled |= g_mail.todo[i].id == done[j].id && g_mail.todo[i].area == done[j].area;
        for (size_t j = 0; j < failedCount; ++j) handled |= g_mail.todo[i].id == failed[j].id && g_mail.todo[i].area == failed[j].area;
        if (!handled) g_mail.todo[kept++] = g_mail.todo[i];
    }
    g_mail.todoCount = kept;
    ReleaseSRWLockExclusive(&g_lock);

}
void* const g_updateTable[] = {reinterpret_cast<void*>(&Update)};
Callback g_callback{g_updateTable};

}  // namespace

bool Matches(const uint8_t* base) {
    struct Signature { uint32_t rva; const char* bytes; size_t length; };
    const Signature signatures[] = {
        {0x2f3240, "\x55\x8b\xec\x8b\x4d\x08\x85\xc9", 8},
        {0xdd8d0, "\x55\x8b\xec\x8b\x45\x08\x85\xc0\x74\x10", 10},
        {0x33f340, "\x55\x8b\xec\xa1", 4},
        {0x1d7270, "\x55\x8b\xec\x51\x8b\xc1\xb9\x2c\x00\x00\x00", 11},
        {0x1c17c0, "\x55\x8b\xec\x53\x56\x8b\xf1\x57\x8b\x46\x20", 11},
        {0x13ff90, "\x55\x8b\xec\x51\x89\x4d\xfc", 7},
#ifdef TRCOOP_DEV
        {0x1d88f0, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\x70\x50", 10},
#endif
    };
    if (!game::Matches(base)) return false;
    for (const auto& sig : signatures) if (memcmp(base + sig.rva, sig.bytes, sig.length)) return false;
    // PlayerActionListener::vftable: destructor, Injures, Kills, Dies.
    const auto* table = reinterpret_cast<const uintptr_t*>(base + 0x97c550);
    const uint32_t expected[] = {0x328600, 0x21a660, 0x10dd00, 0x30edf0};
    for (size_t i = 0; i < 4; ++i) if (table[i] != reinterpret_cast<uintptr_t>(base + expected[i])) return false;
    return true;
}

size_t Drain(uint32_t* ids, size_t max) {
    AcquireSRWLockExclusive(&g_lock);
    const size_t n = g_queued < max ? g_queued : max;
    memcpy(ids, g_queue, n * sizeof *ids);
    memmove(g_queue, g_queue + n, (g_queued - n) * sizeof *g_queue);
    g_queued -= n;
    ReleaseSRWLockExclusive(&g_lock);
    return n;
}

void Publish(coop::KillLog& log, const coop::Snapshot& local) {
    if (!g_base) {
        g_base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
        g_supported = Matches(g_base);
        Log("kills: %s", g_supported ? "known build, kill sharing on" : "unknown build, kill sharing off");
    }
    if (!g_supported) return;
    const bool playing = (local.flags & coop::Playing) != 0;
    const bool dead = playing && (local.flags & coop::Dead);
    if (playing) strncpy(g_area, local.area, sizeof g_area - 1);
    if (!g_registered && playing) {
        Function<void (__thiscall*)(Callback*)>(0x13ff90)(&g_callback);
        g_registered = true;
        Log("kills: registered game update callback");
    }

    coop::KillRecord done[kTodoMax], failed[kTodoMax];
    size_t doneCount, failedCount;
    AcquireSRWLockExclusive(&g_lock);
    doneCount = g_mail.doneCount; failedCount = g_mail.failedCount;
    memcpy(done, g_mail.done, doneCount * sizeof *done);
    memcpy(failed, g_mail.failed, failedCount * sizeof *failed);
    g_mail.doneCount = g_mail.failedCount = 0;
    ReleaseSRWLockExclusive(&g_lock);
    for (size_t i = 0; i < doneCount; ++i) log.MarkApplied(done[i]);
    for (size_t i = 0; i < failedCount; ++i) log.MarkFailed(failed[i]);

    // A reload (loading screen, or death and respawn) brings enemies back: retry the remote kills.
    static bool wasPlaying, wasDead;
    if (playing && (!wasPlaying || (wasDead && !dead))) log.Reopen();
    wasPlaying = playing;
    wasDead = dead;

    static size_t cursor;
    coop::KillRecord todo[kTodoMax];
    size_t n = 0;
    if (playing && !dead) {
        n = log.Pending(coop::AreaHash(local.area), todo, kTodoMax, cursor);
        cursor = n == kTodoMax ? cursor + n : 0;
    } else cursor = 0;
    AcquireSRWLockExclusive(&g_lock);
    memcpy(g_mail.todo, todo, n * sizeof *todo);
    g_mail.todoCount = n;
    ReleaseSRWLockExclusive(&g_lock);
}

uint32_t Applied() { return uint32_t(InterlockedCompareExchange(&g_applied, 0, 0)); }
uint32_t RuntimeBorn() { return uint32_t(InterlockedCompareExchange(&g_runtime, 0, 0)); }

#ifdef TRCOOP_DEV
bool NearestNpc(uint32_t* id, uint32_t* flags, float maxDistance, bool includeRuntime, const uint32_t* skip,
                size_t skipCount) {
    if (!g_supported) return false;
    const uintptr_t lara = LaraInstance();
    float origin[3];
    if (!lara || !Read(lara, origin)) return false;
    const uintptr_t pool = reinterpret_cast<uintptr_t>(g_base) + 0x1d249e0;
    float best = maxDistance * maxDistance;
    bool found = false;
    uint16_t index = Get<uint16_t>(reinterpret_cast<uintptr_t>(g_base) + 0x1dbcff8);
    for (int n = 0; index < 3000 && n < 3000; ++n) {
        const uintptr_t slot = pool + index * 0xd0;
        const uint16_t f = Get<uint16_t>(slot + 0x5e);
        const int candidate = Get<int>(slot + 0x44);
        float position[3];
        bool skipped = false;
        for (size_t i = 0; i < skipCount; ++i) skipped |= skip[i] == uint32_t(candidate);
        if ((f & kFlagNpc) && !(f & (kFlagPlayer | kFlagCorpse | kFlagRemoving)) && candidate > 0 && !skipped &&
            (includeRuntime || uint32_t(candidate) < coop::kPlacedIdLimit) && Read(slot, position)) {
            float d = 0;
            for (int axis = 0; axis < 3; ++axis) d += (position[axis] - origin[axis]) * (position[axis] - origin[axis]);
            if (d < best) { best = d; *id = uint32_t(candidate); *flags = f; found = true; }
        }
        index = Get<uint16_t>(slot + 0xc2);
    }
    return found;
}


void LogCensus() {
    if (!g_supported) return;
    const uintptr_t pool = reinterpret_cast<uintptr_t>(g_base) + 0x1d249e0;
    int live = 0, npcs = 0, placedNpcs = 0, corpses = 0, shown = 0;
    uint16_t index = Get<uint16_t>(reinterpret_cast<uintptr_t>(g_base) + 0x1dbcff8);
    for (int n = 0; index < 3000 && n < 3000; ++n) {
        const uintptr_t slot = pool + index * 0xd0;
        const uint16_t f = Get<uint16_t>(slot + 0x5e);
        const int id = Get<int>(slot + 0x44);
        ++live;
        if (f & kFlagNpc) {
            ++npcs;
            corpses += (f & kFlagCorpse) != 0;
            const bool placed = id > 0 && uint32_t(id) < coop::kPlacedIdLimit;
            placedNpcs += placed;
            if (shown++ < 12) Log("kills: census npc id %d flags 0x%04x %s", id, f, placed ? "placed" : "runtime");
        }
        index = Get<uint16_t>(slot + 0xc2);
    }
    Log("kills: census %d live instances, %d NPCs (%d placed, %d corpses)", live, npcs, placedNpcs, corpses);
}
bool ListenerReady() { return g_listening; }
void AsLocal(bool on) { g_asLocal = on; }
uint32_t ListenerCalls() { return uint32_t(InterlockedCompareExchange(&g_listenerCalls, 0, 0)); }
uint32_t LastVictim() { return uint32_t(InterlockedCompareExchange(&g_lastVictim, 0, 0)); }
uint32_t LocalQueued() { return uint32_t(InterlockedCompareExchange(&g_queuedTotal, 0, 0)); }

uint32_t LastReplay(ReplayInfo* out) {
    AcquireSRWLockShared(&g_lock);
    *out = {g_replay.id, g_replay.hpBefore, g_replay.hpAfter, g_replay.flags, g_replay.killsBefore, g_replay.killsAfter,
            g_replay.xpBefore, g_replay.xpAfter};
    const uint32_t seq = g_replay.seq;
    ReleaseSRWLockShared(&g_lock);
    return seq;
}

bool LaraXp(int* xp) { return g_supported && ReadXp(xp); }
#endif

}  // namespace kills

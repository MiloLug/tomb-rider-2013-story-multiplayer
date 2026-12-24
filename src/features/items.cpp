#include "features/items.h"

#include <string.h>

#include "engine/engine.h"
#include "engine/game.h"
#include "platform/log.h"
#include "features/scenes.h"

namespace items {
namespace {

using namespace engine;

constexpr uint32_t kCheckEveryMs = 500, kAfterSceneMs = 5000, kGiveAgainMs = 10000;
constexpr uint8_t kGiveTries = 6;
constexpr size_t kOwnedMax = 64;
constexpr int kActivate = 2;  // action graph message

bool g_supported;
coop::ItemWatch g_watch;
uint32_t g_reloads, g_leaves, g_checkedAt, g_sceneAt, g_player;
bool g_givenTraits[coop::kTraitCount];  // turned on by a script here since the last tick
uint32_t g_gaveAt[32];
uint8_t g_gaveTimes[32];

void* Inventory() { return reinterpret_cast<void*>(uintptr_t(Get<uint32_t>(LaraPlayer() + 0x2310))); }

// Item types the player owns; ready once every entry of the game's map has its instance.
size_t Owned(coop::ItemEvent* out, bool& ready) {
    const uintptr_t inventory = reinterpret_cast<uintptr_t>(Inventory());
    const uintptr_t buckets = Get<uint32_t>(inventory + 0x20);
    const uint32_t table = Get<uint32_t>(inventory + 0x2c);
    ready = Get<int>(inventory + 0x18) == 2;
    size_t count = 0;
    if (!inventory || !buckets || table > 4096) { ready = false; return 0; }
    for (uint32_t b = 0; b < table; ++b) {
        uintptr_t node = Get<uint32_t>(buckets + b * 4);
        for (int n = 0; node && n < 256; ++n, node = Get<uint32_t>(node)) {
            if (!Get<uint32_t>(node + 0x18)) { ready = false; continue; }
            const uint32_t object = Get<uint32_t>(node + 8);
            const int type = Function<int (__thiscall*)(void*, int)>(0x43fcf0)(reinterpret_cast<void*>(inventory), int(object));
            if (type >= 0 && count < kOwnedMax) out[count++] = {object, uint32_t(type)};
        }
    }
    return count;
}

void* Persistent() {
    const uintptr_t player = LaraPlayer();
    return player ? Function<void* (__thiscall*)(void*)>(0x56df00)(reinterpret_cast<void*>(player)) : nullptr;
}
bool HasTrait(void* data, uint32_t id) { return Function<bool (__thiscall*)(void*, uint16_t)>(0x574730)(data, uint16_t(id)); }

void __fastcall OnAddTrait(void* node, void*, int message, void* data) {
    const uint16_t id = Get<uint16_t>(reinterpret_cast<uintptr_t>(node) + 0x30);
    void* before = message == kActivate && id < coop::kTraitCount ? Persistent() : nullptr;
    const bool had = before && HasTrait(before, id);
    Function<void (__thiscall*)(void*, int, void*)>(0x4aeb30)(node, message, data);
    if (before && !had && HasTrait(before, id)) {
        g_givenTraits[id] = true;
        Log("items: a script gave ability %u", id);
    }
}

void Give(const coop::ItemSet& set, uint32_t now) {
    for (size_t i = 0; i < set.items(); ++i) {
        if (!set.friendHasItem(i)) continue;
        const auto item = set.item(i);
        if (Has(item.type) || (g_gaveAt[item.type] && now - g_gaveAt[item.type] < kGiveAgainMs)) continue;
        if (g_gaveTimes[item.type] == kGiveTries || !KnownObject(item.object)) continue;
        ++g_gaveTimes[item.type];
        g_gaveAt[item.type] = now ? now : 1;
        // The result is also false while the item's object still loads.
        Function<bool (__thiscall*)(void*, int, uint32_t, int, bool)>(0x44d600)(Inventory(), int(item.object), 1, 0, true);
        Log("items: giving a friend's item, object %u type %u", item.object, item.type);
    }
    void* data = Persistent();
    for (size_t i = 0; data && i < set.traits(); ++i) {
        const uint32_t id = set.trait(i);
        if (!set.friendHasTrait(i) || HasTrait(data, id)) continue;
        Function<void (__thiscall*)(void*, uint16_t, bool, bool)>(0x56fba0)(data, uint16_t(id), false, false);
        Log("items: giving a friend's ability %u, %s", id, HasTrait(data, id) ? "done" : "refused");
    }
}

// After a load the set keeps only what this save holds, so that friends do not get things from another save.
void KeepOwned(coop::ItemSet& set) {
    for (size_t i = set.items(); i-- > 0;) if (set.ownItem(i) && !Has(set.item(i).type)) set.DisownItem(set.item(i).type);
    void* data = Persistent();
    for (size_t i = set.traits(); data && i-- > 0;) if (set.ownTrait(i) && !HasTrait(data, set.trait(i))) set.DisownTrait(set.trait(i));
}

}  // namespace

bool Matches(const uint8_t* base) {
    struct Signature { uint32_t rva; const char* bytes; size_t length; };
    const Signature signatures[] = {
        {0x43fcf0, "\x55\x8b\xec\x56\x8b\x75\x08\x33\xd2", 9},
        {0x4474a0, "\x55\x8b\xec\xff\x75\x08\xe8", 7},
        {0x44d600, "\x55\x8b\xec\x56\x57\x6a\x24\x8b\xf9", 9},
        {0x56df00, "\xe8\x7b\xfd\xff\xff\x85\xc0", 7},
        {0x574730, "\x55\x8b\xec\x0f\xb7\x45\x08\x8a\x44\x08\x04", 11},
        {0x56fba0, "\x55\x8b\xec\x83\xec\x34\x56\x8b\x31", 9},
        {0x4aeb30, "\x55\x8b\xec\x51\x8b\x45\x08\x56\x8b\xf1", 10},
    };
    if (!game::Matches(base)) return false;
    for (const auto& s : signatures) if (memcmp(base + s.rva, s.bytes, s.length)) return false;
    return *reinterpret_cast<const uintptr_t*>(base + 0x987afc) == reinterpret_cast<uintptr_t>(base + 0x4aeb30);
}

void Install() {
    g_supported = Matches(reinterpret_cast<const uint8_t*>(Base())) &&
                  SwapSlot(0x987afc, 0x4aeb30, reinterpret_cast<void*>(&OnAddTrait));
    Log("items: %s", g_supported ? "known build, story item sharing on" : "unknown build, story item sharing off");
}

bool Has(uint32_t type) {
    void* inventory = g_supported ? Inventory() : nullptr;
    return inventory && Function<bool (__thiscall*)(void*, int)>(0x4474a0)(inventory, int(type));
}

void Tick(coop::World& world, const coop::Peers& peers, const coop::Snapshot& local, uint32_t now) {
    if (!g_supported) return;
    const uint32_t player = uint32_t(LaraPlayer());
    if (g_reloads != world.reloads() || g_leaves != world.leaves() || (player && player != g_player)) {
        g_reloads = world.reloads();
        g_leaves = world.leaves();
        g_player = player;
        g_watch.Reset();
        memset(g_gaveAt, 0, sizeof g_gaveAt);
        memset(g_gaveTimes, 0, sizeof g_gaveTimes);
    }
    if (scenes::Playing()) g_sceneAt = now ? now : 1;
    if (!(local.flags & coop::Playing) || (local.flags & (coop::Dead | coop::Paused)) || !player || !Inventory()) return;
    for (uint32_t id = 0; id < coop::kTraitCount; ++id)
        if (g_givenTraits[id]) { g_givenTraits[id] = false; if (Persistent() && HasTrait(Persistent(), id)) world.ShareTrait(peers, id); }
    if (now - g_checkedAt < kCheckEveryMs) return;
    g_checkedAt = now;

    coop::ItemEvent owned[kOwnedMax], gained[kOwnedMax];
    bool ready = false;
    const size_t count = Owned(owned, ready);
    const bool known = g_watch.baseline();
    const size_t fresh = g_watch.Update(owned, count, ready, now, gained, kOwnedMax);
    if (!known && g_watch.baseline()) KeepOwned(world.items());
    for (size_t i = 0; i < fresh; ++i) {
        Log("items: new story item, object %u type %u", gained[i].object, gained[i].type);
        world.ShareItem(peers, gained[i]);
    }
    if (g_watch.baseline() && (!g_sceneAt || now - g_sceneAt > kAfterSceneMs)) Give(world.items(), now);
}

}  // namespace items

#include "features/scene_materials.h"

#include <algorithm>
#include <string.h>

#include "engine/engine.h"
#include "features/costumes.h"
#include "platform/log.h"

namespace scene_materials {
namespace {

using namespace engine;
using coop::SwapEntry;

constexpr uint32_t kTable = 0x1cdcde8, kTableSize = 0x1cdcdf4;  // of all materials that are loaded
constexpr uint32_t kListEveryMs = 1000;

struct Loan {
    uint64_t handle;  // of the instance; 0: free
    uintptr_t model;  // its mesh instance: another one has all its own materials
    SwapEntry swap;
    uint32_t own;     // what stood there before; 0: the mesh's own
    uintptr_t shown;  // nothing keeps this one loaded
    bool told, refused;
} g_lent[coop::kSwapMax];

struct Mesh { uintptr_t model = 0, parts = 0, now = 0; int count = 0; };
bool MeshOf(uintptr_t instance, Mesh& out) {
    const uint32_t index = instance ? Get<uint32_t>(instance + 0x50) : kInstanceMax;
    if (index >= kInstanceMax || !Get<uint32_t>(instance + 0x54)) return false;
    const uintptr_t drawable = Base() + 0xc825d0 + index * 0x110;
    out.model = Get<uint32_t>(drawable + 0x48);
    const uint32_t chosen = Get<uint8_t>(Base() + 0xdd6490 + index * 0x40 + 0x14);
    if (!out.model && chosen < Get<uint32_t>(drawable + 0x1c)) out.model = Get<uint32_t>(Get<uint32_t>(drawable + 0x24) + chosen * 4);
    if (!out.model || Get<uint32_t>(out.model) != Base() + 0x96f854) return false;
    const uintptr_t header = Get<uint32_t>(Get<uint32_t>(out.model + 0x1c) + 0x18);
    out.parts = Get<uint32_t>(header + 0x74);
    out.now = Get<uint32_t>(out.model + 0xc);
    out.count = Get<uint16_t>(header + 0x88);
    return header && out.parts && out.now && Get<int>(header + 0x4c) != -1;
}
uintptr_t Own(const Mesh& mesh, int part) { return Get<uint32_t>(mesh.parts + uint32_t(part) * 0x50 + 0x38); }
uintptr_t Now(const Mesh& mesh, int part) { return Get<uint32_t>(mesh.now + uint32_t(part) * 0x70); }
uintptr_t Find(uint32_t id) { return id ? Function<uintptr_t (__thiscall*)(void*, uint32_t)>(0x28bb60)(nullptr, id) : 0; }

// The game finds a material by its id only. A material itself does not know its id.
struct Known { uint32_t material, id; } g_known[8192];
size_t g_knownCount;
uint32_t g_listedAt;
bool g_listed;
void ListAll() {
    g_knownCount = 0;
    const uint32_t buckets = Get<uint32_t>(Base() + kTable), size = Get<uint32_t>(Base() + kTableSize);
    struct Node { uint32_t next, id, material; } node;
    static uint32_t first[1024];
    for (uint32_t i = 0; i < size && i < 1u << 20; ++i) {
        if (i % 1024 == 0 && !ReadBytes(nullptr, buckets + i * 4, first, (size - i < 1024 ? size - i : 1024) * 4)) break;
        for (uint32_t at = first[i % 1024]; at && g_knownCount < sizeof g_known / sizeof *g_known && Read(at, node); at = node.next)
            g_known[g_knownCount++] = {node.material, node.id};
    }
    std::sort(g_known, g_known + g_knownCount, [](const Known& a, const Known& b) { return a.material < b.material; });
}
uint32_t IdOf(uintptr_t material) {
    if (!material) return 0;
    for (int tries = 0; tries < 2; ++tries) {
        const Known *first = g_known, *end = first + g_knownCount;
        const Known* k = std::lower_bound(first, end, uint32_t(material), [](const Known& a, uint32_t m) { return a.material < m; });
        if (k != end && k->material == material && Find(k->id) == material) return k->id;
        const uint32_t now = GetTickCount();
        if (tries || (g_listed && now - g_listedAt < kListEveryMs)) return 0;
        g_listed = true;
        g_listedAt = now;
        ListAll();
    }
    return 0;
}
int PartWith(const Mesh& mesh, uint32_t from) {
    for (int i = 0; i < mesh.count; ++i) if (IdOf(Own(mesh, i)) == from) return i;
    return -1;
}
// The game may move the values of the mesh instance to a new place with this.
void Set(uintptr_t instance, const Mesh& mesh, int part, uintptr_t to, uint32_t id) {
    Function<void (__thiscall*)(uintptr_t, uintptr_t, uintptr_t)>(0x1ffde0)(mesh.model, Own(mesh, part), to);
    // The passes are worked out by the drawable that owns the mesh instance, and a costume is a thing of its own.
    const uintptr_t costume = instance == LaraInstance() ? costumes::Thing() : 0, owner = costume ? costume : instance;
    Function<void (__thiscall*)(uintptr_t)>(0x2fe2a0)(Base() + 0xc825d0 + Get<uint32_t>(owner + 0x50) * 0x110);
    Mesh after;
    Log("scenes: actor %u shows material %u in place of %u", id, MeshOf(instance, after) ? IdOf(Now(after, part)) : 0, IdOf(Own(mesh, part)));
}
void GiveBack(Loan& l) {
    const uint32_t slot = uint32_t(l.handle);
    const uintptr_t instance = Base() + kInstancePool + slot * kInstanceStride;
    Mesh mesh;
    if (slot < kInstanceMax && Get<uint64_t>(instance + 0xc8) == l.handle && MeshOf(instance, mesh) && mesh.model == l.model) {
        const int part = PartWith(mesh, l.swap.from);
        if (part >= 0 && l.shown && Now(mesh, part) == l.shown) Set(instance, mesh, part, Find(l.own), l.swap.id);
    }
    l = {};
}

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {0x1ffde0, "\x55\x8b\xec\x83\xec\x10\x56\x8b\xf1", 9},
        {0x28bb60, "\x55\x8b\xec\x8b\x4d\x08\x33\xd2\x8b\xc1\xf7\x35", 12},
        {0x2fe2a0, "\x55\x8b\xec\x83\xec\x2c\x53\x56", 8},
        {0x2fd910, "\x53\x8b\xdc\x83\xec\x08", 6},
    };
    uint32_t table[2];
    memcpy(&table[0], base + 0x28bb60 + 17, 4);
    memcpy(&table[1], base + 0x28bb60 + 12, 4);
    const auto at = uint32_t(reinterpret_cast<uintptr_t>(base));
    return SameBytes(base, signatures) && table[0] == at + kTable && table[1] == at + kTableSize && *reinterpret_cast<const uintptr_t*>(base + 0x96f854 + 9 * 4) == reinterpret_cast<uintptr_t>(base + 0x1ffde0);
}

void Collect(uintptr_t instance, uint32_t id, coop::SwapsEvent& out) {
    Mesh mesh;
    if (!MeshOf(instance, mesh)) return;
    for (int i = 0; i < mesh.count; ++i) {
        const uintptr_t own = Own(mesh, i), now = Now(mesh, i);
        if (own == now || out.count == coop::kSwapMax) continue;
        const SwapEntry entry{id, IdOf(own), IdOf(now)};
        bool known = !entry.from || !entry.to || entry.from == entry.to;
        for (uint32_t k = 0; k < out.count; ++k) known |= out.entries[k].id == id && out.entries[k].from == entry.from;
        if (!known) out.entries[out.count++] = entry;
    }
}

void Show(uintptr_t instance, uint32_t id, const coop::SwapsEvent& theirs) {
    const uint64_t handle = Get<uint64_t>(instance + 0xc8);
    for (Loan& l : g_lent) l.told = false;
    Mesh mesh;
    const bool here = MeshOf(instance, mesh);
    for (uint32_t i = 0; here && i < theirs.count; ++i) {
        const SwapEntry& swap = theirs.entries[i];
        if (swap.id != id) continue;
        Loan* use = nullptr;
        for (Loan& l : g_lent) if (l.handle == handle && l.model == mesh.model && l.swap.from == swap.from) use = &l;
        const bool isNew = !use;
        for (Loan& l : g_lent) if (!use && !l.handle) use = &l;
        if (!use) return;
        const int part = PartWith(mesh, swap.from);
        const uintptr_t material = Find(swap.to);
        if (isNew) *use = {handle, mesh.model, swap, 0, 0, false, false};
        use->told = true;
        const bool refused = part < 0 || !material, gone = part >= 0 && use->shown && Now(mesh, part) == use->shown && (refused || Find(use->swap.to) != use->shown);
        if (gone) {
            Set(instance, mesh, part, Find(use->own), id);
            use->shown = 0;
        }
        const bool noted = use->refused;
        use->refused = refused;
        if (refused || gone) {
            if (!noted) Log("scenes: actor %u keeps material %u, %s", id, swap.from, part < 0 ? "its mesh has no such part" : "the other one is not loaded here");
            continue;
        }
        const uintptr_t now = Now(mesh, part);
        if (!use->shown || now != use->shown) {
            const uint32_t own = now == Own(mesh, part) ? 0 : IdOf(now);
            if (now != Own(mesh, part) && !own) continue;  // not listed yet: it could not come back
            use->own = own;
        }
        use->swap.to = swap.to;
        use->shown = material;
        if (now == material) continue;
        Set(instance, mesh, part, material, id);
        if (!MeshOf(instance, mesh)) return;
    }
    for (Loan& l : g_lent) if (l.handle == handle && !l.told) GiveBack(l);
}
void PutBack(uintptr_t instance, const coop::SwapsEvent& own) {
    for (uint32_t i = 0; i < own.count; ++i) {
        Mesh mesh;
        const SwapEntry& swap = own.entries[i];
        const int part = MeshOf(instance, mesh) ? PartWith(mesh, swap.from) : -1;
        const uintptr_t material = Find(swap.to);
        if (part >= 0 && material && Now(mesh, part) == Own(mesh, part)) Set(instance, mesh, part, material, swap.id);
    }
}
void ReturnAll() { for (Loan& l : g_lent) if (l.handle) GiveBack(l); }
void Return(uintptr_t instance) {
    const uint64_t handle = Get<uint64_t>(instance + 0xc8);
    for (Loan& l : g_lent) if (l.handle && l.handle == handle) GiveBack(l);
}
int Lent() {
    int lent = 0;
    for (const auto& l : g_lent) lent += l.handle && !l.refused;
    return lent;
}

#ifdef TRCOOP_AUTOTEST
void Put(uintptr_t instance, int number, int other) {
    Mesh mesh;
    if (!First(instance, number) || !First(instance, other) || !MeshOf(instance, mesh)) return;
    Set(instance, mesh, number, number == other ? 0 : Own(mesh, other), coop::kLaraLook);
}
uint32_t First(uintptr_t instance, int number) {
    Mesh mesh;
    return MeshOf(instance, mesh) && number >= 0 && number < mesh.count ? IdOf(Own(mesh, number)) : 0;
}
#endif

}  // namespace scene_materials

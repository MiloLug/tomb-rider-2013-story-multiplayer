#include "features/script_nodes.h"

#include "engine/engine.h"

namespace script_nodes {
namespace {

using namespace engine;
using coop::NodeKey;

constexpr uint32_t kGraphMax = 20000, kNodeMax = 0xffff;
uint32_t g_nodes[kNodeMax];

struct Graph {
    uint32_t next, unused[11], nodes, more[4], count, rest[10], flags, owner;  // flags: in the upper half
};
static_assert(sizeof(Graph) == 0x78, "the engine's layout");

bool IsPlaced(uint32_t id) {
    return id <= INT32_MAX && AnyUnit([&](uintptr_t unit) { return fn::PlacementOf(int(Get<uint32_t>(unit)), int(id)) != 0; });
}
// The script of a level unit, or of an object the level places: both go by the same number in every game.
bool Shared(const Graph& g) {
    constexpr uint32_t kOfUnit = 0x10;
    return g.count && g.count <= kNodeMax && ((g.flags >> 16 & kOfUnit) || IsPlaced(g.owner));
}
// The table of a node's class stands for its kind.
uint16_t PrintOf(const Graph& g) {
    if (!ReadBytes(nullptr, g.nodes, g_nodes, g.count * 4)) return 0;
    uint32_t sum = 2166136261u;
    for (uint32_t i = 0; i < g.count; ++i) sum = (sum ^ (g_nodes[i] ? Get<uint32_t>(g_nodes[i]) - uint32_t(Base()) : 0)) * 16777619u;
    return uint16_t(sum ^ sum >> 16);
}
bool IsOf(uintptr_t node, uint32_t slot) { return Get<uint32_t>(node) == Base() + slot - 4; }

uintptr_t g_running;
void __fastcall OnScripted(void* self, void*, int message, void* data) {
    const uintptr_t outer = g_running;
    g_running = reinterpret_cast<uintptr_t>(self);
    fn::RunScripted(self, message, data);
    g_running = outer;
}

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {{fn::RunScripted.rva, "\x55\x8b\xec\x56\x8b\xf1\x8b\x4e\x40\x85\xc9\x74\x6b\x8b\x45\x08", 16}};
    return SameBytes(base, signatures) && *reinterpret_cast<const uintptr_t*>(base + slot::kScripted) == reinterpret_cast<uintptr_t>(base + fn::RunScripted.rva);
}
bool Install() { return SwapSlot(slot::kScripted, fn::RunScripted.rva, reinterpret_cast<void*>(&OnScripted)); }
uintptr_t Running() { return g_running; }

bool KeyOf(uintptr_t node, NodeKey& out) {
    Graph g;
    const uint32_t index = Get<uint16_t>(node + 0x18);
    if (!Read(Get<uint32_t>(node + 0xc), g) || !Shared(g) || index >= g.count || Get<uint32_t>(g.nodes + index * 4) != node) return false;
    out = {g.owner, uint16_t(g.flags >> 16), uint16_t(g.count), uint16_t(index), PrintOf(g)};
    return true;
}

uintptr_t Find(const NodeKey& key, uint32_t slot) {
    uintptr_t found = 0;
    Graph g;
    uint32_t at = Get<uint32_t>(Base() + at::kGraphs);
    for (uint32_t i = 0; at && i < kGraphMax && Read(at, g); ++i, at = g.next) {
        if (g.owner != key.owner || g.flags >> 16 != key.flags || g.count != key.nodes || !Shared(g) || PrintOf(g) != key.print) continue;
        if (found) return 0;  // two of them: which one is meant can't be told
        found = Get<uint32_t>(g.nodes + key.index * 4u);
    }
    return found && IsOf(found, slot) ? found : 0;
}

bool Any(uint32_t slot, bool (*visit)(uintptr_t, void*), void* context) {
    Graph g;
    uint32_t at = Get<uint32_t>(Base() + at::kGraphs);
    for (uint32_t i = 0; at && i < kGraphMax && Read(at, g); ++i, at = g.next) {
        if (!g.count || g.count > kNodeMax || !ReadBytes(nullptr, g.nodes, g_nodes, g.count * 4)) continue;
        for (uint32_t k = 0; k < g.count; ++k) if (const uint32_t node = g_nodes[k]; node && IsOf(node, slot)) {
            if (visit(node, context)) return true;
            if (!ReadBytes(nullptr, g.nodes, g_nodes, g.count * 4)) break;  // visit may have asked for a key
        }
    }
    return false;
}

#ifdef TRCOOP_AUTOTEST
uintptr_t OfScript(uint32_t owner, uint32_t index) {
    Graph g;
    uint32_t at = Get<uint32_t>(Base() + at::kGraphs);
    for (uint32_t i = 0; at && i < kGraphMax && Read(at, g); ++i, at = g.next)
        if (g.owner == owner && (g.flags >> 16 & kOfLevel) && index < g.count) return Get<uint32_t>(g.nodes + index * 4);
    return 0;
}
#endif

}  // namespace script_nodes

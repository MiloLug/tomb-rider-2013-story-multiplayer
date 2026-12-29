#include "selftest/shared_refs.h"

#include <windows.h>
#include <algorithm>
#include <unordered_map>

#include "engine/addresses.h"
#include "engine/engine.h"
#include "platform/log.h"

namespace shared_refs {
namespace {

using namespace engine;

constexpr uint32_t kEveryMs = 100, kLibrary = 9, kMaterial = 10;
constexpr int kPasses = 8, kSayMost = 60;
bool g_on;
int g_faults;

template<class Visit> void EachListed(Visit visit) {
    EachNode(at::kFiles, [&](uint32_t node) {
        const uint32_t file = Get<uint32_t>(node + 8), record = file ? Get<uint32_t>(file + 0xc) : 0;
        const uint32_t list = record ? Get<uint32_t>(record) : 0, count = record ? Get<uint32_t>(record + 4) : 0;
        for (uint32_t i = 0; i < count; ++i)
            if (Get<int>(list + i * 12) != -1) visit(file, uint32_t(Get<uint16_t>(list + i * 12 + 4)) << 24 | Get<uint32_t>(list + i * 12));
    });
}
struct Counts { uint32_t own, loader, files, state; };

void Explain(uint32_t section, const std::unordered_map<uint32_t, Counts>& all) {
    const auto found = all.find(section);
    const Counts c = found == all.end() ? Counts{} : found->second;
    Log("refs:   %s %u: own count %u, the loader's %u in state %u, listed by %u files", section >> 24 == kLibrary ? "library" : "material",
        section & 0xffffff, c.own, c.loader, c.state, c.files);
    int said = 0;
    EachListed([&](uint32_t file, uint32_t listed) {
        if (listed != section || ++said > 12) return;
        char name[80] = "";
        ReadBytes(nullptr, Get<uint32_t>(file + 0x18), name, sizeof name - 1);
        Log("refs:     %s, count %u, loading %d", name, Get<uint32_t>(file + 0x14), Get<uint32_t>(file + 0x38) != 0);
    });
}

}  // namespace

void Watch(bool on) { g_on = on; g_faults = 0; }
int Faults() { return g_faults; }

void Tick() {
    static uint32_t at;
    const uint32_t now = GetTickCount();
    if (!g_on || now - at < kEveryMs) return;
    at = now;
    static std::unordered_map<uint32_t, Counts> all;
    static std::unordered_map<uint32_t, uint32_t> alive;
    static std::unordered_map<uint32_t, uint64_t> told;
    all.clear();
    alive.clear();
    EachNode(at::kSections, [&](uint32_t node) {
        const uint32_t section = Get<uint32_t>(node + 4);
        if (section >> 24 != kLibrary && section >> 24 != kMaterial) return;
        Counts& c = all[section];
        c.loader = uint32_t(Get<uint16_t>(node + 8 + 0x30)) - Get<uint16_t>(node + 8 + 0x32);
        c.state = Get<uint32_t>(node + 8);
    });
    EachListed([&](uint32_t, uint32_t section) { if (section >> 24 == kLibrary || section >> 24 == kMaterial) ++all[section].files; });
    EachNode(at::kLibraries, [&](uint32_t node) { all[kLibrary << 24 | Get<uint32_t>(node + 4)].own = Get<uint32_t>(node + 12); alive[Get<uint32_t>(node + 8)] = Get<uint32_t>(node + 4); });
    EachNode(at::kMaterials, [&](uint32_t node) { all[kMaterial << 24 | Get<uint32_t>(node + 4)].own = Get<uint32_t>(node + 16); });
    for (const auto& [section, c] : all) {
        if (c.own == c.loader && c.own >= c.files) { told.erase(section); continue; }
        const uint64_t key = uint64_t(c.own) << 32 | uint64_t(c.loader) << 16 | c.files;
        uint64_t& last = told[section];
        if (last == key) continue;
        last = key;
        if (++g_faults <= kSayMost) { Log("refs: FAULT, the counts of a resource differ"); Explain(section, all); }
    }
    static std::unordered_map<uint32_t, uint32_t> dead;
    EachNode(at::kMaterials, [&](uint32_t node) {
        const uint32_t key = Get<uint32_t>(node + 4), material = Get<uint32_t>(node + 8), data = material ? Get<uint32_t>(material + 0xc) : 0;
        for (int p = 0; data && p < kPasses; ++p) {
            const uint32_t pass = Get<uint32_t>(data + 0x48 + uint32_t(p) * 4);
            for (int k = 0; pass && k < 2; ++k) {
                const uint32_t library = Get<uint32_t>(pass + uint32_t(k) * 4);
                if (!library || alive.count(library) || dead[key] == library) continue;
                dead[key] = library;
                if (++g_faults > kSayMost) continue;
                Log("refs: FAULT, material %u is alive, library %d of its pass %d at %08x is not", key, k, p, library);
                Explain(kMaterial << 24 | key, all);
            }
        }
    });
}

}  // namespace shared_refs

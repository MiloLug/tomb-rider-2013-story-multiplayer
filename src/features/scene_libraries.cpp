#include "features/scene_libraries.h"

#include <algorithm>
#include <vector>

#include "engine/engine.h"
#include "engine/game.h"
#include "platform/log.h"

namespace scene_libraries {
namespace {

using namespace engine;

constexpr uint32_t kLibrary = 9, kMaterial = 10;  // kinds of resources
constexpr uint32_t kPasses = 8;

struct Held {
    uint32_t file, list;  // both: the memory of a gone file can become another's
    std::vector<uint32_t> libraries;
};
std::vector<Held> g_held;
bool g_on = true;

// What the materials of the file use and the file itself does not count.
std::vector<uint32_t> Missing(uint32_t list, uint32_t count) {
    std::vector<uint32_t> own, materials, used, missing;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t kind = Get<uint16_t>(list + i * 12 + 4), id = Get<uint32_t>(list + i * 12);
        if (kind == kLibrary) own.push_back(id);
        if (kind == kMaterial) materials.push_back(id);
    }
    if (materials.empty()) return missing;
    int broken = 0;
    EachNode(at::kMaterials, [&](uint32_t node) {
        if (!std::count(materials.begin(), materials.end(), Get<uint32_t>(node + 4))) return;
        const uint32_t data = Get<uint32_t>(Get<uint32_t>(node + 8) + 0xc);
        for (uint32_t p = 0; data && p < kPasses; ++p) {
            const uint32_t pass = Get<uint32_t>(data + 0x48 + p * 4);
            for (uint32_t k = 0; pass && k < 2; ++k) used.push_back(Get<uint32_t>(pass + k * 4));
            broken += pass && !used.back();  // the vertex library, which no pass goes without
        }
    });
    if (broken) Log("scenes: %d passes of the scene's materials found no shader library", broken);
    EachNode(at::kLibraries, [&](uint32_t node) {
        const uint32_t id = Get<uint32_t>(node + 4);
        if (std::count(used.begin(), used.end(), Get<uint32_t>(node + 8)) && !std::count(own.begin(), own.end(), id)) missing.push_back(id);
    });
    return missing;
}

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::CountLibrary.rva, "\x55\x8b\xec\x8b\x4d\x08\x33\xd2\x8b\xc1\xf7\x35", 12},
        {fn::CountResource.rva, "\x55\x8b\xec\x8d\x45\x08\xb9", 7},
        {fn::DropResource.rva, "\x55\x8b\xec\x81\xec\x14\x04\x00\x00\x53\x8b\x5d\x08", 13},
    };
    return game::Matches(base) && SameBytes(base, signatures);
}

#ifdef TRCOOP_AUTOTEST
void Hold(bool on) { g_on = on; }
#endif

void Tick() {
    static const bool supported = Matches(reinterpret_cast<const uint8_t*>(Base()));
    static const uint32_t thread = GetCurrentThreadId();
    if (!supported || GetCurrentThreadId() != thread) return;
    std::vector<Held> now;
    for (uint32_t stream = g_on ? Get<uint32_t>(Base() + at::kSceneStreams) : 0; stream; stream = Get<uint32_t>(stream + 0x84)) {
        const uint32_t file = Get<uint32_t>(stream + 0x3d14), record = file ? Get<uint32_t>(file + 0xc) : 0;
        const uint32_t list = record && !Get<uint32_t>(file + 0x38) ? Get<uint32_t>(record) : 0;
        const auto same = [&](const Held& h) { return h.file == file && h.list == list; };
        if (!list || std::any_of(now.begin(), now.end(), same)) continue;
        const auto before = std::find_if(g_held.begin(), g_held.end(), same);
        if (before != g_held.end()) {
            now.push_back(std::move(*before));
            g_held.erase(before);
            continue;
        }
        now.push_back({file, list, Missing(list, Get<uint32_t>(record + 4))});
        // The game keeps two counts of a resource and lowers both when it is dropped.
        std::vector<uint32_t>& counted = now.back().libraries;
        counted.erase(std::remove_if(counted.begin(), counted.end(), [](uint32_t id) { return !fn::CountLibrary(0, id); }), counted.end());
        for (const uint32_t id : now.back().libraries) fn::CountResource(kLibrary << 24 | id);
        if (!now.back().libraries.empty()) Log("scenes: %zu shader libraries are held for the scene's file", now.back().libraries.size());
    }
    for (const Held& gone : g_held) {
        for (const uint32_t id : gone.libraries) fn::DropResource(kLibrary << 24 | id, 0);
        if (!gone.libraries.empty()) Log("scenes: %zu shader libraries are let go with the scene's file", gone.libraries.size());
    }
    g_held = std::move(now);
}

}  // namespace scene_libraries

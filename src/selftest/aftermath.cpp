#include "selftest/aftermath.h"

#include <math.h>

#include "engine/engine.h"
#include "features/level_pieces.h"
#include "platform/log.h"

namespace aftermath {
namespace {

using namespace engine;

constexpr int kThings = 6000, kSayMax = 40;
constexpr uint32_t kBornInPlay = 0x40000000;
constexpr float kMoved = 30;
struct Thing { uint32_t id, object; bool drawn; float at[3]; };
struct Level { coop::PiecesEvent pieces; int count; Thing things[kThings]; } g_kept, g_now;

void See(Level& out) {
    pieces::ReadAll(out.pieces);
    out.count = 0;
    EachInstance([&](uintptr_t instance, uint16_t flags) {
        if (flags & (kRemoving | kPlayer | kNpc | kCorpse | kCinematicActor) || InstanceId(instance) >= kBornInPlay || out.count == kThings) return;
        Thing& t = out.things[out.count++];
        t = {InstanceId(instance), ObjectNumber(instance), !(Get<uint8_t>(DrawableEntry(instance) + 0xee) & kNoDraw), {}};
        ReadBytes(nullptr, uint32_t(instance), t.at, sizeof t.at);
    });
}
const Thing* Find(const Level& level, uint32_t id) {
    for (int i = 0; i < level.count; ++i) if (level.things[i].id == id) return &level.things[i];
    return nullptr;
}

}  // namespace

void Keep() {
    See(g_kept);
    Log("aftermath: kept, %u units, %d things", g_kept.pieces.count, g_kept.count);
}
int Compare(const char* when) {
    See(g_now);
    int differ = 0, things = 0, both = 0;
    for (uint32_t i = 0; i < g_kept.pieces.count; ++i) for (uint32_t k = 0; k < g_now.pieces.count; ++k) {
        const coop::UnitPieces &was = g_kept.pieces.units[i], &is = g_now.pieces.units[k];
        if (was.unit != is.unit) continue;
        ++both;
        if (!memcmp(&was.layers, &is.layers, sizeof was.layers)) continue;
        ++differ;
        for (int l = -1; l < coop::kLayerMax; ++l) if (was.layers.Has(l) != is.layers.Has(l)) Log("aftermath: %s: piece %u:%d is %s", when, is.unit, l, is.layers.Has(l) ? "shown, was not" : "not shown, was");
    }
    const auto say = [&](const Thing& t, const char* what) { if (++things <= kSayMax) Log("aftermath: %s: object %u, id %u, %s", when, t.object, t.id, what); };
    for (int i = 0; i < g_kept.count; ++i) {
        const Thing &was = g_kept.things[i], *is = Find(g_now, was.id);
        if (!is) say(was, "is gone");
        else if (was.drawn != is->drawn) say(was, is->drawn ? "is drawn, was not" : "is not drawn, was");
        else if (fabsf(was.at[0] - is->at[0]) + fabsf(was.at[1] - is->at[1]) + fabsf(was.at[2] - is->at[2]) > kMoved) say(was, "stands elsewhere");
    }
    for (int i = 0; i < g_now.count; ++i) if (!Find(g_kept, g_now.things[i].id)) say(g_now.things[i], "is new");
    Log("aftermath: %s: %d of %d units show other pieces, %d of %d things differ", when, differ, both, things, g_kept.count);
    return differ;
}

}  // namespace aftermath

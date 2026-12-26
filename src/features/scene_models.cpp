#include "features/scene_models.h"

#include <string.h>

#include "core/scene_fit.h"
#include "engine/engine.h"
#include "platform/log.h"

namespace scene_models {
namespace {

using namespace engine;

constexpr uint32_t kLeftoverMs = 200;  // the next updates remove the old object and make the new one
constexpr uint16_t kRemove = 1, kDelayRemove = 0x2000;  // of an instance's flags
constexpr int kActorMax = 32, kSceneMax = 4, kChannelMax = 512, kSegmentMax = 512;

// A scene that was looked at, from its first call on: scripts may prepare one long before it plays.
struct Scene {
    uintptr_t handler, table;
    int frames;
    uint32_t since, clearedAt;
    bool cleared, dressed;
} g_scenes[kSceneMax];

struct Channel { uint32_t at; fit::Shift shift; } g_channels[kChannelMax];
size_t g_channelCount;
uintptr_t g_channelsOf, g_channelTable;

struct Held { int object, id; uintptr_t handler; } g_held[32];  // loaded for an actor, let go once scene and actor are gone
size_t g_heldCount;
#ifdef TRCOOP_AUTOTEST
int g_ownPlaces;
#endif

int PlaceChannel(uintptr_t actor, int bone) { return Get<int>(actor + 0xc) + 14 * bone + 9; }

// Where the running scene has the joints in this frame; 0 when it cannot be read.
int ReadScene(uintptr_t handler, int index, fit::SceneJoint* out) {
    const uintptr_t actor = ActorEntry(handler, index), ids = Get<uint32_t>(Get<uint32_t>(handler + 0x17c) + 0x14);
    const uintptr_t list = ids ? Get<uint32_t>(ids + uint32_t(index) * 0xc + 8) : 0, rests = Get<uint32_t>(actor + 0x10);
    const uintptr_t channels = Get<uint32_t>(handler + 0x100);
    const int count = Get<int>(actor + 8);
    if (!list || !rests || !channels || count <= 0 || count > fit::kJointMax) return 0;
    for (int i = 0; i < count; ++i) {
        float rest[16];
        out[i].bone = Get<int16_t>(list + uint32_t(i) * 4);
        if (!Read(rests + uint32_t(i) * 64, rest)) return 0;
        // The game keeps the inverse, which for a rotation is the transposed one.
        for (int c = 0; c < 3; ++c) for (int r = 0; r < 3; ++r) out[i].rest[c * 3 + r] = rest[r * 4 + c];
        for (int k = 0; k < 3; ++k)
            if (!Read(channels + uint32_t(PlaceChannel(actor, i) + k) * 0x10 + 4, out[i].place[k])) return 0;
    }
    return count;
}
// Where the actor's own model has them.
int ReadModel(uintptr_t instance, fit::ModelJoint* out) {
    const int base = Get<int8_t>(MeshEntry(instance) + 0x15);
    const uintptr_t model = base >= 0 ? Get<uint32_t>(Get<uint32_t>(Get<uint32_t>(instance + 0x40) + 0x34) + uint32_t(base) * 4) : 0;
    const uintptr_t segments = Get<uint32_t>(model + 0x6c), ids = Get<uint32_t>(model + 0x70);
    const int total = segments ? Get<int>(segments) : 0, pairs = ids ? Get<int>(ids) : 0;
    if (!model || total <= 0 || total > kSegmentMax || pairs <= 0 || pairs > fit::kJointMax) return 0;
    static int boneOf[kSegmentMax];
    memset(boneOf, 0xff, sizeof boneOf);
    const uintptr_t pair = Get<uint32_t>(ids + 8), first = Get<uint32_t>(segments + 4);
    for (int i = 0; i < pairs; ++i)
        if (const uint16_t segment = Get<uint16_t>(pair + uint32_t(i) * 4 + 2); segment < total) boneOf[segment] = Get<int16_t>(pair + uint32_t(i) * 4);
    int count = 0;
    for (int k = 0; k < total && count < fit::kJointMax; ++k) {
        if (boneOf[k] < 0) continue;
        const int parent = Get<int>(first + uint32_t(k) * 0x40 + 0x38);
        // The root and what hangs on it are carried by the scene.
        out[count].parent = parent >= 1 && parent < total ? boneOf[parent] : -1;
        out[count].bone = boneOf[k];
        if (!Read(first + uint32_t(k) * 0x40 + 0x20, out[count++].place)) return 0;
    }
    return count;
}

bool Hold(int object, int id, uintptr_t handler) {
    if (g_heldCount == sizeof g_held / sizeof *g_held) return false;
    fn::RequestObject(object);
    g_held[g_heldCount++] = {object, id, handler};
    return true;
}

bool PlaysElsewhere(uintptr_t instance, uintptr_t handler) {
    return AnyScene([&](uintptr_t other, uintptr_t) {
        if (other == handler || !ScenePlays(other)) return false;
        for (int i = 0; i < ActorCount(other) && i < kActorMax; ++i) if (Playing(other, i) == instance) return true;
        return false;
    });
}
// An object whose level piece went off can stay, its removal delayed. The scene taking control ends the delay, so the object
// would vanish and its successor stand idle: let it go before.
bool LeftoversGone(Scene& scene, uint32_t now) {
    for (int i = 0; i < ActorCount(scene.handler) && i < kActorMax; ++i) {
        const int id = Get<int>(ActorEntry(scene.handler, i));
        const uintptr_t instance = id >= 0 ? FindInstance(uint32_t(id)) : 0;
        if (!instance || (FlagsOf(instance) & (kRemove | kDelayRemove)) != (kRemove | kDelayRemove)) continue;
        // The piece may stay off, and the game waits without end for an actor whose object is not loaded.
        if (PlaysElsewhere(instance, scene.handler) || !Hold(int(ObjectNumber(instance)), id, scene.handler)) continue;
        fn::EndRemovalDelay(instance);
        scene.clearedAt = now;
        scene.cleared = true;
        Log("scenes: actor %d was left from a level piece that went off, made anew", id);
    }
    return !scene.cleared || now - scene.clearedAt >= kLeftoverMs;
}

// An actor on whose model too many joints are off gets its own places back, for the whole scene.
void Dress(uintptr_t handler, int index) {
    static fit::SceneJoint joints[fit::kJointMax];
    static fit::ModelJoint model[fit::kJointMax];
    static float offsets[fit::kJointMax][3];
    const uintptr_t actor = ActorEntry(handler, index), instance = Playing(handler, index);
    if (!instance || Get<int>(actor) < 0) return;
    const int count = ReadScene(handler, index, joints), modelCount = ReadModel(instance, model);
    const int off = fit::CountOff(joints, count, model, modelCount);
    if (off <= fit::kLimit) return;
    fit::Offsets(joints, count, model, modelCount, offsets);
    for (int i = 0; i < count; ++i)
        for (int k = 0; k < 3; ++k) {
            if (offsets[i][k] == 0 || g_channelCount == kChannelMax) continue;
            Channel& c = g_channels[g_channelCount++];
            c.at = Get<uint32_t>(handler + 0x100) + uint32_t(PlaceChannel(actor, i) + k) * 0x10;
            c.shift.Set(offsets[i][k]);
        }
#ifdef TRCOOP_AUTOTEST
    ++g_ownPlaces;
#endif
    Log("scenes: actor %d, object %d, has %d joints off and keeps its own places", Get<int>(actor), int(ObjectNumber(instance)), off);
}
void ShiftChannels() {
    for (size_t i = 0; i < g_channelCount; ++i) {
        float* value = reinterpret_cast<float*>(uintptr_t(g_channels[i].at));
        g_channels[i].shift.Apply(value[0], value[1]);
    }
}

Scene* Known(uintptr_t handler) {
    for (auto& s : g_scenes)
        if (s.handler == handler && s.table == Get<uint32_t>(handler + 0x68) && s.frames == SceneLength(handler)) return &s;
    return nullptr;
}
Scene* Begin(uintptr_t handler, uint32_t now) {
    Scene* use = nullptr;
    for (auto& s : g_scenes) if (s.handler == handler) use = &s;
    for (auto& s : g_scenes) if (!use && !s.handler) use = &s;
    if (!use) {
        use = &g_scenes[0];
        for (auto& s : g_scenes) if (now - s.since > now - use->since) use = &s;
    }
    *use = {};
    use->handler = handler;
    use->table = Get<uint32_t>(handler + 0x68);
    use->frames = SceneLength(handler);
    use->since = now;
    return use;
}

}  // namespace

uintptr_t Playing(uintptr_t handler, int index) {
    return InstanceOf(Get<uint64_t>(ActorEntry(handler, index) + 0x30));
}

uintptr_t ActorOf(uintptr_t handler, int index, int* id) {
    *id = Get<int>(ActorEntry(handler, index));
    if (*id < 0) return 0;
    const uintptr_t playing = Playing(handler, index);
    return playing ? playing : FindInstance(uint32_t(*id));
}
uintptr_t WithId(uintptr_t handler, uint32_t wanted) {
    for (int i = 0, id; i < ActorCount(handler) && i < 32; ++i)
        if (const uintptr_t actor = ActorOf(handler, i, &id); actor && uint32_t(id) == wanted) return actor;
    return 0;
}

bool Ready(uintptr_t handler, uint32_t now) {
    Scene* scene = Known(handler);
    if (!scene) scene = Begin(handler, now);
    return ScenePlays(handler) || LeftoversGone(*scene, now);
}

bool __fastcall OnIsOver(void* self, void*) {
    const uintptr_t handler = reinterpret_cast<uintptr_t>(self);
    // Its first frame is over: every actor is there.
    if (ScenePlays(handler) && !SceneIsOver(handler))
        if (Scene* s = Known(handler); s && !s->dressed) {
            s->dressed = true;
            g_channelCount = 0;
            g_channelsOf = handler;
            g_channelTable = Get<uint32_t>(handler + 0x100);
            for (int i = 0; i < ActorCount(handler) && i < kActorMax; ++i) Dress(handler, i);
        }
    if (g_channelCount && g_channelsOf == handler && g_channelTable == Get<uint32_t>(handler + 0x100) && !SceneIsOver(handler) &&
        SceneFrame(handler) != -1) ShiftChannels();
    return fn::SceneFramesOver(handler);
}

void Tick(bool playing) {
    const uintptr_t current = SceneHandler();
    if (g_channelsOf && g_channelsOf != current) { g_channelsOf = 0; g_channelCount = 0; }
    // After a level or a checkpoint has loaded, nothing of the scenes before is there.
    if (!playing) memset(g_scenes, 0, sizeof g_scenes);
    for (auto& s : g_scenes) if (s.handler && !AnyScene([&](uintptr_t handler, uintptr_t) { return handler == s.handler; })) s = {};
    for (size_t i = 0; i < g_heldCount;) {
        const uintptr_t instance = FindInstance(uint32_t(g_held[i].id));
        bool wanted = instance && int(ObjectNumber(instance)) == g_held[i].object;
        for (const auto& s : g_scenes) wanted |= s.handler == g_held[i].handler;
        if (wanted) { ++i; continue; }
        fn::DropObject(g_held[i].object);
        g_held[i] = g_held[--g_heldCount];
    }
}

#ifdef TRCOOP_AUTOTEST
int OwnPlaces() { return g_ownPlaces; }
int JointsOff(uintptr_t handler, int index) {
    static fit::SceneJoint joints[fit::kJointMax];
    static fit::ModelJoint model[fit::kJointMax];
    const uintptr_t instance = Playing(handler, index);
    const int count = instance ? ReadScene(handler, index, joints) : 0, modelCount = count ? ReadModel(instance, model) : 0;
    return modelCount > fit::kLimit ? fit::CountOff(joints, count, model, modelCount) : -1;
}
#endif

}  // namespace scene_models

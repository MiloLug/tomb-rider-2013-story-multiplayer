#include "features/scene_effects.h"

#include <string.h>

#include "engine/engine.h"
#include "features/scene_materials.h"
#include "features/scene_models.h"
#include "features/script_nodes.h"
#include "platform/log.h"

namespace scene_effects {
namespace {

using namespace engine;
using coop::NodeKey;
using coop::NodeKind;
using coop::NodePlay;
using coop::NodesEvent;
using coop::kPlayMax;

constexpr int kEachFrame = 1, kFired = 2;  // a node's messages
constexpr uint32_t kKeepMs = 2000;    // so long a play is told at least, also when nothing of it lives any more
constexpr uint32_t kYoungMs = 1000;   // an older play is not heard or felt any more
// Groups of the lent effects, one per loan. The game's own ones are numbers of the level data, seen up to 0xff, and the scene's
// have a high bit.
constexpr uint16_t kLentGroup = 0x5c0, kEndedGroup = 0x5bf;
constexpr size_t kLivingMax = 64;

struct Living {
    uint32_t ids[kLivingMax];
    size_t count = 0;
    bool full = false;  // there are more
    bool Has(uint32_t id) const { for (size_t i = 0; i < count; ++i) if (ids[i] == id) return true; return false; }
    void Add(uint32_t id) {
        if (Has(id)) return;
        if (count < kLivingMax) ids[count++] = id; else full = true;
    }
};

// Emitters of an instance: visit(emitter).
template<class Visit> void EachEmitter(uintptr_t instance, Visit visit) {
    const uintptr_t part = fn::EffectPart(instance);
    uintptr_t emitter = Get<uint32_t>(part ? part + 0x58 : 0);
    for (int i = 0; emitter && i < 0x800; ++i) {
        const uintptr_t next = Get<uint32_t>(emitter + 0x35c);
        visit(emitter);
        emitter = next;
    }
}
uint32_t EmitterId(uintptr_t emitter) { return Get<uint32_t>(emitter); }
uint16_t* GroupOf(uintptr_t emitter) {
    const uintptr_t owner = Get<uint32_t>(emitter + 0x2f0);
    return owner ? reinterpret_cast<uint16_t*>(owner + 0x18) : nullptr;
}
template<class Visit> void EachLight(uintptr_t instance, Visit visit) {
    const uint32_t count = Get<uint32_t>(Base() + at::kLightCount);
    for (uint32_t i = 0; i < count && i < at::kLightMax; ++i) {
        const uintptr_t light = Base() + at::kLights + i * at::kLightSize;
        if ((Get<uint8_t>(light + 0x2c) & 1) && Get<uint32_t>(light) == instance) visit(light);
    }
}
uint32_t LightId(uintptr_t light) { return Get<uint32_t>(light + 0x24); }
uint16_t& LightGroup(uintptr_t light) { return *reinterpret_cast<uint16_t*>(light + 0x16); }
// Flashes and timed lights stand in a list of their own as well.
template<class Visit> void EachTimed(uintptr_t instance, Visit visit) {
    uintptr_t effect = Get<uint32_t>(Base() + at::kEffects);
    for (int i = 0; effect && i < 4096; ++i, effect = Get<uint32_t>(effect)) if (Get<uint32_t>(effect + 0xc) == instance) visit(effect);
}
void Collect(uintptr_t instance, Living& emitters, Living& lights) {
    EachEmitter(instance, [&](uintptr_t e) { emitters.Add(EmitterId(e)); });
    EachLight(instance, [&](uintptr_t l) { lights.Add(LightId(l)); });
}

// What the own scripts have played, for the friends and to tell which plays of a friend need no loan.
struct OwnPlay {
    NodePlay play;       // nodes 0: free
    uint64_t actor;
    uint32_t at;
    Living emitters, lights;
} g_own[32];
struct Count { NodeKey node; uint16_t plays; } g_counts[64];  // since the scene began
size_t g_countUsed;
coop::SceneKey g_scene;
bool g_inScene, g_listens;
DWORD g_thread;

bool SameNode(const NodeKey& a, const NodeKey& b) { return !memcmp(&a, &b, sizeof a); }
void SceneBegins(coop::SceneKey key) {
    if (g_inScene && g_scene == key) return;
    g_inScene = true;
    g_scene = key;
    g_countUsed = 0;
    for (OwnPlay& o : g_own) o.play.nth = 0;
}
uint16_t Counted(const NodeKey& key) {
    for (size_t i = 0; i < g_countUsed; ++i) if (SameNode(g_counts[i].node, key)) return g_counts[i].plays;
    return 0;
}
uint16_t CountOne(const NodeKey& key) {
    if (!g_inScene) return 0;
    for (size_t i = 0; i < g_countUsed; ++i) if (SameNode(g_counts[i].node, key)) return ++g_counts[i].plays;
    if (g_countUsed < sizeof g_counts / sizeof *g_counts) g_counts[g_countUsed++] = {key, 1};
    return 1;
}
bool Lives(const OwnPlay& o, uint32_t now) {
    const uintptr_t actor = o.play.node.nodes ? InstanceOf(o.actor) : 0;
    if (!actor) return false;
    if (now - o.at < kKeepMs) return true;
    bool lives = false;
    EachEmitter(actor, [&](uintptr_t e) { lives |= o.emitters.Has(EmitterId(e)); });
    EachLight(actor, [&](uintptr_t l) { lives |= o.lights.Has(LightId(l)); });
    return lives;
}
OwnPlay* LastOf(const NodeKey& key) {
    OwnPlay* last = nullptr;
    for (OwnPlay& o : g_own) if (o.play.node.nodes && SameNode(o.play.node, key) && (!last || int32_t(o.at - last->at) >= 0)) last = &o;
    return last;
}
// What a node gives its effects besides the character: a place, a turn, a target, a marker.
constexpr uint32_t kGiven = 0x70, kGivenUses = 0x6c, kPlace = 0x10, kTurn = 0x20, kTarget = 0x40, kMarker = 0x64;
constexpr uint32_t kPlaceBit = 0x8, kTurnBit = 0x10, kTargetBit = 0x40, kMarkerBit = 0x80;
bool Describe(uintptr_t node, NodePlay& out) {
    out = {};
    if (!script_nodes::KeyOf(node, out.node)) return false;
    out.kind = NodeKind::effect;
    const uintptr_t given = node + kGiven;
    const uint32_t uses = Get<uint32_t>(given + kGivenUses);
    if (!(uses & (kPlaceBit | kTargetBit | kMarkerBit))) return true;  // as the engine: a turn alone does not count
    if (uses & kPlaceBit) { out.uses |= coop::kUsesPlace; ReadBytes(nullptr, uint32_t(given + kPlace), out.place, 12); }
    if (uses & kTurnBit) { out.uses |= coop::kUsesTurn; ReadBytes(nullptr, uint32_t(given + kTurn), out.turn, 12); }
    if (uses & kTargetBit) { out.uses |= coop::kUsesTarget; ReadBytes(nullptr, uint32_t(given + kTarget), out.target, 12); }
    if (uses & kMarkerBit) { out.uses |= coop::kUsesMarker; out.marker = int16_t(Get<int>(given + kMarker)); }
    return true;
}

void __fastcall OnEffect(void* self, void*, int message, void* data) {
    if (!g_listens || GetCurrentThreadId() != g_thread || (message != kEachFrame && message != kFired)) { fn::RunEffect(self, message, data); return; }
    constexpr uint32_t kStarts = 0x80;
    const uintptr_t node = reinterpret_cast<uintptr_t>(self);
    const bool starts = message == kFired && (Get<uint32_t>(node + 0x14) & kStarts) && !Get<uint8_t>(node + 0x44);
    const uintptr_t before = InstanceOf(Get<uint64_t>(node + 0x28));
    Living emitters, lights;
    if (before) Collect(before, emitters, lights);
    fn::RunEffect(self, message, data);
    const uintptr_t actor = InstanceOf(Get<uint64_t>(node + 0x28));
    if (!actor || !Get<uint32_t>(node + 0x30)) return;
    NodePlay play;
    OwnPlay* own = nullptr;
    if (starts) {
        if (!Describe(node, play)) return;
        play.nth = CountOne(play.node);
        if (emitters.full || lights.full) return;
        const uint32_t now = GetTickCount();
        own = &g_own[0];
        for (OwnPlay& o : g_own) {
            if (!Lives(o, now)) { own = &o; break; }
            if (int32_t(o.at - own->at) < 0) own = &o;
        }
        *own = {play, PoolKey(actor), now, {}, {}};
    } else {
        if (emitters.full || lights.full) return;
        bool more = before != actor;
        EachEmitter(actor, [&](uintptr_t e) { more |= !emitters.Has(EmitterId(e)); });
        EachLight(actor, [&](uintptr_t l) { more |= !lights.Has(LightId(l)); });
        NodeKey key;
        if (!more || !script_nodes::KeyOf(node, key) || !(own = LastOf(key)) || own->actor != PoolKey(actor)) return;
    }
    const bool known = before == actor;
    EachEmitter(actor, [&](uintptr_t e) { if (known ? !emitters.Has(EmitterId(e)) : Get<float>(e + 0x44) == 0) own->emitters.Add(EmitterId(e)); });
    EachLight(actor, [&](uintptr_t l) { if (!lights.Has(LightId(l))) own->lights.Add(LightId(l)); });
}

// The controller. The engine's own call starts a rumble; what it added is told from what was there.
struct Shake { uint8_t place; float strength, left; };  // a motor for a while. place: of 8 x 2
constexpr uint32_t kShakeSize = 0x14, kRumbles = 0x140, kRumbleSize = 0x24;
constexpr size_t kShakes = 16, kRumbleMax = 16;
float* ShakeTime(size_t place) { return reinterpret_cast<float*>(Base() + at::kRumble + place / 2 * kShakeSize + place % 2 * 4); }
float* ShakeStrength(size_t place) { return ShakeTime(place) + 2; }
uint32_t RumbleAt(size_t i) {
    const uintptr_t rumble = Base() + at::kRumble + kRumbles + i * kRumbleSize;
    return Get<uint8_t>(rumble + 8) ? Get<uint32_t>(rumble + 0x20) : 0;
}

struct Loan {
    bool active;
    uint64_t actor;
    int passed;           // frames of its list that have been played
    bool playing;         // its list is not over yet
    bool heard;
    uint32_t rumbles[4], sounds[4];
    size_t rumbleCount, soundCount, shakeCount;
    Shake shakes[4];
    uintptr_t mesh, ownMesh;
} g_loans[kPlayMax];
coop::PlayLoans g_plays;
coop::SceneQueue<NodesEvent> g_heard;
bool g_follows, g_shows, g_wasTold;  // follows: a scene of the friend is played here. shows: with a list
bool g_friendTells;
NodesEvent g_sent;

// One that has run out is forgotten: its place may be an own one's by now.
void FollowShakes(Loan& l) {
    size_t kept = 0;
    for (size_t i = 0; i < l.shakeCount; ++i) {
        Shake s = l.shakes[i];
        const float left = *ShakeTime(s.place);
        if (left <= 0 || left > s.left || *ShakeStrength(s.place) != s.strength) continue;
        s.left = left;
        l.shakes[kept++] = s;
    }
    l.shakeCount = kept;
}
void StopRumbles(Loan& l) {
    FollowShakes(l);
    for (size_t i = 0; i < l.rumbleCount; ++i) fn::StopRumble(l.rumbles[i], false);  // one that is over is not found
    for (size_t i = 0; i < l.shakeCount; ++i) {
        *ShakeTime(l.shakes[i].place) = 0;
        *ShakeStrength(l.shakes[i].place) = 0;
    }
    l.rumbleCount = l.shakeCount = 0;
}
void StopAllRumbles() { for (Loan& l : g_loans) if (l.active) StopRumbles(l); }

struct Handle { uint32_t object; int32_t holders; };
uintptr_t LastSound() {
    const uint32_t list = Get<uint32_t>(Get<uint32_t>(Base() + at::kSounds)), last = Get<uint32_t>(list ? list + 4 : 0);
    return list && last != list ? Get<uint32_t>(last + 8) : 0;
}
void StopSounds(Loan& l) {
    constexpr int kAll = 5;
    for (size_t i = 0; i < l.soundCount; ++i) {
        auto* handle = reinterpret_cast<Handle*>(uintptr_t(l.sounds[i]));
        if (handle->object) fn::EndSound(handle->object, kAll);
        if (--handle->holders) continue;
        uint32_t& free = *reinterpret_cast<uint32_t*>(Base() + at::kFreeHandle);
        handle->object = free;
        free = l.sounds[i];
    }
    l.soundCount = 0;
}

bool HasOwnLight(uintptr_t actor) {
    bool own = false;
    EachLight(actor, [&](uintptr_t l) { own |= LightGroup(l) < kLentGroup || LightGroup(l) >= kLentGroup + kPlayMax; });
    return own;
}
// The friend's list ends what was started on the character: for us, what own scripts have started on it in this scene.
void EndOwn(uintptr_t actor, int16_t group) {
    bool any = false;
    const auto ended = [&](uint16_t& now) { if (group == -1 || now == uint16_t(group)) { now = kEndedGroup; any = true; } };
    for (const OwnPlay& o : g_own) {
        if (!o.play.node.nodes || !o.play.nth || o.actor != PoolKey(actor)) continue;
        EachEmitter(actor, [&](uintptr_t e) { if (uint16_t* g = GroupOf(e); g && o.emitters.Has(EmitterId(e))) ended(*g); });
        EachLight(actor, [&](uintptr_t l) { if (o.lights.Has(LightId(l))) ended(LightGroup(l)); });
    }
    if (any) fn::EndEffects(actor, kEndedGroup);
}

struct Entry { uint16_t info; int16_t frame; uint8_t number, unused[3]; uint16_t code, words[7]; };
void StartNew(Loan& l, uintptr_t actor, uintptr_t library, uintptr_t data, void* given, uint16_t group) {
    Living emitters, lights, timed;
    Collect(actor, emitters, lights);
    EachTimed(actor, [&](uintptr_t t) { timed.Add(uint32_t(t)); });
    if (emitters.full || lights.full || timed.full) return;  // own ones could not be told from the lent ones
    uint32_t rumbles[kRumbleMax];
    float times[kShakes];
    for (size_t i = 0; i < kRumbleMax; ++i) rumbles[i] = RumbleAt(i);
    for (size_t i = 0; i < kShakes; ++i) times[i] = *ShakeTime(i);
    fn::StartEffect(actor, Get<uint32_t>(actor + 0x40), library, data, 0, given, false, -1, false);
    EachEmitter(actor, [&](uintptr_t e) { if (uint16_t* g = GroupOf(e); g && !emitters.Has(EmitterId(e))) { *g = group; } });
    EachLight(actor, [&](uintptr_t t) { if (!lights.Has(LightId(t))) { LightGroup(t) = group; } });
    EachTimed(actor, [&](uintptr_t t) { if (!timed.Has(uint32_t(t))) *reinterpret_cast<uint16_t*>(t + 0x18) = group; });
    for (size_t i = 0; i < kRumbleMax && l.rumbleCount < 4; ++i)
        if (const uint32_t number = RumbleAt(i); number && number != rumbles[i]) { l.rumbles[l.rumbleCount++] = number; }
    for (size_t i = 0; i < kShakes && l.shakeCount < 4; ++i)
        if (*ShakeTime(i) != times[i]) { l.shakes[l.shakeCount++] = {uint8_t(i), *ShakeStrength(i), *ShakeTime(i)}; }
}
// A full list would throw out one of the own rumbles.
bool RumbleFits(const Loan& l) {
    if (l.rumbleCount == 4 || l.shakeCount == 4) return false;
    bool rumble = false, shake = false;
    for (size_t i = 0; i < kRumbleMax; ++i) rumble |= !RumbleAt(i);
    for (size_t i = 0; i < kShakes; i += 2) shake |= !*ShakeTime(i) && !*ShakeTime(i + 1);
    return rumble && shake;
}
void PlayEntry(Loan& l, const NodePlay& play, uintptr_t actor, uintptr_t library, uintptr_t at, const Entry& e, void* given, uint16_t group) {
    enum : uint16_t { kEmitter = 10, kFlash = 11, kRumble = 13, kLight = 15, kEndsSoftly = 18, kEnds = 21, kEndsSoftlyToo = 23, kEndsToo = 24 };
    constexpr uint16_t kStopsAll = 3;  // every rumble, also the own ones
    enum { kSound, kEffect };
    const uintptr_t data = at + 8;
    const int kind = e.info & 3;
    if (kind == kSound && l.heard && g_friendTells && l.soundCount < 4) {
        const uintptr_t last = LastSound();
        fn::StartSound(data, actor, play.uses & coop::kUsesPlace ? play.place : nullptr, e.number, -255, false, 0.f, false);
        if (const uintptr_t sound = LastSound(); sound && sound != last) {
            uint32_t handle = 0;
            fn::HoldSound(&handle, sound);
            if (handle) { l.sounds[l.soundCount++] = handle; }
        }
    }
    if (kind != kEffect) return;  // a call into the game's scripts or the camera could change the story
    switch (e.code) {
    case kEmitter: case kFlash: StartNew(l, actor, library, data, given, group); break;
    case kLight:
        if (!HasOwnLight(actor)) StartNew(l, actor, library, data, given, group);
        else Log("scenes: actor %u keeps its own light, there is only one on each", play.id);
        break;
    case kRumble:
        if (l.heard && g_friendTells && e.words[0] != kStopsAll && RumbleFits(l)) StartNew(l, actor, library, data, given, group);
        break;
    case kEndsSoftly: case kEnds: case kEndsSoftlyToo: case kEndsToo: if (!e.words[1]) EndOwn(actor, int16_t(e.words[0])); break;
    }
}
// The part of the list that has come due. The own node is looked up each time.
void Step(int k, const NodePlay& play, int frames) {
    Loan& l = g_loans[k];
    const uintptr_t actor = InstanceOf(l.actor), node = actor && l.playing ? script_nodes::Find(play.node, slot::kEffect) : 0;
    const uintptr_t both = Get<uint32_t>(node ? node + 0x30 : 0);
    const uint32_t library = Get<uint32_t>(both);
    uint32_t at = Get<uint32_t>(both ? both + 4 : 0);
    if (!at || !fn::EffectPart(actor)) { l.playing = false; return; }
    alignas(16) uint8_t given[0x70]{};
    uint32_t uses = 0;
    if (play.uses & coop::kUsesPlace) { uses |= kPlaceBit; memcpy(given + kPlace, play.place, 12); }
    if (play.uses & coop::kUsesTurn) { uses |= kTurnBit; memcpy(given + kTurn, play.turn, 12); }
    if (play.uses & coop::kUsesTarget) { uses |= kTargetBit; memcpy(given + kTarget, play.target, 12); }
    const int marker = play.marker;
    if ((play.uses & coop::kUsesMarker) && (marker == Get<int>(node + 0x6c) || (marker >= 0 && marker < int(Get<uint16_t>(DrawableEntry(actor) + 0x38))))) {
        uses |= kMarkerBit;
        memcpy(given + kMarker, &marker, 4);
    }
    memcpy(given + kGivenUses, &uses, 4);
    const int from = l.passed, to = l.passed += frames;
    bool more = false;
    Entry e;
    for (int i = 0; i < 256 && Read(at, e) && e.info != 0xffff; ++i, at += 8 + (e.info >> 12) * 4u) {
        constexpr uint16_t kSkip = 4, kMode = 0x3f0;
        if (e.frame >= to) more = true;
        else if (e.frame >= from && !(e.info & (kSkip | kMode))) PlayEntry(l, play, actor, library, at, e, uses ? given : nullptr, uint16_t(kLentGroup + k));
    }
    l.playing = more;
}

// Another mesh of a character: chosen in its drawable by a pointer of its own.
uintptr_t OtherMesh(uintptr_t actor) { return Get<uint32_t>(DrawableEntry(actor) + 0x48); }
uintptr_t MeshOfNode(const NodeKey& key) {
    const uintptr_t node = script_nodes::Find(key, slot::kSwapMesh), mesh = Get<uint32_t>(node ? node + 0x30 : 0);
    return mesh && Get<uint32_t>(mesh) == Base() + table::kMeshInstance ? mesh : 0;
}
void Hang(uintptr_t actor, uintptr_t mesh) {
    auto* drawable = reinterpret_cast<uint8_t*>(DrawableEntry(actor));
    *reinterpret_cast<uint32_t*>(drawable + 0x48) = uint32_t(mesh);
    drawable[0xed] = 1;  // the passes it is drawn in are worked out again
}
bool GiveMesh(Loan& l, const NodePlay& play, uintptr_t actor) {
    const uintptr_t node = script_nodes::Find(play.node, slot::kSwapMesh), theirs = MeshOfNode(play.node);
    const uintptr_t device = Get<uint32_t>(Base() + at::kRenderDevice);
    if (!theirs || Get<uint32_t>(node + 0x20) != play.id || !device ||
        Get<uint32_t>(Get<uint32_t>(device) + 0x150) != Base() + fn::NewMeshInstance.rva) return false;
    // An instance of our own: the node's goes with its level unit.
    l.mesh = fn::NewMeshInstance(device, Get<uint32_t>(theirs + 0x1c));
    if (!l.mesh) return false;
    scene_materials::Return(actor);  // they are lent to the mesh it wears
    l.ownMesh = OtherMesh(actor);
    Hang(actor, l.mesh);
    return true;
}
void TakeMesh(Loan& l, uintptr_t actor) {
    if (!l.mesh) return;
    if (actor && OtherMesh(actor) == l.mesh) {
        scene_materials::Return(actor);
        Hang(actor, l.ownMesh);
    }
    (*reinterpret_cast<void (__thiscall***)(uintptr_t)>(l.mesh))[0](l.mesh);  // the engine frees it when no frame shows it any more
    l.mesh = 0;
}

bool OwnDoes(uintptr_t handler, const NodePlay& play) {
    if (play.kind == NodeKind::mesh) {
        const uintptr_t actor = scene_models::WithId(handler, play.id), other = actor ? OtherMesh(actor) : 0;
        return other && other == MeshOfNode(play.node);
    }
    if (play.nth) return Counted(play.node) >= play.nth;
    const OwnPlay* own = LastOf(play.node);
    return own && Lives(*own, GetTickCount());
}
bool Begin(uintptr_t handler, int k, const NodePlay& play) {
    Loan& l = g_loans[k];
    l = {};
    const bool lara = play.id == coop::kLaraLook, mesh = play.kind == NodeKind::mesh;
    const uintptr_t actor = !lara ? scene_models::WithId(handler, play.id) : mesh ? 0 : LaraInstance();
    const char* why = !actor || (FlagsOf(actor) & kRemoving) ? "the actor is not here"
                      : !script_nodes::Find(play.node, mesh ? slot::kSwapMesh : slot::kEffect) ? "the node is not here"
                      : !mesh && !fn::EffectPart(actor) ? "it can have no effects" : nullptr;
    if (!why) {
        l.active = true;
        l.actor = PoolKey(actor);
        l.playing = !mesh;
        l.heard = play.ageMs < kYoungMs;
        if (mesh && !GiveMesh(l, play, actor)) why = "the mesh is not for it";
        else if (!mesh) Step(k, play, 1);
    }
    if (why) l = {};
    Log("scenes: %s of node %u:%u on actor %u, %s%s", mesh ? "the mesh" : "effects", play.node.owner, play.node.index, play.id,
        why ? "left out: " : "as in the acting player's game", why ? why : "");
    return !why;
}
void End(int k) {
    Loan& l = g_loans[k];
    if (!l.active) return;
    const uintptr_t actor = InstanceOf(l.actor);
    if (actor && !l.mesh) fn::EndEffects(actor, kLentGroup + k);
    TakeMesh(l, actor);
    StopRumbles(l);
    StopSounds(l);
    l = {};
}

struct MeshNode { uint32_t mesh; NodeKey key; bool shared; };
MeshNode g_meshNodes[8];  // of the scene that is led; mesh 0: free
size_t g_meshNodeCount;
bool NodeOfMesh(uint32_t mesh, NodeKey& out) {
    for (size_t i = 0; i < g_meshNodeCount; ++i) {
        const MeshNode& m = g_meshNodes[i];
        if (m.mesh != mesh) continue;
        if (m.shared && MeshOfNode(m.key) != mesh) { g_meshNodeCount = 0; break; }  // the unit of that node went
        out = m.key;
        return m.shared;
    }
    if (g_meshNodeCount == sizeof g_meshNodes / sizeof *g_meshNodes) return false;
    MeshNode& m = g_meshNodes[g_meshNodeCount++];
    m = {mesh, {}, false};
    m.shared = script_nodes::Any(slot::kSwapMesh, [](uintptr_t node, void* context) {
        auto& found = *static_cast<MeshNode*>(context);
        return Get<uint32_t>(node + 0x30) == found.mesh && script_nodes::KeyOf(node, found.key);
    }, &m);
    out = m.key;
    return m.shared;
}

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::StartEffect.rva, "\x53\x8b\xdc\x83\xec\x08\x83\xe4\xf0\x83\xc4\x04\x55\x8b\x6b\x04", 16},
        {fn::StartSound.rva, "\x53\x8b\xdc\x83\xec\x08\x83\xe4\xf0\x83\xc4\x04\x55\x8b\x6b\x04", 16},
        {fn::EndEffects.rva, "\x55\x8b\xec\x56\x8b\x75\x0c\x8b\xc6\x25\x00\xe0\x00\x00\x89\x45", 16},
        {fn::EffectPart.rva, "\xff\x71\x54\xff\x71\x50\xe8\x05\xda\xf8\xff", 11},
        {fn::StopRumble.rva, "\x55\x8b\xec\xff\x75\x08\xe8\xc5\xfc\xff\xff\x83\xc4\x04\x85\xc0", 16},
        {fn::HoldSound.rva, "\x55\x8b\xec\x56\x8b\x75\x08\x57\x8b\xf9\x85\xf6\x74\x2e\x66\x83", 16},
        {fn::EndSound.rva, "\x55\x8b\xec\x8b\x49\x18\x85\xc9\x74\x06\x8b\x01\x5d\xff\x60\x10", 16},
        {fn::RunEffect.rva, "\x55\x8b\xec\x83\xec\x08\x56\x8b\xf1\x57\xf6\x46\x14\x01\x74\x0e", 16},
        {fn::RunSwapMesh.rva, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\xf1\x85\xc0\x74\x63\x83\xf8\x02", 16},
    };
    return SameBytes(base, signatures) && *reinterpret_cast<const uintptr_t*>(base + slot::kEffect) == reinterpret_cast<uintptr_t>(base + fn::RunEffect.rva) &&
           *reinterpret_cast<const uintptr_t*>(base + slot::kSwapMesh) == reinterpret_cast<uintptr_t>(base + fn::RunSwapMesh.rva);
}
bool Install() { return SwapSlot(slot::kEffect, fn::RunEffect.rva, reinterpret_cast<void*>(&OnEffect)); }

void Receive(const NodesEvent& nodes) { g_heard.Add(nodes, GetTickCount()); }
void ForgetFriends() {
    g_heard.Forget();
    StopAllRumbles();
}
void Listen(bool on) {
    g_listens = on || g_shows;
    g_thread = GetCurrentThreadId();
    if (!g_listens) for (OwnPlay& o : g_own) o.play.node.nodes = 0;
}
void Stopped() {
    g_wasTold = false;
    if (!g_follows) g_inScene = false;
}

void GiveBack() {
    if (!g_follows) return;
    g_follows = g_shows = g_inScene = false;
    g_plays.EndAll([](int k, const NodePlay&) { End(k); });
    g_heard.Clear(g_scene);
}

void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, uintptr_t handler, bool again) {
    if (again || !g_inScene || !(g_scene == key)) g_meshNodeCount = 0;
    SceneBegins(key);
    static coop::EventMessage m;
    m = {};
    m.type = coop::EventType::nodes;
    NodesEvent& now = m.nodes;
    const int frame = SceneFrame(handler);
    now.unit = key.unit;
    now.cine = key.cine;
    now.frame = uint32_t(frame > 0 ? frame : 0);
    const uint32_t time = GetTickCount(), lara = InstanceId(LaraInstance());
    for (int i = 0, id; i < ActorCount(handler) && i < 32 && now.count < kPlayMax; ++i) {
        const uintptr_t actor = scene_models::ActorOf(handler, i, &id), other = actor ? OtherMesh(actor) : 0;
        NodeKey node;
        if (other && NodeOfMesh(uint32_t(other), node)) {
            now.plays[now.count] = {node, uint32_t(id), 0, 0, 0, NodeKind::mesh, 0, {}, {}, {}};
            ++now.count;
        }
    }
    // The latest ones, if there are too many.
    static OwnPlay* order[sizeof g_own / sizeof *g_own];
    size_t living = 0;
    for (OwnPlay& o : g_own) {
        const uintptr_t actor = Lives(o, time) ? InstanceOf(o.actor) : 0;
        if (!actor) { o.play.node.nodes = 0; continue; }
        o.play.id = InstanceId(actor) == lara ? coop::kLaraLook : InstanceId(actor);
        if (o.play.id != coop::kLaraLook && !scene_models::WithId(handler, o.play.id)) continue;
        size_t at = living++;
        for (; at && int32_t(order[at - 1]->at - o.at) < 0; --at) order[at] = order[at - 1];
        order[at] = &o;
    }
    for (size_t i = 0; i < living && now.count < kPlayMax; ++i) {
        NodePlay& play = now.plays[now.count];
        play = order[i]->play;
        const uint32_t age = time - order[i]->at;
        play.ageMs = uint16_t(age < 0xffff ? age : 0xffff);
        bool twice = false;  // of before the scene
        for (uint32_t k = 0; k < now.count; ++k) twice |= SameNode(now.plays[k].node, play.node) && now.plays[k].nth == play.nth;
        if (!twice) ++now.count;
    }
    if (now.count < kPlayMax) now.plays[now.count] = {};
    if (!again && g_wasTold && coop::SamePlays(g_sent, now)) return;
    for (uint32_t i = 0; i < now.count; ++i) {
        bool known = false;
        for (uint32_t k = 0; g_wasTold && k < g_sent.count; ++k) known |= SameNode(g_sent.plays[k].node, now.plays[i].node) && g_sent.plays[k].nth == now.plays[i].nth;
        const NodePlay& p = now.plays[i];
        if (!known) Log("scenes: node %u:%u has played on actor %u at frame %u, time %u, and the friends are told", p.node.owner, p.node.index, p.id, now.frame, p.nth);
    }
    g_sent = now;
    g_wasTold = true;
    world.SendToAll(peers, m);
}

void Show(coop::SceneKey key, uintptr_t handler, bool paused) {
    if (g_follows && !(g_scene == key)) GiveBack();
    g_follows = true;
    SceneBegins(key);
    const bool first = !g_shows;
    const uint32_t now = GetTickCount();
    g_friendTells = g_heard.fresh(key, now);
    for (Loan& l : g_loans) FollowShakes(l);
    if (paused || !g_friendTells) StopAllRumbles();
    const NodesEvent* theirs = paused ? nullptr : g_heard.At(key, SceneFrame(handler), now);
    if (!theirs) return;
    g_shows = true;
    const int frames = Get<int>(Base() + at::kEffectFrames);
    g_plays.Each([&](int k, const NodePlay& play) { if (g_loans[k].playing) Step(k, play, frames > 0 ? frames : 0); });
    g_plays.Update(*theirs, first, now, [&](const NodePlay& play) { return OwnDoes(handler, play); },
                   [&](int k, const NodePlay& play) { return Begin(handler, k, play); }, [](int k, const NodePlay&) { End(k); });
}

#ifdef TRCOOP_AUTOTEST
int Lent() {
    int lent = 0;
    for (const Loan& l : g_loans) lent += l.active;
    return lent;
}
static bool IsLent(uint32_t group) { return group >= kLentGroup && group < kLentGroup + kPlayMax; }
int Emitters(uintptr_t instance, bool lent) {
    int count = 0;
    if (instance) EachEmitter(instance, [&](uintptr_t e) { const uint16_t* g = GroupOf(e); count += !lent || (g && IsLent(*g)); });
    return count;
}
int Lights(uintptr_t instance, bool lent) {
    int count = 0;
    if (instance) EachLight(instance, [&](uintptr_t l) { count += !lent || IsLent(LightGroup(l)); });
    return count;
}
int Rumbles() {
    int lent = 0;
    for (const Loan& l : g_loans) lent += int(l.rumbleCount + l.shakeCount);
    return lent;
}
int Mesh(uintptr_t instance) {
    const uintptr_t other = instance ? OtherMesh(instance) : 0;
    for (const Loan& l : g_loans) if (other && l.mesh == other) return 2;
    return other != 0;
}
bool NodeAt(int actor, uint32_t index, NodeKey* out, NodeKind* kind) {
    struct Wanted { int actor; uint32_t index; NodeKey* out; } wanted{actor, index, out};
    for (*kind = NodeKind::effect; *kind <= NodeKind::mesh; *kind = NodeKind(uint8_t(*kind) + 1)) {
        if (script_nodes::Any(*kind == NodeKind::mesh ? slot::kSwapMesh : slot::kEffect, [](uintptr_t node, void* context) {
                auto& w = *static_cast<Wanted*>(context);
                return Get<int>(node + 0x20) == w.actor && Get<uint16_t>(node + 0x18) == w.index && script_nodes::KeyOf(node, *w.out);
            }, &wanted)) return true;
    }
    return false;
}
bool PlayOwn(const NodeKey& key) {
    constexpr uint32_t kStarts = 0x80, kOn = 2;
    const bool effect = script_nodes::Find(key, slot::kEffect) != 0;
    const uintptr_t node = script_nodes::Find(key, effect ? slot::kEffect : slot::kSwapMesh);
    if (!node) return false;
    auto& inputs = *reinterpret_cast<uint32_t*>(node + 0x14);
    const uint32_t before = inputs;
    inputs = effect ? kStarts : kOn;
    if (effect) OnEffect(reinterpret_cast<void*>(node), nullptr, kFired, nullptr);
    else fn::RunSwapMesh(reinterpret_cast<void*>(node), kFired, nullptr);
    inputs = before;
    return true;
}
#endif

}  // namespace scene_effects

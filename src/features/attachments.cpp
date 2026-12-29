#include "features/attachments.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "core/animation_capture.h"
#include "core/gear_loan.h"
#include "core/model_state.h"
#include "core/poses.h"
#include "core/scene.h"
#include "engine/engine.h"
#include "features/bystanders.h"
#include "features/costumes.h"
#include "features/forced_scene.h"
#include "features/hair.h"
#include "features/level_links.h"
#include "features/level_things.h"
#include "features/loads.h"
#include "features/models.h"
#include "features/scene_models.h"
#include "features/visual.h"
#include "platform/log.h"

namespace attachments {
namespace {

using namespace engine;

[[maybe_unused]] constexpr uint8_t kInView = 0x1, kRendered = 0x2;

struct Part {
    uint64_t handle = 0;
    coop::GearEntry entry{};
    bool removing = false;
    uint32_t joints = 0;  // 0: as the engine has it
    coop::JointPlace pose[coop::kJointMax];
#ifdef TRCOOP_AUTOTEST
    float bent = 0;  // of the pose it was drawn in
    uint32_t drawnAt = 0;
    int bones = 0;
    float apart[animation::kMaxBones]{};  // from each bone of the friend, as drawn
#endif
};
// More than one list: things put away stay until the engine has removed them.
using Parts = Part[coop::kGearMax * 2];
struct Try { uint32_t object; models::Retry retry; };
using Tries = Try[coop::kGearMax];
Parts g_parts[coop::kMaxPeers];
Tries g_tries[coop::kMaxPeers];
loads::Book g_loads("gear", false, 30);
visual::DrawTable g_drawTable;

// On the local Lara and the actors, while a friend's scene is shown.
constexpr int kLent = -1;
struct Hidden { uint64_t handle; uintptr_t drawable; };  // handle 0: free
struct Body {
    uint32_t actor;  // 0: Lara, or nobody yet
    bool forgotten;
    Parts parts;
    Tries tries;
    coop::GearEvent lends;
    coop::GearLoan loan;
    coop::SceneQueue<coop::GearEvent, 16> heard;
    Hidden hidden[coop::kGearMax];
} g_bodies[1 + 2 * coop::kLookMax];  // Lara first, then the actors of a scene and of the next one
visual::DrawTable g_undrawn;
constexpr uint32_t kPoseEveryMs = 100, kPoseGoneMs = 5000;
struct OwnPose { uint32_t id, seenAt; coop::PoseWatch pose; } g_ownPoses[48];
struct HeardPose { uint64_t from; uint32_t id, turn, count; coop::JointPlace joints[coop::kJointMax]; } g_heardPoses[160];  // from 0: free
uint32_t g_poseTurn;
SRWLOCK g_poseLock = SRWLOCK_INIT;  // the engine's drawing reads the pose of a part
coop::GearEvent g_sent[coop::kLookMax + bystanders::kToldMax];  // by the actor's place in the scene
uint32_t g_posesAt[coop::kLookMax + bystanders::kToldMax];

uint32_t g_hairMesh[coop::kMaxPeers];  // of the simulated hair that hangs on the friend's model; 0: none
bool g_simulated[coop::kMaxPeers];  // which hair the model is set up for; the other one must not be drawn

uintptr_t Address(void* instance) { return reinterpret_cast<uintptr_t>(instance); }
uintptr_t Hierarchy(uintptr_t instance) { return fn::LinkPart(instance); }
bool Rig(uintptr_t instance, animation::Rig& out) { return animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(instance), out); }

// The engine looks markers up, but takes the number of a bone as it is.
bool HasPlace(uintptr_t instance, coop::LinkKind kind, uint16_t place) {
    // Not from its rig: a scene can still show an actor that is marked for removal.
    return kind != coop::LinkKind::bone || place < loads::JointsOf(ObjectNumber(instance));
}

// visit(instance, hierarchy component) for what hangs on it directly.
template<class Visit> void EachChild(uintptr_t instance, Visit visit) {
    uintptr_t child = Get<uint32_t>(Hierarchy(instance) + 0x98);
    for (int n = 0; child && n < 64; ++n) {
        const uintptr_t link = Hierarchy(child);
        if (!link) return;
        const uintptr_t next = Get<uint32_t>(link + 0x9c);
        visit(child, link);
        child = next;
    }
}

bool Seen(uintptr_t child, uintptr_t link, coop::GearEntry& out) {
    out = {};
    const uint32_t object = Get<uint32_t>(child + 0x40);
    const int at = Get<int16_t>(link + 0xa6), by = Get<int16_t>(link + 0xa8);
    const uint8_t atKind = Get<uint8_t>(link + 0xaa), byKind = Get<uint8_t>(link + 0xab);
    if (!Harmless(object) || at < 0 || by < 0 || atKind > uint8_t(coop::LinkKind::markerPlace) || byKind > uint8_t(coop::LinkKind::markerPlace)) return false;
    if (Get<uint8_t>(DrawableEntry(child) + 0xee) & (kNoDraw | kNoMesh)) return false;
    out.object = uint16_t(Get<uint32_t>(object + 0xc));
    out.model = Get<uint8_t>(MeshEntry(child) + 0x14);
    out.hidden = Get<uint64_t>(MeshEntry(child) + 0x20);
    out.at = uint16_t(at); out.atKind = coop::LinkKind(atKind);
    out.by = uint16_t(by); out.byKind = coop::LinkKind(byKind);
    return out.object != 0;
}

#ifdef TRCOOP_AUTOTEST
// From where the engine drew the thing last, not from where the mod put it.
int Apart(uintptr_t part, const animation::Rig& holder, float* out) {
    const uint32_t drawn = Get<uint32_t>(Get<uint32_t>(DrawableEntry(part) + 0x34) + 0x10);
    float place[16], bones[animation::kMaxBones][16];
    if (!drawn || !Get<uint32_t>(drawn) || !ReadBytes(nullptr, drawn + 0x50, place, sizeof place) || !ReadBytes(nullptr, holder.matrices, bones, holder.count * 64u)) return 0;
    for (int i = 0; i < holder.count; ++i) out[i] = hypotf(hypotf(place[12] - bones[i][12], place[13] - bones[i][13]), place[14] - bones[i][14]);
    return holder.count;
}
void NoteDrawn(void* drawable) {
    const uintptr_t instance = Get<uint32_t>(Address(drawable) + 0x18);
    if (!(static_cast<uint8_t*>(drawable)[0xee] & kRendered)) return;
    const uint64_t handle = HandleOf(instance);
    for (auto& parts : g_parts) for (Part& p : parts) if (handle && p.handle == handle) {
        animation::Rig holder;
        if (!Rig(Get<uint32_t>(Hierarchy(instance) + 0x94), holder)) return;
        p.bones = Apart(instance, holder, p.apart);
        p.drawnAt = GetTickCount();
    }
}
#endif

uint32_t RenderMesh(uintptr_t drawable) {
    const uint32_t chosen = Get<uint32_t>(drawable + 0x48);
    const uint32_t model = chosen ? chosen : Get<uint32_t>(Get<uint32_t>(drawable + 0x24) + Get<uint8_t>(MeshEntry(Get<uint32_t>(drawable + 0x18)) + 0x14) * 4u);
    return model ? Get<uint32_t>(model + 0x1c) : 0;
}
Part* PartOf(uint64_t handle) {
    for (Parts& parts : g_parts) for (Part& p : parts) if (handle && p.handle == handle) return &p;
    for (Body& b : g_bodies) for (Part& p : b.parts) if (handle && p.handle == handle) return &p;
    return nullptr;
}
#ifdef TRCOOP_AUTOTEST
float Bent(const float* matrices, uint32_t count) {
    float sum = 0;
    for (uint32_t i = 1; i < count; ++i) {
        float m[16];
        animation::Relative(matrices, matrices + i * 16, m);
        sum += fabsf(m[12]) + fabsf(m[13]) + fabsf(m[14]) + 20 * (3 - m[0] - m[5] - m[10]);
    }
    return sum;
}
#endif
void TakePose(Part& part, const animation::Rig& rig) {
    float* const matrices = reinterpret_cast<float*>(uintptr_t(rig.matrices));
    AcquireSRWLockShared(&g_poseLock);
    for (uint32_t i = 0; part.joints == rig.count && i < rig.count; ++i) {
        const float none[3]{};
        animation::Bone bone;
        memcpy(bone.values, part.pose[i].values, sizeof bone.values);
        animation::Unpack(bone, none, matrices + i * 16);
    }
    ReleaseSRWLockShared(&g_poseLock);
#ifdef TRCOOP_AUTOTEST
    part.bent = Bent(matrices, rig.count);
#endif
}
int SlotOf(uint64_t handle) {
    for (int i = 0; i < coop::kMaxPeers; ++i) for (const Part& part : g_parts[i]) if (handle && part.handle == handle) return i;
    return -1;
}

bool Follow(void* drawable, animation::Rig& rig, uintptr_t& holder, void*& matrix);
bool Pose(uintptr_t holder) {
    void* drawable = reinterpret_cast<void*>(DrawableEntry(holder));
    if (!visual::Owns(holder) || bystanders::ApplyPose(drawable) || models::ApplyBones(drawable)) return true;
    if (!PartOf(HandleOf(holder))) return false;
    animation::Rig rig;
    uintptr_t next;
    void* matrix;
    return Follow(drawable, rig, next, matrix);
}
// The engine hangs it on the pose the model has between draws, which is not the one the friend is shown in.
bool Follow(void* drawable, animation::Rig& rig, uintptr_t& holder, void*& matrix) {
    const uintptr_t instance = Get<uint32_t>(Address(drawable) + 0x18), link = instance ? Hierarchy(instance) : 0;
    holder = link ? Get<uint32_t>(link + 0x94) : 0;
    if (!holder || !Pose(holder) || !Rig(instance, rig)) return false;
    if (Part* const part = PartOf(HandleOf(instance))) TakePose(*part, rig);
    fn::FollowHolder(link, instance, rig.matrices, rig.count);
    matrix = reinterpret_cast<void*>(uintptr_t(rig.matrices));  // what has no skin is drawn at the place the call gives
    const uint32_t previous = Get<uint32_t>(rig.transform + 0x38);
    if (previous && previous != rig.matrices) memcpy(reinterpret_cast<void*>(uintptr_t(previous)), reinterpret_cast<void*>(uintptr_t(rig.matrices)), rig.count * 64u);
    return true;
}
bool __thiscall BeforeDraw(void* drawable, void* matrix, void* info) {
    animation::Rig rig;
    uintptr_t holder;
    return Follow(drawable, rig, holder, matrix) && visual::EngineBefore(drawable, matrix, info);
}
void __thiscall Draw(void* drawable, void* matrix, void* info) {
    animation::Rig rig;
    uintptr_t holder;
    if (!Follow(drawable, rig, holder, matrix)) return;
    const uint32_t mesh = RenderMesh(Address(drawable));
    if (mesh && hair::Of(mesh)) {
        const int slot = SlotOf(HandleOf(rig.instance));
        if (slot < 0 || !g_simulated[slot] || !hair::Draw(slot, mesh, holder, Get<Vector>(rig.matrices + 0x30), drawable, matrix, info)) return;
    } else visual::EngineDraw(drawable, matrix, info);
#ifdef TRCOOP_AUTOTEST
    NoteDrawn(drawable);
#endif
}

bool SameThing(const coop::GearEntry& a, const coop::GearEntry& b) { return a.object == b.object && a.model == b.model; }

void PutAway(Part& part) {
    const uintptr_t instance = visual::Resolve(part.handle);
    if (!instance || part.removing || !visual::Owns(instance)) return;
    fn::TakeOff(Hierarchy(instance));
    visual::Retire(instance);
    part.removing = true;
}

bool Make(Part& part, const coop::GearEntry& entry, uintptr_t model, int streamId) {
    Vector position{};
    Read(model, position);
    const uintptr_t instance = visual::Spawn(loads::Object(entry.object), entry.model, position, {}, streamId);
    if (!instance) return false;
    visual::SetUp(instance);
    visual::SetSolid(instance, false);
    // The engine hangs it on without looking whether it has one.
    const bool fit = fn::CollisionPart(instance) && Hierarchy(instance);
    if (!fit || (!g_drawTable.Install(instance, &BeforeDraw, &Draw))) { visual::Retire(instance); return false; }
    part = {};
    part.handle = visual::Handle(instance);
    return true;
}

}  // namespace

bool Harmless(uint32_t object) {
    constexpr uint32_t kPlayer = 0x8, kEnemy = 0x10, kVehicle = 0x20, kDisabled = 0x2000, kPerson = 0x400000;
    const uint32_t data = object ? Get<uint32_t>(object) : 0;
    return data && !(Get<uint32_t>(data + 4) & (kPlayer | kEnemy | kVehicle | kDisabled | kPerson)) && !Get<uint8_t>(data + 0x30);
}

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::LinkPart.rva, "\x8b\x51\x50\x8b\x49\x54\x8b\xc1\x83\xc8\x00", 11},
        {fn::HangOn.rva, "\x55\x8b\xec\x8b\x55\x08\x56\x8b\xf1\x39\x96\x90", 12},
        {fn::TakeOff.rva, "\x55\x8b\xec\x51\x53\x56\x8b\xf1\x8b\x9e\x90\x00\x00\x00", 14},
        {fn::FollowHolder.rva, "\x53\x8b\xdc\x83\xec\x08\x83\xe4\xf0\x83\xc4\x04\x55\x8b\x6b\x04", 16},
    };
    return hair::Matches(base) && SameBytes(base, signatures);
}

namespace {
bool Undrawn(uintptr_t instance) {
    const uint64_t handle = PoolKey(instance);
    for (const Body& b : g_bodies) for (const Hidden& h : b.hidden) if (h.handle && h.handle == handle) return true;
    return false;
}
// wanted(child) tells whether it is listed, with what hangs on it.
template<class Wanted> bool List(uintptr_t holder, coop::GearEvent& out, uintptr_t (&things)[coop::kGearMax], Wanted wanted) {
    out = {};
    if (!holder) return false;
    const auto add = [&](uintptr_t what, uint8_t on) {
        EachChild(what, [&](uintptr_t child, uintptr_t link) {
            if (out.count == coop::kGearMax || !wanted(child) || level_links::Level(child) || !Seen(child, link, out.entries[out.count])) return;
            out.entries[out.count].on = on;
            things[out.count++] = child;
        });
    };
    add(holder, 0);
    for (uint32_t i = 0; i < out.count; ++i) add(things[i], uint8_t(i + 1));
    if (out.count < coop::kGearMax) out.entries[out.count] = {};
    for (uint32_t i = 0; i < out.count; ++i) for (uint32_t k = 0; k < i; ++k) out.entries[i].nth += out.entries[k].object == out.entries[i].object;
    return true;
}
void PosesFrom(Parts& parts, uint64_t from, uint32_t actor) {
    for (Part& part : parts) {
        if (!part.handle || part.removing) continue;
        const uint32_t id = coop::GearPoseId(actor, part.entry.object, part.entry.nth);
        const HeardPose* told = nullptr;
        for (const HeardPose& h : g_heardPoses) if (from && id && h.from == from && h.id == id) told = &h;
        AcquireSRWLockExclusive(&g_poseLock);
        part.joints = told ? told->count : 0;
        if (told) memcpy(part.pose, told->joints, told->count * sizeof *told->joints);
        ReleaseSRWLockExclusive(&g_poseLock);
    }
}
// again: also what has not changed.
void SharePoses(coop::World& world, const coop::Peers& peers, uint32_t actor, const coop::GearEvent& gear, const uintptr_t* things, uint32_t now, bool again) {
    for (uint32_t i = 0; i < gear.count; ++i) {
        const uint32_t id = coop::GearPoseId(actor, gear.entries[i].object, gear.entries[i].nth), mesh = RenderMesh(DrawableEntry(things[i]));
        animation::Rig rig;
        static float matrices[coop::kJointMax][16];
        if (!id || (mesh && hair::Of(mesh)) || !Rig(things[i], rig) || rig.count < 2 || rig.count > coop::kJointMax) continue;
        if (!ReadBytes(nullptr, rig.matrices, matrices, rig.count * 64u)) continue;
        coop::JointPlace joints[coop::kJointMax];
        bool good = true;
        for (uint32_t k = 0; good && k < rig.count; ++k) {
            const float none[3]{};
            float seen[16];
            animation::Bone bone;
            animation::Relative(matrices[0], matrices[k], seen);
            good = animation::Pack(seen, none, bone);
            memcpy(joints[k].values, bone.values, sizeof bone.values);
        }
        OwnPose* use = nullptr;
        for (OwnPose& o : g_ownPoses) if (o.id == id) use = &o;
        for (OwnPose& o : g_ownPoses) if (!use && (!o.id || now - o.seenAt > kPoseGoneMs)) { use = &o; *use = {id, now, {}}; }
        if (!good || !use) continue;
        use->seenAt = now;
        use->pose.See(joints, rig.count, now);
        if (again) use->pose.Again();
        if (!use->pose.Due()) continue;
        static coop::EventMessage m;
        m = {};
        m.type = coop::EventType::pose;
        m.pose.id = id;
        m.pose.count = rig.count;
        memcpy(m.pose.joints, joints, rig.count * sizeof *joints);
        world.SendToAll(peers, m);
        use->pose.Told();
    }
}
void Hang(Parts& parts, Tries& allTries, int slot, uintptr_t model, const coop::GearEvent& told, int streamId, uint32_t now) {
    bool there[coop::kGearMax]{};
    uintptr_t made[coop::kGearMax]{};  // by entry
    for (Part& part : parts) {
        const uintptr_t instance = visual::Resolve(part.handle);
        if (!instance) { part = {}; continue; }
        if (part.removing) continue;
        int found = -1;
        for (uint32_t i = 0; i < told.count && found < 0; ++i) if (!there[i] && SameThing(told.entries[i], part.entry)) found = int(i);
        if (found < 0 || (FlagsOf(instance) & kRemoving)) { PutAway(part); continue; }
        there[found] = true;
        made[found] = instance;
        part.entry.hidden = told.entries[found].hidden;
        g_loads.Ask(part.entry.object, now);
        memcpy(reinterpret_cast<void*>(MeshEntry(instance) + 0x20), &part.entry.hidden, sizeof part.entry.hidden);
        KeepFromSave(instance);
    }
    // Once all are known: one may hang on another that comes later in the list of parts.
    uint32_t hairMesh = 0;
    for (Part& part : parts) for (uint32_t i = 0; i < told.count; ++i) {
        if (!part.handle || part.removing || made[i] != visual::Resolve(part.handle)) continue;
        const coop::GearEntry& entry = told.entries[i];
        const uintptr_t holder = entry.on ? made[entry.on - 1] : model, link = Hierarchy(made[i]);
        if (!holder) { PutAway(part); break; }
        if (!HasPlace(holder, entry.atKind, entry.at) || !HasPlace(made[i], entry.byKind, entry.by)) break;
        if (const uint32_t mesh = RenderMesh(DrawableEntry(made[i])); slot != kLent && !hairMesh && mesh && hair::Of(mesh)) {
            hairMesh = mesh;
            hair::Prepare(slot, entry.object, mesh, now);
        }
        if (Get<uint32_t>(link + 0x94) != holder || part.entry.at != entry.at || part.entry.atKind != entry.atKind || part.entry.by != entry.by ||
            part.entry.byKind != entry.byKind)
            fn::HangOn(link, holder, int(entry.atKind), int16_t(entry.at), int(entry.byKind),
                                                                                           int16_t(entry.by));
        part.entry = entry;
        break;
    }
    if (slot != kLent) g_hairMesh[slot] = hairMesh;
    for (uint32_t i = 0; i < told.count; ++i) {
        const coop::GearEntry& entry = told.entries[i];
        if (there[i] || !KnownObject(entry.object) || (entry.on && !made[entry.on - 1])) continue;
        if (g_loads.Holds(entry.object) || costumes::HasRoom(now)) g_loads.Ask(entry.object, now);
        if (!g_loads.Ready(entry.object) || !loads::MeshOf(entry.object, entry.model) || !Harmless(loads::Object(entry.object))) continue;
        auto& tries = allTries[i];
        if (tries.object != entry.object) tries = {entry.object, {}};
        if (!tries.retry.Due(now)) continue;
        Part* part = nullptr;
        for (Part& p : parts) if (!p.handle) { part = &p; break; }
        if (!part) return;
        if (!Make(*part, entry, model, streamId)) {
            tries.retry.Failed(now);
            Log("gear: object %u could not be made", entry.object);
            continue;
        }
        tries.retry.Worked();
        part->entry = entry;
        part->entry.at = 0xffff;  // hung on at the next turn
        char whose[24];
        snprintf(whose, sizeof whose, slot == kLent ? "for the scene somebody" : "friend %d", slot);
        Log("gear: %s has object %u, at %u %u by %u %u, hidden %08x%08x", whose, entry.object, unsigned(entry.atKind), entry.at, unsigned(entry.byKind),
            entry.by, unsigned(entry.hidden >> 32), unsigned(entry.hidden));
    }
}

void HideOnly(Hidden (&hidden)[coop::kGearMax], const uintptr_t* things, uint32_t bits) {
    for (Hidden& h : hidden) {
        bool still = false;
        for (uint32_t i = 0; h.handle && i < coop::kGearMax; ++i) still |= bits >> i & 1 && PoolKey(things[i]) == h.handle;
        if (h.handle && !still) { g_undrawn.Remove(h.drawable); h = {}; }
    }
    for (uint32_t i = 0; i < coop::kGearMax; ++i) {
        if (!(bits >> i & 1) || Undrawn(things[i])) continue;
        for (Hidden& h : hidden) if (!h.handle) {
            if (g_undrawn.Install(things[i], &visual::DrawsNothing, &visual::DrawNothing)) h = {PoolKey(things[i]), fn::DrawablePart(things[i])};
            break;
        }
    }
}
// Hair is of the clothes, and each player's graphics decide how it is drawn. from: where each entry that is left was.
void LeaveOutHair(coop::GearEvent& list, uint32_t* from) {
    uint8_t number[coop::kGearMax]{};
    uint32_t kept = 0;
    for (uint32_t i = 0; i < list.count; ++i) {
        coop::GearEntry e = list.entries[i];
        const uint32_t mesh = loads::MeshOf(e.object, e.model);
        if (mesh && hair::Of(mesh)) continue;
        if (e.on && !(e.on = number[e.on - 1])) continue;
        from[kept] = i;
        list.entries[kept++] = e;
        number[i] = uint8_t(kept);
    }
    memset(list.entries + kept, 0, (coop::kGearMax - kept) * sizeof *list.entries);
    list.count = kept;
}
// Another actor in somebody's arms is the scene's own business.
bool OnActor(uintptr_t child) { return !visual::Owns(child) && !(FlagsOf(child) & (kRemoving | kCinematicActor)); }
}  // namespace

bool Own(coop::GearEvent& out) {
    uintptr_t things[coop::kGearMax];
    return List(LaraInstance(), out, things, [](uintptr_t child) { return !visual::Owns(child); });
}

void Share(coop::World& world, const coop::Peers& peers, coop::GearEvent& out, uint32_t now) {
    static uint32_t at;
    static int linked;
    uintptr_t things[coop::kGearMax];
    if (now - at < kPoseEveryMs || !List(LaraInstance(), out, things, [](uintptr_t child) { return !visual::Owns(child); })) return;
    at = now;
    SharePoses(world, peers, 0, out, things, now, peers.connected() > linked);
    linked = peers.connected();
}
void Receive(uint64_t from, const coop::PoseEvent& pose) {
    HeardPose* use = nullptr;
    for (HeardPose& h : g_heardPoses) if (h.from == from && h.id == pose.id) use = &h;
    if (!use) { use = g_heardPoses; for (HeardPose& h : g_heardPoses) if (h.turn < use->turn) use = &h; }
    use->from = from;
    use->id = pose.id;
    use->turn = ++g_poseTurn;
    use->count = pose.count;
    memcpy(use->joints, pose.joints, pose.count * sizeof *pose.joints);
}
void Hang(int slot, uint64_t from, uintptr_t model, const coop::GearEvent& told, int streamId, uint32_t now) {
    Hang(g_parts[slot], g_tries[slot], slot, model, told, streamId, now);
    PosesFrom(g_parts[slot], from, 0);
}

void SendActors(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again) {
    const uintptr_t handler = acted ? forced::Current(*acted) : 0;
    if (!SceneIsRead(handler)) { memset(g_sent, 0, sizeof g_sent); return; }
    uint32_t ids[bystanders::kToldMax];
    uintptr_t people[bystanders::kToldMax];
    const int beside = bystanders::Told(ids, people);
    for (int i = 0, id; i < int(coop::kLookMax) + beside; ++i) {
        const int person = i - int(coop::kLookMax);
        if (person < 0 && i >= ActorCount(handler)) continue;
        const uintptr_t actor = person < 0 ? scene_models::ActorOf(handler, i, &id) : people[person];
        if (person >= 0) id = int(ids[person]);
        coop::GearEvent now;
        uintptr_t things[coop::kGearMax];
        if (id <= 0 || !List(actor, now, things, OnActor)) continue;
        uint32_t from[coop::kGearMax];
        LeaveOutHair(now, from);
        now.unit = uint16_t(acted->unit);
        now.cine = uint16_t(acted->cine);
        now.frame = uint32_t(SceneFrame(handler) > 0 ? SceneFrame(handler) : 0);
        now.actor = uint32_t(id);
        const uint32_t tick = GetTickCount();
        if (again || tick - g_posesAt[i] >= kPoseEveryMs) {
            g_posesAt[i] = tick;
            uintptr_t kept[coop::kGearMax];
            for (uint32_t k = 0; k < now.count; ++k) kept[k] = things[from[k]];
            SharePoses(world, peers, uint32_t(id), now, kept, tick, again);
        }
        if (coop::SameList(now, g_sent[i]) && (!again || !now.count)) continue;
        g_sent[i] = now;
        coop::EventMessage m{};
        m.type = coop::EventType::gear;
        m.gear = now;
        world.SendToAll(peers, m);
    }
}
void Receive(const coop::GearEvent& gear) {
    if (!gear.unit) return;
    Body* use = gear.actor ? nullptr : g_bodies;
    for (Body& b : g_bodies) if (gear.actor && b.actor == gear.actor) use = &b;
    for (Body& b : g_bodies) if (!use && &b != g_bodies && !b.actor) use = &b;
    if (!use) return;
    use->actor = gear.actor;
    use->forgotten = false;
    use->heard.Add(gear, GetTickCount());
}
void ForgetFriends() { for (Body& b : g_bodies) { b.heard.Clear(); b.forgotten = true; } }

namespace {
void Return(Body& b) {
    b.loan.Reset();
    b.lends = {};
    HideOnly(b.hidden, nullptr, 0);
    bool left = false;
    for (Part& part : b.parts) { if (part.handle && !visual::Resolve(part.handle)) part = {}; PutAway(part); left |= part.handle != 0; }
    if (!left && b.forgotten) b.actor = 0;
}
template<class Wanted> void AsTheirs(Body& b, uintptr_t body, const coop::GearEvent& told, Wanted wanted, uint32_t now) {
    coop::GearEvent theirs = told, own;
    uintptr_t things[coop::kGearMax]{};
    if (!List(body, own, things, wanted)) return;
    uint32_t from[coop::kGearMax];
    LeaveOutHair(theirs, from);
    LeaveOutHair(own, from);
    const coop::GearPlan plan = coop::PlanGear(theirs, own);
    for (uint32_t i = 0; i < plan.lend.count; ++i) if (const uint32_t object = plan.lend.entries[i].object; KnownObject(object) && costumes::HasRoom(now)) g_loads.Ask(object, now);
    if (b.loan.Step(plan, now)) {
        uint32_t hide = 0;
        for (uint32_t i = 0; i < own.count; ++i) hide |= (plan.hide >> i & 1) << from[i];
        HideOnly(b.hidden, things, hide);
        b.lends = plan.lend;
    }
    Hang(b.parts, b.tries, kLent, body, b.lends, Get<uint16_t>(fn::StreamPart(LaraInstance()) + 0x12), now);
}
}  // namespace
void AsTheirs(uintptr_t shown, coop::SceneKey key, uint64_t from, bool between) {
    const uint32_t now = GetTickCount();
    const uintptr_t lara = LaraInstance();
    const int frame = shown && lara ? SceneFrame(shown) : 0;
    for (Body& b : g_bodies) {
        const bool hers = &b == g_bodies;
        if (!hers && !b.actor) continue;
        const uintptr_t body = frame <= 0 ? 0 : !hers ? bystanders::InPlaceOf(b.actor) ? bystanders::InPlaceOf(b.actor) : scene_models::WithId(shown, b.actor) : fn::SceneMovesLara(shown) ? lara : 0;
        const coop::GearEvent* told = body ? b.heard.Soonest(key, frame, now) : nullptr;
        if (told && hers) AsTheirs(b, body, *told, [](uintptr_t child) { return !visual::Owns(child); }, now);
        else if (told) AsTheirs(b, body, *told, OnActor, now);
        else if (hers && between && lara) Hang(b.parts, b.tries, kLent, lara, b.lends, Get<uint16_t>(fn::StreamPart(lara) + 0x12), now);
        else Return(b);
        PosesFrom(b.parts, from, b.actor);
    }
}

uint64_t HiddenBy(int slot) {
    g_simulated[slot] = hair::Simulated() && hair::Has(slot, g_hairMesh[slot]);
    return g_simulated[slot] ? kPlainHair : kStrandsScalp;
}

void Clear(int slot) {
    g_hairMesh[slot] = 0;
    for (Part& part : g_parts[slot]) PutAway(part);
}

void Tick(uint32_t now) { g_loads.Follow(now); hair::Tick(now); }

#ifdef TRCOOP_AUTOTEST
bool DrawnOn(uintptr_t holder, coop::GearEvent& out, float* bent) {
    uintptr_t things[coop::kGearMax];
    if (!List(holder, out, things, [](uintptr_t child) { return !Undrawn(child) && !(FlagsOf(child) & kRemoving) && !level_things::StandsFor(child); })) return false;
    for (uint32_t i = 0; bent && i < out.count; ++i) {
        static float matrices[coop::kJointMax][16];
        const Part* part = PartOf(HandleOf(things[i]));
        const uint32_t mesh = RenderMesh(DrawableEntry(things[i]));
        animation::Rig rig;
        const bool jointed = !(mesh && hair::Of(mesh)) && Rig(things[i], rig) && rig.count >= 2 && rig.count <= coop::kJointMax;
        bent[i] = !jointed ? 0 : part ? part->bent : ReadBytes(nullptr, rig.matrices, matrices, rig.count * 64u) ? Bent(matrices[0], rig.count) : 0;
    }
    return true;
}
void SayAgain() { for (OwnPose& o : g_ownPoses) o.pose.Again(); }
int Lent() {
    int lent = 0;
    for (const Body& b : g_bodies) {
        for (const Hidden& h : b.hidden) lent += h.handle != 0;
        for (const Part& part : b.parts) lent += part.handle && !part.removing && visual::Resolve(part.handle);
    }
    if (const uintptr_t lara = LaraInstance()) EachChild(lara, [&](uintptr_t child, uintptr_t) { lent += fn::DrawablePart(child) && g_undrawn.On(fn::DrawablePart(child)) && !Undrawn(child); });
    return lent;
}
namespace {
bool Fresh(const Part& part) { return part.handle && GetTickCount() - part.drawnAt < 300; }
}
int Drawn(int slot) {
    int count = 0;
    for (const Part& part : g_parts[slot]) count += Fresh(part);
    return count;
}
float Off(int slot) {
    const uintptr_t lara = LaraInstance();
    animation::Rig own;
    if (!lara || !Rig(lara, own)) return NAN;
    float worst = NAN;
    EachChild(lara, [&](uintptr_t child, uintptr_t link) {
        coop::GearEntry entry;
        if (!Seen(child, link, entry) || (Get<uint8_t>(DrawableEntry(child) + 0xee) & (kInView | kRendered)) != (kInView | kRendered)) return;
        for (const Part& part : g_parts[slot]) {
            float apart[animation::kMaxBones];
            if (!SameThing(part.entry, entry) || !Fresh(part) || !part.bones || Apart(child, own, apart) != part.bones) continue;
            for (int i = 0; i < part.bones; ++i) worst = fmaxf(worst, fabsf(apart[i] - part.apart[i]));
        }
    });
    return worst;
}
#endif

}  // namespace attachments

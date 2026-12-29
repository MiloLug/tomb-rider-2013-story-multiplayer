#include "features/models.h"
#include "core/model_state.h"
#include "core/animation_capture.h"
#include "engine/engine.h"
#include "engine/game.h"
#include "features/attachments.h"
#include "features/costumes.h"
#include "features/scene_looks.h"
#include "features/visual.h"
#include "platform/log.h"
#include <windows.h>
#include <atomic>
#include <stddef.h>
#include <string.h>

namespace models {
namespace {
SRWLOCK g_lock = SRWLOCK_INIT;
struct Mailbox {
    coop::Snapshot remote[coop::kMaxPeers];
    animation::Frame poses[coop::kMaxPeers];
    uint64_t peers[coop::kMaxPeers]{};
    coop::CostumeEvent costumes[coop::kMaxPeers]{};
    coop::GearEvent gears[coop::kMaxPeers]{};
    uint32_t at = 0, localFlags = 0;
    bool enabled = true, preview = false;  // preview: Dev and Autotest builds only
} g_mail;
volatile LONG g_visible;
volatile LONG g_animated;
enum Counter { kDrawn, kSpawned, kRemoved, kLetThrough };
#ifdef TRCOOP_AUTOTEST
volatile LONG g_boneFaults, g_counts[4], g_solid;
void Count(Counter what) { InterlockedIncrement(&g_counts[what]); }
#else
void Count(Counter) {}
#endif
#ifdef TRCOOP_DEV
std::atomic<bool> g_preview{false};
#endif
std::atomic<const char*> g_status{"waiting"};
std::atomic<bool> g_faulted{false};
bool g_registered;
animation::Assembler g_incoming[coop::kMaxPeers]; // Steam callback thread only
uint64_t g_incomingPeers[coop::kMaxPeers]{};
animation::Frame g_localPose;
uint32_t g_localPoseAt;
bool g_haveLocalPose;

using namespace engine;
using visual::kFamily, visual::Owns, visual::Resolve, visual::SetSolid;

void __cdecl Noop(void*, void*) {}
uint32_t __cdecl Query(void*, uint32_t) { return 0; }
void __cdecl Message(void*, uint32_t, uint32_t) {}

struct Slot {
    uint64_t handle = 0, peer = 0;
    uint32_t sourceInstance = 0;
    uintptr_t object = 0;
    bool removing = false;
    bool drawHook = false;
    uint32_t renderMesh = 0, costume = 0;  // costume: the object the mesh is from
    Pose pose;
    Solid solid;
} g_slots[coop::kMaxPeers];
Retry g_retry[coop::kMaxPeers];

struct VisualSource {
    animation::Rig rig;
    uint32_t drawable = 0, renderModel = 0, mesh = 0;
};
bool ReadVisualSource(uint32_t instance, VisualSource& out) {
    VisualSource source;
    const uint32_t base = uint32_t(Base());
    if (!animation::ReadRig(ReadBytes, nullptr, base, instance, source.rig)) return false;
    source.drawable = base + at::kDrawables + source.rig.index * at::kDrawableSize;
    if (Get<uint32_t>(source.drawable + 0x104) != source.rig.salt ||
        Get<uint32_t>(source.drawable + 0x18) != instance) return false;
    source.renderModel = Get<uint32_t>(source.drawable + 0x48);
    if (!source.renderModel) {
        if (Get<uint32_t>(source.drawable + 0x1c) <= source.rig.modelIndex) return false;
        const uint32_t array = Get<uint32_t>(source.drawable + 0x24);
        if (!array) return false;
        source.renderModel = Get<uint32_t>(array + source.rig.modelIndex*4);
    }
    if (!source.renderModel || Get<uint32_t>(source.renderModel) != base + table::kMeshInstance) return false;
    source.mesh = Get<uint32_t>(source.renderModel + 0x1c);
    if (!source.mesh || Get<uint32_t>(source.mesh) != base + table::kRenderMesh) return false;
    const uint32_t header = Get<uint32_t>(source.mesh + 0x18);
    if (!header || Get<uint16_t>(header + 0x8c) != source.rig.count) return false;
    out = source;
    return true;
}

bool WearMesh(const VisualSource& target, const costumes::Worn& worn, Slot& slot) {
    auto* drawable = reinterpret_cast<uint8_t*>(uintptr_t(target.drawable));
    const uint32_t header = Get<uint32_t>(worn.mesh + 0x18);
    if (!header || Get<uint16_t>(header + 0x8c) != target.rig.count) return false;
    const uintptr_t device = Get<uint32_t>(Base() + at::kRenderDevice);
    if (!device || Get<uint32_t>(Get<uint32_t>(device) + 0x150) != Base() + fn::NewMeshInstance.rva) return false;
    // The mesh of Lara's own object is a placeholder; a costume is the mesh of another object, selected through
    // drawable+0x48. Create a NEW instance of it: its materials, GPU state and matrix buffers are not to be shared.
    const uintptr_t replacement = fn::NewMeshInstance(device, worn.mesh);
    if (!replacement) return false;
    auto* array = reinterpret_cast<uintptr_t*>(uintptr_t(Get<uint32_t>(target.drawable + 0x24)));
    const uintptr_t original = array[target.rig.modelIndex];
    array[target.rig.modelIndex] = replacement;
    *reinterpret_cast<uintptr_t*>(drawable + 0x48) = replacement;
    // The destructor retires every array entry; +0x48 is only a selection
    // alias, not a second owner. Retire the replaced placeholder the same way.
    if (original) (*reinterpret_cast<void (__thiscall***)(uintptr_t)>(original))[0](original);
    slot.renderMesh = worn.mesh;
    slot.costume = worn.object;
    // Which passes draw skin and hair is worked out per instance, at birth, so for the placeholder only.
    fn::ChoosePasses(target.drawable);
    drawable[0xed] = 1; // reset per-render-model cached masks on the next Draw
    Log("models: slot of peer %llu wears object %u, mesh %08x, %u bones", static_cast<unsigned long long>(slot.peer), worn.object, worn.mesh,
        target.rig.count);
    return true;
}

// Dirt and blood on the skin, and the hidden parts.
void ShowLook(const VisualSource& target, const coop::CostumeEvent& look, int slot) {
    alignas(16) float constants[animation::kMaxBones][4]{};
    static_assert(coop::kSkinBones == animation::kMaxBones);
    for (int i = 0; i < target.rig.count; ++i) for (int k = 0; k < 2; ++k) constants[i][k] = float(look.skin[i][k]) / 255.f;
    fn::SetBoneValues(target.drawable, constants, 15, target.rig.count);
    const uintptr_t mesh = Base() + at::kMeshes + target.rig.index * at::kMeshSize;
    const uint64_t hidden = look.hidden | attachments::HiddenBy(slot);
    memcpy(reinterpret_cast<void*>(mesh + 0x20), &hidden, sizeof hidden);
    *reinterpret_cast<uint32_t*>(mesh + 0x28) = 0;
}

bool g_filtersRemovals;
void __thiscall OnInstanceRemoved(uintptr_t context, uintptr_t instance) {
    // Components are already destroyed here. The salted identity survives until the
    // engine returns from this notification; do not call Owns or ask for a part.
    const uint64_t handle = instance ? HandleOf(instance) : 0;
    for (const auto& slot : g_slots) if (handle && slot.handle == handle) {
        Log("models: skipped Player removal notification for visual handle %llu",
            static_cast<unsigned long long>(handle));
        return;
    }
    fn::PlayerRemoved(context, instance);
}
bool InstallRemovalFilter() {
    if (!g_filtersRemovals) g_filtersRemovals = SwapSlot(slot::kPlayerRemoved, fn::PlayerRemoved.rva, reinterpret_cast<void*>(&OnInstanceRemoved));
    return g_filtersRemovals;
}

visual::DrawTable g_drawTable;
SRWLOCK g_renderLock = SRWLOCK_INIT;
struct RenderPose {
    uint64_t handle = 0;
    animation::Frame frame;
    float origin[3]{};
    alignas(16) float shown[animation::kMaxBones][16]{};
    animation::Smoother smoother;
    int parents[animation::kMaxBones]{};
    uint32_t parentsOf = 0;  // the model
    uint32_t at = 0, appliedAt = 0;
    bool initialized = false, due = false;  // due: not stepped since the last update
} g_render[coop::kMaxPeers];

void ReadParents(RenderPose& pose, uint32_t model) {
    if (pose.parentsOf == model) return;
    pose.parentsOf = model;
    const uint32_t segments = Get<uint32_t>(model + 0x6c), first = segments ? Get<uint32_t>(segments + 4) : 0;
    for (int i = 0; i < animation::kMaxBones; ++i) pose.parents[i] = first && i < pose.frame.count ? Get<int>(first + uint32_t(i)*0x40 + 0x38) : -1;
}

#ifdef TRCOOP_AUTOTEST
void CheckBones(const RenderPose& pose, const float* wanted) {
    static animation::Fault worst;
    animation::Fault now = worst;
    const int faults = animation::BoneFaults(pose.shown[0], wanted, pose.parents, pose.frame.count, &now);
    if (faults && (now.stretch > worst.stretch * 1.2f || now.off > worst.off * 1.2f)) {
        worst = now;
        Log("models: %d deformed bones on a friend model, bone %d of parent %d stretched %.0f%%, %.1f units off", faults, now.bone,
            pose.parents[now.bone], double(now.stretch * 100), double(now.off));
    }
    InterlockedExchangeAdd(&g_boneFaults, faults);
}
#endif

}  // namespace
bool ApplyBones(void* drawable) {
    const uint32_t now = GetTickCount();
    const uintptr_t instance = Get<uint32_t>(reinterpret_cast<uintptr_t>(drawable) + 0x18);
    if (!instance) return false;
    const uint64_t handle = HandleOf(instance);
    AcquireSRWLockExclusive(&g_renderLock);
    bool applied = false;
    for (auto& pose : g_render) if (pose.handle && pose.handle == handle && now - pose.at <= animation::kFreshMs) {
        animation::Rig rig;
        if (!animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(instance), rig) ||
            rig.objectId != pose.frame.object || rig.modelIndex != pose.frame.model || rig.count != pose.frame.count) break;
        const float dt = fminf(float(now - pose.appliedAt) / 1000.f, .1f);
        const bool resumed = !pose.initialized || now - pose.appliedAt > animation::kFreshMs;
        const float blend = resumed ? 1.f : 1.f - expf(-20.f * dt);
        if (!pose.initialized) Log("models: first animated draw, handle %llu, %u bones", static_cast<unsigned long long>(handle), rig.count);
        const float zero[3]{};
        auto* current = reinterpret_cast<float*>(uintptr_t(rig.matrices));
        const uint32_t previous = Get<uint32_t>(rig.transform + 0x38);
        ReadParents(pose, rig.model);
        static float wanted[animation::kMaxBones][16];  // under the render lock
        for (int bone = 0; bone < rig.count; ++bone) animation::Unpack(pose.frame.bones[bone], zero, wanted[bone]);
        // Once per update: what hangs on her is drawn by itself and has to find her where she was drawn.
        if (pose.due) { pose.smoother.Step(wanted[0], pose.parents, rig.count, blend, pose.shown[0]); pose.appliedAt = now; pose.due = false; }
        for (int bone = 0; bone < rig.count; ++bone) {
            float world[16];
            memcpy(world, pose.shown[bone], sizeof world);
            for (int j = 0; j < 3; ++j) world[12+j] += pose.origin[j];
            memcpy(current + bone*16, world, sizeof world);
            // Avoid motion-blur trails from the puppet's locally generated rest pose.
            if (previous && previous != rig.matrices && previous <= UINT32_MAX - rig.count*64)
                memcpy(reinterpret_cast<void*>(uintptr_t(previous + bone*64)), world, sizeof world);
        }
#ifdef TRCOOP_AUTOTEST
        CheckBones(pose, wanted[0]);
#endif
        pose.initialized = true;
        applied = true;
        break;
    }
    ReleaseSRWLockExclusive(&g_renderLock);
    return applied;
}
namespace {
bool __thiscall BeforeDraw(void* drawable, void* matrix, void* info) { return ApplyBones(drawable) && visual::EngineBefore(drawable, matrix, info); }
void __thiscall Draw(void* drawable, void* matrix, void* info) {
    if (!ApplyBones(drawable)) return;
    Count(kDrawn);
    visual::EngineDraw(drawable, matrix, info);
}

// Arrows and other missiles are bodies: the engine asks by collision category whether one may touch a thing.
constexpr uint32_t kMissile = 10, kThing = 1;
using MeetFn = bool (__cdecl*)(void*, uint8_t*, uint8_t*);
bool OfFriend(const uint8_t* shape) {
    const uintptr_t* owner = shape ? *reinterpret_cast<const uintptr_t* const*>(shape + 0x48) : nullptr;
    return owner && *owner && Owns(*owner);
}
bool __cdecl MissileMeets(void* mesh, uint8_t* a, uint8_t* b) {
    if (!fn::MissileMeets(mesh, a, b)) return false;
    if (!OfFriend(a) && !OfFriend(b)) return true;
    Count(kLetThrough);
    return false;
}
// The engine writes this table once, when the game starts.
bool LetMissilesThrough() {
    const uintptr_t base = Base(), physics = Get<uint32_t>(base + at::kPhysics), table = physics + 0x2c;
    const uintptr_t cells[] = {table + (kMissile * 32 + kThing) * 8, table + (kThing * 32 + kMissile) * 8};
    for (const uintptr_t cell : cells) if (Get<uint32_t>(cell) != base + fn::MissileMeets.rva) return false;
    for (const uintptr_t cell : cells) *reinterpret_cast<MeetFn*>(cell) = &MissileMeets;
    return true;
}
bool g_mayBeSolid;

void Remove(Slot& slot) {
    attachments::Clear(int(&slot - g_slots));  // also when the engine took the model itself
    if (const uintptr_t instance = Resolve(slot.handle)) {
        if (!Owns(instance)) { Count(kRemoved); slot = {}; return; }
        if (!slot.removing) {
            visual::Retire(instance);
            slot.removing = true;
            Log("models: remove peer %llu", static_cast<unsigned long long>(slot.peer));
        }
    } else {
        if (slot.handle) Count(kRemoved);
        slot = {};
    }
}

bool FamilyAvailable() {
    // Adding a family replaces one with the same number, so first prove that ours is absent.
    const uintptr_t manager = Get<uint32_t>(Base() + at::kObjects);
    const uint32_t buckets = Get<uint32_t>(manager + 12), table = Get<uint32_t>(manager);
    if (!manager || !table || !buckets || buckets > 65536) return false;
    uint32_t node = Get<uint32_t>(table + (uint32_t(kFamily) % buckets) * 4);
    for (int n = 0; node && n < 4096; ++n) {
        uint32_t next, key;
        if (!Read(node, next) || !Read(node + 4, key) || key == uint32_t(kFamily)) return false;
        node = next;
    }
    return node == 0;
}

void SamplePose(uint32_t now, bool captured, const coop::Snapshot& local) {
    static uint32_t sampledAt = now - animation::kEveryMs;
    if (now - sampledAt < animation::kEveryMs) return;
    sampledAt = now;
    animation::Frame frame;
    const char* reason = "no player state";
    const bool ok = captured && animation::Capture(ReadBytes, nullptr, uint32_t(Base()), local, frame, &reason);
    static const char* lastReason = "";
    if (strcmp(lastReason, reason)) { Log("animation capture: %s (%u bones)", reason, frame.count); lastReason = reason; }
    AcquireSRWLockExclusive(&g_lock);
    g_localPose = frame; g_localPoseAt = now; g_haveLocalPose = ok;
    ReleaseSRWLockExclusive(&g_lock);
}

void StopDrawing(int i) {
    AcquireSRWLockExclusive(&g_renderLock); g_render[i].handle = 0; ReleaseSRWLockExclusive(&g_renderLock);
}

// What one update knows and counts for all friends.
struct Round {
    uint32_t now = 0;
    float dt = 0;
    bool captured = false, active = false;
    coop::Snapshot local;
    uintptr_t object = 0;  // Lara's own; 0 while no model may be shown
    int streamId = 0;
    int visible = 0, animated = 0, solid = 0;
};

// *actor stays 0 when there is none yet. False: the models are switched off for good.
bool Create(int i, uint64_t peer, const Round& round, uintptr_t* actor) {
    auto& slot = g_slots[i];
    if (!g_retry[i].Due(round.now)) return true;
    Log("models: spawning slot %d object %u stream %d", i, Get<uint32_t>(round.object + 12), round.streamId);
    const uintptr_t made = visual::Spawn(round.object, -1, {slot.pose.position[0], slot.pose.position[1], slot.pose.position[2], 0},
                                         {0, 0, slot.pose.yaw, 0}, round.streamId);
    if (!made) { g_retry[i].Failed(round.now); Log("models: spawn returned null"); return true; }
    slot.handle = visual::Handle(made);
    slot.peer = peer; slot.sourceInstance = round.local.instance;
    slot.object = round.object;
    if (!Owns(made) || (FlagsOf(made) & 0x400)) {
        g_status = "unexpected actor family";
        Log("models: unexpected actor family; disabling");
        g_faulted = true;
        InterlockedExchange(&g_visible, 0);
        return false;
    }
    // Object initialization can reset flags after the family init callback.
    visual::SetUp(made);
    SetSolid(made, false);
    slot.solid.Reset();
    slot.drawHook = g_drawTable.Install(made, &BeforeDraw, &Draw);
    if (!slot.drawHook) Log("models: drawable hook unavailable; static model only");
    AcquireSRWLockExclusive(&g_renderLock); g_render[i].initialized = false; ReleaseSRWLockExclusive(&g_renderLock);
    if (!slot.handle || Resolve(slot.handle) != made) {
        g_status = "invalid model handle"; g_faulted = true;
        visual::Retire(made);
        Log("models: invalid handle; disabling");
        InterlockedExchange(&g_visible, 0);
        return false;
    }
    Count(kSpawned);
    Log("models: created slot %d handle %llu", i, static_cast<unsigned long long>(slot.handle));
    *actor = made;
    return true;
}

bool Animate(int i, uintptr_t actor, const animation::Frame& frame, uint32_t now) {
    const auto& slot = g_slots[i];
    animation::Rig rig;
    if (!slot.drawHook || !animation::Valid(frame) || !animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(actor), rig) ||
        rig.objectId != frame.object || rig.modelIndex != frame.model || rig.count != frame.count) return false;
    AcquireSRWLockExclusive(&g_renderLock);
    auto& target = g_render[i];
    if (target.frame.state.instance != frame.state.instance || target.frame.object != frame.object ||
        target.frame.model != frame.model || target.frame.count != frame.count) target.initialized = false;
    target.handle = slot.handle; target.frame = frame; target.at = now; target.due = true;
    memcpy(target.origin, slot.pose.position, sizeof target.origin);
    ReleaseSRWLockExclusive(&g_renderLock);
    return true;
}

// False: the models are switched off for good.
bool UpdateFriend(int i, const Mailbox& desired, Round& round) {
    const uint32_t now = round.now;
    const coop::Snapshot& local = round.local;
    auto& slot = g_slots[i];
    coop::Snapshot remote = desired.remote[i];
    uint64_t peer = desired.peers[i];
    coop::CostumeEvent costume = desired.costumes[i];
    coop::GearEvent gear = desired.gears[i];
    animation::Frame frame = desired.poses[i];
    // Only the snapshot has all flags; the state in a pose lacks those the mod adds.
    const bool passable = !g_mayBeSolid || (desired.localFlags & coop::Busy) || (remote.flags & (coop::Busy | coop::InScene | coop::Dead));
    if (animation::Valid(frame) && animation::SameActor(frame.state, remote)) remote = frame.state;
    if (desired.preview && i == 0 && !peer && round.active) {
        remote = local; remote.position[0] += 200.f; peer = ~uint64_t(0);
        LocalPose(now, frame);
        costumes::Own(costume);
        attachments::Own(gear);
    }
    uintptr_t actor = Resolve(slot.handle);
    if (slot.handle && !actor) { Count(kRemoved); slot = {}; }
    if (actor && (FlagsOf(actor) & 1)) slot.removing = true;
    costumes::Worn worn{};
    // Also while no model is shown, so that a costume is there when a scene ends.
    const bool dressed = round.captured && peer && coop::Valid(remote) && coop::SameArea(local, remote) && costumes::For(i, peer, costume, now, worn);
    if (slot.costume) costumes::Keep(slot.costume, now);
    const bool wanted = round.active && dressed && round.object && round.streamId > 0 && slot.pose.Update(local, &remote, round.dt);
    if (!wanted || slot.removing || (slot.handle &&
        (slot.peer != peer || slot.object != round.object ||
         slot.sourceInstance != local.instance || (slot.renderMesh && slot.renderMesh != worn.mesh)))) {
        StopDrawing(i);
        Remove(slot);
        return true;
    }
    if (!slot.handle && !Create(i, peer, round, &actor)) return false;
    if (!actor || !Owns(actor)) return true;
    VisualSource target;
    if (!ReadVisualSource(uint32_t(actor), target) || (!slot.renderMesh && !WearMesh(target, worn, slot))) {
        StopDrawing(i);
        g_retry[i].Failed(now);
        Log("models: visual configuration unavailable; removing slot %d, next try in %u ms", i, unsigned(g_retry[i].wait));
        Remove(slot);
        return true;
    }
    ShowLook(target, costume, i);
    g_retry[i].Worked();
    KeepFromSave(actor);
    fn::LeaveTriggers(actor);
    const bool blocks = slot.solid.Update(local.position, remote.position, slot.pose.position, passable);
    SetSolid(actor, blocks);
    round.solid += blocks;
    Vector pos{slot.pose.position[0], slot.pose.position[1], slot.pose.position[2], 0};
    Vector rot{0, 0, slot.pose.yaw, 0};
    Place(actor, pos);
    fn::TurnTo(actor, &rot);
    if (Animate(i, actor, frame, now)) ++round.animated;
    else StopDrawing(i);
    attachments::Hang(i, peer, actor, gear, round.streamId, now);
    ++round.visible;
    return true;
}

void __thiscall Update(Callback*) {
    const uint32_t now = GetTickCount();
    static uint32_t last = now;
    Round round;
    round.now = now; round.dt = float(now - last) / 1000.f; last = now;
    Mailbox desired;
    AcquireSRWLockShared(&g_lock); desired = g_mail; ReleaseSRWLockShared(&g_lock);
    const bool captured = round.captured = game::ReadSnapshot(reinterpret_cast<const uint8_t*>(Base()), &round.local);
    SamplePose(now, captured, round.local);
    static bool first = true;
    if (first) { Log("models: first engine update, thread %lu", GetCurrentThreadId()); first = false; }
    round.active = desired.enabled && !g_faulted && now - desired.at <= coop::kSnapshotFreshMs &&
                   captured && !(round.local.flags & coop::Dead);
    if (round.active) {
        const uintptr_t manager = Get<uint32_t>(Base() + at::kPlayers), player = Get<uint32_t>(Get<uint32_t>(manager + 8));
        if (const uintptr_t instance = Get<uint32_t>(player + 0x230c)) {
            round.object = Get<uint32_t>(instance + 0x40);
            round.streamId = Get<uint16_t>(fn::StreamPart(instance) + 0x12);
        }
    }
    for (int i = 0; i < coop::kMaxPeers; ++i) if (!UpdateFriend(i, desired, round)) return;
    // After the friends have asked for theirs, or a pause would unload all.
    if (captured) costumes::Tick(now);
    if (captured) attachments::Tick(now);
#ifdef TRCOOP_AUTOTEST
    InterlockedExchange(&g_solid, round.solid);
#endif
    if (InterlockedExchange(&g_visible, round.visible) != round.visible) Log("models: %d active instances", round.visible);
    if (InterlockedExchange(&g_animated, round.animated) != round.animated) Log("models: %d receiving animation", round.animated);
}
void* const g_vtable[] = {reinterpret_cast<void*>(&Update)};
Callback g_callback{g_vtable};

} // namespace

bool Matches(const uint8_t* base) {
    // Exact entry/critical signatures checked on Steam build 9573671.
    const Signature signatures[] = {
        {fn::CreateInstance.rva, "\x53\x8b\xdc\x83\xec\x08\x83\xe4\xf0", 9},
        {fn::LetCollide.rva, "\x83\xa1\x98\x00\x00\x00\xf7", 7},
        {fn::StopColliding.rva, "\x83\x89\x98\x00\x00\x00\x08", 7},
        {fn::MissileMeets.rva, "\x55\x8b\xec\x8b\x45\x0c", 6},
        {fn::AddFamily.rva, "\x55\x8b\xec\x8b\x0d", 5},
        {fn::AddUpdateCallback.rva, "\x55\x8b\xec\x51\x89\x4d\xfc", 7},
        {code::kSkipsUnsaved, "\x8b\x40\x38\xc1\xe8\x0a\xa8\x01", 8},
        {code::kReadsPartList, "\x8b\x73\x2c\xb9\x32\x00\x00\x00", 8},
        {fn::RetireInstance.rva, "\x55\x8b\xec\x0f\xb7\x51\x5e", 7},
        {fn::MoveTo.rva, "\x55\x8b\xec\x6a\x00\xff\x75\x08", 8},
        {fn::TurnTo.rva, "\x53\x8b\xdc\x83\xec\x08", 6},
        {fn::PrepareDraw.rva, "\x55\x8b\xec\x81\xec\x30\x01\x00\x00", 9},
        {fn::DrawModel.rva, "\x53\x8b\xdc\x83\xec\x08", 6},
        {fn::TransformPart.rva, "\x8b\x51\x50\x8b\x49\x54", 6},
        {fn::LeaveTriggers.rva, "\x55\x8b\xec\x8b\x0d", 5},
        {fn::PlayerRemoved.rva, "\x55\x8b\xec\x56\x8b\x75\x08", 7},
        {fn::NewMeshInstance.rva, "\x55\x8b\xec\x80\x3d", 5},
        {fn::ChoosePasses.rva, "\x55\x8b\xec\x83\xec\x2c\x53\x56", 8},
        {fn::SetBoneValues.rva, "\x53\x8b\xdc\x83\xec\x08", 6},
        {code::kReadMesh, "\x8b\x41\x1c\xc3", 4},
        {code::kReadBoneCount, "\x8b\x41\x18\x85\xc0", 5},
    };
    if (!costumes::Matches(base) || !attachments::Matches(base) || !SameBytes(base, signatures)) return false;
    const auto* table = reinterpret_cast<const uintptr_t*>(base + table::kDrawable);
    if (table[10] != reinterpret_cast<uintptr_t>(base + fn::PrepareDraw.rva) ||
        table[13] != reinterpret_cast<uintptr_t>(base + fn::DrawModel.rva) ||
        *reinterpret_cast<const uintptr_t*>(base + slot::kPlayerRemoved) != reinterpret_cast<uintptr_t>(base + fn::PlayerRemoved.rva)) return false;
    const auto* renderModel = reinterpret_cast<const uintptr_t*>(base + table::kMeshInstance);
    const auto* mesh = reinterpret_cast<const uintptr_t*>(base + table::kRenderMesh);
    if (renderModel[0] != reinterpret_cast<uintptr_t>(base + code::kFreeMeshInstance) ||
        renderModel[6] != reinterpret_cast<uintptr_t>(base + code::kReadMesh) ||
        mesh[10] != reinterpret_cast<uintptr_t>(base + code::kReadBoneCount)) return false;
    return true;
}

// False when nothing may go to the engine yet, or never.
static bool Register(const coop::Snapshot& local, bool enabled) {
    static bool checked;
    if (!checked) {
        checked = true;
        if (!Matches(reinterpret_cast<const uint8_t*>(Base()))) { g_status = "unsupported build"; return false; }
    }
    if (g_registered || !enabled) return true;
    if (strcmp(g_status.load(), "unsupported build") == 0 || g_faulted) return false;
    if (!(local.flags & coop::Playing)) { g_status = "waiting for level"; return false; }
    const uintptr_t shell = Get<uint32_t>(Base() + at::kGameShell);
    if (!shell || !FamilyAvailable()) { g_status = "engine not ready/family busy"; return false; }
    if (!InstallRemovalFilter()) { g_status = "removal hook unavailable"; g_faulted = true; return false; }
    fn::AddFamily(kFamily, visual::Init, Noop, Noop, Noop, Noop, Query, Message, Noop);
    g_mayBeSolid = LetMissilesThrough();
    if (!g_mayBeSolid) Log("models: arrows cannot be let through; friend models stay passable");
    CallEveryUpdate(g_callback);
    g_registered = true;
    g_status = "visual prototype";
    Log("models: registered visual family and game update callback");
    return true;
}

void Publish(const coop::Peers& peers, const coop::World& world, const coop::Snapshot& local, uint32_t now, bool enabled) {
    if (!Register(local, enabled)) return;
    Mailbox next;
    next.at = now; next.enabled = enabled; next.localFlags = local.flags;
#ifdef TRCOOP_DEV
    next.preview = g_preview;
#endif
    for (int i = 0; i < coop::kMaxPeers; ++i) {
        const auto* snapshot = peers.at(i).peerSnapshot(now);
        if (!snapshot || g_incomingPeers[i] != peers.at(i).peer()) {
            g_incoming[i].Reset(); g_incomingPeers[i] = peers.at(i).peer();
        }
        if (snapshot) {
            next.remote[i] = *snapshot; next.peers[i] = peers.at(i).peer(); next.costumes[i] = world.costume(i); next.gears[i] = world.gear(i);
            if (const auto* pose = g_incoming[i].Current(now, *snapshot)) next.poses[i] = *pose;
        }
    }
    AcquireSRWLockExclusive(&g_lock); g_mail = next; ReleaseSRWLockExclusive(&g_lock);
}
int Visible() { return int(InterlockedCompareExchange(&g_visible, 0, 0)); }
int Animated() { return int(InterlockedCompareExchange(&g_animated, 0, 0)); }
#ifdef TRCOOP_DEV
void SetPreview(bool on) { g_preview = on; }
#endif
void ReceivePose(const coop::Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now) {
    for (int i = 0; i < coop::kMaxPeers; ++i) if (peers.at(i).peer() == from) {
        const auto* expected = peers.at(i).peerSnapshot(now);
        if (!expected) return;
        if (g_incomingPeers[i] != from) { g_incoming[i].Reset(); g_incomingPeers[i] = from; }
        g_incoming[i].Receive(data, size, now, *expected);
        return;
    }
}
void ShareLook(coop::World& world, const coop::Peers& peers, const coop::Snapshot& local, uint32_t now) {
    costumes::SetThread();
    if (!g_registered || !(local.flags & coop::Playing)) return;
    static coop::CostumeEvent own{};
    if (costumes::Own(own)) { scene_looks::NameScene(own); world.ShareCostume(peers, own, now); }
    coop::GearEvent gear;
    if (attachments::Own(gear)) { scene_looks::NameScene(gear); world.ShareGear(peers, gear, now); }
    attachments::Share(world, peers, gear, now);
}
bool LocalPose(uint32_t now, animation::Frame& out) {
    AcquireSRWLockShared(&g_lock);
    const bool ok = g_haveLocalPose && now - g_localPoseAt <= animation::kFreshMs;
    if (ok) out = g_localPose; else out = {};
    ReleaseSRWLockShared(&g_lock);
    return ok;
}
#ifdef TRCOOP_AUTOTEST
int SlotOf(uint64_t peer) {
    for (int i = 0; i < coop::kMaxPeers; ++i) if (g_slots[i].handle && g_slots[i].peer == peer) return i;
    return -1;
}
uint64_t Hidden(uint64_t peer) {
    const int slot = SlotOf(peer);
    VisualSource shown;
    if (slot < 0 || !ReadVisualSource(uint32_t(reinterpret_cast<uintptr_t>(Resolve(g_slots[slot].handle))), shown)) return ~uint64_t(0);
    return Get<uint64_t>(shown.drawable + 0xe0);
}
uint32_t Costume(uint64_t peer) {
    // From the mesh that is drawn, not from the slot, which holds what was asked for.
    for (const auto& slot : g_slots) {
        VisualSource shown;
        if (slot.handle && slot.peer == peer && ReadVisualSource(uint32_t(reinterpret_cast<uintptr_t>(Resolve(slot.handle))), shown))
            return costumes::ObjectWith(shown.mesh);
    }
    return 0;
}
uint32_t Drawn() { return uint32_t(g_counts[kDrawn]); }
uint32_t Spawned() { return uint32_t(g_counts[kSpawned]); }
uint32_t Removed() { return uint32_t(g_counts[kRemoved]); }
uint32_t LetThrough() { return uint32_t(g_counts[kLetThrough]); }
int SolidNow() { return int(g_solid); }
uint32_t BoneFaults() { return uint32_t(g_boneFaults); }
#endif
const char* Status() { return g_status.load(); }
} // namespace models

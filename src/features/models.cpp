#include "features/models.h"
#include "core/model_state.h"
#include "core/animation_capture.h"
#include "engine/engine.h"
#include "engine/game.h"
#include "platform/log.h"
#include <windows.h>
#include <atomic>
#include <stddef.h>
#include <string.h>

namespace models {
namespace {
constexpr int kFamily = 0x54524350; // private TRCP family; no Player callbacks
const uint8_t* g_base;
SRWLOCK g_lock = SRWLOCK_INIT;
struct Mailbox {
    coop::Snapshot remote[coop::kMaxPeers];
    animation::Frame poses[coop::kMaxPeers];
    uint64_t peers[coop::kMaxPeers]{};
    uint32_t at = 0;
    bool enabled = true, preview = false;  // preview: Dev and Autotest builds only
} g_mail;
volatile LONG g_visible;
volatile LONG g_animated;
enum Counter { kDrawn, kSpawned, kRemoved };
#ifdef TRCOOP_AUTOTEST
volatile LONG g_boneFaults, g_counts[3];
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

bool ReadBytes(void*, uint32_t address, void* out, size_t size) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(uintptr_t(address)), out, size, &got) && got == size;
}

using namespace engine;
using ThisVoid = void (__thiscall*)(void*);
using GetComponent = void* (__thiscall*)(void*);
using FamilyFn = void (__cdecl*)(void*, void*);
using QueryFn = uint32_t (__cdecl*)(void*, uint32_t);
using MessageFn = void (__cdecl*)(void*, uint32_t, uint32_t);

void* ObjectComponent(void* instance) { return Function<GetComponent>(0x2f50c0)(instance); }
void __cdecl InitVisual(void* instance, void*) {
    // SAVE_WhatShouldSave returns 0 for ObjectComponent flags bit 0x400 (RVA 0x2983fb).
    auto* component = static_cast<uint8_t*>(ObjectComponent(instance));
    if (component) *reinterpret_cast<uint32_t*>(component + 0x38) |= 0x400;
    // The animation graph belongs to Lara's gameplay controller; freeze it for this visual-only family.
    void* animation = Function<GetComponent>(0x2f44a0)(instance);
    if (animation) Function<ThisVoid>(0xd4470)(animation);
    // Physics creation tracks Lara's asset as a trigger participant even with a custom family.
    // TriggerManager then assumes UserData->Player exists (crash RVA 0x3100fd). A visual copy
    // must not enter triggers; use the engine's idempotent removal, not a fake Player pointer.
    Function<void (__cdecl*)(void*)>(0x313d30)(instance);
}
void __cdecl Noop(void*, void*) {}
uint32_t __cdecl Query(void*, uint32_t) { return 0; }
void __cdecl Message(void*, uint32_t, uint32_t) {}

// InstanceBirthParams layout verified at BirthObjectInstance and InstanceBirth_SetComponents.
struct Birth {
    void* parent = nullptr;
    void* object = nullptr;
    void* intro = nullptr;
    void* introData = nullptr;
    void* net = nullptr;
    int16_t effects = 0;
    uint16_t pad = 0;
    const char* section = nullptr;
    Vector* position = nullptr;
    Vector* rotation = nullptr;
    int16_t model = -1;
    uint16_t pad2 = 0;
    int unique = 0;
    uint32_t* components = nullptr;
    int family = kFamily;
    void* stream = nullptr;
    int streamId = 0, birthStream = 0;
    void* saved = nullptr;
    void* savedIntro = nullptr;
    void* script = nullptr;
    uint8_t flags = 2; // noActionGraph, no createScript, no forced introduction
    uint8_t tail[3]{};
};
static_assert(sizeof(Birth) == 0x50 && offsetof(Birth, family) == 0x30 && offsetof(Birth, flags) == 0x4c,
              "x86 InstanceBirthParams ABI");

struct Slot {
    uint64_t handle = 0, peer = 0;
    uint32_t sourceInstance = 0;
    void* object = nullptr;
    bool removing = false;
    bool drawHook = false;
    uint32_t renderMesh = 0;
    Pose pose;
} g_slots[coop::kMaxPeers];
Retry g_retry[coop::kMaxPeers];

struct VisualSource {
    animation::Rig rig;
    uint32_t drawable = 0, renderModel = 0, mesh = 0;
};
bool ReadVisualSource(uint32_t instance, VisualSource& out) {
    VisualSource source;
    const uint32_t base = uint32_t(reinterpret_cast<uintptr_t>(g_base));
    if (!animation::ReadRig(ReadBytes, nullptr, base, instance, source.rig)) return false;
    source.drawable = base + 0xc825d0 + source.rig.index*0x110;
    if (Get<uint32_t>(source.drawable + 0x104) != source.rig.salt ||
        Get<uint32_t>(source.drawable + 0x18) != instance) return false;
    source.renderModel = Get<uint32_t>(source.drawable + 0x48);
    if (!source.renderModel) {
        if (Get<uint32_t>(source.drawable + 0x1c) <= source.rig.modelIndex) return false;
        const uint32_t array = Get<uint32_t>(source.drawable + 0x24);
        if (!array) return false;
        source.renderModel = Get<uint32_t>(array + source.rig.modelIndex*4);
    }
    // PCDX11RenderModelInstance::GetRenderMesh returns +0x1c. Both classes and
    // RenderMesh::GetBoneCount are verified against the loaded executable.
    if (!source.renderModel || Get<uint32_t>(source.renderModel) != base + 0x96f854) return false;
    source.mesh = Get<uint32_t>(source.renderModel + 0x1c);
    if (!source.mesh || Get<uint32_t>(source.mesh) != base + 0x96f804) return false;
    const uint32_t header = Get<uint32_t>(source.mesh + 0x18);
    if (!header || Get<uint16_t>(header + 0x8c) != source.rig.count) return false;
    out = source;
    return true;
}

bool ConfigureVisual(void* actor, uint32_t sourceInstance, Slot& slot) {
    VisualSource source, target;
    if (!ReadVisualSource(sourceInstance, source) ||
        !ReadVisualSource(uint32_t(reinterpret_cast<uintptr_t>(actor)), target) ||
        source.rig.objectId != target.rig.objectId || source.rig.modelIndex != target.rig.modelIndex ||
        source.rig.count != target.rig.count) return false;
    auto* drawable = reinterpret_cast<uint8_t*>(uintptr_t(target.drawable));
    if (slot.renderMesh && slot.renderMesh != source.mesh) return false; // rebuild after an outfit change
    if (!slot.renderMesh) {
        void* device = reinterpret_cast<void*>(uintptr_t(Get<uint32_t>(reinterpret_cast<uintptr_t>(g_base) + 0x130f4d0)));
        if (!device || Get<uint32_t>(Get<uint32_t>(reinterpret_cast<uintptr_t>(device)) + 0x150) !=
                       reinterpret_cast<uintptr_t>(g_base + 0x2200d0)) return false;
        // Lara's default Object mesh is a placeholder. Her visible outfit is selected
        // through drawable+0x48. Create a NEW instance of that mesh, never alias its
        // per-instance materials, GPU state or matrix buffers with the local player.
        void* replacement = Function<void* (__thiscall*)(void*, void*)>(0x2200d0)
            (device, reinterpret_cast<void*>(uintptr_t(source.mesh)));
        if (!replacement) return false;
        auto** array = reinterpret_cast<void**>(uintptr_t(Get<uint32_t>(target.drawable + 0x24)));
        void* original = array[target.rig.modelIndex];
        array[target.rig.modelIndex] = replacement;
        *reinterpret_cast<void**>(drawable + 0x48) = replacement;
        // Destructor 0x2ebc20 retires every array entry; +0x48 is only a selection
        // alias, not a second owner. Retire the replaced placeholder the same way.
        if (original) reinterpret_cast<ThisVoid>((*static_cast<void***>(original))[0])(original);
        slot.renderMesh = source.mesh;
        drawable[0xed] = 1; // reset per-render-model cached masks on the next Draw
        Log("models: cloned visible mesh %08x, %u bones (placeholder %08x)",
            source.mesh, source.rig.count, target.mesh);
    }
    // Copy values into independently allocated storage, never the source pointers.
    alignas(16) float constants[animation::kMaxBones][4]{};
    const uint16_t count = Get<uint16_t>(source.drawable + 0x38);
    const uint32_t values = Get<uint32_t>(source.drawable + 0x3c);
    if (count != source.rig.count || !values || !ReadBytes(nullptr, values, constants, count*16)) return false;
    Function<void (__thiscall*)(void*, void*, uint32_t, uint32_t)>(0x2fd910)(drawable, constants, 15, count);
    // These are the groups actually hidden on the source (includes player-specific
    // outfit/hair exclusions); all other MeshComponent fields remain private.
    uint64_t hidden;
    if (!Read(source.drawable + 0xe0, hidden)) return false;
    auto* mesh = const_cast<uint8_t*>(g_base) + 0xdd6490 + target.rig.index*0x40;
    memcpy(mesh + 0x20, &hidden, sizeof hidden);
    *reinterpret_cast<uint32_t*>(mesh + 0x28) = 0;
    return true;
}

using RemovedFn = void (__thiscall*)(void*, void*);
RemovedFn g_originalRemoved;
void __thiscall OnInstanceRemoved(void* context, void* instance) {
    // Components are already destroyed here. The salted identity survives until the
    // engine returns from this notification (0x2fbf23); do not call Owns/GetComponent.
    const uint64_t handle = instance ? Get<uint64_t>(reinterpret_cast<uintptr_t>(instance) + 0x50) : 0;
    for (const auto& slot : g_slots) if (handle && slot.handle == handle) {
        Log("models: skipped Player removal notification for visual handle %llu",
            static_cast<unsigned long long>(handle));
        return;
    }
    g_originalRemoved(context, instance);
}
bool InstallRemovalFilter() {
    if (g_originalRemoved) return true;
    g_originalRemoved = Function<RemovedFn>(0x33f910);
    if (!SwapSlot(0x97c524, 0x33f910, reinterpret_cast<void*>(&OnInstanceRemoved))) { g_originalRemoved = nullptr; return false; }
    return true;
}

// Only our drawable instances get this vtable; the game's global table stays untouched.
void* g_drawStorage[22]{}; // RTTI locator plus 21 primary virtual methods
void** const g_drawTable = g_drawStorage + 1;
SRWLOCK g_renderLock = SRWLOCK_INIT;
struct RenderPose {
    uint64_t handle = 0;
    uint32_t sourceInstance = 0, sourceSalt = 0, sourceMesh = 0;
    animation::Frame frame;
    float origin[3]{};
    alignas(16) float shown[animation::kMaxBones][16]{};
    animation::Smoother smoother;
    int parents[animation::kMaxBones]{};
    uint32_t parentsOf = 0;  // the model
    uint32_t at = 0, appliedAt = 0;
    bool initialized = false;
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

bool ApplyBones(void* drawable) {
    const uint32_t now = GetTickCount();
    const uintptr_t instance = Get<uint32_t>(reinterpret_cast<uintptr_t>(drawable) + 0x18);
    if (!instance) return false;
    const uint64_t handle = Get<uint64_t>(instance + 0x50);
    AcquireSRWLockExclusive(&g_renderLock);
    bool applied = false;
    for (auto& pose : g_render) if (pose.handle && pose.handle == handle && now - pose.at <= animation::kFreshMs) {
        VisualSource source;
        if (!ReadVisualSource(pose.sourceInstance, source) || source.rig.salt != pose.sourceSalt ||
            source.mesh != pose.sourceMesh) break;
        animation::Rig rig;
        if (!animation::ReadRig(ReadBytes, nullptr, uint32_t(reinterpret_cast<uintptr_t>(g_base)), uint32_t(instance), rig) ||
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
        pose.smoother.Step(wanted[0], pose.parents, rig.count, blend, pose.shown[0]);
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
        pose.initialized = true; pose.appliedAt = now;
        applied = true;
        Count(kDrawn);
        break;
    }
    ReleaseSRWLockExclusive(&g_renderLock);
    return applied;
}
bool __thiscall BeforeDraw(void* drawable, void* matrix, void* info) {
    if (!ApplyBones(drawable)) return false;
    // Use synchronous skeleton preparation for puppets. Otherwise the engine queues
    // a job reading these matrices while a later Draw callback may replace them.
    static_cast<uint8_t*>(drawable)[0xee] &= ~0x20;
    return Function<bool (__thiscall*)(void*, void*, void*)>(0x2ecce0)(drawable, matrix, info);
}
void __thiscall Draw(void* drawable, void* matrix, void* info) {
    if (!ApplyBones(drawable)) return;
    Function<void (__thiscall*)(void*, void*, void*)>(0x2efc40)(drawable, matrix, info);
}
bool InstallDraw(void* instance) {
    void* drawable = Function<GetComponent>(0x2f48d0)(instance);
    if (!drawable) return false;
    void** original = *static_cast<void***>(drawable);
    if (original != reinterpret_cast<void**>(const_cast<uint8_t*>(g_base) + 0x97b1b8)) return false;
    if (!g_drawTable[0]) {
        memcpy(g_drawStorage, original - 1, sizeof g_drawStorage);
        g_drawTable[10] = reinterpret_cast<void*>(&BeforeDraw);
        g_drawTable[13] = reinterpret_cast<void*>(&Draw);
    }
    *static_cast<void***>(drawable) = g_drawTable;
    return true;
}

void* Resolve(uint64_t handle) {
    return handle ? Function<void* (__cdecl*)(uint64_t)>(0xdd930)(handle) : nullptr;
}
bool Owns(void* instance) {
    void* c = ObjectComponent(instance);
    return c && Get<int>(reinterpret_cast<uintptr_t>(c) + 0x34) == kFamily;
}
void Remove(Slot& slot) {
    if (void* instance = Resolve(slot.handle)) {
        if (!Owns(instance)) { Count(kRemoved); slot = {}; return; }
        if (!slot.removing) {
            Function<ThisVoid>(0x2f10d0)(instance); // normal deferred engine cleanup; never free a raw instance
            slot.removing = true;
            Log("models: remove peer %llu", static_cast<unsigned long long>(slot.peer));
        }
    } else {
        if (slot.handle) Count(kRemoved);
        slot = {};
    }
}

bool FamilyAvailable() {
    // RegisterObjectFamily replaces collisions, so first prove our key is absent.
    const uintptr_t manager = Get<uint32_t>(reinterpret_cast<uintptr_t>(g_base) + 0x11e1ed8);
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

struct Callback { void* const* table; };
void __thiscall Update(Callback*) {
    const uint32_t now = GetTickCount();
    static uint32_t last = now;
    const float dt = float(now - last) / 1000.f; last = now;
    Mailbox desired;
    AcquireSRWLockShared(&g_lock); desired = g_mail; ReleaseSRWLockShared(&g_lock);
    coop::Snapshot local;
    const bool captured = game::ReadSnapshot(g_base, &local);
    static uint32_t sampledAt = now - animation::kEveryMs;
    if (now - sampledAt >= animation::kEveryMs) {
        sampledAt = now;
        animation::Frame frame;
        const char* reason = "no player state";
        const bool ok = captured && animation::Capture(ReadBytes, nullptr, uint32_t(reinterpret_cast<uintptr_t>(g_base)), local, frame, &reason);
        static const char* lastReason = "";
        if (strcmp(lastReason, reason)) { Log("animation capture: %s (%u bones)", reason, frame.count); lastReason = reason; }
        AcquireSRWLockExclusive(&g_lock);
        g_localPose = frame; g_localPoseAt = now; g_haveLocalPose = ok;
        ReleaseSRWLockExclusive(&g_lock);
    }
    static bool first = true;
    if (first) { Log("models: first engine update, thread %lu", GetCurrentThreadId()); first = false; }
    const bool active = desired.enabled && !g_faulted && now - desired.at <= coop::kSnapshotFreshMs &&
                        captured && !(local.flags & coop::Dead);
    uint32_t player = 0, instance = 0, object = 0;
    int streamId = 0;
    if (active) {
        const uintptr_t manager = Get<uint32_t>(reinterpret_cast<uintptr_t>(g_base) + 0x20c96d8);
        const uintptr_t array = Get<uint32_t>(manager + 8);
        player = Get<uint32_t>(array); instance = Get<uint32_t>(player + 0x230c);
        object = Get<uint32_t>(instance + 0x40);
        if (instance) {
            void* stream = Function<GetComponent>(0x2f5760)(reinterpret_cast<void*>(instance));
            streamId = Get<uint16_t>(reinterpret_cast<uintptr_t>(stream) + 0x12);
        }
    }
    int visible = 0, animated = 0;
    VisualSource localVisual;
    const bool visualReady = active && instance && ReadVisualSource(instance, localVisual);
    for (int i = 0; i < coop::kMaxPeers; ++i) {
        auto& slot = g_slots[i];
        coop::Snapshot remote = desired.remote[i];
        uint64_t peer = desired.peers[i];
        animation::Frame frame = desired.poses[i];
        if (animation::Valid(frame) && animation::SameActor(frame.state, remote)) remote = frame.state;
        if (desired.preview && i == 0 && !peer && active) {
            remote = local; remote.position[0] += 200.f; peer = ~uint64_t(0);
            LocalPose(now, frame);
        }
        void* actor = Resolve(slot.handle);
        if (slot.handle && !actor) { Count(kRemoved); slot = {}; }
        if (actor && (Get<uint16_t>(reinterpret_cast<uintptr_t>(actor) + 0x5e) & 1)) slot.removing = true;
        const bool wanted = visualReady && object && streamId > 0 && peer &&
                            slot.pose.Update(local, &remote, dt);
        if (!wanted || slot.removing || (slot.handle &&
            (slot.peer != peer || slot.object != reinterpret_cast<void*>(object) ||
             slot.sourceInstance != local.instance || (slot.renderMesh && slot.renderMesh != localVisual.mesh)))) {
            AcquireSRWLockExclusive(&g_renderLock); g_render[i].handle = 0; ReleaseSRWLockExclusive(&g_renderLock);
            Remove(slot); continue;
        }
        if (!slot.handle) {
            if (!g_retry[i].Due(now)) continue;
            // Omit optional modern components. The engine still initializes common model/transform
            // and legacy asset components; the custom family replaces all Player callbacks.
            uint32_t components[50]{};
            Vector pos{slot.pose.position[0], slot.pose.position[1], slot.pose.position[2], 0};
            Vector rot{0, 0, slot.pose.yaw, 0};
            Birth birth;
            birth.object = reinterpret_cast<void*>(object);
            birth.position = &pos; birth.rotation = &rot;
            birth.streamId = streamId; birth.components = components;
            Log("models: spawning slot %d object %u stream %d", i, Get<uint32_t>(object + 12), streamId);
            actor = Function<void* (__cdecl*)(Birth*)>(0x3203c0)(&birth);
            if (!actor) { g_retry[i].Failed(now); Log("models: spawn returned null"); continue; }
            slot.handle = Get<uint64_t>(reinterpret_cast<uintptr_t>(actor) + 0x50);
            slot.peer = peer; slot.sourceInstance = local.instance;
            slot.object = reinterpret_cast<void*>(object);
            if (!Owns(actor) || (Get<uint16_t>(reinterpret_cast<uintptr_t>(actor) + 0x5e) & 0x400)) {
                g_status = "unexpected actor family";
                Log("models: unexpected actor family; disabling");
                g_faulted = true;
                InterlockedExchange(&g_visible, 0);
                return;
            }
            // Object initialization can reset flags after the family init callback.
            InitVisual(actor, nullptr);
            slot.drawHook = InstallDraw(actor);
            if (!slot.drawHook) Log("models: drawable hook unavailable; static model only");
            AcquireSRWLockExclusive(&g_renderLock); g_render[i].initialized = false; ReleaseSRWLockExclusive(&g_renderLock);
            if (!slot.handle || Resolve(slot.handle) != actor) {
                g_status = "invalid model handle"; g_faulted = true;
                Function<ThisVoid>(0x2f10d0)(actor);
                Log("models: invalid handle; disabling");
                InterlockedExchange(&g_visible, 0);
                return;
            }
            Count(kSpawned);
            Log("models: created slot %d handle %llu", i, static_cast<unsigned long long>(slot.handle));
        }
        if (!actor || !Owns(actor)) continue;
        if (!ConfigureVisual(actor, instance, slot)) {
            AcquireSRWLockExclusive(&g_renderLock); g_render[i].handle = 0; ReleaseSRWLockExclusive(&g_renderLock);
            g_retry[i].Failed(now);
            Log("models: visual configuration unavailable; removing slot %d, next try in %u ms", i, unsigned(g_retry[i].wait));
            Remove(slot);
            continue;
        }
        g_retry[i].Worked();
        auto* component = static_cast<uint8_t*>(ObjectComponent(actor));
        *reinterpret_cast<uint32_t*>(component + 0x38) |= 0x400;
        Function<void (__cdecl*)(void*)>(0x313d30)(actor);
        Vector pos{slot.pose.position[0], slot.pose.position[1], slot.pose.position[2], 0};
        Vector rot{0, 0, slot.pose.yaw, 0};
        Function<void (__thiscall*)(void*, Vector*)>(0x2f96c0)(actor, &pos);
        Function<void (__thiscall*)(void*, Vector*)>(0x2fe260)(actor, &rot);
        animation::Rig rig;
        if (slot.drawHook && animation::Valid(frame) && animation::ReadRig(ReadBytes, nullptr, uint32_t(reinterpret_cast<uintptr_t>(g_base)),
                                                       uint32_t(reinterpret_cast<uintptr_t>(actor)), rig) &&
            rig.objectId == frame.object && rig.modelIndex == frame.model && rig.count == frame.count) {
            AcquireSRWLockExclusive(&g_renderLock);
            auto& target = g_render[i];
            if (!target.initialized || target.frame.state.instance != frame.state.instance ||
                target.frame.object != frame.object || target.frame.model != frame.model || target.frame.count != frame.count)
                target.initialized = false;
            target.handle = slot.handle; target.frame = frame; target.at = now;
            target.sourceInstance = instance; target.sourceSalt = localVisual.rig.salt;
            target.sourceMesh = localVisual.mesh;
            memcpy(target.origin, slot.pose.position, sizeof target.origin);
            ReleaseSRWLockExclusive(&g_renderLock);
            ++animated;
        } else {
            AcquireSRWLockExclusive(&g_renderLock); g_render[i].handle = 0; ReleaseSRWLockExclusive(&g_renderLock);
        }
        ++visible;
    }
    if (InterlockedExchange(&g_visible, visible) != visible) Log("models: %d active instances", visible);
    if (InterlockedExchange(&g_animated, animated) != animated) Log("models: %d receiving animation", animated);
}
void* const g_vtable[] = {reinterpret_cast<void*>(&Update)};
Callback g_callback{g_vtable};

} // namespace

bool Matches(const uint8_t* base) {
    // Exact entry/critical signatures checked on Steam build 9573671.
    struct Signature { uint32_t rva; const char* bytes; size_t length; };
    const Signature signatures[] = {
        {0x3203c0, "\x53\x8b\xdc\x83\xec\x08\x83\xe4\xf0", 9},
        {0x1d5510, "\x55\x8b\xec\x8b\x0d", 5},
        {0x13ff90, "\x55\x8b\xec\x51\x89\x4d\xfc", 7},
        {0x298400, "\x8b\x40\x38\xc1\xe8\x0a\xa8\x01", 8},
        {0x321e04, "\x8b\x73\x2c\xb9\x32\x00\x00\x00", 8},
        {0x2f10d0, "\x55\x8b\xec\x0f\xb7\x51\x5e", 7},
        {0x2f96c0, "\x55\x8b\xec\x6a\x00\xff\x75\x08", 8},
        {0x2fe260, "\x53\x8b\xdc\x83\xec\x08", 6},
        {0x2ecce0, "\x55\x8b\xec\x81\xec\x30\x01\x00\x00", 9},
        {0x2efc40, "\x53\x8b\xdc\x83\xec\x08", 6},
        {0x2f5990, "\x8b\x51\x50\x8b\x49\x54", 6},
        {0x313d30, "\x55\x8b\xec\x8b\x0d", 5},
        {0x33f910, "\x55\x8b\xec\x56\x8b\x75\x08", 7},
        {0x2200d0, "\x55\x8b\xec\x80\x3d", 5},
        {0x2fd910, "\x53\x8b\xdc\x83\xec\x08", 6},
        {0x91c310, "\x8b\x41\x1c\xc3", 4},
        {0x22dc00, "\x8b\x41\x18\x85\xc0", 5},
    };
    if (!game::Matches(base)) return false;
    for (const auto& sig : signatures) if (memcmp(base + sig.rva, sig.bytes, sig.length)) return false;
    const auto* table = reinterpret_cast<const uintptr_t*>(base + 0x97b1b8);
    if (table[10] != reinterpret_cast<uintptr_t>(base + 0x2ecce0) ||
        table[13] != reinterpret_cast<uintptr_t>(base + 0x2efc40) ||
        *reinterpret_cast<const uintptr_t*>(base + 0x97c524) != reinterpret_cast<uintptr_t>(base + 0x33f910)) return false;
    const auto* renderModel = reinterpret_cast<const uintptr_t*>(base + 0x96f854);
    const auto* mesh = reinterpret_cast<const uintptr_t*>(base + 0x96f804);
    if (renderModel[0] != reinterpret_cast<uintptr_t>(base + 0x22f5b0) ||
        renderModel[6] != reinterpret_cast<uintptr_t>(base + 0x91c310) ||
        mesh[10] != reinterpret_cast<uintptr_t>(base + 0x22dc00)) return false;
    return true;
}

void Publish(const coop::Peers& peers, uint32_t now, bool enabled) {
    if (!g_base) {
        g_base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
        if (!Matches(g_base)) { g_status = "unsupported build"; return; }
    }
    if (!g_registered && enabled) {
        if (strcmp(g_status.load(), "unsupported build") == 0 || g_faulted) return;
        coop::Snapshot local;
        if (!game::ReadSnapshot(g_base, &local)) { g_status = "waiting for level"; return; }
        const uintptr_t shell = Get<uint32_t>(reinterpret_cast<uintptr_t>(g_base) + 0x107c890);
        if (!shell || !FamilyAvailable()) { g_status = "engine not ready/family busy"; return; }
        if (!InstallRemovalFilter()) { g_status = "removal hook unavailable"; g_faulted = true; return; }
        Function<void (__cdecl*)(int, FamilyFn, FamilyFn, FamilyFn, FamilyFn, FamilyFn, QueryFn, MessageFn, FamilyFn)>
            (0x1d5510)(kFamily, InitVisual, Noop, Noop, Noop, Noop, Query, Message, Noop);
        Function<void (__thiscall*)(Callback*)>(0x13ff90)(&g_callback);
        g_registered = true;
        g_status = "visual prototype";
        Log("models: registered visual family and game update callback");
    }
    Mailbox next;
    next.at = now; next.enabled = enabled;
#ifdef TRCOOP_DEV
    next.preview = g_preview;
#endif
    for (int i = 0; i < coop::kMaxPeers; ++i) {
        const auto* snapshot = peers.at(i).peerSnapshot(now);
        if (!snapshot || g_incomingPeers[i] != peers.at(i).peer()) {
            g_incoming[i].Reset(); g_incomingPeers[i] = peers.at(i).peer();
        }
        if (snapshot) {
            next.remote[i] = *snapshot; next.peers[i] = peers.at(i).peer();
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
bool LocalPose(uint32_t now, animation::Frame& out) {
    AcquireSRWLockShared(&g_lock);
    const bool ok = g_haveLocalPose && now - g_localPoseAt <= animation::kFreshMs;
    if (ok) out = g_localPose; else out = {};
    ReleaseSRWLockShared(&g_lock);
    return ok;
}
#ifdef TRCOOP_AUTOTEST
uint32_t Drawn() { return uint32_t(g_counts[kDrawn]); }
uint32_t Spawned() { return uint32_t(g_counts[kSpawned]); }
uint32_t Removed() { return uint32_t(g_counts[kRemoved]); }
uint32_t BoneFaults() { return uint32_t(g_boneFaults); }
#endif
const char* Status() { return g_status.load(); }
} // namespace models

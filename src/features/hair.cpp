#include "features/hair.h"

#include <windows.h>
#include <malloc.h>
#include <math.h>
#include <string.h>

#include "core/peers.h"
#include "engine/engine.h"
#include "engine/game.h"
#include "features/visual.h"
#include "platform/log.h"

namespace hair {
namespace {

using namespace engine;

constexpr uint32_t kDataSize = 0x230, kMaxData = 16;
constexpr uint32_t kStrands = 0x200;  // of a primitive group
constexpr int kResetFrames = 5;
constexpr uint32_t kUnseenMs = 500, kFreeAfterMs = 2000;
constexpr uint32_t kKeepMs = 10000;  // making one takes 43 ms, and models go and come with every scene
constexpr float kJump = 100.f;

struct Simulation {
    uint32_t object = 0, mesh = 0, count = 0, drawnAt = 0, wantedAt = 0;
    uint8_t* data = nullptr;
    int reset = 0;
    Vector place{};
};
Simulation g_own[coop::kMaxPeers];
struct { Simulation simulation; uint32_t at; } g_old[8];  // a frame still under way may use them

uint32_t Count(uint32_t mesh) { return Get<uint16_t>(mesh + 0x1c); }

// Not with the engine's destructor: that also destroys buffers which all hair shares and the render thread uses.
void ReleaseParts(uint8_t* data, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        auto** const buffers = reinterpret_cast<IUnknown**>(data + i * kDataSize);
        for (uint32_t at = 0; at < 0x68; at += 4) if (at != 0x48 && at != 0x4c && buffers[at / 4]) buffers[at / 4]->Release();
    }
}
void Free(Simulation& s) {
    ReleaseParts(s.data, s.count);
    _aligned_free(s.data);
    s = {};
}
void Retire(Simulation& s, uint32_t now) {
    for (auto& old : g_old) if (s.data && !old.simulation.data) { old.simulation = s; old.at = now; s = {}; }
    s = {};  // lost rather than freed under the engine's hands
}

// As the engine does when it has read the mesh; the vertices it starts from stay in memory.
bool Make(Simulation& s) {
    const uint32_t mesh = s.mesh;
    const uint32_t count = Count(mesh), header = Get<uint32_t>(mesh + 0x18), groups = Get<uint32_t>(mesh + 0x28), groupCount = Get<uint16_t>(mesh + 0x24);
    const uint32_t batches = Get<uint32_t>(mesh + 0x30), batchCount = Get<uint16_t>(mesh + 0x2c);
    if (!count || count > kMaxData || !header || !groups || !batches || batchCount > groupCount) return false;
    auto* data = static_cast<uint8_t*>(_aligned_malloc(count * kDataSize, 16));
    if (!data) return false;
    memset(data, 0, count * kDataSize);
    for (uint32_t i = 0; i < count; ++i) fn::InitHairPart(data + i * kDataSize);
    uint32_t group = 0, made = 0;
    for (uint32_t b = 0; b < batchCount; ++b) {
        const uint32_t batch = batches + b * 0x30, end = group + Get<uint32_t>(batch);
        for (; group < end && group < groupCount; ++group) {
            const uint32_t at = groups + group * 0x50;
            if (!(Get<uint32_t>(at + 0x1c) & kStrands) || made == count) continue;
            fn::FillHairPart(batch, data + made++ * kDataSize, at, header);
        }
    }
    s.count = count; s.data = data;
    Log("hair: a simulation of object %u, %u parts", s.object, made);
    return true;
}

// The engine has the hair collide with the body of the local Lara. The shapes of her cloth, on the friend's bones:
void Collide(Simulation& s, uintptr_t holder) {
    constexpr uint32_t kMost = 11, kCapsule = 1;
    float capsules[kMost][8]{};
    int count = 0;
    const uintptr_t lara = LaraInstance(), cloth = lara ? fn::ClothOf(lara) : 0;
    const uint32_t states = cloth ? Get<uint32_t>(cloth + 0x14) : 0, state = states ? Get<uint32_t>(states) : 0;
    const uint32_t shapes = state ? Get<uint32_t>(state + 0x18) : 0, shapeCount = shapes ? Get<uint32_t>(state + 0x4ac) : 0;
    for (uint32_t i = 0; i < shapeCount && i < 64 && count < int(kMost); ++i) {
        const uint32_t shape = shapes + i * 0x60;
        if (Get<uint8_t>(shape + 0x50) != kCapsule) continue;
        const float radius = Get<float>(shape + 0x40);
        float* out = capsules[count];
        bool found = true;
        for (int end = 0; end < 2; ++end) {
            alignas(16) float at[16]{};
            const uint32_t bone = Get<uint32_t>(shape + 0x44 + uint32_t(end) * 4);
            if (bone) fn::PlaceOfBone(holder, bone, at, false);
            else found = false;
            memcpy(out + end * 4, at + 12, 12);
        }
        out[3] = radius; out[7] = radius * radius;
        count += found;
    }
    for (uint32_t i = 0; i < s.count; ++i) {
        memcpy(s.data + i * kDataSize + 0xc0, capsules, sizeof capsules);
        memcpy(s.data + i * kDataSize + 0x220, &count, sizeof count);
    }
}

// The engine's own parts of meshes that are gone.
constexpr uint32_t kCookie = 0x10;  // before the first part: their number
struct { uint8_t* data; uint32_t at; } g_left[32];
SRWLOCK g_leftLock = SRWLOCK_INIT;
#ifdef TRCOOP_AUTOTEST
int g_sharedLost;
#endif

void TakeParts(uintptr_t mesh) {
    auto& parts = *reinterpret_cast<uint8_t**>(mesh + 0x20);
    if (!parts) return;
    AcquireSRWLockExclusive(&g_leftLock);
    for (auto& left : g_left) if (!left.data) { left = {parts, GetTickCount()}; break; }
    ReleaseSRWLockExclusive(&g_leftLock);
    parts = nullptr;  // with no place left they stay in memory
}
void FreeLeft(uint32_t now) {
    AcquireSRWLockExclusive(&g_leftLock);
    for (auto& left : g_left) if (left.data && now - left.at > kFreeAfterMs) {
        ReleaseParts(left.data, *reinterpret_cast<uint32_t*>(left.data - kCookie));
        fn::Delete(left.data - kCookie);
        left = {};
    }
    ReleaseSRWLockExclusive(&g_leftLock);
}
template<class Original> void* DeleteMesh(uintptr_t mesh, uintptr_t self, uint32_t how, Original original) {
    TakeParts(mesh);
#ifdef TRCOOP_AUTOTEST
    const uint32_t before = Get<uint32_t>(Base() + at::kHairShared) & 3;
    void* const gone = original(self, how);
    g_sharedLost += before && !(Get<uint32_t>(Base() + at::kHairShared) & 3);
    return gone;
#else
    return original(self, how);
#endif
}
void* __fastcall OnDelete(uintptr_t mesh, void*, uint32_t how) { return DeleteMesh(mesh, mesh, how, fn::DeleteDrawnMesh); }
void* __fastcall OnDeleteFromBase(uintptr_t base, void*, uint32_t how) { return DeleteMesh(base - 4, base, how, fn::DeleteDrawnMeshFromBase); }
const struct { uint32_t slot, original; void* replacement; } kSlots[] = {
    {slot::kDeleteDrawnMesh, fn::DeleteDrawnMesh.rva, reinterpret_cast<void*>(&OnDelete)},
    {slot::kDeleteDrawnMeshFromBase, fn::DeleteDrawnMeshFromBase.rva, reinterpret_cast<void*>(&OnDeleteFromBase)},
};

}  // namespace

bool MatchesDelete(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::DeleteDrawnMesh.rva, "\x55\x8b\xec\x56\x8b\xf1\xe8\x55\xe8\xff\xff\x8b\x45\x08\xa8\x01", 16},
        {fn::DeleteDrawnMeshFromBase.rva, "\x83\xe9\x04\xe9\x52\x0c\x00\x00", 8},
        {fn::Delete.rva, "\x55\x8b\xec\x80\x3d", 5},
    };
    if (!game::Matches(base) || !SameBytes(base, signatures)) return false;
    for (const auto& s : kSlots)
        if (*reinterpret_cast<const uintptr_t*>(base + s.slot) != reinterpret_cast<uintptr_t>(base + s.original)) return false;
    return true;
}
void Install() {
    bool on = MatchesDelete(reinterpret_cast<const uint8_t*>(Base()));
    for (const auto& s : kSlots) if (on) on = SwapSlot(s.slot, s.original, s.replacement);
    Log("hair: %s", on ? "known build, the buffers all hair shares stay" : "unknown build, a mesh of hair that goes takes the shared buffers along");
}

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::FillHairPart.rva, "\x53\x8b\xdc\x83\xec\x08\x83\xe4\xf0\x83\xc4\x04\x55\x8b\x6b\x04", 16},
        {fn::InitHairPart.rva, "\x80\x3d", 2},
        {fn::InitHairPart.rva + 6, "\x00\x0f\x57\xc0\xc7\x01", 6},
        {fn::PlaceOfBone.rva, "\x55\x8b\xec\x5d\xe9", 5},
        {fn::ClothOf.rva, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\x70\x50", 10},
        {code::kRendererSettings, "\x8d\x41\x44\xc3", 4},
    };
    return SameBytes(base, signatures);
}

bool Simulated() { return Get<int>(Get<uint32_t>(Base() + at::kRenderDevices) + 0x44 + 0x58) == 1; }
bool Of(uint32_t mesh) { return Count(mesh) != 0; }

void Prepare(int slot, uint32_t object, uint32_t mesh, uint32_t now) {
    if (!Simulated()) return;
    Simulation& own = g_own[slot];
    if (own.object != object || own.mesh != mesh) {
        Retire(own, now);
        own.object = object; own.mesh = mesh;
        if (!Make(own)) Log("hair: no simulation could be made of object %u", object);
    }
    own.wantedAt = now;
}
bool Has(int slot, uint32_t mesh) { return g_own[slot].data && g_own[slot].mesh == mesh; }
void Tick(uint32_t now) {
    FreeLeft(now);
    for (Simulation& own : g_own) if (own.object && now - own.wantedAt > kKeepMs) Retire(own, now);
    for (auto& old : g_old) if (old.simulation.data && now - old.at > kFreeAfterMs) {
        Log("hair: the simulation of object %u is freed", old.simulation.object);
        Free(old.simulation);
    }
}

bool Draw(int slot, uint32_t mesh, uintptr_t holder, const Vector& place, void* drawable, void* matrix, void* info) {
    Simulation& own = g_own[slot];
    if (!own.data || own.mesh != mesh) return false;
    const uint32_t now = GetTickCount();
    const float moved = hypotf(hypotf(place.x - own.place.x, place.y - own.place.y), place.z - own.place.z);
    if (now - own.drawnAt > kUnseenMs || moved > kJump) own.reset = kResetFrames * int(own.count);  // counted down by every part
    own.place = place;
    own.drawnAt = now;
    auto& current = *reinterpret_cast<uint8_t**>(uintptr_t(mesh + 0x20));
    auto& timer = *reinterpret_cast<int*>(Base() + at::kHairResetTimer);
    uint8_t* const laras = current;
    const int larasTimer = timer;
    current = own.data; timer = own.reset;
    visual::EngineDraw(drawable, matrix, info);
    own.reset = timer;
    current = laras; timer = larasTimer;
    Collide(own, holder);
    return true;
}

#ifdef TRCOOP_AUTOTEST
void Simulate(bool on) { *reinterpret_cast<int*>(uintptr_t(Get<uint32_t>(Base() + at::kRenderDevices)) + 0x44 + 0x58) = on; }
int SharedLost() { return g_sharedLost; }
int Held() {
    int count = 0;
    for (const Simulation& own : g_own) count += own.data != nullptr;
    for (const auto& old : g_old) count += old.simulation.data != nullptr;
    return count;
}
float Off(int slot) {
    const Simulation& own = g_own[slot];
    if (!own.data || GetTickCount() - own.drawnAt > kUnseenMs) return NAN;
    const auto* head = reinterpret_cast<const float*>(own.data + 0x80);
    return hypotf(hypotf(head[0] - own.place.x, head[1] - own.place.y), head[2] - own.place.z);
}
#endif

}  // namespace hair

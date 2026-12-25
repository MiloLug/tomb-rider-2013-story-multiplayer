#include "features/visual.h"

#include <stddef.h>
#include <string.h>

namespace visual {
namespace {
using namespace engine;
using ThisVoid = void (__thiscall*)(void*);
using GetComponent = void* (__thiscall*)(void*);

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
}  // namespace

void __cdecl Init(void* instance, void*) {
    KeepFromSave(reinterpret_cast<uintptr_t>(instance));
    // The animation graph belongs to Lara's gameplay controller; freeze it for this visual-only family.
    void* animation = Function<GetComponent>(0x2f44a0)(instance);
    if (animation) Function<ThisVoid>(0xd4470)(animation);
    // Physics creation tracks Lara's asset as a trigger participant even with a custom family.
    // TriggerManager then assumes UserData->Player exists (crash RVA 0x3100fd). A visual copy
    // must not enter triggers; use the engine's idempotent removal, not a fake Player pointer.
    Function<void (__cdecl*)(uintptr_t)>(0x313d30)(reinterpret_cast<uintptr_t>(instance));
}
void SetSolid(void* instance, bool solid) {
    constexpr uint32_t kNoLines = 1, kNoCollide = 8;
    constexpr uint8_t kCapsule = 1, kBlocks = 0x06;
    constexpr uint16_t kGear = 0x200;  // else she takes a friend for a wall and will not walk that way until she turns
    void* collide = Function<GetComponent>(0x2f4810)(instance);
    if (!collide) return;
    uint32_t& flags = *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(collide) + 0x98);
    flags |= kNoLines;  // bullets, crosshair and sight
    if (solid == !(flags & kNoCollide)) return;
    // What blocks a walker is a body made by the families of players and enemies. This one has only the limbs, which take
    // hits but block nobody unless told to.
    const uintptr_t shapes = Get<uint32_t>(reinterpret_cast<uintptr_t>(collide) + 0x54);
    for (int i = 0, count = shapes ? Get<int>(shapes + 0x1f4) : 0; solid && i < count; ++i) {
        const uintptr_t shape = Get<uint32_t>(Get<uint32_t>(shapes + uint32_t(i) * 4));
        *reinterpret_cast<uint16_t*>(shape + 0x54) |= kGear;
        if (Get<uint8_t>(shape + 0x70) == kCapsule) *reinterpret_cast<uint8_t*>(shape + 0x71) = kBlocks;
    }
    Function<ThisVoid>(solid ? 0x12eb40 : 0x12ebc0)(collide);
}
void* Resolve(uint64_t handle) {
    return handle ? Function<void* (__cdecl*)(uint64_t)>(0xdd930)(handle) : nullptr;
}
bool Owns(void* instance) {
    void* c = Function<GetComponent>(0x2f50c0)(instance);
    return c && Get<int>(reinterpret_cast<uintptr_t>(c) + 0x34) == kFamily;
}
uint64_t Handle(void* instance) { return Get<uint64_t>(reinterpret_cast<uintptr_t>(instance) + 0x50); }

void* Spawn(void* object, int model, Vector position, float yaw, int streamId) {
    // Omit optional modern components. The engine still initializes common model/transform
    // and legacy asset components; the custom family replaces all Player callbacks.
    uint32_t components[50]{};
    Vector rotation{0, 0, yaw, 0};
    Birth birth;
    birth.object = object;
    birth.position = &position; birth.rotation = &rotation;
    birth.model = int16_t(model);
    birth.streamId = streamId; birth.components = components;
    return Function<void* (__cdecl*)(Birth*)>(0x3203c0)(&birth);
}
// Normal deferred engine cleanup; never free a raw instance.
void Retire(void* instance) { Function<ThisVoid>(0x2f10d0)(instance); }

bool DrawTable::Install(void* instance, BeforeFn before, DrawFn draw) {
    void* drawable = Function<GetComponent>(0x2f48d0)(instance);
    if (!drawable) return false;
    void** original = *static_cast<void***>(drawable);
    if (original != reinterpret_cast<void**>(Base() + 0x97b1b8)) return false;
    void** const table = storage_ + 1;
    if (!table[0]) {
        memcpy(storage_, original - 1, sizeof storage_);
        table[10] = reinterpret_cast<void*>(before);
        table[13] = reinterpret_cast<void*>(draw);
    }
    *static_cast<void***>(drawable) = table;
    return true;
}
bool EngineBefore(void* drawable, void* matrix, void* info) {
    // Use synchronous skeleton preparation for puppets. Otherwise the engine queues
    // a job reading these matrices while a later Draw callback may replace them.
    static_cast<uint8_t*>(drawable)[0xee] &= ~0x20;
    return Function<bool (__thiscall*)(void*, void*, void*)>(0x2ecce0)(drawable, matrix, info);
}
void EngineDraw(void* drawable, void* matrix, void* info) {
    Function<void (__thiscall*)(void*, void*, void*)>(0x2efc40)(drawable, matrix, info);
}

}  // namespace visual

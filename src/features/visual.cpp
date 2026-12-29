#include "features/visual.h"

#include <stddef.h>
#include <string.h>

namespace engine {
// The game's own layout.
struct BirthParams {
    void* parent = nullptr;
    uintptr_t object = 0;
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
    int family = visual::kFamily;
    void* stream = nullptr;
    int streamId = 0, birthStream = 0;
    void* saved = nullptr;
    void* savedIntro = nullptr;
    void* script = nullptr;
    uint8_t flags = 2; // noActionGraph, no createScript, no forced introduction
    uint8_t tail[3]{};
};
static_assert(sizeof(BirthParams) == 0x50 && offsetof(BirthParams, family) == 0x30 && offsetof(BirthParams, flags) == 0x4c);
}  // namespace engine

namespace visual {

using namespace engine;

void SetUp(uintptr_t instance) {
    KeepFromSave(instance);
    // The animation graph belongs to Lara's gameplay controller; freeze it for this visual-only family.
    const uintptr_t animation = fn::AnimationPart(instance);
    if (animation) fn::FreezeAnimation(animation);
    // Birth enters every copy of Lara into the level's triggers, which then expect a player behind it and crash.
    fn::LeaveTriggers(instance);
}
void __cdecl Init(void* instance, void*) { SetUp(reinterpret_cast<uintptr_t>(instance)); }
void SetSolid(uintptr_t instance, bool solid) {
    constexpr uint32_t kNoLines = 1, kNoCollide = 8;
    constexpr uint8_t kCapsule = 1, kBlocks = 0x06;
    constexpr uint16_t kGear = 0x200;  // else she takes a friend for a wall and will not walk that way until she turns
    const uintptr_t collide = fn::CollisionPart(instance);
    if (!collide) return;
    uint32_t& flags = *reinterpret_cast<uint32_t*>(collide + 0x98);
    flags |= kNoLines;  // bullets, crosshair and sight
    if (solid == !(flags & kNoCollide)) return;
    // What blocks a walker is a body made by the families of players and enemies. This one has only the limbs, which take
    // hits but block nobody unless told to.
    const uintptr_t shapes = Get<uint32_t>(collide + 0x54);
    for (int i = 0, count = shapes ? Get<int>(shapes + 0x1f4) : 0; solid && i < count; ++i) {
        const uintptr_t shape = Get<uint32_t>(Get<uint32_t>(shapes + uint32_t(i) * 4));
        *reinterpret_cast<uint16_t*>(shape + 0x54) |= kGear;
        if (Get<uint8_t>(shape + 0x70) == kCapsule) *reinterpret_cast<uint8_t*>(shape + 0x71) = kBlocks;
    }
    (solid ? fn::LetCollide : fn::StopColliding)(collide);
}
uintptr_t Resolve(uint64_t handle) { return handle ? fn::InstanceOfHandle(handle) : 0; }
bool Owns(uintptr_t instance) {
    const uintptr_t c = fn::ObjectPart(instance);
    return c && Get<int>(c + 0x34) == kFamily;
}
uint64_t Handle(uintptr_t instance) { return HandleOf(instance); }

uintptr_t Spawn(uintptr_t object, int model, Vector position, Vector rotation, int streamId) {
    // Omit optional modern components. The engine still initializes common model/transform
    // and legacy asset components; the custom family replaces all Player callbacks.
    uint32_t components[50]{};
    BirthParams birth;
    birth.object = object;
    birth.position = &position; birth.rotation = &rotation;
    birth.model = int16_t(model);
    birth.streamId = streamId; birth.components = components;
    return fn::CreateInstance(&birth);
}
// Normal deferred engine cleanup; never free a raw instance.
void Retire(uintptr_t instance) { fn::RetireInstance(instance); }

bool DrawTable::Install(uintptr_t instance, BeforeFn before, DrawFn draw) {
    const uintptr_t drawable = fn::DrawablePart(instance);
    if (!drawable) return false;
    void** original = *reinterpret_cast<void***>(drawable);
    if (original != reinterpret_cast<void**>(Base() + table::kDrawable)) return false;
    void** const table = storage_ + 1;
    if (!table[0]) {
        memcpy(storage_, original - 1, sizeof storage_);
        table[10] = reinterpret_cast<void*>(before);
        table[13] = reinterpret_cast<void*>(draw);
    }
    *reinterpret_cast<void***>(drawable) = table;
    return true;
}
bool DrawTable::On(uintptr_t drawable) const { return Get<uint32_t>(drawable) == uint32_t(reinterpret_cast<uintptr_t>(storage_ + 1)); }
void DrawTable::Remove(uintptr_t drawable) const {
    if (On(drawable)) *reinterpret_cast<uintptr_t*>(drawable) = Base() + table::kDrawable;
}
bool __thiscall DrawsNothing(void*, void*, void*) { return false; }
void __thiscall DrawNothing(void*, void*, void*) {}
bool EngineBefore(void* drawable, void* matrix, void* info) {
    // Use synchronous skeleton preparation for puppets. Otherwise the engine queues
    // a job reading these matrices while a later Draw callback may replace them.
    static_cast<uint8_t*>(drawable)[0xee] &= ~0x20;
    return fn::PrepareDraw(drawable, matrix, info);
}
void EngineDraw(void* drawable, void* matrix, void* info) {
    fn::DrawModel(drawable, matrix, info);
}

}  // namespace visual

#include "engine/engine.h"

namespace engine {

uintptr_t LaraPlayer() {
    const uintptr_t manager = Get<uint32_t>(Base() + at::kPlayers);
    const uintptr_t array = Get<uint32_t>(manager ? manager + 8 : 0);
    return Get<uint32_t>(array);
}

uintptr_t LaraInstance() {
    const uintptr_t player = LaraPlayer();
    const uintptr_t instance = Get<uint32_t>(player ? player + 0x230c : 0);
    return instance && (FlagsOf(instance) & kPlayer) ? instance : 0;
}

uintptr_t FindInstance(uint32_t id) { return fn::InstanceWithId(int(id)); }

uintptr_t InstanceOf(uint64_t handle) {
    const uint32_t slot = uint32_t(handle);
    const uintptr_t instance = Base() + at::kInstances + slot * at::kInstanceSize;
    return handle && slot < at::kInstanceMax && PoolKey(instance) == handle ? instance : 0;
}

uintptr_t Health(uintptr_t instance) { return fn::HealthOf(instance); }

void Place(uintptr_t instance, Vector to) { fn::MoveTo(instance, &to); }

void KeepFromSave(uintptr_t instance) {
    // The game leaves objects with this bit out of a save.
    const uintptr_t component = fn::ObjectPart(instance);
    if (component) *reinterpret_cast<uint32_t*>(component + 0x38) |= 0x400;
}

bool LaraStands() {
    const uintptr_t player = LaraPlayer();
    return player && (Get<uint8_t>(player + 0x2199) || (Get<uint8_t>(player + 0xba1) && InstanceOf(Get<uint64_t>(player + 0xb90))));
}

uint8_t* KeptSave(size_t& size) {
    const uintptr_t save = Get<uint32_t>(Base() + at::kKeptSave);
    size = save ? Get<uint32_t>(save + 0x2148) : 0;
    if (size > 1294000) size = 0;
    return reinterpret_cast<uint8_t*>(save + 0x214c);
}
void WriteSaveAgain() {
    if (const uintptr_t manager = Get<uint32_t>(Base() + at::kSaveWriter)) fn::WriteSave(manager, true);
}
bool SceneRuns() { return fn::AnySceneRuns(); }
uintptr_t SceneHandler() { return Get<uint32_t>(Base() + at::kSceneHandler); }
bool SceneIsRead(uintptr_t handler) { return handler && Get<uint8_t>(handler + 0xf8); }
bool SceneTakesPlayer(uintptr_t handler) {
    return fn::SceneMovesLara(handler) || (Get<int>(handler + 0x6c) && Get<uint8_t>(handler + 0x114));
}

void CallEveryUpdate(Callback& callback) { fn::AddUpdateCallback(&callback); }

uintptr_t CameraComponent() {
    const uintptr_t manager = Get<uint32_t>(Base() + at::kCameras);
    return manager ? fn::CameraPart(manager, 0) : 0;
}
// A raised weapon and scenes have a camera of their own; the other one stands still meanwhile.
uintptr_t DrawnCamera() {
    const uintptr_t component = CameraComponent();
    return component ? component + (Get<uint8_t>(component + 0xc91) ? 0x4c0 : 0x10) : 0;
}
bool KnownObject(uint32_t id) {
    const uintptr_t manager = Get<uint32_t>(Base() + at::kObjects);
    const uintptr_t list = Get<uint32_t>(manager ? manager + 0x14 : 0);
    return id && id <= Get<uint32_t>(list) && Get<uint32_t>(list + 4 + id * 4);
}

coop::UnitOrigins Origins() {
    coop::UnitOrigins all;
    AnyUnit([&](uintptr_t unit) {
        const uintptr_t level = Get<uint32_t>(unit + 0xc), terrain = level ? Get<uint32_t>(level) : 0, ground = terrain ? Get<uint32_t>(terrain + 0x10) : 0;
        if (!ground) return false;
        auto& one = all.units[all.count++];
        one.unit = Get<uint32_t>(unit);
        memcpy(one.at, reinterpret_cast<const void*>(ground), sizeof one.at);
        return false;
    });
    return all;
}

bool SwapSlot(uint32_t slotRva, uint32_t expectedRva, void* replacement) {
    auto* entry = reinterpret_cast<void* volatile*>(Base() + slotRva);
    void* expected = reinterpret_cast<void*>(Base() + expectedRva);
    if (*entry != expected) return false;
    DWORD protection;
    if (!VirtualProtect(const_cast<void**>(entry), sizeof(void*), PAGE_READWRITE, &protection)) return false;
    const void* previous = InterlockedCompareExchangePointer(entry, replacement, expected);
    DWORD ignored;
    VirtualProtect(const_cast<void**>(entry), sizeof(void*), protection, &ignored);
    return previous == expected;
}

}  // namespace engine

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <windows.h>
#include "core/snapshot.h"
#include "engine/addresses.h"

// Guarded reads and shared calls of the running game, for the modules that act on the engine. Check game::Matches first.
namespace engine {

constexpr uint8_t kNoDraw = 0x4, kNoMesh = 0x8;  // of a drawable
constexpr uint16_t kSection = 0x200;  // of an object made of several instances
constexpr uint16_t kRemoving = 0x1, kCinematicActor = 0x10, kPlayer = 0x400, kNpc = 0x800, kCorpse = 0x4000;

// Pointers of the game go stale across level loads: a bad one fails instead of faulting. The first parameter is a reader's context.
inline bool ReadBytes(void*, uint32_t address, void* out, size_t size) {
    SIZE_T got = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(uintptr_t(address)), out, size, &got) && got == size;
}
template<class T> bool Read(uintptr_t address, T& out) { return ReadBytes(nullptr, uint32_t(address), &out, sizeof out); }
template<class T> T Get(uintptr_t address) { T out{}; Read(address, out); return out; }

// The first bytes of an engine function, to recognise the exe.
struct Signature { uint32_t rva; const char* bytes; size_t length; };
template<size_t N> bool SameBytes(const uint8_t* base, const Signature (&signatures)[N]) {
    for (const auto& s : signatures) if (memcmp(base + s.rva, s.bytes, s.length)) return false;
    return true;
}

// 0 outside gameplay.
uintptr_t LaraPlayer();
bool LaraStands();  // on ground or on something that moves; false also while she climbs, jumps or swims
uintptr_t LaraInstance();

// Of an instance.
inline uint16_t FlagsOf(uintptr_t instance) { return Get<uint16_t>(instance + 0x5e); }
inline uintptr_t WholeOf(uintptr_t instance) { return FlagsOf(instance) & kSection ? Get<uint32_t>(instance + 0x60) : instance; }  // of a section, or itself
inline uintptr_t LastingNumbers() { return Get<uint32_t>(Get<uint32_t>(Base() + at::kLastingValues)); }  // numbers the save keeps, 0 for none
inline uint16_t UnitOf(uintptr_t instance) { return Get<uint16_t>(fn::StreamPart(instance) + 0x12); }  // the level unit it is in
inline uint32_t InstanceId(uintptr_t instance) { return Get<uint32_t>(instance + 0x44); }
inline uint64_t HandleOf(uintptr_t instance) { return Get<uint64_t>(instance + 0x50); }
inline uint64_t PoolKey(uintptr_t instance) { return Get<uint64_t>(instance + 0xc8); }  // the handle, as the pool keeps it
inline uint32_t ObjectNumber(uintptr_t instance) { return Get<uint32_t>(Get<uint32_t>(instance + 0x40) + 0xc); }
inline uintptr_t DrawableEntry(uintptr_t instance) { return Base() + at::kDrawables + Get<uint32_t>(instance + 0x50) * at::kDrawableSize; }
inline uintptr_t MeshEntry(uintptr_t instance) { return Base() + at::kMeshes + Get<uint32_t>(instance + 0x50) * at::kMeshSize; }

uintptr_t FindInstance(uint32_t id);      // 0 when gone
uintptr_t InstanceOf(uint64_t handle);    // 0 when gone
uintptr_t Health(uintptr_t instance);     // its health component
inline int HitPoints(uintptr_t health) { return Get<int>(health + 0x18); }
void Place(uintptr_t instance, Vector to);
void KeepFromSave(uintptr_t instance);
uint8_t* KeptSave(size_t& size);          // the copy of the last save the game keeps in memory, a list of blocks; size 0: none
void WriteSaveAgain();                    // the kept copy, into the player's file
bool SceneRuns();                         // the game's current cutscene, whoever asked for it
uintptr_t SceneHandler();                 // of that scene, also of one that is only prepared; 0 for none
bool SceneIsRead(uintptr_t handler);      // its actors and cameras are known
inline bool ScenePlays(uintptr_t handler) { return Get<uint8_t>(handler + 0x10d); }
inline bool SceneIsOver(uintptr_t handler) { return Get<uint8_t>(handler + 0x38); }
inline int SceneFrame(uintptr_t handler) { return Get<int>(handler + 0x2c); }
inline int SceneLength(uintptr_t handler) { return Get<int>(handler + 0x30); }
inline int ActorCount(uintptr_t handler) { return Get<int>(handler + 0x64); }
inline uintptr_t ActorEntry(uintptr_t handler, int index) { return Get<uint32_t>(handler + 0x68) + uint32_t(index) * 0xc0; }
inline uintptr_t StreamOf(uintptr_t reference) { return fn::SceneStream(Get<uint32_t>(reference + 4)); }
inline int StreamState(uintptr_t stream) { return Get<int>(stream + 0x88); }
inline uintptr_t StreamHandler(uintptr_t stream) { return Get<uint32_t>(stream + 0x3cf0); }
constexpr int kStreamAsleep = 1, kStreamReady = 4, kStreamPlays = 5;
bool SceneTakesPlayer(uintptr_t handler);  // it directs Lara or the camera

struct Callback { void* const* table; };  // table[0]: void __fastcall (Callback*, void*)
void CallEveryUpdate(Callback& callback);

// Object ids of a friend: the engine indexes its list of names with them unchecked.
bool KnownObject(uint32_t id);
uintptr_t CameraComponent();
uintptr_t DrawnCamera();  // 0 without one; its place is at +0x80

// The game's tables of loaded things: a list of nodes per bucket, each {next, key, value}. Calls visit(node address).
template<class Visit> void EachNode(uint32_t table, Visit visit) {
    const uint32_t buckets = Get<uint32_t>(Base() + table), size = Get<uint32_t>(Base() + table + 0xc);
    for (uint32_t i = 0; buckets && i < size; ++i)
        for (uint32_t node = Get<uint32_t>(buckets + i * 4); node; node = Get<uint32_t>(node)) visit(node);
}

// Calls visit(instance address, flags) for every live instance.
template<class Visit> void EachInstance(Visit visit) {
    uint16_t index = Get<uint16_t>(Base() + at::kFirstInstance);
    for (uint32_t n = 0; index < at::kInstanceMax && n < at::kInstanceMax; ++n) {
        const uintptr_t instance = Base() + at::kInstances + index * at::kInstanceSize;
        const uint16_t next = Get<uint16_t>(instance + 0xc2);
        visit(instance, FlagsOf(instance));
        index = next;
    }
}

// visit(handler, stream) of every scene that is prepared or plays; true once it says so.
template<class Visit> bool AnyScene(Visit visit) {
    uintptr_t stream = Get<uint32_t>(Base() + at::kSceneStreams);
    for (int i = 0; stream && i < 64; ++i, stream = Get<uint32_t>(stream + 0x84))
        if (const uintptr_t handler = StreamHandler(stream); handler && visit(handler, stream)) return true;
    return false;
}

// visit(unit) of every level unit that is loaded; true once it says so. The unit begins with its id.
template<class Visit> bool AnyUnit(Visit visit) {
    for (uint32_t i = 0; i < at::kUnitMax; ++i) {
        const uintptr_t unit = Base() + at::kUnits + i * at::kUnitSize;
        if ((Get<uint8_t>(unit + 8) & 0x7f) == 2 && visit(unit)) return true;
    }
    return false;
}

coop::UnitOrigins Origins();  // of all loaded units
inline uintptr_t DataOfUnit(uintptr_t unit) { return Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x2c); }

// Replaces a function pointer in the exe's read-only data. False, with nothing changed, unless the slot holds expectedRva.
bool SwapSlot(uint32_t slotRva, uint32_t expectedRva, void* replacement);

}  // namespace engine

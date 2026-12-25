#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <windows.h>

// Guarded reads and entry points of the running game, shared by the modules that act on the engine.
// Addresses are RVAs of Steam build 9573671; check game::Matches first.
namespace engine {

constexpr uint16_t kRemoving = 0x1, kCinematicActor = 0x10, kPlayer = 0x400, kNpc = 0x800, kCorpse = 0x4000;
constexpr uint32_t kInstancePool = 0x1d249e0, kInstanceStride = 0xd0, kInstanceMax = 3000, kFirstInstance = 0x1dbcff8;

struct alignas(16) Vector { float x, y, z, w; };

inline uintptr_t Base() {
    static const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    return base;
}
// One file cannot use the same parameter types with both __cdecl and __thiscall: the compiler mangles them alike.
template<class Fn> Fn Function(uint32_t rva) { return reinterpret_cast<Fn>(Base() + rva); }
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
uintptr_t LaraInstance();

uintptr_t FindInstance(uint32_t id);      // 0 when gone
uintptr_t Health(uintptr_t instance);     // its health component; hit points at +0x18
void Place(uintptr_t instance, Vector to);
void KeepFromSave(uintptr_t instance);
uint8_t* KeptSave(size_t& size);          // the copy of the last save the game keeps in memory, a list of blocks; size 0: none
void WriteSaveAgain();                    // the kept copy, into the player's file
bool SceneRuns();                         // the game's current cutscene, whoever asked for it
uintptr_t SceneHandler();                 // of that scene, also of one that is only prepared; 0 for none
bool SceneIsRead(uintptr_t handler);      // its actors and cameras are known
bool SceneTakesPlayer(uintptr_t handler);  // it directs Lara or the camera

struct Callback { void* const* table; };  // table[0]: void __fastcall (Callback*, void*)
void CallEveryUpdate(Callback& callback);

// Object ids of a friend: the engine indexes its list of names with them unchecked.
bool KnownObject(uint32_t id);

// Calls visit(instance address, flags) for every live instance.
template<class Visit> void EachInstance(Visit visit) {
    uint16_t index = Get<uint16_t>(Base() + kFirstInstance);
    for (uint32_t n = 0; index < kInstanceMax && n < kInstanceMax; ++n) {
        const uintptr_t instance = Base() + kInstancePool + index * kInstanceStride;
        const uint16_t next = Get<uint16_t>(instance + 0xc2);
        visit(instance, Get<uint16_t>(instance + 0x5e));
        index = next;
    }
}

// Replaces a function pointer in the exe's read-only data. False, with nothing changed, unless the slot holds expectedRva.
bool SwapSlot(uint32_t slotRva, uint32_t expectedRva, void* replacement);

}  // namespace engine

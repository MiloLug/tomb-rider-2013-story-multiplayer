#pragma once
#include <stddef.h>
#include <stdint.h>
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
template<class T> bool Read(uintptr_t address, T& out) {
    SIZE_T got = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), &out, sizeof out, &got) &&
           got == sizeof out;
}
template<class T> T Get(uintptr_t address) { T out{}; Read(address, out); return out; }

// 0 outside gameplay.
uintptr_t LaraPlayer();
uintptr_t LaraInstance();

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

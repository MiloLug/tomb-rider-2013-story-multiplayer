#include "features/mesh_repair.h"

#include "core/mesh_users.h"
#include "engine/engine.h"
#include "engine/game.h"
#include "platform/log.h"

namespace mesh_repair {
namespace {

using namespace engine;

constexpr uint32_t kStart = 0x28fcf0, kRelease = 0x28f500, kCancel = 0x28c300;

MeshUsers g_users;

// The loader calls these once per reference; `mesh` is the id it keeps the mesh under.
uint32_t __fastcall Start(void* type, void*, uint32_t mesh, int resource, uint32_t mask, uint32_t version, uint32_t size, bool* there) {
    if (const uint32_t address = g_users.Join(mesh)) {
        Log("meshes: %08x is named again, its %u bytes are shared", mesh, size);
        *there = true;
        return address;
    }
    const uint32_t address = Function<uint32_t (__thiscall*)(void*, uint32_t, int, uint32_t, uint32_t, uint32_t, bool*)>(kStart)(
        type, mesh, resource, mask, version, size, there);
    g_users.Made(mesh, address);
    return address;
}
void __fastcall Release(void* type, void*, uint32_t mesh, uint32_t address) {
    if (g_users.Leave(mesh)) Function<void (__thiscall*)(void*, uint32_t, uint32_t)>(kRelease)(type, mesh, address);
}
void __fastcall Cancel(void* type, void*, uint32_t mesh, uint32_t address) {
    if (g_users.Leave(mesh)) Function<void (__thiscall*)(void*, uint32_t, uint32_t)>(kCancel)(type, mesh, address);
}

// Start goes last: without it the other two only pass calls on.
const struct { uint32_t slot, original; void* replacement; } kSlots[] = {
    {0x976304, kRelease, reinterpret_cast<void*>(&Release)},
    {0x976314, kCancel, reinterpret_cast<void*>(&Cancel)},
    {0x9762f4, kStart, reinterpret_cast<void*>(&Start)},
};

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {kStart, "\x55\x8b\xec\xff\x75\x1c\x8b\x01\xff\x75\x18\xff\x75\x14\xff\x75\x10\xff\x75\x0c\xff\x50\x08\x5d\xc2\x18\x00", 27},
        {kRelease, "\x55\x8b\xec\x8b\x01\xff\x75\x0c\xff\x50\x18\x5d\xc2\x08\x00", 15},
        {kCancel, "\x55\x8b\xec\x8b\x01\xff\x75\x0c\xff\x50\x28\x5d\xc2\x08\x00", 15},
    };
    if (!game::Matches(base) || !SameBytes(base, signatures)) return false;
    for (const auto& s : kSlots)
        if (*reinterpret_cast<const uintptr_t*>(base + s.slot) != reinterpret_cast<uintptr_t>(base + s.original)) return false;
    return true;
}

void Install() {
    bool on = Matches(reinterpret_cast<const uint8_t*>(Base()));
    for (const auto& s : kSlots) if (on) on = SwapSlot(s.slot, s.original, s.replacement);
    Log("meshes: %s", on ? "known build, doubled collision meshes are counted" : "unknown build, doubled collision meshes are left alone");
}

}  // namespace mesh_repair

#include "features/costumes.h"

#include <math.h>
#include <string.h>

#include "core/costume.h"
#include "engine/engine.h"
#include "engine/game.h"
#include "features/attachments.h"
#include "features/lara_clothes.h"
#include "features/loads.h"
#include "features/scene_looks.h"
#include "platform/log.h"

namespace costumes {
namespace {

using namespace engine;
using loads::MeshOf;
using coop::Outfit;

constexpr uint32_t kManager = 0x1ddca40, kDlc = 0x1e96f60;
constexpr int kOutfitTrait = 9;  // category of the abilities that stand for costumes
constexpr uint32_t kCheckEveryMs = 2000, kFreeEveryMs = 10000;
constexpr uint32_t kOutfitMax = 64;

loads::Book g_wardrobe("costumes", true, costume::kLargestMb);
DWORD g_thread;
uint32_t g_free, g_freeAt, g_freeLoads;  // MB, 0: to be measured; when, and after how many loads
struct Slot {
    uint64_t peer;
    uint32_t object, state, since, checkedAt, chosen, worn;
    bool checked;
} g_slots[coop::kMaxPeers];
#ifdef TRCOOP_AUTOTEST
int g_denied = -1;
uint32_t g_room;
#endif

uintptr_t Manager() { return Get<uint32_t>(Base() + kManager); }
uint32_t LaraObject() { return Get<uint32_t>(Get<uint32_t>(LaraInstance() + 0x40) + 0xc); }

// The entry {object, name, object of the scene version, name}; a state the outfit does not have gives its first one.
uintptr_t Entry(int number, int state) {
    const uintptr_t manager = Manager();
    if (!manager || !Get<uint32_t>(manager + 0x44) || !LaraInstance()) return 0;
    return Function<uintptr_t (__thiscall*)(uintptr_t, int, int, int, const char*)>(0x348620)(manager, int(LaraObject()), number, state, nullptr);
}
// What the game's manager of costumes keeps for Lara.
uintptr_t Record() {
    const uintptr_t manager = Manager(), lara = LaraInstance();
    const uint32_t size = manager ? Get<uint32_t>(manager + 0xc) : 0;
    uintptr_t node = size && lara ? Get<uint32_t>(Get<uint32_t>(manager) + lara % size * 4) : 0;
    for (int i = 0; node && i < 64; ++i, node = Get<uint32_t>(node)) if (Get<uint32_t>(node + 4) == lara) return Get<uint32_t>(node + 8);
    return 0;
}
uint32_t ObjectOfEntry(uintptr_t entry) { return entry ? Get<uint16_t>(entry) : 0; }

// visit(number, state, object) for every costume of Lara's; true once it says so. The numbers differ between games with
// other DLC, the objects do not.
template<class Visit> bool AnyCostume(Visit visit) {
    const uintptr_t data = Get<uint32_t>(Manager() + 0x44), maps = Get<uint32_t>(data + 4);
    const uint32_t lara = LaraObject();
    for (uint32_t i = 0; data && lara && i < Get<uint32_t>(data) && i < kOutfitMax; ++i) {
        if (Get<uint16_t>(maps + i * 0x10) != lara) continue;
        const uint32_t outfits = Get<uint32_t>(maps + i * 0x10 + 8);
        const uintptr_t list = Get<uint32_t>(maps + i * 0x10 + 0xc);
        for (uint32_t k = 0; k < outfits && k < kOutfitMax; ++k)
            for (uint32_t s = 0; s < Get<uint32_t>(list + k * 8) && s < coop::kCostumeStates; ++s)
                if (visit(int(k), int(s), uint32_t(Get<uint16_t>(Get<uint32_t>(list + k * 8 + 4) + s * 0x10)))) return true;
        return false;
    }
    return false;
}
// The ability that stands for a costume from a DLC; 0 for one that every game has.
uintptr_t DlcTrait(int number) {
    const int traits = Function<int (__cdecl*)()>(0x32e9e0)();
    for (int i = 0; i < traits; ++i) {
        const uintptr_t trait = Function<uintptr_t (__cdecl*)(int)>(0x330140)(i);
        if (trait && Get<int>(trait + 4) == kOutfitTrait && Get<uint8_t>(trait + 0x7c) && Get<uint16_t>(trait + 0x8c) == number) return trait;
    }
    return 0;
}
bool Owned(uintptr_t pack, uintptr_t licence) {
    const uintptr_t dlc = Get<uint32_t>(Base() + kDlc);
    return dlc && Function<bool (__thiscall*)(uintptr_t, uintptr_t, uintptr_t)>(0x3c9d50)(dlc, pack, licence);
}
// As the game asks before it puts on the costume of a save.
bool Licensed(int number) {
#ifdef TRCOOP_AUTOTEST
    if (number == g_denied) return false;
#endif
    const uintptr_t trait = DlcTrait(number);
    return !trait || Owned(Get<uint32_t>(trait + 0x80), Get<uint32_t>(trait + 0x84));
}

uint32_t FreeMb() {
#ifdef TRCOOP_AUTOTEST
    if (g_room) return g_room;
#endif
    uint64_t bytes = 0;
    MEMORY_BASIC_INFORMATION area;
    for (uintptr_t at = 0; VirtualQuery(reinterpret_cast<void*>(at), &area, sizeof area) == sizeof area;) {
        if (area.State == MEM_FREE) bytes += area.RegionSize;
        const uintptr_t next = reinterpret_cast<uintptr_t>(area.BaseAddress) + area.RegionSize;
        if (next <= at) break;
        at = next;
    }
    return uint32_t(bytes >> 20);
}

// Walking all of the address space takes about 10 ms.
uint32_t RoomMb(uint32_t now) {
    if (!g_free || g_freeLoads != loads::Changes() || now - g_freeAt >= kFreeEveryMs) {
        g_free = FreeMb();
        g_freeAt = now;
        g_freeLoads = loads::Changes();
        Log("costumes: %u MB of address space free", g_free);
    }
    const uint32_t pending = loads::PendingMb();
    return g_free > pending ? g_free - pending : 0;
}

uint32_t Choose(const Slot& slot, uint32_t now) {
    Outfit outfit;
    const bool dressed = Current(outfit);
    const uintptr_t own = dressed ? Entry(outfit.number, outfit.state) : 0;
    costume::Options o{};
    o.own = own ? (outfit.scene && Get<uint16_t>(own + 8) ? Get<uint16_t>(own + 8) : ObjectOfEntry(own)) : 0;
    const bool usable = slot.object && KnownObject(slot.object) &&
                        AnyCostume([&](int number, int, uint32_t object) { return object == slot.object && Licensed(number); });
    if (usable && !g_wardrobe.Failed(slot.object)) o.friends.object = slot.object;
    const uint32_t standard = ObjectOfEntry(Entry(0, slot.object ? int(slot.state) : outfit.state));
    if (slot.object || now - slot.since >= costume::kUnknownMs) o.standard.object = KnownObject(standard) && !g_wardrobe.Failed(standard) ? standard : 0;
    else return 0;
    o.friends.held = g_wardrobe.Holds(o.friends.object);
    o.standard.held = g_wardrobe.Holds(o.standard.object);
    if (costume::NeedsRoom(o)) o.freeMb = RoomMb(now);
    const uint32_t chosen = costume::Choose(o);
    if (chosen != slot.chosen)
        Log("costumes: a friend wears object %u%s, state %u, and is shown in %u; standard %u, own %u", slot.object,
            usable ? "" : " (not to be had here)", slot.state, chosen, o.standard.object, o.own);
    return chosen;
}

}  // namespace

bool Current(Outfit& out) {
    const uintptr_t manager = Manager(), lara = LaraInstance();
    return manager && lara && Get<uint32_t>(manager + 0x44) &&
           Function<bool (__thiscall*)(uintptr_t, uintptr_t, int*, int*, bool*)>(0x3485b0)(manager, lara, &out.number, &out.state, &out.scene) && out.number >= 0;
}
uint32_t ObjectFor(const Outfit& outfit) {
    if (!Manager() || !AnyCostume([&](int number, int state, uint32_t) { return number == outfit.number && state == outfit.state; })) return 0;
    const uintptr_t entry = Entry(outfit.number, outfit.state);
    const uint32_t object = entry ? Get<uint16_t>(entry + (outfit.scene ? 8 : 0)) : 0;
    return object && KnownObject(object) ? object : 0;
}
bool PutOn(const Outfit& outfit) {
    const uintptr_t record = Record();
    if (!record || Get<uint8_t>(record + 0x16)) return false;
    constexpr bool kReleasePreloaded = false, kOldOneGoesFirst = false;
    Function<uint32_t (__thiscall*)(uintptr_t, uintptr_t, int, int, bool, bool, bool)>(0x348b20)
        (Manager(), LaraInstance(), outfit.number, outfit.state, outfit.scene, kReleasePreloaded, kOldOneGoesFirst);
    Outfit now;
    return Current(now) && now == outfit;
}

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {0x3485b0, "\x55\x8b\xec\x56\x8b\x75\x08\x85\xf6\x75\x07", 11},
        {0x348620, "\x55\x8b\xec\x53\x8b\x5d\x0c\x33\xd2\x85\xdb", 11},
        {0x330140, "\x55\x8b\xec\x8b\x0d", 5},
        {0x32e9e5, "\x85\xc0\x74\x04\x8b\x40\x10", 7},
        {0x3c9d50, "\x55\x8b\xec\x8b\x45\x08\x83\xec\x08\x56\x8b\xf1", 12},
        {0x1c8f80, "\x55\x8b\xec\x8b\x4d\x08\x33\xd2\x8b\xc1", 10},
        {0x1cfae0, "\x55\x8b\xec\x6a\x00\x6a\x03\x6a\x00\x6a\x00\x68", 12},
        {0x1d55e0, "\x55\x8b\xec\x8b\x4d\x08\x33\xd2\x8b\xc1", 10},
        {0x348b20, "\x55\x8b\xec\x51\x56\x8b\x75\x08\x57\x8b\xf9", 11},
    };
    if (!game::Matches(base)) return false;
    // The two functions that return these globals: mov eax, [address]; ret.
    const struct { uint32_t getter, global; } globals[] = {{0x3485a0, kManager}, {0x3c9e90, kDlc}};
    for (const auto& g : globals) {
        uint32_t address;
        memcpy(&address, base + g.getter + 1, 4);
        if (base[g.getter] != 0xa1 || base[g.getter + 5] != 0xc3 || address != uint32_t(reinterpret_cast<uintptr_t>(base)) + g.global) return false;
    }
    return SameBytes(base, signatures);
}

uintptr_t Thing() {
    const uintptr_t record = Record();
    return record ? Get<uint32_t>(record + 8) : 0;
}
uint32_t WornObject(bool* sceneVersion) {
    Outfit outfit;
    const uintptr_t record = Record(), entry = record && !Get<uint8_t>(record + 0x16) && Current(outfit) ? Entry(outfit.number, outfit.state) : 0;
    *sceneVersion = entry && outfit.scene;
    return entry ? Get<uint16_t>(entry + (outfit.scene ? 8 : 0)) : 0;
}

bool Own(coop::CostumeEvent& out) {
    Outfit outfit;
    if (GetCurrentThreadId() != g_thread || clothes::Lent() || scene_looks::LaraLends() || !Current(outfit)) return false;
    const uint32_t object = ObjectOfEntry(Entry(outfit.number, outfit.state));
    if (!object) return false;
    const uintptr_t drawable = Base() + 0xc825d0 + Get<uint32_t>(LaraInstance() + 0x50) * 0x110;
    if (!Get<uint32_t>(drawable + 0x48)) return false;  // she is changing
    static float constants[coop::kSkinBones][4];
    const uint32_t bones = Get<uint16_t>(drawable + 0x38), values = Get<uint32_t>(drawable + 0x3c);
    if (bones > coop::kSkinBones || (bones && !ReadBytes(nullptr, values, constants, bones * 16))) return false;
    uint64_t hidden;
    if (!Read(drawable + 0xe0, hidden)) return false;
    // The version for scenes hides other parts than the one for play.
    static uint64_t shown;
    static bool known;
    if (!outfit.scene) { shown = hidden; known = true; }
    if (!known) return false;
    out.object = object;
    out.state = outfit.state >= 0 && uint32_t(outfit.state) < coop::kCostumeStates ? uint32_t(outfit.state) : 0;
    out.hidden = shown & ~(attachments::kPlainHair | attachments::kStrandsScalp);  // as this game draws hair, not as the friend's does
    memset(out.skin, 0, sizeof out.skin);
    for (uint32_t i = 0; i < bones; ++i)
        for (int k = 0; k < 2; ++k) out.skin[i][k] = uint8_t(fminf(fmaxf(constants[i][k], 0.f), 1.f) * 255.f + .5f);
    return true;
}

bool For(int index, uint64_t peer, const coop::CostumeEvent& told, uint32_t now, Worn& out) {
    if (GetCurrentThreadId() != g_thread) return false;
    Slot& slot = g_slots[index];
    if (slot.peer != peer) { slot = {}; slot.peer = peer; slot.since = now; }
    if (!slot.checked || slot.object != told.object || slot.state != told.state || now - slot.checkedAt >= kCheckEveryMs) {
        slot.object = told.object;
        slot.state = told.state;
        slot.checked = true;
        slot.checkedAt = now;
        slot.chosen = Choose(slot, now);
    }
    g_wardrobe.Ask(slot.chosen, now);
    if (g_wardrobe.Ready(slot.chosen)) slot.worn = slot.chosen;
    else if (g_wardrobe.Ready(slot.worn)) g_wardrobe.Want(slot.worn, now);  // until the new one is there
    else slot.worn = 0;
    out.object = slot.worn;
    out.mesh = slot.worn ? MeshOf(slot.worn) : 0;
    return out.mesh != 0;
}

void Keep(uint32_t object, uint32_t now) { if (g_wardrobe.Holds(object)) g_wardrobe.Want(object, now); }

bool HasRoom(uint32_t now, uint32_t mb) { return RoomMb(now) >= mb; }

void SetThread() { g_thread = GetCurrentThreadId(); }

void Tick(uint32_t now) {
    if (GetCurrentThreadId() != g_thread) return;
#ifdef TRCOOP_AUTOTEST
    static bool listed;
    if (!listed && LaraObject() && Manager()) {
        listed = true;
        AnyCostume([](int number, int state, uint32_t object) {
            char pack[40]{}, licence[40]{};
            if (const uintptr_t trait = DlcTrait(number)) {
                ReadBytes(nullptr, Get<uint32_t>(trait + 0x80), pack, sizeof pack - 1);
                ReadBytes(nullptr, Get<uint32_t>(trait + 0x84), licence, sizeof licence - 1);
            }
            Log("costumes: outfit %d state %d is object %u, pack '%s' licence '%s', %s", number, state, object, pack, licence,
                Licensed(number) ? "owned" : "not owned");
            return false;
        });
        const auto made = reinterpret_cast<uintptr_t>("no such licence");
        Log("costumes: a licence that does not exist is %s", Owned(made, made) ? "owned" : "not owned");
    }
#endif
    g_wardrobe.Follow(now);
}

#ifdef TRCOOP_AUTOTEST
uint32_t ObjectOf(int outfit, int state) { return outfit < 0 ? 0 : ObjectOfEntry(Entry(outfit, state)); }
bool Change(int outfit, int state) {
    return ObjectOf(outfit, state) && Function<uint32_t (__thiscall*)(uintptr_t, uintptr_t, int, int, bool, bool, bool)>(0x348b20)
        (Manager(), LaraInstance(), outfit, state, false, true, true);
}
void Deny(int outfit) { g_denied = outfit; }
void Room(uint32_t mb) { g_room = mb; g_free = 0; }
uint32_t Free() { return FreeMb(); }
bool Drawn() {
    Outfit outfit;
    const uintptr_t entry = Current(outfit) ? Entry(outfit.number, outfit.state) : 0;
    const uint32_t model = Get<uint32_t>(Base() + 0xc825d0 + Get<uint32_t>(LaraInstance() + 0x50) * 0x110 + 0x48);
    const uint32_t mesh = model ? Get<uint32_t>(model + 0x1c) : 0;
    return entry && mesh && mesh == MeshOf(Get<uint16_t>(entry + (outfit.scene ? 8 : 0)));
}
uint32_t ObjectWith(uint32_t mesh) {
    for (size_t i = 0; mesh && i < g_wardrobe.size(); ++i) if (MeshOf(g_wardrobe.at(i).object) == mesh) return g_wardrobe.at(i).object;
    return 0;
}
int Loaded() {
    int count = 0;
    for (size_t i = 0; i < g_wardrobe.size(); ++i) count += g_wardrobe.at(i).ready;
    return count;
}
#endif

}  // namespace costumes

#include "features/attachments.h"

#include <math.h>
#include <string.h>

#include "core/animation_capture.h"
#include "core/model_state.h"
#include "engine/engine.h"
#include "features/costumes.h"
#include "features/hair.h"
#include "features/loads.h"
#include "features/models.h"
#include "features/visual.h"
#include "platform/log.h"

namespace attachments {
namespace {

using namespace engine;

constexpr uint8_t kNoDraw = 0x4, kNoMesh = 0x8;
[[maybe_unused]] constexpr uint8_t kInView = 0x1, kRendered = 0x2;

struct Part {
    uint64_t handle = 0;
    coop::GearEntry entry{};
    bool removing = false;
#ifdef TRCOOP_AUTOTEST
    uint32_t drawnAt = 0;
    int bones = 0;
    float apart[animation::kMaxBones]{};  // from each bone of the friend, as drawn
#endif
};
// More than one list: things put away stay until the engine has removed them.
Part g_parts[coop::kMaxPeers][coop::kGearMax * 2];
struct { uint32_t object; models::Retry retry; } g_tries[coop::kMaxPeers][coop::kGearMax];
loads::Book g_loads("gear", false, 30);
visual::DrawTable g_drawTable;
uint32_t g_hairMesh[coop::kMaxPeers];  // of the simulated hair that hangs on the friend's model; 0: none
bool g_simulated[coop::kMaxPeers];  // which hair the model is set up for; the other one must not be drawn

uintptr_t Address(void* instance) { return reinterpret_cast<uintptr_t>(instance); }
uintptr_t Hierarchy(uintptr_t instance) { return Function<uintptr_t (__thiscall*)(uintptr_t)>(0x2f49f0)(instance); }
uintptr_t Drawable(uintptr_t instance) { return Base() + 0xc825d0 + Get<uint32_t>(instance + 0x50) * 0x110; }
uintptr_t Mesh(uintptr_t instance) { return Base() + 0xdd6490 + Get<uint32_t>(instance + 0x50) * 0x40; }
bool Rig(uintptr_t instance, animation::Rig& out) { return animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(instance), out); }

// Of a thing that can hang on somebody: birth and removal of a player, or of what wears costumes, change the game's
// own player, and the engine writes through a null pointer at the birth of a disabled object.
bool Harmless(uint32_t object) {
    constexpr uint32_t kPlayer = 0x8, kEnemy = 0x10, kVehicle = 0x20, kDisabled = 0x2000, kPerson = 0x400000;
    const uint32_t data = object ? Get<uint32_t>(object) : 0;
    return data && !(Get<uint32_t>(data + 4) & (kPlayer | kEnemy | kVehicle | kDisabled | kPerson)) && !Get<uint8_t>(data + 0x30);
}
// The engine looks markers up, but takes the number of a bone as it is.
bool HasPlace(uintptr_t instance, coop::LinkKind kind, uint16_t place) {
    animation::Rig rig;
    return kind != coop::LinkKind::bone || (Rig(instance, rig) && place < rig.count);
}

// visit(instance, hierarchy component) for what hangs on it directly.
template<class Visit> void EachChild(uintptr_t instance, Visit visit) {
    uintptr_t child = Get<uint32_t>(Hierarchy(instance) + 0x98);
    for (int n = 0; child && n < 64; ++n) {
        const uintptr_t link = Hierarchy(child);
        if (!link) return;
        const uintptr_t next = Get<uint32_t>(link + 0x9c);
        visit(child, link);
        child = next;
    }
}

bool Seen(uintptr_t child, uintptr_t link, coop::GearEntry& out) {
    out = {};
    const uint32_t object = Get<uint32_t>(child + 0x40);
    const int at = Get<int16_t>(link + 0xa6), by = Get<int16_t>(link + 0xa8);
    const uint8_t atKind = Get<uint8_t>(link + 0xaa), byKind = Get<uint8_t>(link + 0xab);
    if (!Harmless(object) || at < 0 || by < 0 || atKind > uint8_t(coop::LinkKind::markerPlace) || byKind > uint8_t(coop::LinkKind::markerPlace)) return false;
    if (Get<uint8_t>(Drawable(child) + 0xee) & (kNoDraw | kNoMesh)) return false;
    out.object = uint16_t(Get<uint32_t>(object + 0xc));
    out.model = Get<uint8_t>(Mesh(child) + 0x14);
    out.hidden = Get<uint64_t>(Mesh(child) + 0x20);
    out.at = uint16_t(at); out.atKind = coop::LinkKind(atKind);
    out.by = uint16_t(by); out.byKind = coop::LinkKind(byKind);
    return out.object != 0;
}

#ifdef TRCOOP_AUTOTEST
// From where the engine drew the thing last, not from where the mod put it.
int Apart(uintptr_t part, const animation::Rig& holder, float* out) {
    const uint32_t drawn = Get<uint32_t>(Get<uint32_t>(Drawable(part) + 0x34) + 0x10);
    float place[16], bones[animation::kMaxBones][16];
    if (!drawn || !Get<uint32_t>(drawn) || !ReadBytes(nullptr, drawn + 0x50, place, sizeof place) || !ReadBytes(nullptr, holder.matrices, bones, holder.count * 64u)) return 0;
    for (int i = 0; i < holder.count; ++i) out[i] = hypotf(hypotf(place[12] - bones[i][12], place[13] - bones[i][13]), place[14] - bones[i][14]);
    return holder.count;
}
void NoteDrawn(void* drawable) {
    const uintptr_t instance = Get<uint32_t>(Address(drawable) + 0x18);
    if (!(static_cast<uint8_t*>(drawable)[0xee] & kRendered)) return;
    const uint64_t handle = Get<uint64_t>(instance + 0x50);
    for (auto& parts : g_parts) for (Part& p : parts) if (handle && p.handle == handle) {
        animation::Rig holder;
        if (!Rig(Get<uint32_t>(Hierarchy(instance) + 0x94), holder)) return;
        p.bones = Apart(instance, holder, p.apart);
        p.drawnAt = GetTickCount();
    }
}
#endif

uint32_t RenderMesh(uintptr_t drawable) {
    const uint32_t chosen = Get<uint32_t>(drawable + 0x48);
    const uint32_t model = chosen ? chosen : Get<uint32_t>(Get<uint32_t>(drawable + 0x24) + Get<uint8_t>(Mesh(Get<uint32_t>(drawable + 0x18)) + 0x14) * 4u);
    return model ? Get<uint32_t>(model + 0x1c) : 0;
}
int SlotOf(uint64_t handle) {
    for (int i = 0; i < coop::kMaxPeers; ++i) for (const Part& part : g_parts[i]) if (handle && part.handle == handle) return i;
    return -1;
}

bool Follow(void* drawable, animation::Rig& rig, uintptr_t& holder, void*& matrix);
bool Pose(uintptr_t holder) {
    void* drawable = reinterpret_cast<void*>(Drawable(holder));
    if (SlotOf(Get<uint64_t>(holder + 0x50)) < 0) return models::ApplyBones(drawable);
    animation::Rig rig;
    uintptr_t next;
    void* matrix;
    return Follow(drawable, rig, next, matrix);
}
// The engine hangs it on the pose the model has between draws, which is not the one the friend is shown in.
bool Follow(void* drawable, animation::Rig& rig, uintptr_t& holder, void*& matrix) {
    const uintptr_t instance = Get<uint32_t>(Address(drawable) + 0x18), link = instance ? Hierarchy(instance) : 0;
    holder = link ? Get<uint32_t>(link + 0x94) : 0;
    if (!holder || !Pose(holder) || !Rig(instance, rig)) return false;
    Function<void (__cdecl*)(uintptr_t, uintptr_t, uintptr_t, uint32_t)>(0x2f99f0)(link, instance, rig.matrices, rig.count);
    matrix = reinterpret_cast<void*>(uintptr_t(rig.matrices));  // what has no skin is drawn at the place the call gives
    const uint32_t previous = Get<uint32_t>(rig.transform + 0x38);
    if (previous && previous != rig.matrices) memcpy(reinterpret_cast<void*>(uintptr_t(previous)), reinterpret_cast<void*>(uintptr_t(rig.matrices)), rig.count * 64u);
    return true;
}
bool __thiscall BeforeDraw(void* drawable, void* matrix, void* info) {
    animation::Rig rig;
    uintptr_t holder;
    return Follow(drawable, rig, holder, matrix) && visual::EngineBefore(drawable, matrix, info);
}
void __thiscall Draw(void* drawable, void* matrix, void* info) {
    animation::Rig rig;
    uintptr_t holder;
    if (!Follow(drawable, rig, holder, matrix)) return;
    const uint32_t mesh = RenderMesh(Address(drawable));
    if (mesh && hair::Of(mesh)) {
        const int slot = SlotOf(Get<uint64_t>(rig.instance + 0x50));
        if (slot < 0 || !g_simulated[slot] || !hair::Draw(slot, mesh, holder, Get<Vector>(rig.matrices + 0x30), drawable, matrix, info)) return;
    } else visual::EngineDraw(drawable, matrix, info);
#ifdef TRCOOP_AUTOTEST
    NoteDrawn(drawable);
#endif
}

bool SameThing(const coop::GearEntry& a, const coop::GearEntry& b) { return a.object == b.object && a.model == b.model; }

void PutAway(Part& part) {
    void* instance = visual::Resolve(part.handle);
    if (!instance || part.removing || !visual::Owns(instance)) return;
    Function<void (__thiscall*)(uintptr_t)>(0x2fee00)(Hierarchy(Address(instance)));
    visual::Retire(instance);
    part.removing = true;
}

bool Make(Part& part, const coop::GearEntry& entry, uintptr_t model, int streamId) {
    Vector position{};
    Read(model, position);
    void* instance = visual::Spawn(reinterpret_cast<void*>(uintptr_t(loads::Object(entry.object))), entry.model, position, 0, streamId);
    if (!instance) return false;
    visual::Init(instance, nullptr);
    visual::SetSolid(instance, false);
    // The engine hangs it on without looking whether it has one.
    const bool fit = Function<uintptr_t (__thiscall*)(uintptr_t)>(0x2f4810)(Address(instance)) && Hierarchy(Address(instance));
    if (!fit || !g_drawTable.Install(instance, &BeforeDraw, &Draw)) { visual::Retire(instance); return false; }
    part = {};
    part.handle = visual::Handle(instance);
    return true;
}

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {0x2f49f0, "\x8b\x51\x50\x8b\x49\x54\x8b\xc1\x83\xc8\x00", 11},
        {0x2f9140, "\x55\x8b\xec\x8b\x55\x08\x56\x8b\xf1\x39\x96\x90", 12},
        {0x2fee00, "\x55\x8b\xec\x51\x53\x56\x8b\xf1\x8b\x9e\x90\x00\x00\x00", 14},
        {0x2f99f0, "\x53\x8b\xdc\x83\xec\x08\x83\xe4\xf0\x83\xc4\x04\x55\x8b\x6b\x04", 16},
    };
    return hair::Matches(base) && SameBytes(base, signatures);
}

bool Own(coop::GearEvent& out) {
    out = {};
    const uintptr_t lara = LaraInstance();
    if (!lara) return false;
    uintptr_t things[coop::kGearMax];
    const auto add = [&](uintptr_t holder, uint8_t on) {
        EachChild(holder, [&](uintptr_t child, uintptr_t link) {
            if (out.count == coop::kGearMax || !Seen(child, link, out.entries[out.count])) return;
            out.entries[out.count].on = on;
            things[out.count++] = child;
        });
    };
    add(lara, 0);
    for (uint32_t i = 0; i < out.count; ++i) add(things[i], uint8_t(i + 1));
    if (out.count < coop::kGearMax) out.entries[out.count] = {};
    return true;
}

void Hang(int slot, void* model, const coop::GearEvent& told, int streamId, uint32_t now) {
    auto& parts = g_parts[slot];
    bool there[coop::kGearMax]{};
    uintptr_t made[coop::kGearMax]{};  // by entry
    for (Part& part : parts) {
        void* instance = visual::Resolve(part.handle);
        if (!instance) { part = {}; continue; }
        if (part.removing) continue;
        int found = -1;
        for (uint32_t i = 0; i < told.count && found < 0; ++i) if (!there[i] && SameThing(told.entries[i], part.entry)) found = int(i);
        if (found < 0 || (Get<uint16_t>(Address(instance) + 0x5e) & kRemoving)) { PutAway(part); continue; }
        there[found] = true;
        made[found] = Address(instance);
        part.entry.hidden = told.entries[found].hidden;
        g_loads.Ask(part.entry.object, now);
        memcpy(reinterpret_cast<void*>(Mesh(Address(instance)) + 0x20), &part.entry.hidden, sizeof part.entry.hidden);
        KeepFromSave(Address(instance));
    }
    // Once all are known: one may hang on another that comes later in the list of parts.
    uint32_t hairMesh = 0;
    for (Part& part : parts) for (uint32_t i = 0; i < told.count; ++i) {
        if (!part.handle || part.removing || made[i] != Address(visual::Resolve(part.handle))) continue;
        const coop::GearEntry& entry = told.entries[i];
        const uintptr_t holder = entry.on ? made[entry.on - 1] : Address(model), link = Hierarchy(made[i]);
        if (!holder) { PutAway(part); break; }
        if (!HasPlace(holder, entry.atKind, entry.at) || !HasPlace(made[i], entry.byKind, entry.by)) break;
        if (const uint32_t mesh = RenderMesh(Drawable(made[i])); !hairMesh && mesh && hair::Of(mesh)) {
            hairMesh = mesh;
            hair::Prepare(slot, entry.object, mesh, now);
        }
        if (Get<uint32_t>(link + 0x94) != holder || part.entry.at != entry.at || part.entry.atKind != entry.atKind || part.entry.by != entry.by ||
            part.entry.byKind != entry.byKind)
            Function<void (__thiscall*)(uintptr_t, uintptr_t, int, int, int, int)>(0x2f9140)(link, holder, int(entry.atKind), int16_t(entry.at), int(entry.byKind),
                                                                                           int16_t(entry.by));
        part.entry = entry;
        break;
    }
    g_hairMesh[slot] = hairMesh;
    for (uint32_t i = 0; i < told.count; ++i) {
        const coop::GearEntry& entry = told.entries[i];
        if (there[i] || !KnownObject(entry.object) || (entry.on && !made[entry.on - 1])) continue;
        if (g_loads.Holds(entry.object) || costumes::HasRoom(now)) g_loads.Ask(entry.object, now);
        if (!g_loads.Ready(entry.object) || !loads::MeshOf(entry.object, entry.model) || !Harmless(loads::Object(entry.object))) continue;
        auto& tries = g_tries[slot][i];
        if (tries.object != entry.object) tries = {entry.object, {}};
        if (!tries.retry.Due(now)) continue;
        Part* part = nullptr;
        for (Part& p : parts) if (!p.handle) { part = &p; break; }
        if (!part) return;
        if (!Make(*part, entry, Address(model), streamId)) {
            tries.retry.Failed(now);
            Log("gear: object %u could not be made", entry.object);
            continue;
        }
        tries.retry.Worked();
        part->entry = entry;
        part->entry.at = 0xffff;  // hung on at the next turn
        Log("gear: friend %d has object %u, at %u %u by %u %u, hidden %08x%08x", slot, entry.object, unsigned(entry.atKind), entry.at, unsigned(entry.byKind),
            entry.by, unsigned(entry.hidden >> 32), unsigned(entry.hidden));
    }
}

uint64_t HiddenBy(int slot) {
    g_simulated[slot] = hair::Simulated() && hair::Has(slot, g_hairMesh[slot]);
    return g_simulated[slot] ? kPlainHair : kStrandsScalp;
}

void Clear(int slot) {
    g_hairMesh[slot] = 0;
    for (Part& part : g_parts[slot]) PutAway(part);
}

void Tick(uint32_t now) { g_loads.Follow(now); hair::Tick(now); }

#ifdef TRCOOP_AUTOTEST
namespace {
bool Fresh(const Part& part) { return part.handle && GetTickCount() - part.drawnAt < 300; }
}
int Drawn(int slot) {
    int count = 0;
    for (const Part& part : g_parts[slot]) count += Fresh(part);
    return count;
}
float Off(int slot) {
    const uintptr_t lara = LaraInstance();
    animation::Rig own;
    if (!lara || !Rig(lara, own)) return NAN;
    float worst = NAN;
    EachChild(lara, [&](uintptr_t child, uintptr_t link) {
        coop::GearEntry entry;
        if (!Seen(child, link, entry) || (Get<uint8_t>(Drawable(child) + 0xee) & (kInView | kRendered)) != (kInView | kRendered)) return;
        for (const Part& part : g_parts[slot]) {
            float apart[animation::kMaxBones];
            if (!SameThing(part.entry, entry) || !Fresh(part) || !part.bones || Apart(child, own, apart) != part.bones) continue;
            for (int i = 0; i < part.bones; ++i) worst = fmaxf(worst, fabsf(apart[i] - part.apart[i]));
        }
    });
    return worst;
}
#endif

}  // namespace attachments

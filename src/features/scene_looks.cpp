#include "features/scene_looks.h"

#include <math.h>
#include <string.h>

#include "engine/engine.h"
#include "features/costumes.h"
#include "features/forced_scene.h"
#include "features/lara_clothes.h"
#include "features/scene_materials.h"
#include "features/scene_models.h"
#include "platform/log.h"

namespace scene_looks {
namespace {

using namespace engine;
using coop::LookEntry;

struct Lent {
    uint64_t handle;  // of the instance; 0: free
    uint32_t at;      // address of its mask
    coop::LookLoan loan;
} g_lent[coop::kLookMax];

struct SkinLent {
    uint64_t handle;  // of the instance; 0: free
    uint8_t own[2], lent[2];
} g_skins[coop::kLookMax];
coop::SkinLoan g_laraSkin;
uint64_t g_lara;  // whose skin that is
coop::CostumeEvent g_theirs;  // what the acting friend's Lara wears
coop::SwapsEvent g_heardSwaps, g_shownSwaps, g_sentSwaps;

coop::LooksEvent g_heard, g_shown, g_sent;  // g_shown: of the scene that runs here
uint32_t g_noted;  // a bit per entry of g_shown that was found not to fit
bool g_laraNoted;

uintptr_t Drawable(uintptr_t instance) { return Base() + 0xc825d0 + Get<uint32_t>(instance + 0x50) * 0x110; }
// The mask that counts for drawing: a script can put one in place of the mesh's own.
uintptr_t MaskOf(uintptr_t instance) {
    const uint32_t index = Get<uint32_t>(instance + 0x50);
    if (index >= kInstanceMax || !Get<uint32_t>(instance + 0x54)) return 0;
    const uintptr_t drawable = Drawable(instance);
    return Get<uint8_t>(drawable + 0x4c) ? drawable + 0x50 : Base() + 0xdd6490 + index * 0x40 + 0x20;
}
int Bones(uintptr_t instance, float (*out)[4]) {
    const uintptr_t drawable = Drawable(instance);
    const uint32_t bones = Get<uint16_t>(drawable + 0x38), values = Get<uint32_t>(drawable + 0x3c);
    return bones && bones <= coop::kSkinBones && ReadBytes(nullptr, values, out, bones * 16) ? int(bones) : 0;
}
void SetBones(uintptr_t instance, float (*values)[4], int bones) {
    constexpr uint32_t kFirstTwo = 3;  // the scene itself writes the other two
    Function<void (__thiscall*)(uintptr_t, float (*)[4], uint32_t, uint32_t)>(0x2fd910)(Drawable(instance), values, kFirstTwo, uint32_t(bones));
}
uint8_t Byte(float value) { return uint8_t(fminf(fmaxf(value, 0.f), 1.f) * 255.f + .5f); }
alignas(16) float g_bones[coop::kSkinBones][4];
// False when the bones differ. A mesh that never had any dirt has no values at all.
bool EvenSkin(uintptr_t instance, uint8_t out[2]) {
    const int bones = Bones(instance, g_bones);
    out[0] = out[1] = 0;
    for (int i = 0; i < bones; ++i)
        for (int k = 0; k < 2; ++k) {
            const uint8_t value = Byte(g_bones[i][k]);
            if (i && value != out[k]) { out[0] = out[1] = 0; return false; }
            out[k] = value;
        }
    return true;
}
void SetEvenSkin(uintptr_t instance, const uint8_t skin[2]) {
    for (auto& bone : g_bones) for (int k = 0; k < 2; ++k) bone[k] = float(skin[k]) / 255.f;
    SetBones(instance, g_bones, int(coop::kSkinBones));
}
bool ReadLook(uintptr_t instance, int id, LookEntry& out) {
    const uintptr_t mask = instance ? MaskOf(instance) : 0;
    const int object = Get<int>(Get<uint32_t>(instance + 0x40) + 0xc);
    const int model = Get<int8_t>(Base() + 0xdd6490 + Get<uint32_t>(instance + 0x50) * 0x40 + 0x15);
    if (!mask || object <= 0 || object > 0xffff || model < 0) return false;
    out = {uint32_t(id), uint16_t(object), uint16_t(model), Get<uint64_t>(mask), {}, 0, {}};
    out.evenSkin = EvenSkin(instance, out.skin);
    return true;
}
bool ReadLara(LookEntry& out, bool* sceneVersion) {
    const uintptr_t lara = LaraInstance(), mask = lara ? MaskOf(lara) : 0;
    const uint32_t object = mask ? costumes::WornObject(sceneVersion) : 0;
    if (!object) return false;
    out = {coop::kLaraLook, uint16_t(object), 0, Get<uint64_t>(mask), {}, 0, {}};
    return true;
}
// For a section of a prop the engine writes the mesh's own mask into the save, where a lent one would stay.
bool SavesMask(uintptr_t instance) {
    const uintptr_t data = Get<uint32_t>(instance + 0xa8), extra = data ? Get<uint32_t>(data + 0x14) : 0;
    return extra && Get<uint32_t>(extra + 0x4c) == 0xf0012345 && !Get<uint8_t>(Drawable(instance) + 0x4c);
}
// The actor of the scene, or before its first frame the object that will be it. Not Lara and what she holds.
uintptr_t ActorOf(uintptr_t handler, int index, int* id) {
    *id = Get<int>(Get<uint32_t>(handler + 0x68) + uint32_t(index) * 0xc0);
    if (*id < 0) return 0;
    const uintptr_t playing = scene_models::Playing(handler, index);
    return playing ? playing : FindInstance(uint32_t(*id));
}

void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, bool again) {
    const uintptr_t handler = forced::Current(key);
    if (!handler || !Get<uint8_t>(handler + 0xf8)) return;
    coop::LooksEvent now{};
    now.unit = key.unit;
    now.cine = key.cine;
    coop::SwapsEvent swaps{key.unit, key.cine, 0, 0, {}};
    bool sceneVersion = false;
    if (ReadLara(now.entries[0], &sceneVersion)) { now.count = 1; scene_materials::Collect(LaraInstance(), coop::kLaraLook, swaps); }
    now.sceneVersion = sceneVersion;
    for (int i = 0, id; i < Get<int>(handler + 0x64) && now.count < coop::kLookMax; ++i)
        if (const uintptr_t actor = ActorOf(handler, i, &id); actor && ReadLook(actor, id, now.entries[now.count])) {
            ++now.count;
            scene_materials::Collect(actor, uint32_t(id), swaps);
        }
    // Again for a friend who follows only now.
    if (again ? swaps.count || g_sentSwaps.count : (swaps.count || g_sentSwaps.count) && memcmp(&swaps, &g_sentSwaps, sizeof swaps)) {
        g_sentSwaps = swaps;
        coop::EventMessage m{};
        m.type = coop::EventType::swaps;
        m.swaps = swaps;
        world.SendToAll(peers, m);
    }
    if (!now.count || (!again && !memcmp(&now, &g_sent, sizeof now))) return;
    g_sent = now;
    coop::EventMessage m{};
    m.type = coop::EventType::looks;
    m.looks = now;
    world.SendToAll(peers, m);
}

void Lend(uintptr_t instance, const LookEntry& theirs) {
    const uint64_t handle = Get<uint64_t>(instance + 0xc8);
    const uint32_t at = uint32_t(MaskOf(instance));
    Lent* use = nullptr;
    for (auto& l : g_lent) if (l.handle == handle && l.at == at) use = &l;
    for (auto& l : g_lent) if (!use && !l.handle) use = &l;
    if (!use) return;
    if (!use->handle) *use = {handle, at, {}};
    uint64_t& mask = *reinterpret_cast<uint64_t*>(uintptr_t(at));
    if (mask == theirs.hidden) return;
    Log("scenes: actor %u hides draw groups %016llx as the acting player sees it, was %016llx", theirs.id, theirs.hidden, mask);
    mask = use->loan.Lend(mask, theirs.hidden);
}
void LendSkin(uintptr_t instance, const LookEntry& theirs) {
    uint8_t now[2];
    if (!theirs.evenSkin || !EvenSkin(instance, now) || !memcmp(now, theirs.skin, 2)) return;
    const uint64_t handle = Get<uint64_t>(instance + 0xc8);
    SkinLent* use = nullptr;
    for (auto& s : g_skins) if (s.handle == handle) use = &s;
    for (auto& s : g_skins) if (!use && !s.handle) use = &s;
    if (!use) return;
    if (!use->handle || memcmp(now, use->lent, 2)) memcpy(use->own, now, 2);
    use->handle = handle;
    memcpy(use->lent, theirs.skin, 2);
    SetEvenSkin(instance, theirs.skin);
    Log("scenes: actor %u is as dirty or bloody as in the acting player's game: %u %u", theirs.id, theirs.skin[0], theirs.skin[1]);
}
bool Alive(uint64_t handle) {
    const uint32_t slot = uint32_t(handle);
    return handle && slot < kInstanceMax && Get<uint64_t>(Base() + kInstancePool + slot * kInstanceStride + 0xc8) == handle;
}
void ReturnSkins() {
    for (auto& s : g_skins) {
        const uintptr_t instance = Base() + kInstancePool + uint32_t(s.handle) * kInstanceStride;
        uint8_t now[2];
        if (Alive(s.handle) && EvenSkin(instance, now) && !memcmp(now, s.lent, 2)) SetEvenSkin(instance, s.own);
        s = {};
    }
    if (!g_laraSkin.active()) return;
    const uintptr_t lara = LaraInstance();
    const int bones = lara && Get<uint64_t>(lara + 0xc8) == g_lara ? Bones(lara, g_bones) : 0;
    g_laraSkin.Return(g_bones, bones);
    if (bones) SetBones(lara, g_bones, bones);
    Log("scenes: her own dirt and blood are back");
}
void ShowLara() {
    const uintptr_t lara = LaraInstance();
    if (!lara) return;
    const uint64_t handle = Get<uint64_t>(lara + 0xc8);
    if (g_laraSkin.active() && g_lara != handle) g_laraSkin = {};
    const int bones = g_theirs.object ? Bones(lara, g_bones) : 0;
    if (bones) {
        if (!g_laraSkin.active()) Log("scenes: she has the dirt and blood of the acting player");
        g_lara = handle;
        g_laraSkin.Lend(g_bones, bones, g_theirs.skin);
        SetBones(lara, g_bones, bones);
    }
    LookEntry own;
    bool sceneVersion;
    static const coop::SwapsEvent kNone{};
    const LookEntry* theirs = nullptr;
    for (uint32_t k = 0; k < g_shown.count; ++k) if (g_shown.entries[k].id == coop::kLaraLook) theirs = &g_shown.entries[k];
    if (!theirs || !ReadLara(own, &sceneVersion)) return;
    const bool same = own.object == theirs->object;
    if (same) Lend(lara, *theirs);
    else if (!g_laraNoted) { g_laraNoted = true; Log("scenes: she keeps her hidden parts and materials: object %u here, %u there", own.object, theirs->object); }
    scene_materials::Show(lara, coop::kLaraLook, same ? g_shownSwaps : kNone);
}
void ReturnAll() {
    scene_materials::ReturnAll();
    for (auto& l : g_lent) {
        if (!l.handle) continue;
        const uint32_t slot = uint32_t(l.handle);
        if (l.loan.lent() && Alive(l.handle)) {
            uint64_t& mask = *reinterpret_cast<uint64_t*>(uintptr_t(l.at));
            mask = l.loan.Own(mask);
            Log("scenes: the actor in slot %u hides its own draw groups %016llx again", slot, mask);
        }
        l = {};
    }
}
bool MovesLara(uintptr_t handler) { return Function<bool (__thiscall*)(uintptr_t)>(0x115be0)(handler); }
void Show(uintptr_t handler) {
    // In a scene without her she walks about as her own.
    if (MovesLara(handler)) ShowLara();
    for (int i = 0, id; i < Get<int>(handler + 0x64) && i < 32; ++i) {
        const uintptr_t actor = ActorOf(handler, i, &id);
        if (actor) scene_materials::Show(actor, uint32_t(id), g_shownSwaps);
        for (uint32_t k = 0; id >= 0 && k < g_shown.count; ++k) {
            const LookEntry& theirs = g_shown.entries[k];
            if (theirs.id != uint32_t(id)) continue;
            LookEntry own;
            const char* why = !actor || !ReadLook(actor, id, own) ? "not here"
                              : own.object != theirs.object || own.model != theirs.model ? "another mesh here"
                              : own.hidden != theirs.hidden && SavesMask(actor) ? "a prop the save remembers" : nullptr;
            if (!why) { Lend(actor, theirs); LendSkin(actor, theirs); }
            else if (!(g_noted >> k & 1) && !Get<uint8_t>(handler + 0x38)) {
                g_noted |= 1u << k;
                Log("scenes: actor %d keeps its look, it is %s", id, why);
            }
        }
    }
}

}  // namespace

void Receive(const coop::LooksEvent& looks) {
    g_heard = looks;
}
void Receive(const coop::SwapsEvent& swaps) { g_heardSwaps = swaps; }
void ForgetFriends() { g_heard = {}; g_heardSwaps = {}; }
bool LaraLends() { return g_laraSkin.active(); }
void GiveBack() {
    ReturnAll();
    g_shown = {};
    g_shownSwaps = {};
    g_theirs = {};
}

void Update(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again, uint64_t follows) {
    if (acted) Send(world, peers, *acted, again);
    else { g_sent = {}; g_sentSwaps = {}; }
    if (g_heard.count && forced::Playing({g_heard.unit, g_heard.cine}) && memcmp(&g_shown, &g_heard, sizeof g_heard)) {
        g_shown = g_heard;
        g_noted = 0;
        g_laraNoted = false;
    }
    if (g_shown.count && g_heardSwaps.unit == g_shown.unit && g_heardSwaps.cine == g_shown.cine) g_shownSwaps = g_heardSwaps;
    for (int i = 0; follows && i < coop::kMaxPeers; ++i)
        if (peers.at(i).peer() == follows && world.costume(i).object) g_theirs = world.costume(i);
    const uintptr_t handler = g_shown.count ? forced::Playing({g_shown.unit, g_shown.cine}) : 0;
    if (!handler) GiveBack();
    // Before the rest: another mesh has none of the swaps.
    clothes::Update(handler && MovesLara(handler) && g_theirs.object ? &g_theirs : nullptr, g_shown.sceneVersion != 0, GetTickCount());
    if (handler) Show(handler);
    else if (!clothes::Lent()) ReturnSkins();  // onto her own mesh
}

#ifdef TRCOOP_AUTOTEST
int Lent() {
    int lent = 0;
    for (const auto& l : g_lent) lent += l.handle && l.loan.lent();
    return lent;
}
uintptr_t Actor(uint32_t wanted) {
    const uintptr_t handler = SceneRuns() ? SceneHandler() : 0;
    for (int i = 0, id; handler && i < Get<int>(handler + 0x64) && i < 32; ++i)
        if (const uintptr_t actor = ActorOf(handler, i, &id); id >= 0 && uint32_t(id) == wanted) return actor;
    return 0;
}
double Dirt(uintptr_t instance) {
    static float values[coop::kSkinBones][4];
    const int bones = instance ? Bones(instance, values) : 0;
    double sum = 0;
    for (int i = 0; i < bones; ++i) sum += values[i][0];
    return bones ? sum * 100 / bones : 0;
}
uint64_t Hidden(uintptr_t instance) { return instance ? Get<uint64_t>(MaskOf(instance)) : 0; }
#endif

}  // namespace scene_looks

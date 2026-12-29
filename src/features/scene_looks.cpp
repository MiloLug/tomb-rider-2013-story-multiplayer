#include "features/scene_looks.h"

#include <math.h>
#include <string.h>

#include "core/costume.h"
#include "engine/engine.h"
#include "features/costumes.h"
#include "features/drawn_parts.h"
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
    uint32_t bones;
    coop::SkinLoan loan;
} g_skins[coop::kLookMax];
struct ToldSkin { coop::SkinEvent skin; uint32_t at; };  // bones 0: free
ToldSkin g_heardSkins[coop::kLookMax], g_sentSkins[coop::kLookMax];
struct { uint64_t handle; float own[4][4]; } g_colours[coop::kLookMax];  // handle 0: free
coop::SkinLoan g_laraSkin;
uint64_t g_lara;  // whose skin that is
struct { uint64_t handle, hidden; } g_laraHid;  // as the scene began: its scripts and animations change it here too; handle 0: none
coop::CostumeEvent g_theirs;  // what the acting friend's Lara wears
coop::SceneQueue<coop::CostumeEvent> g_costumes;
coop::SceneKey g_acted;
bool g_acts;
coop::SceneQueue<coop::SwapsEvent> g_heardSwaps;
coop::SwapsEvent g_shownSwaps, g_sentSwaps;

coop::SceneQueue<coop::LooksEvent> g_heard;
coop::LooksEvent g_shown, g_sent;  // g_shown: of the scene that runs here
uint32_t g_noted;  // a bit per entry of g_shown that was found not to fit
bool g_laraNoted;

// The mask that counts for drawing: a script can put one in place of the mesh's own.
uintptr_t MaskOf(uintptr_t instance) {
    if (Get<uint32_t>(instance + 0x50) >= at::kInstanceMax || !Get<uint32_t>(instance + 0x54)) return 0;
    const uintptr_t drawable = DrawableEntry(instance);
    return Get<uint8_t>(drawable + 0x4c) ? drawable + 0x50 : MeshEntry(instance) + 0x20;
}
constexpr uintptr_t kColours = 0x60;  // of a drawable
constexpr float kColourOne = 4096;
int Bones(uintptr_t instance, float (*out)[4]) {
    const uintptr_t drawable = DrawableEntry(instance);
    const uint32_t bones = Get<uint16_t>(drawable + 0x38), values = Get<uint32_t>(drawable + 0x3c);
    return bones && bones <= coop::kSkinBones && ReadBytes(nullptr, values, out, bones * 16) ? int(bones) : 0;
}
void SetBones(uintptr_t instance, float (*values)[4], int bones) {
    constexpr uint32_t kFirstTwo = 3;  // the scene itself writes the other two
    fn::SetBoneValues(DrawableEntry(instance), values, kFirstTwo, uint32_t(bones));
}
alignas(16) float g_bones[coop::kSkinBones][4];
// False when the bones differ. A mesh that never had any dirt has no values at all.
bool EvenSkin(uintptr_t instance, uint8_t out[2]) {
    const int bones = Bones(instance, g_bones);
    out[0] = out[1] = 0;
    for (int i = 0; i < bones; ++i)
        for (int k = 0; k < 2; ++k) {
            const uint8_t value = costume::SkinByte(g_bones[i][k]);
            if (i && value != out[k]) { out[0] = out[1] = 0; return false; }
            out[k] = value;
        }
    return true;
}
ToldSkin* SkinOf(ToldSkin (&list)[coop::kLookMax], uint32_t unit, uint32_t cine, uint32_t id) {
    for (ToldSkin& t : list) if (t.skin.bones && t.skin.unit == unit && t.skin.cine == cine && t.skin.id == id) return &t;
    return nullptr;
}
// That one, a free one, or one of another scene; the next scene is told while the one before still shows.
ToldSkin* PlaceOf(ToldSkin (&list)[coop::kLookMax], uint32_t unit, uint32_t cine, uint32_t id) {
    ToldSkin* use = SkinOf(list, unit, cine, id);
    for (ToldSkin& t : list) if (!use && !t.skin.bones) use = &t;
    for (ToldSkin& t : list) if (!use && !(t.skin.unit == unit && t.skin.cine == cine)) use = &t;
    if (use && use->skin.bones && !(use->skin.unit == unit && use->skin.cine == cine)) use->skin.bones = 0;
    return use;
}
bool ReadLook(uintptr_t instance, int id, LookEntry& out) {
    const uintptr_t mask = instance ? MaskOf(instance) : 0;
    const int object = int(ObjectNumber(instance));
    const int model = Get<int8_t>(MeshEntry(instance) + 0x15);
    if (!mask || object <= 0 || object > 0xffff || model < 0) return false;
    out = {uint32_t(id), uint16_t(object), uint16_t(model), Get<uint64_t>(mask), {}, 0, 0, {}, {}};
    out.evenSkin = EvenSkin(instance, out.skin);
    out.coloured = Colours(instance, out.colours);
    return true;
}
bool ReadLara(LookEntry& out, bool* sceneVersion) {
    const uintptr_t lara = LaraInstance(), mask = lara ? MaskOf(lara) : 0;
    const uint32_t object = mask ? costumes::WornObject(sceneVersion) : 0;
    if (!object) return false;
    out = {coop::kLaraLook, uint16_t(object), 0, Get<uint64_t>(mask), {}, 0, 0, {}, {}};
    return true;
}
// For a section of a prop the engine writes the mesh's own mask into the save, so a lent one counts only while it is drawn.
bool SavesMask(uintptr_t instance) {
    const uintptr_t data = Get<uint32_t>(instance + 0xa8), extra = data ? Get<uint32_t>(data + 0x14) : 0;
    return extra && Get<uint32_t>(extra + 0x4c) == 0xf0012345 && !Get<uint8_t>(DrawableEntry(instance) + 0x4c);
}
// Called after ReadLook has found the skin uneven, so g_bones holds it.
void SendSkin(coop::World& world, const coop::Peers& peers, coop::SceneKey key, uintptr_t instance, const LookEntry& look, bool again) {
    ToldSkin* told = PlaceOf(g_sentSkins, key.unit, key.cine, look.id);
    const int bones = Bones(instance, g_bones);
    if (!told || !bones) return;
    static coop::EventMessage m;
    m = {};
    m.type = coop::EventType::skin;
    m.skin = {key.unit, key.cine, look.id, look.object, uint16_t(bones), {}};
    for (int i = 0; i < bones; ++i) for (int k = 0; k < 2; ++k) m.skin.skin[i][k] = costume::SkinByte(g_bones[i][k]);
    const uint32_t now = GetTickCount();
    if (told->skin.bones && !again && (now - told->at < coop::kSkinEveryMs || !memcmp(&told->skin, &m.skin, sizeof m.skin))) return;
    if (!told->skin.bones) Log("scenes: actor %u is unevenly dirty or bloody, and the friends are told", look.id);
    *told = {m.skin, now};
    world.SendToAll(peers, m);
}
void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, bool again) {
    const uintptr_t handler = forced::Current(key);
    if (!SceneIsRead(handler)) return;
    coop::LooksEvent now{};
    now.unit = key.unit;
    now.cine = key.cine;
    now.frame = uint32_t(SceneFrame(handler) > 0 ? SceneFrame(handler) : 0);
    coop::SwapsEvent swaps{key.unit, key.cine, 0, now.frame, {}};
    bool sceneVersion = false;
    if (ReadLara(now.entries[0], &sceneVersion)) { now.count = 1; scene_materials::Collect(LaraInstance(), coop::kLaraLook, swaps); }
    now.sceneVersion = sceneVersion;
    for (int i = 0, id; i < ActorCount(handler) && now.count < coop::kLookMax; ++i)
        if (const uintptr_t actor = scene_models::ActorOf(handler, i, &id); actor && ReadLook(actor, id, now.entries[now.count])) {
            const LookEntry& look = now.entries[now.count++];
            if (!look.evenSkin) SendSkin(world, peers, key, actor, look, again);
            else if (ToldSkin* told = SkinOf(g_sentSkins, key.unit, key.cine, look.id)) told->skin.bones = 0;
            scene_materials::Collect(actor, uint32_t(id), swaps);
        }
    // Again for a friend who follows only now.
    if (again ? swaps.count || g_sentSwaps.count : !coop::SameList(swaps, g_sentSwaps)) {
        g_sentSwaps = swaps;
        coop::EventMessage m{};
        m.type = coop::EventType::swaps;
        m.swaps = swaps;
        world.SendToAll(peers, m);
    }
    if (!now.count || (!again && coop::SameList(now, g_sent))) return;
    g_sent = now;
    coop::EventMessage m{};
    m.type = coop::EventType::looks;
    m.looks = now;
    world.SendToAll(peers, m);
}

// The mesh has the lent mask while `draw` runs.
void LendDrawn(uintptr_t instance, const LookEntry& own, const LookEntry& theirs) {
    if (drawn_parts::Lend(drawn_parts::Whose::actor, instance, theirs.hidden))
        Log("scenes: actor %u is drawn without the groups %016llx as the acting player sees it, its own are %016llx", theirs.id, theirs.hidden, own.hidden);
}
void Lend(uintptr_t instance, const LookEntry& theirs) {
    const uint64_t handle = PoolKey(instance);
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
    const ToldSkin* told = theirs.evenSkin ? nullptr : SkinOf(g_heardSkins, g_shown.unit, g_shown.cine, theirs.id);
    if (!theirs.evenSkin && (!told || !told->skin.bones || told->skin.object != theirs.object)) return;
    // A mesh that never had any dirt has no values and tells no number of bones; both come with the first ones written.
    if (!Bones(instance, g_bones)) {
        if (theirs.evenSkin && !theirs.skin[0] && !theirs.skin[1]) return;
        memset(g_bones, 0, sizeof g_bones);
        SetBones(instance, g_bones, int(coop::kSkinBones));
    }
    const uint32_t bones = uint32_t(Bones(instance, g_bones));
    if (!bones || (told && told->skin.bones != bones)) return;
    static uint8_t wanted[coop::kSkinBones][2];
    for (uint32_t i = 0; i < bones; ++i) memcpy(wanted[i], told ? told->skin.skin[i] : theirs.skin, 2);
    bool same = true;
    for (uint32_t i = 0; i < bones; ++i) for (int k = 0; k < 2; ++k) same &= costume::SkinByte(g_bones[i][k]) == wanted[i][k];
    if (same) return;
    const uint64_t handle = PoolKey(instance);
    SkinLent* use = nullptr;
    for (auto& s : g_skins) if (s.handle == handle) use = &s;
    for (auto& s : g_skins) if (!use && !s.handle) use = &s;
    if (!use) return;
    use->handle = handle;
    use->bones = bones;
    use->loan.Lend(g_bones, int(bones), wanted);
    SetBones(instance, g_bones, int(bones));
    Log("scenes: actor %u is as dirty or bloody as in the acting player's game: %u %u%s", theirs.id, wanted[0][0], wanted[0][1], told ? " and by bone" : "");
}
void LendColours(uintptr_t instance, const LookEntry& own, const LookEntry& theirs) {
    if (!own.coloured || !theirs.coloured || !memcmp(own.colours, theirs.colours, sizeof own.colours)) return;
    const uint64_t handle = PoolKey(instance);
    const uintptr_t drawable = DrawableEntry(instance);
    int use = -1;
    for (int i = 0; i < int(coop::kLookMax); ++i) if (g_colours[i].handle == handle || (use < 0 && !g_colours[i].handle)) { use = i; if (g_colours[i].handle) break; }
    alignas(16) float colours[4][4];
    if (use < 0 || !ReadBytes(nullptr, uint32_t(drawable + kColours), colours, sizeof colours)) return;
    if (!g_colours[use].handle) { g_colours[use].handle = handle; memcpy(g_colours[use].own, colours, sizeof colours); }
    Wear(instance, Get<uint64_t>(drawable + 0x50), theirs.colours);
    Log("scenes: actor %u wears the colours of the acting player's game", theirs.id);
}
void ReturnSkins() {
    for (auto& s : g_skins) {
        const uintptr_t instance = InstanceOf(s.handle);
        const int bones = instance ? Bones(instance, g_bones) : 0;
        if (bones && uint32_t(bones) == s.bones) {
            s.loan.Return(g_bones, bones);
            SetBones(instance, g_bones, bones);
        }
        s.handle = 0;
        s.loan.Drop();
    }
    if (g_laraHid.handle) {
        const uintptr_t lara = LaraInstance(), mask = lara && PoolKey(lara) == g_laraHid.handle ? MaskOf(lara) : 0;
        if (mask && Get<uint64_t>(mask) != g_laraHid.hidden) {
            Log("scenes: she hides her own draw groups %016llx again, was %016llx", g_laraHid.hidden, Get<uint64_t>(mask));
            *reinterpret_cast<uint64_t*>(mask) = g_laraHid.hidden;
        }
        g_laraHid = {};
    }
    if (!g_laraSkin.active()) return;
    const uintptr_t lara = LaraInstance();
    const int bones = lara && PoolKey(lara) == g_lara ? Bones(lara, g_bones) : 0;
    g_laraSkin.Return(g_bones, bones);
    if (bones) SetBones(lara, g_bones, bones);
    Log("scenes: her own dirt and blood are back");
}
void ShowLara() {
    const uintptr_t lara = LaraInstance();
    if (!lara) return;
    const uint64_t handle = PoolKey(lara);
    if (g_laraSkin.active() && g_lara != handle) g_laraSkin = {};
    if (const uintptr_t mask = MaskOf(lara); mask && g_laraHid.handle != handle) g_laraHid = {handle, Get<uint64_t>(mask)};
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
    scene_materials::Show(lara, coop::kLaraLook, same ? g_shownSwaps : kNone, same && g_shownSwaps.unit);
}
void ReturnAll() {
    scene_materials::ReturnAll();
    for (auto& c : g_colours) {
        const uintptr_t instance = InstanceOf(c.handle), drawable = instance ? DrawableEntry(instance) : 0;
        if (drawable && Get<uint8_t>(drawable + 0x4c)) fn::SetClothes(drawable, true, Get<uint64_t>(drawable + 0x50), c.own);
        c.handle = 0;
    }
    drawn_parts::GiveBackAll(drawn_parts::Whose::actor);
    for (auto& l : g_lent) {
        if (!l.handle) continue;
        const uint32_t slot = uint32_t(l.handle);
        if (l.loan.lent() && InstanceOf(l.handle)) {
            uint64_t& mask = *reinterpret_cast<uint64_t*>(uintptr_t(l.at));
            mask = l.loan.Own(mask);
            Log("scenes: the actor in slot %u hides its own draw groups %016llx again", slot, mask);
        }
        l = {};
    }
}
void Show(uintptr_t handler) {
    // In a scene without her she walks about as her own.
    if (fn::SceneMovesLara(handler)) ShowLara();
    for (int i = 0, id; i < ActorCount(handler) && i < 32; ++i) {
        const uintptr_t actor = scene_models::ActorOf(handler, i, &id);
        bool alike = false;
        for (uint32_t k = 0; id >= 0 && k < g_shown.count; ++k) {
            const LookEntry& theirs = g_shown.entries[k];
            if (theirs.id != uint32_t(id)) continue;
            LookEntry own;
            const char* why = !actor || !ReadLook(actor, id, own) ? "not here"
                              : own.object != theirs.object || own.model != theirs.model ? "another mesh here" : nullptr;
            alike |= actor && ReadLook(actor, id, own) && own.object == theirs.object && own.model == theirs.model;
            if (alike) LendColours(actor, own, theirs);
            if (!why) { if (SavesMask(actor)) LendDrawn(actor, own, theirs); else Lend(actor, theirs); LendSkin(actor, theirs); }
            else if (!(g_noted >> k & 1) && !SceneIsOver(handler)) {
                g_noted |= 1u << k;
                Log("scenes: actor %d keeps its look, it is %s", id, why);
            }
        }
        if (actor) scene_materials::Show(actor, uint32_t(id), g_shownSwaps, alike && g_shownSwaps.unit);
    }
}

}  // namespace

uint64_t HiddenGroups(uintptr_t instance) {
    const uintptr_t mask = MaskOf(instance);
    return mask ? Get<uint64_t>(mask) : 0;
}
uint64_t DrawnWithout(uintptr_t instance) { return drawn_parts::Lends(instance) ? drawn_parts::Hidden(instance) : HiddenGroups(instance); }
void Wear(uintptr_t instance, uint64_t hidden, const uint16_t (&colours)[4][3]) {
    alignas(16) float to[4][4];
    const uintptr_t drawable = DrawableEntry(instance);
    if (!ReadBytes(nullptr, uint32_t(drawable + kColours), to, sizeof to)) return;
    for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) to[i][k] = float(colours[i][k]) / kColourOne;
    fn::SetClothes(drawable, true, hidden, to);
}
bool Colours(uintptr_t instance, uint16_t (&out)[4][3]) {
    float colours[4][4];
    memset(out, 0, sizeof out);
    const uintptr_t drawable = DrawableEntry(instance);
    if (!Get<uint8_t>(drawable + 0x4c) || !ReadBytes(nullptr, uint32_t(drawable + kColours), colours, sizeof colours)) return false;
    for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) out[i][k] = uint16_t(fminf(fmaxf(colours[i][k], 0) * kColourOne + .5f, 65535));
    return true;
}
void Receive(const coop::LooksEvent& looks) {
    g_heard.Add(looks, GetTickCount());
}
void Receive(const coop::SwapsEvent& swaps) { g_heardSwaps.Add(swaps, GetTickCount()); }
void Receive(const coop::SkinEvent& skin) {
    if (ToldSkin* told = PlaceOf(g_heardSkins, skin.unit, skin.cine, skin.id)) *told = {skin, 0};
}
void ForgetFriends() {
    g_heard.Clear();
    g_heardSwaps.Clear();
    g_costumes.Clear();
    for (ToldSkin& t : g_heardSkins) t.skin.bones = 0;
}
template<class Event> static void Name(Event& own) {
    const uintptr_t handler = g_acts ? forced::Current(g_acted) : 0;
    const bool in = SceneIsRead(handler) && fn::SceneMovesLara(handler);
    own.unit = uint16_t(in ? g_acted.unit : 0);
    own.cine = uint16_t(in ? g_acted.cine : 0);
    own.frame = uint32_t(in && SceneFrame(handler) > 0 ? SceneFrame(handler) : 0);
}
void NameScene(coop::CostumeEvent& own) { Name(own); }
void NameScene(coop::GearEvent& own) { Name(own); }
bool LaraLends() { return g_laraSkin.active(); }
void GiveBack() {
    ReturnAll();
    g_shown = {};
    g_shownSwaps = {};
    g_theirs = {};
}

void Update(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again, uint64_t follows) {
    g_acts = acted != nullptr;
    if (acted) g_acted = *acted;
    if (acted) Send(world, peers, *acted, again);
    else { g_sent = {}; g_sentSwaps = {}; }
    // Each look with its frame: a copy that begins late would show a wound before the shot.
    const uintptr_t lent = forced::Playing(forced::Key());
    const int frame = lent && SceneFrame(lent) > 0 ? SceneFrame(lent) : 0;
    const uint32_t tick = GetTickCount();
    const coop::LooksEvent* heard = lent ? g_heard.Soonest(forced::Key(), frame, tick) : nullptr;
    if (heard && heard->count && memcmp(&g_shown, heard, sizeof g_shown)) {
        if (!(coop::SceneKey{heard->unit, heard->cine} == coop::SceneKey{g_shown.unit, g_shown.cine})) g_shownSwaps = {};
        g_shown = *heard;
        g_noted = 0;
        g_laraNoted = false;
    }
    if (const auto* swaps = g_shown.count ? g_heardSwaps.Soonest({g_shown.unit, g_shown.cine}, frame, tick) : nullptr) g_shownSwaps = *swaps;
    for (int i = 0; follows && i < coop::kMaxPeers; ++i)
        if (const auto& worn = world.costume(i); peers.at(i).peer() == follows && worn.object) {
            if (worn.unit) g_costumes.Add(worn, tick);
            // What she gets once the scene is over there must not show before it is over here.
            const coop::CostumeEvent* then = lent ? g_costumes.Soonest(forced::Key(), frame, tick) : nullptr;
            g_theirs = then ? *then : worn;
        }
    const uintptr_t handler = g_shown.count ? forced::Playing({g_shown.unit, g_shown.cine}) : 0;
    if (!handler) GiveBack();
    // Before the rest: another mesh has none of the swaps.
    clothes::Update(handler && fn::SceneMovesLara(handler) && g_theirs.object ? &g_theirs : nullptr, g_shown.sceneVersion != 0, GetTickCount());
    if (handler) { if (frame) Show(handler); }  // the wait before it is her own play
    else if (!clothes::Lent()) ReturnSkins();  // onto her own mesh
}

#ifdef TRCOOP_AUTOTEST
int Lent() {
    int lent = 0;
    for (const auto& l : g_lent) lent += l.handle && l.loan.lent();
    return lent + drawn_parts::Lent(drawn_parts::Whose::actor);
}
uintptr_t Actor(uint32_t wanted) {
    const uintptr_t handler = SceneRuns() ? SceneHandler() : 0;
    return handler ? scene_models::WithId(handler, wanted) : 0;
}
double DirtOf(uintptr_t instance, int bone) {
    alignas(16) static float values[coop::kSkinBones][4];
    return instance && bone < Bones(instance, values) ? double(values[bone][0]) * 100 : 0;
}
void Soil(uintptr_t instance, int bone, float percent) {
    alignas(16) static float values[coop::kSkinBones][4];
    memset(values, 0, sizeof values);
    const int bones = Bones(instance, values);
    values[bone][0] = percent / 100;
    SetBones(instance, values, bones ? bones : int(coop::kSkinBones));
}
double Dirt(uintptr_t instance) {
    alignas(16) static float values[coop::kSkinBones][4];
    const int bones = instance ? Bones(instance, values) : 0;
    double sum = 0;
    for (int i = 0; i < bones; ++i) sum += values[i][0];
    return bones ? sum * 100 / bones : 0;
}
bool Hide(uintptr_t instance, uint64_t groups) {
    const uintptr_t mask = instance ? MaskOf(instance) : 0;
    if (mask) *reinterpret_cast<uint64_t*>(mask) = groups;
    return mask != 0;
}
#endif

}  // namespace scene_looks

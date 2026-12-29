#include "features/level_things.h"

#include <math.h>
#include <string.h>
#include <algorithm>
#include <utility>

#include "core/animation_capture.h"
#include "core/poses.h"
#include "engine/engine.h"
#include "features/attachments.h"
#include "features/bystanders.h"
#include "features/costumes.h"
#include "features/drawn_parts.h"
#include "features/forced_scene.h"
#include "features/level_links.h"
#include "features/loads.h"
#include "features/scene_models.h"
#include "features/visual.h"
#include "platform/log.h"

namespace level_things {
namespace {

using namespace engine;
using coop::PartsEvent;
using coop::PlacesEvent;
using coop::ThingsEvent;

constexpr uint32_t kRepeatMs = 200, kEveryMs = 100,  // reading the whole level takes about a millisecond
     kBits = coop::kThingWords * 32, kNone = ~0u;
constexpr uint32_t kMissingMs = 150;  // much of the level comes by itself, as its piece does
constexpr float kStill = 1, kMoved = 50, kApart = 30, kTold = 10;

// What stands in the loaded units, in the order of the message.
struct Placed { uint32_t id, bit; } g_placed[kBits];
uint32_t g_placedCount, g_bits, g_layouts;  // g_layouts: how often the units have changed, and every bit with them
uintptr_t g_intros[kBits], g_groundFlags[kBits];
ThingsEvent g_layout, g_own, g_sent;
uint64_t g_sum;  // of all addresses and ids that the lists below were made from
uint32_t g_others[coop::kThingWords];  // people and the scene's actors
uint8_t g_sections[kBits];             // drawn ones of each thing; 0 when the whole of it is drawn
uint32_t g_astray[coop::kThingWords];  // hung in both games, but on another place
uint32_t g_hung[coop::kThingWords];    // on an actor of a scene: it moves with that
uint32_t g_sentAt;
coop::SceneQueue<ThingsEvent> g_heard;
coop::SceneQueue<PlacesEvent> g_heardPlaces;
coop::SceneQueue<PartsEvent> g_heardParts;
PartsEvent g_ownParts, g_sentParts, g_parts;  // g_parts: theirs, for this frame
coop::OwnChanges g_changes;
PlacesEvent g_sentPlaces, g_places;  // g_places: theirs, for this frame
struct Place { Vector at, turn; };
Place g_filePlaces[kBits];
uint32_t g_ids[kBits];  // 0: nothing placed there
struct Spot { Place now; bool seen; } g_spots[kBits];
uint32_t g_roams[coop::kThingWords];  // what has left its place by itself, to the end of the scene

visual::DrawTable g_undrawn;
struct Hidden { uint64_t handle; uintptr_t drawable; uint32_t bit, id; } g_hidden[512];  // handle 0: free
struct Ground { uintptr_t flags; coop::SwitchLoan hidden; } g_ground[256];             // flags 0: free
struct StandIn { uint64_t handle; uint32_t bit, id; Place place; coop::HungThing link; size_t joints; float shown[coop::kJointMax][16]; } g_standIns[128];                 // handle 0: free
uint32_t g_noted[coop::kThingWords], g_missingAt[kBits];  // g_missingAt: 0 while it is there
loads::Book g_loads("things", true, 20);

constexpr size_t kPosesATime = 12;
constexpr float kBent = 10, kAlike = 5;
constexpr uint32_t kEaseMs = 80, kSwingsMs = 700;
struct Watched { uint32_t bit; coop::PoseWatch pose; uint32_t bentSince; } g_watched[256];
size_t g_watchedCount;
coop::PoseBook g_heardPoses;
uint64_t g_from;  // whose scene shows here
visual::DrawTable g_posed;
uint32_t g_bent[coop::kThingWords];  // drawn in the acting player's pose

bool Has(const uint32_t* bits, uint32_t bit) { return bits[bit / 32] >> (bit % 32) & 1; }
void Set(uint32_t* bits, uint32_t bit) { bits[bit / 32] |= 1u << (bit % 32); }

uintptr_t PlacedIn(uintptr_t unit) { return Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x30); }
uintptr_t GroundIn(uintptr_t unit) { return Get<uint32_t>(Get<uint32_t>(unit + 0xc)); }

uint32_t BitOf(uint32_t id) {
    const Placed* end = g_placed + g_placedCount;
    const Placed* found = std::lower_bound(static_cast<const Placed*>(g_placed), end, id, [](const Placed& p, uint32_t wanted) { return p.id < wanted; });
    return found != end && found->id == id ? found->bit : kNone;
}
void ReadLayout() {
    ThingsEvent layout{};
    uint32_t datas[coop::kUnitMax]{};
    uint32_t words = 0;
    uint64_t sum = 14695981039346656037u;
    const auto add = [&sum](uint32_t value) { sum = (sum ^ value) * 1099511628211u; };
    AnyUnit([&](uintptr_t unit) {
        const uintptr_t placed = PlacedIn(unit);
        const uint32_t id = Get<uint32_t>(unit), objects = placed ? Get<uint32_t>(placed + 0x14) : 0, groups = Get<uint32_t>(GroundIn(unit) + 8);
        if (id > 0xffff || objects > 0xffff || groups > 0xffff) return false;
        const coop::UnitThings u{uint16_t(id), uint16_t(objects), uint16_t(groups), 0};
        if (words + coop::ThingWords(u) > coop::kThingWords) return false;
        words += coop::ThingWords(u);
        datas[layout.count] = Get<uint32_t>(unit + 0xc);
        layout.units[layout.count++] = u;
        // A level that is loaded again can have its data at the old address and the objects elsewhere.
        const uintptr_t list = placed ? Get<uint32_t>(placed + 0x18) : 0, grounds = Get<uint32_t>(GroundIn(unit) + 0xc);
        for (uint32_t k = 0; list && k < objects; ++k) { const uint32_t intro = Get<uint32_t>(list + k * 4); add(intro); add(intro ? Get<uint32_t>(intro + 0x58) : 0); }
        for (uint32_t k = 0; k < groups; ++k) add(Get<uint32_t>(Get<uint32_t>(grounds + k * 4) + 0x30));
        return false;
    });
    if (sum == g_sum && !memcmp(&layout, &g_layout, sizeof layout)) return;
    g_sum = sum;
    g_layout = layout;
    ++g_layouts;
    static Spot spots[kBits];
    static Placed placed[kBits];
    static uint32_t roams[coop::kThingWords];
    const uint32_t had = g_placedCount;
    memcpy(spots, g_spots, sizeof spots);
    memcpy(placed, g_placed, had * sizeof *placed);
    memcpy(roams, g_roams, sizeof roams);
    g_placedCount = 0;
    memset(g_intros, 0, sizeof g_intros);
    memset(g_ids, 0, sizeof g_ids);
    memset(g_groundFlags, 0, sizeof g_groundFlags);
    memset(g_spots, 0, sizeof g_spots);
    memset(g_roams, 0, sizeof g_roams);
    g_watchedCount = 0;
    uint32_t first = 0;
    for (uint32_t i = 0; i < layout.count; ++i) {
        const uintptr_t list = Get<uint32_t>(Get<uint32_t>(datas[i] + 0x30) + 0x18);
        for (uint32_t k = 0; list && k < layout.units[i].placed; ++k) {
            const uintptr_t intro = Get<uint32_t>(list + k * 4);
            g_intros[first + k] = intro;
            Place& file = g_filePlaces[first + k];
            const uint32_t id = intro && engine::Read(intro, file.turn) && engine::Read(intro + 0x10, file.at) ? Get<uint32_t>(intro + 0x58) : 0;
            g_ids[first + k] = id;
            if (id) g_placed[g_placedCount++] = {id, first + k};
        }
        const uint32_t ground = first + (layout.units[i].placed + 31u) / 32 * 32;
        const uintptr_t groups = Get<uint32_t>(Get<uint32_t>(datas[i]) + 0xc);
        for (uint32_t k = 0; k < layout.units[i].groups; ++k) g_groundFlags[ground + k] = Get<uint32_t>(Get<uint32_t>(groups + k * 4) + 0x30);
        first += coop::ThingWords(layout.units[i]) * 32;
    }
    g_bits = first;
    std::sort(g_placed, g_placed + g_placedCount, [](const Placed& a, const Placed& b) { return a.id < b.id; });
    for (uint32_t i = 0; i < had; ++i) if (const uint32_t bit = BitOf(placed[i].id); bit != kNone) {
        g_spots[bit] = spots[placed[i].bit];
        if (Has(roams, placed[i].bit)) Set(g_roams, bit);
    }
}
// On a body, as a weapon does: attachments.h.
bool Hangs(uintptr_t instance) {
    if (level_links::Level(instance)) return false;
    const uintptr_t link = fn::LinkPart(instance), holder = link ? Get<uint32_t>(link + 0x94) : 0;
    return holder && FlagsOf(holder) & (kPlayer | kNpc | kCinematicActor);
}
// visit(bit, instance) of every live piece of a placed object that has a mesh and that the game itself would draw.
template<class Visit> void EachDrawn(Visit visit) {
    static uint8_t mesh[0x10000];  // per object: 1 it has one, 2 it has none
    memset(mesh, 0, sizeof mesh);
    EachInstance([&](uintptr_t instance, uint16_t flags) {
        const uintptr_t whole = WholeOf(instance);
        const uint32_t id = whole ? InstanceId(whole) : 0, bit = id ? BitOf(id) : kNone;
        if (bit == kNone) return;
        if ((flags | FlagsOf(whole)) & (kPlayer | kNpc | kCorpse | kCinematicActor)) { Set(g_others, bit); return; }
        if (Hangs(whole)) return;
        if (flags & kRemoving || Get<uint8_t>(DrawableEntry(instance) + 0xee) & (kNoDraw | kNoMesh)) return;
        const uint32_t object = ObjectNumber(instance);
        if (object > 0xffff) return;
        if (!mesh[object]) mesh[object] = flags & kSection || loads::MeshOf(object) ? 1 : 2;
        if (mesh[object] == 1) visit(bit, instance);
    });
}
// visit(bit, address of the group's flags). The lowest one keeps it from being drawn.
template<class Visit> void EachGround(Visit visit) {
    for (uint32_t bit = 0; bit < g_bits; ++bit) if (g_groundFlags[bit]) visit(bit, g_groundFlags[bit]);
}
float Apart(const Vector& a, const Vector& b) { return fabsf(a.x - b.x) + fabsf(a.y - b.y) + fabsf(a.z - b.z); }
bool PlaceInFile(uint32_t bit, Place& out) {
    out = g_filePlaces[bit];
    return g_ids[bit] != 0;
}
void Watch(uint32_t bit, uintptr_t instance) {
    Spot& s = g_spots[bit];
    Place place;
    if (!engine::Read(instance, place.at) || !engine::Read(instance + 0x20, place.turn)) return;
    const bool moves = s.seen && (Apart(place.at, s.now.at) > kStill || Apart(place.turn, s.now.turn) > kStill);
    if (!s.seen || moves) s = {place, true};
    Place file;
    if (moves && PlaceInFile(bit, file) && Apart(s.now.at, file.at) > kMoved && loads::JointsOf(Get<uint16_t>(g_intros[bit] + 0x50)) > 1) Set(g_roams, bit);
}
Watched* WatchedAt(uint32_t bit) {
    for (size_t i = 0; i < g_watchedCount; ++i) if (g_watched[i].bit == bit) return &g_watched[i];
    return nullptr;
}
// It has left its place by itself and is still on its way: each game keeps its own until it rests.
bool Roams(uint32_t bit, uint32_t now) {
    const Watched* w = Has(g_roams, bit) ? WatchedAt(bit) : nullptr;
    return Has(g_roams, bit) && !(w && w->pose.rests(now));
}
// Not of cloth: the wind moves it, in every game differently.
void WatchPose(uint32_t bit, uintptr_t instance, uint32_t now) {
    if (fn::ClothOf(instance)) return;
    animation::Rig rig;
    Place file;
    if (const uint32_t joints = loads::JointsOf(ObjectNumber(instance)); joints < 2 || joints > coop::kJointMax || !PlaceInFile(bit, file)) return;
    if (!animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(instance), rig) || rig.count > coop::kJointMax) return;
    coop::JointPlace joints[coop::kJointMax];
    float matrices[coop::kJointMax][16];
    if (!ReadBytes(nullptr, rig.matrices, matrices, rig.count * 64u)) return;
    for (int i = 0; i < rig.count; ++i) {
        animation::Bone bone;
        if (!animation::Pack(matrices[i], &file.at.x, bone)) return;
        memcpy(joints[i].values, bone.values, sizeof bone.values);
    }
    Watched* w = WatchedAt(bit);
    if (!w) {
        if (g_watchedCount == sizeof g_watched / sizeof *g_watched) return;
        w = &g_watched[g_watchedCount++];
        *w = {bit, {}, now};
    }
    w->pose.See(joints, rig.count, now);
}
void ReadOwn(uintptr_t handler, uint32_t now) {
    ReadLayout();
    g_own = g_layout;
    memset(g_others, 0, sizeof g_others);
    memset(g_hung, 0, sizeof g_hung);
    memset(g_astray, 0, sizeof g_astray);
    g_ownParts = {};
    // A stand-in is one piece: it hides what all sections of the thing hide.
    static uint64_t sections[kBits];
    memset(g_sections, 0, sizeof g_sections);
    static uint32_t wholes[coop::kThingWords];
    memset(wholes, 0, sizeof wholes);
    EachDrawn([now](uint32_t bit, uintptr_t instance) {
        const bool first = !Has(g_own.seen, bit);  // the sections of a thing stand and bend as one, but the whole of them stays behind when they float off
        Set(g_own.seen, bit);
        if (FlagsOf(instance) & kSection) sections[bit] = g_sections[bit] ? sections[bit] & drawn_parts::Own(instance) : drawn_parts::Own(instance), g_sections[bit] += g_sections[bit] < 2;
        else { Set(wholes, bit); coop::Hides(g_ownParts, g_ids[bit], drawn_parts::Own(instance)); }
        if (first && level_links::Level(WholeOf(instance))) {
            Set(g_hung, bit);
            g_spots[bit] = {};
            if (const coop::HungThing* const theirs = level_links::Theirs(g_ids[bit]); theirs && !level_links::HangsAs(WholeOf(instance), *theirs)) Set(g_astray, bit);
        }
        else if (first) { Watch(bit, instance); WatchPose(bit, instance, now); }
    });
    for (uint32_t bit = 0; bit < g_bits; ++bit) {
        if (Has(wholes, bit)) g_sections[bit] = 0;
        if (g_sections[bit]) coop::Hides(g_ownParts, g_ids[bit], sections[bit]);
    }
    static uint32_t noted;
    if (g_ownParts.more && !noted) Log("things: more objects hide draw groups than the %u that can be told", unsigned(g_ownParts.count));
    noted = g_ownParts.more;
    for (uint32_t bit = 0; bit < g_bits; ++bit) if (!Has(g_own.seen, bit)) g_spots[bit] = {};
    EachGround([](uint32_t bit, uintptr_t flags) {
        bool hidden = Get<uint8_t>(flags) & 1;
        for (const Ground& g : g_ground) if (g.flags == flags) hidden = g.hidden.own();
        if (!hidden) Set(g_own.seen, bit);
    });
    for (int i = 0, id; handler && i < ActorCount(handler) && i < 32; ++i) {
        scene_models::ActorOf(handler, i, &id);
        if (const uint32_t bit = id > 0 ? BitOf(uint32_t(id)) : kNone; bit != kNone) Set(g_others, bit);
    }
}

void ShowAgain(Hidden& h) {
    g_undrawn.Remove(h.drawable);
    h = {};
}
void Hide(uint32_t bit, uintptr_t instance) {
    const uint64_t handle = PoolKey(instance);
    drawn_parts::GiveBack(instance);
    Hidden* use = nullptr;
    for (Hidden& h : g_hidden) if (h.handle == handle) return;
    for (Hidden& h : g_hidden) if (!use && !h.handle) use = &h;
    if (!use || !g_undrawn.Install(instance, &visual::DrawsNothing, &visual::DrawNothing)) return;
    *use = {handle, fn::DrawablePart(instance), bit, InstanceId(WholeOf(instance))};
}
void Draw(uintptr_t flags, bool on) {
    uint8_t& first = *reinterpret_cast<uint8_t*>(flags);
    first = uint8_t(on ? first & ~1 : first | 1);
}
void GroundAs(uintptr_t flags, bool hidden) {
    const bool now = Get<uint8_t>(flags) & 1;
    Ground* use = nullptr;
    for (Ground& g : g_ground) if (g.flags == flags) use = &g;
    if (!use) {
        if (now == hidden) return;
        for (Ground& g : g_ground) if (!use && !g.flags) use = &g;
        if (!use) return;
        *use = {flags, now};
    }
    if (use->hidden.Lend(now, hidden) != now) Draw(flags, !hidden);
}
void GroundOwn(uintptr_t flags) {
    for (Ground& g : g_ground) if (g.flags == flags) { Draw(flags, !g.hidden.Return(Get<uint8_t>(flags) & 1)); g = Ground{}; }
}
// A unit that was dropped took its ground along; the memory is another's by now.
void GroundBack() {
    bool any = false;
    for (const Ground& g : g_ground) any |= g.flags != 0;
    if (!any) return;
    ReadLayout();
    EachGround([](uint32_t, uintptr_t flags) { GroundOwn(flags); });
    for (Ground& g : g_ground) g = Ground{};
}
void ForgetGoneGround() {
    bool there[sizeof g_ground / sizeof *g_ground]{};
    EachGround([&](uint32_t, uintptr_t flags) { for (size_t i = 0; i < sizeof there; ++i) there[i] |= g_ground[i].flags == flags; });
    for (size_t i = 0; i < sizeof there; ++i) if (!there[i]) g_ground[i] = Ground{};
}
void NoteOnce(uint32_t bit, const char* what) {
    if (Has(g_noted, bit)) return;
    Set(g_noted, bit);
    const uintptr_t intro = g_intros[bit];
    Log("things: object %u (%u) of the acting player's level %s", Get<uint32_t>(intro + 0x58), Get<uint16_t>(intro + 0x50), what);
}
// Where the acting player has it.
bool Wanted(uint32_t bit, Place& out) {
    if (!PlaceInFile(bit, out)) return false;
    for (uint32_t i = 0; i < g_places.count; ++i) {
        const coop::ThingPlace& p = g_places.places[i];
        if (p.id == g_ids[bit] && !p.roams) out = {{p.at[0], p.at[1], p.at[2], 0}, {p.turn[0], p.turn[1], p.turn[2], 0}};
    }
    return true;
}
bool InTheirPlace(uint32_t bit) { return bystanders::InPlaceOf(g_ids[bit]) != 0; }
bool HasStandIn(uint32_t bit) {
    for (const StandIn& s : g_standIns) if (s.handle && s.bit == bit) return true;
    return InTheirPlace(bit);
}
bool StandsElsewhere(uint32_t bit) {
    if ((level_links::Theirs(g_ids[bit]) != nullptr) != Has(g_hung, bit) || Has(g_astray, bit)) return true;
    // Only a stiff thing: another would lose its pose.
    Place wanted;
    return g_spots[bit].seen && Wanted(bit, wanted) && Apart(g_spots[bit].now.at, wanted.at) > (HasStandIn(bit) ? kApart / 2 : kApart) && loads::JointsOf(Get<uint16_t>(g_intros[bit] + 0x50)) == 1;
}
// Their thing is broken, opened or tipped over and the own one is not, or the other way round.
void FindBent(coop::SceneKey key, int frame, uint32_t now) {
    static uint32_t theyRoam[coop::kThingWords];
    memset(theyRoam, 0, sizeof theyRoam);
    for (uint32_t i = 0; i < g_places.count; ++i) if (const uint32_t bit = g_places.places[i].roams ? BitOf(g_places.places[i].id) : kNone; bit != kNone) Set(theyRoam, bit);
    memset(g_bent, 0, sizeof g_bent);
    for (size_t i = 0; i < g_watchedCount; ++i) {
        Watched& w = g_watched[i];
        const coop::PoseEvent* theirs = Has(theyRoam, w.bit) ? nullptr : g_heardPoses.At(key, g_from, g_ids[w.bit], frame);
        if (!theirs || theirs->count != w.pose.count()) { w.bentSince = now; continue; }
        const float apart = coop::PoseApart(w.pose.joints(), theirs->joints, theirs->count);
        if (apart <= kBent) w.bentSince = now;
        // An own door may be about to finish opening; what swings on is shown as theirs.
        if (HasStandIn(w.bit) ? apart > kAlike || !w.pose.rests(now) : apart > kBent && (w.pose.rests(now) || Has(g_roams, w.bit) || now - w.bentSince > kSwingsMs)) Set(g_bent, w.bit);
    }
}
void MakeStandIn(uint32_t bit, uint32_t now) {
    Place place;
    const uintptr_t intro = g_intros[bit], lara = LaraInstance();
    const uint32_t number = intro ? Get<uint16_t>(intro + 0x50) : 0, id = intro ? Get<uint32_t>(intro + 0x58) : 0;
    StandIn* use = nullptr;
    if (HasStandIn(bit)) return;
    for (StandIn& s : g_standIns) if (!use && !s.handle) use = &s;
    if (!use || !lara || !KnownObject(number) || Has(g_noted, bit) || !Wanted(bit, place)) return;
    if (!g_loads.Holds(number) && !costumes::HasRoom(now)) return;
    g_loads.Ask(number, now);
    const uint32_t object = loads::Object(number);
    if (object && !loads::MeshOf(number)) { NoteOnce(bit, "is made of several parts and cannot be shown here"); return; }
    if (!g_loads.Ready(number)) return;
    const coop::HungThing* const on = level_links::Theirs(id);
    if (on && !level_links::HolderIsHere(*on)) return;
    const uintptr_t made = attachments::Harmless(object) ? visual::Spawn(object, -1, place.at, place.turn, Get<uint16_t>(fn::StreamPart(lara) + 0x12)) : 0;
    if (!made) { NoteOnce(bit, "cannot be shown here"); return; }
    visual::SetUp(made);
    visual::SetSolid(made, false);
    if (on && !level_links::Hang(made, *on)) { visual::Retire(made); NoteOnce(bit, "cannot be hung on its actor here"); return; }
    if (Vector scale; Get<uint8_t>(intro + 0x7c) & 1 && engine::Read(intro + 0x40, scale)) *reinterpret_cast<Vector*>(fn::TransformPart(made) + 0x20) = scale;
    use->handle = visual::Handle(made);
    use->bit = bit;
    use->id = id;
    use->place = place;
    use->link = on ? *on : coop::HungThing{};
    use->joints = 0;
    Log("things: object %u (%u) %s and is shown for the scene", id, number, Has(g_bent, bit) ? "is in another pose here" : "is not here");
}
bool PutPose(void* drawable, void*& matrix) {
    const uintptr_t instance = Get<uint32_t>(reinterpret_cast<uintptr_t>(drawable) + 0x18);
    const uint64_t handle = visual::Handle(instance);
    animation::Rig rig;
    for (const StandIn& s : g_standIns) {
        if (!handle || s.handle != handle) continue;
        if (!animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(instance), rig) || rig.count != s.joints) return false;
        memcpy(reinterpret_cast<void*>(uintptr_t(rig.matrices)), s.shown, s.joints * 64);
        const uint32_t previous = Get<uint32_t>(rig.transform + 0x38);
        if (previous && previous != rig.matrices) memcpy(reinterpret_cast<void*>(uintptr_t(previous)), s.shown, s.joints * 64);
        matrix = reinterpret_cast<void*>(uintptr_t(rig.matrices));
        return true;
    }
    return false;
}
bool __thiscall BeforePosed(void* drawable, void* matrix, void* info) { return PutPose(drawable, matrix) && visual::EngineBefore(drawable, matrix, info); }
void __thiscall DrawPosed(void* drawable, void* matrix, void* info) { if (PutPose(drawable, matrix)) visual::EngineDraw(drawable, matrix, info); }
// Places and poses come ten times a second.
void Follow(StandIn& s, uintptr_t made, float step) {
    Place to;
    if (!Wanted(s.bit, to) || (Apart(to.at, s.place.at) <= .1f && Apart(to.turn, s.place.turn) <= .001f)) return;
    const auto ease = [step](float& from, float wanted) { from += (wanted - from) * step; };
    const auto turn = [step](float& from, float wanted) { from += remainderf(wanted - from, 6.2831853f) * step; };
    ease(s.place.at.x, to.at.x); ease(s.place.at.y, to.at.y); ease(s.place.at.z, to.at.z);
    turn(s.place.turn.x, to.turn.x); turn(s.place.turn.y, to.turn.y); turn(s.place.turn.z, to.turn.z);
    fn::MoveTo(made, &s.place.at);
    fn::TurnTo(made, &s.place.turn);
}
void PoseStandIns(coop::SceneKey key, int frame, uint32_t now) {
    static uint32_t at;
    const float step = fminf(1, float(now - at) / kEaseMs);
    at = now;
    for (StandIn& s : g_standIns) {
        const uintptr_t made = s.handle ? visual::Resolve(s.handle) : 0;
        if (made) g_loads.Ask(ObjectNumber(made), now);
        if (s.link.id) continue;
        if (made && !s.joints) Follow(s, made, step);
        const coop::PoseEvent* theirs = made ? g_heardPoses.At(key, g_from, s.id, frame) : nullptr;
        Place file;
        if (!theirs || !PlaceInFile(s.bit, file)) continue;
        const bool first = !s.joints;
        for (uint32_t i = 0; i < theirs->count; ++i) {
            float to[16];
            animation::Bone bone;
            memcpy(bone.values, theirs->joints[i].values, sizeof bone.values);
            animation::Unpack(bone, &file.at.x, to);
            for (int k = 0; k < 16; ++k) s.shown[i][k] = first ? to[k] : s.shown[i][k] + (to[k] - s.shown[i][k]) * step;
        }
        s.joints = theirs->count;
        if (first) g_posed.Install(made, &BeforePosed, &DrawPosed);
    }
}
// The units have changed, and with them the bit of every thing.
void FindBits() {
    static uint32_t done;
    if (done == g_layouts) return;
    done = g_layouts;
    for (Hidden& h : g_hidden) if (h.handle) h.bit = BitOf(h.id);
    for (StandIn& s : g_standIns) if (s.handle) s.bit = BitOf(s.id);
    memset(g_noted, 0, sizeof g_noted);
    memset(g_missingAt, 0, sizeof g_missingAt);
}
void Drop(StandIn& s) {
    if (const uintptr_t made = visual::Resolve(s.handle)) {
        if (s.link.id) fn::TakeOff(fn::LinkPart(made));
        visual::Retire(made);
    }
    s = {};
}
void GiveBack() {
    int shown = 0, ground = 0, stood = 0;
    for (Hidden& h : g_hidden) if (h.handle) { ShowAgain(h); ++shown; }
    for (const Ground& g : g_ground) ground += g.flags != 0;
    GroundBack();
    drawn_parts::GiveBackAll(drawn_parts::Whose::thing);
    for (StandIn& s : g_standIns) if (s.handle) { Drop(s); ++stood; }
    memset(g_noted, 0, sizeof g_noted);
    memset(g_missingAt, 0, sizeof g_missingAt);
    if (shown || ground || stood) Log("things: the level is the player's own again: %d objects, %d parts of the ground, %d taken away", shown, ground, stood);
}
// Theirs in the order of this game, whose units may be loaded in another one. told: the bits of units both have.
void Arrange(const ThingsEvent& theirs, uint32_t* seen, uint32_t* told) {
    uint32_t from = 0;
    for (uint32_t i = 0; i < theirs.count; ++i) {
        uint32_t to = 0;
        for (uint32_t k = 0; k < g_layout.count; ++k) {
            if (!memcmp(&g_layout.units[k], &theirs.units[i], sizeof *theirs.units)) {
                memcpy(seen + to, theirs.seen + from, coop::ThingWords(theirs.units[i]) * 4);
                memset(told + to, 0xff, coop::ThingWords(theirs.units[i]) * 4);
            }
            to += coop::ThingWords(g_layout.units[k]);
        }
        from += coop::ThingWords(theirs.units[i]);
    }
}
// They hung it on anew, or its actor went.
bool Unhung(const StandIn& s) {
    const coop::HungThing* const theirs = level_links::Theirs(s.id);
    return theirs ? memcmp(theirs, &s.link, sizeof s.link) || !level_links::HangsAs(visual::Resolve(s.handle), s.link) : s.link.id != 0;
}
void Show(const ThingsEvent& theirs, int frame, int heardFrame, uint32_t now) {
    static uint32_t seen[coop::kThingWords], told[coop::kThingWords], known[coop::kThingWords];  // known: whose parts are shown as there, also when it flies about
    memset(seen, 0, sizeof seen);
    memset(told, 0, sizeof told);
    Arrange(theirs, seen, told);
    for (uint32_t i = 0; i < coop::kThingWords; ++i) known[i] = told[i];
    for (uint32_t i = 0; i < g_places.count; ++i)
        if (const uint32_t bit = g_places.places[i].roams == 1 ? BitOf(g_places.places[i].id) : kNone; bit != kNone && Has(seen, bit) && !InTheirPlace(bit)) told[bit / 32] &= ~(1u << bit % 32);
    g_changes.See(g_own.seen, frame);
    static uint32_t elsewhere[coop::kThingWords];
    memset(elsewhere, 0, sizeof elsewhere);
    for (uint32_t p = 0; p < g_placedCount; ++p) if (const uint32_t bit = g_placed[p].bit; Has(told, bit) && Has(seen, bit) && !Has(g_others, bit) && (Has(g_bent, bit) || StandsElsewhere(bit) || InTheirPlace(bit))) Set(elsewhere, bit);
    const auto lacks = [&](uint32_t bit) { return bit != kNone && Has(told, bit) && Has(seen, bit) && !InTheirPlace(bit) && !Has(g_others, bit) && (!Has(g_own.seen, bit) || Has(elsewhere, bit)); };
    const auto draws = [&](uint32_t bit) { return Has(seen, bit) && !(Has(elsewhere, bit) && HasStandIn(bit)); };
    for (Hidden& h : g_hidden)
        if (h.handle && (h.bit == kNone || !InstanceOf(h.handle) || draws(h.bit) || Has(g_others, h.bit) || !Has(told, h.bit))) ShowAgain(h);
    int hidden = 0;
    EachDrawn([&](uint32_t bit, uintptr_t instance) { if (Has(told, bit) && !draws(bit) && !Has(g_others, bit) && g_changes.Known(bit, frame, heardFrame)) { Hide(bit, instance); ++hidden; } });
    static int noted;
    if (hidden != noted) { noted = hidden; Log("things: %d of the level's objects are not drawn, as in the acting player's game", hidden); }
    ForgetGoneGround();
    EachGround([&](uint32_t bit, uintptr_t flags) { if (Has(told, bit)) GroundAs(flags, !Has(seen, bit)); else GroundOwn(flags); });
    for (StandIn& s : g_standIns) if (s.handle && (!visual::Resolve(s.handle) || !lacks(s.bit) || Unhung(s))) Drop(s);
    for (uint32_t p = 0; p < g_placedCount; ++p) {
        const uint32_t bit = g_placed[p].bit;
        if (!lacks(bit) || !g_changes.Known(bit, frame, heardFrame)) { g_missingAt[bit] = 0; continue; }
        if (!g_missingAt[bit]) {
            g_missingAt[bit] = now | 1;
            if (const uint32_t number = Get<uint16_t>(g_intros[bit] + 0x50); KnownObject(number) && (g_loads.Holds(number) || costumes::HasRoom(now))) g_loads.Ask(number, now);
        }
        if (now - g_missingAt[bit] >= kMissingMs) MakeStandIn(bit, now);
    }
    uint64_t parts;
    EachDrawn([&](uint32_t bit, uintptr_t instance) {
        if ((!(FlagsOf(instance) & kSection) || g_sections[bit] == 1) && Has(known, bit) && draws(bit) && !Has(g_others, bit) && coop::HiddenOf(g_parts, g_ids[bit], parts)) drawn_parts::Lend(drawn_parts::Whose::thing, instance, parts);
    });
    for (const StandIn& s : g_standIns) if (const uintptr_t made = visual::Resolve(s.handle); made && coop::HiddenOf(g_parts, s.id, parts)) *reinterpret_cast<uint64_t*>(MeshEntry(made) + 0x20) = parts;
}

}  // namespace

void Receive(const ThingsEvent& things) { g_heard.Add(things, GetTickCount()); }
void Receive(uint64_t from, const coop::PoseEvent& pose) { g_heardPoses.Add(from, pose); }
void Receive(const PlacesEvent& places) { g_heardPlaces.Add(places, GetTickCount()); }
void Receive(const PartsEvent& parts) { g_heardParts.Add(parts, GetTickCount()); }
void ForgetFriends() { g_heard.Clear(); g_heardPlaces.Clear(); g_heardParts.Clear(); }
void Begins(uint64_t from, coop::SceneKey key) { g_heardPoses.Drop(key, from); }

void Send(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again) {
    const uint32_t now = GetTickCount();
    const uintptr_t handler = acted ? forced::Current(*acted) : 0;
    static coop::SceneKey saidOf;
    static int saidTo;
    if (!handler || !SceneIsRead(handler)) { saidOf = {}; g_sent = {}; g_sentPlaces = {}; g_sentParts = {}; return; }
    if (!again && g_sent.count && now - g_sentAt < kEveryMs) return;
    g_sentAt = now;
    if (!(saidOf == *acted)) memset(g_roams, 0, sizeof g_roams);
    ReadOwn(handler, now);
    g_own.unit = acted->unit;
    g_own.cine = acted->cine;
    g_own.frame = uint32_t(SceneFrame(handler) > 0 ? SceneFrame(handler) : 0);
    if (!g_own.count) return;
    static coop::EventMessage m;
    PlacesEvent places{g_own.unit, g_own.cine, 0, g_own.frame, {}};
    // Those far from their place first, the list is short. A little counts too: the friend's may be off the other way.
    for (const bool gone : {true, false}) for (uint32_t p = 0; p < g_placedCount && places.count < coop::kPlaceMax; ++p) {
        const uint32_t bit = g_placed[p].bit;
        const Place& is = g_spots[bit].now;
        Place file;
        if (Roams(bit, now) && !Has(g_others, bit)) { if (gone) places.places[places.count++] = {g_placed[p].id, {}, {}, 1}; continue; }
        if (Has(g_others, bit) || !g_spots[bit].seen || !PlaceInFile(bit, file)) continue;
        if (const Watched* w = WatchedAt(bit); w && w->pose.swings()) { if (gone) places.places[places.count++] = {g_placed[p].id, {}, {}, 2}; continue; }
        if (const float away = Apart(is.at, file.at); away <= kTold || (away > kMoved) != gone) continue;
        places.places[places.count++] = {g_placed[p].id, {is.at.x, is.at.y, is.at.z}, {is.turn.x, is.turn.y, is.turn.z}, 0};
    }
    if (again || !coop::SameList(places, g_sentPlaces)) {
        g_sentPlaces = places;
        m = {};
        m.type = coop::EventType::places;
        m.places = places;
        world.SendToAll(peers, m);
    }
    g_ownParts.unit = g_own.unit;
    g_ownParts.cine = g_own.cine;
    g_ownParts.frame = g_own.frame;
    if (again || !coop::SameList(g_ownParts, g_sentParts)) {
        g_sentParts = g_ownParts;
        m = {};
        m.type = coop::EventType::parts;
        m.parts = g_ownParts;
        world.SendToAll(peers, m);
    }
    if (!(saidOf == *acted) || peers.connected() > saidTo) for (size_t i = 0; i < g_watchedCount; ++i) g_watched[i].pose.Again();
    saidOf = *acted;
    saidTo = peers.connected();
    size_t said = 0;
    // Those near Lara first: when a scene begins, all are due.
    static std::pair<float, uint32_t> due[sizeof g_watched / sizeof *g_watched];
    size_t dues = 0;
    Vector lara{};
    if (const uintptr_t instance = LaraInstance()) engine::Read(instance, lara);
    for (size_t i = 0; i < g_watchedCount; ++i) {
        const Watched& w = g_watched[i];
        if (w.pose.Due() && !Roams(w.bit, now) && !Has(g_others, w.bit) && Has(g_own.seen, w.bit)) due[dues++] = {Apart(g_spots[w.bit].now.at, lara), uint32_t(i)};
    }
    std::sort(due, due + dues);
    for (size_t i = 0; i < dues && said < kPosesATime; ++i) {
        Watched& w = g_watched[due[i].second];
        m = {};
        m.type = coop::EventType::pose;
        m.pose.unit = g_own.unit;
        m.pose.cine = g_own.cine;
        m.pose.id = g_ids[w.bit];
        m.pose.frame = g_own.frame;
        m.pose.count = uint32_t(w.pose.count());
        memcpy(m.pose.joints, w.pose.joints(), w.pose.count() * sizeof *m.pose.joints);
        world.SendToAll(peers, m);
        w.pose.Told();
        ++said;
    }
    // Repeated: a list counts against a change here only once it is newer than the change.
    static uint32_t repeatedAt;
    if (again || !coop::SameList(g_own, g_sent) || now - repeatedAt >= kRepeatMs) {
        repeatedAt = now;
        g_sent = g_own;
        m = {};
        m.type = coop::EventType::things;
        m.things = g_own;
        world.SendToAll(peers, m);
    }
}
void EachRoaming(void (*visit)(uintptr_t instance)) {
    EachDrawn([visit](uint32_t bit, uintptr_t instance) { if (!Has(g_others, bit) && (Roams(bit, GetTickCount()) || (loads::JointsOf(ObjectNumber(instance)) > coop::kJointMax && !fn::ClothOf(instance)))) visit(instance); });
}
void Watch() {
    static uint32_t at;
    const uint32_t now = GetTickCount();
    if (now - at < kEveryMs) return;
    at = now;
    ReadOwn(0, now);
}
void Update(uintptr_t shown, coop::SceneKey key, uint64_t from, bool between) {
    g_from = from;
    static ThingsEvent last;
    static uint32_t shownAt;
    const uint32_t now = GetTickCount();
    const int frame = shown ? SceneFrame(shown) : 0;
    const ThingsEvent* theirs = frame > 0 ? g_heard.Soonest(key, frame, now) : nullptr;
    const PlacesEvent* places = theirs ? g_heardPlaces.Soonest(key, frame, now) : nullptr;
    if (places) g_places = *places;
    if (const PartsEvent* parts = theirs ? g_heardParts.Soonest(key, frame, now) : nullptr) g_parts = *parts;
    if (!theirs) {
        g_changes.Begin();
        if (!between) {
            GiveBack();
            if (last.count) memset(g_roams, 0, sizeof g_roams);
            last = {};
            g_places = {};
            g_parts = {};
        }
    } else if (now - shownAt >= kEveryMs || !coop::SameList(*theirs, last)) {
        shownAt = now;
        last = *theirs;
        ReadOwn(shown, now);
        FindBits();
        FindBent(key, frame, now);
        Show(last, frame, g_heard.heardFrame(key), now);
    }
    if (theirs) PoseStandIns(key, frame, now);
    g_loads.Follow(now);
}

#ifdef TRCOOP_AUTOTEST
bool Loading(uint32_t object) { return object <= 0xffff && KnownObject(object) && !loads::Object(object); }
const float (*StandsAs(uintptr_t instance, int* joints))[16] {
    for (const StandIn& s : g_standIns) if (s.handle && s.joints && visual::Resolve(s.handle) == instance) { *joints = int(s.joints); return s.shown; }
    return nullptr;
}
uint32_t StandsFor(uintptr_t instance) {
    for (const StandIn& s : g_standIns) if (s.handle && visual::Resolve(s.handle) == instance) return s.id;
    return 0;
}
int Lent() {
    int lent = 0;
    for (const Hidden& h : g_hidden) lent += h.handle != 0;
    for (const Ground& g : g_ground) lent += g.flags != 0;
    for (const StandIn& s : g_standIns) lent += s.handle != 0;
    return lent + drawn_parts::Lent(drawn_parts::Whose::thing);
}
#endif

}  // namespace level_things

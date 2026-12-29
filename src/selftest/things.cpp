#include "selftest/things.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>

#include "engine/engine.h"
#include "features/drawn_parts.h"
#include "features/bystanders.h"
#include "features/level_links.h"
#include "features/level_things.h"
#include "features/loads.h"
#include "features/scene_looks.h"
#include "features/scene_models.h"
#include "features/visual.h"
#include "platform/log.h"
#include "core/animation_capture.h"
#include "selftest/stage.h"

namespace things {
namespace {

using namespace engine;

constexpr int kRowMax = 8192, kShotMax = 3000, kPlaceMax = 600, kReach = 15;
constexpr uint32_t kEveryMs = 200, kPlaceEveryMs = 1000, kGround = 0x80000000;
constexpr uint32_t kHideMs = 800, kLoadMs = 10000;  // so late the mod may hide one who arrives during the scene, or show what has to be loaded
constexpr uint8_t kTimes = 5, kTold = 0xff;  // a difference counts when it is seen so many times running
constexpr float kFar = 60, kStill = 1, kRoamed = 30, kPosed = 20, kWindFar = 300;  // the mod lets `kApart` pass
constexpr int kSayMax = 400, kLooseMax = 32, kPoseMax = 1024;

struct Row { uint32_t id, object, unit; float home[3]; } g_rows[kRowMax];  // id with kGround: the group with that number. home: in the level's file
int g_rowCount;
uint16_t g_byId[kRowMax];                                   // rows in the order of their ids
bool g_bare[kRowMax];                                       // what the mod put there is an effect, which has no mesh by itself
bool g_roams[kRowMax];                                      // it left its place by itself in the recorded play
bool g_cloth[kRowMax];
bool g_roamsHere[kRowMax];                                  // in the watched one
bool g_lentNow[kRowMax];                                    // the mod shows it
bool g_skip[kRowMax];                                       // people and the scene's actors, in either game
struct Shot {
    int frame;
    uint32_t units[16], drawn[kRowMax / 32], effects[kRowMax / 32];  // effects: there, and nothing of it is a mesh
    coop::CrowdEvent crowd;  // people beside the actors
    uint64_t chosen, inView; // those a friend is shown exactly; people the camera sees
    uint64_t dress[coop::kCrowdMax];
    uint16_t loose[kLooseMax];  // objects that stand in no level file and hang on nobody: thrown, dropped or broken off
};
// Middle and spread of the joints: what broke, opened or tipped over keeps its place and moves these.
struct Pose { float value[4]; };
struct Places { int frame; float at[kRowMax][3]; Pose pose[kPoseMax]; uint64_t hidden[kRowMax]; uint32_t hung[kRowMax / 32]; };  // hidden: draw groups; of a thing of several sections those that all hide. hung: on an actor, and `at` is how it sits there
int g_poseOf[kRowMax], g_poses;  // place in pose, plus 1; 0: a stiff thing
Shot g_shot[kShotMax], g_now, g_before;
Places* g_places;
Places g_here, g_last, g_first;
int g_shots, g_placeCount, g_faults, g_notHere;
bool g_full;  // something was left out for want of room
uint32_t g_loadingSince[kRowMax];
uint8_t g_excused[kRowMax], g_twice[kRowMax];  // excused: bits, the reasons told already
uint8_t g_seen[kRowMax], g_away[kRowMax], g_posed[kRowMax], g_parts[kRowMax], g_effect[kRowMax];
uint32_t g_at, g_placedAt;
coop::CrowdEvent g_hidden;  // whom the mod does not draw now
uint16_t g_offPlace, g_offDress;  // told already
uint32_t g_offSince[64], g_oddSince[64];
bool g_compared;
struct Loose { uint16_t object; uint8_t seen; } g_loose[kLooseMax];
struct Crowd { coop::CrowdOne kind; uint8_t more, fewer; uint32_t moreSince; } g_crowd[64];  // kind.object 0: free

bool Has(const uint32_t* bits, int row) { return bits[row / 32] >> (row % 32) & 1; }
bool Loaded(const Shot& s, uint32_t unit) { for (const uint32_t u : s.units) if (u == unit) return true; return false; }
int RowOf(uint32_t id) {
    const uint16_t *begin = g_byId, *end = begin + g_rowCount;
    const uint16_t* found = std::lower_bound(begin, end, id, [](uint16_t row, uint32_t wanted) { return g_rows[row].id < wanted; });
    return found != end && g_rows[*found].id == id ? *found : -1;
}
void Full(const char* what) {
    if (!g_full) Log("witness: FAULT, more %s than there is room for", what);
    g_full = true;
}
void AddRow(uint32_t id, uint32_t object, uint32_t unit) {
    if (g_rowCount < kRowMax) { g_byId[g_rowCount] = uint16_t(g_rowCount); g_rows[g_rowCount++] = {id, object, unit, {}}; }
}
uintptr_t Ground(uintptr_t unit, int* count) {
    const uintptr_t terrain = Get<uint32_t>(Get<uint32_t>(unit + 0xc));
    *count = Get<int>(terrain + 8);
    return Get<uint32_t>(terrain + 0xc);
}
void ListUnit(uintptr_t unit) {
    const uint32_t id = Get<uint32_t>(unit);
    for (int i = 0; i < g_rowCount; ++i) if (g_rows[i].unit == id) return;
    const uintptr_t placed = Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x30), list = placed ? Get<uint32_t>(placed + 0x18) : 0;
    for (uint32_t i = 0; list && i < Get<uint32_t>(placed + 0x14) && i < kRowMax; ++i)
        if (const uintptr_t intro = Get<uint32_t>(list + i * 4); intro && g_rowCount < kRowMax) {
            AddRow(Get<uint32_t>(intro + 0x58), Get<uint16_t>(intro + 0x50), id);
            ReadBytes(nullptr, intro + 0x10, g_rows[g_rowCount - 1].home, sizeof g_rows[0].home);
        }
    int groups;
    Ground(unit, &groups);
    for (int i = 0; i < groups && i < 4096; ++i) AddRow(kGround | id << 12 | uint32_t(i), uint32_t(i), id);
    std::sort(g_byId, g_byId + g_rowCount, [](uint16_t a, uint16_t b) { return g_rows[a].id < g_rows[b].id; });
    if (g_rowCount == kRowMax) Full("things in the level");
}
void SeeLoose(uintptr_t instance, uint16_t flags) {
    const uint8_t draw = Get<uint8_t>(DrawableEntry(instance) + 0xee);
    const uint32_t object = ObjectNumber(instance);
    if (flags & (kRemoving | kPlayer | kNpc | kCorpse | kCinematicActor) || draw & (kNoDraw | kNoMesh) || object > 0xffff || !loads::MeshOf(object)) return;
    if (const uintptr_t link = fn::LinkPart(instance); visual::Owns(instance) || (link && Get<uint32_t>(link + 0x94))) return;
    for (uint16_t& o : g_now.loose) if (!o || o == object) { o = uint16_t(object); return; }
}
bool HasLoose(const Shot& s, uint16_t object) { for (const uint16_t o : s.loose) if (o == object) return true; return false; }
// Told, not judged: arrows, shells and splinters fly in each game by themselves.
void CompareLoose(int frame, int first, int last) {
    const auto look = [&](uint16_t object) {
        if (!object) return;
        Loose* use = nullptr;
        for (Loose& l : g_loose) if (!use && (!l.object || l.object == object)) use = &l;
        if (!use || use->seen == kTold) return;
        use->object = object;
        const bool here = HasLoose(g_now, object);
        for (int s = first; s <= last; ++s) if (HasLoose(g_shot[s], object) == here) { use->seen = 0; return; }
        if (++use->seen < kTimes) return;
        use->seen = kTold;
        Log("witness: not judged, frame %d: loose object %u is drawn %s", frame, unsigned(object), here ? "here, not there" : "there, not here");
    };
    for (const uint16_t o : g_now.loose) look(o);
    for (const uint16_t o : g_shot[first].loose) look(o);
}
int NumberIn(const coop::CrowdEvent& crowd, const coop::CrowdOne& kind) {
    int number = 0;
    for (uint32_t i = 0; i < crowd.count; ++i) number += crowd.people[i].object == kind.object && crowd.people[i].dead == kind.dead;
    return number;
}
bool First(const coop::CrowdEvent& crowd, uint32_t one) {
    for (uint32_t i = 0; i < one; ++i) if (crowd.people[i].object == crowd.people[one].object && crowd.people[i].dead == crowd.people[one].dead) return false;
    return true;
}
// Somebody of the kind whom the camera saw there, and whom the mod did not choose to show.
bool InViewThere(const Shot& s, const coop::CrowdOne& kind) {
    for (uint32_t i = 0; i < s.crowd.count && i < 64; ++i) if (s.crowd.people[i].object == kind.object && s.crowd.people[i].dead == kind.dead && (s.inView & ~s.chosen) >> i & 1) return true;
    return false;
}
void ComparePeople(int frame, int first, int last) {
    const auto look = [&](const coop::CrowdOne& kind) {
        Crowd* use = nullptr;
        for (Crowd& c : g_crowd) if (!use && (!c.kind.object || (c.kind.object == kind.object && c.kind.dead == kind.dead))) use = &c;
        if (!use) { Full("kinds of people"); return; }
        use->kind = kind;
        const int here = NumberIn(g_now.crowd, kind);
        int most = 0, least = 0xff;
        for (int s = first; s <= last; ++s) { const int there = NumberIn(g_shot[s].crowd, kind); if (there > most) most = there; if (there < least) least = there; }
        const auto judge = [&](uint8_t& seen, bool off, int& count, const char* what) {
            if (seen == kTold) return;
            seen = off ? uint8_t(seen + 1) : 0;
            if (seen < kTimes) return;
            seen = kTold;
            ++count;
            Log("witness: %s, frame %d: %d of %s object %u beside the actors here, %d there", what, frame, here, kind.dead ? "dead" : "living", unsigned(kind.object), here > most ? most : least);
        };
        if (!use->moreSince || here <= most) use->moreSince = stage::now;
        judge(use->more, stage::now - use->moreSince > kHideMs, g_faults, "FAULT");
        const bool byMod = NumberIn(g_hidden, kind) != 0;
        bool inView = true;
        for (int s = first; s <= last; ++s) inView &= InViewThere(g_shot[s], kind);
        judge(use->fewer, here < least, inView ? g_faults : g_notHere, inView && byMod ? "FAULT, the mod hides somebody" : inView ? "FAULT, in view there" : "not the same, people out of view there");
    };
    for (uint32_t i = 0; i < g_now.crowd.count; ++i) if (First(g_now.crowd, i)) look(g_now.crowd.people[i]);
    const coop::CrowdEvent& there = g_shot[first].crowd;
    for (uint32_t i = 0; i < there.count; ++i) if (First(there, i) && !NumberIn(g_now.crowd, there.people[i])) look(there.people[i]);
}
// Whom the friend is shown exactly has to be where he was in one of these shots.
void ComparePlaces(int frame, int first, int last) {
    constexpr int kStepsOff = 15;
    for (uint32_t i = 0; i < 64; ++i) {
        const Shot& s = g_shot[first];
        bool wanted = i < s.crowd.count && s.chosen >> i & 1, here = !wanted;
        for (int k = first; wanted && k <= last; ++k) wanted = NumberIn(g_shot[k].crowd, s.crowd.people[i]) != 0;
        int nearest = INT_MAX;
        bool dressed = false;  // some counterpart that stands right also looks right
        for (uint32_t p = 0; wanted && p < g_now.crowd.count; ++p) for (int k = first; k <= last; ++k) for (uint32_t o = 0; o < g_shot[k].crowd.count; ++o) {
            const coop::CrowdOne &is = g_now.crowd.people[p], &was = g_shot[k].crowd.people[o];
            if (!(g_shot[k].chosen >> o & 1) || is.object != s.crowd.people[i].object || was.object != is.object || was.dead != is.dead) continue;
            const int away = abs(is.at[0] - was.at[0]) + abs(is.at[1] - was.at[1]) + abs(is.at[2] - was.at[2]);
            if (away < nearest) nearest = away;
            dressed |= away <= kStepsOff && g_now.dress[p] == g_shot[k].dress[o];
        }
        here |= !wanted || nearest <= kStepsOff;
        if (!wanted || !here || dressed) g_oddSince[i] = stage::now;
        if (stage::now - g_oddSince[i] >= 1500 && g_offDress != s.crowd.people[i].object) {
            g_offDress = s.crowd.people[i].object;
            ++g_faults;
            Log("witness: FAULT, frame %d: object %u beside the actors wears other parts or colours", frame, unsigned(g_offDress));
        }
        if (here) { g_offSince[i] = stage::now; continue; }
        if (stage::now - g_offSince[i] < 1500 || g_offPlace == s.crowd.people[i].object) continue;
        g_offPlace = s.crowd.people[i].object;
        ++g_faults;
        Log("witness: FAULT, frame %d: object %u beside the actors stands %d away from where it was", frame, unsigned(g_offPlace), nearest == INT_MAX ? -1 : nearest * 4);
    }
}
void ReadPose(int row, uintptr_t instance) {
    animation::Rig rig;
    if (loads::JointsOf(ObjectNumber(instance)) < 2 || fn::ClothOf(instance) || !animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(instance), rig)) return;
    if (!g_poseOf[row]) { if (g_poses == kPoseMax) { Full("poses"); return; } g_poseOf[row] = ++g_poses; }
    float (&v)[4] = g_here.pose[g_poseOf[row] - 1].value;
    memset(v, 0, sizeof v);
    int count = rig.count;
    const float (*const posed)[16] = level_things::StandsAs(instance, &count);  // the engine puts the first pose back between draws
    const auto joint = [&](int i, int axis) { return posed ? posed[i][12 + axis] : Get<float>(rig.matrices + uint32_t(i) * 64 + 0x30 + uint32_t(axis) * 4); };
    for (int i = 0; i < count; ++i) if (joint(i, 0) == 0 && joint(i, 1) == 0 && joint(i, 2) == 0) return;  // not posed yet
    for (int i = 0; i < count; ++i) for (int a = 0; a < 3; ++a) v[a] += joint(i, a) / float(count);
    for (int i = 0; i < count; ++i) for (int a = 0; a < 3; ++a) v[3] += fabsf(joint(i, a) - v[a]) / float(count);
}
// The engine poses a thing only once it is in view. Until then its joints are nowhere near it, or all in one point.
bool Posed(const Pose& p, const float (&at)[3]) {
    constexpr float kReachOfThing = 1000;
    return p.value[3] > 0 && p.value[3] < kReachOfThing && fabsf(p.value[0] - at[0]) + fabsf(p.value[1] - at[1]) + fabsf(p.value[2] - at[2]) < kReachOfThing;
}
float Bent(const Pose& a, const Pose& b) {
    float most = 0;
    for (int i = 0; i < 4; ++i) if (const float d = fabsf(a.value[i] - b.value[i]); d > most) most = d;
    return most;
}
void Look(int frame) {
    g_now = {};
    g_now.frame = frame;
    memset(g_here.hidden, 0, sizeof g_here.hidden);
    memset(g_here.hung, 0, sizeof g_here.hung);
    static bool seen[kRowMax];
    memset(seen, 0, sizeof seen);
    int units = 0;
    AnyUnit([&](uintptr_t unit) {
        ListUnit(unit);
        const uint32_t id = Get<uint32_t>(unit);
        if (units < 16) g_now.units[units++] = id;
        int groups;
        const uintptr_t list = Ground(unit, &groups);
        for (int i = 0; i < groups; ++i)
            if (const int row = RowOf(kGround | id << 12 | uint32_t(i)); row >= 0 && !(Get<uint8_t>(Get<uint32_t>(Get<uint32_t>(list + uint32_t(i) * 4) + 0x30)) & 1)) g_now.drawn[row / 32] |= 1u << (row % 32);
        return false;
    });
    EachInstance([&](uintptr_t instance, uint16_t flags) {
        if (bystanders::Stands(instance)) return;
        const uint32_t standsFor = level_things::StandsFor(instance);
        const uintptr_t whole = WholeOf(instance);
        const uint32_t id = standsFor ? standsFor : whole ? InstanceId(whole) : 0;
        const int row = id && !(id & kGround) ? RowOf(id) : -1;
        if (row < 0) { if (frame > 0) SeeLoose(instance, flags); return; }
        flags |= FlagsOf(whole);
        float seat[3];
        if (const uintptr_t link = fn::LinkPart(whole), holder = link ? Get<uint32_t>(link + 0x94) : 0; holder && FlagsOf(holder) & (kPlayer | kNpc | kCinematicActor)) {
            if (!level_links::Hung(whole, seat)) return;
            g_here.hung[row / 32] |= 1u << (row % 32);
        }
        if (flags & (kPlayer | kNpc | kCorpse | kCinematicActor)) { g_skip[row] = true; return; }
        const uint8_t draw = Get<uint8_t>(DrawableEntry(instance) + 0xee);
        g_bare[row] |= standsFor && draw & kNoMesh;
        if (!(flags & (kRemoving | kSection)) && !(draw & kNoDraw) && (draw & kNoMesh || !loads::MeshOf(ObjectNumber(instance)))) g_now.effects[row / 32] |= 1u << (row % 32);
        if (flags & kRemoving || draw & (kNoDraw | kNoMesh)) return;
        if (!standsFor && !drawn_parts::Lends(instance) && Get<uint32_t>(fn::DrawablePart(instance)) != Base() + table::kDrawable) return;    // the mod draws nothing in its place
        if (!(flags & kSection) && !loads::MeshOf(ObjectNumber(instance))) return;
        g_now.drawn[row / 32] |= 1u << (row % 32);
        Read(instance, g_here.at[row]);
        g_cloth[row] = fn::ClothOf(instance) != 0;
        const bool hung = g_here.hung[row / 32] >> (row % 32) & 1;
        if (hung) memcpy(g_here.at[row], seat, sizeof seat);
        g_here.hidden[row] = seen[row] ? g_here.hidden[row] & drawn_parts::Hidden(instance) : drawn_parts::Hidden(instance);
        g_lentNow[row] = standsFor != 0;
        if (!seen[row] && !hung) ReadPose(row, instance);
        seen[row] = true;
    });
    bystanders::Shown(g_now.crowd, g_hidden, g_now.chosen, g_now.inView, g_now.dress);
    if (g_now.crowd.tooMany) Full("people");
    const uintptr_t handler = SceneHandler();
    for (int i = 0, id; frame > 0 && i < ActorCount(handler) && i < 32; ++i) {
        scene_models::ActorOf(handler, i, &id);
        if (const int row = id > 0 ? RowOf(uint32_t(id)) : -1; row >= 0) g_skip[row] = true;
    }
}
void Say(int& count, const char* what, int frame, int row, const char* text) {
    if (++count > kSayMax) return;
    const Row& r = g_rows[row];
    if (r.id & kGround) Log("witness: %s, frame %d: ground %u of unit %u is %s", what, frame, r.object, r.unit, text);
    else Log("witness: %s, frame %d: object %u (%u) of unit %u is %s", what, frame, r.id, r.object, r.unit, text);
}
enum Reason { effect, moves, animal, loading, soon, elsewhere, posed };
// Told once, and judged on: behind it a real difference may come later.
void Excuse(Reason why, const char* what, int frame, int row, const char* text) {
    if (!(g_excused[row] >> why & 1)) Say(g_notHere, what, frame, row, text);
    g_excused[row] |= uint8_t(1 << why);
}
float Apart(const float (&a)[3], const float (&b)[3]) { return fabsf(a[0] - b[0]) + fabsf(a[1] - b[1]) + fabsf(a[2] - b[2]); }
bool Due() {
    if (stage::now - g_at < kEveryMs) return false;
    g_at = stage::now;
    return true;
}

}  // namespace

void Clear() {
    g_rowCount = g_shots = g_placeCount = g_faults = g_notHere = g_poses = 0;
    g_full = false;
    memset(g_poseOf, 0, sizeof g_poseOf);
    memset(g_skip, 0, sizeof g_skip);
    memset(g_bare, 0, sizeof g_bare);
    memset(g_roams, 0, sizeof g_roams);
    memset(&g_first, 0, sizeof g_first);
}
void SeeRoaming(bool (&roams)[kRowMax]) {
    for (int row = 0; row < g_rowCount; ++row) {
        if (!Has(g_now.drawn, row) || g_rows[row].id & kGround || g_lentNow[row]) continue;
        const float none[3]{};
        if (!memcmp(g_first.at[row], none, sizeof none)) memcpy(g_first.at[row], g_here.at[row], sizeof none);
        roams[row] |= Apart(g_here.at[row], g_last.at[row]) > kStill && Apart(g_here.at[row], g_first.at[row]) > kRoamed && loads::JointsOf(g_rows[row].object) > 1;
    }
}
void Record(int frame) {
    if (!Due()) return;
    if (g_shots == kShotMax) { Full("of the scene"); return; }
    g_last = g_here;
    Look(frame);
    SeeRoaming(g_roams);
    g_shot[g_shots++] = g_now;
    if (!g_places) g_places = static_cast<Places*>(VirtualAlloc(nullptr, sizeof(Places) * kPlaceMax, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!g_places || g_placeCount == kPlaceMax) { Full("places"); return; }
    if ((g_placeCount && stage::now - g_placedAt < kPlaceEveryMs)) return;
    g_placedAt = stage::now;
    g_here.frame = frame;
    g_places[g_placeCount++] = g_here;
}
// Birds take off in both games, never at the same moment.
bool SoonAs(int row, bool here, int last, int frame) {
    constexpr int kSoon = 30;
    for (int s = last + 1; s < g_shots && g_shot[s].frame <= frame + kReach + kSoon; ++s) if (Has(g_shot[s].drawn, row) == here) return true;
    return false;
}
// One bird of the kind may sit still for the whole scene.
bool KindRoams(int row) {
    for (int i = 0; i < g_rowCount; ++i) if (g_rows[i].object == g_rows[row].object && (g_roams[i] || g_roamsHere[i])) return true;
    return false;
}
void Compare(int frame) {
    if (!g_shots || !Due()) return;
    g_last = g_here;
    Look(frame);
    SeeRoaming(g_roamsHere);
    int first = 0, last;
    while (first < g_shots - 1 && g_shot[first].frame < frame - kReach) ++first;
    for (last = first; last < g_shots - 1 && g_shot[last + 1].frame <= frame + kReach; ++last) {}
    if (!g_compared) for (int i = 0; i < 64; ++i) g_offSince[i] = g_oddSince[i] = stage::now;
    g_compared = true;
    CompareLoose(frame, first, last);
    ComparePeople(frame, first, last);
    ComparePlaces(frame, first, last);
    int next = 0;
    while (next < g_placeCount - 1 && g_places[next].frame < frame) ++next;
    for (int row = 0; row < g_rowCount; ++row) {
        const uint32_t unit = g_rows[row].unit;
        const bool here = Has(g_now.drawn, row);
        bool same = g_skip[row] || !Loaded(g_now, unit);
        for (int s = first; s <= last && !same; ++s) same = !Loaded(g_shot[s], unit) || Has(g_shot[s].drawn, row) == here;
        if (!(g_rows[row].id & kGround) && bystanders::InPlaceOf(g_rows[row].id)) {
            same |= !here;
            if (!here) g_twice[row] = 0;
            else if (g_twice[row] < kTimes && ++g_twice[row] == kTimes) Say(g_faults, "FAULT", frame, row, "drawn beside its stand-in");
        } else g_twice[row] = 0;
        if (same) { if (g_seen[row] != kTold) g_seen[row] = 0; }
        else if (g_seen[row] < kTimes && ++g_seen[row] == kTimes) {
            const char* const off = here ? "drawn here, not there" : "drawn there, not here";
            const bool loads = !here && level_things::Loading(g_rows[row].object);
            if (!loads) g_loadingSince[row] = 0; else if (!g_loadingSince[row]) g_loadingSince[row] = stage::now;
            g_seen[row] = 0;
            if (!here && g_bare[row]) Excuse(effect, "not the same, an effect", frame, row, off);
            else if (!here && g_roams[row]) Excuse(moves, "not the same, it moves by itself", frame, row, off);
            else if (!here && g_placeCount && KindRoams(row) && Apart(g_places[next].at[row], g_rows[row].home) > kFar) Excuse(animal, "not the same, an animal or the like that has left its place", frame, row, off);
            else if (loads && stage::now - g_loadingSince[row] < kLoadMs) Excuse(loading, "not the same, still loading", frame, row, off);
            else if (KindRoams(row) && SoonAs(row, here, last, frame)) Excuse(soon, "not the same, there a moment later", frame, row, off);
            else { g_seen[row] = kTold; Say(g_faults, "FAULT", frame, row, off); }
        }
        bool sameEffect = g_skip[row] || !Loaded(g_now, unit);
        for (int s = first; s <= last && !sameEffect; ++s) sameEffect = !Loaded(g_shot[s], unit) || Has(g_shot[s].effects, row) == Has(g_now.effects, row);
        if (sameEffect) { if (g_effect[row] != kTold) g_effect[row] = 0; }
        else if (g_effect[row] < kTimes && ++g_effect[row] == kTimes) {
            g_effect[row] = kTold;
            int listed = 0;
            Say(listed, "not judged", frame, row, Has(g_now.effects, row) ? "without a mesh and here, not there" : "without a mesh and there, not here");
        }
        if (!here || !same || g_skip[row] || g_rows[row].id & kGround || !g_placeCount || !Has(g_shot[first].drawn, row) || g_away[row] == kTold) continue;
        if (const uint64_t was = g_places[next ? next - 1 : 0].hidden[row], is = g_places[next].hidden[row]; g_parts[row] != kTold) {
            if (was != is || is == g_here.hidden[row]) g_parts[row] = 0;
            else if (++g_parts[row] == kTimes * 2) {
                g_parts[row] = kTold;
                char text[96];
                snprintf(text, sizeof text, "without the draw groups %llx, not %llx", (unsigned long long)g_here.hidden[row], (unsigned long long)is);
                Say(g_faults, "FAULT", frame, row, text);
            }
        }
        if (const Places &was = g_places[next ? next - 1 : 0], &is = g_places[next]; Has(is.hung, row) || Has(g_here.hung, row)) {
            if (Has(is.hung, row) != Has(was.hung, row)) { g_away[row] = 0; continue; }
            const float away = Has(is.hung, row) != Has(g_here.hung, row) ? kFar : Apart(was.at[row], is.at[row]) < kStill ? Apart(is.at[row], g_here.at[row]) : 0;
            if (away < kPosed) g_away[row] = 0;
            else if (++g_away[row] == kTimes * 2) {
                char text[80];
                snprintf(text, sizeof text, "hung on its actor %.0f away from where it sits there", away);
                g_away[row] = kTold;
                Say(g_faults, "FAULT", frame, row, text);
            }
            continue;
        }
        // What swims, flies or swings is nowhere the same twice, in no game.
        const float (&from)[3] = g_places[next ? next - 1 : 0].at[row], (&to)[3] = g_places[next].at[row];
        const bool still = Apart(from, to) < kStill && Apart(g_last.at[row], g_here.at[row]) < kStill;
        const float away = still ? Apart(to, g_here.at[row]) : 0;
        if (const int p = g_poseOf[row] - 1; p >= 0 && still && away < kFar && g_posed[row] != kTold) {
            const Pose &before = g_places[next ? next - 1 : 0].pose[p], &there = g_places[next].pose[p], &now = g_here.pose[p];
            if (!Posed(there, to) || !Posed(now, g_here.at[row]) || Bent(before, there) > kStill || Bent(g_last.pose[p], now) > kStill || Bent(there, now) < kPosed) g_posed[row] = 0;
            else if (++g_posed[row] == kTimes * 2) {
                char text[160];
                const float (&h)[4] = now.value, (&w)[4] = there.value;
                snprintf(text, sizeof text, "in another pose, by %.0f: middle %.0f %.0f %.0f spread %.0f, not %.0f %.0f %.0f spread %.0f", Bent(there, now), h[0], h[1], h[2], h[3], w[0], w[1], w[2], w[3]);
                if (KindRoams(row)) { g_posed[row] = 0; Excuse(posed, "not the same, it moves by itself", frame, row, text); } else { g_posed[row] = kTold; Say(g_faults, "FAULT", frame, row, text); }
            }
        }
        if (away < kFar) g_away[row] = 0;
        else if (++g_away[row] == kTimes * 2) {
            char text[160];
            const float (&h)[3] = g_here.at[row];
            snprintf(text, sizeof text, "%.0f away from where it is there: %.0f %.0f %.0f, not %.0f %.0f %.0f as at %d and %d", away, h[0], h[1], h[2], to[0], to[1], to[2], g_places[next ? next - 1 : 0].frame, g_places[next].frame);
            // An animal or a hanging body moves itself, in each game differently.
            if (KindRoams(row)) { g_away[row] = 0; Excuse(elsewhere, "not the same, it moves by itself", frame, row, text); }
            else if (g_cloth[row] && away < kWindFar) { g_away[row] = 0; Excuse(elsewhere, "not the same, a cloth the wind moves", frame, row, text); }
            else if (loads::JointsOf(g_rows[row].object) > coop::kJointMax) { g_away[row] = 0; Excuse(elsewhere, "not the same, a body that is none of the four nearest", frame, row, text); }
            else { g_away[row] = kTold; Say(g_faults, "FAULT", frame, row, text); }
        }
    }
}
void Before() {
    g_faults = g_notHere = 0;
    memset(g_seen, 0, sizeof g_seen);
    memset(g_away, 0, sizeof g_away);
    memset(g_posed, 0, sizeof g_posed);
    memset(g_parts, 0, sizeof g_parts);
    memset(g_loadingSince, 0, sizeof g_loadingSince);
    memset(g_excused, 0, sizeof g_excused);
    memset(g_twice, 0, sizeof g_twice);
    memset(g_effect, 0, sizeof g_effect);
    memset(g_loose, 0, sizeof g_loose);
    memset(g_crowd, 0, sizeof g_crowd);
    g_offPlace = g_offDress = 0;
    g_compared = false;
    memset(&g_first, 0, sizeof g_first);
    memset(g_roamsHere, 0, sizeof g_roamsHere);
    Look(0);
    g_before = g_now;
}
// Her own story goes on meanwhile and may have changed things too, so only what the mod left behind is a fault.
bool Back(bool say) {
    int undrawn = 0, changed = 0;
    EachInstance([&](uintptr_t instance, uint16_t) {
        const uint32_t id = InstanceId(instance);
        undrawn += id && !(id & kGround) && RowOf(id) >= 0 && Get<uint32_t>(fn::DrawablePart(instance)) != Base() + table::kDrawable;
    });
    const int left = undrawn + level_things::Lent();
    if (!say) return !left;
    Look(0);
    for (int row = 0; row < g_rowCount; ++row) changed += !g_skip[row] && Loaded(g_now, g_rows[row].unit) && Loaded(g_before, g_rows[row].unit) && Has(g_now.drawn, row) != Has(g_before.drawn, row);
    if (left) { ++g_faults; Log("witness: FAULT, not given back: %d things of the level", left); }
    if (changed) Log("witness: %d things of the level are not as before the scene", changed);
    return !left;
}
int Faults() { return g_faults + g_full; }
int NotHere() { return g_notHere; }
int Rows() { return g_rowCount; }
int Shots() { return g_shots; }

}  // namespace things

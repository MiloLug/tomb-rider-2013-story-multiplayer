#include "selftest/witness.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "core/world.h"
#include "engine/engine.h"
#include "features/attachments.h"
#include "features/costumes.h"
#include "features/forced_scene.h"
#include "features/lara_clothes.h"
#include "features/level_pieces.h"
#include "features/bystanders.h"
#include "features/level_links.h"
#include "features/level_ropes.h"
#include "features/scene_looks.h"
#include "features/scene_materials.h"
#include "features/scene_models.h"
#include "features/scenes.h"
#include "platform/log.h"
#include "selftest/hands.h"
#include "selftest/sceneprobe.h"
#include "selftest/simpeer.h"
#include "selftest/stage.h"
#include "selftest/story.h"
#include "selftest/things.h"
#include "selftest/track.h"

namespace witness {
namespace {

using namespace engine;
using coop::EventMessage;
using coop::EventType;
using coop::SceneKey;
using coop::ScenePhase;
using track::Fact;
using track::Key;

enum Kind : uint8_t { piece = 1, mesh, hidden, skin, materials, hangs, colours, joints };
constexpr const char* kNames[] = {"", "pieces", "mesh", "hidden groups", "dirt or blood", "materials", "hanging object", "colours of clothes", "joints of hanging object"};
constexpr int kReach = 15;  // half a second of the scene
constexpr uint32_t kPatienceMs = 500, kPieceMs = 5000, kSteadyMs = 3000, kBackMs = 20000, kLateMs = 60000;
constexpr uint32_t kLara = 0xff, kActors = 32;
constexpr size_t kFactMax = 512, kMessageMax = 20000, kMessageBytes = 24u << 20;

struct Facts {
    Fact list[kFactMax];
    size_t count;
    bool full;
    void Add(uint64_t key, uint64_t value) { if (count < kFactMax) list[count++] = {key, value}; else full = true; }
    const Fact* Find(uint64_t key) const {
        for (size_t i = 0; i < count; ++i) if (list[i].key == key) return &list[i];
        return nullptr;
    }
};
Facts g_facts, g_before, g_after;
uint64_t g_masks[8];  // what Lara hid before the friend's scene: her own animations change it too
size_t g_maskCount;
track::Track g_track;
track::Judge g_judge;
struct Sent { uint32_t at, from; } g_sent[kMessageMax];  // from: where its bytes begin
alignas(8) uint8_t g_bytes[kMessageBytes];
size_t g_sentCount, g_next, g_bytesUsed;
const EventMessage& Message(size_t i) { return *reinterpret_cast<const EventMessage*>(g_bytes + g_sent[i].from); }  // only as long as EventSize tells
bool Keep(uint32_t at, const EventMessage& m) {
    const size_t size = (coop::EventSize(m) + 7) & ~size_t(7);
    if (g_sentCount == kMessageMax || g_bytesUsed + size > sizeof g_bytes) return false;
    memcpy(g_bytes + g_bytesUsed, &m, size < sizeof m ? size : sizeof m);
    g_sent[g_sentCount++] = {at, uint32_t(g_bytesUsed)};
    g_bytesUsed += size;
    return true;
}
coop::CostumeEvent g_costume;
coop::GearEvent g_gear;
coop::PoseEvent g_poses[coop::kGearMax];  // of what hangs on her, told before the scene began; id 0: free
enum class Mode { off, record, control, replay, back } g_mode;
SceneKey g_key;
uint32_t g_askedBefore;  // how often a script had asked for a scene when the watch began
bool g_began, g_told, g_lost, g_recorded;
bool g_rocks;
uint32_t g_ticks, g_moves;  // of the wait for the scene, and those of them Lara was in a scripted move
bool g_ownScene;
uint32_t g_startedAt, g_shownAt, g_overAt, g_length, g_ownPlayedAt;  // the last: a scene of her own level was last on screen
bool g_walksOn;
bool g_gearBack, g_skinBack, g_maskBack;  // hers were seen again after the scene
constexpr uint32_t kSkinNear = 3, kBentNear = 15;
float g_spot[3], g_stands[3];
int g_faults, g_notHere;
size_t g_reported;

// Of all its parts in their order; whatever put them there.
uint64_t Materials(uint32_t id, uintptr_t instance) {
    const uintptr_t drawable = DrawableEntry(instance);
    uintptr_t model = Get<uint32_t>(drawable + 0x48);
    const uint32_t chosen = Get<uint8_t>(MeshEntry(instance) + 0x14);
    if (!model && chosen < Get<uint32_t>(drawable + 0x1c)) model = Get<uint32_t>(Get<uint32_t>(drawable + 0x24) + chosen * 4);
    if (!model || Get<uint32_t>(model) != Base() + table::kMeshInstance) return 0;
    const uintptr_t header = Get<uint32_t>(Get<uint32_t>(model + 0x1c) + 0x18), parts = Get<uint32_t>(header + 0x74), now = Get<uint32_t>(model + 0xc);
    uint64_t sum = 14695981039346656037u;
    // Two loads of the game put a material at two addresses; how each part differs from its own does not move.
    for (uint32_t i = 0; parts && now && i < Get<uint16_t>(header + 0x88); ++i) {
        const uint32_t own = Get<uint32_t>(parts + i * 0x50 + 0x38), shown = Get<uint32_t>(now + i * 0x70);
        uint32_t with = own == shown ? 0 : ~0u;
        for (uint32_t k = 0; with == ~0u && k < Get<uint16_t>(header + 0x88); ++k) if (Get<uint32_t>(parts + k * 0x50 + 0x38) == shown) with = k + 1;
        sum = (sum ^ with) * 1099511628211u;
    }
    static coop::SwapsEvent swaps;  // names those that come from elsewhere
    swaps = {};
    scene_materials::Collect(instance, id, swaps);
    for (uint32_t i = 0; i < swaps.count; ++i) sum = (sum ^ swaps.entries[i].to) * 1099511628211u;
    return sum;
}
void ReadHanging(uint32_t id, uintptr_t holder, Facts& out) {
    coop::GearEvent gear;
    float bent[coop::kGearMax];
    if (!attachments::DrawnOn(holder, gear, bent)) return;
    for (uint32_t i = 0; i < gear.count; ++i) {
        const coop::GearEntry& e = gear.entries[i];
        const uint64_t parts[] = {e.hidden, uint64_t(e.at) << 32 | uint64_t(e.by) << 16 | uint64_t(e.atKind) << 8 | uint64_t(e.byKind), e.model, e.on ? gear.entries[e.on - 1].object : 0u};
        uint64_t sum = 14695981039346656037u;
        for (const uint64_t part : parts) sum = (sum ^ part) * 1099511628211u;
        bool twice = false;
        for (Fact& f : out.list) if (&f < out.list + out.count && f.key == Key(hangs, id, e.object)) { f.value += sum; twice = true; }
        if (!twice) out.Add(Key(hangs, id, e.object), sum);
        if (twice) for (Fact& f : out.list) if (&f < out.list + out.count && f.key == Key(joints, id, e.object)) f.value += uint64_t(bent[i]);
        if (!twice && bent[i] > 0) out.Add(Key(joints, id, e.object), uint64_t(bent[i]));
    }
}
void ReadBody(uint32_t id, uintptr_t instance, uint32_t object, Facts& out) {
    if (Get<uint32_t>(instance + 0x50) >= at::kInstanceMax || !Get<uint32_t>(instance + 0x54)) return;
    ReadHanging(id, instance, out);
    out.Add(Key(mesh, id, 0), uint64_t(object) << 16 | uint8_t(Get<int8_t>(MeshEntry(instance) + 0x15)));
    out.Add(Key(hidden, id, 0), scene_looks::DrawnWithout(instance));
    out.Add(Key(materials, id, 0), Materials(id, instance));
    uint16_t clothes[4][3];
    uint64_t sum = scene_looks::Colours(instance, clothes);
    for (const auto& colour : clothes) for (const uint16_t part : colour) sum = (sum ^ part) * 1099511628211u;
    out.Add(Key(colours, id, 0), sum);
    const uintptr_t drawable = DrawableEntry(instance);
    static float values[coop::kSkinBones][4];
    const uint32_t bones = Get<uint16_t>(drawable + 0x38);
    const bool any = bones && bones <= coop::kSkinBones && ReadBytes(nullptr, Get<uint32_t>(drawable + 0x3c), values, bones * 16);
    for (uint32_t part = 0; part < 4; ++part) {  // two layers, each half of the bones
        float sum = 0;
        const uint32_t from = part & 1 ? bones / 2 : 0, to = part & 1 ? bones : bones / 2;
        for (uint32_t b = from; any && b < to; ++b) sum += values[b][part >> 1];
        out.Add(Key(skin, id, part), to > from ? uint64_t(fmaxf(sum, 0) * 255 / float(to - from) + .5f) : 0);
    }
}
void ReadPieces(Facts& out) {
    AnyUnit([&](uintptr_t unit) {
        coop::LayerSet shown{};
        const uint32_t id = Get<uint32_t>(unit);
        if (pieces::ReadLayers(id, pieces::Kind::shown, shown)) for (uint32_t w = 0; w < 4; ++w) out.Add(Key(piece, id, w), shown.bits[w]);
        return false;
    });
}
void ReadLara(Facts& out) {
    bool torn;
    const uintptr_t lara = LaraInstance();
    if (const uint32_t object = lara ? costumes::WornObject(&torn) : 0) ReadBody(kLara, lara, object, out);  // none while she changes
}
void ReadScene(Facts& out) {
    out.count = 0;
    const uintptr_t handler = SceneHandler(), lara = LaraInstance();
    if (SceneTakesPlayer(handler)) ReadPieces(out);
    for (int i = 0; i < ActorCount(handler) && i < int(kActors); ++i) {
        const uintptr_t instance = scene_models::Playing(handler, i);
        if (instance && instance != lara) ReadBody(uint32_t(i), instance, ObjectNumber(instance), out);
    }
    if (fn::SceneMovesLara(handler)) ReadLara(out);
}
// What is her own: read before the friend's scene and after it.
void ReadOwn(Facts& out) {
    out.count = 0;
    ReadPieces(out);
    ReadLara(out);
}
void NoteOwn() {
    const uintptr_t lara = LaraInstance();
    if (!lara || scene_looks::Lent() || clothes::Lent()) return;
    // It rains, and blood dries: what she has as the scene begins is her own.
    static Facts now;
    now.count = 0;
    ReadLara(now);
    for (size_t i = 0; i < g_before.count; ++i)
        if (const Fact* is = g_before.list[i].key >> 56 == skin && !scene_looks::LaraLends() ? now.Find(g_before.list[i].key) : nullptr) g_before.list[i].value = is->value;
    const uint64_t mask = scene_looks::DrawnWithout(lara);
    for (size_t i = 0; i < g_maskCount; ++i) if (g_masks[i] == mask) return;
    if (g_maskCount < sizeof g_masks / sizeof *g_masks) g_masks[g_maskCount++] = mask;
}
bool OwnMask(uint64_t mask) {
    for (size_t i = 0; i < g_maskCount; ++i) if (g_masks[i] == mask) return true;
    return false;
}
// Rain and water go on washing her afterwards, and her own scripts show and hide parts, so the first moment counts.
void NoteOwnBack() {
    static Facts now;
    if (const uintptr_t lara = LaraInstance(); !g_maskBack && lara && !scene_looks::Lent() && !clothes::Lent()) {
        const Fact* was = g_before.Find(Key(hidden, kLara, 0));
        g_maskBack = was && (scene_looks::DrawnWithout(lara) == was->value || OwnMask(scene_looks::DrawnWithout(lara)));
    }
    if (g_skinBack || !LaraInstance() || scene_looks::LaraLends() || clothes::Lent()) return;
    now.count = 0;
    ReadLara(now);
    bool back = now.count != 0;
    for (size_t i = 0; i < g_before.count; ++i) {
        const Fact &was = g_before.list[i], *is = was.key >> 56 == skin ? now.Find(was.key) : &was;
        back &= is && (is->value > was.value ? is->value - was.value : was.value - is->value) <= kSkinNear;
    }
    g_skinBack = back;
}
bool Loaded(uint32_t id) { return AnyUnit([&](uintptr_t unit) { return Get<uint32_t>(unit) == id; }); }

void Say(const char* what, uint64_t key, int frame, bool there, uint64_t value, bool wantedThere, uint64_t wanted) {
    const uint32_t kind = uint32_t(key >> 56), id = uint32_t(key >> 16) & 0xffffff, sub = uint32_t(key & 0xffff);
    char who[32];
    snprintf(who, sizeof who, kind == piece ? "unit %u" : id == kLara ? "Lara" : "actor %u", unsigned(id));
    char here[24] = "nothing", acting[24] = "nothing";
    if (there) snprintf(here, sizeof here, "%llx", value);
    if (wantedThere) snprintf(acting, sizeof acting, "%llx", wanted);
    Log("witness: %s, frame %d: %s, %s %u: %s here, %s wanted", what, frame, who, kNames[kind <= joints ? kind : 0], unsigned(sub), here, acting);
}
void NotTheSame(const char* why, uint64_t key, int frame, bool there, uint64_t value, uint64_t wanted) {
    ++g_notHere;
    Say(why, key, frame, there, value, true, wanted);
}
uint64_t g_noted[128];
size_t g_notedCount;
// row: as in the facts. id: as the game and the messages name the actor.
uintptr_t InstanceOfRow(uint32_t row, uint32_t* id) {
    *id = coop::kLaraLook;
    if (row == kLara) return LaraInstance();
    int number = -1;
    const uintptr_t instance = SceneHandler() ? scene_models::ActorOf(SceneHandler(), int(row), &number) : 0;
    *id = uint32_t(number);
    return instance;
}
void SaySwaps(uint32_t row) {
    static coop::SwapsEvent here;
    here = {};
    uint32_t id;
    const uintptr_t instance = InstanceOfRow(row, &id);
    if (instance) scene_materials::Collect(instance, id, here);
    const auto list = [&](const char* whose, const coop::SwapsEvent& swaps) {
        for (uint32_t i = 0; i < swaps.count; ++i)
            if (swaps.entries[i].id == id) Log("witness: %s, material %u in place of %u", whose, swaps.entries[i].to, swaps.entries[i].from);
    };
    list("here", here);
    const coop::SwapsEvent* told = nullptr;
    for (size_t i = 0; i < g_next; ++i) if (Message(i).type == EventType::swaps) told = &Message(i).swaps;
    if (told) list("told", *told); else Log("witness: no material was told");
}
void SayGear(uint32_t row) {
    uint32_t id;
    coop::GearEvent here{};
    const uintptr_t instance = InstanceOfRow(row, &id);
    if (instance) attachments::DrawnOn(instance, here);
    const auto list = [&](const char* whose, const coop::GearEvent& gear) {
        for (uint32_t i = 0; i < gear.count; ++i) {
            const coop::GearEntry& e = gear.entries[i];
            Log("witness: %s, object %u model %u hangs at %u %u by %u %u on %u, hidden %llx", whose, unsigned(e.object), unsigned(e.model), unsigned(e.atKind), unsigned(e.at), unsigned(e.byKind), unsigned(e.by), unsigned(e.on), (unsigned long long)e.hidden);
        }
    };
    list("here", here);
    const uint32_t actor = row == kLara ? 0 : id;
    const coop::GearEvent* told = nullptr;
    for (size_t i = 0; i < g_next; ++i) if (const coop::EventMessage& m = Message(i); m.type == EventType::gear && m.gear.unit && m.gear.actor == actor) told = &m.gear;
    if (told) list("told", *told); else Log("witness: nothing was told to hang there");
}
bool Note(uint64_t key) {
    for (size_t i = 0; i < g_notedCount; ++i) if (g_noted[i] == key) return false;
    if (g_notedCount < sizeof g_noted / sizeof *g_noted) g_noted[g_notedCount++] = key;
    return true;
}
void CompareNow(int frame) {
    const bool shown = g_mode == Mode::replay;
    // A unit only this game has loaded is none of the friend's business and must stay as it was.
    size_t kept = 0;
    for (size_t i = 0; i < g_facts.count; ++i) {
        const Fact& f = g_facts.list[i];
        bool known = f.key >> 56 != piece;
        for (size_t k = 0; !known && k < g_track.keys(); ++k) known = g_track.key(k) == f.key;
        if (known) { g_facts.list[kept++] = f; continue; }
        const Fact* was = shown ? g_before.Find(f.key) : nullptr;
        if (was && was->value != f.value && Note(f.key)) { ++g_faults; Say("FAULT, a unit the friend does not have was changed", f.key, frame, true, f.value, true, was->value); }
    }
    g_facts.count = kept;
    const auto patience = [&](uint64_t key) -> uint32_t {
        const uint32_t kind = uint32_t(key >> 56), id = uint32_t(key >> 16) & 0xffffff;
        const Fact* here = g_facts.Find(key);
        uint64_t wanted = 0;
        const bool there = g_track.At(key, frame, &wanted);
        if (kind == piece) {
            if (!there) return ~0u;  // the acting player's game has dropped this unit meanwhile
            if (Loaded(id)) return kPieceMs;
            if (Note(key & ~uint64_t(0xffff))) NotTheSame("not the same, this unit is not loaded here", key, frame, false, 0, wanted);
            return ~0u;
        }
        if (kind == mesh && id == kLara && !there) {
            if (Note(key)) NotTheSame("not the same, the acting player's own clothes were not loaded yet", key, frame, here, here ? here->value : 0, wanted);
            return ~0u;
        }
        if (kind == hangs && id == kLara) {
            uint64_t worn;  // after a clean start she is dressed and armed only in the first frames of the scene
            if (!g_track.At(Key(mesh, kLara, 0), frame > kReach ? frame - kReach : 1, &worn)) return ~0u;
        }
        if (kind == joints) {  // of the same thing at the same place only
            const uint64_t thing = key ^ Key(joints, 0, 0) ^ Key(hangs, 0, 0);
            const Fact* own = g_facts.Find(thing);
            uint64_t theirs = 0;
            return own && here && there && g_track.At(thing, frame, &theirs) && theirs == own->value ? kPatienceMs : ~0u;
        }
        if (kind == mesh || kind == hangs) return kPatienceMs;
        // Without the same mesh the rest means nothing; the mesh itself is told.
        const uint64_t body = Key(mesh, id, 0);
        const Fact* own = g_facts.Find(body);
        uint64_t theirs = 0;
        if (!own || !g_track.At(body, frame, &theirs) || theirs != own->value) return ~0u;
        if (kind == materials && shown) {
            uint32_t told;
            if (const uintptr_t instance = InstanceOfRow(id, &told); instance && scene_materials::Refused(instance)) {
                if (Note(key)) NotTheSame("not the same, a material is not loaded here", key, frame, here, here ? here->value : 0, wanted);
                return ~0u;
            }
        }
        return kPatienceMs;
    };
    g_judge.Step(g_track, stage::now, frame, kReach, g_facts.list, g_facts.count, patience, [](uint8_t kind) { return uint64_t(kind == skin ? 3 : kind == joints ? kBentNear : 0); });
    for (; g_reported < g_judge.faults() && g_reported < track::Judge::kFaults; ++g_reported) {
        const auto& f = g_judge.fault(g_reported);
        uint64_t wanted = 0;
        const bool there = g_track.At(f.key, f.frame, &wanted);
        uint32_t actor = 0;
        if (f.key >> 56 == mesh) InstanceOfRow(uint32_t(f.key >> 16) & 0xffffff, &actor);
        // Her own things are lent as the acting player has them.
        if (shown && f.key >> 56 == mesh && there && f.there && int(actor) >= 0) { NotTheSame("not the same, another mesh here", f.key, f.frame, true, f.value, wanted); continue; }
        ++g_faults;
        Say("FAULT", f.key, f.frame, f.there, f.value, there, wanted);
        if (f.key >> 56 == materials) SaySwaps(uint32_t(f.key >> 16) & 0xffffff);
        if (f.key >> 56 == hangs) SayGear(uint32_t(f.key >> 16) & 0xffffff);
    }
}
// The ropes of the scene as it was played, each list from its frame on.
constexpr size_t kRopeLists = 200;
struct RopeList { int frame; coop::RopesEvent ropes; } g_ropes[kRopeLists];
size_t g_ropeLists;
uint32_t g_ropesAt, g_ropesOffAt;
bool g_ropesTold;
bool SameRopes(const coop::RopesEvent& a, const coop::RopesEvent& b) { return coop::SameList(a, b); }
void RecordRopes(int frame) {
    static coop::RopesEvent now;
    if (stage::now - g_ropesAt < 100) return;
    g_ropesAt = stage::now;
    if (!level_ropes::Shown(now)) { if (!g_lost) Log("witness: FAULT, more ropes than there is room for"); g_faults += !g_lost; g_lost = true; return; }
    if (g_ropeLists && SameRopes(g_ropes[g_ropeLists - 1].ropes, now)) return;
    if (g_ropeLists < kRopeLists) g_ropes[g_ropeLists++] = {frame, now};
}
void CompareRopes(int frame) {
    static coop::RopesEvent now;
    if (!g_ropeLists || g_ropesTold || stage::now - g_ropesAt < 100) return;
    g_ropesAt = stage::now;
    level_ropes::Shown(now);
    size_t due = 0;
    bool same = false;
    for (size_t i = 0; i < g_ropeLists; ++i) {
        if (g_ropes[i].frame <= frame) due = i;
        const int end = i + 1 < g_ropeLists ? g_ropes[i + 1].frame : INT32_MAX;
        same |= g_ropes[i].frame <= frame + kReach && end >= frame - kReach && SameRopes(g_ropes[i].ropes, now);
    }
    if (same) { g_ropesOffAt = 0; return; }
    if (!g_ropesOffAt) g_ropesOffAt = stage::now;
    if (stage::now - g_ropesOffAt < kPatienceMs) return;
    g_ropesTold = true;
    const auto say = [&](const coop::RopesEvent& a, const coop::RopesEvent& b, const char* what, bool excused) {
        uint8_t at[coop::kRopeMax];
        coop::MatchRopes(a.ropes, a.count, b.ropes, b.count, at);
        for (uint32_t i = 0; i < a.count; ++i) if (at[i] == coop::kNoRope) {
            ++(excused ? g_notHere : g_faults);
            Log("witness: %s, frame %d: a rope from %.0f %.0f %.0f to %.0f %.0f %.0f is drawn %s", excused ? "not the same, its material is not loaded here" : "FAULT", frame, double(a.ropes[i].from[0]), double(a.ropes[i].from[1]), double(a.ropes[i].from[2]),
                double(a.ropes[i].to[0]), double(a.ropes[i].to[1]), double(a.ropes[i].to[2]), what);
        }
    };
    say(now, g_ropes[due].ropes, "here, not there", false);
    say(g_ropes[due].ropes, now, "there, not here", level_ropes::Refused());
}
void SendDue() {
    while (g_next < g_sentCount && stage::now - g_startedAt >= g_sent[g_next].at) {
        EventMessage m{};
        memcpy(&m, &Message(g_next), coop::EventSize(Message(g_next)));
        ++g_next;
        if (m.type == EventType::scene) memcpy(m.scene.position, g_stands, sizeof g_stands);
        if (m.type == EventType::costume) simpeer::Wear(m.costume);
        else if (m.type == EventType::gear && !m.gear.actor) simpeer::Hold(m.gear);
        else simpeer::Tell(m);
    }
}
void CompareOwn() {
    ReadOwn(g_after);
    int off = 0;
    for (int say = 0; say < 2; ++say) {
        for (size_t i = 0; i < g_before.count; ++i) {
            const Fact& was = g_before.list[i];
            const Fact* is = g_after.Find(was.key);
            if (is && was.key == Key(hidden, kLara, 0) && g_maskBack) continue;
            if (was.key >> 56 == skin && g_skinBack) continue;
            if (was.key >> 56 == piece) continue;  // story.h follows the own ones, with what her own scripts switch meanwhile
            const uint64_t away = !is ? ~0ull : is->value > was.value ? is->value - was.value : was.value - is->value;
            if (away <= (was.key >> 56 == skin ? kSkinNear : 0u)) continue;
            // The mod draws what hangs on her or does not, and changes nothing about it: attachments::Lent() tells of that.
            if (was.key >> 56 == hangs || was.key >> 56 == joints) { if (say) NotTheSame("not the same, her own game put it away or uses it", was.key, 0, is, is ? is->value : 0, was.value); continue; }
            if (say) { ++g_faults; Say("FAULT, not given back", was.key, 0, is, is ? is->value : 0, true, was.value); } else ++off;
        }
        if ((off || !things::Back(false) || !story::PiecesBack()) && stage::now - g_overAt < kBackMs) return;
    }
    things::Back(true);
    if (!story::PiecesBack()) { ++g_faults; Log("witness: FAULT, not given back: level pieces"); }
    if (const int lent = level_ropes::Lent()) { ++g_faults; Log("witness: FAULT, not given back: %d ropes", lent); }
    if (const int lent = level_links::Lent()) { ++g_faults; Log("witness: FAULT, not given back: %d links", lent); }
    if (const int lent = bystanders::Lent()) { ++g_faults; Log("witness: FAULT, not given back: %d parts of people", lent); }
    if (const int lent = attachments::Lent()) { ++g_faults; Log("witness: FAULT, not given back: %d things that hang on Lara and the actors", lent); }
    Log("witness: over, %d frames compared, %d faults, %d not the same for a reason; %d things of the level, %u ropes", int(g_judge.seen()), Faults(), NotHere(), things::Rows(), g_ropeLists ? g_ropes[0].ropes.count : 0u);
    g_mode = Mode::off;
}
int g_lastFrame[256], g_toldWrong;
// Of the lists that wait for their frame; -1 for others.
int FrameIn(const EventMessage& m) {
    switch (m.type) {
    case EventType::looks: return int(m.looks.frame);
    case EventType::swaps: return int(m.swaps.frame);
    case EventType::gear: return int(m.gear.frame);
    case EventType::pieces: return int(m.pieces.frame);
    case EventType::things: return int(m.things.frame);
    case EventType::places: return int(m.places.frame);
    case EventType::parts: return int(m.parts.frame);
    case EventType::ropes: return int(m.ropes.frame);
    case EventType::links: return int(m.links.frame);
    case EventType::crowd: return int(m.crowd.frame);
    case EventType::nodes: return int(m.nodes.frame);
    default: return -1;
    }
}
void Fresh(Mode mode) {
    memset(g_lastFrame, 0, sizeof g_lastFrame);
    simpeer::Hold({});
    g_mode = mode;
    g_judge.Clear();
    g_reported = g_notedCount = 0;
    g_ropesOffAt = 0;
    g_ropesTold = false;
    g_faults = g_notHere = 0;
    g_shownAt = g_overAt = 0;
    g_skinBack = g_gearBack = g_maskBack = g_walksOn = false;
    g_began = g_told = g_lost = false;
}

}  // namespace

void Record(SceneKey key) {
    Fresh(Mode::record);
    g_key = key;
    g_track.Clear();
    things::Clear();
    g_sentCount = g_bytesUsed = 0;
    g_recorded = false;
    g_gear = {};
    memset(g_poses, 0, sizeof g_poses);
    g_toldWrong = 0;
    attachments::SayAgain();
    g_ropeLists = 0;
    g_costume = simpeer::LaraWears() ? *simpeer::LaraWears() : coop::CostumeEvent{};
}
void Control(SceneKey key) { Fresh(Mode::control); things::Before(); g_key = key; }
void Heard(const void* data, size_t size) {
    static EventMessage m;
    if (g_mode != Mode::record || !coop::DecodeEvent(data, size, m)) return;
    switch (m.type) {
    case EventType::scene: case EventType::input: case EventType::looks: case EventType::swaps: case EventType::costume:
    case EventType::gear: case EventType::pieces: case EventType::picture: case EventType::skin: case EventType::nodes: case EventType::props: case EventType::things: case EventType::places: case EventType::parts: case EventType::ropes: case EventType::pose: case EventType::crowd: case EventType::figure: case EventType::links: break;
    default: return;
    }
    if (m.type == EventType::costume && !g_began) { g_costume = m.costume; return; }
    if (m.type == EventType::gear && !m.gear.unit) return;
    if (m.type == EventType::pose && m.pose.id & coop::kGearPose && !g_began) {
        coop::PoseEvent* use = nullptr;
        for (coop::PoseEvent& p : g_poses) if (p.id == m.pose.id) use = &p;
        for (coop::PoseEvent& p : g_poses) if (!use && !p.id) use = &p;
        if (use) *use = m.pose;
        return;
    }
    if (m.type == EventType::gear && !m.gear.actor && !g_began) { g_gear = m.gear; return; }
    if (m.type == EventType::scene) {
        const bool ours = SceneKey{m.scene.unit, m.scene.cine} == g_key;
        if (ours && !g_began && (m.scene.phase == ScenePhase::start || m.scene.phase == ScenePhase::playing)) {
            g_began = true;
            g_startedAt = stage::now;
            memcpy(g_spot, stage::lara, sizeof g_spot);
        }
        // What follows is another scene, or play.
        if (g_began && !g_told && (!ours || m.scene.phase == ScenePhase::ended)) {
            g_told = true;
            m.scene.unit = g_key.unit;
            m.scene.cine = g_key.cine;
            m.scene.phase = ScenePhase::ended;
        } else if (!ours) return;
    }
    if (!g_began || (g_told && m.type != EventType::scene) || (g_told && m.scene.phase != ScenePhase::ended)) return;
    if (const int frame = FrameIn(m); frame >= 0) {
        int& last = g_lastFrame[uint8_t(m.type)];
        // A friend whose copy is behind would take what follows for the scene from its start.
        if (!frame && last > 30 && last != INT32_MAX) { Log("witness: FAULT, a message of type %u tells of frame 0 after frame %d", unsigned(m.type), last); ++g_toldWrong; last = INT32_MAX; }
        if (last != INT32_MAX) last = frame;
    }
    if (g_lost || Keep(stage::now - g_startedAt, m)) return;
    uint32_t of[256]{};
    size_t most = 0;
    for (size_t i = 0; i < g_sentCount; ++i) if (const uint8_t type = uint8_t(Message(i).type); ++of[type] > of[most]) most = type;
    Log("witness: FAULT, too many messages to keep, %u of them of type %u", of[most], unsigned(most));
    ++g_faults;
    g_lost = true;
}
void StartsNow() {
    if (g_mode != Mode::record || !g_began || g_shownAt) return;
    for (size_t i = 0; i < g_sentCount; ++i) g_sent[i].at = 0;
    g_startedAt = stage::now;
}
const float* Spot() { return g_recorded && g_sentCount ? g_spot : nullptr; }

// A struggle of her own level waits for its player: left and right by turns, as the game asks. One in which she swings
// wants them in time with it: ten seconds along her way, ten against it, because the camera may look from behind or upside down.
void Rock(bool on) {
    if (!on && !g_rocks) return;
    g_rocks = on;
    static float before[3];
    const float x = stage::lara[0] - before[0], y = stage::lara[1] - before[1];
    memcpy(before, stage::lara, sizeof before);
    const bool swings = stage::now / 10000 % 3 && x * x + y * y > 1e-4f;
    const float side = swings ? atan2f(y, x) + (stage::now / 10000 % 3 == 1 ? 0 : 180.f / hands::kDegrees)
                              : (hands::CameraYaw(stage::lara) + (stage::now / 400 % 2 ? 90.f : -90.f)) / hands::kDegrees;
    hands::Walk(on ? cosf(side) : 0, on ? sinf(side) : 0);
}
void Tick() {
    if (g_mode == Mode::off) return;
    if (g_mode == Mode::back) { CompareOwn(); return; }
    if (g_mode == Mode::replay) SendDue();
    if (g_mode == Mode::replay && !g_shownAt) {
        NoteOwn();
        ++g_ticks;
        g_moves += scenes::Busy();
    }
    Rock(g_mode == Mode::replay && !g_shownAt && scenes::Busy());
    if (g_mode == Mode::replay && g_shownAt) NoteOwnBack();
    SceneKey runs;
    int frame = 0, count = 0;
    const bool plays = scenes::Playing() && sceneprobe::Running(&runs) && runs == g_key && sceneprobe::Frame(&frame, &count);
    g_ownScene |= g_mode == Mode::replay && !g_shownAt && scenes::Playing() && !(runs == SceneKey{}) && !(runs == g_key);
    if (scenes::Playing() && !plays) g_ownPlayedAt = stage::now;
    if (plays && frame > 0) {
        g_shownAt = stage::now;
        ReadScene(g_facts);
        if (g_mode == Mode::record) g_track.Add(frame, g_facts.list, g_facts.count); else CompareNow(frame);
        if (SceneTakesPlayer(SceneHandler())) {
            if (g_mode == Mode::record) things::Record(frame); else things::Compare(frame);
            if (g_mode == Mode::record) RecordRopes(frame); else CompareRopes(frame);
        } else if (g_mode == Mode::replay && !g_walksOn) {
            g_walksOn = true;
            ++g_notHere;
            Log("witness: not the same, the scene takes neither Lara nor the camera: the friend walks on in the own level");
        }
        if ((g_facts.full || g_track.full()) && !g_lost) { g_lost = true; ++g_faults; Log("witness: FAULT, more to see than there is room for"); }
    }
    if (plays) return;
    if (g_mode == Mode::replay && g_shownAt && !g_gearBack && !attachments::Lent()) {
        g_gearBack = true;
        Log("witness: what hangs on Lara is her own %u ms after the scene", stage::now - g_shownAt);
    }
    if (g_mode == Mode::replay) {
        if ((g_shownAt && !forced::active() && !scenes::Current().follows) || (stage::now - g_startedAt > g_length + kLateMs && stage::now - g_ownPlayedAt > kLateMs)) {
            const bool other = g_ownScene || (scenes::Asked().times != g_askedBefore && !(scenes::Asked().key == g_key));
            if (!g_shownAt) Log("witness: the friend's scene never showed%s", other ? ", the level started a scene of its own" : g_moves * 2 > g_ticks ? ", she is in a scripted move of her own" : "");
            g_overAt = stage::now;
            g_mode = Mode::back;
        }
        return;
    }
    if (!g_shownAt || stage::now - g_shownAt < 500) return;
    if (g_mode == Mode::record) {
        for (size_t i = 0; i < g_track.keys(); ++i) {
            uint64_t value = 0;
            if (const uint64_t key = g_track.key(i); (key >> 56 == hidden || key >> 56 == mesh) && g_track.At(key, g_track.last(), &value))
                Log("witness: %s %u, %s %llx at the end", (uint32_t(key >> 16) & 0xffffff) == kLara ? "Lara" : "actor", uint32_t(key >> 16) & 0xffffff, kNames[key >> 56], value);
        }
        g_length = g_sentCount ? g_sent[g_sentCount - 1].at : 0;
        g_recorded = !g_lost;
        Log("witness: recorded frames %d to %d, %d facts, %d changes, %d messages in %u ms", g_track.first(), g_track.last(), int(g_track.keys()), int(g_track.changes()), int(g_sentCount), g_length);
        if (!g_told && g_sentCount) {
            EventMessage last{};
            last.type = EventType::scene;
            last.scene = {g_key.unit, g_key.cine, ScenePhase::ended, {g_spot[0], g_spot[1], g_spot[2]}, false, 0, 0};
            Keep(g_length + 1, last);
        }
    } else Log("witness: once more, %d frames compared, %d faults", int(g_judge.seen()), Faults());
    g_mode = Mode::off;
}
bool Shown() { return g_shownAt; }
bool Over() { return g_mode == Mode::off && g_shownAt; }

bool Steady() {
    static uint32_t since;
    ReadOwn(g_after);
    bool same = g_after.count == g_before.count;
    for (size_t i = 0; same && i < g_after.count; ++i) same = g_after.list[i].key >> 56 != piece || (g_before.Find(g_after.list[i].key) && g_before.Find(g_after.list[i].key)->value == g_after.list[i].value);
    if (!same) { g_before = g_after; since = stage::now; }
    return same && stage::now - since > kSteadyMs;
}
void Replay(const float at[3]) {
    Fresh(Mode::replay);
    memcpy(g_stands, at, sizeof g_stands);
    simpeer::Wear(g_costume);
    simpeer::Hold(g_gear);
    for (const coop::PoseEvent& p : g_poses) if (p.id) {
        EventMessage m{};
        m.type = EventType::pose;
        m.pose = p;
        simpeer::Tell(m);
    }
    ReadOwn(g_before);
    things::Before();
    g_maskCount = 0;
    NoteOwn();
    g_next = 0;
    g_startedAt = stage::now;
    g_askedBefore = scenes::Asked().times;
    g_ownScene = false;
    g_ownPlayedAt = stage::now;
    g_ticks = g_moves = 0;
}
bool ReplayOver() { return g_mode == Mode::off; }
void Stop() {
    if (g_mode != Mode::off) g_judge.Clear();
    g_mode = Mode::off;
}

int Messages() { return int(g_sentCount); }
int Frames() { return g_track.last() < 0 ? 0 : g_track.last() - g_track.first() + 1; }
int Seen() { return int(g_judge.seen()); }
int Faults() { return g_faults + g_toldWrong + things::Faults(); }
int NotHere() { return g_notHere + things::NotHere(); }

}  // namespace witness

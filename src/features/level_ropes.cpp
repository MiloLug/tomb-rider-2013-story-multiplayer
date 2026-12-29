#include "features/level_ropes.h"

#include <string.h>

#include "engine/engine.h"
#include "features/forced_scene.h"
#include "features/scene_materials.h"
#include "platform/log.h"

namespace level_ropes {
namespace {

using namespace engine;
using coop::RopeEntry;
using coop::RopesEvent;

constexpr uint32_t kEveryMs = 100, kWaitMs = 300, kKeptMs = 500;
constexpr uint32_t kDrawableOfEntity = 0x6c;
constexpr float kShortest = 0.001f;  // the engine draws none below it

// What the engine reads to dress a rope.
struct Look { float thick; int texture; uint32_t material, color; float length, width; bool smooth, highlight; };

struct Rope {
    uintptr_t at;       // the drawable; 0: free
    bool on, lent;
    bool hidden;        // for the scene
    uint32_t oddSince;  // the acting player has none here; 0: has one
} g_ropes[512];
SRWLOCK g_lock = SRWLOCK_INIT;  // switched and removed by the engine's threads; never held over a call into it
struct Stand { uintptr_t entity, at; } g_lent[coop::kRopeMax];  // by the number in their list; entity 0: none
uint32_t g_missingSince[coop::kRopeMax];
uint32_t g_keptAt;
bool g_refused, g_full;
coop::SceneQueue<RopesEvent> g_heard;
RopesEvent g_sent, g_theirs;
uint32_t g_sentAt, g_shownAt;
bool g_begun;

Rope* Find(uintptr_t at) {
    for (Rope& r : g_ropes) if (r.at == at) return &r;
    return nullptr;
}

void __thiscall OnSwitch(uintptr_t entity, bool on) {
    const uintptr_t rope = *reinterpret_cast<const uint32_t*>(entity + kDrawableOfEntity);
    if (rope && *reinterpret_cast<const uint32_t*>(rope) == Base() + table::kRope) {
        AcquireSRWLockExclusive(&g_lock);
        Rope* r = Find(rope);
        if (!r && (r = Find(0)) != nullptr) *r = {rope, on, false, false, 0};
        if (r) r->on = on; else g_full = true;
        ReleaseSRWLockExclusive(&g_lock);
    }
    fn::SwitchEntity(entity, on);
}
void __thiscall OnGoes(uintptr_t rope) {
    AcquireSRWLockExclusive(&g_lock);
    if (Rope* r = rope ? Find(rope) : nullptr) *r = {};
    ReleaseSRWLockExclusive(&g_lock);
    fn::RopeGoes(rope);
}
void __thiscall OnDraw(uintptr_t rope, void* matrix, void* info) {
    AcquireSRWLockShared(&g_lock);
    const Rope* r = Find(rope);
    // A level that goes takes the material of a lent one along.
    const bool draws = !r || (!r->hidden && (!r->lent || GetTickCount() - g_keptAt < kKeptMs));
    ReleaseSRWLockShared(&g_lock);
    if (draws) fn::DrawRope(rope, matrix, info);
}

bool Read(uintptr_t at, RopeEntry& out) {
    out = {};
    if (Get<float>(at + 0x70) < kShortest) return false;
    if (!ReadBytes(nullptr, uint32_t(at + 0x10), out.from, sizeof out.from) || !ReadBytes(nullptr, uint32_t(at + 0x20), out.to, sizeof out.to)) return false;
    out.thick = Get<float>(at + 0x34);
    out.length = Get<float>(at + 0x38);
    out.material = Get<uint32_t>(at + 0x3c);
    return out.thick > 0 && out.length > 0;
}
// of: which of g_ropes each is. material: still the address. False when there are more than fit.
template<class Wanted> bool List(RopesEvent& out, uint16_t* of, Wanted wanted) {
    bool fits = true;
    AcquireSRWLockShared(&g_lock);
    for (const Rope& r : g_ropes) {
        RopeEntry e;
        if (!r.at || !r.on || !wanted(r) || !Read(r.at, e)) continue;
        if (out.count == coop::kRopeMax) { fits = false; break; }
        if (of) of[out.count] = uint16_t(&r - g_ropes);
        out.ropes[out.count++] = e;
    }
    ReleaseSRWLockShared(&g_lock);
    return fits;
}
void TooMany() {
    static bool told;
    if (!told) Log("ropes: the level has more than fit, a friend sees the own ones");
    told = true;
}

// A level that goes takes its ropes along.
bool Stands(const Stand& s) {
    AcquireSRWLockShared(&g_lock);
    const Rope* r = s.at ? Find(s.at) : nullptr;
    const bool there = r && r->lent;
    ReleaseSRWLockShared(&g_lock);
    return there;
}
void Drop(Stand& s) {
    if (Stands(s)) { fn::SwitchEntity(s.entity, false); fn::ReleaseEntity(s.entity); }
    s = {};
}
void Stretch(Stand& s, const RopeEntry& e, uintptr_t material) {
    if (!Stands(s)) s = {};
    if (!s.entity) {
        s.entity = fn::CreateRope(0);
        s.at = s.entity ? Get<uint32_t>(s.entity + kDrawableOfEntity) : 0;
        if (!s.at || Get<uint32_t>(s.at) != Base() + table::kRope) { if (s.entity) fn::ReleaseEntity(s.entity); s = {}; return; }
        AcquireSRWLockExclusive(&g_lock);
        Rope* const r = Find(0);
        if (r) *r = {s.at, true, true, false, 0};
        ReleaseSRWLockExclusive(&g_lock);
        if (!r) { fn::ReleaseEntity(s.entity); s = {}; return; }
        Log("ropes: one from %.0f %.0f %.0f is not here and is shown for the scene", double(e.from[0]), double(e.from[1]), double(e.from[2]));
    }
    const Vector from{e.from[0], e.from[1], e.from[2], 0}, to{e.to[0], e.to[1], e.to[2], 0};
    const Look look{e.thick, 0, uint32_t(material), 0xffffffff, e.length, 1, false, false};
    fn::StretchRope(s.at, &from, &to, &look);
    fn::SwitchEntity(s.entity, true);
    fn::UpdateEntity(s.entity);
}
void GiveBack() {
    int hidden = 0, lent = 0;
    AcquireSRWLockExclusive(&g_lock);
    for (Rope& r : g_ropes) { hidden += r.hidden; r.hidden = false; r.oddSince = 0; }
    ReleaseSRWLockExclusive(&g_lock);
    for (Stand& s : g_lent) if (s.entity) { Drop(s); ++lent; }
    memset(g_missingSince, 0, sizeof g_missingSince);
    g_theirs = {};
    g_begun = g_refused = false;
    if (hidden || lent) Log("ropes: the player's own again: %d hidden ones, %d taken away", hidden, lent);
}
void Show(const RopesEvent& theirs, uint32_t now) {
    static RopesEvent own;
    static uint16_t of[coop::kRopeMax];
    uint8_t at[coop::kRopeMax];
    own = {};
    if (!List(own, of, [](const Rope& r) { return !r.lent; })) { TooMany(); return; }
    if (memcmp(&theirs, &g_theirs, sizeof theirs)) {
        // A lent one that swings stays the same one.
        Stand was[coop::kRopeMax];
        memcpy(was, g_lent, sizeof was);
        memset(g_lent, 0, sizeof g_lent);
        coop::MatchRopes(g_theirs.ropes, g_theirs.count, theirs.ropes, theirs.count, at);
        for (uint32_t i = 0; i < coop::kRopeMax; ++i) if (i < g_theirs.count && at[i] != coop::kNoRope) g_lent[at[i]] = was[i]; else Drop(was[i]);
        g_theirs = theirs;
    }
    const uint32_t since = g_begun ? now | 1 : (now - kWaitMs) | 1;  // a scene begins as it is there
    g_begun = true;
    coop::MatchRopes(own.ropes, own.count, theirs.ropes, theirs.count, at);
    bool there[coop::kRopeMax]{};
    AcquireSRWLockExclusive(&g_lock);
    for (uint32_t i = 0; i < own.count; ++i) {
        Rope& r = g_ropes[of[i]];
        if (at[i] != coop::kNoRope) { there[at[i]] = true; r.oddSince = 0; r.hidden = false; continue; }
        if (!r.oddSince) r.oddSince = since;
        const bool hide = now - r.oddSince >= kWaitMs - 1;
        if (hide && !r.hidden) Log("ropes: the one from %.0f %.0f %.0f is not in the acting player's game and is not drawn", double(own.ropes[i].from[0]), double(own.ropes[i].from[1]), double(own.ropes[i].from[2]));
        r.hidden = hide;
    }
    ReleaseSRWLockExclusive(&g_lock);
    g_refused = false;
    for (uint32_t i = 0; i < theirs.count; ++i) {
        if (there[i]) { Drop(g_lent[i]); g_missingSince[i] = 0; continue; }
        if (!g_missingSince[i]) g_missingSince[i] = since;
        if (now - g_missingSince[i] < kWaitMs - 1) continue;
        const uintptr_t material = scene_materials::Find(theirs.ropes[i].material);
        if (material) Stretch(g_lent[i], theirs.ropes[i], material); else { g_refused = true; Drop(g_lent[i]); }
    }
}

struct SlotSwap { uint32_t slot, original; void* replacement; };
const SlotSwap kSlots[] = {
    {slot::kRopeGoes, fn::RopeGoes.rva, reinterpret_cast<void*>(&OnGoes)},
    {slot::kDrawRope, fn::DrawRope.rva, reinterpret_cast<void*>(&OnDraw)},
    {slot::kSwitchEntity, fn::SwitchEntity.rva, reinterpret_cast<void*>(&OnSwitch)},
};

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::RopeGoes.rva, "\x85\xc9\x74\x07\x8b\x01\x6a\x01\xff\x50\x4c\xc3", 12},
        {fn::DrawRope.rva, "\x55\x8b\xec\xf3\x0f\x10\x05", 7},
        {fn::StretchRope.rva, "\x55\x8b\xec\x8b\x45\x08\x8b\xd1\x8b\x4d\x10", 11},
        {fn::CreateRope.rva, "\x53\x8b\xdc\x83\xec\x08\x83\xe4\xf0", 9},
        {fn::SwitchEntity.rva, "\x55\x8b\xec\x51\x56\x8b\xf1\x8a\x4d\x08\x8a\x46\x64\x88\x4e\x64", 16},
        {fn::UpdateEntity.rva, "\x56\x8b\xf1\xe8\xa8\x6b\xff\xff\x8b\x4e\x6c", 11},
        {fn::ReleaseEntity.rva, "\x85\xc9\x74\x07\x8b\x01\x6a\x01\xff\x50\x60\xc3", 12},
    };
    if (!SameBytes(base, signatures)) return false;
    for (const auto& s : kSlots) if (*reinterpret_cast<const uintptr_t*>(base + s.slot) != reinterpret_cast<uintptr_t>(base + s.original)) return false;
    return true;
}
bool Install() {
    for (const auto& s : kSlots) if (!SwapSlot(s.slot, s.original, s.replacement)) return false;
    return true;
}

void Receive(const RopesEvent& ropes) { g_heard.Add(ropes, GetTickCount()); }
void ForgetFriends() { g_heard.Clear(); }

void Send(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again) {
    const uint32_t now = GetTickCount();
    const uintptr_t handler = acted ? forced::Current(*acted) : 0;
    if (!handler || !SceneIsRead(handler)) { g_sent = {}; return; }
    if (!again && now - g_sentAt < kEveryMs) return;
    g_sentAt = now;
    static coop::EventMessage m;
    m = {};
    m.type = coop::EventType::ropes;
    RopesEvent& own = m.ropes;
    own.unit = acted->unit;
    own.cine = acted->cine;
    own.frame = uint32_t(SceneFrame(handler) > 0 ? SceneFrame(handler) : 0);
    if (!List(own, nullptr, [](const Rope& r) { return !r.lent; })) { TooMany(); return; }
    if (!again && coop::SameList(own, g_sent)) return;
    g_sent = own;
    for (uint32_t i = 0; i < own.count; ++i) own.ropes[i].material = scene_materials::IdOf(own.ropes[i].material);
    world.SendToAll(peers, m);
}
void Update(uintptr_t shown, coop::SceneKey key, bool between) {
    const uint32_t now = GetTickCount();
    const int frame = shown ? SceneFrame(shown) : 0;
    const RopesEvent* theirs = frame > 0 ? g_heard.Soonest(key, frame, now) : nullptr;
    if (!theirs) {
        if (!between) GiveBack();
        else if (LaraInstance()) g_keptAt = now;
        return;
    }
    g_keptAt = now;
    if (now - g_shownAt < kEveryMs && g_begun) return;
    g_shownAt = now;
    Show(*theirs, now);
}

#ifdef TRCOOP_AUTOTEST
bool Shown(RopesEvent& out) {
    out = {};
    return List(out, nullptr, [](const Rope& r) { return !r.hidden; });
}
bool Refused() { return g_refused; }
int Lent() {
    int lent = 0;
    for (const Rope& r : g_ropes) lent += r.at && (r.hidden || r.lent);
    return lent;
}
#endif

}  // namespace level_ropes

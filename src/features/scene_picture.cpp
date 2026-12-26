#include "features/scene_picture.h"

#include <math.h>
#include <string.h>

#include "engine/engine.h"
#include "features/scene_hair.h"
#include "platform/log.h"

namespace scene_picture {
namespace {

using namespace engine;
using coop::PictureEntry;
using coop::PictureEvent;
using coop::PictureSlot;
using coop::kPictureKinds;
using coop::kPicturePriorities;

constexpr uint32_t kBytes[kPictureKinds] = {0x8e0, 0x38, 0x5c, 0x38, 0x4c, 0x5c, 0xa0, 0x248, 0x60, 0xa8, 0x60, 0x44, 0x2c};
constexpr uint32_t kBlockEntry = 0x8c0, kFired = 2;  // kFired: a node's message
constexpr uint32_t kTarget = 0x28, kTargetBone = 0x2c;  // of a record of kind kPictureFocus

struct Place {
    coop::PictureLoan loan;
    PictureEntry shown;    // the acting player's, as last put here; block 0: nothing
    uint32_t since;        // when the two pictures began to differ, valid with `differs`
    bool differs;
    bool noted;            // its block is not here
    uint64_t ownTarget;    // PoolKey of whom the own record follows
} g_places[kPictureKinds][kPicturePriorities];
bool g_lends;
coop::PictureQueue g_heard;
const PictureEvent* g_shown;
coop::SceneKey g_key;  // of the scene shown
PictureEvent g_sent;
bool g_told;  // g_sent is of the scene that runs
uint32_t g_last[kPictureKinds][kPicturePriorities];  // the block a script had on, to tell its fade-out
uint32_t g_shownAt;
DWORD g_thread;
coop::BlackLeft g_black[kPicturePriorities];
constexpr float kBlackOut = .5f;

uintptr_t Set() {
    const uintptr_t render = Get<uint32_t>(Base() + at::kPicture);
    return render ? render + 0x10 + 0x630 : 0;
}
PictureSlot* SlotAt(uintptr_t set, size_t kind, size_t priority) {
    return reinterpret_cast<PictureSlot*>(uintptr_t(Get<uint32_t>(set + 4 * (kind * kPicturePriorities + priority))));
}
template<class Visit> void EachSlot(Visit visit) {
    const uintptr_t set = Set();
    for (size_t k = 0; set && k < kPictureKinds; ++k)
        for (size_t p = 0; p < kPicturePriorities; ++p)
            if (PictureSlot* slot = SlotAt(set, k, p)) visit(slot, k, p, g_places[k][p]);
}
float Now(const PictureSlot& s) { return s.Fading() ? s.start + (s.target - s.start) * s.t : s.target; }

uint32_t& TargetOf(void* slot) { return *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(slot) + kTarget); }
void NoteOwnTarget(Place& place, size_t kind) {
    if (kind == coop::kPictureFocus && place.loan.active()) place.ownTarget = TargetOf(place.loan.own()) ? PoolKey(TargetOf(place.loan.own())) : 0;
}
// The engine would follow somebody who left while the record was kept.
void CheckOwnTarget(Place& place, size_t kind) {
    if (kind != coop::kPictureFocus || !place.loan.active()) return;
    uint32_t& target = TargetOf(place.loan.own());
    if (target && InstanceOf(place.ownTarget) != target) target = 0;
}
void SeeOthers(PictureSlot* slot, Place& place) {
    if (place.loan.Overwritten(slot)) place.loan.Drop();
}
void SwapAll(bool back) {
    EachSlot([&](PictureSlot* slot, size_t k, size_t, Place& place) {
        if (!back) SeeOthers(slot, place);
        CheckOwnTarget(place, k);
        place.loan.Swap(slot);
        if (back) NoteOwnTarget(place, k);
    });
}
// An own script meets its own picture, and what it makes of that is kept for afterwards.
template<class Run> void AsOwn(Run run) {
    const bool lent = g_lends && GetCurrentThreadId() == g_thread;
    if (lent) SwapAll(false);
    run();
    if (lent) SwapAll(true);
}
template<uint32_t Original> void __fastcall OnNode(void* node, void*, int message, void* data) {
    const Thiscall<void(void*, int, void*)> original{Original};
    if (!g_lends || message != int(kFired)) { original(node, message, data); return; }
    AsOwn([&] { original(node, message, data); });
}

// The values of one kind in a block, 0 when it is not loaded or no such block.
uintptr_t EntryOf(uint32_t block, uint32_t kind, int* priority) {
    const uintptr_t data = fn::ResourceData(block);
    const uint32_t list = Get<uint32_t>(data), count = Get<uint32_t>(data ? data + 4 : 0);
    *priority = Get<int>(data ? data + 8 : 0);
    if (!list || list != data + 16 || count > coop::kPictureMax || *priority < 0 || *priority >= int(kPicturePriorities)) return 0;
    for (uint32_t i = 0; i < count; ++i) if (Get<uint32_t>(list + i * kBlockEntry) == kind) return list + i * kBlockEntry;
    return 0;
}
struct OneEntry { uint32_t list, count; int32_t priority; };
bool Put(uintptr_t set, const PictureEntry& theirs) {
    int priority;
    const OneEntry one{uint32_t(EntryOf(theirs.block, theirs.kind, &priority)), 1, theirs.priority};
    static uint8_t probe[kBlockEntry];
    if (!one.list || !ReadBytes(nullptr, one.list, probe, sizeof probe)) return false;
    fn::ApplyPicture(set, &one, theirs.block, 0, 0, 0.f, 0, theirs.priority, nullptr);
    return true;
}
void Aim(PictureSlot* slot, size_t priority) {
    const coop::PictureTarget& focus = g_shown->focus[priority];
    uintptr_t target = focus.id == coop::kLaraLook ? LaraInstance() : 0;
    if (focus.id && !target && fn::PlacementOf(int(g_shown->unit), int(focus.id))) target = FindInstance(focus.id);
    const uint32_t bones = target ? Get<uint16_t>(DrawableEntry(target) + 0x38) : 0;
    TargetOf(slot) = uint32_t(target);
    *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(slot) + kTargetBone) = focus.bone < bones ? focus.bone : 0;
}
void Lend(uintptr_t set, PictureSlot* slot, size_t kind, Place& place, const PictureEntry& theirs, uint32_t late) {
    const bool first = !place.loan.active() || !place.shown.block;
    float now = first ? float(theirs.from) / 255.f : Now(*slot);
    const uint32_t left = theirs.fadeMs > late ? theirs.fadeMs - late : 0;
    if (first && theirs.fadeMs) now += (theirs.strength - now) * (1 - float(left) / float(theirs.fadeMs));
    if (!place.loan.active()) { place.loan.Take(slot, kBytes[kind]); NoteOwnTarget(place, kind); }
    if ((first || slot->block != theirs.block) && !Put(set, theirs)) {
        CheckOwnTarget(place, kind);
        place.loan.Return(slot);
        if (!place.noted) Log("scenes: picture block %u of kind %u is not here", theirs.block, unsigned(kind));
        place.noted = true;
        return;
    }
    slot->on = 1;
    slot->Fade(now, theirs.strength, left, theirs.ease);
    place.loan.Lent(slot);
    place.shown = theirs;
    Log("scenes: picture kind %u at %u: block %u to %.2f in %u ms, as the acting player sees it", unsigned(kind), theirs.priority, theirs.block,
        double(theirs.strength), left);
}
void Hide(PictureSlot* slot, size_t kind, Place& place) {
    place.loan.Take(slot, kBytes[kind]);
    NoteOwnTarget(place, kind);
    slot->on = 0;
    slot->Fade(0, 0, 0, 0);
    place.loan.Lent(slot);
    place.shown = {};
    Log("scenes: own picture kind %u, block %u, is off as for the acting player", unsigned(kind), slot->block);
}
// The own scripts follow the scene as well, so only a difference that lasts is lent; from then on every change at once.
void Follow(uintptr_t set, PictureSlot* slot, size_t kind, size_t priority, Place& place, const PictureEntry* theirs, bool first, uint32_t now) {
    SeeOthers(slot, place);
    const bool lent = place.loan.active();
    if (theirs && !theirs->strength && !(lent && place.shown.block == theirs->block)) theirs = nullptr;  // a fade-out not shown here
    const PictureSlot& own = lent ? *place.loan.own() : *slot;
    const bool shows = own.block && own.Shows();
    if (theirs ? shows && own.block == theirs->block && own.target == theirs->strength : !shows) {
        CheckOwnTarget(place, kind);
        if (lent) place.loan.Return(slot);
        place.differs = false;
        return;
    }
    if (!place.differs) { place.differs = true; place.since = now; }
    if (!lent) {
        if (!own.block && own.Shows()) return;  // a menu's or the scene's own
        if (!first && (now - place.since < coop::kPictureSettleMs || !g_heard.fresh(g_key, now))) return;
    }
    if (theirs ? !lent || !coop::SamePicture(place.shown, *theirs) : !lent || place.shown.block) {
        if (theirs) Lend(set, slot, kind, place, *theirs, now - g_heard.since(g_key)); else Hide(slot, kind, place);
    }
    if (kind == coop::kPictureFocus && place.loan.active() && place.shown.block) Aim(slot, priority);
}

// A record of colours that leaves nothing of the picture: its curve gives every brightness the same value.
uint32_t Covers(const PictureSlot& own) {
    constexpr size_t kColour = 0, kUsesCurve = 0x30, kCurve = 0x48, kSteps = 256;
    static_assert(kBytes[kColour] >= kCurve + kSteps * sizeof(float), "the engine's layout");
    const auto* bytes = reinterpret_cast<const uint8_t*>(&own);
    if (!own.block || !own.on || own.target <= 0 || !bytes[kUsesCurve]) return 0;
    const auto* curve = reinterpret_cast<const float*>(bytes + kCurve);
    for (size_t i = 1; i < kSteps; ++i) if (curve[i] != curve[0]) return 0;
    return own.block;
}

struct Slot { uint32_t slot, original; void* replacement; };
const Slot kSlots[] = {
    {slot::kPictureOn, fn::RunPictureOn.rva, reinterpret_cast<void*>(&OnNode<fn::RunPictureOn.rva>)},
    {slot::kPicturePart, fn::RunPicturePart.rva, reinterpret_cast<void*>(&OnNode<fn::RunPicturePart.rva>)},
    {slot::kPictureOff, fn::RunPictureOff.rva, reinterpret_cast<void*>(&OnNode<fn::RunPictureOff.rva>)},
};

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::ResourceData.rva, "\x55\x8b\xec\x8b\x4d\x08\x33\xd2\x8b\xc1\xf7\x35", 12},
        {fn::ApplyPicture.rva, "\x55\x8b\xec\x83\xec\x0c\x8b\xd1\x8b\x4d\x08\x89\x55\xf8\x85\xc9", 16},
        {fn::RunPictureOn.rva, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\xf1\x83\xf8\x02\x0f\x85\x90\x00", 16},
        {fn::RunPicturePart.rva, "\x55\x8b\xec\x83\x7d\x08\x02\x56\x8b\xf1\x75\x75\xf6\x46\x14\x01", 16},
        {fn::RunPictureOff.rva, "\x55\x8b\xec\x83\xec\x0c\x8b\x45\x08\x56\x8b\xf1\x89\x75\xf4\x83", 16},
    };
    if (!SameBytes(base, signatures)) return false;
    for (const auto& s : kSlots)
        if (*reinterpret_cast<const uintptr_t*>(base + s.slot) != reinterpret_cast<uintptr_t>(base + s.original)) return false;
    return true;
}
bool Install() {
    for (const auto& s : kSlots) if (!SwapSlot(s.slot, s.original, s.replacement)) return false;
    return true;
}

void Receive(const PictureEvent& picture) { g_heard.Add(picture, GetTickCount()); }
void ForgetFriends() { g_heard.Forget(); }
void Stopped() {
    g_told = false;
    memset(g_last, 0, sizeof g_last);
}

void GiveBack() {
    g_shown = nullptr;
    scene_hair::GiveBack();
    if (!g_lends) return;
    EachSlot([](PictureSlot* slot, size_t k, size_t, Place& place) {
        CheckOwnTarget(place, k);
        place.loan.Return(slot);
        place = {};
    });
    g_lends = false;
    g_heard.Clear(g_key);
    Log("scenes: the own picture is back");
}

void WatchBlack(coop::BlackLeft::Shows scene, uint32_t starts, bool loading) {
    const uintptr_t set = Set();
    for (size_t p = 0; set && p < kPicturePriorities; ++p) {
        PictureSlot* slot = SlotAt(set, 0, p);
        if (!slot) continue;
        Place& place = g_places[0][p];
        SeeOthers(slot, place);
        const PictureSlot& own = place.loan.active() ? *place.loan.own() : *slot;
        const uint32_t before = g_black[p].left();
        if (g_black[p].Step(GetTickCount(), scene, starts, Covers(own), loading)) {
            Log("scenes: block %u, which covers the picture since the friend's scene, is taken off", before);
            AsOwn([&] { fn::ReleasePicture(set, kBlackOut, 0, 0, int(p)); });
        } else if (g_black[p].left() != before) {
            if (before) Log("scenes: block %u no longer covers the picture", before);
            else Log("scenes: block %u covers the picture in the friend's scene", g_black[p].left());
        }
    }
}
void ForgetBlack() { for (auto& black : g_black) black.Forget(); }

void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, int frame, bool again) {
    static coop::EventMessage m;
    m = {};
    m.type = coop::EventType::picture;
    PictureEvent& now = m.picture;
    now.unit = key.unit;
    now.cine = key.cine;
    now.frame = uint32_t(frame > 0 ? frame : 0);
    now.hair = scene_hair::Look();
    EachSlot([&](PictureSlot* slot, size_t k, size_t p, Place&) {
        uint32_t& last = g_last[k][p];
        if (slot->block || slot->target > 0 || !slot->Fading()) last = slot->block;
        if (!last || !slot->Shows()) return;
        PictureEntry& e = now.entries[now.count++];
        const uint32_t ms = slot->FadeMs();
        e = {last, slot->block ? fminf(fmaxf(slot->target, 0.f), 1.f) : 0.f, uint16_t(ms < coop::kPictureFadeMs ? ms : coop::kPictureFadeMs), uint8_t(k), uint8_t(p),
             uint8_t(slot->ease >= 0 && slot->ease <= int(coop::kEaseMax) ? slot->ease : 0), uint8_t(fminf(fmaxf(Now(*slot), 0.f), 1.f) * 255.f), {}};
        if (k != coop::kPictureFocus) return;
        const uint32_t target = TargetOf(slot), bone = Get<uint32_t>(uint32_t(uintptr_t(slot)) + kTargetBone);
        if (!target || InstanceOf(PoolKey(target)) != target || bone > INT16_MAX) return;
        const uint32_t id = target == LaraInstance() ? coop::kLaraLook : InstanceId(target);
        if (id <= INT32_MAX) now.focus[p] = {id, bone};
    });
    if (!again && g_told && coop::SamePicture(g_sent, now)) return;
    g_sent = now;
    g_told = true;
    world.SendToAll(peers, m);
}

void Show(coop::SceneKey key, int frame) {
    const uintptr_t set = Set();
    const uint32_t now = GetTickCount();
    if (g_lends && !(g_key == key)) GiveBack();
    const bool first = !g_shown;
    g_shown = set ? g_heard.At(key, frame, now) : nullptr;
    if (!g_shown) return;
    const float seconds = g_lends ? float(now - g_shownAt) / 1000.f : 0.f;
    g_shownAt = now;
    g_thread = GetCurrentThreadId();
    g_lends = true;
    g_key = key;
    scene_hair::Show(g_shown->hair, first, g_heard.fresh(g_key, now), now);
    const PictureEntry* theirs[kPictureKinds][kPicturePriorities]{};
    for (uint32_t i = 0; i < g_shown->count; ++i) theirs[g_shown->entries[i].kind][g_shown->entries[i].priority] = &g_shown->entries[i];
    EachSlot([&](PictureSlot* slot, size_t k, size_t p, Place& place) {
        place.loan.Pass(seconds);
        Follow(set, slot, k, p, place, theirs[k][p], first, now);
    });
}

#ifdef TRCOOP_AUTOTEST
uint32_t Block(int kind, int priority) {
    const uintptr_t set = Set();
    const PictureSlot* slot = set ? SlotAt(set, size_t(kind), size_t(priority)) : nullptr;
    return slot && slot->Shows() ? slot->block : 0;
}
double Strength(int kind, int priority) {
    const uintptr_t set = Set();
    const PictureSlot* slot = set ? SlotAt(set, size_t(kind), size_t(priority)) : nullptr;
    return slot && slot->on ? double(Now(*slot)) : 0;
}
double Sum() {
    uint32_t sum = 2166136261u;
    EachSlot([&](PictureSlot* slot, size_t k, size_t p, Place&) {
        if (!slot->Shows()) return;
        static uint8_t bytes[coop::kPictureBytes];
        memcpy(bytes, slot, kBytes[k]);
        memset(bytes, 0, sizeof(PictureSlot));  // the fade differs from frame to frame
        if (k == coop::kPictureFocus) memset(bytes + kTarget, 0, 4);
        const uint32_t name[] = {uint32_t(k), uint32_t(p), slot->block, uint32_t(slot->target * 1000)};
        for (uint32_t v : name) sum = (sum ^ v) * 16777619u;
        for (size_t i = 0; i < kBytes[k]; ++i) sum = (sum ^ bytes[i]) * 16777619u;
    });
    return sum;
}
uintptr_t Target(int priority) {
    PictureSlot* slot = Set() ? SlotAt(Set(), coop::kPictureFocus, size_t(priority)) : nullptr;
    return slot && slot->Shows() ? TargetOf(slot) : 0;
}
int Lent() {
    int lent = 0;
    for (const auto& kind : g_places) for (const Place& place : kind) lent += place.loan.active();
    return lent;
}
uint32_t Kinds(uint32_t block, int* priority) {
    uint32_t kinds = 0;
    for (uint32_t k = 0; k < kPictureKinds; ++k) if (EntryOf(block, k, priority)) kinds |= 1u << k;
    return kinds;
}
void Put(uint32_t block, float seconds) {
    const uintptr_t data = fn::ResourceData(block);
    int priority = 0;
    if (Kinds(block, &priority)) AsOwn([&] { fn::ApplyPicture(Set(), reinterpret_cast<const void*>(data), block, 0, 0, seconds, 0, Get<int>(data + 8), nullptr); });
}
void TakeOff(uint32_t block) {
    int priority = 0;
    const uint32_t kinds = Kinds(block, &priority), at = uint32_t(Get<int>(fn::ResourceData(block) + 8));
    if (kinds) AsOwn([&] { for (int k = 0; k < int(kPictureKinds); ++k) if (kinds >> k & 1) fn::ReleasePicture(Set(), 0.f, 0, k, int(at)); });
}
void Colour(int kind, int priority, bool on) {
    PictureSlot* slot = Set() ? SlotAt(Set(), size_t(kind), size_t(priority)) : nullptr;
    if (!slot) return;
    slot->on = 1;
    slot->block = 0;
    slot->Fade(on ? 1.f : 0.f, on ? 1.f : 0.f, 0, 0);
}
#endif

}  // namespace scene_picture

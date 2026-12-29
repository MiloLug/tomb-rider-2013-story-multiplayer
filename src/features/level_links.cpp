#include "features/level_links.h"

#include <windows.h>
#include <string.h>

#include "core/animation.h"
#include "engine/engine.h"
#include "features/forced_scene.h"
#include "features/loads.h"
#include "features/scene_models.h"
#include "features/visual.h"
#include "platform/log.h"

namespace level_links {
namespace {

using namespace engine;
using coop::LinksEvent;

constexpr uint32_t kEveryMs = 100, kMadeHere = 1u << 30;  // ids from here on are counters of each game
constexpr uint32_t kOffset = 0x50, kFlags = 0xac;         // of a link; flag 1: the offset counts
constexpr float kNone[3]{};

coop::SceneQueue<LinksEvent, 32> g_heard;
LinksEvent g_sent;
uint32_t g_sentAt, g_shownAt;
struct Loan { uint64_t handle; float own[16], lent[16]; } g_loans[coop::kLinkMax];  // handle 0: free
bool g_said;
LinksEvent g_theirs;  // for this frame
uintptr_t g_scene;  // played or shown here in this frame; 0 also for one that lets the friend walk on

uintptr_t LinkOf(uintptr_t instance) {
    const uintptr_t link = fn::LinkPart(instance), holder = link ? Get<uint32_t>(link + 0x94) : 0;
    const uint16_t is = holder ? FlagsOf(holder) : 0;
    return is & kCinematicActor && !(is & kPlayer) && Get<uint8_t>(link + kFlags) & 1 ? link : 0;
}
void Sit(float (&is)[16], const coop::HungThing& as) {
    animation::Bone bone;
    memcpy(bone.values, as.place.values, sizeof bone.values);
    animation::Unpack(bone, kNone, is);
}
// visit(id, instance, link)
template<class Visit> void EachHung(Visit visit) {
    EachInstance([&](uintptr_t instance, uint16_t flags) {
        if (flags & (kRemoving | kSection | kPlayer) || visual::Owns(instance)) return;
        if (Level(instance)) visit(InstanceId(instance), instance, fn::LinkPart(instance));
    });
}
uint32_t ActorId(uintptr_t handler, uintptr_t actor) {
    for (int i = 0, id; i < ActorCount(handler) && i < 32; ++i) if (scene_models::ActorOf(handler, i, &id) == actor && id > 0) return uint32_t(id);
    return 0;
}
// false: it hangs in a way that cannot be told.
bool Read(uintptr_t link, coop::HungThing& out) {
    float place[16];
    animation::Bone bone;
    const uint32_t holder = ActorId(g_scene, Get<uint32_t>(link + 0x94));
    const uint8_t atKind = Get<uint8_t>(link + 0xaa), byKind = Get<uint8_t>(link + 0xab);
    if (!holder || Get<int16_t>(link + 0xa6) < 0 || Get<int16_t>(link + 0xa8) < -1 || atKind > uint8_t(coop::LinkKind::markerPlace) || byKind > uint8_t(coop::LinkKind::markerPlace) ||
        !ReadBytes(nullptr, link + kOffset, place, sizeof place) || !animation::Pack(place, kNone, bone)) return false;
    out = {0, holder, Get<uint16_t>(link + 0xa6), Get<uint16_t>(link + 0xa8), coop::LinkKind(atKind), coop::LinkKind(byKind), {}, {}};
    memcpy(out.place.values, bone.values, sizeof bone.values);
    return true;
}
void GiveBack() {
    int back = 0;
    for (Loan& l : g_loans) {
        const uintptr_t instance = l.handle ? InstanceOf(l.handle) : 0, link = instance ? fn::LinkPart(instance) : 0;
        if (link && !memcmp(reinterpret_cast<void*>(link + kOffset), l.lent, sizeof l.lent)) { memcpy(reinterpret_cast<void*>(link + kOffset), l.own, sizeof l.own); ++back; }
        l.handle = 0;
    }
    if (back) Log("links: %d things sit on the scene's actors as in the own game again", back);
    g_said = false;
}
void Show(const LinksEvent& theirs) {
    int lent = 0;
    EachHung([&](uint32_t id, uintptr_t instance, uintptr_t link) {
        for (uint32_t i = 0; i < theirs.count; ++i) {
            const coop::HungThing& t = theirs.things[i];
            if (t.id != id || !HangsAs(instance, t)) continue;
            float to[16];
            Sit(to, t);
            const uint64_t handle = PoolKey(instance);
            Loan* use = nullptr;
            for (Loan& l : g_loans) if (l.handle == handle) use = &l;
            for (Loan& l : g_loans) if (!use && !l.handle) { use = &l; l.handle = handle; memset(l.lent, 0, sizeof l.lent); }
            if (!use) return;
            float (&is)[16] = *reinterpret_cast<float (*)[16]>(link + kOffset);
            if (memcmp(is, use->lent, sizeof is)) memcpy(use->own, is, sizeof is);  // the game hung it on anew
            memcpy(use->lent, to, sizeof to);
            memcpy(is, to, sizeof to);
            ++lent;
            return;
        }
    });
    if (lent && !g_said) { g_said = true; Log("links: %d things sit on the scene's actors as in the acting player's game", lent); }
}

}  // namespace

bool Level(uintptr_t instance) {
    const uint32_t id = InstanceId(instance);
    const uintptr_t link = g_scene && id && id < kMadeHere && !visual::Owns(instance) ? LinkOf(instance) : 0;
    coop::HungThing as;
    return link && Read(link, as);
}
const coop::HungThing* Theirs(uint32_t id) {
    for (uint32_t i = 0; i < g_theirs.count; ++i) if (g_theirs.things[i].id == id) return &g_theirs.things[i];
    return nullptr;
}
bool HolderIsHere(const coop::HungThing& as) { return g_scene && scene_models::WithId(g_scene, as.holder); }
bool HangsAs(uintptr_t instance, const coop::HungThing& as) {
    const uintptr_t link = fn::LinkPart(instance);
    return link && HolderIsHere(as) && Get<uint32_t>(link + 0x94) == scene_models::WithId(g_scene, as.holder) && Get<uint16_t>(link + 0xa6) == as.at &&
           Get<uint16_t>(link + 0xa8) == as.by && Get<uint8_t>(link + 0xaa) == uint8_t(as.atKind) && Get<uint8_t>(link + 0xab) == uint8_t(as.byKind);
}
bool Hang(uintptr_t made, const coop::HungThing& as) {
    const uintptr_t holder = g_scene ? scene_models::WithId(g_scene, as.holder) : 0, link = fn::LinkPart(made);
    if (!holder || !link || !fn::CollisionPart(made)) return false;
    if ((as.atKind == coop::LinkKind::bone && as.at >= loads::JointsOf(ObjectNumber(holder))) || (as.byKind == coop::LinkKind::bone && as.by != 0xffff && as.by >= loads::JointsOf(ObjectNumber(made)))) return false;
    fn::HangOn(link, holder, int(as.atKind), int16_t(as.at), int(as.byKind), int16_t(as.by));
    Sit(*reinterpret_cast<float (*)[16]>(link + kOffset), as);
    *reinterpret_cast<uint8_t*>(link + kFlags) |= 1;
    return true;
}

void Receive(const LinksEvent& links) { g_heard.Add(links, GetTickCount()); }
void ForgetFriends() { g_heard.Clear(); }

void Send(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again) {
    const uint32_t now = GetTickCount();
    const uintptr_t handler = acted ? forced::Current(*acted) : 0;
    g_scene = handler && SceneIsRead(handler) && SceneTakesPlayer(handler) ? handler : 0;
    if (!g_scene) { g_sent = {}; return; }
    if (!again && now - g_sentAt < kEveryMs) return;
    g_sentAt = now;
    static coop::EventMessage m;
    m = {};
    m.type = coop::EventType::links;
    LinksEvent& own = m.links;
    own.unit = acted->unit;
    own.cine = acted->cine;
    own.frame = uint32_t(SceneFrame(handler) > 0 ? SceneFrame(handler) : 0);
    bool full = false;
    EachHung([&](uint32_t id, uintptr_t, uintptr_t link) {
        coop::HungThing as;
        if (!Read(link, as)) return;
        for (uint32_t i = 0; i < own.count; ++i) if (own.things[i].id == id) return;
        if (own.count == coop::kLinkMax) { full = true; return; }
        as.id = id;
        own.things[own.count++] = as;
    });
    static bool noted;
    if (full && !noted) Log("links: more things hang on the scene's actors than the %u that can be told", unsigned(coop::kLinkMax));
    noted = full;
    if (again ? !own.count : coop::SameList(own, g_sent) || !(own.count || g_sent.count)) return;
    g_sent = own;
    world.SendToAll(peers, m);
}
void Update(uintptr_t shown, coop::SceneKey key, bool between) {
    const uint32_t now = GetTickCount();
    const int frame = shown ? SceneFrame(shown) : 0;
    const LinksEvent* theirs = frame > 0 ? g_heard.Soonest(key, frame, now) : nullptr;
    if (shown) g_scene = shown;
    if (!theirs) { if (!between) { GiveBack(); g_theirs = {}; } return; }
    g_theirs = *theirs;
    if (now - g_shownAt < kEveryMs && g_said) return;
    g_shownAt = now;
    Show(*theirs);
}

#ifdef TRCOOP_AUTOTEST
bool Hung(uintptr_t instance, float (&seat)[3]) {
    const uintptr_t link = LinkOf(instance);
    coop::HungThing as;
    if (!link || !Read(link, as)) return false;
    float sits[16];
    Sit(sits, as);
    const float where = float(as.holder % 97 * 7 + as.at * 5 + uint32_t(as.atKind)) * 1000;  // another actor or bone is far off
    for (int a = 0; a < 3; ++a) seat[a] = where + sits[12 + a] + 100 * (sits[a] + sits[4 + a]);
    return true;
}
int Lent() {
    int lent = 0;
    for (const Loan& l : g_loans) lent += l.handle != 0;
    return lent;
}
#endif

}  // namespace level_links

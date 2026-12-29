#include "features/scene_props.h"

#include <string.h>

#include "engine/engine.h"
#include "features/attachments.h"
#include "features/loads.h"
#include "features/visual.h"
#include "platform/log.h"

namespace scene_props {
namespace {

using namespace engine;
using coop::PropEntry;
using coop::PropsEvent;
using coop::kPropMax;

constexpr int kLara = -1, kFirstThing = -107;  // as a scene names her and what she owns
constexpr uint32_t kNoStream = 0, kAnyStream = ~0u;
constexpr uint32_t kAgainMs = 500, kPatienceMs = 3000;

struct StandIn {
    uint64_t handle;
    uint32_t stream;  // of the scene it was made for
    PropEntry entry;
    bool given;       // the scene has it, and asks for it again when it lets go of it
};
StandIn g_standIns[kPropMax * 2];  // of two scenes, while one takes over from the other
coop::PerScene<PropsEvent> g_heard;
PropsEvent g_sent;
bool g_told;
uint32_t g_serves;                 // stream of the scene that may be given stand-ins
uint32_t g_question = kAnyStream;
uint32_t g_failedAt[kPropMax];
uint32_t g_settled, g_servesSince;  // settled: stream of the scene whose things are chosen
DWORD g_thread;
loads::Book g_loads("stand-in", false, 30);

bool Holds(uint32_t stream) {
    const uintptr_t at = stream ? fn::SceneStream(stream) : 0;
    return at && StreamHandler(at);
}
bool Whole(uintptr_t instance) {
    return fn::CollisionPart(instance) && fn::TransformPart(instance) && fn::StreamPart(instance) && fn::DrawablePart(instance);
}

uintptr_t __cdecl OnThing(int id, int thing) {
    const uintptr_t own = fn::SceneThing(id, thing);
    const uint32_t number = uint32_t(thing - kFirstThing);
    if (id != kLara || number >= kPropMax || GetCurrentThreadId() != g_thread) return own;
    const bool asks = g_question != kAnyStream;
    for (const StandIn& s : g_standIns) {
        if (!s.given || s.entry.thing != number || (asks ? s.stream != g_question : !Holds(s.stream))) continue;
        if (const uintptr_t instance = visual::Resolve(s.handle)) return instance;
    }
    if (!g_serves || (asks && g_question != g_serves)) return own;
    for (StandIn& s : g_standIns) {
        const uintptr_t instance = s.handle && s.stream == g_serves && s.entry.thing == number ? visual::Resolve(s.handle) : 0;
        if (!instance) continue;
        s.given = true;
        return instance;
    }
    return own;
}

// Hers may be another axe, or a bow with other parts.
bool OwnServes(const PropEntry& entry) {
    const uintptr_t own = fn::SceneThing(kLara, int(entry.thing) + kFirstThing);
    return own && (!KnownObject(entry.object) || (ObjectNumber(own) == entry.object && Get<uint8_t>(MeshEntry(own) + 0x14) == entry.model && Get<uint64_t>(MeshEntry(own) + 0x20) == entry.hidden));
}
bool HasStandIn(uint32_t stream, uint32_t thing) {
    for (const StandIn& s : g_standIns) if (s.handle && s.stream == stream && s.entry.thing == thing) return true;
    return false;
}
void Dress(uintptr_t instance, const PropEntry& entry) {
    memcpy(reinterpret_cast<void*>(MeshEntry(instance) + 0x20), &entry.hidden, sizeof entry.hidden);
    KeepFromSave(instance);
}
void Make(const PropEntry& entry, uint32_t stream, uint32_t now) {
    StandIn* free = nullptr;
    for (StandIn& s : g_standIns) if (!s.handle) free = &s;
    const uintptr_t lara = LaraInstance();
    if (!free || !lara || (g_failedAt[entry.thing] && now - g_failedAt[entry.thing] < kAgainMs)) return;
    const uint32_t object = loads::Object(entry.object);
    if (!g_loads.Ready(entry.object) || !object || !loads::MeshOf(entry.object, entry.model)) return;
    Vector position{};
    Read(lara, position);
    const uintptr_t instance = attachments::Harmless(object) ? visual::Spawn(object, entry.model, position, {}, Get<uint16_t>(fn::StreamPart(lara) + 0x12)) : 0;
    if (instance) { visual::SetUp(instance); visual::SetSolid(instance, false); }
    if (!instance || !Whole(instance)) {
        if (instance) visual::Retire(instance);
        if (!g_failedAt[entry.thing]) Log("scenes: object %u cannot stand in for thing %u", entry.object, entry.thing);
        g_failedAt[entry.thing] = now | 1;
        return;
    }
    *reinterpret_cast<uint8_t*>(DrawableEntry(instance) + 0xee) |= kNoDraw;  // the scene shows it with its first frame
    Dress(instance, entry);
    *free = {visual::Handle(instance), stream, entry, false};
    Log("scenes: object %u stands in for thing %u of the scene", entry.object, entry.thing);
}
const PropsEvent* Heard(coop::SceneKey key) {
    const PropsEvent* heard = g_heard.Find(key);
    return heard && heard->count ? heard : nullptr;
}

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {{fn::SceneThing.rva, "\x55\x8b\xec\x8b\x0d\xd8\x96", 7}};
    return SameBytes(base, signatures);
}
void Install() {
    static const bool there = SwapSlot(slot::kSceneThing, fn::SceneThing.rva, reinterpret_cast<void*>(&OnThing));
    static const bool told = (Log("scenes: %s", there ? "stand-ins for missing things on" : "no stand-ins, the pointer is not as known"), true);
    (void)told;
}

void Receive(const PropsEvent& props) {
    g_heard.Of({props.unit, props.cine}) = props;
}
void ForgetFriends() { g_heard.Clear(); }
void Stopped() { g_told = false; }

void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, uintptr_t handler, bool again) {
    coop::EventMessage m{};
    m.type = coop::EventType::props;
    PropsEvent& now = m.props;
    now.unit = key.unit;
    now.cine = key.cine;
    for (int i = 0; i < ActorCount(handler) && i < 32; ++i) {
        const uintptr_t actor = ActorEntry(handler, i);
        const uint32_t thing = uint32_t(Get<int>(actor + 4) - kFirstThing);
        if (Get<int>(actor) != kLara || thing >= kPropMax || now.count == kPropMax) continue;
        const uintptr_t instance = fn::SceneThing(kLara, int(thing) + kFirstThing), object = instance ? Get<uint32_t>(instance + 0x40) : 0;
        bool twice = false;
        for (uint32_t k = 0; k < now.count; ++k) twice |= now.entries[k].thing == thing;
        if (!object || twice) continue;
        now.entries[now.count++] = {Get<uint64_t>(MeshEntry(instance) + 0x20), uint16_t(Get<uint32_t>(object + 0xc)), Get<uint8_t>(MeshEntry(instance) + 0x14), uint8_t(thing), {}};
    }
    const bool same = g_told && !memcmp(&g_sent, &now, sizeof now);
    if (same ? !again || !now.count : !now.count && !g_told) return;
    g_sent = now;
    g_told = true;
    world.SendToAll(peers, m);
}

void Update(coop::SceneKey key, uintptr_t scene, uint32_t now) {
    g_thread = GetCurrentThreadId();
    const PropsEvent* told = scene ? Heard(key) : nullptr;
    const uint32_t stream = scene ? Get<uint32_t>(scene + 4) : kNoStream;
    if (stream != g_serves) { memset(g_failedAt, 0, sizeof g_failedAt); g_servesSince = now; }
    g_serves = stream;
    for (StandIn& s : g_standIns) {
        if (!s.handle) continue;
        const uintptr_t instance = visual::Resolve(s.handle);
        if (!instance) { s = {}; continue; }
        // Taken away earlier, it would keep the mark that delays its removal, and stay for good.
        if ((s.given && Holds(s.stream)) || (g_serves && s.stream == g_serves)) { g_loads.Ask(s.entry.object, now); Dress(instance, s.entry); continue; }
        if (visual::Owns(instance) && !(FlagsOf(instance) & kRemoving)) { visual::Retire(instance); Log("scenes: the stand-in for thing %u goes", s.entry.thing); }
    }
    for (uint32_t i = 0; told && Holds(stream) && i < told->count; ++i) {
        const PropEntry& entry = told->entries[i];
        bool there = false;
        for (StandIn& s : g_standIns) if (s.handle && s.stream == stream && s.entry.thing == entry.thing) { there = true; s.entry.hidden = entry.hidden; }
        const bool owns = fn::SceneThing(kLara, int(entry.thing) + kFirstThing) != 0;
        if (there || !KnownObject(entry.object) || (owns && (g_settled == stream || OwnServes(entry)))) continue;
        g_loads.Ask(entry.object, now);
        Make(entry, stream, now);
    }
    g_loads.Follow(now);
}

bool Ready(coop::SceneKey key, uint32_t now) {
    const PropsEvent* told = g_serves ? Heard(key) : nullptr;
    for (uint32_t i = 0; told && now - g_servesSince < kPatienceMs && i < told->count; ++i) {
        const PropEntry& entry = told->entries[i];
        if (!OwnServes(entry) && !HasStandIn(g_serves, entry.thing) && !g_failedAt[entry.thing]) return false;
    }
    g_settled = g_serves;
    return true;
}
Question::Question(uint32_t stream) { g_question = stream; }
Question::~Question() { g_question = kAnyStream; }

#ifdef TRCOOP_AUTOTEST
int StandIns() { int n = 0; for (const StandIn& s : g_standIns) n += s.handle && visual::Resolve(s.handle); return n; }
int Taken() { int n = 0; for (const StandIn& s : g_standIns) n += s.given && visual::Resolve(s.handle); return n; }
#endif

}  // namespace scene_props

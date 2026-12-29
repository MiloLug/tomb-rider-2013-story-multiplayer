#include "features/bystanders.h"

#include <math.h>
#include <string.h>

#include "core/animation_capture.h"
#include "core/figures.h"
#include "engine/engine.h"
#include "features/attachments.h"
#include "features/costumes.h"
#include "features/forced_scene.h"
#include "features/level_things.h"
#include "features/loads.h"
#include "features/scene_looks.h"
#include "features/scene_models.h"
#include "features/visual.h"
#include "platform/log.h"

namespace bystanders {
namespace {

using namespace engine;
using coop::CrowdEvent;

constexpr uint32_t kEveryMs = 100;
constexpr uint32_t kSureMs = 300;  // one who dies or arrives does so in the other game a moment sooner or later

// Whom it takes one instance to be, or a whole whose sections are drawn. body: the part of him that is drawn, which alone
// knows whether the camera sees him. seen: a part of him is still drawn. thing: a placed object on the move, only for Told.
struct Person { uintptr_t whole, body; coop::CrowdOne is; bool drawn, acts, seen, hide, thing; } g_people[128];
size_t g_count;
bool g_tooMany;
struct Surplus { uint64_t handle; uint32_t since; } g_surplus[sizeof g_people / sizeof *g_people];  // handle 0: free
struct Hidden { uint64_t handle; uintptr_t drawable; } g_hidden[512];  // handle 0: free
visual::DrawTable g_undrawn;
coop::SceneQueue<CrowdEvent> g_heard;
CrowdEvent g_sent;
uint32_t g_sentAt, g_shownAt;
int g_noted;
bool g_begun;  // a list of this scene has been followed

// Those near the camera are shown as the acting player has them: a stand-in there, and the own ones are left out.
constexpr int kShownMax = kToldMax;
constexpr uint32_t kUnseenMs = 2000;
constexpr uint8_t kInView = 0x1, kRendered = 0x2;
struct Told { uint32_t id, seenAt; uint16_t object; float root[3]; bool said; } g_told[kShownMax];  // id 0: free
struct Figure {
    uint32_t id;  // 0: free
    uint16_t object;
    uint64_t handle;
    uint32_t steppedAt, joints;  // joints 0: nothing to show yet
    bool removing;
    coop::CrowdOne is;
    animation::Smoother smoother;
    alignas(16) float shown[animation::kMaxBones][16];
} g_figures[2 * kShownMax];
SRWLOCK g_figureLock = SRWLOCK_INIT;  // the engine's drawing reads the poses
coop::FigureBook g_heardFigures;
bool g_crowded;  // too many to tell own ones from theirs
visual::DrawTable g_figureTable;
loads::Book g_loads("people", true, 30);

Person* Find(uintptr_t whole) {
    for (size_t i = 0; whole && i < g_count; ++i) if (g_people[i].whole == whole) return &g_people[i];
    return nullptr;
}
bool IsHidden(uintptr_t instance) {
    const uint64_t handle = PoolKey(instance);
    for (const Hidden& h : g_hidden) if (h.handle == handle) return true;
    return false;
}
bool Viewed(uintptr_t instance) { return (Get<uint8_t>(DrawableEntry(instance) + 0xee) & (kInView | kRendered)) == (kInView | kRendered); }
int16_t Steps(float at) { return int16_t(fmaxf(fminf(at / 4, 32767), -32767)); }
// flagged: also leaves out who acts in a scene the game only prepares.
void ReadPeople(uintptr_t handler, bool flagged) {
    g_count = 0;
    g_tooMany = false;
    EachInstance([flagged](uintptr_t instance, uint16_t flags) {
        if (!(flags & (kNpc | kCorpse)) || flags & (kPlayer | kRemoving)) return;
        const uintptr_t whole = WholeOf(instance);
        Person* p = Find(whole);
        Vector at;
        if (!whole || (!p && !Read(whole, at))) return;
        if (!p && g_count == sizeof g_people / sizeof *g_people) { g_tooMany = true; return; }
        if (!p) { p = &g_people[g_count++]; *p = {whole, 0, {uint16_t(ObjectNumber(whole)), 0, {Steps(at.x), Steps(at.y), Steps(at.z)}}, false, false, false, false, false}; }
        p->is.dead |= (flags & kCorpse) != 0;
        p->acts |= flagged && ((flags | FlagsOf(whole)) & kCinematicActor);
    });
    for (int i = 0, id; handler && i < ActorCount(handler) && i < 32; ++i) {
        scene_models::ActorOf(handler, i, &id);
        for (size_t k = 0; id > 0 && k < g_count; ++k) g_people[k].acts |= InstanceId(g_people[k].whole) == uint32_t(id);
    }
    EachInstance([](uintptr_t instance, uint16_t flags) {
        Person* p = flags & kRemoving ? nullptr : Find(WholeOf(instance));
        if (!p || !fn::DrawablePart(instance) || Get<uint8_t>(DrawableEntry(instance) + 0xee) & (kNoDraw | kNoMesh)) return;
        if (!(flags & kSection) && !loads::MeshOf(ObjectNumber(instance))) return;
        p->drawn = true;
        if (!p->body || (!Viewed(p->body) && Viewed(instance))) p->body = instance;
        p->seen |= !IsHidden(instance);
    });
}
void AddMoving() {
    level_things::EachRoaming([](uintptr_t instance) {
        Vector at;
        const uintptr_t whole = WholeOf(instance);
        if (Person* p = Find(whole)) { if (p->thing && !Viewed(p->body) && Viewed(instance)) p->body = instance; return; }
        if (g_count < sizeof g_people / sizeof *g_people && Read(whole, at))
            g_people[g_count++] = {whole, instance, {uint16_t(ObjectNumber(whole)), 0, {Steps(at.x), Steps(at.y), Steps(at.z)}}, true, false, true, false, true};
    });
}
template<class Wanted> void List(CrowdEvent& out, Wanted wanted) {
    out.tooMany = g_tooMany;
    for (size_t i = 0; i < g_count && !out.tooMany; ++i) {
        const Person& p = g_people[i];
        if (!p.drawn || p.acts || !wanted(p)) continue;
        if (out.count == coop::kCrowdMax) out.tooMany = 1; else out.people[out.count++] = p.is;
    }
    if (out.tooMany) out.count = 0;
}
void ShowAgain(Hidden& h) {
    g_undrawn.Remove(h.drawable);
    h = {};
}
void GiveBack() {
    int parts = 0;
    for (Hidden& h : g_hidden) if (h.handle) { ShowAgain(h); ++parts; }
    if (parts) Log("bystanders: the player's own are drawn again, %d parts", parts);
    g_noted = 0;
    g_begun = false;
    memset(g_surplus, 0, sizeof g_surplus);
}
// The person this is a part of, or whom it hangs on: a quiver on the back, an arrow in the quiver.
Person* OwnerOf(uintptr_t instance) {
    for (int i = 0; instance && i < 4; ++i) {
        const uintptr_t whole = WholeOf(instance);
        if (Person* p = Find(whole)) return p;
        if (!whole || FlagsOf(whole) & (kPlayer | kCinematicActor)) return nullptr;
        const uintptr_t link = fn::LinkPart(whole);
        instance = link ? Get<uint32_t>(link + 0x94) : 0;
    }
    return nullptr;
}
bool Rig(uintptr_t instance, animation::Rig& out) { return animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(instance), out); }
bool HasPose(uintptr_t body) {
    animation::Rig rig;
    return loads::MeshOf(ObjectNumber(body)) && Rig(body, rig) && rig.count >= 2 && rig.count <= animation::kMaxBones;
}
// False when a joint is too far off for a message, as a weapon may be in the first moment of a life.
bool Tellable(uintptr_t body) {
    animation::Rig rig;
    animation::Bone bone;
    static float matrices[animation::kMaxBones][16];
    if (!Rig(body, rig) || rig.count > animation::kMaxBones || !ReadBytes(nullptr, rig.matrices, matrices, rig.count * 64u)) return false;
    for (uint32_t i = 0; i < rig.count; ++i) if (!animation::Pack(matrices[i], matrices[0] + 12, bone)) return false;
    return true;
}
void TellFigure(coop::World& world, const coop::Peers& peers, const CrowdEvent& scene, Told& who, const Person* person) {
    static coop::EventMessage m;
    m = {};
    m.type = coop::EventType::figure;
    coop::FigureEvent& f = m.figure;
    f.unit = scene.unit; f.cine = scene.cine; f.frame = scene.frame; f.id = who.id; f.object = who.object;
    animation::Rig rig;
    static float matrices[animation::kMaxBones][16];
    if (!person || !Rig(person->body, rig) || rig.count > animation::kMaxBones || !ReadBytes(nullptr, rig.matrices, matrices, rig.count * 64u)) {
        world.SendToAll(peers, m);
        return;
    }
    memcpy(f.root, matrices[0] + 12, sizeof f.root);
    memcpy(who.root, f.root, sizeof who.root);
    const uint64_t hidden = scene_looks::HiddenGroups(person->body);
    memcpy(f.hidden, &hidden, sizeof f.hidden);
    f.model = Get<uint8_t>(MeshEntry(person->body) + 0x14);
    f.dead = uint8_t(person->is.dead);
    f.coloured = scene_looks::Colours(person->body, f.colours);
    f.bones = rig.count;
    for (int part = 0; part < coop::FigureParts(rig.count); ++part) {
        f.part = uint8_t(part);
        for (uint32_t i = 0; i < coop::JointsIn(f); ++i) {
            animation::Bone bone;
            animation::Pack(matrices[part * coop::kJointMax + i], f.root, bone);
            memcpy(f.joints[i].values, bone.values, sizeof bone.values);
        }
        world.SendToAll(peers, m);
    }
}
void TellFigures(coop::World& world, const coop::Peers& peers, const CrowdEvent& scene, uint32_t now) {
    Vector camera;
    const uintptr_t drawn = DrawnCamera();
    if (!drawn || !Read(drawn + 0x80, camera)) return;
    const auto known = [](const Person& p) { for (const Told& t : g_told) if (t.id && t.id == InstanceId(p.whole)) return true; return false; };
    for (Told& t : g_told) {
        const Person* person = nullptr;
        for (size_t i = 0; t.id && i < g_count; ++i) if (const Person& p = g_people[i]; InstanceId(p.whole) == t.id && p.drawn && !p.acts) person = &p;
        t.said = person && Tellable(person->body);
        if (t.said && Viewed(person->body)) t.seenAt = now;
        if (person && now - t.seenAt > kUnseenMs) person = nullptr;
        if (t.id && (t.said || !person)) TellFigure(world, peers, scene, t, person);
        if (!person) t = {};
    }
    for (Told& t : g_told) {
        if (t.id) continue;
        const Person* nearest = nullptr;
        float best = INFINITY;
        for (size_t i = 0; i < g_count; ++i) {
            const Person& p = g_people[i];
            Vector at;
            if (!p.drawn || p.acts || known(p) || !Viewed(p.body) || !HasPose(p.body) || !Read(p.whole, at)) continue;
            const float away = hypotf(hypotf(at.x - camera.x, at.y - camera.y), at.z - camera.z);
            if (away < best && Tellable(p.body)) { best = away; nearest = &p; }
        }
        if (!nearest) return;
        t = {InstanceId(nearest->whole), now, nearest->is.object, {}, true};
        Log("bystanders: a friend is shown object %u exactly", unsigned(t.object));
        TellFigure(world, peers, scene, t, nearest);
    }
}

Figure* FigureOf(uintptr_t instance) {
    const uint64_t handle = instance ? visual::Handle(instance) : 0;
    for (Figure& f : g_figures) if (handle && f.id && f.handle == handle) return &f;
    return nullptr;
}
bool __thiscall BeforeFigure(void* drawable, void* matrix, void* info) { return ApplyPose(drawable) && visual::EngineBefore(drawable, matrix, info); }
void __thiscall DrawFigure(void* drawable, void* matrix, void* info) { if (ApplyPose(drawable)) visual::EngineDraw(drawable, matrix, info); }
void Drop(Figure& f) {
    const uintptr_t made = visual::Resolve(f.handle);
    if (made && !f.removing) visual::Retire(made);
    AcquireSRWLockExclusive(&g_figureLock);
    f.joints = 0;
    ReleaseSRWLockExclusive(&g_figureLock);
    f.removing = made != 0;
    if (!made) { f.id = 0; f.handle = 0; }
}
// An animal or person of the acting player's game that can be born here without the rules of one.
bool CanStandIn(uint32_t object) {
    constexpr uint32_t kPlayer = 0x8, kVehicle = 0x20, kDisabled = 0x2000;
    const uint32_t data = object ? Get<uint32_t>(object) : 0;
    return data && !(Get<uint32_t>(data + 4) & (kPlayer | kVehicle | kDisabled)) && !Get<uint8_t>(data + 0x30);
}
void Pose(Figure& f, const coop::FigureEvent* const (&told)[coop::kFigureParts], uint32_t now) {
    static float wanted[animation::kMaxBones][16];
    int parents[animation::kMaxBones];
    animation::Rig rig;
    const uintptr_t made = visual::Resolve(f.handle);
    if (!made || !Rig(made, rig) || rig.count != told[0]->bones) return;
    const uint32_t segments = Get<uint32_t>(rig.model + 0x6c), first = segments ? Get<uint32_t>(segments + 4) : 0;
    for (uint32_t i = 0; i < rig.count; ++i) {
        const coop::FigureEvent& part = *told[i / coop::kJointMax];
        animation::Bone bone;
        memcpy(bone.values, part.joints[i % coop::kJointMax].values, sizeof bone.values);
        animation::Unpack(bone, part.root, wanted[i]);
        parents[i] = first ? Get<int>(first + i * 0x40 + 0x38) : -1;
    }
    const float jump = hypotf(hypotf(wanted[0][12] - f.shown[0][12], wanted[0][13] - f.shown[0][13]), wanted[0][14] - f.shown[0][14]);
    const float blend = !f.joints || jump > 200 ? 1.f : 1.f - expf(-20.f * fminf(float(now - f.steppedAt) / 1000.f, .1f));
    AcquireSRWLockExclusive(&g_figureLock);
    f.smoother.Step(wanted[0], parents, rig.count, blend, f.shown[0]);
    f.joints = rig.count;
    ReleaseSRWLockExclusive(&g_figureLock);
    f.steppedAt = now;
    Vector at{f.shown[0][12], f.shown[0][13], f.shown[0][14], 0};
    fn::MoveTo(made, &at);
    uint64_t hidden;
    memcpy(&hidden, told[0]->hidden, sizeof hidden);
    if (!told[0]->coloured) *reinterpret_cast<uint64_t*>(MeshEntry(made) + 0x20) = hidden;
    else if (scene_looks::HiddenGroups(made) != hidden) scene_looks::Wear(made, hidden, told[0]->colours);  // also when he is new
}
void ShowFigures(uintptr_t shown, coop::SceneKey key, uint64_t from, uint32_t now) {
    uint32_t ids[coop::FigureBook::kFigures];
    const int count = g_heardFigures.All(from, key, ids), frame = SceneFrame(shown);
    const coop::FigureEvent* told[coop::kFigureParts]{};
    for (Figure& f : g_figures) {
        bool wanted = false;
        for (int i = 0; i < count; ++i) wanted |= ids[i] == f.id;
        if (f.id && (f.removing || !visual::Resolve(f.handle) || !wanted || !g_heardFigures.At(from, key, f.id, frame, told) || told[0]->object != f.object)) Drop(f);
    }
    const uintptr_t lara = LaraInstance();
    for (int i = 0; i < count; ++i) {
        if (!g_heardFigures.At(from, key, ids[i], frame, told)) continue;
        const coop::FigureEvent& his = *told[0];
        Figure *use = nullptr, *free = nullptr;
        for (Figure& f : g_figures) { if (f.id == ids[i]) use = &f; if (!f.id && !free) free = &f; }
        if (KnownObject(his.object) && (g_loads.Holds(his.object) || costumes::HasRoom(now))) g_loads.Ask(his.object, now);
        if (!use && free && lara && g_loads.Ready(his.object) && loads::MeshOf(his.object, his.model) && CanStandIn(loads::Object(his.object))) {
            const uintptr_t made = visual::Spawn(loads::Object(his.object), his.model, {his.root[0], his.root[1], his.root[2], 0}, {}, Get<uint16_t>(fn::StreamPart(lara) + 0x12));
            if (!made) continue;
            visual::SetUp(made);
            visual::SetSolid(made, false);
            if (!visual::Owns(made) || !g_figureTable.Install(made, &BeforeFigure, &DrawFigure)) { visual::Retire(made); continue; }
            use = free;
            use->id = ids[i];
            use->object = his.object;
            use->handle = visual::Handle(made);
            use->joints = 0;
            use->removing = false;
            if (his.coloured) scene_looks::Wear(made, 0, his.colours);
            Log("bystanders: object %u is shown as in the acting player's game", unsigned(his.object));
        }
        if (!use || use->removing) continue;
        KeepFromSave(visual::Resolve(use->handle));
        Pose(*use, told, now);
        use->is = {his.object, his.dead, {Steps(his.root[0]), Steps(his.root[1]), Steps(his.root[2])}};
    }
}
// Their list without those who are shown by a stand-in.
CrowdEvent Others(CrowdEvent theirs) {
    for (const Figure& f : g_figures) {
        if (!f.id || !f.joints) continue;
        int best = INT_MAX;
        uint32_t he = 0;
        for (uint32_t i = 0; i < theirs.count; ++i) {
            const coop::CrowdOne& o = theirs.people[i];
            const int away = abs(o.at[0] - f.is.at[0]) + abs(o.at[1] - f.is.at[1]) + abs(o.at[2] - f.is.at[2]);
            if (o.object == f.is.object && o.dead == f.is.dead && away < best) { best = away; he = i; }
        }
        if (best != INT_MAX) theirs.people[he] = theirs.people[--theirs.count];
    }
    return theirs;
}
void FindSurplus(const CrowdEvent& theirs, uint32_t now) {
    static coop::CrowdOne own[sizeof g_people / sizeof *g_people];
    static size_t who[sizeof own / sizeof *own];
    static bool surplus[sizeof own / sizeof *own];
    size_t count = 0;
    for (size_t i = 0; i < g_count; ++i) if (g_people[i].drawn && !g_people[i].acts) { own[count] = g_people[i].is; who[count++] = i; }
    coop::SurplusIn(own, count, theirs, surplus);
    static Surplus next[sizeof own / sizeof *own];
    memset(next, 0, sizeof next);
    for (size_t i = 0; i < count; ++i) {
        if (!surplus[i]) continue;
        next[i] = {PoolKey(g_people[who[i]].whole), g_begun ? now : now - kSureMs};
        for (const Surplus& s : g_surplus) if (s.handle == next[i].handle) next[i].since = s.since;
        g_people[who[i]].hide = now - next[i].since >= kSureMs;
    }
    memcpy(g_surplus, next, sizeof next);
    g_begun = true;
}
void Show(uintptr_t handler, const CrowdEvent& theirs, uint32_t now) {
    ReadPeople(handler, true);
    g_crowded = theirs.tooMany || g_tooMany;
    if (g_crowded) { GiveBack(); return; }
    FindSurplus(Others(theirs), now);
    for (Hidden& h : g_hidden) {
        const uintptr_t instance = h.handle ? InstanceOf(h.handle) : 0;
        const Person* p = instance ? OwnerOf(instance) : nullptr;
        if (h.handle && (!p || !p->hide)) ShowAgain(h);
    }
    EachInstance([](uintptr_t instance, uint16_t) {
        const Person* p = OwnerOf(instance);
        if (!p || !p->hide || IsHidden(instance)) return;
        Hidden* use = nullptr;
        for (Hidden& h : g_hidden) if (!h.handle) { use = &h; break; }
        if (use && g_undrawn.Install(instance, &visual::DrawsNothing, &visual::DrawNothing)) *use = {PoolKey(instance), fn::DrawablePart(instance)};
    });
    int noted = 0;
    for (size_t i = 0; i < g_count; ++i) noted += g_people[i].hide;
    if (noted != g_noted) Log("bystanders: %d people or animals are not drawn, the acting player has none there", noted);
    g_noted = noted;
}

}  // namespace

void Receive(const CrowdEvent& crowd) { g_heard.Add(crowd, GetTickCount()); }
void Receive(uint64_t from, const coop::FigureEvent& figure) { g_heardFigures.Add(from, figure); }
void Begins(uint64_t from, coop::SceneKey key) { g_heardFigures.Drop(from, key); }
void ForgetFriends() { g_heard.Clear(); }
bool ApplyPose(void* drawable) {
    const uintptr_t instance = Get<uint32_t>(reinterpret_cast<uintptr_t>(drawable) + 0x18);
    const Figure* f = FigureOf(instance);
    animation::Rig rig;
    if (!f || !Rig(instance, rig)) return false;
    AcquireSRWLockShared(&g_figureLock);
    const bool good = f->joints && f->joints == rig.count;
    const uint32_t previous = Get<uint32_t>(rig.transform + 0x38);
    if (good) memcpy(reinterpret_cast<void*>(uintptr_t(rig.matrices)), f->shown, rig.count * 64u);
    if (good && previous && previous != rig.matrices) memcpy(reinterpret_cast<void*>(uintptr_t(previous)), f->shown, rig.count * 64u);
    ReleaseSRWLockShared(&g_figureLock);
    return good;
}
uintptr_t InPlaceOf(uint32_t id) {
    for (const Figure& f : g_figures) if (id && f.id == id && !f.removing && f.joints) return visual::Resolve(f.handle);
    return 0;
}
int Told(uint32_t (&ids)[kToldMax], uintptr_t (&instances)[kToldMax]) {
    int count = 0;
    for (const auto& t : g_told) if (const uintptr_t whole = t.id ? FindInstance(t.id) : 0) {
        const Person* p = Find(whole);
        ids[count] = t.id;
        instances[count++] = p && p->body ? p->body : whole;  // weapons hang on the part that is drawn
    }
    return count;
}

void Send(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again) {
    const uint32_t now = GetTickCount();
    const uintptr_t handler = acted ? forced::Current(*acted) : 0;
    if (!handler || !SceneIsRead(handler)) { g_sent = {}; memset(g_told, 0, sizeof g_told); return; }
    if (!again && now - g_sentAt < kEveryMs) return;
    g_sentAt = now;
    coop::EventMessage m{};
    m.type = coop::EventType::crowd;
    CrowdEvent& own = m.crowd;
    own.unit = acted->unit;
    own.cine = acted->cine;
    own.frame = uint32_t(SceneFrame(handler) > 0 ? SceneFrame(handler) : 0);
    ReadPeople(handler, false);
    AddMoving();
    List(own, [](const Person& p) { return !p.thing; });
    if (own.frame) TellFigures(world, peers, own, now);
    if (!again && coop::SameList(own, g_sent)) return;
    g_sent = own;
    world.SendToAll(peers, m);
}
void Update(uintptr_t shown, coop::SceneKey key, uint64_t from, bool between) {
    const uint32_t now = GetTickCount();
    g_loads.Follow(now);
    if (!shown) g_crowded = false;
    if (shown && !g_crowded && SceneFrame(shown) > 0) ShowFigures(shown, key, from, now);
    else if (!between || g_crowded) for (Figure& f : g_figures) if (f.id) Drop(f);
    const int frame = shown ? SceneFrame(shown) : 0;
    const CrowdEvent* theirs = frame > 0 ? g_heard.Soonest(key, frame, now) : nullptr;
    if (!theirs) { if (!between) GiveBack(); return; }
    if (now - g_shownAt < kEveryMs) return;
    g_shownAt = now;
    Show(shown, *theirs, now);
}

#ifdef TRCOOP_AUTOTEST
uint64_t DressOf(uintptr_t instance) {
    uint16_t colours[4][3];
    scene_looks::Colours(instance, colours);
    uint64_t sum = scene_looks::HiddenGroups(instance);
    for (const auto& row : colours) for (const uint16_t c : row) sum = sum * 1099511628211u + c;
    return sum;
}
void Shown(CrowdEvent& out, CrowdEvent& hidden, uint64_t& chosen, uint64_t& inView, uint64_t (&dress)[coop::kCrowdMax]) {
    ReadPeople(SceneHandler(), true);
    AddMoving();
    out = hidden = {};
    chosen = inView = 0;
    memset(dress, 0, sizeof dress);
    List(out, [&](const Person& p) {
        bool told = false;
        for (const auto& t : g_told) if (p.seen && t.said && t.id == InstanceId(p.whole)) {
            told = true;
            for (int i = 0; i < 3; ++i) g_people[&p - g_people].is.at[i] = Steps(t.root[i]);  // as of a stand-in
        }
        if (out.count == coop::kCrowdMax) return p.seen && (told || !p.thing);
        if (told) chosen |= uint64_t(1) << out.count, dress[out.count] = DressOf(p.body);
        if (!p.thing && p.body && Viewed(p.body)) inView |= uint64_t(1) << out.count;
        return p.seen && (told || !p.thing);
    });
    for (const Figure& f : g_figures) if (f.id && f.joints && !f.removing && !out.tooMany && out.count < coop::kCrowdMax) dress[out.count] = DressOf(visual::Resolve(f.handle)), out.people[out.count++] = f.is;
    List(hidden, [](const Person& p) { return !p.seen; });
}
bool Stands(uintptr_t instance) { return FigureOf(instance) != nullptr; }
int Lent() {
    int parts = 0;
    for (const Hidden& h : g_hidden) parts += h.handle != 0;
    for (const Figure& f : g_figures) parts += f.id && !f.removing;
    return parts;
}
#endif

}  // namespace bystanders

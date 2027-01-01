#include "selftest/pad.h"
#include "selftest/scripted.h"
#include "selftest/shared_refs.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <utility>

#include "app/mod.h"
#include "engine/engine.h"
#include "engine/game.h"
#include "engine/input.h"
#include "features/attachments.h"
#include "features/costumes.h"
#include "features/hair.h"
#include "features/forced_scene.h"
#include "features/items.h"
#include "features/level_pieces.h"
#include "features/level_ropes.h"
#include "features/loads.h"
#include "features/scene_libraries.h"
#include "features/models.h"
#include "features/npcs.h"
#include "features/own_script.h"
#include "features/scene_looks.h"
#include "features/scene_materials.h"
#include "features/scene_models.h"
#include "features/scene_effects.h"
#include "features/scene_gifts.h"
#include "features/scene_hair.h"
#include "features/scene_input.h"
#include "features/scene_picture.h"
#include "features/scene_props.h"
#include "features/scenes.h"
#include "features/script_nodes.h"
#include "features/story_marks.h"
#include "platform/log.h"
#include "selftest/aftermath.h"
#include "selftest/hands.h"
#include "selftest/ledges.h"
#include "selftest/sceneprobe.h"
#include "selftest/scenery.h"
#include "selftest/script.h"
#include "selftest/selftest.h"
#include "selftest/simpeer.h"
#include "selftest/stage.h"
#include "selftest/story.h"
#include "selftest/witness.h"

namespace scripted {
namespace {

using script::Do;
using script::Line;
using script::Target;
using coop::ScenePhase;

constexpr uint32_t kLevelMs = 120000, kStoryMs = 400000, kSteadyMs = 20000;
constexpr uint32_t kFaceMs = 5000, kLookMs = 8000, kGoMs = 8000, kEnemyMs = 20000, kJoinMs = 15000, kAskMs = 30000, kRepeatMs = 500, kLackMs = 6000, kRestMs = 4000, kFirstEventMs = 8000;
constexpr int kAimAction = 167;
constexpr uint32_t kBow = 14, kRadio = 17;               // item types
constexpr uint32_t kRaiseMs = 700;                      // until the weapon is up
constexpr float kChest = 110, kCalmPitch = -5;
constexpr const char* kLeftBehind = "Lara has walked on into another level";

bool g_there, g_alive;    // Lara is in the level; and lives
bool g_mayDie, g_mayLeave, g_leaving;  // leaving: the script asked for another level
bool g_inStory;           // story and watch take a death or another level for an answer
int g_ownRan, g_ownDiffers;  // of the latest own-asks, see the README of the scripts
int g_storyRan;           // 1 by its script, 2 no script starts it, 0 not, -1 it is not in the list
uint32_t g_arrivals;                   // times Lara came back to life or into a level
bool g_friendActs;
coop::SceneKey g_friendScene;          // the scene a friend is in
int g_sceneFriend;                     // and which friend
uint32_t g_friendToldAt;
float g_nearest = 1e9f;                // between Lara and the chosen friend since it was last placed, seen from above
uint32_t g_sceneAt;                      // a scene last played, or Lara arrived

// One number for what shows of all units, to compare two starts of the game.
double PiecesSum() {
    static coop::PiecesEvent all;
    pieces::ReadAll(all);
    uint32_t sum = 0;
    for (uint32_t i = 0; i < all.count; ++i) {
        const coop::UnitPieces& u = all.units[i];
        Log("scripted: unit %u shows %08x %08x %08x %08x", u.unit, u.layers.bits[0], u.layers.bits[1], u.layers.bits[2], u.layers.bits[3]);
        uint32_t one = u.unit;
        for (uint32_t bits : u.layers.bits) one = (one ^ bits) * 16777619u;
        sum += one;
    }
    return sum;
}
// How many units the friend was told of just as they are here now.
double FriendSeenUnits() {
    static coop::PiecesEvent own;
    pieces::ReadAll(own);
    const coop::PiecesEvent* told = simpeer::Pieces();
    int same = 0;
    for (uint32_t i = 0; told && i < told->count; ++i)
        for (uint32_t k = 0; k < own.count; ++k) same += !memcmp(&told->units[i], &own.units[k], sizeof own.units[k]);
    return same;
}
int g_dirtyBone;        // of friend-bone-dirt and actor-bone-dirt
uint32_t g_dirtyActor;  // the last one of friend-looks or actor-looks but Lara
// Materials that stand in place of a mesh's own, on everybody.
double Swapped() {
    static coop::SwapsEvent all;
    all = {};
    engine::EachInstance([](uintptr_t instance, uint16_t) { if (instance != costumes::Thing()) scene_materials::Collect(instance, engine::Get<uint32_t>(instance + 0x50), all); });
    return all.count;
}
int g_nodeActor = -1;    // of friend-node and own-node
int g_pictureKind, g_picturePriority = 3;  // of picture-slot
const coop::PictureEntry* FriendSeenPicture() {
    const coop::PictureEvent& told = simpeer::Picture();
    for (uint32_t i = 0; i < told.count; ++i) if (told.entries[i].kind == g_pictureKind && told.entries[i].priority == g_picturePriority) return &told.entries[i];
    return nullptr;
}
uintptr_t NodeActor() {
    if (g_nodeActor < 0) return engine::LaraInstance();
    const uintptr_t actor = scene_looks::Actor(uint32_t(g_nodeActor));
    return actor ? actor : engine::FindInstance(uint32_t(g_nodeActor));
}
double DirtyBone() {  // also of the actor after the scene
    const uintptr_t actor = scene_looks::Actor(g_dirtyActor), instance = actor ? actor : engine::FindInstance(g_dirtyActor);
    return instance ? scene_looks::DirtOf(instance, g_dirtyBone) : double(NAN);
}
struct SeenValue { const char* name; double (*read)(); };
double Yaw() { return hands::Wrap(mod::Local().yaw * hands::kDegrees - 90); }  // she faces -y at yaw 0
bool Chain(int index, uint32_t* state) {
    const uint32_t chains = engine::Get<uint32_t>(engine::LaraPlayer() + 0x2324);
    const uint32_t chain = engine::Get<uint32_t>(chains ? chains + 4 + 4 * uint32_t(index) : 0);
    const uint32_t data = engine::Get<uint32_t>(chain ? chain + 0x1678 : 0);
    int16_t id = 0;
    if (!data || !engine::Read(data, id)) return false;
    *state = uint32_t(uint16_t(id));
    return true;
}
template<int Index> double State() { uint32_t state; return g_there && Chain(Index, &state) ? state : -1; }
double Weapon() {
    const uintptr_t inventory = engine::Get<uint32_t>(engine::LaraPlayer() + 0x2310);
    return g_there && inventory ? engine::fn::WeaponInHand(inventory) : -1;
}
// What she holds for the weapon in her hands, without what is loaded in it.
double Ammo() {
    const uintptr_t inventory = engine::Get<uint32_t>(engine::LaraPlayer() + 0x2310);
    if (!g_there || !inventory) return NAN;
    uint32_t kind = 0;
    engine::fn::AmmoKind(inventory, &kind);
    return engine::fn::AmmoLeft(inventory, &kind);
}
double Radios() {
    int n = 0;
    if (g_there) engine::EachInstance([&](uintptr_t instance, uint16_t) { n += engine::Get<uint32_t>(instance + 0x40) && engine::ObjectNumber(instance) == kRadio; });
    return n;
}
// The climbing markup she is on: a ledge, pole or rope, but also a beam or cover.
double Attached() { return g_there && engine::fn::MarkupHeld(engine::LaraPlayer()); }
double Shots() { uint32_t owner, count; return game::ReadShots(&owner, &count) ? count : 0; }
// What is gone is no number, so no comparison holds: gone must not pass for dead or near.
double EnemyHealth() { return stage::target && engine::FindInstance(stage::target) ? stage::Hp(stage::target) : double(NAN); }
double FriendEnemyHealth() { const auto* npc = simpeer::Npc(stage::kMirror); return npc ? npc->hp : double(NAN); }
double EnemyDistance() { float at[3]; return stage::PlaceOf(stage::target, at) ? hands::Distance(at, stage::lara) : double(NAN); }
double SceneFrame() { int frame, count; return sceneprobe::Frame(&frame, &count) ? frame : -1; }
// Of this level's scenes, the one on screen.
double SceneNumber() {
    for (uint32_t i = 0; scenes::Playing() && i < stage::sceneCount; ++i) if (forced::Current({stage::unit, i})) return i;
    return -1;
}
template<int Axis> double Offset() { float home[3]; stage::FromHome(0, 0, home); return stage::lara[Axis] - home[Axis]; }
template<int Axis> double Camera() { float at[2]{}; hands::CameraLook(&at[0], &at[1]); return at[Axis]; }
const SeenValue kSeen[] = {
    {"x", Offset<0>}, {"y", Offset<1>}, {"z", Offset<2>}, {"yaw", Yaw},
    {"camera", Camera<0>}, {"camera-up", Camera<1>},
    {"alive", [] { return double(g_alive); }},
    {"health", [] { return g_there ? double(stage::Hp(engine::InstanceId(engine::LaraInstance()))) : 0; }},
    {"state", State<0>}, {"state2", State<1>},
    {"state3", State<2>}, {"weapon", Weapon}, {"shots", Shots},
    {"ammo", Ammo}, {"has-bow", [] { return double(g_there && items::Has(kBow)); }}, {"attached", Attached},
    {"own-input", [] { return double(g_there && hands::OwnInput()); }},
    {"enemies", [] { return double(npcs::Alive()); }},
    {"enemy-health", EnemyHealth},
    {"enemy-distance", EnemyDistance},
    {"enemy-shared", [] { return double(stage::target && mod::World().book().SharedOf(stage::target) == stage::kMirror); }},
    {"deaths", [] { return double(mod::World().deaths().size()); }},
    {"checkpoints", [] { return double(mod::World().checkpoints()); }},
    {"friend", [] { return double(simpeer::Connected()); }},
    {"friend-enemy-health", FriendEnemyHealth},
    {"friend-enemies", [] { return double(simpeer::Alive()); }},
    {"friend-hits", [] { return double(simpeer::Damages()); }},
    {"friend-scene-word", [] { return double(simpeer::LastPhase()); }},
    {"model", [] { return double(models::Visible()); }},
    {"model-drawn", [] { return double(models::Drawn()); }},
    {"costume", [] { coop::CostumeEvent own{}; return g_there && costumes::Own(own) ? double(own.object) : double(NAN); }},
    {"costume-drawn", [] { return g_there && costumes::Drawn() ? 1. : 0; }},
    {"friend-costume", [] { return double(models::Costume(simpeer::Id())); }},
    {"friend-seen-costume", [] { return simpeer::LaraWears() ? double(simpeer::LaraWears()->object) : 0; }},
    {"gear", [] { coop::GearEvent own; return g_there && attachments::Own(own) ? double(own.count) : double(NAN); }},
    {"friend-gear", [] { const int slot = models::SlotOf(simpeer::Id()); return slot < 0 ? 0. : double(attachments::Drawn(slot)); }},
    {"gear-off", [] { const int slot = models::SlotOf(simpeer::Id()); return slot < 0 || !g_there ? double(NAN) : double(attachments::Off(slot)); }},
    {"friend-plain-hair", [] { return (models::Hidden(simpeer::Id()) & attachments::kPlainHair) ? 0. : 1; }},
    {"friend-scalp", [] { return (models::Hidden(simpeer::Id()) & attachments::kStrandsScalp) ? 0. : 1; }},
    {"hairs", [] { return double(hair::Held()); }},
    {"hair-off", [] { const int slot = models::SlotOf(simpeer::Id()); return slot < 0 ? double(NAN) : double(hair::Off(slot)); }},
    {"costumes", [] { return double(costumes::Loaded()); }},
    {"costume-objects", [] { return double(g_there ? costumes::InGame() : 0); }},
    {"free-mb", [] { return double(costumes::Free()); }},
    {"friend-nearest", [] { return double(g_nearest); }},
    {"let-through", [] { return double(models::LetThrough()); }},
    {"solid", [] { return double(models::SolidNow()); }},
    {"busy", [] { return double((mod::Local().flags & coop::Busy) != 0); }},
    {"bone-faults", [] { return double(models::BoneFaults()); }},
    {"holding", [] { return double(scenes::Current().holding); }},
    {"loose", [] { return double(scenes::Current().loose); }},
    {"waits-for", [] { return double(scenes::Current().waits[0].why); }},
    {"behind", [] { return double(scenes::Current().behind); }},
    {"locked", [] { return double(g_there && engine::WalkingLocked()); }},
    {"friend-loose", [] { return double(simpeer::Loose()); }},
    {"watching", [] { return double(scenes::Current().watching != 0); }},
    {"scene", [] { return double(scenes::Playing()); }},
    {"scene-rest", [] { return double(stage::now - g_sceneAt); }},
    {"borrowed-scene", [] { return double(forced::active()); }},
    {"scene-frame", SceneFrame},
    {"scene-number", SceneNumber},
    {"controls-back", [] { return double(scene_input::Returned()); }},
    {"scenes", [] { return double(g_there && stage::PickScene() ? stage::sceneCount : 0); }},
    {"level-gone", [] { return double(stage::LevelGone()); }},
    {"scene-actors", [] { return double(sceneprobe::Actors()); }},
    {"own-pieces", [] { return double(scenery::OwnShown()); }},
    {"missing-actors", [] { return double(forced::Counted().missing); }},
    {"deformed-actors", [] { return double(sceneprobe::Deformed()); }},
    {"gear-drawn", [] { coop::GearEvent now; return g_there && attachments::DrawnOn(engine::LaraInstance(), now) ? double(now.count) : double(NAN); }},
    {"ropes-lent", [] { return double(level_ropes::Lent()); }},
    {"ropes-drawn", [] { coop::RopesEvent now; return level_ropes::Shown(now) ? double(now.count) : double(NAN); }},
    {"gear-lent", [] { return double(attachments::Lent()); }},
    {"own-places", [] { return double(scene_models::OwnPlaces()); }},
    {"lent-looks", [] { return double(scene_looks::Lent()); }},
    {"neighbour-pieces", [] { return double(scenery::NeighbourShows()); }},
    {"unit", [] { return double(mod::Local().unit); }},
    {"origins", [] {
        const coop::UnitOrigins all = engine::Origins();
        for (size_t i = 0; i < all.count; ++i) Log("scripted: unit %u stands at %.0f %.0f %.0f", all.units[i].unit, double(all.units[i].at[0]), double(all.units[i].at[1]), double(all.units[i].at[2]));
        return double(all.count);
    }},
    {"units", [] { static coop::PiecesEvent own; pieces::ReadAll(own); return double(own.count); }},
    {"pieces-sum", PiecesSum},
    {"friend-seen-units", FriendSeenUnits},
    {"outfit-state", [] { coop::Outfit o; return g_there && costumes::Current(o) ? double(o.state) : double(NAN); }},
    {"outfit-scene-version", [] { coop::Outfit o; return g_there && costumes::Current(o) ? double(o.scene) : double(NAN); }},
    {"lara-dirt", [] { return scene_looks::Dirt(engine::LaraInstance()); }},
    {"lara-hidden", [] { return double(uint32_t(scene_looks::DrawnWithout(engine::LaraInstance()))); }},
    {"actor-dirt", [] { return scene_looks::Dirt(scene_looks::Actor(g_dirtyActor)); }},
    {"actor-hidden", [] { return double(uint32_t(scene_looks::DrawnWithout(scene_looks::Actor(g_dirtyActor)))); }},
    {"actor-bone-dirt", [] { return DirtyBone(); }},
    {"friend-seen-bone-dirt", [] { return double(simpeer::Skin().skin[g_dirtyBone][0]) / 2.55; }},
    {"swapped", Swapped},
    {"friend-seen-swaps", [] { return double(simpeer::Swaps()); }},
    {"friend-seen-looks", [] { return double(simpeer::Looks()); }},
    {"node-emitters", [] { return double(scene_effects::Emitters(NodeActor(), false)); }},
    {"lent-emitters", [] { return double(scene_effects::Emitters(NodeActor(), true)); }},
    {"node-lights", [] { return double(scene_effects::Lights(NodeActor(), false)); }},
    {"lent-lights", [] { return double(scene_effects::Lights(NodeActor(), true)); }},
    {"lent-plays", [] { return double(scene_effects::Lent()); }},
    {"lent-rumbles", [] { return double(scene_effects::Rumbles()); }},
    {"actor-mesh", [] { return double(scene_effects::Mesh(NodeActor())); }},
    {"stands", [] { return double(g_there && engine::LaraStands()); }},
    {"caught", [] { return double(scenes::Caught()); }},
    {"has-radio", [] { return double(g_there && items::Has(kRadio)); }},
    {"radios", Radios},
    {"xp", [] { return double(scene_gifts::Experience()); }},
    {"gifts-heard", [] { return double(scene_gifts::Heard()); }},
    {"gift-mark", [] { return double(g_there ? scene_gifts::Mark() : 0); }},
    {"friend-seen-gift", [] { return double(simpeer::Gift().amount); }},
    {"stand-ins", [] { return double(scene_props::StandIns()); }},
    {"stand-ins-taken", [] { return double(scene_props::Taken()); }},
    {"friend-seen-props", [] { return double(simpeer::Props().count); }},
    {"friend-seen-plays", [] { return double(simpeer::Nodes().count); }},
    {"pad-strength", [] { return double(pad::Strength()) * 100; }},
    {"hair-look", [] { return double(scene_hair::Drawn()); }},
    {"hair-wet", [] { return scene_hair::Wet(); }},
    {"lent-hair", [] { return double(scene_hair::Lent()); }},
    {"friend-seen-hair", [] { return double(simpeer::Picture().hair); }},
    {"picture-block", [] { return double(scene_picture::Block(g_pictureKind, g_picturePriority)); }},
    {"picture-strength", [] { return scene_picture::Strength(g_pictureKind, g_picturePriority) * 100; }},
    {"picture-follows-lara", [] { return double(g_there && scene_picture::Target(g_picturePriority) == engine::LaraInstance()); }},
    {"picture-sum", [] { return scene_picture::Sum(); }},
    {"lent-picture", [] { return double(scene_picture::Lent()); }},
    {"friend-seen-block", [] { return FriendSeenPicture() ? double(FriendSeenPicture()->block) : 0; }},
    {"friend-seen-strength", [] { return FriendSeenPicture() ? double(FriendSeenPicture()->strength) * 100 : 0; }},
    {"friend-seen-fade", [] { return FriendSeenPicture() ? double(FriendSeenPicture()->fadeMs) : 0; }},
    {"story-ran", [] { return double(g_storyRan); }},
    {"scene-passed", [] { return double(g_there && story_marks::Passed(scenes::Asked().key)); }},
    {"own-ran", [] { return double(g_ownRan); }},
    {"own-differs", [] { return double(g_ownDiffers); }},
    {"state-faults", [] { return double(story::Faults()); }},
    {"mod-faults", [] { return double(witness::Faults()); }},
    {"hair-shared-lost", [] { return double(hair::SharedLost()); }},
    {"ref-faults", [] { return double(shared_refs::Faults()); }},
    {"mod-seen", [] { return double(witness::Seen()); }},
    {"mod-not-here", [] { return double(witness::NotHere()); }},
    {"told", [] { return double(witness::Messages()); }},
    {"recorded", [] { return double(witness::Frames()); }},
    {"given-up", [] { return double(forced::Counted().stopped); }},
};
constexpr size_t kSeenCount = sizeof kSeen / sizeof *kSeen;
static_assert(kSeenCount <= script::kNames);

// The two ways a level's script has: 1 all input, 2 the groups of actions; 0 gives back both.
void LockWalking(int way) {
    const uintptr_t control = engine::Get<uint32_t>(engine::LaraPlayer() + 0x2330);
    if (!control) return;
    (way == 1 ? engine::fn::LockInput : engine::fn::UnlockInput)(control);
    for (int group = 0; group < 21; ++group)
        if (group != 1 && group != 5 && group != 17) engine::fn::LimitActions(group, way == 2 ? 0 : -1, false);
}

void TellScene(ScenePhase phase) {
    if (!g_friendActs) return;
    const int chosen = simpeer::Chosen();
    simpeer::Choose(g_sceneFriend);
    stage::FriendScene(phase, g_friendScene, simpeer::Own() ? simpeer::Own()->position : nullptr, simpeer::Locked());
    simpeer::Choose(chosen);
}

float Toward(const float at[3]) { return atan2f(at[1] - stage::lara[1], at[0] - stage::lara[0]) * hands::kDegrees; }
void WalkTo(float degrees) { hands::Walk(cosf(degrees / hands::kDegrees), sinf(degrees / hands::kDegrees)); }
// From the camera to a point `height` above the feet of whoever stands there.
bool LookAt(const float at[3], float height, float within) {
    float from[3];
    if (!hands::CameraPlace(from)) return false;
    const float x = at[0] - from[0], y = at[1] - from[1], z = at[2] + height - from[2];
    return hands::TurnCameraTo(atan2f(y, x) * hands::kDegrees, atan2f(z, sqrtf(x * x + y * y)) * hands::kDegrees, within, stage::now);
}

struct GameHost : script::Host {
    const char* const* SeenNames() const override {
        static const char* names[kSeenCount + 1];
        for (size_t i = 0; i < kSeenCount; ++i) names[i] = kSeen[i].name;
        return names;
    }
    double See(int index) override { return kSeen[index].read(); }

    bool Carry(const Line& line, uint32_t t, const char** problem) override {
        const Do what = line.command->what;
        const float a = float(line.value[0]), b = float(line.value[1]);
        switch (what) {  // needs no Lara
        case Do::chooseFriend:
            if (a < 1 || a > simpeer::kFriends) *problem = "no such friend"; else simpeer::Choose(int(a) - 1);
            return true;
        case Do::friendJoins:
            if (!t) mod::AddSimulated(true);
            if (t > kJoinMs) *problem = "the friend did not connect";
            return mod::SeesSimulated();
        case Do::friendLeaves: if (g_sceneFriend == simpeer::Chosen()) g_friendActs = false; simpeer::Leave(); return true;
        case Do::friendLate: simpeer::Delay(uint32_t(a)); return true;
        case Do::mayLeave: g_mayLeave = true; return true;
        case Do::level: return ToLevel(line.text, line.count ? int(a) : -1, t, problem);
        case Do::story: return Story(line.text, uint32_t(a), b == 1, b == 2, t);
        case Do::watch: return Watch(line.count ? int(a) : 0, t, problem);
        case Do::ownAsks: return OwnAsks(line.count ? int(a) : 0, line.count > 1 ? int(b) : 0, t, problem);
        case Do::friendSceneEnds: TellScene(ScenePhase::ended); g_friendActs = false; simpeer::EndScene(); return true;
        case Do::friendQuiet: if (Friend(problem)) simpeer::Quiet(uint32_t(a)); return true;
        case Do::friendWalks: if (Friend(problem)) simpeer::Walk(float(a), uint32_t(b)); return true;
        case Do::friendClimbs: if (Friend(problem)) simpeer::Climb(a != 0); return true;
        case Do::friendFollows: if (Friend(problem)) simpeer::FollowScenes(); return true;
        case Do::friendLocks: if (Friend(problem)) simpeer::Lock(a != 0); return true;
        case Do::friendPoint: if (Friend(problem)) simpeer::Stand(simpeer::Point(a >= 0 && a <= 2 ? int(a) : 0)); return true;
        case Do::friendAway: if (Friend(problem)) simpeer::GoAway(simpeer::Away(a >= 0 && a <= 2 ? int(a) : 0)); return true;
        case Do::friendDraws:  // the lower id draws among itself, 0, and the other, 1
            if (Friend(problem)) { simpeer::Draw(a != 0 ? 0 : 1); scenes::Draw(a != 0 ? 1 : 0); }
            return true;
        case Do::friendBusy: if (Friend(problem)) simpeer::Struggle(a != 0); return true;
        case Do::friendReloads: if (Friend(problem)) simpeer::Reload(); return true;
        case Do::friendDies:
            if (!Friend(problem)) return true;
            if (g_sceneFriend == simpeer::Chosen()) { TellScene(ScenePhase::actorDied); g_friendActs = false; }
            simpeer::Die();
            return true;
        default: break;
        }
        if (!g_alive) { if (t > 60000) *problem = "Lara did not come back"; return false; }
        return CarryWithLara(line, what, a, b, t, problem);
    }

private:
    float target_[3];
    uint32_t arrivals_ = 0;
    bool asking_ = false;
    coop::CostumeEvent friendWears_[simpeer::kFriends]{};
    // checkpoint: of a clean start; -1: as the story goes on, with all that is saved.
    bool ToLevel(const char* name, int checkpoint, uint32_t t, const char** problem) {
        if (!g_leaving) {
            if (!g_alive) { if (t > kLevelMs) *problem = "Lara is not there to leave"; return false; }
            arrivals_ = g_arrivals;
            g_leaving = true;
            Log("scripted: from %s to %s", mod::Local().area, name);
            char unit[script::kNoteLength];
            snprintf(unit, sizeof unit, "%s", name);
            // 4: a level's own script leaves this way; the story's progress and what she owns stay.
            engine::fn::LeaveForLevel(unit, engine::Base() + engine::at::kLevelState, checkpoint < 0 ? 4 : story::LeaveFor(uint32_t(checkpoint)), true);
            return false;
        }
        if (g_alive) stage::PickScene();
        if (g_arrivals == arrivals_ || !g_alive || stage::unit == ~0u) { if (t > kLevelMs) *problem = "the level did not start"; return false; }
        g_leaving = false;
        if (strcmp(mod::Local().area, name)) *problem = "she is in another level";
        else if (checkpoint >= 0 && !story::Arrived()) *problem = "the level has no such checkpoint";
        return true;
    }
    enum class Step { records, leaves, arrives, settles, fires, plays, stands, shows };
    const story::Entry* entry_ = nullptr;
    Step step_{};
    int try_ = 0;
    uint32_t since_ = 0;
    void Go(Step step) { step_ = step; since_ = stage::now; }
    // A level that is left while a scene runs has crashed the game.
    bool MayLeave() const { return g_alive && (stage::now - g_sceneAt > 1500 || stage::now - since_ > kLevelMs); }
    // To this checkpoint of the scene's level. True when she is there or it did not work: then *problem says why.
    bool Arrive(uint32_t checkpoint, const char** problem) {
        if (step_ == Step::leaves) {
            if (!MayLeave()) return stage::now - since_ > 2 * kLevelMs && (*problem = "Lara is not there to leave", true);
            Go(Step::arrives);
        }
        const uint32_t t = stage::now - since_;
        if (!ToLevel(entry_->level, int(checkpoint), t, problem) && !*problem) return false;
        g_leaving = false;
        return true;
    }
    bool StoryOver(int ran, const char* how) {
        g_storyRan = ran;
        g_inStory = false;
        Log("story: scene %u:%u, %s", entry_->key.unit, entry_->key.cine, how);
        return true;
    }
    bool Story(const char* level, uint32_t cine, bool control, bool shortWay, uint32_t t) {
        if (!t) {
            entry_ = story::Find(level, cine);
            g_storyRan = -1;
            play_ = {};
            if (!entry_ || !entry_->tries) { Log("story: scene %u of %s is not in the list", cine, level); return true; }
            g_inStory = true;
            try_ = 0;
            Go(Step::leaves);
        }
        const char* why = nullptr;
        if (!entry_) return true;
        const coop::SceneKey key = entry_->key;
        const story::Try& now = entry_->at[try_];
        // Some scenes begin while the level is still arriving.
        if (step_ == Step::leaves) {
            if (control) witness::Control(key); else witness::Record(key);
            asked_ = scenes::Asked().times;
            itself_ = false;
        }
        if (step_ < Step::fires && scenes::Asked().times != asked_ && scenes::Asked().key == key) itself_ = true;
        switch (step_) {
        case Step::leaves: case Step::arrives:
            if (!Arrive(now.checkpoint, &why)) return false;
            if (!why) { arrivals_ = g_arrivals; Go(Step::settles); return false; }
            break;
        case Step::settles:
            if (!g_alive || g_arrivals != arrivals_) { why = "Lara died or the level went on"; break; }
            story::Guard();
            if (stage::now - since_ < 2000) return false;
            story::Begin(*entry_, try_, shortWay);
            if (itself_) { story::Unguard(); Go(Step::plays); return false; }
            if (!now.events) scenes::Ask(key.unit, key.cine, scenes::How::noScript);
            Go(Step::fires);
            return false;
        case Step::fires: {
            if (!g_alive || g_arrivals != arrivals_) { why = "Lara died or the level went on"; break; }
            story::Guard();
            if (simpeer::Connected() && !scenes::Playing()) simpeer::Place(stage::lara);
            const auto end = story::Fire();
            if (end == story::End::goesOn && stage::now - since_ < kStoryMs) return false;
            if (end != story::End::asked) { why = "its script did not start it"; break; }
            story::Unguard();
            Go(Step::plays);
            return false;
        }
        default:
            if (scenes::Asked().key == key && scenes::Asked().play.nodes) play_ = scenes::Asked().play;
            if (scenes::Current().holding && simpeer::Connected()) simpeer::Place(stage::lara);
            if (witness::Over()) return StoryOver(now.events || itself_ ? 1 : 2, now.events || itself_ ? "played by its script" : "played; no script starts it");
            if (!witness::Shown() && (scenes::Current().holding || stage::now - since_ > kLackMs) && !scenes::Playing()) story::ShowActors(*entry_);
            if (witness::Shown() || stage::now - since_ < kJoinMs + kAskMs) { if (stage::now - since_ < kStoryMs) return false; }
            why = "it was asked for and did not play to its end";
            story::LogMissing();
        }
        Log("story: from checkpoint %u: %s", now.checkpoint, why);
        witness::Stop();
        if (++try_ == entry_->tries) return StoryOver(0, "did not play");
        Go(Step::leaves);
        return false;
    }
    // The scene of the latest story, seen by a friend whose level is in another state. which: 0 the most different one, 1 earlier, 2 later.
    bool Watch(int which, uint32_t t, const char** problem) {
        if (!t) {
            const story::Other* const last = std::exchange(other_, nullptr);
            if (!entry_ || !simpeer::Connected()) { *problem = "there was no story, or no friend"; return true; }
            if (!witness::Spot()) { Log("story: FAULT, the friend was told nothing of the scene"); return true; }
            for (int i = 0; i < entry_->others; ++i) {
                const story::Other& o = entry_->other[i];
                if (which == 3 ? &o != last : which ? o.after == (which == 2) : !other_ || o.differs > other_->differs) other_ = &o;
            }
            witness::Stop();
            // Even in the same state a friend's level lacks what the acting player's scripts did.
            if ((!which || (which == 3 && last != &same_)) && !other_) { same_ = {entry_->at[try_].checkpoint, 0, false}; other_ = &same_; }
            if (!other_) { Log("story: scene %u:%u has no such other state", entry_->key.unit, entry_->key.cine); return true; }
            Log("story: watched from checkpoint %u, %s", other_->checkpoint, other_ == &same_ ? "same" : other_->after ? "later" : "earlier");
            g_inStory = true;
            stays_ = false;
            asked_ = scenes::Asked().times;
            itself_ = false;
            Go(Step::leaves);
        }
        if (!other_) return true;
        if (step_ != Step::shows && scenes::Asked().times != asked_ && scenes::Asked().key == entry_->key) itself_ = true;
        const char* why = nullptr;
        const float* spot = stays_ ? stands_ : witness::Spot();
        const engine::Vector at{spot[0], spot[1], spot[2] + 5.f, 0};
        switch (step_) {
        case Step::leaves: case Step::arrives:
            if (!Arrive(other_->checkpoint, &why)) return false;
            if (!why) { arrivals_ = g_arrivals; Go(Step::settles); return false; }
            break;
        case Step::settles:  // the scenes the level begins with
            if (!g_alive || g_arrivals != arrivals_) { why = "Lara died or the level went on"; break; }
            if (itself_) { why = "the level starts this scene by itself there"; break; }
            story::Guard();
            // Another scene of this place waits for the friend: it is played first.
            if (scenes::Current().holding && stage::now - since_ < kStoryMs) { simpeer::Place(stage::lara); return false; }
            if (stage::now - g_sceneAt < 6000 && stage::now - since_ < kStoryMs) return false;
            if (stays_) memcpy(stands_, stage::lara, sizeof stands_);
            else if (engine::Vector to = at; g_there) engine::fn::TeleportLara(engine::LaraPlayer(), &to);
            witness::Steady();
            Go(Step::stands);
            return false;
        case Step::stands:
            if (!g_alive || g_arrivals != arrivals_) {
                if (stays_) { why = "Lara died or the level went on"; break; }
                Log("story: she cannot stand where the scene was asked for, in this state of the level; both stay at the checkpoint");
                stays_ = true;
                Go(Step::leaves);
                return false;
            }
            if (itself_ || scenes::Playing() || scenes::Current().holding) { g_sceneAt = stage::now; Go(Step::settles); return false; }
            story::Guard();
            engine::Place(engine::LaraInstance(), at);
            simpeer::Place(spot);
            if (const uint32_t stood = stage::now - since_; stood < 2000 || (!witness::Steady() && stood < kSteadyMs)) return false;
            story::Unguard();
            witness::Replay(spot);
            Go(Step::shows);
            return false;
        default:
            if (!witness::ReplayOver()) {
                if (g_alive && g_arrivals == arrivals_) return false;
                witness::Stop();
                why = "Lara died or the level went on";
                break;
            }
            g_inStory = false;
            return true;
        }
        Log("story: not watched from checkpoint %u: %s", other_->checkpoint, why);
        g_inStory = false;
        return true;
    }
    // After a story: the level begins once more, and the mod fires the own event for the node that asked then.
    // which: 0 where the scene belongs, 1 an earlier state of the level. how: see own_script::Choose; 2: fires nothing.
    bool OwnAsks(int which, int how, uint32_t t, const char** problem) {
        if (!t) {
            if (!entry_ || g_storyRan < 1) { *problem = "there was no story"; return true; }
            if (how == 6 && !Friend(problem)) return true;
            g_inStory = true;
            g_ownRan = g_ownDiffers = 0;
            own_script::Choose(how);
            // A story is over half a second after its scene; its script still works.
            Go(Step::records);
        }
        const coop::SceneKey key = entry_->key;
        const story::Try& now = entry_->at[try_];
        const char* why = nullptr;
        if (step_ == Step::records) {
            const bool rests = g_alive && stage::now - g_sceneAt >= kRestMs;
            if (!rests && stage::now - since_ < kAskMs) return false;  // some scenes run into the next, or into the next level
            if (!rests || strcmp(mod::Local().area, entry_->level)) kept_ = {};
            else if (!which && !(kept_ == key)) { aftermath::Keep(); kept_ = key; }
            before_ = now.checkpoint;
            if (which) {
                const story::Other* earlier = nullptr;
                for (int i = 0; i < entry_->others; ++i) if (!entry_->other[i].after) earlier = &entry_->other[i];
                if (!earlier) return OwnOver(-1, "the level has no earlier state");
                before_ = earlier->checkpoint;
            }
            asked_ = scenes::Asked().times;
            itself_ = false;
            own_script::Forget();
            if (!which) witness::Control(key); else witness::Stop();
            Go(Step::leaves);
        }
        if (step_ < Step::fires && scenes::Asked().times != asked_ && scenes::Asked().key == key) itself_ = true;
        switch (step_) {
        case Step::leaves: case Step::arrives:
            if (!Arrive(before_, &why)) return false;
            if (!why) { arrivals_ = g_arrivals; Go(Step::settles); return false; }
            break;
        case Step::settles:
            if (!g_alive || g_arrivals != arrivals_) { why = "Lara died or the level went on"; break; }
            if (itself_) { if (which) return OwnOver(5, "the level starts it by itself there"); Go(Step::plays); return false; }
            story::Guard();
            if (!which && how != 4 && stage::now - since_ >= 2000) story::GiveThings(*entry_);
            // As long after the start as a story fires its first event: animals and what Lara holds go by that time.
            if (stage::now - since_ < kFirstEventMs || (stage::now - g_sceneAt < kRestMs && stage::now - since_ < kLevelMs)) return false;
            if (which) aftermath::Keep(), kept_ = {};
            checkpoint_ = mod::Local().checkpoint;
            asked_ = scenes::Asked().times;
            tells_ = told_ = false;
            approach_ = 0;
            Go(Step::fires);
            return false;
        case Step::fires: {
            if (!g_alive || g_arrivals != arrivals_) { why = "Lara died or the level went on"; break; }
            story::Guard();
            if (scenes::Asked().times != asked_ && scenes::Asked().key == key) {
                Log("own asks: the own script asks for scene %u:%u, %u ms", key.unit, key.cine, stage::now - since_);
                story::Unguard();
                if (which) g_ownRan = 1;
                Go(Step::plays);
                return false;
            }
            // As one who has come here by playing: the parts of the way before the last event are behind her.
            if (how == 5 && approach_ >= 0) {
                if (stage::now - since_ < uint32_t(approach_) * 3000) return false;
                approach_ = story::Approach(*entry_, try_, approach_) ? approach_ + 1 : -1;
                return false;
            }
            if (how == 6) {  // a friend beside her waits with the scene, and the mod's own rules do the rest
                simpeer::Place(stage::lara);
                if (!tells_) { tells_ = true; simpeer::AskScene(key, true, &play_); }
                if (!simpeer::SaidBehind()) { if (stage::now - since_ < kAskMs) return false; return OwnOver(6, "nothing came of the friend's waiting"); }
                g_ownRan = 4;
                simpeer::Reload();
                if (!which) return OwnOver(4, "the friend was told that she is behind");
                Go(Step::stands);
                return false;
            }
            if (how == 2) tells_ = true;
            if (!tells_) {
                const auto result = own_script::Ask(play_, key, stage::lara);
                if (result == own_script::Result::loading && stage::now - since_ < kAskMs) return false;
                if (result == own_script::Result::loading) return OwnOver(6, "the file of the scene does not come");
                if (result == own_script::Result::noSource) return OwnOver(2, "no source");
                const bool unfired = result != own_script::Result::fired;
                if (unfired) g_ownRan = result == own_script::Result::absent ? 3 : 7;
                if (unfired && !which) return OwnOver(g_ownRan, "the object is not to be used");
                tells_ = true;
                if (unfired) { Go(Step::stands); return false; }
            }
            if (how != 2 && !own_script::Refused(GetTickCount())) return false;
            if (how != 2) g_ownRan = 4;
            if (!which) return OwnOver(4, "refused");
            Go(Step::stands);
            return false;
        }
        case Step::stands:  // the try has left nothing behind, and the way to the scene is still open
            if (!g_alive || g_arrivals != arrivals_) { why = "Lara died or the level went on"; break; }
            story::Guard();
            if (stage::now - since_ < kRestMs) return false;
            g_ownDiffers = aftermath::Compare("after the try") + (mod::Local().checkpoint != checkpoint_);
            asked_ = scenes::Asked().times;
            story::Begin(*entry_, try_, false);
            Go(Step::shows);
            return false;
        case Step::shows: {
            if (!g_alive || g_arrivals != arrivals_) { why = "Lara died or the level went on"; break; }
            story::Guard();
            const auto end = story::Fire();
            if (end == story::End::goesOn && stage::now - since_ < kStoryMs) return false;
            Log("own asks: afterwards the whole way %s", end == story::End::asked ? "starts the scene" : "does not start the scene");
            story::Unguard();
            return OwnOver(g_ownRan, end == story::End::asked ? "the way is open" : "the way is not open");
        }
        default:
            if (which) return OwnOver(1, "it plays in an EARLIER state of the level");
            if (!witness::Over()) {
                if (!witness::Shown() && !told_ && stage::now - since_ > kLackMs / 2) { told_ = true; story::LogMissing(); }
                if (!witness::Shown() && stage::now - since_ > kLackMs && !scenes::Playing()) story::ShowActors(*entry_);
                if (stage::now - since_ < (witness::Shown() ? kStoryMs : kJoinMs + kAskMs)) return false;
                why = "it was asked for and did not play to its end";
                story::LogMissing();
                break;
            }
            if (kept_ == key) {
                if (!g_alive || stage::now - g_sceneAt < kRestMs) { if (stage::now - since_ < kStoryMs) return false; why = "the level does not come to rest"; break; }
                g_ownDiffers = aftermath::Compare("after the scene");
            }
            return OwnOver(itself_ ? 5 : 1, itself_ ? "the level starts it by itself" : "played by the own script");
        }
        witness::Stop();
        return OwnOver(0, why);
    }
    bool OwnOver(int ran, const char* how) {
        simpeer::EndScene();
        g_ownRan = ran;
        g_inStory = false;
        Log("own asks: scene %u:%u from checkpoint %u: RESULT %d, %s; differs %d, frames %d, faults %d", entry_->key.unit, entry_->key.cine, before_, ran, how, g_ownDiffers, witness::Seen(), witness::Faults());
        return true;
    }
    coop::NodeKey play_{};  // that asked in the latest story
    coop::SceneKey kept_{};
    uint32_t before_ = 0;
    int checkpoint_ = 0;
    bool tells_ = false, told_ = false;
    int approach_ = 0;
    const story::Other* other_ = nullptr;
    story::Other same_{};
    uint32_t asked_ = 0;
    bool itself_ = false;  // the level started the scene as it arrived
    bool stays_ = false;
    float stands_[3]{};
    bool CarryWithLara(const Line& line, Do what, float a, float b, uint32_t t, const char** problem) {
        const uintptr_t enemy = stage::target ? engine::FindInstance(stage::target) : 0;
        const bool fromHome = what == Do::go || what == Do::place || what == Do::friendAt || what == Do::enemyAt || line.target == Target::home;
        if (fromHome && stage::LevelGone()) { *problem = kLeftBehind; return true; }
        switch (what) {
        case Do::walk: if (t >= uint32_t(b)) { hands::Walk(0, 0); return true; } WalkTo(a); return false;
        case Do::go: {
            stage::FromHome(a, b, target_);
            if (hands::Distance(target_, stage::lara, 2) < 40) { hands::Walk(0, 0); return true; }
            WalkTo(Toward(target_));
            if (t > (line.count > 2 ? uint32_t(line.value[2]) : kGoMs)) *problem = "she did not get there";
            return false;
        }
        case Do::face:
            if (t % 900 < 300) WalkTo(a); else hands::Walk(0, 0);
            if (t > kFaceMs) *problem = "she did not turn that way";
            if (t % 900 < 600 || fabs(hands::Wrap(float(Yaw()) - a)) > 25) return false;
            return true;
        case Do::place:
            stage::FromHome(a, b, target_);
            if (line.count > 2) target_[2] += float(line.value[2]);
            engine::Place(engine::LaraInstance(), {target_[0], target_[1], target_[2] + 5.f, 0});
            return true;
        case Do::press:
            hands::Hold(line.action, true);
            if (t < (line.count ? uint32_t(a) : 150)) return false;
            hands::Hold(line.action, false);
            return true;
        case Do::hold: hands::Hold(line.action, true); return true;
        case Do::release: hands::Hold(line.action, false); return true;
        case Do::look: case Do::lookAt: case Do::aim: {
            if (what != Do::look && line.target == Target::enemy && !stage::PlaceOf(stage::target, target_)) { *problem = "there is no enemy"; return false; }
            if (what != Do::look && line.target == Target::friendly && !TargetFriend()) { *problem = "there is no friend"; return false; }
            if (what != Do::look && line.target == Target::home) stage::FromHome(0, 0, target_);
            if (what == Do::aim) hands::Hold(kAimAction, true);
            if (t > kLookMs) *problem = "the camera did not get there";
            if (what == Do::look) return hands::TurnCameraTo(a, line.count > 1 ? b : kCalmPitch, 3, stage::now);
            return LookAt(target_, line.count ? a : kChest, what == Do::aim ? 1.f : 3.f) && (what != Do::aim || t > kRaiseMs);
        }
        case Do::friendAt: stage::FromHome(a, b, target_); if (line.count > 2) target_[2] += float(line.value[2]); simpeer::Place(target_); g_nearest = 1e9f; return true;
        case Do::enemy:
            if (!t) stage::target = 0;
            if (!t) npcs::Create(line.count ? uint32_t(a) : stage::kHuman);
            if (t > 500) stage::PickTarget();
            if (t > kEnemyMs) *problem = "no enemy came";
            return stage::Hp(stage::target) > 0;
        case Do::enemyAt:
            if (!enemy) { *problem = "there is no enemy"; return true; }
            stage::FromHome(a, b, target_);
            engine::Place(enemy, {target_[0], target_[1], target_[2] + 5.f, 0});
            if (auto* npc = simpeer::Npc(stage::kMirror)) memcpy(npc->position, target_, sizeof target_);
            return true;
        case Do::sameEnemy: if (!enemy) *problem = "there is no enemy"; else if (!simpeer::Connected()) *problem = "there is no friend"; else stage::PutMirror(); return true;
        case Do::hurt: if (enemy) npcs::Hurt(enemy, int(a)); else *problem = "there is no enemy"; return true;
        case Do::friendHurts: case Do::friendKills:
            if (auto* npc = simpeer::Npc(stage::kMirror)) npc->hp = what == Do::friendKills ? -1 : npc->hp - int(a);
            else *problem = "the friend has no such enemy";
            return true;
        case Do::askScene: if (!asking_ && Known(a, problem)) scenery::Play({stage::unit, uint32_t(a)});
            if (t > kAskMs) *problem = "another scene or its level pieces are in the way";
            asking_ = !*problem && !scenery::Asked(0) && !scenes::Current().follows;
            return !asking_;
        case Do::askSceneNow: if (Known(a, problem)) stage::AskFor(uint32_t(a), scenes::How(line.count > 1 && b >= 0 && b <= 2 ? int(b) : 0)); return true;
        case Do::dropScene: scenes::Drop(); return true;
        case Do::friendScene:
            if (Known(a, problem) && Friend(problem)) Announce({stage::unit, uint32_t(a)});
            return true;
        case Do::friendSceneRaw: if (Friend(problem)) Announce({uint32_t(a), uint32_t(b)}); return true;
        case Do::friendAsks: if (Known(a, problem) && Friend(problem)) simpeer::AskScene({stage::unit, uint32_t(a)}, false); return true;
        case Do::friendWaits: if (Known(a, problem) && Friend(problem)) simpeer::AskScene({stage::unit, uint32_t(a)}, true); return true;
        case Do::friendActorDirt: actorDirt_ = fminf(fmaxf(a, 0), 100); return true;
        case Do::actorBoneDirt: case Do::friendBoneDirt: {
            if (what == Do::actorBoneDirt && line.count > 2) g_dirtyActor = uint32_t(line.value[2]);
            const uintptr_t actor = scene_looks::Actor(g_dirtyActor);
            const bool notYet = what == Do::friendBoneDirt && line.count > 2;  // an actor of the friend's next scene
            uint32_t object = actor ? engine::ObjectNumber(actor) : 0;
            for (uint32_t i = 0; notYet && i < friendLooks_.count; ++i) if (friendLooks_.entries[i].id == g_dirtyActor) object = friendLooks_.entries[i].object;
            const uint32_t bones = notYet ? uint32_t(line.value[2]) : actor ? engine::Get<uint16_t>(engine::DrawableEntry(actor) + 0x38) : 0;
            const bool clean = what == Do::actorBoneDirt && !bones;  // never had any dirt
            if (!object || a < 0 || uint32_t(a) >= (clean ? coop::kSkinBones : bones) || bones > coop::kSkinBones) { *problem = "no such actor or bone; friend-looks names the actor"; return true; }
            g_dirtyBone = int(a);
            if (what == Do::actorBoneDirt) { scene_looks::Soil(actor, g_dirtyBone, b); return true; }
            if (!Friend(problem)) return true;
            // On top of the dirt of friend-actor-dirt.
            coop::EventMessage m{};
            m.type = coop::EventType::skin;
            m.skin = {g_friendScene.unit, g_friendScene.cine, g_dirtyActor, uint16_t(object), uint16_t(bones), {}};
            for (uint32_t i = 0; i < bones; ++i) m.skin.skin[i][0] = uint8_t(actorDirt_ * 2.55f);
            m.skin.skin[g_dirtyBone][0] = uint8_t(b * 2.55f);
            simpeer::Tell(m);
            for (uint32_t i = 0; i < friendLooks_.count; ++i) if (friendLooks_.entries[i].id == g_dirtyActor) memset(friendLooks_.entries[i].skin, 0, 3);
            m = {};
            m.type = coop::EventType::looks;
            m.looks = friendLooks_;
            simpeer::Tell(m);
            return true;
        }
        case Do::actorLooks:
            g_dirtyActor = uint32_t(a);
            if (!scene_looks::Hide(scene_looks::Actor(g_dirtyActor), uint64_t(line.value[1]) | uint64_t(line.value[2]) << 32)) *problem = "no such actor in the scene";
            return true;
        case Do::pictureSlot:
            if (a < 0 || a >= coop::kPictureKinds || b < 0 || b >= coop::kPicturePriorities) *problem = "no such kind or priority";
            else { g_pictureKind = int(a); g_picturePriority = int(b); }
            return true;
        case Do::ownPicture:
            if (int priority; !scene_picture::Kinds(uint32_t(a), &priority)) *problem = "the block is not loaded";
            else if (b) scene_picture::Put(uint32_t(a), b == 1 ? 0 : b / 1000); else scene_picture::TakeOff(uint32_t(a));
            return true;
        case Do::menuPicture: scene_picture::Colour(g_pictureKind, g_picturePriority, a != 0); return true;
        case Do::ownHair: if (!scene_hair::Set(uint32_t(a), b / 1000)) *problem = "she has no such look, or no simulated hair"; return true;
        case Do::friendHair: {
            if (!Friend(problem)) return true;
            if (!g_friendActs || g_sceneFriend != simpeer::Chosen() || a < 0) { *problem = "the friend acts in no scene"; return true; }
            if (friendPicture_.unit != g_friendScene.unit || friendPicture_.cine != g_friendScene.cine) friendPicture_ = {g_friendScene.unit, g_friendScene.cine, 0, 0, 0, {}, {}};
            friendPicture_.hair = uint32_t(a);
            coop::EventMessage m{};
            m.type = coop::EventType::picture;
            m.picture = friendPicture_;
            simpeer::Tell(m);
            return true;
        }
        case Do::friendPicture: {
            if (!Friend(problem)) return true;
            if (!g_friendActs || g_sceneFriend != simpeer::Chosen()) { *problem = "the friend acts in no scene"; return true; }
            coop::EventMessage m{};
            m.type = coop::EventType::picture;
            m.picture.unit = g_friendScene.unit;
            m.picture.cine = g_friendScene.cine;
            m.picture.frame = line.count > 3 ? uint32_t(line.value[3]) : 0;
            int priority = g_picturePriority;
            uint32_t kinds = a ? scene_picture::Kinds(uint32_t(a), &priority) : 0;
            if (a && !kinds) { kinds = 1u << g_pictureKind; priority = g_picturePriority; }  // a block that is not loaded here
            for (uint32_t k = 0; k < coop::kPictureKinds; ++k)
                if (kinds >> k & 1) m.picture.entries[m.picture.count++] = {uint32_t(a), b / 100, uint16_t(line.value[2]), uint8_t(k), uint8_t(priority), 0, 0, {}};
            if (kinds >> coop::kPictureFocus & 1) m.picture.focus[priority] = {coop::kLaraLook, 5};
            m.picture.hair = friendPicture_.hair;
            friendPicture_ = m.picture;
            simpeer::Tell(m);
            return true;
        }
        case Do::friendNode: case Do::ownNode: case Do::friendNodesOver: {
            coop::NodeKey key{};
            coop::NodeKind kind{};
            if (what != Do::friendNodesOver) {
                if (!scene_effects::NodeAt(int(a), uint32_t(b), &key, &kind)) { *problem = "the level has no such node"; return true; }
                g_nodeActor = int(a);
            }
            if (what == Do::ownNode) { scene_effects::PlayOwn(key); return true; }
            if (!Friend(problem)) return true;
            if (!g_friendActs || g_sceneFriend != simpeer::Chosen()) { *problem = "the friend acts in no scene"; return true; }
            if (what == Do::friendNodesOver || friendNodes_.unit != g_friendScene.unit || friendNodes_.cine != g_friendScene.cine)
                friendNodes_ = {g_friendScene.unit, g_friendScene.cine, 0, 0, {}};
            if (what == Do::friendNode && friendNodes_.count < coop::kPlayMax) {
                const uint16_t age = uint16_t(line.count > 2 ? line.value[2] : 0);
                const double other = line.count > 3 ? line.value[3] : 0;
                if (other > 0) ++key.print;
                coop::NodePlay& play = friendNodes_.plays[friendNodes_.count++];
                play = {key, LookId(other < 0 ? other : a), uint16_t(age ? 0 : ++friendPlays_), age, 0, kind, 0, {}, {}, {}};
            }
            coop::EventMessage m{};
            m.type = coop::EventType::nodes;
            m.nodes = friendNodes_;
            simpeer::Tell(m);
            return true;
        }
        case Do::friendHolds: {
            if (!Friend(problem)) return true;
            if (!g_friendActs || g_sceneFriend != simpeer::Chosen() || a < 0 || a >= coop::kPropMax) { *problem = "the friend acts in no scene, or there is no such thing"; return true; }
            if (friendProps_.unit != g_friendScene.unit || friendProps_.cine != g_friendScene.cine) friendProps_ = {g_friendScene.unit, g_friendScene.cine, 0, 0, {}};
            uint32_t k = 0;
            while (k < friendProps_.count && friendProps_.entries[k].thing != uint8_t(a)) ++k;
            if (k == friendProps_.count) ++friendProps_.count;
            friendProps_.entries[k] = {uint64_t(line.count > 3 ? line.value[3] : 0), uint16_t(b), uint8_t(line.count > 2 ? line.value[2] : 0), uint8_t(a), {}};
            coop::EventMessage m{};
            m.type = coop::EventType::props;
            m.props = friendProps_;
            simpeer::Tell(m);
            return true;
        }
        case Do::friendHangs: {
            if (!Friend(problem)) return true;
            if (!g_friendActs || g_sceneFriend != simpeer::Chosen()) { *problem = "the friend acts in no scene"; return true; }
            coop::GearEvent gear{};
            gear.unit = uint16_t(g_friendScene.unit);
            gear.cine = uint16_t(g_friendScene.cine);
            gear.count = a != 0;
            gear.entries[0].object = uint16_t(a);
            gear.entries[0].at = uint16_t(b);
            gear.entries[0].atKind = coop::LinkKind::marker;
            gear.actor = line.count > 2 ? uint32_t(line.value[2]) : 0;
            if (!gear.actor) { simpeer::Hold(gear); return true; }
            coop::EventMessage m{};
            m.type = coop::EventType::gear;
            m.gear = gear;
            simpeer::Tell(m);
            return true;
        }
        case Do::friendRope: {
            if (!Friend(problem)) return true;
            if (!g_friendActs || g_sceneFriend != simpeer::Chosen()) { *problem = "the friend acts in no scene"; return true; }
            coop::EventMessage m{};
            m.type = coop::EventType::ropes;
            m.ropes = {g_friendScene.unit, g_friendScene.cine, 1, 0, {}};
            const float *from = stage::lara, c = line.value[2];
            m.ropes.ropes[0] = {{from[0] + a, from[1] + b, from[2] + c}, {from[0] + a, from[1] + b, from[2] + c - 200}, 3, 100, scene_materials::First(engine::LaraInstance(), 0)};
            simpeer::Tell(m);
            return true;
        }
        case Do::giveItem: engine::fn::AddItem(engine::Get<uint32_t>(engine::LaraPlayer() + 0x2310), int(a), 1, 0, true); return true;
        case Do::nodeIn: case Do::nodeOut: {
            const uintptr_t node = script_nodes::OfScript(uint32_t(a), uint32_t(b));
            constexpr int kSignal = 1;
            if (!node) *problem = "the level has no such script or node";
            else if (what == Do::nodeOut) engine::fn::SendOutput(node, int(line.value[2]), nullptr, kSignal);
            else {
                using Run = void(__thiscall*)(uintptr_t node, int message, void* data);
                constexpr int kFired = 2;
                auto& inputs = *reinterpret_cast<uint32_t*>(node + 0x14);
                const uint32_t before = inputs;
                inputs = 1u << (int(line.value[2]) & 31);
                (*reinterpret_cast<Run*>(engine::Get<uint32_t>(node) + 4))(node, kFired, nullptr);
                inputs = before;
            }
            return true;
        }
        case Do::objective: {
            const uintptr_t node = script_nodes::OfScript(uint32_t(a), uint32_t(b));
            const uintptr_t all = engine::Get<uint32_t>(engine::Base() + engine::at::kObjectives);
            const uintptr_t objective = node && all ? engine::fn::ObjectiveOf(all, engine::Get<uint32_t>(node + 0x1c)) : 0;
            if (!objective) *problem = "the node names no objective";
            else *reinterpret_cast<int*>(objective + 0x3c) = int(line.value[2]);
            return true;
        }
        case Do::giftUnmark: scene_gifts::Unmark(); return true;
        case Do::friendGives: {
            if (!Friend(problem)) return true;
            coop::EventMessage m{};
            m.type = coop::EventType::gift;
            m.gift = simpeer::Gift();
            if (!m.gift.amount) *problem = "the friend has heard of no gift"; else simpeer::Tell(m);
            return true;
        }
        case Do::friendGains: if (Friend(problem)) simpeer::Share({uint32_t(a), uint32_t(b)}); return true;
        case Do::pad:
            if (a == 2) { pad::Shake(); return true; }
            if (!pad::Plug(a != 0)) *problem = "the game's controller code is not as known"; return true;
        case Do::ownSwap: scene_materials::Put(engine::LaraInstance(), int(a), int(b)); return true;
        case Do::friendLooks: case Do::friendSwap: case Do::friendSceneVersion: {
            if (!Friend(problem)) return true;
            if (!g_friendActs || g_sceneFriend != simpeer::Chosen()) { *problem = "the friend acts in no scene"; return true; }
            if (!SceneSame()) { friendLooks_ = {g_friendScene.unit, g_friendScene.cine, 0, 0, 0, {}}; friendSwaps_ = {g_friendScene.unit, g_friendScene.cine, 0, 0, {}}; }
            coop::EventMessage m{};
            if (what == Do::friendSwap) {
                const uintptr_t actor = ActorOf(line.value[0]);
                const uint32_t from = actor ? scene_materials::First(actor, int(b)) : 0, to = actor ? line.value[2] < 0 ? 0xfffe : scene_materials::First(actor, int(line.value[2])) : 0;
                if (!from || !to) { *problem = "no such actor or material"; return true; }
                friendSwaps_.count = from != to;
                friendSwaps_.entries[0] = {LookId(line.value[0]), from, to};
                m.type = coop::EventType::swaps;
                m.swaps = friendSwaps_;
            } else if (what == Do::friendSceneVersion) {
                if (!friendLooks_.count) { *problem = "friend-looks comes first"; return true; }
                friendLooks_.sceneVersion = a != 0;
                m.type = coop::EventType::looks;
                m.looks = friendLooks_;
            } else {
                const uint32_t id = LookId(line.value[0]);
                uint32_t k = 0;
                while (k < friendLooks_.count && friendLooks_.entries[k].id != id) ++k;
                if (k == coop::kLookMax) { *problem = "too many actors"; return true; }
                if (k == friendLooks_.count) ++friendLooks_.count;
                bool sceneVersion;
                const uint32_t object = line.value[1] ? uint32_t(line.value[1]) : costumes::WornObject(&sceneVersion);
                const uint8_t dirt = uint8_t(actorDirt_ * 2.55f);
                friendLooks_.entries[k] = {id, uint16_t(object), 0, uint64_t(line.value[2]) | uint64_t(line.value[3]) << 32, {dirt, 0}, 1, 0, {}, {}};
                if (id != coop::kLaraLook) g_dirtyActor = id;
                m.type = coop::EventType::looks;
                m.looks = friendLooks_;
            }
            simpeer::Tell(m);
            return true;
        }
        case Do::wear: if (!costumes::Change(int(a), int(b))) *problem = "the costume does not exist or is being changed"; return true;
        case Do::friendWears: case Do::friendWearsObject: case Do::friendDirt: {
            if (!Friend(problem)) return true;
            if (!simpeer::LaraWears()) { if (t > kJoinMs) *problem = "the friend heard of no costume"; return false; }
            coop::CostumeEvent& worn = friendWears_[simpeer::Chosen()];
            if (!worn.object) worn = *simpeer::LaraWears();
            if (what == Do::friendDirt) memset(worn.skin, int(fminf(fmaxf(a, 0), 100) * 2.55f), sizeof worn.skin);
            else worn.object = what == Do::friendWears ? costumes::ObjectOf(int(a), int(b)) : uint32_t(a);
            if (what == Do::friendWears) worn.state = uint32_t(b);
            if (!worn.object) *problem = "no such costume"; else simpeer::Wear(worn);
            return true;
        }
        case Do::friendPiece:
            if (!scenery::Neighbour(uint32_t(a), int(b), line.value[2] != 0)) *problem = "the unit is not loaded, or has no such piece";
            return true;
        case Do::denyCostume: costumes::Deny(int(a)); return true;
        case Do::simulatedHair: hair::Simulate(a != 0); return true;
        case Do::room: costumes::Room(uint32_t(a)); return true;
        case Do::keepLoaded: loads::Keep(uint32_t(a)); return true;
        case Do::holdLibraries: scene_libraries::Hold(a != 0); shared_refs::Watch(true); return true;
        case Do::ledges: ledges::Log(a); return true;
        case Do::lockWalking: LockWalking(int(a)); return true;
        case Do::die: g_mayDie = true; npcs::Hurt(engine::LaraInstance(), 1000000); return true;
        case Do::pause: (a != 0 ? engine::fn::PauseWorld : engine::fn::EndPauseWorld)(0); return true;
        case Do::save: engine::fn::AskToSave(); return true;
        case Do::savePart: {
            const uint8_t requested = 1;  // the save, and that it is a partial one
            memcpy(reinterpret_cast<void*>(engine::Base() + engine::at::kSaveAsked), &requested, 1);
            memcpy(reinterpret_cast<void*>(engine::Base() + engine::at::kSaveIsPartial), &requested, 1);
            return true;
        }
        default: *problem = "not a command for the game"; return true;
        }
    }
    bool SceneSame() const { return friendLooks_.unit == g_friendScene.unit && friendLooks_.cine == g_friendScene.cine; }
    static uint32_t LookId(double number) { return number < 0 ? coop::kLaraLook : uint32_t(number); }
    static uintptr_t ActorOf(double number) { return number < 0 ? engine::LaraInstance() : scene_looks::Actor(uint32_t(number)); }
    coop::LooksEvent friendLooks_{};
    coop::SwapsEvent friendSwaps_{};
    float actorDirt_ = 0;
    coop::NodesEvent friendNodes_{};
    coop::PictureEvent friendPicture_{};
    coop::PropsEvent friendProps_{};
    uint32_t friendPlays_ = 0;
    bool TargetFriend() {
        const auto* seen = simpeer::Connected() ? simpeer::Own() : nullptr;
        if (seen) memcpy(target_, seen->position, sizeof target_);
        return seen;
    }
    static bool Friend(const char** problem) {
        if (!simpeer::Connected()) *problem = "there is no friend";
        return !*problem;
    }
    static bool Known(float cine, const char** problem) {
        if (stage::LevelGone()) *problem = kLeftBehind;
        else if (cine < 0 || !stage::PickScene() || uint32_t(cine) >= stage::sceneCount) *problem = "the level has no such scene";
        else if (!scenery::Known({stage::unit, uint32_t(cine)})) *problem = "the level pieces of the scene are not known";
        return !*problem;
    }
    static void Announce(coop::SceneKey key) {
        if (g_friendActs) TellScene(ScenePhase::playing);  // the one before has begun by now
        g_friendActs = true;
        g_friendScene = key;
        g_friendToldAt = stage::now;
        g_sceneFriend = simpeer::Chosen();
        TellScene(ScenePhase::start);
    }
};
GameHost g_host;
script::Runner g_runner;

void Load() {
    static char text[16384];
    if (selftest::ReadBeside(L"trcoop-selftest-script.txt", text, sizeof text)) g_runner.Load(text, g_host);
    else g_runner.Load("", g_host);
}
// No level goes on from there, so every later step would only wait out its time.
bool LeftForMenu() {
    constexpr uint32_t kInMainMenu = 3, kMenuMs = 30000;
    static uint32_t since;
    if (!g_arrivals || engine::Get<uint32_t>(engine::Base() + engine::at::kMainState) != kInMainMenu) since = stage::now;
    return stage::now - since > kMenuMs;
}
void Died() {
    hands::LetGo();
    Log("scripted: Lara is dead or the level is gone");
    const int chosen = simpeer::Chosen();
    for (int i = 0; i < simpeer::kFriends; ++i) { simpeer::Choose(i); if (simpeer::Connected()) simpeer::TellReloaded(coop::AreaHash(mod::Local().area)); }
    simpeer::Choose(chosen);
}

}  // namespace

void Tick(uint32_t now, const coop::Snapshot& local) {
    if (g_runner.finished()) return;
    static const bool loaded = (Load(), true);
    uint32_t away;
    if (!loaded || !stage::Clock(now, &away)) return;
    if (g_inStory) story::SkipFilm();
    const bool was = g_alive;
    g_there = (local.flags & coop::Playing) && stage::FindLara();
    g_alive = g_there && !(local.flags & coop::Dead);
    if (g_alive && simpeer::Connected()) g_nearest = fminf(g_nearest, hands::Distance(simpeer::Own()->position, stage::lara, 2));
    if (was && !g_alive) {
        Died();
        const bool dead = local.flags & coop::Dead;
        if (dead) { scenery::Died(); story::LevelLeft(); } else { g_friendActs = false; stage::ForgetLevel(); }
        if (!g_mayDie && !g_inStory && (dead || !(g_mayLeave || g_leaving || g_inStory))) g_runner.Fail(dead ? "Lara died" : "the level was left");
    }
    if (!was && g_alive) { stage::ForgetHome(); stage::FindLara(); stage::PickScene(); stage::target = 0; g_mayDie = false; ++g_arrivals; }
    static uint32_t playedAt;
    if (!(g_alive && g_inStory && local.flags & coop::Paused)) playedAt = now;
    else if (now - playedAt > 2000) {
        Log("story: a tutorial stopped the world; the test lets it go on");
        engine::fn::EndPauseWorld(0);
        playedAt = now;
    }
    if (g_alive && !g_mayDie) stage::KeepAlive();
    if (!g_alive || !was || scenes::Playing()) g_sceneAt = stage::now;
    if (g_friendActs && stage::now - g_friendToldAt >= kRepeatMs) {
        g_friendToldAt = stage::now;
        TellScene(ScenePhase::playing);
    }
    static int logged;
    if (const Line* line = g_runner.current(); line && line->number != logged) {
        logged = line->number;
        Log("scripted: line %d, %s; state %.0f, %.0f %.0f %.0f from home", logged, line->command->name, State<0>(), Offset<0>(), Offset<1>(), Offset<2>());
    }
    if (g_alive) { scenery::Tick(); story::Tick(local.flags & coop::Paused); witness::Tick(); }
    shared_refs::Tick();
    if (LeftForMenu()) g_runner.Fail("the game went back to its main menu");
    if (scenery::Problem()) g_runner.Fail(scenery::Problem());
    if (models::BoneFaults()) g_runner.Fail("deformed bones on a friend's model");
    g_runner.Step(stage::now, g_host);
    if (g_runner.finished()) { if (g_alive) hands::LetGo(); mod::DisconnectSimulated(); pad::Plug(false); }
}
bool Finished() { return g_runner.finished(); }
bool Failed() { return g_runner.failed(); }
const char* Lines() { return g_runner.lines(); }
const char* Failure() { return g_runner.failure(); }

}  // namespace scripted

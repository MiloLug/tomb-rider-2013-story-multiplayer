#include "features/scenes.h"

#include <math.h>
#include <string.h>

#include "engine/engine.h"
#include "engine/game.h"
#include "engine/input.h"
#include "platform/log.h"
#include "features/attachments.h"
#include "features/forced_scene.h"
#include "features/lara_clothes.h"
#include "features/level_pieces.h"
#include "features/bystanders.h"
#include "features/level_links.h"
#include "features/level_ropes.h"
#include "features/level_things.h"
#include "features/npcs.h"
#include "features/own_script.h"
#include "features/scene_input.h"
#include "features/scene_effects.h"
#include "features/scene_gifts.h"
#include "features/scene_hair.h"
#include "features/scene_looks.h"
#include "features/scene_materials.h"
#include "features/scene_models.h"
#include "features/scene_picture.h"
#include "features/scene_props.h"
#include "features/script_nodes.h"
#include "features/story_marks.h"
#include "core/scene.h"

namespace scenes {
namespace {

using namespace engine;
using coop::EventMessage;
using coop::EventType;
using coop::SceneKey;

coop::World* g_world;
const coop::Peers* g_peers;
coop::SceneGate g_gate;
uint32_t g_tickThread;
coop::PlayGap g_gap;
#ifdef TRCOOP_AUTOTEST
bool g_noScript;  // the call comes from the self-test: nobody has loaded the actors
#else
constexpr bool g_noScript = false;
#endif
bool g_droppedDead;
bool g_supported, g_registered;

struct HeldCall { SceneKey key; uintptr_t scene; bool loadIfNeeded, haveHeading; float heading[2]; bool noScript; } g_calls[coop::kHeldMax];
size_t g_callCount;
SceneKey g_ownAsked[coop::kHeldMax];  // by the own script, and not on screen yet
size_t g_ownCount;

float g_heading[2], g_lastPosition[3];  // the way Lara last walked
bool g_haveHeading;
coop::SceneWall g_wall;
coop::SceneNet g_net;
uint64_t g_actor;  // of the friend's scene, or of the last one
coop::SceneInput g_seen;  // at the latest update

// The script nodes that asked for the latest scenes: here, and in the friends' games.
struct Play { uint64_t from; SceneKey key; coop::NodeKey node; };
struct Plays {
    Play of[16];
    size_t next = 0;
    const Play* Find(uint64_t from, SceneKey key) const {
        for (const Play& p : of) if (p.node.nodes && p.from == from && p.key == key) return &p;
        return nullptr;
    }
    void Note(uint64_t from, SceneKey key, const coop::NodeKey& node) {
        const Play* known = Find(from, key);
        (known ? of[known - of] : of[next++ % (sizeof of / sizeof *of)]) = {from, key, node};
    }
} g_ownPlays, g_theirPlays;
struct { SceneKey key; uint32_t since, at; bool loads, fired; } g_ownTry;
constexpr uint32_t kFileMs = 15000;  // for the scene's file, before her own script is asked
#ifdef TRCOOP_AUTOTEST
int g_draw;
#endif

int At(const char* bytes) { int v; memcpy(&v, bytes, sizeof v); return v; }

bool Hosted(uintptr_t lara) {
    alignas(8) char value[8]{};
    const char* goal = fn::GoalNamed(value, "HostedState");
    const uintptr_t animation = fn::AnimationPart(lara);
    if (!goal || !animation) return false;
    return fn::AnimationGoal(animation, 0) == At(goal);
}

coop::Cast CastOf(uintptr_t handler) {
    return !SceneIsRead(handler) ? coop::Cast::unread : SceneTakesPlayer(handler) ? coop::Cast::taken : coop::Cast::open;
}
// While a script's next scene is still loading the one before is on screen; the friends may not know a friend's scene yet.
uintptr_t OwnCopy(bool running) {
    const uintptr_t handler = g_gate.engaged() ? forced::Current(g_gate.scene()) : 0;
    return handler || !running || g_gate.follows() ? handler : SceneHandler();
}

bool InMove(uintptr_t lara) { return lara && (npcs::InStruggle(lara) || Hosted(lara)); }

// Changes with the checkpoint and with what is shown of the level.
uint32_t StoryNow(const coop::Snapshot& local, uint32_t now) {
    static coop::PiecesEvent pieces;
    static uint32_t readAt, sum;
    if (sum && now - readAt < 500) return sum;
    readAt = now;
    pieces::ReadAll(pieces);
    sum = 2166136261u;
    const auto add = [](const void* data, size_t size) { for (size_t i = 0; i < size; ++i) sum = (sum ^ static_cast<const uint8_t*>(data)[i]) * 16777619u; };
    add(&local.checkpointUnit, sizeof local.checkpointUnit);
    add(&local.checkpoint, sizeof local.checkpoint);
    add(pieces.units, pieces.count * sizeof *pieces.units);
    return sum |= 1;
}
uint32_t Chance() {
#ifdef TRCOOP_AUTOTEST
    return uint32_t(g_draw);
#else
    LARGE_INTEGER count;
    QueryPerformanceCounter(&count);
    return uint32_t(count.QuadPart * 2654435761u) >> 16;
#endif
}

coop::SceneInput Input(uint32_t now) {
    coop::SceneInput in{};
    coop::Snapshot local;
    in.now = now;
    in.running = SceneRuns() && !forced::pending();
    in.playing = game::ReadSnapshot(reinterpret_cast<uint8_t*>(Base()), &local) && (local.flags & coop::Playing);
    in.paused = in.playing && (local.flags & coop::Paused);
    in.dead = in.playing && (local.flags & coop::Dead);
    in.busy = in.playing && !in.dead && InMove(LaraInstance());
    // The game's own menus close the walking actions, too.
    const bool byScript = WalkingLocked();
    in.locked = in.playing && !in.dead && !in.paused && (byScript || Hosted(LaraInstance()));
    in.hosted = in.locked && !byScript;
    in.cast = CastOf(OwnCopy(in.running));
    memcpy(in.position, local.position, sizeof in.position);
    in.chance = Chance();
    if (g_peers) {
        coop::SeeFriends(*g_peers, local, Origins(), in);
        if (in.playing && g_peers->connected()) in.story = StoryNow(local, now);
    }
    return in;
}

void DropHeld() {
    for (size_t i = 0; i < g_callCount; ++i) forced::Release(g_calls[i].scene);
    g_callCount = g_ownCount = 0;
    own_script::Forget();
    g_ownTry = {};
    g_gate.Reset();
    scene_gifts::Reset();
    pieces::ForgetFriends();  // the level may load before the next update
    g_haveHeading = false;
}

// The script outranks the mark: a save made inside a scene brings it back to before that scene.
void NoteOwnAsk(SceneKey key) {
    story_marks::Set(key, false);
    for (size_t i = 0; i < g_ownCount; ++i) if (g_ownAsked[i] == key) return;
    if (g_ownCount == coop::kHeldMax) memmove(g_ownAsked, g_ownAsked + 1, --g_ownCount * sizeof *g_ownAsked);
    g_ownAsked[g_ownCount++] = key;
}
void MarkPassed() {
    size_t left = 0;
    for (size_t i = 0; i < g_ownCount; ++i) {
        const uintptr_t handler = forced::Current(g_ownAsked[i]);
        if (handler && ScenePlays(handler)) story_marks::Set(g_ownAsked[i], true);
        else g_ownAsked[left++] = g_ownAsked[i];
    }
    g_ownCount = left;
}

void KeepReference(uintptr_t scene) { ++*reinterpret_cast<uint8_t*>(scene + 0xc); }

#ifdef TRCOOP_AUTOTEST
AskedFor g_asked;
#endif

void __cdecl OnPlay(void* self, int argc, uint8_t* args, void* result) {
    const uintptr_t scene = Get<uint32_t>(reinterpret_cast<uintptr_t>(self));
    if (scene && g_registered && GetCurrentThreadId() == g_tickThread) {
        const SceneKey key{Get<uint32_t>(scene + 8), Get<uint32_t>(scene)};
        const bool loading = Get<uint8_t>(Base() + at::kLoadingScreen) != 0, loadIfNeeded = args[0] != 0;
        forced::HandToScript(key);
        if (!g_noScript) { scene_gifts::OwnScript(key); own_script::Asked(key); NoteOwnAsk(key); }
        const coop::SceneInput in = Input(GetTickCount());
        // Before looking for a held call: after a load the script asks again, and the old call is void.
        if (g_gap.Left(in.playing, in.now)) { DropHeld(); pieces::PlayStopped(); }
        for (size_t i = 0; i < g_callCount; ++i) if (g_calls[i].key == key) { *static_cast<bool*>(result) = true; return; }
        if (!g_noScript) forced::MakeRoom(scene, loadIfNeeded);
        // Such a call fails at once when the scene is not loaded, and the script has to be told.
        const bool canFail = !loadIfNeeded && !fn::SceneStream(Get<uint32_t>(scene + 4));
        coop::NodeKey play{};
        script_nodes::KeyOf(script_nodes::Running(), play);
        if (!g_noScript) g_ownPlays.Note(0, key, play);
#ifdef TRCOOP_AUTOTEST
        g_asked = {key, g_asked.times + 1, canFail, play};
#endif
        const bool held = !canFail && g_callCount < coop::kHeldMax && g_gate.Ask(key, loading, in);
        Log("scenes: scene %u:%u asked for by node %u of script %u, %s", key.unit, key.cine, play.index, play.owner, held ? "held" : "started");
        if (held) {
            KeepReference(scene);  // the script may drop its own while the call waits
            g_calls[g_callCount++] = {key, scene, loadIfNeeded, g_haveHeading, {g_heading[0], g_heading[1]}, g_noScript};
            *static_cast<bool*>(result) = true;
            return;
        }
        if (g_noScript) {
            KeepReference(scene);
            forced::Begin(key, scene, false, in.now);
            *static_cast<bool*>(result) = true;
            return;
        }
    }
    fn::ScriptPlaysScene(self, argc, args, result);
}

bool __fastcall OnInitType(void* self, void*, void* type) {
    const bool ok = fn::InitSceneType(self, type);
    fn::BindScriptCall(self, 1, reinterpret_cast<void*>(&OnPlay));
    return ok;
}

void Start(uintptr_t scene, bool loadIfNeeded) {
    if (!fn::PlayScene(scene, loadIfNeeded))
        Log("scenes: the game refused to start scene %u:%u", Get<uint32_t>(scene + 8), Get<uint32_t>(scene));
    forced::Release(scene);
}

void TrackHeading(const float position[3]) {
    const float dx = position[0] - g_lastPosition[0], dy = position[1] - g_lastPosition[1], length = sqrtf(dx * dx + dy * dy);
    if (length < 10.f) return;
    if (length < 300.f) { g_heading[0] = dx / length; g_heading[1] = dy / length; g_haveHeading = true; }
    memcpy(g_lastPosition, position, sizeof g_lastPosition);
}

void HoldBack(uintptr_t lara, const float position[3]) {
    TrackHeading(position);
    const HeldCall* call = nullptr;
    for (size_t i = 0; g_gate.holding() && i < g_callCount; ++i) if (g_calls[i].key == g_gate.key()) call = &g_calls[i];
    if (!call || !call->haveHeading) { g_wall.Reset(); return; }
    Vector to{0, 0, position[2], 0};
    if (!g_wall.Step(call->key, g_gate.spot(), call->heading, position, &to.x)) return;
    Place(lara, to);
    memcpy(g_lastPosition, &to, sizeof g_lastPosition);  // being put back is no walking direction
}

#ifdef TRCOOP_AUTOTEST
int g_caught;
#endif
bool g_moved;  // to the acting player, for the scene that is followed
void CatchFall(const coop::SceneInput& in, bool taken, uintptr_t player) {
    coop::NetInput n{};
    n.now = in.now;
    n.lives = in.playing && !in.dead;
    n.scene = in.running || g_gate.follows() || forced::active() || in.locked || in.paused;
    n.taken = taken || g_moved;
    n.stands = LaraStands();
    n.climbs = in.busy || fn::MarkupHeld(player);
    memcpy(n.position, in.position, sizeof n.position);
    for (const auto& f : in.friends) if (f.id && f.id == g_actor) n.actor = &f;
    if (!n.scene || !n.lives) g_moved = false;
    if (!g_net.Step(n)) return;
    Vector to{n.actor->position[0], n.actor->position[1], n.actor->position[2] - 50.f, 0};
    fn::TeleportLara(player, &to);
    Log("scenes: she was falling, or far from the friend, after the scene: put to the friend from %.0f %.0f %.0f", double(in.position[0]), double(in.position[1]), double(in.position[2]));
#ifdef TRCOOP_AUTOTEST
    ++g_caught;
#endif
}

int FrameOf(SceneKey scene) {
    const uintptr_t handler = forced::Current(scene);
    return handler && ScenePlays(handler) ? SceneFrame(handler) : 0;
}

// True when the friends were told that a scene plays.
bool Carry(const coop::SceneOrders& o, uint32_t now) {
    for (size_t i = 0; i < o.releaseCount; ++i)
        for (size_t c = 0; c < g_callCount; ++c) {
            if (!(g_calls[c].key == o.release[i])) continue;
            const HeldCall call = g_calls[c];
            for (size_t k = c; k + 1 < g_callCount; ++k) g_calls[k] = g_calls[k + 1];
            --g_callCount;
            Log("scenes: scene %u:%u released", call.key.unit, call.key.cine);
            if (call.noScript) { forced::Begin(call.key, call.scene, false, now); break; }
            forced::HandToScript(call.key);
            scene_gifts::OwnScript(call.key);
            Start(call.scene, call.loadIfNeeded);
            break;
        }
    if (o.direct) {
        const uintptr_t scene = fn::SceneReference(o.scene.unit, o.scene.cine);
        if (scene) forced::Begin(o.scene, scene, true, now);
    }
    bool told = false, begins = false, fresh = false;
    SceneKey begun;
    for (size_t i = 0; i < o.sendCount; ++i) {
        EventMessage m = o.send[i];
        const bool playing = m.type == EventType::scene && m.scene.phase == coop::ScenePhase::playing;
        told |= playing;
        const bool starts = m.type == EventType::scene && m.scene.phase == coop::ScenePhase::start;
        fresh |= starts;
        // Before the scene's own word, so that the friend's script can be asked as soon as that is heard.
        const bool asks = m.type == EventType::scene && (m.scene.phase == coop::ScenePhase::request || (starts && !m.scene.actor));
        if (const Play* p = asks ? g_ownPlays.Find(0, {m.scene.unit, m.scene.cine}) : nullptr) {
            EventMessage ask{};
            ask.type = EventType::ask;
            ask.ask = {m.scene.unit, m.scene.cine, p->node};
            g_world->SendToAll(*g_peers, ask);
        }
        if (playing || starts) { begins = true; begun = {m.scene.unit, m.scene.cine}; }
        g_world->SendToAll(*g_peers, m);
    }
    if (begins) pieces::Send(*g_world, *g_peers, begun, FrameOf(begun), true, fresh);
    return told;
}

void AskOwn(const coop::SceneOrders& o, const coop::SceneInput& in) {
    static int told;
    const int unfit = !g_gate.ownWaits() ? 0 : int(in.busy && npcs::InStruggle(LaraInstance())) | in.hosted << 1 | (in.locked && !in.hosted) << 2 | in.running << 3 | in.paused << 4;
    if (unfit && unfit != told) Log("own script: not asked yet, struggle %d, hosted %d, walking locked %d, scene %d, paused %d", unfit & 1, unfit >> 1 & 1, unfit >> 2 & 1, unfit >> 3 & 1, unfit >> 4 & 1);
    told = unfit;
    auto& t = g_ownTry;
    if (t.fired && !own_script::Waits()) t.fired = false;
    if (t.fired && own_script::Refused(in.now)) { t.fired = false; g_gate.OwnAnswer(t.key, coop::Own::refused); }
    if (!o.own) {
        if (t.loads && !t.fired) own_script::Forget();
        t.loads = false;
        return;
    }
    if (t.fired) return;
    const Play* play = g_theirPlays.Find(o.ownFrom, o.ownKey);
    // It would have come before the scene's own word: their game cannot name the node.
    if (!play) { g_gate.OwnAnswer(o.ownKey, coop::Own::refused); return; }
    if (!t.loads || !(t.key == o.ownKey)) { t.key = o.ownKey; t.since = in.now; }
    else if (in.now - t.at < 250) return;  // each call walks the scripts
    t.at = in.now;
    float at[3];
    memcpy(at, in.position, sizeof at);
    for (const auto& f : in.friends) if (f.id == o.ownFrom) memcpy(at, f.position, sizeof at);
    using Result = own_script::Result;
    const Result result = own_script::Ask(play->node, o.ownKey, at);
    t.loads = result == Result::loading;
    if (t.loads && in.now - t.since < kFileMs) return;
    if (t.loads) { Log("own script: the file of scene %u:%u does not come", o.ownKey.unit, o.ownKey.cine); own_script::Forget(); t.loads = false; }
    t.fired = result == Result::fired;
    g_gate.OwnAnswer(o.ownKey, t.fired ? coop::Own::fired : result == Result::used ? coop::Own::passed : coop::Own::refused);
}

void __fastcall Update(Callback*, void*) {
    if (GetCurrentThreadId() != g_tickThread) return;
    const uint32_t now = GetTickCount();
    const coop::SceneInput in = Input(now);
    if (g_gap.Left(in.playing, now)) { DropHeld(); pieces::PlayStopped(); }
    if (in.playing) { pieces::PlayGoesOn(now); MarkPassed(); }
    if (!g_gate.Hears()) { scene_looks::ForgetFriends(); scene_picture::ForgetFriends(); scene_props::ForgetFriends(); scene_effects::ForgetFriends(); level_things::ForgetFriends(); attachments::ForgetFriends(); level_ropes::ForgetFriends(); level_links::ForgetFriends(); bystanders::ForgetFriends(); }
    static coop::SceneOrders orders;
    g_gate.Update(in, orders);
    g_seen = in;
    AskOwn(orders, in);
    const bool told = Carry(orders, now);
    pieces::Follow(g_gate.follows(), g_gate.scene(), g_gate.follows() ? FrameOf(g_gate.scene()) : 0);
    pieces::CorrectSave(in.playing);
    clothes::CorrectSave(in.playing);
    const SceneKey scene = g_gate.scene();
    const SceneKey* next = in.playing && g_gate.follows() && !g_gate.started() ? &scene : nullptr;
    forced::Prepare(next, g_gate.started() ? &scene : nullptr, g_gate.due());
    scene_props::Update(forced::Key(), in.playing ? forced::Lacking() : 0, now);
    forced::Update(in, g_gate.follows(), g_gate.acting(), next);
    // Between two scenes of the friend the ground stays as it is.
    const bool between = !in.running && g_gate.mayGoOn(now);
    const uintptr_t lent = in.playing ? forced::Playing(forced::Key()) : 0;
    pieces::Update(in, {forced::active() || between, forced::pending(), g_gate.follows() != 0, lent && !fn::SceneMovesLara(lent)});
    // The script can ask for the next scene before this one is gone.
    static SceneKey acted;
    if (g_gate.acting() && (forced::Current(scene) || !forced::Current(acted))) acted = scene;
    if (in.playing && g_gate.acting() && !told) pieces::Send(*g_world, *g_peers, acted, FrameOf(acted), false, false);
    scene_looks::Update(*g_world, *g_peers, in.playing && g_gate.acting() ? &acted : nullptr, told, g_gate.follows());
    SceneKey completed;
    if (forced::TakeCompleted(completed)) scene_gifts::Completed(completed);
    scene_gifts::Update(*g_world, *g_peers, {in.playing && !in.dead, in.playing && in.running && g_gate.acting() ? &acted : nullptr, forced::Shown()});
    level_links::Send(*g_world, *g_peers, in.playing && g_gate.acting() ? &acted : nullptr, told);
    level_things::Send(*g_world, *g_peers, in.playing && g_gate.acting() ? &acted : nullptr, told);
    level_ropes::Send(*g_world, *g_peers, in.playing && g_gate.acting() ? &acted : nullptr, told);
    bystanders::Send(*g_world, *g_peers, in.playing && g_gate.acting() ? &acted : nullptr, told);
    attachments::SendActors(*g_world, *g_peers, in.playing && g_gate.acting() ? &acted : nullptr, told);
    // A friend whom the scene lets walk on stays in the own level.
    const uintptr_t level = lent && !forced::pending() && SceneTakesPlayer(lent) ? lent : 0;
    if (in.playing && g_gate.follows() && !level) level_things::Watch();
    level_links::Update(level, forced::Key(), between);
    level_things::Update(level, forced::Key(), g_gate.follows(), between);
    for (int i = 0; i < coop::kMaxPeers; ++i) if (g_gate.follows() && g_peers->at(i).peer() == g_gate.follows()) attachments::Receive(g_world->gear(i));
    level_ropes::Update(level, forced::Key(), between);
    bystanders::Update(level, forced::Key(), g_gate.follows(), between);
    attachments::AsTheirs(forced::pending() ? 0 : lent, forced::Key(), g_gate.follows(), between);
    if (lent && !forced::pending() && SceneTakesPlayer(lent)) {
        scene_picture::Show(forced::Key(), SceneFrame(lent));
        scene_effects::Show(forced::Key(), lent, in.paused);
    } else {
        scene_picture::GiveBack();
        scene_effects::GiveBack();
    }
    if (!in.playing) scene_picture::ForgetBlack();
    else {
        using Shows = coop::BlackLeft::Shows;
        const bool mods = lent && !forced::pending();
        scene_picture::WatchBlack(mods ? Shows::mods : in.running ? Shows::others : Shows::nothing, forced::Starts(), Get<uint8_t>(Base() + at::kLoadingScreen) != 0);
    }
    if (in.playing && g_peers->connected()) scene_hair::Learn();
    scene_effects::Listen(in.playing && g_peers->connected() > 0);
    if (!in.playing || !g_gate.acting()) { scene_picture::Stopped(); scene_props::Stopped(); scene_effects::Stopped(); }
    else if (const uintptr_t led = forced::Current(acted); !in.paused && SceneIsRead(led)) {  // a menu changes the picture, too
        scene_props::Send(*g_world, *g_peers, acted, led, told);
        scene_picture::Send(*g_world, *g_peers, acted, SceneFrame(led), told);
        scene_effects::Send(*g_world, *g_peers, acted, led, told);
    }
    if (in.dead && !g_droppedDead) DropHeld();
    g_droppedDead = in.dead;

    const uintptr_t player = LaraPlayer(), lara = LaraInstance();
    if (!in.playing || !player || !lara) { g_net = {}; g_moved = false; return; }
    if (g_gate.follows()) g_actor = g_gate.follows();
    if (orders.die) {
        Log("scenes: the acting player died");
        npcs::Hurt(lara, 1000000);
    }
    if (orders.move) {
        Vector to{orders.to[0], orders.to[1], orders.to[2] - 50.f, 0};  // the engine's teleport adds 50 to the height
        fn::TeleportLara(player, &to);
        g_moved = true;
    }
    // in.position is from before a move.
    if (!orders.move) CatchFall(in, lent && SceneTakesPlayer(lent), player);
    // A tutorial that has stopped the world waits for her own key.
    scene_input::Update(*g_world, *g_peers, now, lara, g_gate.watching() && !in.paused, g_gate.acting());
    // Watching, she goes where the acting player goes; in.position is from before a move.
    if (g_gate.watching() || orders.move || (in.running && !g_gate.loose())) g_wall.Reset();
    else if (!in.dead) HoldBack(lara, in.position);
}
void* const g_table[] = {reinterpret_cast<void*>(&Update)};
Callback g_callback{g_table};

struct Slot { uint32_t slot, original; void* replacement; };
const Slot kSlots[] = {
    {slot::kInitSceneType, fn::InitSceneType.rva, reinterpret_cast<void*>(&OnInitType)},
    {slot::kMiscInput, fn::RunMiscInput.rva, reinterpret_cast<void*>(&scene_input::OnMiscInput)},
    {slot::kTimedAction, fn::RunTimedAction.rva, reinterpret_cast<void*>(&scene_input::OnTimedAction)},
    {slot::kSceneCanPlay, fn::SceneCanPlay.rva, reinterpret_cast<void*>(&forced::OnReadyToPlay)},
    {slot::kSceneFramesOver, fn::SceneFramesOver.rva, reinterpret_cast<void*>(&scene_models::OnIsOver)},
    {slot::kAlternateAction, fn::RunAlternateAction.rva, reinterpret_cast<void*>(&scene_input::OnAlternateAction)},
};

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::InitSceneType.rva, "\x55\x8b\xec\x56\xff\x75\x08\x8b\xf1", 9},
        {fn::ScriptPlaysScene.rva, "\x55\x8b\xec\x8b\x45\x10\x8b\x4d\x08", 9},
        {fn::BindScriptCall.rva, "\x55\x8b\xec\x8b\x41\x1c\x8b\x48\x08", 9},
        {fn::LoadScene.rva, "\x55\x8b\xec\x56\x8b\xf1\xff\x76\x08", 9},
        {fn::PlayScene.rva, "\x55\x8b\xec\x56\x8b\xf1\x8b\x46\x04", 9},
        {fn::SceneStream.rva, "\x55\x8b\xec\x8b\x55\x08\x33\xc9\xb8", 9},
        {fn::SceneReference.rva, "\x55\x8b\xec\x83\xec\x0c\x53\x8b\x5d\x08", 10},
        {fn::StopScene.rva, "\xe9\x0b\x00\x00\x00\xcc\xcc\xcc\xcc", 9},
        {fn::PlacementOf.rva, "\x55\x8b\xec\xff\x75\x08\xe8\xe5\x35", 9},
        {fn::SavedActor.rva, "\x55\x8b\xec\x56\x57\x8d\xb9\x4c\x21", 9},
        {fn::DropObject.rva, "\x55\x8b\xec\x8b\x4d\x08\x33\xd2\x8b", 9},
        {fn::UnitWithId.rva, "\x55\x8b\xec\x56\x8b\x75\x08\xb8", 8},
        {fn::UnitLoads.rva, "\x55\x8b\xec\xff\x75\x08\xe8\x55", 8},
        {fn::LoadNeighbour.rva, "\x55\x8b\xec\x56\x8b\x35", 6},
        {fn::PieceManager.rva, "\xa1\x30", 2},
        {fn::ShowPiece.rva, "\x55\x8b\xec\x56\x8b\x75\x08\x57\x56\x8b\xf9\xe8\x30\x43", 14},
        {fn::DropPiece.rva, "\x55\x8b\xec\x56\x8b\x75\x08\x57\x56\x8b\xf9\xe8\x20\x3f", 14},
        {fn::HidePiece.rva, "\x55\x8b\xec\x56\x8b\x75\x08\x57\x56\x8b\xf9\xe8\x60\x3a", 14},
        {fn::WriteSave.rva, "\x55\x8b\xec\x83\xec\x0c\x80\x3d", 8},
        {fn::SceneMovesLara.rva, "\xe9\x0b\x00\x00\x00\xcc\xcc\xcc\xcc", 9},
        {fn::SceneFramesOver.rva, "\x83\x79\x2c\xff\x0f\x94\xc0\xc3", 8},
        {fn::EndRemovalDelay.rva, "\x0f\xb7\x51\x5e\x8b\xc2\xc1\xe8", 8},
        {fn::SceneCanPlay.rva, "\x55\x8b\xec\x51\x56\x8b\xf1\x80\xbe", 9},
        {fn::CreatePlaced.rva, "\x55\x8b\xec\xff\x75\x14\xff\x75\x10", 9},
        {fn::PostToInstance.rva, "\x55\x8b\xec\x56\x8b\xf1\x0f\xb7", 8},
        {fn::ObjectPart.rva, "\x8b\x51\x50\x8b\x49\x54\x8b\xc1\x83\xc8\x00\x74\x21", 13},
        {fn::DropScene.rva, "\x55\x8b\xec\x83\xec\x08\x56\x8b\xf1\x80\x46\x0c\xff", 13},
        {fn::PressAction.rva, "\x55\x8b\xec\x51\x8b\x45\x08", 7},
        {fn::PushAction.rva, "\x53\x8b\xdc\x83\xec\x08", 6},
        {fn::PointAction.rva, "\x53\x8b\xdc\x83\xec\x08", 6},
        {fn::SourceOff.rva, "\x55\x8b\xec\x8b\x45\x08\x80\x7c\x08\x18\x00\x74", 12},
        {fn::SourceOn.rva, "\x55\x8b\xec\x8b\x45\x08\x80\x7c\x08\x18\x00\x75", 12},
        {fn::StruggleOf.rva, "\x55\x8b\xec\x56\x8b\x75\x08\x85\xf6", 9},
        {fn::TeleportLara.rva, "\x55\x8b\xec\x56\x8b\x75\x08\x8b\xce", 9},
        {fn::GoalNamed.rva, "\x55\x8b\xec\xff\x75\x0c\x8b\x4d\x08\x68", 10},
        {fn::AnimationPart.rva, "\x8b\x51\x54\x8b\xc2\x83\xc8\x00\x56\x8b\x71\x50", 12},
        {fn::AnimationGoal.rva, "\x55\x8b\xec\xff\x75\x08\x8b\xd1\xe8", 9},
        {fn::RunMiscInput.rva, "\x53\x8b\xdc\x83\xec\x08", 6},
        {fn::RunTimedAction.rva, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\xf1", 9},
        {fn::RunAlternateAction.rva, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\xf1", 9},
    };
    if (!npcs::Matches(base) || !script_nodes::Matches(base) || !own_script::Matches(base) || !scene_materials::Matches(base) || !scene_picture::Matches(base) || !scene_props::Matches(base) || !scene_effects::Matches(base) || !scene_hair::Matches(base) || !scene_gifts::Matches(base) || !level_ropes::Matches(base) || !SameBytes(base, signatures)) return false;
    for (const auto& s : kSlots)
        if (*reinterpret_cast<const uintptr_t*>(base + s.slot) != reinterpret_cast<uintptr_t>(base + s.original)) return false;
    return true;
}

void Install() {
    g_supported = Matches(reinterpret_cast<const uint8_t*>(Base()));
    if (g_supported) g_supported = level_ropes::Install();
    for (const auto& s : kSlots) if (g_supported) g_supported = SwapSlot(s.slot, s.original, s.replacement);
    if (g_supported) g_supported = scene_picture::Install() && scene_effects::Install() && scene_hair::Install() && scene_gifts::Install() && script_nodes::Install() && pieces::Install();
    Log("scenes: %s", g_supported ? "known build, scene sharing on" : "unknown build, scene sharing off");
}

void Publish(coop::World& world, const coop::Peers& peers, uint64_t self, const coop::Snapshot& local) {
    if (!g_supported) return;
    g_gate.SetSelf(self);
    if (g_registered || !(local.flags & coop::Playing)) return;
    g_world = &world;
    g_peers = &peers;
    g_tickThread = GetCurrentThreadId();
    scene_props::Install();
    CallEveryUpdate(g_callback);
    g_registered = true;
}

// A friend's coordinates are those of the unit that was loaded first there.
void ToHere(uint64_t from, uint32_t now, float position[3]) {
    float shift[3];
    for (int i = 0; g_peers && i < coop::kMaxPeers; ++i)
        if (g_peers->at(i).peer() == from)
            if (const coop::Snapshot* remote = g_peers->at(i).peerSnapshot(now, coop::kSceneSampleMs); remote && coop::ShiftFrom(*remote, Origins(), shift))
                for (int k = 0; k < 3; ++k) position[k] += shift[k];
}

void Receive(uint64_t from, const EventMessage& told, uint32_t now) {
    EventMessage e = told;
    switch (e.type) {
    case EventType::ask: g_theirPlays.Note(from, {e.ask.unit, e.ask.cine}, e.ask.play); break;
    case EventType::scene:
        ToHere(from, now, e.scene.position);
        if (e.scene.phase == coop::ScenePhase::request && LaraInstance() && story_marks::Passed({e.scene.unit, e.scene.cine})) g_gate.Passed({e.scene.unit, e.scene.cine});
        if (e.scene.phase == coop::ScenePhase::start) {
            level_things::Begins(from, {e.scene.unit, e.scene.cine});
            bystanders::Begins(from, {e.scene.unit, e.scene.cine});
        }
        // It sends no more inputs, and what was pressed last would stay pressed while this game still shows its scenes.
        if (from == g_gate.watching() && e.scene.phase == coop::ScenePhase::ended) {
            EventMessage none{};
            none.type = EventType::input;
            scene_input::Receive(none);
        }
        g_gate.Receive(from, e.scene, now);
        break;
    case EventType::reloaded: g_gate.PeerReloaded(from); break;
    // Of any friend: a scene missed here may be joined later.
    case EventType::pieces: pieces::Receive(from, e.pieces); break;
    case EventType::looks:
        if (g_gate.Hears(from)) scene_looks::Receive(e.looks);
        break;
    case EventType::swaps:
        if (g_gate.Hears(from)) scene_looks::Receive(e.swaps);
        break;
    case EventType::things:
        if (g_gate.Hears(from)) level_things::Receive(e.things);
        break;
    case EventType::places:
        if (g_gate.Hears(from)) level_things::Receive(e.places);
        return;
    case EventType::parts:
        if (g_gate.Hears(from)) level_things::Receive(e.parts);
        break;
    case EventType::pose:
        if (e.pose.id & coop::kGearPose) { attachments::Receive(from, e.pose); break; }
        level_things::Receive(from, e.pose);  // said once, and who comes to the scene later needs it too
        break;
    case EventType::gear:
        if (g_gate.Hears(from)) attachments::Receive(e.gear);
        break;
    case EventType::ropes:
        if (g_gate.Hears(from)) level_ropes::Receive(e.ropes);
        break;
    case EventType::links:
        if (g_gate.Hears(from)) level_links::Receive(e.links);
        break;
    case EventType::figure:
        bystanders::Receive(from, e.figure);  // told as it goes, and who comes to the scene later needs it too
        break;
    case EventType::crowd:
        if (g_gate.Hears(from)) bystanders::Receive(e.crowd);
        break;
    case EventType::skin:
        if (g_gate.Hears(from)) scene_looks::Receive(e.skin);
        break;
    case EventType::picture:
        if (g_gate.Hears(from)) scene_picture::Receive(e.picture);
        break;
    case EventType::props:
        if (g_gate.Hears(from)) scene_props::Receive(e.props);
        break;
    // Of any friend: it can come after this game has stopped following.
    case EventType::gift: scene_gifts::Receive(e.gift); break;
    case EventType::nodes:
        if (g_gate.Hears(from)) scene_effects::Receive(e.nodes);
        break;
    case EventType::struggle:
    case EventType::input:
        if (from == g_gate.watching()) scene_input::Receive(e);
        break;
    default: break;
    }
}

bool Playing() { return g_supported && SceneRuns() && !forced::pending(); }
bool TakesPlayer() { return Playing() && SceneTakesPlayer(SceneHandler()); }
bool Busy() { return g_supported && InMove(LaraInstance()); }

#ifdef TRCOOP_AUTOTEST
coop::Cast Cast(coop::SceneKey key) { return CastOf(forced::Current(key)); }
void Drop() { DropHeld(); }
void Draw(int number) { g_draw = number; }
AskedFor Asked() { return g_asked; }
int Caught() { return g_caught; }
void Ask(uint32_t unit, uint32_t cine, How how) {
    uintptr_t scene = fn::SceneReference(unit, cine);
    uint8_t loadIfNeeded[8] = {how != How::loaded};
    bool result = false;
    g_noScript = how == How::noScript;
    const uintptr_t left = StreamOf(scene);
    Log("scenes: asked for with %d references, stream %u, state %d, handler %08x", Get<uint8_t>(scene + 0xc), Get<uint32_t>(scene + 4),
        left ? StreamState(left) : -1, left ? unsigned(StreamHandler(left)) : 0u);
    OnPlay(&scene, 1, loadIfNeeded, &result);
    g_noScript = false;
    Log("scenes: the asker is told %s", result ? "yes" : "no");
    forced::Release(scene);
}
#endif

Status Current() {
    Status s{};
    if (!g_registered) return s;
    s.watching = g_gate.watching();
    s.follows = g_gate.follows() != 0;
    s.loose = g_gate.loose();
    s.holding = g_gate.holding() && !s.watching;
    s.behind = g_gate.Behind();
    const auto away = [](const coop::SceneFriend& f) { return hypotf(hypotf(f.position[0] - g_seen.position[0], f.position[1] - g_seen.position[1]), f.position[2] - g_seen.position[2]); };
    if (s.holding) {
        memcpy(s.spot, g_gate.spot(), sizeof s.spot);
        size_t n = 0;
        for (const auto& f : g_seen.friends) {
            if (const coop::Wait why = g_gate.WaitsFor(f, g_gate.key(), GetTickCount()); why != coop::Wait::none) s.waits[n++] = {f.id, why, away(f)};
        }
    }
    else if (g_gate.Invited(&s.invitedBy); s.invitedBy) {
        s.invitedFrom = -1;
        for (const auto& f : g_seen.friends) if (f.id == s.invitedBy && f.where == coop::Where::here) s.invitedFrom = away(f);
    }
    return s;
}

}  // namespace scenes

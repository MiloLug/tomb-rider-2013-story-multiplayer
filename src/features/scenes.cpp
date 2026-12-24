#include "features/scenes.h"

#include <math.h>
#include <string.h>

#include "engine/engine.h"
#include "engine/game.h"
#include "platform/log.h"
#include "features/npcs.h"
#include "core/scene.h"

namespace scenes {
namespace {

using namespace engine;
using coop::EventMessage;
using coop::EventType;
using coop::SceneKey;

constexpr uint32_t kInputEveryMs = 33, kInputRefreshMs = 250;
constexpr int kInputSource = 0, kFriendSource = 2;  // UniversalController sources: own device, network
constexpr uint32_t kResultStride = 0xd0, kTrackStride = 0x40;
constexpr uint32_t kLayersMs = 5000;  // a piece that never loads must not keep the scene from starting
constexpr uint32_t kNoSave = 0x400;
constexpr uint32_t kTracked = 1, kRequested = 2;  // InputEntry::down

coop::World* g_world;
const coop::Peers* g_peers;
coop::SceneGate g_gate;
uint32_t g_tickThread;
coop::PlayGap g_gap;
coop::ForcedStart g_forced;
uintptr_t g_forcedScene;
#ifdef TRCOOP_AUTOTEST
uint32_t g_forcedBegun, g_forcedStopped, g_forcedMissing;
#endif
int g_forcedObjects[16];
size_t g_forcedObjectCount;
coop::LayerLoan g_loan;
uint32_t g_loanAt;                          // of its start, later of its return
float g_loanStood[3];                       // where Lara stood on her own ground
struct FriendLayers { uint32_t unit; coop::LayerSet layers; } g_friendLayers;
uint32_t g_markedAt;
bool g_loanInDoubt;  // play stopped: the level may have been loaded again
#ifdef TRCOOP_AUTOTEST
bool g_noScript;  // the call comes from the self-test: nobody has loaded the actors
#else
constexpr bool g_noScript = false;
#endif
bool g_droppedDead;
bool g_supported, g_registered;

struct HeldCall { SceneKey key; uintptr_t scene; bool loadIfNeeded, haveHeading; float heading[2]; bool noScript; } g_calls[coop::kHeldMax];
size_t g_callCount;

float g_heading[2], g_lastPosition[3];  // the way Lara last walked
bool g_haveHeading;
coop::SceneWall g_wall;
bool g_pressed[coop::kActionCount];  // requested on the device since the last message

// The acting player's inputs on the watching machine.
struct Remote { bool down, requested, pulseDown, pulseRequested, applied; float analog; Vector direction; } g_remote[coop::kActionCount];
uintptr_t g_controller;  // the controller taken over; 0 when the player has control
coop::StruggleEvent g_struggle;
bool g_haveStruggle;
coop::InputEvent g_sent;
uint32_t g_sentAt;

int At(const char* bytes) { int v; memcpy(&v, bytes, sizeof v); return v; }
bool IsPlaying() { return Function<bool (__cdecl*)()>(0x1137d0)(); }

bool Hosted(uintptr_t lara) {
    alignas(8) char value[8]{};
    void* goal = Function<void* (__cdecl*)(char*, const char*)>(0xda440)(value, "HostedState");
    void* animation = Function<void* (__thiscall*)(void*)>(0x2f44a0)(reinterpret_cast<void*>(lara));
    if (!goal || !animation) return false;
    return Function<int (__thiscall*)(void*, int)>(0xd7620)(animation, 0) == At(static_cast<const char*>(goal));
}

coop::SceneInput Input(uint32_t now) {
    coop::SceneInput in{};
    coop::Snapshot local;
    in.now = now;
    in.running = IsPlaying() && !g_forced.pending();
    in.playing = game::ReadSnapshot(reinterpret_cast<uint8_t*>(Base()), &local) && (local.flags & coop::Playing);
    in.dead = in.playing && (local.flags & coop::Dead);
    const uintptr_t lara = LaraInstance();
    in.busy = in.playing && !in.dead && lara && (npcs::InStruggle(lara) || Hosted(lara));
    memcpy(in.position, local.position, sizeof in.position);
    for (int i = 0; g_peers && i < coop::kMaxPeers; ++i) {
        const auto& link = g_peers->at(i);
        if (link.state() != coop::State::connected) continue;
        in.friends[i].id = link.peer();
        const auto* remote = link.peerSnapshot(now, coop::kSceneSampleMs);
        in.friends[i].present = in.playing && remote && coop::SameArea(local, *remote) && !(remote->flags & coop::Dead);
        if (remote) memcpy(in.friends[i].position, remote->position, sizeof remote->position);
    }
    return in;
}

void Finish(uintptr_t scene) { Function<void (__thiscall*)(void*)>(0x196280)(reinterpret_cast<void*>(scene)); }
// 0 while another scene, or none, is the game's current one.
uintptr_t HandlerOf(uintptr_t scene) {
    const uintptr_t stream = Function<uintptr_t (__cdecl*)(uint32_t)>(0x2f0b20)(Get<uint32_t>(scene + 4));
    const uint32_t handler = stream ? Get<uint32_t>(stream + 0x3cf0) : 0;
    return handler && handler == Get<uint32_t>(Base() + 0x1ddbf7c) ? handler : 0;
}
template<class Visit> void EachMissingActor(uintptr_t handler, Visit visit) {
    for (int i = 0; i < Get<int>(handler + 0x64) && i < 32; ++i) {
        const int id = Get<int>(Get<uint32_t>(handler + 0x68) + uint32_t(i) * 0xc0);
        if (id >= 0 && !Function<void* (__cdecl*)(int)>(0x2f3240)(id)) visit(id, i);
    }
}
void KeepFromSave(void* instance) {
    void* component = Function<void* (__thiscall*)(void*)>(0x2f50c0)(instance);
    if (component) *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(component) + 0x38) |= kNoSave;
}
uintptr_t UnitOf(uint32_t id) { return Function<uintptr_t (__cdecl*)(uint32_t)>(0x316ad0)(id); }
enum Layers : uint32_t { kShown = 0xd0, kReady = 0xd4, kLoaded = 0xd8 };
bool ReadLayers(uint32_t id, Layers which, coop::LayerSet& out) {
    const uintptr_t unit = UnitOf(id);
    return unit && Read(Get<uint32_t>(unit + which), out);
}
void OrderLayers(bool off) {
    void* manager = Function<void* (__cdecl*)()>(0x322e90)();
    if (!manager) return;
    g_loan.Orders([&](int layer, coop::LayerLoan::Do what) {
        const uint32_t call = what == coop::LayerLoan::Do::on ? 0x322790 : what == coop::LayerLoan::Do::hide ? 0x323060 : 0x322ba0;
        Function<void (__thiscall*)(void*, int, int)>(call)(manager, int(g_loan.unit()), layer);
        Log("scenes: level piece %d %s", layer, what == coop::LayerLoan::Do::on ? "on" : "off");
    }, off);
}
// Whether all pieces are there, or also gone; true as well when it takes too long.
bool LayersDone(uint32_t now, bool (coop::LayerLoan::*done)(const coop::LayerSet&, const coop::LayerSet&) const) {
    if (!g_loan.active() || now - g_loanAt > kLayersMs) return true;
    coop::LayerSet shown{}, ready{};
    return !ReadLayers(g_loan.unit(), kShown, shown) || !ReadLayers(g_loan.unit(), kReady, ready) || (g_loan.*done)(shown, ready);
}
// The copy of the last save the game keeps in memory: a list of blocks.
uint8_t* KeptSave(size_t& size) {
    const uintptr_t save = Get<uint32_t>(Base() + 0x1cdec40);
    size = save ? Get<uint32_t>(save + 0x2148) : 0;
    if (size > 1294000) size = 0;
    return reinterpret_cast<uint8_t*>(save + 0x214c);
}
void BorrowLayers(uint32_t id, uint32_t now) {
    if (!g_friendLayers.layers.bits[0] || g_friendLayers.unit != id) return;
    // Until the own pieces are back, what is shown is not what the player owns.
    if (g_loan.active()) return;
    coop::LayerSet own{}, loaded{};
    const uintptr_t unit = UnitOf(id);
    if (!unit || !ReadLayers(id, kShown, own) || !ReadLayers(id, kLoaded, loaded)) return;
    g_loan.Begin(id, Get<int>(Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x2c) + 0xdb4), own, loaded, g_friendLayers.layers);
    g_loanAt = now;
    memcpy(g_loanStood, Input(now).position, sizeof g_loanStood);
    size_t size;
    const uint8_t* save = KeptSave(size);
    g_loan.Remember(save, size);
    OrderLayers(false);
}
// What stands in the friend's pieces belongs to another point of the story: its state must not reach the save.
void MarkBorrowed(uint32_t now) {
    g_markedAt = now;
    const uintptr_t unit = UnitOf(g_loan.unit()), placed = unit ? Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x30) : 0;
    const uint32_t count = placed ? Get<uint32_t>(placed + 0x14) : 0, list = placed ? Get<uint32_t>(placed + 0x18) : 0;
    for (uint32_t i = 0; i < count && i < 20000; ++i) {
        const uintptr_t intro = Get<uint32_t>(list + i * 4);
        const int layer = Get<int>(intro + 0xb8);
        if (layer < 0 || layer >= coop::kLayerMax || !g_loan.Added(layer)) continue;
        if (void* born = Function<void* (__cdecl*)(int)>(0x2f3240)(Get<int>(intro + 0x58))) KeepFromSave(born);
    }
}
void ReturnLayers(uint32_t now) {
    if (!g_loan.active() || g_loan.returning()) return;
    MarkBorrowed(now);
    g_loan.Return();
    g_loanAt = now;
    OrderLayers(false);
}
// Play goes on after a stop. After a reload the pieces come from the save, where they are the own ones.
void CheckLoan(uint32_t now) {
    if (!g_loanInDoubt) return;
    g_loanInDoubt = false;
    if (!g_loan.active()) return;
    coop::LayerSet shown{};
    if (ReadLayers(g_loan.unit(), kShown, shown) && g_loan.InPlace(shown)) { ReturnLayers(now); return; }
    Log("scenes: the level was loaded again, its pieces come from the save");
    g_loan.Drop();
}
// The game may save at any time, a checkpoint within one frame. The copy it keeps gets the own pieces and is written again.
void CorrectSave() {
    const uintptr_t manager = Get<uint32_t>(Base() + 0x1ddbc2c);
    size_t size;
    uint8_t* save = KeptSave(size);
    if (!manager || !g_loan.Correct(save, size)) return;
    Log("scenes: saved during the scene, own level pieces put into the save");
    Function<void (__thiscall*)(uintptr_t, bool)>(0x33fd30)(manager, true);
}
// Her ground may be one of the pieces that are off before the scene has begun and right after it.
void KeepStanding(const coop::SceneInput& in) {
    const uintptr_t lara = LaraInstance();
    if (!lara || in.dead || !coop::NearHome(g_loanStood, in.position)) return;
    Vector to{g_loanStood[0], g_loanStood[1], g_loanStood[2], 0};
    Function<void (__thiscall*)(void*, Vector*)>(0x2f96c0)(reinterpret_cast<void*>(lara), &to);
}
bool DirectsLara(uintptr_t handler) { return Function<bool (__thiscall*)(uintptr_t)>(0x115be0)(handler); }
// In a scene without her Lara stays where she is, and so does the ground around her.
void BorrowForScene(uintptr_t handler, uint32_t now) {
    if (!handler || !Get<uint8_t>(handler + 0xf8) || !g_gate.watching()) return;
    const uint32_t unit = Get<uint32_t>(g_forcedScene + 8);
    const bool wanted = DirectsLara(handler);
    if (g_loan.active() && (!wanted || g_loan.unit() != unit)) ReturnLayers(now);  // left over from the scene before
    else if (wanted) BorrowLayers(unit, now);
}
void UpdateLoan(const coop::SceneInput& in) {
    // The first update without play may follow a save of a level change. Later the kept save may be another one, just loaded.
    static bool played;
    if (g_loan.active() && !g_loanInDoubt && (in.playing || played)) CorrectSave();
    played = in.playing;
    if (!in.playing) return;
    if (g_forced.pending()) BorrowForScene(HandlerOf(g_forcedScene), in.now);
    if (!g_loan.active()) return;
    if (g_loan.returning() || !g_forced.active() || g_forced.pending()) KeepStanding(in);
    if (!g_loan.returning()) {
        if (!g_forced.active()) { ReturnLayers(in.now); return; }
        const bool changed = g_friendLayers.unit == g_loan.unit() && g_gate.watching() && g_loan.Follow(g_friendLayers.layers);
        if (changed) g_loanAt = in.now;
        // While the pieces load, a save could come between the birth of an object and the next mark.
        if (changed || in.now - g_markedAt > 250 || !LayersDone(in.now, &coop::LayerLoan::Arrived)) MarkBorrowed(in.now);
        OrderLayers(!g_forced.pending());
        return;
    }
    OrderLayers(LayersDone(in.now, &coop::LayerLoan::Arrived));
    if (!LayersDone(in.now, &coop::LayerLoan::Settled)) return;
    Log(in.now - g_loanAt > kLayersMs ? "scenes: own level pieces are still loading, no longer waiting" : "scenes: own level pieces are back");
    g_loan.Drop();
}
// The first frame creates the actors itself, but only from objects that are loaded.
void LoadActors(uintptr_t handler) {
    EachMissingActor(handler, [&](int id, int) {
        const uintptr_t intro = Function<uintptr_t (__cdecl*)(int, int)>(0x2f3450)(Get<int>(handler + 0x20), id);
        if (!intro || g_forcedObjectCount == sizeof g_forcedObjects / sizeof *g_forcedObjects) { Log("scenes: actor %d cannot be loaded", id); return; }
        const int object = Get<uint16_t>(intro + 0x50);
        Function<bool (__cdecl*)(int)>(0x1cfae0)(object);
        g_forcedObjects[g_forcedObjectCount++] = object;
        Log("scenes: loading object %d for actor %d", object, id);
    });
}
// The scene itself leaves out an actor the save holds a later state of: a body Lara hides behind would be missing.
// Such an actor is created for this scene only and never reaches the save.
void AddSavedActors(uintptr_t handler) {
    void* save = Get<void*>(Base() + 0x1cdd540);
    EachMissingActor(handler, [&](int id, int index) {
        if (!save || !Function<void* (__thiscall*)(void*, int)>(0x2962b0)(save, id)) return;
        const int unit = Get<int>(handler + 0x20);
        const uintptr_t intro = Function<uintptr_t (__cdecl*)(int, int)>(0x2f3450)(unit, id);
        void* born = intro ? Function<void* (__cdecl*)(uintptr_t, int, int, void*)>(0x2f7880)(intro, unit, 1, nullptr) : nullptr;
        Log("scenes: actor %d of the save %s", id, born ? "added for the scene" : "could not be added");
        if (!born) return;
        KeepFromSave(born);
        Function<void (__thiscall*)(void*, int, int)>(0x2f97d0)(born, -0x52daacf7, 1);  // as the scene tells its own actors
        *reinterpret_cast<bool*>(uintptr_t(Get<uint32_t>(handler + 0x68)) + uint32_t(index) * 0xc0 + 0x38) = true;  // removed with the scene
    });
}
// The game asks this right before the first frame takes its actors.
bool __fastcall OnReadyToPlay(void* self, void*) {
    const bool ready = Function<bool (__thiscall*)(void*)>(0x117550)(self);
    const uintptr_t handler = reinterpret_cast<uintptr_t>(self);
    if (!ready || !g_forced.pending() || GetCurrentThreadId() != g_tickThread || HandlerOf(g_forcedScene) != handler) return ready;
    const uint32_t now = GetTickCount();
    BorrowForScene(handler, now);
    if (g_loan.returning() || !LayersDone(now, &coop::LayerLoan::Arrived)) return false;
    if (g_loan.active()) OrderLayers(true);
    AddSavedActors(handler);
    return true;
}
void EndForced(bool stop) {
    if (stop) {
        Log("scenes: the forced start is given up");
#ifdef TRCOOP_AUTOTEST
        ++g_forcedStopped;
#endif
        Function<void (__cdecl*)(uint32_t)>(0x2f0d50)(Get<uint32_t>(g_forcedScene + 4));
    }
    Finish(g_forcedScene);
    for (size_t i = 0; i < g_forcedObjectCount; ++i) Function<void (__cdecl*)(int)>(0x1d55e0)(g_forcedObjects[i]);
    g_forcedScene = 0;
    g_forcedObjectCount = 0;
    g_forced.Drop();
}
void UpdateForced(const coop::SceneInput& in) {
    if (!g_forced.active()) return;
    const uintptr_t handler = in.playing ? HandlerOf(g_forcedScene) : 0;
    coop::ForcedInput f{};
    f.now = in.now;
    f.playing = in.playing;
    f.dead = in.dead;
    f.wanted = g_gate.watching() || g_gate.acting();
    f.listed = handler && Get<uint8_t>(handler + 0xf8);
    f.running = handler && Get<uint8_t>(handler + 0x10d) && Get<int>(handler + 0x2c) != -1;
    f.begun = f.running && !Get<uint8_t>(handler + 0x38);
    switch (g_forced.Update(f)) {
    case coop::ForcedStart::Do::nothing: break;
    case coop::ForcedStart::Do::load: LoadActors(handler); break;
    case coop::ForcedStart::Do::checkActors:
        Log("scenes: the forced scene has begun");
        EachMissingActor(handler, [](int id, int) {
            Log("scenes: actor %d is missing from the scene", id);
#ifdef TRCOOP_AUTOTEST
            ++g_forcedMissing;
#endif
        });
#ifdef TRCOOP_AUTOTEST
        ++g_forcedBegun;
#endif
        break;
    case coop::ForcedStart::Do::finish: EndForced(false); break;
    case coop::ForcedStart::Do::stop: EndForced(true); break;
    }
}

void DropHeld() {
    for (size_t i = 0; i < g_callCount; ++i) Finish(g_calls[i].scene);
    g_callCount = 0;
    g_gate.Reset();
    g_haveHeading = false;
}

using PlayFn = void (__cdecl*)(void*, int, uint8_t*, void*);
void __cdecl OnPlay(void* self, int argc, uint8_t* args, void* result) {
    const uintptr_t scene = Get<uint32_t>(reinterpret_cast<uintptr_t>(self));
    if (scene && g_registered && GetCurrentThreadId() == g_tickThread) {
        const SceneKey key{Get<uint32_t>(scene + 8), Get<uint32_t>(scene)};
        const bool loading = Get<uint8_t>(Base() + 0x1ddbc51) != 0, loadIfNeeded = args[0] != 0;
        if (g_forced.ScriptAsks(key)) EndForced(true);
        const coop::SceneInput in = Input(GetTickCount());
        // Before looking for a held call: after a load the script asks again, and the old call is void.
        if (g_gap.Left(in.playing, in.now)) { DropHeld(); g_loanInDoubt = true; }
        for (size_t i = 0; i < g_callCount; ++i) if (g_calls[i].key == key) { *static_cast<bool*>(result) = true; return; }
        // Such a call fails at once when the scene is not loaded, and the script has to be told.
        const bool canFail = !loadIfNeeded && !Function<void* (__cdecl*)(uint32_t)>(0x2f0b20)(Get<uint32_t>(scene + 4));
        const bool held = !canFail && g_callCount < coop::kHeldMax && g_gate.Ask(key, loading, in);
        Log("scenes: scene %u:%u asked for, %s", key.unit, key.cine, held ? "held" : "started");
        if (held) {
            ++*reinterpret_cast<uint8_t*>(scene + 0xc);  // the script may drop its reference while the call waits
            g_calls[g_callCount++] = {key, scene, loadIfNeeded, g_haveHeading, {g_heading[0], g_heading[1]}, g_noScript};
            *static_cast<bool*>(result) = true;
            return;
        }
    }
    Function<PlayFn>(0x6f2c30)(self, argc, args, result);
}

bool __fastcall OnInitType(void* self, void*, void* type) {
    const bool ok = Function<bool (__thiscall*)(void*, void*)>(0x6df160)(self, type);
    Function<void (__thiscall*)(void*, int, void*)>(0x2c4720)(self, 1, reinterpret_cast<void*>(&OnPlay));
    return ok;
}

void Start(uintptr_t scene, bool loadIfNeeded) {
    if (!Function<bool (__thiscall*)(void*, bool)>(0x195a90)(reinterpret_cast<void*>(scene), loadIfNeeded))
        Log("scenes: the game refused to start scene %u:%u", Get<uint32_t>(scene + 8), Get<uint32_t>(scene));
    Finish(scene);
}

// Takes over the reference to the scene and keeps it to the end: the game stops a scene nobody refers to.
void Force(SceneKey key, uintptr_t scene, uint32_t now) {
    if (g_forced.active()) EndForced(g_forced.pending());
    Log("scenes: scene %u:%u started without its own script", key.unit, key.cine);
    Function<bool (__thiscall*)(void*, bool)>(0x195a90)(reinterpret_cast<void*>(scene), true);
    g_forcedScene = scene;
    g_forced.Begin(key, now);
}

void SetAction(uintptr_t controller, int action, bool down, float analog, Vector direction) {
    void* c = reinterpret_cast<void*>(controller);
    // SetActionAnalog also writes the state, so the state goes last.
    Function<void (__thiscall*)(void*, int, int, float)>(0x342700)(c, kFriendSource, action, analog);
    Function<void (__thiscall*)(void*, int, int, Vector*, bool)>(0x342950)(c, kFriendSource, action, &direction, false);
    Function<void (__thiscall*)(void*, int, int, bool)>(0x342650)(c, kFriendSource, action, down);
}
void Switch(uintptr_t controller, bool friendActs) {
    auto enable = Function<void (__thiscall*)(void*, int)>(0x32aa10), disable = Function<void (__thiscall*)(void*, int)>(0x32a0a0);
    void* c = reinterpret_cast<void*>(controller);
    if (friendActs) { enable(c, kFriendSource); disable(c, kInputSource); }
    else { disable(c, kFriendSource); enable(c, kInputSource); }
}

void Follow(uintptr_t controller) {
    if (g_controller != controller) {
        memset(g_remote, 0, sizeof g_remote);
        g_haveStruggle = false;
        g_controller = controller;
        Switch(controller, true);
        Log("scenes: watching, own controls off");
    }
    for (uint32_t action = 0; action < coop::kActionCount; ++action) {
        Remote& r = g_remote[action];
        const bool down = r.down || r.pulseDown;
        r.pulseDown = false;
        const bool active = down || r.analog != 0 || r.direction.x != 0 || r.direction.y != 0 || r.direction.z != 0;
        if (active || r.applied) SetAction(controller, int(action), down, r.analog, r.direction);
        r.applied = active;
    }
}

void GiveBack() {
    if (!g_controller) return;
    const uintptr_t player = LaraPlayer();
    if (player && Get<uint32_t>(player + 0x2338) == g_controller) {
        for (uint32_t action = 0; action < coop::kActionCount; ++action)
            if (g_remote[action].applied) SetAction(g_controller, int(action), false, 0, {});
        Switch(g_controller, false);
    }
    g_controller = 0;
    memset(g_remote, 0, sizeof g_remote);
    Log("scenes: own controls back");
}

// Script prompts read the device's results directly, past the controller object.
uintptr_t Results() {
    const uintptr_t input = Get<uint32_t>(Base() + 0x107fa14);
    return Get<uint32_t>(Get<uint32_t>(input + 0x94));
}
using NodeFn = void (__thiscall*)(void*, int, void*);
void Prompt(uint32_t original, void* node, int message, void* data) {
    const uintptr_t results = g_controller ? Results() : 0;
    if (!results) { Function<NodeFn>(original)(node, message, data); return; }
    static bool own[coop::kActionCount];
    for (uint32_t action = 0; action < coop::kActionCount; ++action) {
        bool& requested = *reinterpret_cast<bool*>(results + action * kResultStride + 0x1c);
        own[action] = requested;
        requested = g_remote[action].requested || g_remote[action].pulseRequested;
    }
    Function<NodeFn>(original)(node, message, data);
    for (uint32_t action = 0; action < coop::kActionCount; ++action)
        *reinterpret_cast<bool*>(results + action * kResultStride + 0x1c) = own[action];
}
void __fastcall OnMiscInput(void* node, void*, int message, void* data) { Prompt(0x4ba410, node, message, data); }
void __fastcall OnAlternateAction(void* node, void*, int message, void* data) { Prompt(0x4b8870, node, message, data); }
void __fastcall OnTimedAction(void* node, void*, int message, void* data) {
    // This node also looks for wrong buttons on the own device; those must not fail the watcher's copy.
    auto* checks = g_controller ? reinterpret_cast<uint8_t*>(uintptr_t(Get<uint32_t>(reinterpret_cast<uintptr_t>(node) + 0x2c))) : nullptr;
    uint8_t saved[6];
    if (checks) { memcpy(saved, checks + 0x11, sizeof saved); memset(checks + 0x11, 0, sizeof saved); }
    Prompt(0x4b5530, node, message, data);
    if (checks) memcpy(checks + 0x11, saved, sizeof saved);
}

void SendInputs(uint32_t now, uintptr_t controller, uintptr_t lara) {
    const uintptr_t results = Results();
    if (!results) return;
    // A press lasts one frame there, less than the time between two messages.
    for (uint32_t action = 0; action < coop::kActionCount; ++action)
        g_pressed[action] |= *reinterpret_cast<const bool*>(results + action * kResultStride + 0x1c);
    if (now - g_sentAt < kInputEveryMs) return;
    static uint8_t tracks[coop::kActionCount * kTrackStride];
    if (!Read(controller + 0x30, tracks)) return;
    EventMessage m{};
    m.type = EventType::input;
    for (uint32_t action = 0; action < coop::kActionCount && m.input.count < coop::kInputMax; ++action) {
        const uint8_t* t = tracks + action * kTrackStride;
        coop::InputEntry e{};
        e.action = uint16_t(action);
        if (t[0x34] & 4) e.down |= kTracked;
        if (g_pressed[action]) e.down |= kRequested;
        memcpy(&e.analog, t + 0x20, sizeof e.analog);
        memcpy(e.direction, t, sizeof e.direction);
        if (e.down || e.analog != 0 || e.direction[0] != 0 || e.direction[1] != 0 || e.direction[2] != 0)
            m.input.entries[m.input.count++] = e;
    }
    memset(g_pressed, 0, sizeof g_pressed);
    if (now - g_sentAt < kInputRefreshMs && !memcmp(&m.input, &g_sent, sizeof g_sent)) return;
    g_sentAt = now;
    g_sent = m.input;
    g_world->SendToAll(*g_peers, m);
    if (!npcs::InStruggle(lara)) return;
    const uintptr_t session = Function<uintptr_t (__cdecl*)(uintptr_t)>(0x535350)(lara);
    m = {};
    m.type = EventType::struggle;
    if (Read(session + 0xc, m.struggle.meter) && Read(session + 0x10, m.struggle.state)) g_world->SendToAll(*g_peers, m);
}

// Button mashing depends on the frame rate, so the meter itself is copied while both fight.
void FollowStruggle(uintptr_t lara) {
    constexpr uint32_t kFighting = 3;
    if (!g_haveStruggle || g_struggle.state != kFighting || !npcs::InStruggle(lara)) return;
    const uintptr_t session = Function<uintptr_t (__cdecl*)(uintptr_t)>(0x535350)(lara);
    if (session && Get<uint32_t>(session + 0x10) == kFighting) *reinterpret_cast<float*>(session + 0xc) = g_struggle.meter;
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
    Function<void (__thiscall*)(void*, Vector*)>(0x2f96c0)(reinterpret_cast<void*>(lara), &to);
    memcpy(g_lastPosition, &to, sizeof g_lastPosition);  // being put back is no walking direction
}

void Carry(const coop::SceneOrders& o, uint32_t now) {
    for (size_t i = 0; i < o.releaseCount; ++i)
        for (size_t c = 0; c < g_callCount; ++c) {
            if (!(g_calls[c].key == o.release[i])) continue;
            const HeldCall call = g_calls[c];
            for (size_t k = c; k + 1 < g_callCount; ++k) g_calls[k] = g_calls[k + 1];
            --g_callCount;
            Log("scenes: scene %u:%u released", call.key.unit, call.key.cine);
            if (call.noScript) { Force(call.key, call.scene, now); break; }
            if (g_forced.ScriptAsks(call.key)) EndForced(true);
            Start(call.scene, call.loadIfNeeded);
            break;
        }
    if (o.direct) {
        void* scene = Function<void* (__cdecl*)(uint32_t, uint32_t)>(0x190180)(o.scene.unit, o.scene.cine);
        if (scene) Force(o.scene, reinterpret_cast<uintptr_t>(scene), now);
    }
    for (size_t i = 0; i < o.sendCount; ++i) {
        EventMessage m = o.send[i];
        if (m.type == EventType::scene && m.scene.phase == coop::ScenePhase::playing && !ReadLayers(m.scene.unit, kShown, m.scene.layers)) m.scene.layers = {};
        g_world->SendToAll(*g_peers, m);
    }
}

struct Callback { void* const* table; };
void __fastcall Update(Callback*, void*) {
    if (GetCurrentThreadId() != g_tickThread) return;
    const uint32_t now = GetTickCount();
    const coop::SceneInput in = Input(now);
    if (g_gap.Left(in.playing, now)) { DropHeld(); g_loanInDoubt = true; }
    if (in.playing) CheckLoan(now);
    if (!g_gate.watching()) g_friendLayers = {};
    static coop::SceneOrders orders;
    g_gate.Update(in, orders);
    Carry(orders, now);
    UpdateForced(in);
    UpdateLoan(in);
    if (in.dead && !g_droppedDead) DropHeld();
    g_droppedDead = in.dead;

    const uintptr_t player = LaraPlayer(), lara = LaraInstance();
    if (!in.playing || !player || !lara) return;
    if (orders.die) {
        Log("scenes: the acting player died");
        npcs::Hurt(lara, 1000000);
    }
    if (orders.move) {
        Vector to{orders.to[0], orders.to[1], orders.to[2] - 50.f, 0};  // the engine's teleport adds 50 to the height
        Function<void (__cdecl*)(void*, Vector*)>(0x58e9c0)(reinterpret_cast<void*>(player), &to);
    }
    const uintptr_t controller = Get<uint32_t>(player + 0x2338);
    if (g_gate.watching() && controller) { Follow(controller); FollowStruggle(lara); }
    else GiveBack();
    for (auto& r : g_remote) r.pulseRequested = false;
    if (g_gate.acting() && g_peers->connected() && controller) SendInputs(now, controller, lara);
    else memset(g_pressed, 0, sizeof g_pressed);
    // Watching, she goes where the acting player goes; in.position is from before a move.
    if (g_gate.watching() || orders.move || in.running) g_wall.Reset();
    else if (!in.dead) HoldBack(lara, in.position);
}
void* const g_table[] = {reinterpret_cast<void*>(&Update)};
Callback g_callback{g_table};

struct Slot { uint32_t slot, original; void* replacement; };
const Slot kSlots[] = {
    {0x9a1c98, 0x6df160, reinterpret_cast<void*>(&OnInitType)},
    {0x989094, 0x4ba410, reinterpret_cast<void*>(&OnMiscInput)},
    {0x988344, 0x4b5530, reinterpret_cast<void*>(&OnTimedAction)},
    {0x9646a8, 0x117550, reinterpret_cast<void*>(&OnReadyToPlay)},
    {0x988fd8, 0x4b8870, reinterpret_cast<void*>(&OnAlternateAction)},
};

}  // namespace

bool Matches(const uint8_t* base) {
    struct Signature { uint32_t rva; const char* bytes; size_t length; };
    const Signature signatures[] = {
        {0x6df160, "\x55\x8b\xec\x56\xff\x75\x08\x8b\xf1", 9},
        {0x6f2c30, "\x55\x8b\xec\x8b\x45\x10\x8b\x4d\x08", 9},
        {0x2c4720, "\x55\x8b\xec\x8b\x41\x1c\x8b\x48\x08", 9},
        {0x195a90, "\x55\x8b\xec\x56\x8b\xf1\x8b\x46\x04", 9},
        {0x2f0b20, "\x55\x8b\xec\x8b\x55\x08\x33\xc9\xb8", 9},
        {0x190180, "\x55\x8b\xec\x83\xec\x0c\x53\x8b\x5d\x08", 10},
        {0x2f0d50, "\xe9\x0b\x00\x00\x00\xcc\xcc\xcc\xcc", 9},
        {0x2f3450, "\x55\x8b\xec\xff\x75\x08\xe8\xe5\x35", 9},
        {0x2962b0, "\x55\x8b\xec\x56\x57\x8d\xb9\x4c\x21", 9},
        {0x1d55e0, "\x55\x8b\xec\x8b\x4d\x08\x33\xd2\x8b", 9},
        {0x316ad0, "\x55\x8b\xec\x56\x8b\x75\x08\xb8", 8},
        {0x322e90, "\xa1\x30", 2},
        {0x322790, "\x55\x8b\xec\x56\x8b\x75\x08\x57\x56\x8b\xf9\xe8\x30\x43", 14},
        {0x322ba0, "\x55\x8b\xec\x56\x8b\x75\x08\x57\x56\x8b\xf9\xe8\x20\x3f", 14},
        {0x323060, "\x55\x8b\xec\x56\x8b\x75\x08\x57\x56\x8b\xf9\xe8\x60\x3a", 14},
        {0x33fd30, "\x55\x8b\xec\x83\xec\x0c\x80\x3d", 8},
        {0x115be0, "\xe9\x0b\x00\x00\x00\xcc\xcc\xcc\xcc", 9},
        {0x117550, "\x55\x8b\xec\x51\x56\x8b\xf1\x80\xbe", 9},
        {0x2f7880, "\x55\x8b\xec\xff\x75\x14\xff\x75\x10", 9},
        {0x2f97d0, "\x55\x8b\xec\x56\x8b\xf1\x0f\xb7", 8},
        {0x2f50c0, "\x8b\x51\x50\x8b\x49\x54\x8b\xc1\x83\xc8\x00\x74\x21", 13},
        {0x196280, "\x55\x8b\xec\x83\xec\x08\x56\x8b\xf1\x80\x46\x0c\xff", 13},
        {0x342650, "\x55\x8b\xec\x51\x8b\x45\x08", 7},
        {0x342700, "\x53\x8b\xdc\x83\xec\x08", 6},
        {0x342950, "\x53\x8b\xdc\x83\xec\x08", 6},
        {0x32a0a0, "\x55\x8b\xec\x8b\x45\x08\x80\x7c\x08\x18\x00\x74", 12},
        {0x32aa10, "\x55\x8b\xec\x8b\x45\x08\x80\x7c\x08\x18\x00\x75", 12},
        {0x535350, "\x55\x8b\xec\x56\x8b\x75\x08\x85\xf6", 9},
        {0x58e9c0, "\x55\x8b\xec\x56\x8b\x75\x08\x8b\xce", 9},
        {0xda440, "\x55\x8b\xec\xff\x75\x0c\x8b\x4d\x08\x68", 10},
        {0x2f44a0, "\x8b\x51\x54\x8b\xc2\x83\xc8\x00\x56\x8b\x71\x50", 12},
        {0xd7620, "\x55\x8b\xec\xff\x75\x08\x8b\xd1\xe8", 9},
        {0x4ba410, "\x53\x8b\xdc\x83\xec\x08", 6},
        {0x4b5530, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\xf1", 9},
        {0x4b8870, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\xf1", 9},
    };
    if (!npcs::Matches(base)) return false;
    for (const auto& s : signatures) if (memcmp(base + s.rva, s.bytes, s.length)) return false;
    for (const auto& s : kSlots)
        if (*reinterpret_cast<const uintptr_t*>(base + s.slot) != reinterpret_cast<uintptr_t>(base + s.original)) return false;
    return true;
}

void Install() {
    g_supported = Matches(reinterpret_cast<const uint8_t*>(Base()));
    for (const auto& s : kSlots) if (g_supported) g_supported = SwapSlot(s.slot, s.original, s.replacement);
    Log("scenes: %s", g_supported ? "known build, scene sharing on" : "unknown build, scene sharing off");
}

void Publish(coop::World& world, const coop::Peers& peers, uint64_t self, const coop::Snapshot& local) {
    if (!g_supported) return;
    g_gate.SetSelf(self);
    if (g_registered || !(local.flags & coop::Playing)) return;
    g_world = &world;
    g_peers = &peers;
    g_tickThread = GetCurrentThreadId();
    Function<void (__thiscall*)(Callback*)>(0x13ff90)(&g_callback);
    g_registered = true;
}

void Receive(uint64_t from, const EventMessage& e, uint32_t now) {
    switch (e.type) {
    case EventType::scene:
        g_gate.Receive(from, e.scene, now);
        if (from == g_gate.watching() && e.scene.phase == coop::ScenePhase::playing && e.scene.layers.bits[0]) g_friendLayers = {e.scene.unit, e.scene.layers};
        break;
    case EventType::reloaded: g_gate.PeerReloaded(from); break;
    case EventType::struggle:
        if (from == g_gate.watching()) { g_struggle = e.struggle; g_haveStruggle = true; }
        break;
    case EventType::input: {
        if (from != g_gate.watching()) break;
        for (auto& r : g_remote) { r.down = r.requested = false; r.analog = 0; r.direction = {}; }
        for (size_t i = 0; i < e.input.count; ++i) {
            const auto& in = e.input.entries[i];
            Remote& r = g_remote[in.action];
            // A press and its release can arrive within one frame: the pulse keeps the press for that frame.
            r.down = r.pulseDown = (in.down & kTracked) != 0;
            r.requested = r.pulseRequested = (in.down & kRequested) != 0;
            r.analog = in.analog;
            r.direction = {in.direction[0], in.direction[1], in.direction[2], 0};
        }
        break;
    }
    default: break;
    }
}

bool Playing() { return g_supported && IsPlaying() && !g_forced.pending(); }

#ifdef TRCOOP_AUTOTEST
ForcedCounts Forced() { return {g_forcedBegun, g_forcedStopped, g_forcedMissing}; }
bool ShownLayers(uint32_t unit, coop::LayerSet& out) { return ReadLayers(unit, kShown, out); }
void Drop() { DropHeld(); }
void Ask(uint32_t unit, uint32_t cine) {
    void* scene = Function<void* (__cdecl*)(uint32_t, uint32_t)>(0x190180)(unit, cine);
    uint8_t loadIfNeeded[8] = {1};
    bool result = false;
    g_noScript = true;
    OnPlay(&scene, 1, loadIfNeeded, &result);
    g_noScript = false;
    Finish(reinterpret_cast<uintptr_t>(scene));
}
#endif

Status Current() {
    Status s{};
    if (!g_registered) return s;
    s.watching = g_gate.watching();
    s.holding = g_gate.holding() && !s.watching;
    if (s.holding) memcpy(s.spot, g_gate.spot(), sizeof s.spot);
    else g_gate.Invited(&s.invitedBy, s.spot);
    return s;
}

}  // namespace scenes

#include "features/forced_scene.h"

#include "engine/engine.h"
#include "features/lara_clothes.h"
#include "features/level_pieces.h"
#include "features/scene_effects.h"
#include "features/scene_looks.h"
#include "features/scene_models.h"
#include "features/scene_picture.h"
#include "features/scene_props.h"
#include "platform/log.h"

namespace forced {
namespace {

using namespace engine;

uint32_t g_starts;  // so many scenes were started
coop::ForcedStart g_forced;
coop::SceneKey g_key;
uintptr_t g_forcedScene;
uint32_t g_thread;  // the one that updates the game
bool g_watching, g_friends;
bool g_shown, g_completed;
int g_framesLeft;
uint32_t g_lastSeenAt;
coop::SceneKey g_completedKey;
uintptr_t g_prepared;  // a reference to the scene, or 0
coop::SceneKey g_preparedKey;
#ifdef TRCOOP_AUTOTEST
uint32_t g_forcedBegun, g_forcedStopped, g_forcedMissing;
uint32_t g_gone;  // a bit per actor of the scene
#endif
uint32_t g_playedStream;  // of the last scene the mod played to its end
int g_forcedObjects[32];
size_t g_forcedObjectCount;

// 0 while another scene, or none, is the game's current one.
uintptr_t HandlerOf(uintptr_t scene) {
    const uintptr_t stream = StreamOf(scene);
    const uintptr_t handler = stream ? StreamHandler(stream) : 0;
    return handler && handler == SceneHandler() ? handler : 0;
}
// After its last frame a scene's stream stays until the sound has run out. Loading and playing the scene do nothing meanwhile.
bool DropLeftover(uintptr_t scene) {
    const uintptr_t stream = StreamOf(scene);
    if (!stream || StreamState(stream) < kStreamPlays || StreamHandler(stream)) return false;
    Log("scenes: the last play of scene %u:%u is dropped, state %d", Get<uint32_t>(scene + 8), Get<uint32_t>(scene), StreamState(stream));
    fn::StopScene(Get<uint32_t>(scene + 4));
    return true;
}
// While eight streams run, sounds included, the engine stops one of them and puts the new one to sleep, for good.
void DropAsleep(uintptr_t scene) {
    constexpr uint32_t kAsleepMs = 500;
    static uintptr_t asleep;
    static uint32_t since;
    const uintptr_t stream = StreamOf(scene);
    if (!stream || StreamState(stream) != kStreamAsleep) { asleep = 0; return; }
    const uint32_t now = GetTickCount();
    if (stream != asleep) { asleep = stream; since = now; }
    if (now - since < kAsleepMs) return;
    Log("scenes: scene %u:%u found no free stream and is asked for again", Get<uint32_t>(scene + 8), Get<uint32_t>(scene));
    fn::StopScene(Get<uint32_t>(scene + 4));
    asleep = 0;
}
// Without `waits` it takes the place of a scene that plays or is about to.
void Read(uintptr_t scene, bool waits) {
    DropLeftover(scene);
    DropAsleep(scene);
    if (!StreamOf(scene)) fn::LoadScene(scene, waits);
}
// Another scene is loaded and not yet played, by a script that would find it gone.
bool OtherWaits() {
    const uintptr_t handler = SceneHandler(), stream = handler ? Get<uint32_t>(handler + 4) : 0;
    const int state = stream ? StreamState(stream) : 0;
    return (state == 3 || state == kStreamReady) && handler != HandlerOf(g_prepared);
}
// Read and buffered: played now, it takes its actors with the next update, and those have to be there.
bool CanPlay(uintptr_t handler, uint32_t now) {
    const scene_props::Question asks(Get<uint32_t>(g_forcedScene + 4));
    return SceneIsRead(handler) && StreamState(StreamOf(g_forcedScene)) == kStreamReady && fn::SceneCanPlay(handler) &&
           scene_models::Ready(handler, now) && pieces::Ready(now) && clothes::Ready(now) && scene_props::Ready(g_key, now);
}
// Except Lara and what she holds.
template<class Visit> void EachActor(uintptr_t handler, Visit visit) {
    for (int i = 0; i < ActorCount(handler) && i < 32; ++i) {
        const int id = Get<int>(ActorEntry(handler, i));
        if (id >= 0) visit(id, i);
    }
}
template<class Visit> void EachMissingActor(uintptr_t handler, Visit visit) {
    EachActor(handler, [&](int id, int i) { if (!FindInstance(uint32_t(id))) visit(id, i); });
}
// Where a scene leaves the player free to walk, the ground stays as well.
void PreparePieces(uintptr_t handler, uint32_t now) {
    if (!SceneIsRead(handler) || !g_watching) return;
    pieces::Prepare(SceneTakesPlayer(handler), g_starts, now);
}
// The first frame creates the actors itself, but only from objects that are loaded.
void LoadActors(uintptr_t handler) {
    EachMissingActor(handler, [&](int id, int) {
        const uintptr_t intro = fn::PlacementOf(Get<int>(handler + 0x20), id);
        if (!intro || g_forcedObjectCount == sizeof g_forcedObjects / sizeof *g_forcedObjects) { Log("scenes: actor %d cannot be loaded", id); return; }
        const int object = Get<uint16_t>(intro + 0x50);
        fn::RequestObject(object);
        g_forcedObjects[g_forcedObjectCount++] = object;
        Log("scenes: loading object %d for actor %d", object, id);
    });
}
// The scene itself leaves out an actor the save holds a later state of: a body Lara hides behind would be missing.
// Such an actor is created for this scene only and never reaches the save.
void AddSavedActors(uintptr_t handler) {
    const uintptr_t save = Get<uint32_t>(Base() + at::kStorySave);
    EachMissingActor(handler, [&](int id, int index) {
        if (!save || !fn::SavedActor(save, id)) return;
        const int unit = Get<int>(handler + 0x20);
        const uintptr_t intro = fn::PlacementOf(unit, id);
        const uintptr_t born = intro ? fn::CreatePlaced(intro, unit, 1, nullptr) : 0;
        Log("scenes: actor %d of the save %s", id, born ? "added for the scene" : "could not be added");
        if (!born) return;
        KeepFromSave(born);
        fn::PostToInstance(born, -0x52daacf7, 1);  // as the scene tells its own actors
        *reinterpret_cast<bool*>(ActorEntry(handler, index) + 0x38) = true;  // removed with the scene
    });
}
void EndForced(bool stop) {
    if (stop) {
        const uintptr_t stream = StreamOf(g_forcedScene), current = SceneHandler(), other = current ? Get<uint32_t>(current + 4) : 0;
        Log("scenes: the forced start is given up: stream %x state %d, current scene's stream %x state %d, its file read %d", unsigned(stream),
            stream ? StreamState(stream) : -1, unsigned(other), other ? StreamState(other) : -1, SceneIsRead(current));
#ifdef TRCOOP_AUTOTEST
        ++g_forcedStopped;
#endif
        fn::StopScene(Get<uint32_t>(g_forcedScene + 4));
    }
    g_playedStream = stop || g_forced.owned() ? 0 : Get<uint32_t>(g_forcedScene + 4);
    Release(g_forcedScene);
    for (size_t i = 0; i < g_forcedObjectCount; ++i) fn::DropObject(g_forcedObjects[i]);
    g_forcedScene = 0;
    g_forcedObjectCount = 0;
    g_forced.Drop();
}

}  // namespace

// After the game has let go of the scene, or as another takes its place.
static void NoteEnd(uint32_t now, bool lives) {
    // It is gone the moment it is over, and a stall leaves out frames, so the very last may never be seen.
    constexpr uint32_t kFrameMs = 33, kMarginMs = 330;
    const bool reachedEnd = g_framesLeft <= int((now - g_lastSeenAt + kMarginMs) / kFrameMs);
    Log("scenes: the forced scene %s", reachedEnd ? "is over" : "was cut off");
    if (g_shown && reachedEnd && lives && !g_forced.owned()) { g_completed = true; g_completedKey = g_key; }
}

uintptr_t Lacking() { return g_forced.active() && !g_forced.owned() ? g_forcedScene : 0; }
void Release(uintptr_t scene) { fn::DropScene(scene); }

void MakeRoom(uintptr_t scene, bool loadIfNeeded) {
    if (!g_playedStream || Get<uint32_t>(scene + 4) != g_playedStream) return;
    if (DropLeftover(scene) && !loadIfNeeded) fn::LoadScene(scene, false);
}

// The game asks this until the scene is prepared, and once more before the first frame takes its actors: a scene
// refused then reads its frames from the wrong place ever after.
bool __fastcall OnReadyToPlay(void* self, void*) {
    const uintptr_t handler = reinterpret_cast<uintptr_t>(self);
    const uintptr_t mods = Lacking();
    const scene_props::Question asks(mods && handler == HandlerOf(mods) ? Get<uint32_t>(mods + 4) : 0);
    const bool ready = fn::SceneCanPlay(handler);
    // Alone the game plays as it is.
    if (!ready || GetCurrentThreadId() != g_thread || !(g_friends || g_forced.pending())) return ready;
    return scene_models::Ready(handler, GetTickCount());
}

void Begin(coop::SceneKey key, uintptr_t scene, bool shown, uint32_t now) {
    if (g_forced.active()) {
        if (!g_forced.pending()) NoteEnd(now, true);
        EndForced(g_forced.pending());
    }
    Log("scenes: scene %u:%u started without its own script", key.unit, key.cine);
    g_forcedScene = scene;
    ++g_starts;
    Read(scene, false);
    g_forced.Begin(key, now);
    g_key = key;
    g_shown = shown;
    g_framesLeft = 0x7fffffff;
}

void Prepare(const coop::SceneKey* key, const coop::SceneKey* begun, bool replaces) {
    if (g_prepared && !(key && *key == g_preparedKey)) {
        // Released before its file has been read, the scene would leave a stream behind that later takes over by itself.
        const bool last = Get<uint8_t>(g_prepared + 0xc) == 1;
        if (!(begun && *begun == g_preparedKey) && last && StreamOf(g_prepared)) fn::StopScene(Get<uint32_t>(g_prepared + 4));
        Release(g_prepared);
        g_prepared = 0;
    }
    if (!key) return;
    if (!g_prepared) {
        g_prepared = fn::SceneReference(key->unit, key->cine);
        g_preparedKey = *key;
    }
    if (g_prepared && !OtherWaits()) Read(g_prepared, !replaces);
}

void HandToScript(coop::SceneKey key) {
    if (g_forced.HandToScript(key)) EndForced(true);
    if (g_forced.owned()) { scene_picture::ForgetBlack(); scene_looks::GiveBack(); scene_picture::GiveBack(); scene_effects::GiveBack(); }
}

void Update(const coop::SceneInput& in, bool watching, bool acting, const coop::SceneKey* next) {
    g_thread = GetCurrentThreadId();
    g_watching = watching;
    g_friends = false;
    for (const auto& f : in.friends) g_friends |= f.id != 0;
    scene_models::Tick(in.playing);
    if (!g_forced.active()) return;
    const bool waits = in.playing && g_forced.pending() && !g_forced.owned();
    if (waits) Read(g_forcedScene, true);
    const uintptr_t handler = in.playing ? HandlerOf(g_forcedScene) : 0;
    if (waits) PreparePieces(handler, in.now);
    coop::ForcedInput f{};
    f.now = in.now;
    f.playing = in.playing;
    f.dead = in.dead;
    f.wanted = (watching || acting) && !(next && !(*next == g_key));
    f.listed = SceneIsRead(handler);
    f.ready = waits && CanPlay(handler, in.now);
    f.running = handler && ScenePlays(handler) && SceneFrame(handler) != -1;
    f.begun = f.running && !SceneIsOver(handler);
    if (f.begun) { g_framesLeft = SceneLength(handler) - SceneFrame(handler); g_lastSeenAt = in.now; }
    switch (g_forced.Update(f)) {
    case coop::ForcedStart::Do::nothing: break;
    case coop::ForcedStart::Do::load: LoadActors(handler); break;
    case coop::ForcedStart::Do::play:
        AddSavedActors(handler);
        fn::PlayScene(g_forcedScene, true);
        break;
    case coop::ForcedStart::Do::checkActors:
        Log("scenes: the forced scene has begun");
        EachActor(handler, [&](int id, int i) { if (!scene_models::Playing(handler, i)) Log("scenes: actor %d is missing from the scene", id); });
#ifdef TRCOOP_AUTOTEST
        ++g_forcedBegun;
        g_gone = 0;
#endif
        break;
    case coop::ForcedStart::Do::finish:
        NoteEnd(in.now, in.playing && !in.dead);
        EndForced(false);
        break;
    case coop::ForcedStart::Do::stop: EndForced(true); break;
    }
#ifdef TRCOOP_AUTOTEST
    if (f.begun && g_forced.active() && !g_forced.pending())
        EachActor(handler, [&](int id, int i) {
            if (scene_models::Playing(handler, i) || g_gone >> i & 1) return;
            g_gone |= 1u << i;
            ++g_forcedMissing;
            Log("scenes: actor %d is gone at frame %d", id, SceneFrame(handler));
        });
#endif
}

bool active() { return g_forced.active(); }
const coop::SceneKey* Shown() { return g_shown && g_forced.active() && !g_forced.owned() ? &g_key : nullptr; }
bool TakeCompleted(coop::SceneKey& key) {
    const bool completed = g_completed;
    g_completed = false;
    if (completed) key = g_completedKey;
    return completed;
}
uintptr_t Current(coop::SceneKey key) {
    const uintptr_t scene = fn::SceneReference(key.unit, key.cine);
    if (!scene) return 0;
    const uintptr_t handler = HandlerOf(scene);
    Release(scene);
    return handler;
}
uintptr_t Playing(coop::SceneKey key) { return g_forced.active() && !g_forced.owned() && key == g_key ? HandlerOf(g_forcedScene) : 0; }
coop::SceneKey Key() { return g_key; }
bool pending() { return g_forced.pending(); }
uint32_t Starts() { return g_starts; }

#ifdef TRCOOP_AUTOTEST
Counts Counted() { return {g_forcedBegun, g_forcedStopped, g_forcedMissing}; }
#endif

}  // namespace forced

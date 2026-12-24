#include "features/forced_scene.h"

#include "engine/engine.h"
#include "features/level_pieces.h"
#include "platform/log.h"

namespace forced {
namespace {

using namespace engine;

coop::ForcedStart g_forced;
uintptr_t g_forcedScene;
uint32_t g_thread;  // the one that updates the game
bool g_watching;
#ifdef TRCOOP_AUTOTEST
uint32_t g_forcedBegun, g_forcedStopped, g_forcedMissing;
#endif
int g_forcedObjects[16];
size_t g_forcedObjectCount;

// 0 while another scene, or none, is the game's current one.
uintptr_t HandlerOf(uintptr_t scene) {
    const uintptr_t stream = Function<uintptr_t (__cdecl*)(uint32_t)>(0x2f0b20)(Get<uint32_t>(scene + 4));
    const uint32_t handler = stream ? Get<uint32_t>(stream + 0x3cf0) : 0;
    return handler && handler == Get<uint32_t>(Base() + 0x1ddbf7c) ? handler : 0;
}
template<class Visit> void EachMissingActor(uintptr_t handler, Visit visit) {
    for (int i = 0; i < Get<int>(handler + 0x64) && i < 32; ++i) {
        const int id = Get<int>(Get<uint32_t>(handler + 0x68) + uint32_t(i) * 0xc0);
        if (id >= 0 && !FindInstance(uint32_t(id))) visit(id, i);
    }
}
// In a scene without her Lara stays where she is, and so does the ground around her.
void PreparePieces(uintptr_t handler, uint32_t now) {
    if (!handler || !Get<uint8_t>(handler + 0xf8) || !g_watching) return;
    const bool movesLara = Function<bool (__thiscall*)(uintptr_t)>(0x115be0)(handler);
    pieces::Prepare(Get<uint32_t>(g_forcedScene + 8), movesLara, now);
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
        KeepFromSave(reinterpret_cast<uintptr_t>(born));
        Function<void (__thiscall*)(void*, int, int)>(0x2f97d0)(born, -0x52daacf7, 1);  // as the scene tells its own actors
        *reinterpret_cast<bool*>(uintptr_t(Get<uint32_t>(handler + 0x68)) + uint32_t(index) * 0xc0 + 0x38) = true;  // removed with the scene
    });
}
void EndForced(bool stop) {
    if (stop) {
        Log("scenes: the forced start is given up");
#ifdef TRCOOP_AUTOTEST
        ++g_forcedStopped;
#endif
        Function<void (__cdecl*)(uint32_t)>(0x2f0d50)(Get<uint32_t>(g_forcedScene + 4));
    }
    Release(g_forcedScene);
    for (size_t i = 0; i < g_forcedObjectCount; ++i) Function<void (__cdecl*)(int)>(0x1d55e0)(g_forcedObjects[i]);
    g_forcedScene = 0;
    g_forcedObjectCount = 0;
    g_forced.Drop();
}

}  // namespace

void Release(uintptr_t scene) { Function<void (__thiscall*)(void*)>(0x196280)(reinterpret_cast<void*>(scene)); }

// The game asks this right before the first frame takes its actors.
bool __fastcall OnReadyToPlay(void* self, void*) {
    const bool ready = Function<bool (__thiscall*)(void*)>(0x117550)(self);
    const uintptr_t handler = reinterpret_cast<uintptr_t>(self);
    if (!ready || !g_forced.pending() || GetCurrentThreadId() != g_thread || HandlerOf(g_forcedScene) != handler) return ready;
    const uint32_t now = GetTickCount();
    PreparePieces(handler, now);
    if (!pieces::Ready(now)) return false;
    AddSavedActors(handler);
    return true;
}

void Begin(coop::SceneKey key, uintptr_t scene, uint32_t now) {
    if (g_forced.active()) EndForced(g_forced.pending());
    Log("scenes: scene %u:%u started without its own script", key.unit, key.cine);
    Function<bool (__thiscall*)(void*, bool)>(0x195a90)(reinterpret_cast<void*>(scene), true);
    g_forcedScene = scene;
    g_thread = GetCurrentThreadId();
    g_forced.Begin(key, now);
}

void ScriptAsks(coop::SceneKey key) { if (g_forced.ScriptAsks(key)) EndForced(true); }

void Update(const coop::SceneInput& in, bool watching, bool acting) {
    g_watching = watching;
    if (!g_forced.active()) return;
    const uintptr_t handler = in.playing ? HandlerOf(g_forcedScene) : 0;
    coop::ForcedInput f{};
    f.now = in.now;
    f.playing = in.playing;
    f.dead = in.dead;
    f.wanted = watching || acting;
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
    if (in.playing && g_forced.pending()) PreparePieces(HandlerOf(g_forcedScene), in.now);
}

bool active() { return g_forced.active(); }
bool pending() { return g_forced.pending(); }

#ifdef TRCOOP_AUTOTEST
Counts Counted() { return {g_forcedBegun, g_forcedStopped, g_forcedMissing}; }
#endif

}  // namespace forced

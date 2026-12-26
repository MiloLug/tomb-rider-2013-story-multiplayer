#include "selftest/sceneprobe.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "core/animation_capture.h"
#include "core/scene_fit.h"
#include "engine/engine.h"
#include "features/scene_models.h"
#include "platform/log.h"
#include "platform/overlay.h"
#include "selftest/shots.h"

namespace sceneprobe {
namespace {

using namespace engine;

constexpr int kFrames[] = {5, 60, 150, 300, 600, 900};
constexpr int kFrameCount = sizeof kFrames / sizeof *kFrames, kActorMax = 32;
constexpr uint32_t kStillMs = 5000;

HANDLE g_file = INVALID_HANDLE_VALUE;
SRWLOCK g_lock = SRWLOCK_INIT;
char g_text[1 << 18];
size_t g_used;
uint32_t g_scene;  // the actor table of the scene on record
int g_next[2];     // index into kFrames, per place
int g_drawn[2];    // the last two frames drawn, the newer one first
int g_deformed;

void Flush() {
    DWORD written;
    if (g_file != INVALID_HANDLE_VALUE && g_used) WriteFile(g_file, g_text, DWORD(g_used), &written, nullptr);
    g_used = 0;
}
__attribute__((format(printf, 1, 2))) void Row(const char* format, ...) {
    if (g_used > sizeof g_text - 512) Flush();
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(g_text + g_used, sizeof g_text - g_used, format, args);
    va_end(args);
    if (n > 0) g_used += size_t(n);
}

uintptr_t UnitData(uint32_t id) {
    uintptr_t data = 0;
    AnyUnit([&](uintptr_t unit) {
        if (Get<uint32_t>(unit) != id) return false;
        data = DataOfUnit(unit);
        return true;
    });
    return data;
}
void SceneName(uint32_t unit, uint32_t cine, char (&out)[64]) {
    memset(out, 0, sizeof out);
    const uintptr_t data = UnitData(unit);
    if (data && cine < Get<uint32_t>(data + 0x74)) ReadBytes(nullptr, Get<uint32_t>(Get<uint32_t>(data + 0x80) + cine * 4), out, sizeof out - 1);
}
// visit(unit, scene number, the engine's object for it)
template<class Visit> void EachReference(Visit visit) {
    const int count = Get<int>(Base() + at::kSceneReferences);
    const uintptr_t entries = Get<uint32_t>(Base() + at::kSceneReferences + 8);
    for (int i = 0; i < count && i < 1000; ++i) visit(Get<uint32_t>(entries + i * 12), Get<uint32_t>(entries + i * 12 + 4), Get<uint32_t>(entries + i * 12 + 8));
}
void Describe(uintptr_t handler, int actors) {
    char name[64]{};
    coop::SceneKey key;
    if (Running(&key)) SceneName(key.unit, key.cine, name);
    Row("scene,%s,%d,%d\n", name, Get<int>(handler + 0x20), SceneLength(handler));
    Log("sceneprobe: SCENE ON %s, %d actors", name, actors);
    const uintptr_t resolver = Get<uint32_t>(handler + 0x17c), lists = resolver ? Get<uint32_t>(resolver + 0x14) : 0;
    const uintptr_t save = Get<uint32_t>(Base() + at::kStorySave);
    for (int a = 0; a < actors; ++a) {
        const uintptr_t s = ActorEntry(handler, a), instance = scene_models::Playing(handler, a);
        const int id = Get<int>(s), sceneBones = Get<int>(s + 8), mapped = Get<int>(s + 0xb0);
        const bool dead = save && id >= 0 && fn::IsGoneForGood(save, id);
        const bool saved = save && id >= 0 && fn::SavedActor(save, id);
        const uintptr_t object = instance ? Get<uint32_t>(instance + 0x40) : 0;
        const uintptr_t mesh = MeshEntry(instance);
        const int base = Get<int8_t>(mesh + 0x15), render = Get<int8_t>(mesh + 0x14);
        const uintptr_t model = object && base >= 0 ? Get<uint32_t>(Get<uint32_t>(object + 0x34) + base * 4) : 0;
        const int animated = Get<int>(model + 4);
        const uintptr_t segments = Get<uint32_t>(model + 0x6c), ids = Get<uint32_t>(model + 0x70);
        const int total = segments ? Get<int>(segments) : animated;
        if (const int off = scene_models::JointsOff(handler, a); off > fit::kLimit) {
            ++g_deformed;
            Log("sceneprobe: actor %d, object %d, has %d joints off: DEFORMED", id, Get<int>(object + 0xc), off);
        } else if (off >= 0) Log("sceneprobe: actor %d has %d joints off", id, off);
        Row("actor,%d,%d,%d,%d,%d,%d,%08x,%d,%d,%d,%d,%d,%d\n", a, id, instance ? 1 : 0, Get<int>(object + 0xc),
            int(Get<uint16_t>(object + 0x2e)), base * 100 + render, unsigned(Get<uint32_t>(DrawableEntry(instance) + 0x48)),
            sceneBones, animated, total, mapped, dead, saved);
        Log("sceneprobe: actor %d object %d, %d models, base %d render %d, scene bones %d, model bones %d of %d, map %d, dead %d, saved %d%s",
            id, Get<int>(object + 0xc), int(Get<uint16_t>(object + 0x2e)), base, render, sceneBones, animated, total, mapped, dead, saved,
            instance ? "" : ", NOT THERE");
        if (!model || !segments || !ids || total <= 0 || total > animation::kMaxBones || sceneBones > animation::kMaxBones) continue;
        const uintptr_t list = lists ? Get<uint32_t>(lists + a * 0xc + 8) : 0, map = Get<uint32_t>(s + 0xb8), first = Get<uint32_t>(segments + 4);
        for (int k = 0; k < sceneBones && list; ++k) Row("id,%d,%d,%d\n", a, k, Get<int16_t>(list + k * 4));
        const int pairs = Get<int>(ids);
        const uintptr_t pair = Get<uint32_t>(ids + 8);
        for (int k = 0; k < total; ++k) {
            int bone = -1;
            for (int p = 0; p < pairs && p < 512; ++p) if (Get<int16_t>(pair + p * 4 + 2) == k) { bone = Get<int16_t>(pair + p * 4); break; }
            const Vector at = Get<Vector>(first + k * 0x40 + 0x20);
            Row("bone,%d,%d,%d,%d,%d,%.4f,%.4f,%.4f\n", a, k, bone, Get<int>(first + k * 0x40 + 0x38),
                k < animated ? Get<int>(map + k * 4) : -2, double(at.x), double(at.y), double(at.z));
        }
    }
}

// When the frame of a scene stands still, names what its stream waits for.
void WatchStanding(uintptr_t handler, bool on) {
    static uintptr_t of;
    static int frame;
    static uint32_t since;
    static bool told;
    const uint32_t now = GetTickCount();
    const int at = on ? SceneFrame(handler) : -1;
    if (!on || of != handler || at != frame) { of = on ? handler : 0; frame = at; since = now; told = false; return; }
    if (told || now - since < kStillMs) return;
    told = true;
    uintptr_t stream = 0;
    AnyScene([&](uintptr_t other, uintptr_t its) { if (other == handler) stream = its; return other == handler; });
    if (!stream) { Log("sceneprobe: the scene STANDS STILL at frame %d, no stream", frame); return; }
    const uintptr_t sound = Get<uint32_t>(stream + 0x3cec);
    Log("sceneprobe: the scene STANDS STILL at frame %d of %d: state %d, %08x %08x, media time %.3f, media %08x, input %08x %08x %08x, "
        "ring write %08x play %08x size %08x, sound %08x, flags %08x, read pending %d",
        frame, SceneLength(handler), StreamState(stream), Get<uint32_t>(stream + 0x8c), Get<uint32_t>(stream + 0x90),
        double(fn::StreamTime(stream)), Get<uint32_t>(stream + 0x1e78), Get<uint32_t>(stream + 0x1e80),
        Get<uint32_t>(stream + 0x19c), Get<uint32_t>(stream + 0x1e84), Get<uint32_t>(handler + 0x14), Get<uint32_t>(handler + 0xc),
        Get<uint32_t>(handler + 0x10), sound ? Get<uint32_t>(sound) : 0, Get<uint32_t>(stream + 0x3d10), Get<uint8_t>(stream + 0x3cf9));
}

}  // namespace

void Open(HMODULE module) {
    g_file = CreateBeside(module, L"trcoop-selftest-bones.csv");
    overlay::AfterDraw([](IDXGISwapChain* chain) { Sample(Place::present); shots::AfterDraw(chain); });
}

void Sample(Place place) {
    const uintptr_t handler = SceneHandler();
    const int actors = handler ? ActorCount(handler) : 0;
    const uint32_t table = handler ? Get<uint32_t>(handler + 0x68) : 0;
    const bool on = table && actors > 0 && actors <= kActorMax && SceneIsRead(handler) && ScenePlays(handler) && !SceneIsOver(handler);
    AcquireSRWLockExclusive(&g_lock);
    if (place == Place::tick) WatchStanding(handler, on);
    if (!on) g_scene = 0;
    // Present can run on another thread, and the description calls the engine.
    else if (place == Place::tick && g_scene != table) {
        g_scene = table;
        g_next[0] = g_next[1] = 0;
        g_drawn[0] = g_drawn[1] = 0;
        Describe(handler, actors);
    }
    int& next = g_next[int(place)];
    const int frame = SceneFrame(handler);
    if (on && g_scene == table && next < kFrameCount && frame >= kFrames[next]) {
        while (next < kFrameCount && frame >= kFrames[next]) ++next;
        // A pose in memory is that of the frame drawn before, also in a tick that follows the drawing of this one.
        Row("before,%s,%d,%d\n", place == Place::tick ? "tick" : "present", frame, g_drawn[g_drawn[0] == frame]);
        for (int a = 0; a < actors; ++a) {
            const uintptr_t instance = scene_models::Playing(handler, a);
            animation::Rig rig;
            static float matrices[animation::kMaxBones][16];
            if (!instance || !animation::ReadRig(ReadBytes, nullptr, uint32_t(Base()), uint32_t(instance), rig) ||
                !ReadBytes(nullptr, rig.matrices, matrices, rig.count * 64u)) continue;
            for (int k = 0; k < rig.count; ++k) {
                const float* m = matrices[k];
                Row("sample,%s,%d,%.4f,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.4f,%.4f,%.4f\n",
                    place == Place::tick ? "tick" : "present", frame, double(Get<float>(handler + 0x108)), a, k, double(m[0]), double(m[1]), double(m[2]),
                    double(m[4]), double(m[5]), double(m[6]), double(m[8]), double(m[9]), double(m[10]), double(m[12]), double(m[13]), double(m[14]));
            }
        }
        Flush();
    }
    if (place == Place::present && g_scene == table && frame != g_drawn[0]) { g_drawn[1] = g_drawn[0]; g_drawn[0] = frame; }
    ReleaseSRWLockExclusive(&g_lock);
}

bool Running(coop::SceneKey* key) {
    const uint32_t current = SceneHandler();
    bool found = false;
    EachReference([&](uint32_t unit, uint32_t cine, uint32_t scene) {
        const int handle = found || !current ? -1 : Get<int>(scene + 4);
        if (handle == -1) return;
        const uintptr_t stream = fn::SceneStream(uint32_t(handle));
        if (!stream || StreamHandler(stream) != current) return;
        found = true;
        *key = {unit, cine};
    });
    return found;
}

int Deformed() { return g_deformed; }
int Actors() { int frame, count; return Frame(&frame, &count) ? Get<int>(SceneHandler() + 0x64) : 0; }

bool Frame(int* frame, int* count) {
    const uintptr_t handler = SceneHandler();
    if (!handler || !ScenePlays(handler) || SceneIsOver(handler)) return false;
    *frame = SceneFrame(handler);
    *count = SceneLength(handler);
    return true;
}

void LogReferences() {
    EachReference([](uint32_t unit, uint32_t cine, uint32_t) { Log("sceneprobe: scripts refer to scene %u:%u", unsigned(unit), unsigned(cine)); });
    AnyUnit([](uintptr_t unit) {
        const uintptr_t data = DataOfUnit(unit);
        const uint32_t scenes = data ? Get<uint32_t>(data + 0x74) : 0;
        for (uint32_t k = 0; k < scenes && k < 100; ++k) {
            char name[64];
            SceneName(Get<uint32_t>(unit), k, name);
            Log("sceneprobe: unit %u scene %u is %s", unsigned(Get<uint32_t>(unit)), unsigned(k), name);
        }
        return false;
    });
}

}  // namespace sceneprobe

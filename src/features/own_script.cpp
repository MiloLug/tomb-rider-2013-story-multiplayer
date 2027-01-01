#include "features/own_script.h"

#include <math.h>

#include "engine/engine.h"
#include "features/forced_scene.h"
#include "features/script_nodes.h"
#include "platform/log.h"

namespace own_script {
namespace {

using namespace engine;
using coop::NodeKey;
using coop::SceneKey;

constexpr uint32_t kPlayInput = 2, kWriteInput = 1;
constexpr int kNumber = 5, kFired = 2;  // of data sent, of messages
constexpr size_t kGraphs = 24, kNodes = 4096, kEdges = 48000, kSteps = 4096, kOnceMax = 24;

struct Graph { uint32_t at, nodes; int count; uint32_t firstEdge, edges; };
struct Edge { uint16_t from, to; uint8_t pin, input; };
struct Step { uint32_t node; int behind; uint8_t graph, pin, input; uint16_t index, depth; };  // behind: the step nearer to the scene, -1 the scene's node; input: of that one
struct Once { uint32_t node; bool used; };

Graph g_graphs[kGraphs];
size_t g_graphCount, g_edgeCount, g_stepCount;
Edge g_edges[kEdges];
Step g_steps[kSteps];
bool g_seen[kGraphs][kNodes];
Once g_once[kOnceMax];
size_t g_onceCount;
SceneKey g_scene;
SceneKey g_refused{};  // the last one the own script was asked for in vain
uint32_t g_firedAt;
bool g_waits;
uintptr_t g_file;  // a reference that keeps the scene's file
#ifdef TRCOOP_AUTOTEST
int g_choice;
#else
constexpr int g_choice = 0;
#endif

uint32_t TableOf(uint32_t node) { return node ? Get<uint32_t>(node) - uint32_t(Base()) : 0; }
bool IsCondition(uint32_t kind) { return kind == table::kCondition || kind == table::kConditionalRoute || kind == table::kOnChange; }
bool IsHold(uint32_t kind) { return kind == table::kHold || kind == table::kHoldAll; }
// Whether a signal at this input can pass on. The others set, reset or block.
bool Passes(uint32_t kind, uint8_t input) {
    if (kind == table::kOnce || kind == table::kDelay || kind == table::kOnChange) return input == 0;
    if (kind == table::kCondition || kind == table::kBlocker) return input == 1;
    if (kind == table::kConditionalRoute) return input == 1 || input == 2;
    return true;
}
uint32_t ObjectOf(uint32_t node) {
    const uint32_t id = Get<uint32_t>(node + 0x38);
    return id ? id : Get<uint32_t>(Get<uint32_t>(node + 0x68));
}
void SendOnce(uint32_t node, uint32_t with) {
    auto& inputs = *reinterpret_cast<uint32_t*>(node + 0x14);
    const uint32_t before = inputs;
    inputs = with;
    fn::RunOnce(reinterpret_cast<void*>(node), kFired, nullptr);
    inputs = before;
}
bool OnceUsed(uint32_t node) {
    if (!Get<uint8_t>(node + 0x41)) return Get<uint8_t>(node + 0x40);
    if (!Get<uint32_t>(node + 0x58)) SendOnce(node, 0);  // it reads its flag from the save with the first message
    return fn::LastingFlag(node + 0x58);
}

int AddGraph(uint32_t at) {
    for (size_t i = 0; i < g_graphCount; ++i) if (g_graphs[i].at == at) return int(i);
    const int count = Get<int>(at + 0x44);
    if (g_graphCount == kGraphs || count <= 0 || count > int(kNodes)) return -1;
    static uint32_t nodes[kNodes];
    Graph& g = g_graphs[g_graphCount];
    g = {at, Get<uint32_t>(at + 0x30), count, uint32_t(g_edgeCount), 0};
    if (!ReadBytes(nullptr, g.nodes, nodes, uint32_t(count) * 4)) return -1;
    for (int n = 0; n < count; ++n) {
        const uint32_t outputs = nodes[n] ? Get<uint32_t>(nodes[n] + 8) : 0;
        for (int pin = 0; outputs && pin < Get<uint8_t>(nodes[n] + 0x1b); ++pin)
            for (uint32_t link = Get<uint32_t>(outputs + uint32_t(pin) * 4); link; link += 4) {
                const uint32_t word = Get<uint32_t>(link);
                if (g_edgeCount == kEdges) return -1;
                g_edges[g_edgeCount++] = {uint16_t(n), uint16_t(word), uint8_t(pin), uint8_t(word >> 16)};
                if (word >> 28) break;
            }
    }
    g.edges = uint32_t(g_edgeCount) - g.firstEdge;
    memset(g_seen[g_graphCount], 0, sizeof *g_seen);
    return int(g_graphCount++);
}
uint32_t NodeAt(const Graph& g, uint16_t index) { return int(index) < g.count ? Get<uint32_t>(g.nodes + index * 4u) : 0; }

void Add(int graph, uint16_t index, uint8_t pin, int behind, uint8_t input = 0) {
    if (graph < 0 || index >= kNodes || g_seen[graph][index] || g_stepCount == kSteps) return;
    g_seen[graph][index] = true;
    g_steps[g_stepCount++] = {NodeAt(g_graphs[graph], index), behind, uint8_t(graph), pin, input, index, uint16_t(behind < 0 ? 1 : g_steps[behind].depth + 1)};
}
void AddBefore(int graph, uint16_t to, uint32_t kind, int behind) {
    if (graph < 0) return;
    const Graph g = g_graphs[graph];
    for (uint32_t i = g.firstEdge; i < g.firstEdge + g.edges; ++i)
        if (const Edge& e = g_edges[i]; e.to == to && (behind < 0 ? e.input == kPlayInput : Passes(kind, e.input))) Add(graph, e.from, e.pin, behind, e.input);
}
struct Senders { uint32_t message, receiver; int behind; };  // receiver 0: sent to all, which one who listens to an object does not hear
// The conditions of a message stand before the node that sends it, in whichever script that is.
void AddSenders(int behind) {
    const uint32_t node = g_steps[behind].node;
    const bool fromAll = Get<uint8_t>(Get<uint32_t>(node + 0x38) + 8) == 1;
    const uint32_t named = Get<uint32_t>(node + 0x20);
    Senders wanted{Get<uint32_t>(node + 0x30), fromAll ? 0 : named ? named : Get<uint32_t>(Get<uint32_t>(node + 0xc) + 0x74), behind};
    script_nodes::Any(table::kSendMessage + 4, [](uintptr_t sender, void* context) {
        const Senders& w = *static_cast<Senders*>(context);
        const uint32_t graph = Get<uint32_t>(sender + 0xc), named = Get<uint32_t>(sender + 0x44);
        const bool toAll = Get<uint8_t>(Get<uint32_t>(sender + 0x48)) == 1;
        if (Get<uint32_t>(sender + 0x40) == w.message && (toAll ? 0 : named ? named : Get<uint32_t>(graph + 0x74)) == w.receiver)
            Add(AddGraph(graph), Get<uint16_t>(sender + 0x18), 0, w.behind);
        return false;
    }, &wanted);
}
struct Named { uint32_t object; uint8_t pin; int behind; };
// Through an object's own script: from its output, where the step stands, to what leads there inside.
void AddInside(int behind) {
    Named wanted{ObjectOf(g_steps[behind].node), g_steps[behind].pin, behind};
    script_nodes::Any(table::kScriptExit + 4, [](uintptr_t exit, void* context) {
        const Named& w = *static_cast<Named*>(context);
        const uint32_t at = Get<uint32_t>(exit + 0xc);
        if (Get<uint32_t>(at + 0x74) != w.object) return false;
        const int graph = AddGraph(at);
        if (graph < 0) return true;
        const Graph g = g_graphs[graph];
        const uint16_t index = Get<uint16_t>(exit + 0x18);
        for (uint32_t i = g.firstEdge; i < g.firstEdge + g.edges; ++i)
            if (const Edge& e = g_edges[i]; e.to == index && e.input == w.pin) Add(graph, e.from, e.pin, w.behind);
        return true;
    }, &wanted);
}
// And out of it again: to the nodes of any script that send to this input of the object.
void AddOutside(int behind) {
    Named wanted{Get<uint32_t>(Get<uint32_t>(g_steps[behind].node + 0xc) + 0x74), g_steps[behind].pin, behind};
    script_nodes::Any(table::kPlacedNode + 4, [](uintptr_t node, void* context) {
        const Named& w = *static_cast<Named*>(context);
        if (ObjectOf(uint32_t(node)) != w.object) return false;
        const int graph = AddGraph(Get<uint32_t>(node + 0xc));
        if (graph < 0) return false;
        const Graph g = g_graphs[graph];
        const uint16_t index = Get<uint16_t>(node + 0x18);
        for (uint32_t i = g.firstEdge; i < g.firstEdge + g.edges; ++i)
            if (const Edge& e = g_edges[i]; e.to == index && e.input == w.pin) Add(graph, e.from, e.pin, w.behind);
        return false;
    }, &wanted);
}
void WalkBack(uintptr_t play) {
    g_graphCount = g_edgeCount = g_stepCount = 0;
    const int own = AddGraph(Get<uint32_t>(play + 0xc));
    const uint16_t index = Get<uint16_t>(play + 0x18);
    if (own < 0 || index >= kNodes) return;
    g_seen[own][index] = true;
    AddBefore(own, index, 0, -1);
    for (size_t i = 0; i < g_stepCount; ++i) {
        const uint32_t kind = TableOf(g_steps[i].node);
        // A button is the player's to press and a movement hers to make: what leads to such a node only makes it wait.
        if (kind == table::kInstanceNode || kind == table::kButtons || kind == table::kInMovement) continue;
        if (kind == table::kPlacedNode) AddInside(int(i));
        else if (kind == table::kScriptEntry) AddOutside(int(i));
        else if (kind == table::kReceiveMessage) AddSenders(int(i));
        else AddBefore(g_steps[i].graph, g_steps[i].index, kind, int(i));
    }
}
// Fired early, the others leave their mark on the story: a checkpoint, a value in the save, or a signal kept until the
// condition behind it holds.
bool Harmless(int step) {
    bool held = false;
    uint8_t came = g_steps[step].input;
    for (int i = g_steps[step].behind; i >= 0; i = g_steps[i].behind) {
        const uint32_t kind = TableOf(g_steps[i].node);
        if (kind == table::kOnce && Get<uint8_t>(g_steps[i].node + 0x42)) return false;
        const bool writes = kind == table::kSavedValue && came == kWriteInput;
        if (writes && Get<uint8_t>(g_steps[i].node + 0x5e)) return false;
        held |= writes || IsHold(kind);
        came = g_steps[i].input;
        if (held && IsCondition(kind)) return false;
    }
    return true;
}
// A trigger the level has switched off would not notice the player either.
bool Listens(uintptr_t instance) {
    const uintptr_t object = Get<uint32_t>(instance + 0x74);
    const uint32_t kind = TableOf(uint32_t(object));
    if (kind == table::kTriggerVolume) return Get<uint32_t>(object + 0x60) >> 31;
    if (kind == table::kTriggerPlane) return Get<uint32_t>(object + 0x24) >> 31;
    return true;
}
Result StateOf(uint32_t id, uintptr_t instance) {
    if (instance) return Listens(instance) ? Result::fired : Result::absent;
    if (const uintptr_t save = Get<uint32_t>(Base() + at::kSaveInfo); save && fn::GoneForGood(save, int(id))) return Result::used;
    return Result::absent;
}
float Away(uintptr_t instance, const float at[3]) {
    float place[3]{}, sum = 0;
    ReadBytes(nullptr, uint32_t(instance), place, sizeof place);
    for (int i = 0; i < 3; ++i) sum += (place[i] - at[i]) * (place[i] - at[i]);
    return sqrtf(sum);
}
void NoteOnce(int step) {
    g_onceCount = 0;
    for (int i = g_steps[step].behind; i >= 0; i = g_steps[i].behind)
        if (TableOf(g_steps[i].node) == table::kOnce && g_onceCount < kOnceMax) g_once[g_onceCount++] = {g_steps[i].node, OnceUsed(g_steps[i].node)};
}
void LetGo() {
    if (!g_file) return;
    const bool last = Get<uint8_t>(g_file + 0xc) == 1;
    const uintptr_t stream = StreamOf(g_file);
    if (last && stream && StreamState(stream) < kStreamReady) fn::StopScene(Get<uint32_t>(g_file + 4));
    fn::DropScene(g_file);
    g_file = 0;
}
bool FileIsThere(SceneKey key) {
    if (g_file && !(g_scene == key)) LetGo();
    g_scene = key;
    if (!g_file) g_file = fn::SceneReference(key.unit, key.cine);
    if (!g_file) return false;
    forced::Read(g_file, true);
    const uintptr_t stream = StreamOf(g_file);
    // It is ready to play only with its actors, and those may stand in a piece the event itself switches on.
    const uintptr_t handler = stream ? StreamHandler(stream) : 0;
    return handler && SceneIsRead(handler);
}
// The game leaves a scene waiting for ever when Lara does not own what it puts in her hands. 0: she has it all.
int Lacks(SceneKey key) {
    if (!g_file || !(g_scene == key)) return 0;
    const uintptr_t handler = StreamHandler(StreamOf(g_file));
    for (int i = 0; i < ActorCount(handler); ++i) {
        const uintptr_t entry = ActorEntry(handler, i);
        if (const int thing = Get<int>(entry + 4); Get<int>(entry) == -1 && !fn::SceneThing(-1, thing)) return thing;
    }
    return 0;
}

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::RunOnce.rva, "\x55\x8b\xec\x8b\x45\x08\x53\x56\x57\x8b\xf9\x85\xc0\x75\x5c", 15},
        {fn::GoneForGood.rva, "\x55\x8b\xec\x8b\x45\x08\x32\xd2\x57\x8b\xf9\x3d\xff\xff\xff\x3f", 16},
        {fn::LastingFlag.rva, "\x55\x8b\xec\x83\xec\x10\x53\x56\x8b\xf1\x8d\x4d", 12},
    };
    return SameBytes(base, signatures);
}

Result Ask(const NodeKey& play, SceneKey scene, const float at[3]) {
    const uintptr_t node = play.nodes ? script_nodes::Find(play, slot::kScripted) : 0;
    if (!node) return play.nodes ? Result::absent : Result::noSource;
    WalkBack(node);
    int best = -1;
    Result otherwise = Result::noSource;  // of the event nearest to the scene, when none can be fired
    float bestAway = 0;
    uint16_t nearest = 0;
    for (size_t i = 0; i < g_stepCount; ++i) {
        if (TableOf(g_steps[i].node) != table::kInstanceNode) continue;
        // Events farther back belong to earlier parts of the story.
        if (nearest && g_steps[i].depth > nearest) break;
        nearest = g_steps[i].depth;
        if (!Harmless(int(i))) { otherwise = Result::absent; continue; }  // its scene may still come
        const uint32_t id = ObjectOf(g_steps[i].node);
        const uintptr_t instance = id ? FindInstance(id) : 0;
        if (const Result state = StateOf(id, instance); state != Result::fired) {
            if (otherwise == Result::noSource || otherwise == Result::used) otherwise = state;  // passed only when all of them are gone
            Log("own script: event %u of node %u: object %u %s", g_steps[i].pin, g_steps[i].index, id, instance ? "is switched off" : state == Result::used ? "is gone for good" : "is not made yet");
            continue;
        }
        const float away = Away(instance, at);
        if (best >= 0 && !(g_choice == 1 && away < bestAway)) continue;
        best = int(i);
        bestAway = away;
    }
    if (best < 0) {
        if (otherwise == Result::noSource) Log("own script: no event leads to scene %u:%u, %u nodes in %u scripts", scene.unit, scene.cine, unsigned(g_stepCount), unsigned(g_graphCount));
        // A trigger can be gone because the try used it up.
        return otherwise == Result::used && g_refused == scene ? Result::absent : otherwise;
    }
    if (g_choice != 3 && !FileIsThere(scene)) return Result::loading;
    if (const int thing = Lacks(scene)) {
        Log("own script: she lacks thing %d, which scene %u:%u puts in her hands", thing, scene.unit, scene.cine);
        LetGo();
        return Result::absent;
    }
    const Step& s = g_steps[best];
    NoteOnce(best);
    Log("own script: event %u of node %u, object %u, %.0f away, is fired for scene %u:%u, %u steps before it, %u of them only once", s.pin, s.index, ObjectOf(s.node), double(bestAway), scene.unit, scene.cine, s.depth, unsigned(g_onceCount));
    // What a player does to an object comes with that player.
    const uint32_t lara = InstanceId(LaraInstance());
    fn::SendOutput(s.node, s.pin, &lara, kNumber);
    g_firedAt = GetTickCount();
    g_waits = true;
    return Result::fired;
}
bool Waits() { return g_waits; }
void Asked(SceneKey scene) { if (scene == g_refused) g_refused = {}; if (g_waits && scene == g_scene) { g_waits = false; LetGo(); } }
bool Refused(uint32_t now) {
    if (!g_waits || now - g_firedAt < kAnswerMs) return false;
    g_waits = false;
    g_refused = g_scene;
    LetGo();
    size_t back = 0;
    for (size_t i = 0; i < g_onceCount; ++i) {
        const uint32_t node = g_once[i].node;
        if (g_once[i].used || !OnceUsed(node)) continue;
        SendOnce(node, 2);  // the input that makes it unused again
        ++back;
    }
    Log("own script: it did not ask for scene %u:%u, %u nodes may be used again", g_scene.unit, g_scene.cine, unsigned(back));
    return true;
}
void Forget() { g_waits = false; g_onceCount = 0; LetGo(); }

#ifdef TRCOOP_AUTOTEST
void Choose(int how) { g_choice = how; }
#endif

}  // namespace own_script

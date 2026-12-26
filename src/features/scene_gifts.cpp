#include "features/scene_gifts.h"

#include "core/gifts.h"
#include "engine/engine.h"
#include "features/script_nodes.h"
#include "platform/log.h"

namespace scene_gifts {
namespace {

using namespace engine;
using coop::GiftEvent;
using coop::NodeKey;

enum class Kind { amount, objective };  // the game's awards are worth no experience
constexpr int kFired = 2;          // a node's message
constexpr uint32_t kGives = 1;     // among the inputs of a node with an amount
// These two go into saves. The game's own numbers are of the kinds 0 to 6.
constexpr int8_t kNodeMark = 0x5c, kObjectiveMark = 0x5d;

coop::SceneGifts g_gifts;
coop::World* g_world;
const coop::Peers* g_peers;
DWORD g_thread;
#ifdef TRCOOP_AUTOTEST
int g_heard;
NodeKey g_heardKey;
#endif

uintptr_t Growth() { const uintptr_t player = LaraPlayer(); return player ? player + 0x2354 : 0; }
uint32_t& Total(uintptr_t growth) { return *reinterpret_cast<uint32_t*>(growth + 0xc); }

uintptr_t Numbers() { return Get<uint32_t>(Get<uint32_t>(Base() + at::kLastingValues)); }
LastingName NameOf(const NodeKey& key) {
    if (key.flags == coop::kObjectiveFlags) return {key.owner, 0, 0, kObjectiveMark, {}};
    return {key.owner, uint32_t(key.index) << 16 | key.print, 0, kNodeMark, {}};
}
int MarkOf(const NodeKey& key) { return fn::LastingNumber(Numbers(), NameOf(key), 0); }
void SetMark(const NodeKey& key, int mark) { fn::SetLastingNumber(Numbers(), NameOf(key), mark); }

void Tell(uint32_t script, const NodeKey& key, int gain) {
    const uint32_t now = GetTickCount();
    coop::SceneKey scenes[coop::SceneGifts::kScenes];
    size_t follows = 0;
    AnyUnit([&](uintptr_t at) {
        const uint32_t unit = Get<uint32_t>(at);
        if (fn::PlacementOf(int(unit), int(script))) follows = g_gifts.Follows(unit, now, scenes);
        return follows != 0;
    });
    Log("scenes: script %u gave %d experience, node %u of %u, %s", script, gain, key.index, key.owner, follows ? "for a scene" : "for no scene");
    if (!follows || !g_world || !g_peers) return;
    for (size_t i = 0; i < follows; ++i) {
        coop::EventMessage m{};
        m.type = coop::EventType::gift;
        m.gift = {scenes[i].unit, scenes[i].cine, key, uint32_t(gain)};
        g_world->SendToAll(*g_peers, m);
    }
}

template<class Run> void Give(Kind kind, void* self, int message, Run run) {
    const uintptr_t node = reinterpret_cast<uintptr_t>(self), growth = Growth();
    if (message != kFired || !growth || !Numbers() || GetCurrentThreadId() != g_thread) { run(); return; }
    NodeKey place{};
    const bool ofLevel = script_nodes::KeyOf(node, place) && (place.flags & script_nodes::kOfLevel);
    NodeKey key = place;
    // Several nodes can complete the same objective.
    if (kind == Kind::objective) key = {Get<uint32_t>(node + 0x1c), coop::kObjectiveFlags, 0, 0, 0};
    else if (!ofLevel) { run(); return; }

    const int before = int(Total(growth));
    int gain;
    if (kind == Kind::amount) {
        // Lowered before the call, so that the line on the screen and a save the node asks for are right.
        auto& amount = *reinterpret_cast<int*>(node + 0x30);
        const int own = amount, given = (Get<uint32_t>(node + 0x14) & kGives) ? coop::GivenBefore(MarkOf(key), own) : 0;
        amount = own - given;
        run();
        amount = own;
        gain = int(Total(growth)) - before + given;
    } else {
        run();
        gain = int(Total(growth)) - before;
        if (gain > 0) Total(growth) -= uint32_t(coop::GivenBefore(MarkOf(key), gain));
    }
    if (gain <= 0) return;  // an objective only begun
    SetMark(key, coop::kGivenByScript);
    if (ofLevel) Tell(place.owner, key, gain);
}
void __fastcall OnAmount(void* self, void*, int message, void* data) { Give(Kind::amount, self, message, [&] { fn::RunGiveAmount(self, message, data); }); }
void __fastcall OnObjective(void* self, void*, int message, void* data) { Give(Kind::objective, self, message, [&] { fn::RunObjective(self, message, data); }); }

struct Slot { uint32_t slot, original; void* replacement; };
const Slot kSlots[] = {
    {slot::kGiveAmount, fn::RunGiveAmount.rva, reinterpret_cast<void*>(&OnAmount)},
    {slot::kObjective, fn::RunObjective.rva, reinterpret_cast<void*>(&OnObjective)},
};

}  // namespace

bool Matches(const uint8_t* base) {
    const Signature signatures[] = {
        {fn::RunGiveAmount.rva, "\x55\x8b\xec\x8b\x45\x08\x56\x8b\xf1\x85\xc0\x0f\x84\x9e", 14},
        {fn::RunObjective.rva, "\x55\x8b\xec\x8b\x45\x08\x83\xec\x14\x57\x8b\xf9\x85\xc0", 14},
        {fn::AddExperience.rva, "\x55\x8b\xec\x83\xec\x40\x8a\x45\x1c\x53\x56\x8b\xd9\x33", 14},
        {fn::LastingNumber.rva, "\x55\x8b\xec\x83\xec\x08\x56\x57\x8d\x45\x08\x8b\xf9\x50\x8d\x45\xf8\x50\xe8\x09\xa5", 21},
        {fn::SetLastingNumber.rva, "\x55\x8b\xec\x83\xec\x08\x56\x57\x8d\x45\x08\x8b\xf9\x50\x8d\x45\xf8\x50\xe8\x99\x1a", 21},
    };
    if (!SameBytes(base, signatures)) return false;
    for (const Slot& s : kSlots)
        if (*reinterpret_cast<const uintptr_t*>(base + s.slot) != reinterpret_cast<uintptr_t>(base + s.original)) return false;
    return true;
}
bool Install() {
    for (const Slot& s : kSlots) if (!SwapSlot(s.slot, s.original, s.replacement)) return false;
    return true;
}

void Update(coop::World& world, const coop::Peers& peers, const Now& now) {
    const uint32_t tick = GetTickCount();
    g_world = &world;
    g_peers = &peers;
    g_thread = GetCurrentThreadId();
    g_gifts.Acts(now.acted, tick);
    g_gifts.Shows(now.shown);
    const uintptr_t growth = now.playing ? Growth() : 0;
    if (!growth || !Numbers()) return;
    GiftEvent gift;
    while (g_gifts.Due(tick, gift)) {
        const bool pays = coop::MayPay(MarkOf(gift.node));
        Log("scenes: %u experience for scene %u:%u, %s", gift.amount, gift.unit, gift.cine, pays ? "paid" : "had before");
        if (!pays) continue;
        // The game keeps the source's name for later.
        fn::AddExperience(growth, gift.amount, false, nullptr, "a friend's scene", false, false, -1.f, -1.f, -1);
        SetMark(gift.node, int(gift.amount));
    }
}
void Completed(coop::SceneKey scene) { g_gifts.Completed(scene, GetTickCount()); }
void OwnScript(coop::SceneKey scene) { g_gifts.OwnScript(scene); }
void Receive(const GiftEvent& gift) {
    g_gifts.Hear(gift, GetTickCount());
#ifdef TRCOOP_AUTOTEST
    ++g_heard;
    g_heardKey = gift.node;
#endif
}
void Reset() { g_gifts.Reset(); }

#ifdef TRCOOP_AUTOTEST
int Heard() { return g_heard; }
int Mark() { return g_heard && Numbers() ? MarkOf(g_heardKey) : 0; }
void Unmark() { if (g_heard && Numbers()) SetMark(g_heardKey, 0); }
int Experience() { const uintptr_t growth = Growth(); return growth ? int(Total(growth)) : 0; }
#endif

}  // namespace scene_gifts

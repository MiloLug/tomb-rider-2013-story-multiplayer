#include "features/scene_looks.h"

#include <string.h>

#include "engine/engine.h"
#include "features/forced_scene.h"
#include "features/scene_models.h"
#include "platform/log.h"

namespace scene_looks {
namespace {

using namespace engine;
using coop::LookEntry;

struct Lent {
    uint64_t handle;  // of the instance; 0: free
    uint32_t at;      // address of its mask
    coop::LookLoan loan;
} g_lent[coop::kLookMax];

coop::LooksEvent g_heard, g_shown, g_sent;  // g_shown: of the scene that runs here
uint32_t g_noted;  // a bit per entry of g_shown that was found not to fit

uintptr_t Drawable(uintptr_t instance) { return Base() + 0xc825d0 + Get<uint32_t>(instance + 0x50) * 0x110; }
// The mask that counts for drawing: a script can put one in place of the mesh's own.
uintptr_t MaskOf(uintptr_t instance) {
    const uint32_t index = Get<uint32_t>(instance + 0x50);
    if (index >= kInstanceMax || !Get<uint32_t>(instance + 0x54)) return 0;
    const uintptr_t drawable = Drawable(instance);
    return Get<uint8_t>(drawable + 0x4c) ? drawable + 0x50 : Base() + 0xdd6490 + index * 0x40 + 0x20;
}
bool ReadLook(uintptr_t instance, int id, LookEntry& out) {
    const uintptr_t mask = instance ? MaskOf(instance) : 0;
    const int object = Get<int>(Get<uint32_t>(instance + 0x40) + 0xc);
    const int model = Get<int8_t>(Base() + 0xdd6490 + Get<uint32_t>(instance + 0x50) * 0x40 + 0x15);
    if (!mask || object <= 0 || object > 0xffff || model < 0) return false;
    out = {uint32_t(id), uint16_t(object), uint16_t(model), Get<uint64_t>(mask)};
    return true;
}
// For a section of a prop the engine writes the mesh's own mask into the save, where a lent one would stay.
bool SavesMask(uintptr_t instance) {
    const uintptr_t data = Get<uint32_t>(instance + 0xa8), extra = data ? Get<uint32_t>(data + 0x14) : 0;
    return extra && Get<uint32_t>(extra + 0x4c) == 0xf0012345 && !Get<uint8_t>(Drawable(instance) + 0x4c);
}
// The actor of the scene, or before its first frame the object that will be it. Not Lara and what she holds.
uintptr_t ActorOf(uintptr_t handler, int index, int* id) {
    *id = Get<int>(Get<uint32_t>(handler + 0x68) + uint32_t(index) * 0xc0);
    if (*id < 0) return 0;
    const uintptr_t playing = scene_models::Playing(handler, index);
    return playing ? playing : FindInstance(uint32_t(*id));
}

void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey key, bool again) {
    const uintptr_t handler = forced::Current(key);
    if (!handler || !Get<uint8_t>(handler + 0xf8)) return;
    coop::LooksEvent now{};
    now.unit = key.unit;
    now.cine = key.cine;
    for (int i = 0, id; i < Get<int>(handler + 0x64) && now.count < coop::kLookMax; ++i)
        if (const uintptr_t actor = ActorOf(handler, i, &id); actor && ReadLook(actor, id, now.entries[now.count])) ++now.count;
    if (!now.count || (!again && !memcmp(&now, &g_sent, sizeof now))) return;
    g_sent = now;
    coop::EventMessage m{};
    m.type = coop::EventType::looks;
    m.looks = now;
    world.SendToAll(peers, m);
}

void Lend(uintptr_t instance, const LookEntry& theirs) {
    const uint64_t handle = Get<uint64_t>(instance + 0xc8);
    const uint32_t at = uint32_t(MaskOf(instance));
    Lent* use = nullptr;
    for (auto& l : g_lent) if (l.handle == handle && l.at == at) use = &l;
    for (auto& l : g_lent) if (!use && !l.handle) use = &l;
    if (!use) return;
    if (!use->handle) *use = {handle, at, {}};
    uint64_t& mask = *reinterpret_cast<uint64_t*>(uintptr_t(at));
    if (mask == theirs.hidden) return;
    Log("scenes: actor %u hides draw groups %016llx as the acting player sees it, was %016llx", theirs.id, theirs.hidden, mask);
    mask = use->loan.Lend(mask, theirs.hidden);
}
void ReturnAll() {
    for (auto& l : g_lent) {
        if (!l.handle) continue;
        const uint32_t slot = uint32_t(l.handle);
        if (l.loan.lent() && slot < kInstanceMax && Get<uint64_t>(Base() + kInstancePool + slot * kInstanceStride + 0xc8) == l.handle) {
            uint64_t& mask = *reinterpret_cast<uint64_t*>(uintptr_t(l.at));
            mask = l.loan.Own(mask);
            Log("scenes: the actor in slot %u hides its own draw groups %016llx again", slot, mask);
        }
        l = {};
    }
}
void Show(uintptr_t handler) {
    for (int i = 0, id; i < Get<int>(handler + 0x64) && i < 32; ++i) {
        const uintptr_t actor = ActorOf(handler, i, &id);
        for (uint32_t k = 0; id >= 0 && k < g_shown.count; ++k) {
            const LookEntry& theirs = g_shown.entries[k];
            if (theirs.id != uint32_t(id)) continue;
            LookEntry own;
            const char* why = !actor || !ReadLook(actor, id, own) ? "not here"
                              : own.object != theirs.object || own.model != theirs.model ? "another mesh here"
                              : own.hidden != theirs.hidden && SavesMask(actor) ? "a prop the save remembers" : nullptr;
            if (!why) Lend(actor, theirs);
            else if (!(g_noted >> k & 1) && !Get<uint8_t>(handler + 0x38)) {
                g_noted |= 1u << k;
                Log("scenes: actor %d keeps its look, it is %s", id, why);
            }
        }
    }
}

}  // namespace

void Receive(const coop::LooksEvent& looks) {
    g_heard = looks;
}
void ForgetFriends() { g_heard = {}; }
void GiveBack() {
    ReturnAll();
    g_shown = {};
}

void Update(coop::World& world, const coop::Peers& peers, const coop::SceneKey* acted, bool again) {
    if (acted) Send(world, peers, *acted, again);
    else g_sent = {};
    if (g_heard.count && forced::Playing({g_heard.unit, g_heard.cine}) && memcmp(&g_shown, &g_heard, sizeof g_heard)) {
        g_shown = g_heard;
        g_noted = 0;
    }
    const uintptr_t handler = g_shown.count ? forced::Playing({g_shown.unit, g_shown.cine}) : 0;
    if (handler) Show(handler);
    else GiveBack();
}

#ifdef TRCOOP_AUTOTEST
int Lent() {
    int lent = 0;
    for (const auto& l : g_lent) lent += l.handle && l.loan.lent();
    return lent;
}
#endif

}  // namespace scene_looks

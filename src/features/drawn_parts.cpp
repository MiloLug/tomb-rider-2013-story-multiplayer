#include "features/drawn_parts.h"

#include "engine/engine.h"
#include "features/visual.h"

namespace drawn_parts {
namespace {

using namespace engine;

struct Loan { uint64_t handle; uintptr_t drawable; uint64_t hidden; Whose whose; } g_loans[256];  // handle 0: free
size_t g_used;  // one past the last that is not free
visual::DrawTable g_draws;

uint64_t& Mask(uintptr_t instance) { return *reinterpret_cast<uint64_t*>(MeshEntry(instance) + 0x20); }

template<class Draw> auto Without(void* drawable, Draw draw) {
    uint64_t* mask = nullptr;
    uint64_t own = 0;
    for (size_t i = 0; i < g_used; ++i) {
        const Loan& l = g_loans[i];
        if (!l.handle || l.drawable != reinterpret_cast<uintptr_t>(drawable)) continue;
        if (const uintptr_t instance = InstanceOf(l.handle)) { mask = &Mask(instance); own = *mask; *mask = l.hidden; break; }
    }
    struct Back { uint64_t *mask, own; ~Back() { if (mask) *mask = own; } } const back{mask, own};
    return draw();
}
bool __thiscall Before(void* drawable, void* matrix, void* info) { return Without(drawable, [&] { return fn::PrepareDraw(drawable, matrix, info); }); }
void __thiscall Draw(void* drawable, void* matrix, void* info) { Without(drawable, [&] { visual::EngineDraw(drawable, matrix, info); }); }

Loan* Of(uintptr_t instance) {
    const uint64_t handle = PoolKey(instance);
    for (size_t i = 0; i < g_used; ++i) if (g_loans[i].handle && g_loans[i].handle == handle) return &g_loans[i];
    return nullptr;
}
void End(Loan& l) {
    if (InstanceOf(l.handle)) g_draws.Remove(l.drawable);
    l = {};
    while (g_used && !g_loans[g_used - 1].handle) --g_used;
}

}  // namespace

bool Lend(Whose whose, uintptr_t instance, uint64_t hidden) {
    Loan* use = Of(instance);
    if (!use) {
        if (Own(instance) == hidden) return false;
        for (Loan& l : g_loans) if (!use && (!l.handle || !InstanceOf(l.handle))) use = &l;
        if (!use || !g_draws.Install(instance, &Before, &Draw)) return false;
        *use = {PoolKey(instance), fn::DrawablePart(instance), Own(instance), whose};
        if (const size_t end = size_t(use - g_loans) + 1; end > g_used) g_used = end;
    }
    if (use->hidden == hidden) return false;
    use->hidden = hidden;
    return true;
}
void GiveBack(uintptr_t instance) { if (Loan* l = Of(instance)) End(*l); }
void GiveBackAll(Whose whose) { for (Loan& l : g_loans) if (l.handle && l.whose == whose) End(l); }
uint64_t Own(uintptr_t instance) { return Mask(instance); }
uint64_t Hidden(uintptr_t instance) {
    const Loan* l = instance ? Of(instance) : nullptr;
    return l && g_draws.On(l->drawable) ? l->hidden : instance ? Own(instance) : 0;
}
bool Lends(uintptr_t instance) { const Loan* l = Of(instance); return l && g_draws.On(l->drawable); }
int Lent(Whose whose) {
    int lent = 0;
    for (const Loan& l : g_loans) lent += l.handle && l.whose == whose;
    return lent;
}

}  // namespace drawn_parts

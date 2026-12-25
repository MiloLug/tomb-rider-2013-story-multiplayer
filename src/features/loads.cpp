#include "features/loads.h"

#include "engine/engine.h"
#include "platform/log.h"

namespace loads {

using namespace engine;

static Book* g_books;
static uint32_t g_changes;

uint32_t Object(uint32_t id) { return uint32_t(Function<uintptr_t (__cdecl*)(int)>(0x1c8f80)(int(id))); }

uint32_t MeshOf(uint32_t id, int model) {
    constexpr uint32_t kRenderMesh = 0x96f804;
    const uint32_t object = Object(id);
    if (!object || model < 0 || model >= Get<int16_t>(object + 0x2e)) return 0;
    const uint32_t mesh = Get<uint32_t>(Get<uint32_t>(Get<uint32_t>(object + 0x34) + uint32_t(model) * 4) + 0x68);
    return mesh && Get<uint32_t>(mesh) == Base() + kRenderMesh ? mesh : 0;
}

Book::Book(const char* what, bool meshes, uint32_t mb) : what_(what), meshes_(meshes), mb_(mb), next_(g_books) { g_books = this; }

uint32_t PendingMb() {
    uint32_t mb = 0;
    for (const Book* book = g_books; book; book = book->next_) mb += book->Pending() * book->mb_;
    return mb;
}
uint32_t Changes() { return g_changes; }

void Book::Ask(uint32_t object, uint32_t now) {
    if (!object || !Want(object, now)) return;
    Log("%s: loading object %u", what_, object);
    Function<bool (__cdecl*)(int)>(0x1cfae0)(int(object));  // counted, also when Lara has it herself
}

void Book::Follow(uint32_t now) {
    for (size_t i = 0; i < size(); ++i) {
        const Entry entry = at(i);
        const bool loaded = (meshes_ ? MeshOf(entry.object) : Object(entry.object)) != 0;
        if (loaded != entry.ready) {
            Log("%s: object %u %s", what_, entry.object, loaded ? "is there" : "is gone");
            ++g_changes;
        }
        Loaded(entry.object, loaded, now);
    }
    while (const uint32_t object = TakeUnwanted(now)) {
        Log("%s: object %u is not worn any more", what_, object);
        Function<void (__cdecl*)(int)>(0x1d55e0)(int(object));
    }
}

}  // namespace loads

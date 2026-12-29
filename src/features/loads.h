#pragma once
#include <stdint.h>
#include "core/costume.h"

// Objects of the game that the mod loads for friends' models. For the game thread.
namespace loads {

uint32_t Object(uint32_t id);                // of the loaded object; 0 when it is not there. id: see engine::KnownObject
uint32_t MeshOf(uint32_t id, int model = 0);  // 0 while it is not loaded
uint32_t JointsOf(uint32_t id);               // of its first model: 1 for a stiff thing, 0 while it is not loaded

struct Book : costume::Wardrobe {
    // meshes: an object is ready once its first model has a mesh. mb: what a load may take of the address space.
    Book(const char* what, bool meshes, uint32_t mb);
    void Ask(uint32_t object, uint32_t now);  // every frame it is needed; it is unloaded a while after the last time
    void Follow(uint32_t now);                // every frame
private:
    friend uint32_t PendingMb();
    const char* what_;
    const bool meshes_;
    const uint32_t mb_;
    Book* const next_;
};
// Of all books together:
uint32_t PendingMb();  // what the loads still running may take
uint32_t Changes();    // grows when something came or went
#ifdef TRCOOP_AUTOTEST
void Keep(uint32_t ms);  // how long an object stays after the last time it was asked for
#endif

}  // namespace loads

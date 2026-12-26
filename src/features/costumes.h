#pragma once
#include <stdint.h>
#include "core/costume.h"
#include "core/scene.h"

// Costumes: what the local Lara wears, and the meshes of what the friends' ones wear, loaded beside hers.
// For the thread the game updates on; on another one nothing happens.
namespace costumes {

bool Matches(const uint8_t* base);
// False while it cannot be told, also while she looks as a friend's Lara for a scene; out is then unchanged.
bool Own(coop::CostumeEvent& out);
uintptr_t Thing();       // the instance that carries the mesh the local Lara is drawn with, 0 for none
uint32_t WornObject(bool* sceneVersion);  // the object of that mesh; 0 while she changes
bool Current(coop::Outfit& out);          // what the game's manager says; also true once it is ordered and not there yet
// The object that holds the mesh of exactly this outfit, state and version of Lara's; 0: there is none.
uint32_t ObjectFor(const coop::Outfit& outfit);
// Puts it on. Its object and the one worn now have to be loaded and held: then all of it happens in this call, and no
// request of a script can come between.
bool PutOn(const coop::Outfit& outfit);
struct Worn { uint32_t object, mesh; };
// What the model of the friend in this slot is to wear now, by what that friend told. False: nothing is loaded for it yet.
// Call it every frame while there is such a friend: a costume nobody asks for is unloaded after a while.
bool For(int slot, uint64_t peer, const coop::CostumeEvent& told, uint32_t now, Worn& out);
void Keep(uint32_t object, uint32_t now);  // a model still stands in it
bool HasRoom(uint32_t now, uint32_t mb = costume::kStandardRoomMb);  // of address space, for the smaller things friends have
void Tick(uint32_t now);
void SetThread();                          // call from the Steam tick

#ifdef TRCOOP_AUTOTEST
uint32_t ObjectOf(int outfit, int state);  // 0: no such costume here
bool Change(int outfit, int state);        // of the local Lara, as at a camp
void Deny(int outfit);                     // as if it was not owned; -1 for none
void Room(uint32_t mb);                    // as if so much address space was free; 0 for the real one
uint32_t Free();
bool Drawn();                              // the local Lara is drawn in the mesh of what the manager says
int Loaded();
int InGame();                              // costumes whose object the game has loaded, for whomever
uint32_t ObjectWith(uint32_t mesh);        // the loaded costume this mesh is from; 0 for none
#endif

}  // namespace costumes

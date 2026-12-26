#pragma once
#include <stdint.h>
#include "core/scene.h"
#include "core/snapshot.h"
#include "core/world.h"
#include "features/scenes.h"

// What the game tests share: where Lara stands, the test's enemy, the level's scene and the simulated friend.
namespace stage {

constexpr uint32_t kMirror = 5001;  // the friend's copy of the test's enemy
constexpr uint32_t kHuman = 300;

extern uint32_t now;     // the test's clock: it stands still while the game is not drawn
extern float lara[3];
extern uint32_t target;  // id of the test's enemy, 0 for none
extern uint32_t unit;    // the level she plays in; ~0 before PickScene finds it

bool Clock(uint32_t ticks, uint32_t* waited);  // false: skip this tick. waited: ms the game was away until now, else 0
bool FindLara();                               // reads where she is; false outside play
void KeepAlive();
void GoHome();       // back to where the save put her, unless a scene runs or waits
void ForgetHome();   // after a death
void ForgetLevel();  // after a level change: home and the scenes
void FromHome(float x, float y, float out[3]);

int Hp(uint32_t id);
uint32_t ObjectOf(uint32_t id);
bool PlaceOf(uint32_t id, float at[3]);
void PickTarget();   // the nearest enemy
bool PutMirror();    // gives the friend the test's enemy, picked or made; false until it is there

bool PickScene();    // finds the level and its scenes; false while it has none
bool LevelGone();    // she has walked on, and the game has dropped that level: no ground is left around home
extern uint32_t sceneCount;
void AskFor(uint32_t cine, scenes::How how = scenes::How::noScript);  // the scene alone, whatever pieces are shown; see scenery::Play
void Tell(coop::ScenePhase phase, uint32_t cine);      // the friend about a scene this level does not have
void PlaceFriend(float x, float y);                    // from Lara
// The friend about a scene, with the pieces it has for it. at: where it acts, by default on Lara's place.
void FriendScene(coop::ScenePhase phase, coop::SceneKey key, const float* at = nullptr, bool locked = false);

}  // namespace stage

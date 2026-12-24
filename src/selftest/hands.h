#pragma once
#include <stdint.h>

// Lara's controls and the camera for a test, through the game's own controller objects. All angles in degrees.
namespace hands {

constexpr float kDegrees = 57.29578f;
float Wrap(float degrees);                                    // -180 to 180
float Distance(const float a[3], const float b[3], int axes = 3);

void Walk(float x, float y);                                  // direction in the world; 0, 0 stands
void Hold(int action, bool down);
void TurnCamera(float side, float up);                        // -1 to 1
bool CameraPlace(float at[3]);
float CameraYaw(const float lara[3]);                         // of the way it looks: from its place to her
bool CameraLook(float* yaw, float* pitch);                    // of the middle of the picture
// Turns the camera there; true once it looks within `within` degrees of it. Call every tick until then.
bool TurnCameraTo(float yaw, float pitch, float within, uint32_t now);
void LetGo();                                                 // everything, the camera too
bool Busy();                                                  // walks, holds or turns something
bool OwnInput();                                              // the player's own device is the one in charge

}  // namespace hands

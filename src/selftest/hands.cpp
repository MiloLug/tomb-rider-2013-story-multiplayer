#include "selftest/hands.h"

#include <math.h>

#include "engine/engine.h"
#include "engine/input.h"

namespace hands {
namespace {

using namespace engine;

constexpr int kMoveRates[] = {205, 206};             // on foot, in the air
constexpr int kMoveDirections[] = {208, 211, 215};  // on foot, on a ledge, in the air
constexpr int kCameraSide = 34, kCameraUp = 33;
constexpr int kHeldMax = 8;
constexpr float kAimStep = 6;  // degrees a tick

bool g_walking, g_taken, g_cameraOn;
int g_held[kHeldMax], g_heldCount;

void TakeOrGive() {
    const bool wanted = g_walking || g_cameraOn || g_heldCount;
    if (wanted != g_taken) TakeControls(Controller(), wanted);
    g_taken = wanted;
}
uintptr_t CameraComponent() {
    const uintptr_t manager = Get<uint32_t>(Base() + 0xed5a10);
    return manager ? Function<uintptr_t (__thiscall*)(uintptr_t, uint32_t)>(0xfe060)(manager, 0) : 0;
}

// A raised weapon and scenes have a camera of their own; the other one stands still meanwhile.
uintptr_t DrawnCamera() {
    const uintptr_t component = CameraComponent();
    return component ? component + (Get<uint8_t>(component + 0xc91) ? 0x4c0 : 0x10) : 0;
}

}  // namespace

float Wrap(float degrees) { return degrees - 360.f * floorf((degrees + 180.f) / 360.f); }
float Distance(const float a[3], const float b[3], int axes) {
    float sum = 0;
    for (int i = 0; i < axes; ++i) sum += (a[i] - b[i]) * (a[i] - b[i]);
    return sqrtf(sum);
}

void Walk(float x, float y) {
    const bool on = x != 0 || y != 0;
    if (!on && !g_walking) return;
    const uintptr_t c = Controller();
    if (on) { g_walking = true; TakeOrGive(); }
    for (const int rate : kMoveRates) SetAnalog(c, rate, on ? 1.f : 0.f);
    for (const int direction : kMoveDirections) {
        SetAnalog(c, direction, on ? 1.f : 0.f);
        SetDirection(c, direction, {x, y, 0, 0});
    }
    if (!on) { g_walking = false; TakeOrGive(); }
}

void Hold(int action, bool down) {
    int at = 0;
    while (at < g_heldCount && g_held[at] != action) ++at;
    if (at == g_heldCount && (!down || g_heldCount == kHeldMax)) return;
    if (down && at == g_heldCount) { g_held[g_heldCount++] = action; TakeOrGive(); }
    SetAnalog(Controller(), action, down ? 1.f : 0.f);
    SetPressed(Controller(), action, down);
    if (!down) { g_held[at] = g_held[--g_heldCount]; TakeOrGive(); }
}

void TurnCamera(float side, float up) {
    const bool on = side != 0 || up != 0;
    if (!on && !g_cameraOn) return;
    if (on) { g_cameraOn = true; TakeOrGive(); }
    SetAnalog(Controller(), kCameraSide, side);
    SetAnalog(Controller(), kCameraUp, up);
    if (!on) { g_cameraOn = false; TakeOrGive(); }
}

bool CameraPlace(float at[3]) {
    const uintptr_t camera = DrawnCamera();
    Vector v;
    if (!camera || !Read(camera + 0x80, v)) return false;
    at[0] = v.x; at[1] = v.y; at[2] = v.z;
    return true;
}

float CameraYaw(const float lara[3]) {
    float at[3]{};
    CameraPlace(at);
    return atan2f(lara[1] - at[1], lara[0] - at[0]) * kDegrees;
}

bool CameraLook(float* yaw, float* pitch) {
    const uintptr_t camera = DrawnCamera();
    Vector forward;
    if (!camera || !Read(camera + 0x20, forward)) return false;
    *yaw = atan2f(forward.y, forward.x) * kDegrees;
    *pitch = atan2f(forward.z, sqrtf(forward.x * forward.x + forward.y * forward.y)) * kDegrees;
    return true;
}

namespace {
// Which input makes the angle grow is not known beforehand, and the camera takes a moment to answer.
struct Axis {
    float sign = 1, before = 0;
    uint32_t comparedAt = 0;
    float Input(float off, uint32_t now) {
        const float size = fabsf(off);
        if (now - comparedAt > 600) { before = size; comparedAt = now; }
        else if (now - comparedAt > 300) {
            if (size > before + 1.5f) sign = -sign;
            before = size;
            comparedAt = now;
        }
        return copysignf(fminf(1.f, .1f + size / 40.f), off) * sign;
    }
};
// The camera of a raised weapon does not answer the actions above, so its angles are set.
bool TurnAimCamera(float offSide, float offUp) {
    const uintptr_t camera = CameraComponent();
    const uintptr_t aim = camera ? Function<uintptr_t (__thiscall*)(uintptr_t)>(0xfe4d0)(camera) : 0;
    if (!aim || aim != Function<uintptr_t (__thiscall*)(uintptr_t)>(0xfe5e0)(camera)) return false;
    void* c = reinterpret_cast<void*>(aim);
    const float yaw = Function<float (__thiscall*)(void*)>(0x5188c0)(c), pitch = Function<float (__thiscall*)(void*)>(0x5187e0)(c);
    const auto step = [](float off) { return fmaxf(-kAimStep, fminf(kAimStep, off * .5f)) / kDegrees; };
    Function<void (__thiscall*)(void*, float, float, int)>(0x523940)(c, yaw + step(offSide), 0, 0);
    Function<void (__thiscall*)(void*, float, float, int)>(0x523740)(c, pitch - step(offUp), 0, 0);  // grows downwards
    return true;
}
}  // namespace

bool TurnCameraTo(float yaw, float pitch, float within, uint32_t now) {
    static Axis side, up;
    float atYaw, atPitch;
    if (!CameraLook(&atYaw, &atPitch)) return false;
    const float offSide = Wrap(yaw - atYaw), offUp = pitch - atPitch;
    const bool sideDone = fabsf(offSide) < within, upDone = fabsf(offUp) < within;
    if (TurnAimCamera(offSide, offUp)) TurnCamera(0, 0);
    else TurnCamera(sideDone ? 0.f : side.Input(offSide, now), upDone ? 0.f : up.Input(offUp, now));
    return sideDone && upDone;
}

void LetGo() {
    if (!Controller()) { g_walking = g_taken = g_cameraOn = false; g_heldCount = 0; return; }
    while (g_heldCount) Hold(g_held[0], false);
    Walk(0, 0);
    TurnCamera(0, 0);
}

bool Busy() { return g_walking || g_cameraOn || g_heldCount; }
bool OwnInput() { return Get<uint8_t>(Controller() + 0x18 + kOwnDevice) && !Get<uint8_t>(Controller() + 0x18 + kNetworkSource); }

}  // namespace hands

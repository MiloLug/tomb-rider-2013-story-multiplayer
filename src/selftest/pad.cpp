#include "selftest/pad.h"

#include "engine/engine.h"

namespace pad {
namespace {

using namespace engine;

bool g_in;
float g_strength[2];

int __fastcall Motors(void* self, void*) { return g_in ? 2 : fn::PadMotors(self); }
int __fastcall MotorKind(void* self, void*, int motor) {
    constexpr int kAnyStrength = 2;
    return g_in ? kAnyStrength : fn::PadMotorKind(self, motor);
}
void __fastcall SetMotor(void* self, void*, int motor, float strength) {
    if (motor == 0 || motor == 1) g_strength[motor] = strength;
    if (!g_in) fn::SetPadMotor(self, motor, strength);
}

}  // namespace

bool Plug(bool in) {
    if (in == g_in) return true;
    static bool installed;
    if (!installed)
        installed = SwapSlot(slot::kPadMotors, fn::PadMotors.rva, reinterpret_cast<void*>(&Motors)) &&
                    SwapSlot(slot::kPadMotorKind, fn::PadMotorKind.rva, reinterpret_cast<void*>(&MotorKind)) &&
                    SwapSlot(slot::kSetPadMotor, fn::SetPadMotor.rva, reinterpret_cast<void*>(&SetMotor));
    static bool setting;
    bool& vibration = *reinterpret_cast<bool*>(Base() + at::kVibration);
    if (!installed) return false;
    if (in) { setting = vibration; vibration = true; } else vibration = setting;
    g_in = in;
    g_strength[0] = g_strength[1] = 0;
    return true;
}
void Shake() {
    float* motor = reinterpret_cast<float*>(Base() + at::kRumble);  // seconds left of two motors, then their strengths
    motor[0] = 3;
    motor[2] = .5f;
}
float Strength() { return g_strength[0] > g_strength[1] ? g_strength[0] : g_strength[1]; }

}  // namespace pad

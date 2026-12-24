#include <math.h>
#include <stdio.h>
#include "core/scene_fit.h"

using namespace fit;
static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

constexpr int kCount = 100;
static ModelJoint model[kCount];
static SceneJoint joints[kCount];

// Made for this model, in another order. Every bone rests turned by a quarter about z: (x, y, z) of the model is (y, -x, z).
static void Animate() {
    for (int i = 0; i < kCount; ++i) {
        const float x = float(i % 7), y = float(i % 5), z = float(i % 3);
        model[i] = {1000 + i, i > 1 ? 1000 + i / 2 : -1, {x, y, z}};
        joints[kCount - 1 - i] = {1000 + i, {y, -x, z}, {0, 1, 0, -1, 0, 0, 0, 0, 1}};
    }
}
static SceneJoint& Joint(int i) { return joints[kCount - 1 - i]; }
static int Off() { return CountOff(joints, kCount, model, kCount); }

int main() {
    Animate();
    CHECK(Off() == 0);

    // Another man's face: what does not fit moves onto the model's own places, the rest stays.
    for (int i = 40; i < kCount; ++i) { model[i].place[0] += 2; model[i].place[2] -= 1; }
    CHECK(Off() == kCount - 40 && Off() > kLimit);
    static float by[kCount][3];
    Offsets(joints, kCount, model, kCount, by);
    for (int i = 0; i < kCount; ++i)
        for (int k = 0; k < 3; ++k) {
            const float want = i < 40 ? 0.f : k == 0 ? 0.f : k == 1 ? -2.f : -1.f;  // in the scene's turned axes
            CHECK(fabsf(by[kCount - 1 - i][k] - want) < 1e-4f);
            Joint(i).place[k] += by[kCount - 1 - i][k];
        }
    CHECK(Off() == 0);

    // Neither a joint the scene carries far away, nor no number, nor the root and what hangs on it, nor a joint only one has.
    Animate();
    Joint(20).place[0] += 60;
    Joint(21).place[0] = NAN;
    Joint(0).place[0] += 5;
    Joint(1).place[0] += 5;
    Joint(99).bone = 5;
    Joint(99).place[0] += 5;
    CHECK(Off() == 0);
    Joint(22).place[0] += .4f;
    CHECK(Off() == 0);
    Joint(22).place[0] += .2f;
    CHECK(Off() == 1);
    // The scene may match by position and give no ids.
    for (auto& j : joints) j.bone = -1;
    CHECK(Off() == 0);

    // The game writes a value only when it changes, and copies the last one before it writes.
    Shift shift;
    shift.Set(3);
    float before = 10, now = 11;
    shift.Apply(before, now);
    CHECK(before == 13 && now == 14);
    shift.Apply(before, now);  // no new frame
    CHECK(before == 13 && now == 14);
    before = now; shift.Apply(before, now);  // a frame with the same value
    CHECK(before == 14 && now == 14);
    before = now; now = 20; shift.Apply(before, now);
    CHECK(before == 14 && now == 23);
    before = 30; now = 31; shift.Apply(before, now);  // two frames at once
    CHECK(before == 33 && now == 34);

    puts(failures ? "scene_fit_test: FAILED" : "scene_fit_test: ok");
    return failures != 0;
}

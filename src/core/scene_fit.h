#pragma once
#include <stddef.h>

// Whether a scene was made for the model an actor wears. A scene brings its own joint places, and on another man's model
// they tear the face apart. The same rule as tools/scene_fit.py. No engine access.
namespace fit {

constexpr float kNear = 0.5f;     // a joint farther than this from the model's own place is off
constexpr float kByScene = 50.f;  // farther from its place, a bone is moved freely by the scene
constexpr int kLimit = 50;        // tools/scene_fit.py tells where it comes from
constexpr int kJointMax = 256;

struct SceneJoint {
    int bone;        // id, the same joint in every human model
    float place[3];  // relative to the parent, in the parent's own axes
    float rest[9];   // the bone's rest rotation, by columns
};
struct ModelJoint {
    int bone, parent;  // ids; parent -1: not compared
    float place[3];    // relative to the parent
};

// How many joints the scene puts elsewhere than the model has them.
int CountOff(const SceneJoint* joints, int count, const ModelJoint* model, int modelCount);
// Per scene joint what to add to its place so that it lies where the model has it; 0 for a joint that is not off.
void Offsets(const SceneJoint* joints, int count, const ModelJoint* model, int modelCount, float (*out)[3]);

// Keeps an offset on a value the game writes only when it changes. now: its value of this frame, before: of the last one.
class Shift {
public:
    void Set(float by) { by_ = by; have_ = false; }
    void Apply(float& before, float& now) {
        if (have_ && now == now_ && before == before_) return;
        if (!have_ || before != now_) before += by_;
        if (!have_ || now != now_) now += by_;
        before_ = before;
        now_ = now;
        have_ = true;
    }
private:
    float by_ = 0, before_ = 0, now_ = 0;  // as left by the last call
    bool have_ = false;
};

}  // namespace fit

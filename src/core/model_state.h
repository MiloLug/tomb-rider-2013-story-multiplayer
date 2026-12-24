#pragma once
#include "core/snapshot.h"

namespace models {
constexpr float kRange = 2000.f, kKeepRange = 2200.f;  // shown from the first on, hidden beyond the second
// When to create a friend's model again after it could not be set up. Right after a level load the source may not be
// readable yet, so this never gives up.
struct Retry {
    uint32_t at = 0, wait = 0;
    bool Due(uint32_t now) const { return !wait || int32_t(now - at) >= 0; }
    void Failed(uint32_t now) { wait = !wait ? 1000 : wait < 16000 ? wait * 2 : 30000; at = now + wait; }
    void Worked() { wait = 0; }
};
struct Pose {
    float position[3]{};
    float yaw = 0;
    uint32_t identity = 0;
    bool visible = false;
    bool Update(const coop::Snapshot& local, const coop::Snapshot* remote, float dt) {
        if (!remote || !coop::Valid(local) || !coop::Valid(*remote) || !coop::SameArea(local, *remote) ||
            (local.flags & coop::Dead)) { visible = false; return false; }
        float distance = 0, jump = 0;
        for (int i = 0; i < 3; ++i) {
            const float d = remote->position[i] - local.position[i]; distance += d*d;
            const float j = remote->position[i] - position[i]; jump += j*j;
        }
        const float range = visible ? kKeepRange : kRange;
        if (distance > range*range) { visible = false; return false; }
        const bool snap = !visible || identity != remote->instance || jump > 1000.f*1000.f;
        if (!isfinite(dt) || dt < 0) dt = 0;
        if (dt > .1f) dt = .1f;
        const float blend = snap ? 1.f : 1.f - expf(-dt * 15.f);
        for (int i = 0; i < 3; ++i) position[i] += (remote->position[i] - position[i]) * blend;
        const float delta = remainderf(remote->yaw - yaw, 6.28318530718f);
        yaw = snap ? remote->yaw : yaw + delta * blend;
        identity = remote->instance;
        visible = true;
        return true;
    }
};
// Whether a friend's model stands in the local player's way.
class Solid {
public:
    // target: where the friend is; shown: where the model stands on its way there. passable: neither may block the other now.
    // While solid, shown is kept from walking into the local player: two who run at each other hear of it so late that
    // they have crossed by then, and each game must go on stopping its own player.
    bool Update(const float local[3], const float target[3], float shown[3], bool passable) {
        const bool leapt = seen_ && (Far(local, local_, kLeap, 3) || Far(target, target_, kLeap, 3));
        for (int i = 0; i < 3; ++i) { local_[i] = local[i]; target_[i] = target[i]; }
        seen_ = true;
        const bool level = fabsf(shown[2] - local[2]) < kTall;
        const bool beside = solid_ && Along(target, local) <= 0 && Aside(target, local) >= kTouch;  // past her, out of her way
        if (passable || leapt || beside || Far(target, shown, kLeap, 3) || (!level && !Far(shown, local, kTouch, 2))) solid_ = false;
        else if (!solid_ && Far(shown, local, kApart, 2) && Far(target, local, kApart, 2)) { solid_ = true; Face(shown, local); }
        if (!solid_) return false;
        const bool crossed = Along(target, local) <= 0 || Along(shown, local) <= 0;
        if (!crossed) Face(shown, local);
        if (level && (crossed || !Far(shown, local, kTouch, 2))) {
            const float apart = fmaxf(Along(shown, local), kTouch);
            for (int i = 0; i < 2; ++i) shown[i] = local[i] + side_[i] * apart;
        }
        return true;
    }
    void Reset() { *this = Solid(); }
    bool solid() const { return solid_; }

private:
    // Two models touch at 37 units, 56 when crouching. kLeap: more than a step of the fastest walk or a lost packet.
    static constexpr float kApart = 70.f, kTouch = 37.f, kLeap = 150.f, kTall = 150.f;
    static bool Far(const float a[3], const float b[3], float range, int axes) {
        float sum = 0;
        for (int i = 0; i < axes; ++i) sum += (a[i] - b[i]) * (a[i] - b[i]);
        return sum >= range * range;
    }
    float Along(const float a[3], const float local[3]) const { return (a[0] - local[0]) * side_[0] + (a[1] - local[1]) * side_[1]; }
    float Aside(const float a[3], const float local[3]) const { return fabsf((a[0] - local[0]) * side_[1] - (a[1] - local[1]) * side_[0]); }
    void Face(const float a[3], const float local[3]) {
        const float x = a[0] - local[0], y = a[1] - local[1], length = sqrtf(x * x + y * y);
        side_[0] = x / length; side_[1] = y / length;
    }
    float local_[3]{}, target_[3]{}, side_[2]{};  // side_: the way from her to the model
    bool seen_ = false, solid_ = false;
};
} // namespace models

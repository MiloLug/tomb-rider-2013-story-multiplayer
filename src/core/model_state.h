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
} // namespace models

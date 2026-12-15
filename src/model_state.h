#pragma once
#include "snapshot.h"

namespace models {
constexpr float kRange = 2000.f;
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
        if (distance > kRange*kRange) { visible = false; return false; }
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

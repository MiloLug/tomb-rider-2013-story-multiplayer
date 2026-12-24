#include "core/scene_fit.h"

#include <math.h>
#include <string.h>

namespace fit {
namespace {

const SceneJoint* Find(const SceneJoint* joints, int count, int bone) {
    for (int i = 0; i < count && bone >= 0; ++i) if (joints[i].bone == bone) return &joints[i];
    return nullptr;
}

// visit(index of the scene's joint, its parent, the model's place minus the scene's in the model's axes) for each joint off.
template<class Visit> void EachOff(const SceneJoint* joints, int count, const ModelJoint* model, int modelCount, Visit visit) {
    for (int i = 0; i < modelCount; ++i) {
        const SceneJoint* joint = Find(joints, count, model[i].bone);
        const SceneJoint* parent = joint ? Find(joints, count, model[i].parent) : nullptr;
        if (!parent) continue;
        float gap[3], square = 0;
        for (int r = 0; r < 3; ++r) {
            gap[r] = model[i].place[r];
            for (int c = 0; c < 3; ++c) gap[r] -= parent->rest[3 * c + r] * joint->place[c];
            square += gap[r] * gap[r];
        }
        const float distance = sqrtf(square);
        if (distance > kNear && distance < kByScene) visit(int(joint - joints), *parent, gap);  // neither holds for NaN
    }
}

}  // namespace

int CountOff(const SceneJoint* joints, int count, const ModelJoint* model, int modelCount) {
    int off = 0;
    EachOff(joints, count, model, modelCount, [&](int, const SceneJoint&, const float*) { ++off; });
    return off;
}

void Offsets(const SceneJoint* joints, int count, const ModelJoint* model, int modelCount, float (*out)[3]) {
    memset(out, 0, sizeof *out * size_t(count));
    EachOff(joints, count, model, modelCount, [&](int at, const SceneJoint& parent, const float* gap) {
        for (int c = 0; c < 3; ++c)
            for (int r = 0; r < 3; ++r) out[at][c] += parent.rest[3 * c + r] * gap[r];
    });
}

}  // namespace fit

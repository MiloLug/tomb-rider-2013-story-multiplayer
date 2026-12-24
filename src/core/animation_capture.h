#pragma once
#include "core/animation.h"
#include "core/capture.h"

namespace animation {
struct Rig {
    uint32_t instance = 0, object = 0, model = 0, transform = 0, matrices = 0;
    uint32_t index = 0, salt = 0, objectId = 0;
    uint16_t modelIndex = 0, count = 0;
};
// Read-only layout inspection. The same reader supports both the DLL and the external probe.
bool ReadRig(game::ReadFn read, void* context, uint32_t base, uint32_t instance, Rig& out);
bool Capture(game::ReadFn read, void* context, uint32_t base, const coop::Snapshot& state,
             Frame& out, const char** reason = nullptr);
} // namespace animation

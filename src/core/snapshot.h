#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace coop {
// Busy: climbing, in a struggle or in a scripted move.
enum SnapshotFlags : uint32_t { Playing = 1, Dead = 2, Paused = 4, Checkpoint = 8, InScene = 16, Busy = 32 };
// Fixed-width, pointer-free wire representation. Coordinates use game units, Z up.
struct Snapshot {
    uint32_t flags = 0;
    uint32_t instance = 0; // sender-local lifetime ID, not a cross-machine object ID
    float position[3]{};
    float yaw = 0;
    int32_t checkpointUnit = 0, checkpoint = 0;
    uint32_t unit = 0; // level unit the player stands in, 0: not known
    float origin[3]{}; // of that unit in the sender's world: it depends on the unit the sender loaded first
    char area[128]{};
};
static_assert(sizeof(Snapshot) == 176, "snapshot wire layout");

inline bool Valid(const Snapshot& s) {
    if (s.flags & ~(Playing | Dead | Paused | Checkpoint | InScene | Busy)) return false;
    if (!(s.flags & Playing)) {
        const Snapshot empty{};
        return memcmp(&s, &empty, sizeof s) == 0;
    }
    if (!s.instance || !s.area[0]) return false;
    bool ended = false;
    for (unsigned char ch : s.area) {
        if (!ch) ended = true;
        else if (ended || ch < 32 || ch > 126) return false;
    }
    if (!ended) return false;
    if (s.unit > 0xffff) return false;
    for (float v : s.position) if (!isfinite(v) || fabsf(v) > 10000000.f) return false;
    for (float v : s.origin) if (!isfinite(v) || fabsf(v) > 10000000.f) return false;
    if (!isfinite(s.yaw) || fabsf(s.yaw) > 1000000.f) return false;
    if (s.flags & Checkpoint) return s.checkpointUnit >= 0 && s.checkpoint >= 0;
    return !s.checkpointUnit && !s.checkpoint;
}

// Each game puts the unit it loaded first at its own place and the others beside it, so the same spot can have other
// coordinates in a friend's game.
struct UnitOrigins {
    size_t count = 0;
    struct { uint32_t unit; float at[3]; } units[16];
    const float* Of(uint32_t unit) const {
        for (size_t i = 0; i < count; ++i) if (units[i].unit == unit) return units[i].at;
        return nullptr;
    }
};
// What to add to the friend's coordinates. False: the unit they stand in is not loaded here.
inline bool ShiftFrom(const Snapshot& remote, const UnitOrigins& here, float shift[3]) {
    const float* origin = remote.unit ? here.Of(remote.unit) : nullptr;
    for (int i = 0; i < 3; ++i) shift[i] = origin ? origin[i] - remote.origin[i] : 0;
    return origin != nullptr;
}
inline bool SameArea(const Snapshot& a, const Snapshot& b) {
    return (a.flags & Playing) && (b.flags & Playing) && strcmp(a.area, b.area) == 0;
}
// Models are hidden during a scene, so two players who both see one need no poses of each other.
inline bool NeedsPoses(const Snapshot& self, const Snapshot& remote) {
    return SameArea(self, remote) && !(self.flags & remote.flags & InScene);
}
} // namespace coop

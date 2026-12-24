#pragma once
#include <stdint.h>
#include "core/snapshot.h"
#include "core/capture.h"

namespace game {

constexpr uint32_t kShotHoldMs = 300;

// The counter restarts at 0 on level load, so only a rise on the same owner is a shot.
struct ShotDetector {
    uint32_t owner = 0;
    uint32_t count = 0;
    uint32_t shotAt = 0;
    bool shot = false;

    bool Update(uint32_t newOwner, uint32_t newCount, uint32_t now) {
        if (newOwner && newOwner == owner && newCount > count) {
            shot = true;
            shotAt = now;
        }
        owner = newOwner;
        count = newCount;
        return shot && now - shotAt < kShotHoldMs;
    }
};

// True if the image mapped at base is the exe build the offsets belong to.
bool Matches(const uint8_t* base);

// -1 unknown, 0 DirectX 9, 1 DirectX 11. Only valid after Matches.
int Renderer(const uint8_t* base);

// The local player's combat manager and shot counter; false outside gameplay. Only valid after Matches.
bool ReadShots(const uint8_t* base, uint32_t* owner, uint32_t* count);
bool ReadSnapshot(const uint8_t* base, coop::Snapshot* out, CaptureInfo* info = nullptr); // only after Matches

}  // namespace game

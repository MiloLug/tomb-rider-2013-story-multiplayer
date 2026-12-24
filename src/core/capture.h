#pragma once
#include <stddef.h>
#include "core/snapshot.h"

namespace game {
using ReadFn = bool (*)(void*, uint32_t address, void* out, size_t size);
// Verified against RequestLevelChangeByName's `add edi, 0x109` and live ac_forest.
constexpr uint32_t kBaseAreaOffset = 0x109;
struct CaptureInfo {
    const char* reason = "not-sampled";
    uint32_t failedAddress = 0;
    uint32_t mainState = ~0u;
    uint8_t levelDone = 255, mode = 255;
    uint64_t savedAt = 0;  // when the save a reload goes back to was made, 0 when unknown
};
// Caller must verify the executable before using these RVAs. No writes or engine calls.
// Always clears out on failure, so an old position cannot survive a menu/load.
bool Capture(ReadFn read, void* ctx, uint32_t base, coop::Snapshot* out, CaptureInfo* info = nullptr);
} // namespace game

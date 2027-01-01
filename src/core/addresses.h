#pragma once
#include <stdint.h>

// Data of the game the readers in core need; engine/addresses.h has the rest. RVAs of Steam build 9573671.
namespace engine::at {

constexpr uint32_t kImageSize = 0x24c2000;
constexpr uint32_t kTransforms = 0xa0ec10, kTransformSize = 0x80;  // one per instance slot, like the next
constexpr uint32_t kMeshes = 0xdd6490, kMeshSize = 0x40;
constexpr uint32_t kStoryProgress = 0x1cdd544;
constexpr uint32_t kKeptSave = 0x1cdec40;
constexpr uint32_t kInstances = 0x1d249e0, kInstanceSize = 0xd0, kInstanceMax = 3000;
constexpr uint32_t kStreamParts = 0xe34200, kStreamPartSize = 0x30;
constexpr uint32_t kUnits = 0x1dc7c00, kUnitSize = 0xe4, kUnitMax = 16;
constexpr uint32_t kLevelState = 0x1ddbe90;
constexpr uint32_t kMainState = 0x1ddc048;
constexpr uint32_t kPlayers = 0x20c96d8;

}  // namespace engine::at

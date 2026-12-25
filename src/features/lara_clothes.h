#pragma once
#include <stdint.h>
#include "core/world.h"

// How torn Lara's clothes are, and whether she wears the version of them for scenes: as the acting player's in a scene
// the mod starts, on her own outfit, and her own again afterwards.
namespace clothes {

// Once a frame, before anything else is shown on her. theirs: what the acting friend's Lara wears, nullptr to give back.
void Update(const coop::CostumeEvent* theirs, bool sceneVersion, uint32_t now);
bool Ready(uint32_t now);        // a start need not wait for them any longer
void CorrectSave(bool playing);  // every frame, before Update
bool Lent();

}  // namespace clothes

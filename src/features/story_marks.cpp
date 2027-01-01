#include "features/story_marks.h"

#include "engine/engine.h"

namespace story_marks {
namespace {

constexpr int8_t kPassed = 0x5e;  // goes into saves; scene_gifts.cpp has 0x5c and 0x5d, the game 0 to 6
engine::LastingName NameOf(coop::SceneKey scene) { return {scene.unit, scene.cine, 0, kPassed, {}}; }

}  // namespace

bool Passed(coop::SceneKey scene) {
    const uintptr_t numbers = engine::LastingNumbers();
    return numbers && engine::fn::LastingNumber(numbers, NameOf(scene), 0) != 0;
}
void Set(coop::SceneKey scene, bool passed) {
    if (const uintptr_t numbers = engine::LastingNumbers()) engine::fn::SetLastingNumber(numbers, NameOf(scene), passed);
}

}  // namespace story_marks

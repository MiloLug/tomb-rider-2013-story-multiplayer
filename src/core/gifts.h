#pragma once
#include "core/scene.h"

// The experience a level's script gives for a scene: which gift belongs to a scene, and when a friend who was shown it
// is paid. That nobody is paid twice is kept in the player's save, as a mark per giving node.
namespace coop {

// A margin: the known scripts give within a few frames of the scene's end.
constexpr uint32_t kGiftMs = 5000;
constexpr uint32_t kGiftKeepMs = 30000;  // for a scene that is not shown here, or not yet

// A mark: 0 nothing given yet, above 0 given by the mod and so much, kGivenByScript.
constexpr int kGivenByScript = -1;
constexpr bool MayPay(int mark) { return mark == 0; }
// So much of what the own script gives was given before.
constexpr int GivenBefore(int mark, int gain) { return mark <= 0 || gain <= 0 ? 0 : mark < gain ? mark : gain; }

class SceneGifts {
public:
    void Reset() { *this = SceneGifts(); }

    // The acting player. running: her scene on screen, or nullptr. Every update.
    void Acts(const SceneKey* running, uint32_t now);
    static constexpr size_t kScenes = 4;
    // The scenes that what a script of this level unit gives now may be for; how many. The next can run before the
    // last one's gift comes. The friend's mark keeps two from being paid twice.
    size_t Follows(uint32_t unit, uint32_t now, SceneKey (&scenes)[kScenes]) const;

    // The friend. shown: the scene the mod is about to show or shows, or nullptr. Every update.
    void Shows(const SceneKey* shown);
    void Completed(SceneKey scene, uint32_t now);
    void OwnScript(SceneKey scene);  // plays it after all, and gives what there is to give
    void Hear(const GiftEvent& gift, uint32_t now);
    // True for each gift whose scene was shown to its end, however late: the acting player can pause in the scene.
    bool Due(uint32_t now, GiftEvent& gift);

private:
    static constexpr size_t kGifts = 8;
    struct Seen { SceneKey key; uint32_t at; bool used; };
    static void Note(Seen (&list)[kScenes], SceneKey key, uint32_t now);
    Seen acted_[kScenes]{}, completed_[kScenes]{};
    struct Waiting { GiftEvent gift; uint32_t at; bool used; } gifts_[kGifts]{};
    SceneKey shown_{};
    bool shows_ = false;
};

}  // namespace coop

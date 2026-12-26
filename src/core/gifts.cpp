#include "core/gifts.h"

namespace coop {

void SceneGifts::Note(Seen (&list)[kScenes], SceneKey key, uint32_t now) {
    Seen* at = &list[0];
    for (Seen& s : list) {
        if (s.used && s.key == key) { at = &s; break; }
        if (at->used && (!s.used || int32_t(s.at - at->at) < 0)) at = &s;
    }
    *at = {key, now, true};
}

void SceneGifts::Acts(const SceneKey* running, uint32_t now) {
    if (running) Note(acted_, *running, now);
}

size_t SceneGifts::Follows(uint32_t unit, uint32_t now, SceneKey (&scenes)[kScenes]) const {
    size_t n = 0;
    for (const Seen& s : acted_) if (s.used && s.key.unit == unit && now - s.at <= kGiftMs) scenes[n++] = s.key;
    return n;
}

void SceneGifts::Shows(const SceneKey* shown) {
    shows_ = shown != nullptr;
    if (shown) shown_ = *shown;
}

void SceneGifts::Completed(SceneKey scene, uint32_t now) { Note(completed_, scene, now); }

void SceneGifts::OwnScript(SceneKey scene) {
    for (Seen& s : completed_) if (s.key == scene) s.used = false;
    for (Waiting& w : gifts_) if (w.gift.unit == scene.unit && w.gift.cine == scene.cine) w.used = false;
    if (shown_ == scene) shows_ = false;
}

void SceneGifts::Hear(const GiftEvent& gift, uint32_t now) {
    Waiting* at = nullptr;
    for (Waiting& w : gifts_) if (!w.used) at = &w;
    if (at) *at = {gift, now, true};
}

bool SceneGifts::Due(uint32_t now, GiftEvent& gift) {
    for (Waiting& w : gifts_) {
        if (!w.used) continue;
        const SceneKey key{w.gift.unit, w.gift.cine};
        for (const Seen& s : completed_) {
            if (!s.used || !(s.key == key)) continue;
            w.used = false;
            gift = w.gift;
            return true;
        }
        if (shows_ && shown_ == key) w.at = now;
        else if (now - w.at > kGiftKeepMs) w.used = false;
    }
    return false;
}

}  // namespace coop

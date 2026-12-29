#pragma once
#include "core/scene.h"

namespace coop {

// The people of the friends' scenes who are shown as in that game, each pose with the scene's frame it belongs to.
// A game that loads is seconds behind, so they wait in one pool and the oldest make room.
class FigureBook {
public:
    static constexpr int kFigures = 8;
    void Add(uint64_t from, const FigureEvent& told) {
        const Whose his{from, told.unit, told.cine, told.id};
        uint32_t last = 0, frame = 0;
        for (const Slot& s : slots_) if (s.turn > last && s.of == his) { last = s.turn; frame = s.frame; }
        if (last && told.frame < frame && frame - told.frame < kLate) return;  // overtaken on the way
        if (last && told.frame < frame) for (Slot& s : slots_) if (s.of == his) s.turn = 0;  // the scene began again
        size_t use = 0;
        for (size_t i = 0; i < kParts; ++i) if (slots_[i].turn < slots_[use].turn) use = i;
        told_[use] = told;
        slots_[use] = {his, told.frame, ++turn_, told.bones, told.part};
    }
    // Everybody told of for this scene. Returns how many.
    int All(uint64_t from, SceneKey key, uint32_t (&ids)[kFigures]) const {
        int count = 0;
        for (const Slot& s : slots_) {
            bool known = !s.turn || !(s.of == Whose{from, key.unit, key.cine, s.of.id});
            for (int i = 0; i < count; ++i) known |= ids[i] == s.of.id;
            if (!known && count < kFigures) ids[count++] = s.of.id;
        }
        return count;
    }
    // His last whole pose up to this frame. False: he is not shown now.
    bool At(uint64_t from, SceneKey key, uint32_t id, int frame, const FigureEvent* (&out)[kFigureParts]) const {
        const Whose his{from, key.unit, key.cine, id};
        for (uint32_t before = UINT32_MAX;;) {
            const Slot* newest = nullptr;
            for (const Slot& s : slots_) if (s.turn && s.turn < before && !s.part && s.of == his && int(s.frame) <= frame && (!newest || s.turn > newest->turn)) newest = &s;
            if (!newest) return false;
            if (Whole(*newest, out)) return newest->bones != 0;
            before = newest->turn;
        }
    }
    void Drop(uint64_t from, SceneKey key) { for (Slot& s : slots_) if (s.of == Whose{from, key.unit, key.cine, s.of.id}) s.turn = 0; }
    void Clear() { for (Slot& s : slots_) s.turn = 0; }
private:
    static constexpr size_t kParts = 640;
    static constexpr uint32_t kLate = 60;
    struct Whose {
        uint64_t from;
        uint32_t unit, cine, id;
        bool operator==(const Whose& o) const { return from == o.from && unit == o.unit && cine == o.cine && id == o.id; }
    };
    struct Slot { Whose of; uint32_t frame, turn; uint16_t bones; uint8_t part; };  // turn 0: free
    bool Whole(const Slot& first, const FigureEvent* (&out)[kFigureParts]) const {
        const int wanted = FigureParts(first.bones);
        int found = 0;
        for (auto& part : out) part = nullptr;
        for (size_t i = 0; i < kParts; ++i) {
            const Slot& s = slots_[i];
            if (s.turn && s.of == first.of && s.frame == first.frame && s.bones == first.bones && s.part < kFigureParts && !out[s.part]) { out[s.part] = &told_[i]; ++found; }
        }
        return found >= wanted;
    }
    Slot slots_[kParts]{};  // apart from the poses: they are searched in every frame
    FigureEvent told_[kParts]{};
    uint32_t turn_ = 0;
};

}  // namespace coop

#pragma once
#include <math.h>
#include <string.h>
#include "core/scene.h"

// How the acting player's level things hold their joints: broken, opened, tipped over.
namespace coop {

// How far two poses are apart, in units. A turn counts as what it moves half a metre away.
inline float PoseApart(const JointPlace* a, const JointPlace* b, size_t count) {
    int place = 0, turn = 0;
    for (size_t i = 0; i < count; ++i)
        for (int k = 0; k < 12; ++k) {
            const int away = abs(a[i].values[k] - b[i].values[k]);
            int& most = k < 9 ? turn : place;
            if (away > most) most = away;
        }
    return fmaxf(float(place) / 8, float(turn) / 8192 * 50);
}

// Follows one thing of the own level.
class PoseWatch {
public:
    void See(const JointPlace* joints, size_t count, uint32_t now) {
        if (count != count_ || PoseApart(joints, now_, count) > kStill) {
            if (count != count_) *this = {};
            count_ = count;
            memcpy(now_, joints, count * sizeof *joints);
            since_ = now;
        }
        if (rests(now)) rested_ = true, tells_ = 0;
    }
    // It swings far, on and on. Said ten times a second it would crowd out the rest.
    bool swings() const { return tells_ >= kMost; }
    bool rests(uint32_t now) const { return count_ && now - since_ >= kRestMs; }
    // Said once at first, then on every change since it has rested. Of what trembles in the wind only a change of its middle pose counts.
    bool Due() const { return count_ && (!told_ || (!swings() && PoseApart(now_, sent_, count_) > (rested_ && tells_ < kFine ? kStill : kTrembles))); }
    void Told() { memcpy(sent_, now_, count_ * sizeof *now_); told_ = true; ++tells_; }
    void Again() { told_ = false; }
    const JointPlace* joints() const { return now_; }
    size_t count() const { return count_; }
private:
    static constexpr float kStill = .5f, kTrembles = 8;
    static constexpr uint32_t kRestMs = 500, kFine = 20, kMost = 40;
    JointPlace now_[kJointMax]{}, sent_[kJointMax]{};
    size_t count_ = 0;
    uint32_t since_ = 0, tells_ = 0;
    bool rested_ = false, told_ = false;
};

// What friends said, by scene and thing. A game that loads is seconds behind, so all steps wait.
class PoseBook {
public:
    void Add(uint64_t from, const PoseEvent& pose) {
        Lane& lane = lanes_.Of({pose.unit, pose.cine});
        const Step* last = nullptr;
        for (const Step& s : lane.steps) if (s.turn && s.Is(from, pose.id) && (!last || s.turn > last->turn)) last = &s;
        if (last && pose.frame < last->pose.frame) for (Step& s : lane.steps) if (s.Is(from, pose.id)) s.turn = 0;  // the scene began again
        Step* use = nullptr;
        for (Step& s : lane.steps) if (!s.turn) { use = &s; break; }
        if (!use && !(use = lane.Outlived())) return;
        use->from = from;
        use->pose = pose;
        use->turn = ++lane.turn;
        use->gap = false;
    }
    // The one that counts at this frame; before the first the first one, unless earlier ones had to make room.
    const PoseEvent* At(SceneKey key, uint64_t from, uint32_t id, int frame) const {
        const Lane* lane = lanes_.Find(key);
        const Step *due = nullptr, *first = nullptr;
        if (lane) for (const Step& s : lane->steps) {
            if (!s.turn || !s.Is(from, id)) continue;
            if (int(s.pose.frame) <= frame && (!due || s.turn > due->turn)) due = &s;
            if (!first || s.turn < first->turn) first = &s;
        }
        return due ? &due->pose : first && !first->gap ? &first->pose : nullptr;
    }
    void Drop(SceneKey key, uint64_t from) { if (Lane* lane = lanes_.Find(key)) for (Step& s : lane->steps) if (s.from == from) s.turn = 0; }
private:
    static constexpr size_t kSteps = 512;
    struct Step {
        uint64_t from;
        PoseEvent pose;
        uint32_t turn;  // 0: free
        bool gap;
        bool Is(uint64_t friendId, uint32_t id) const { return from == friendId && pose.id == id; }
    };
    struct Lane {
        Step steps[kSteps];
        uint32_t turn;
        // The oldest that a later one of the same thing follows.
        Step* Outlived() {
            Step *oldest = nullptr, *next = nullptr;
            for (Step& s : steps) {
                if (oldest && s.turn > oldest->turn) continue;
                Step* after = nullptr;
                for (Step& o : steps) if (o.Is(s.from, s.pose.id) && o.turn > s.turn && (!after || o.turn < after->turn)) after = &o;
                if (after) { oldest = &s; next = after; }
            }
            if (next) next->gap = true;
            return oldest;
        }
    };
    PerScene<Lane> lanes_;
};

}  // namespace coop

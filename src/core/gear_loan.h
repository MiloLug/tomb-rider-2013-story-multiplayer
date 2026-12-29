#pragma once
#include "core/world.h"

namespace coop {

inline bool SameLink(const GearEntry& a, const GearEntry& b) {
    return a.hidden == b.hidden && a.object == b.object && a.model == b.model && a.at == b.at && a.atKind == b.atKind && a.by == b.by && a.byKind == b.byKind;
}

// What hangs on this Lara against what hangs on the acting player's: what to lend her, and which of her own things to hide.
// A thing counts with all that hangs on it.
struct GearPlan { GearEvent lend; uint32_t hide; };  // hide: a bit for each entry of her own
inline GearPlan PlanGear(const GearEvent& theirs, const GearEvent& own) {
    const auto same = [&](auto&& again, uint32_t t, uint32_t o) -> bool {
        if (!SameLink(theirs.entries[t], own.entries[o])) return false;
        uint32_t taken = 0, extra = 0;
        for (uint32_t i = t + 1; i < theirs.count; ++i) {
            if (theirs.entries[i].on != t + 1) continue;
            bool found = false;
            for (uint32_t k = o + 1; k < own.count && !found; ++k)
                if (own.entries[k].on == o + 1 && !(taken >> k & 1) && again(again, i, k)) { taken |= 1u << k; found = true; }
            if (!found) return false;
        }
        for (uint32_t k = o + 1; k < own.count; ++k) extra |= own.entries[k].on == o + 1 && !(taken >> k & 1);
        return !extra;
    };
    GearPlan plan{};
    uint32_t matched = 0, number[kGearMax]{};  // number: in the list to lend, from 1
    for (uint32_t t = 0; t < theirs.count; ++t) {
        const GearEntry& e = theirs.entries[t];
        if (e.on ? !number[e.on - 1] : [&] {
            for (uint32_t o = 0; o < own.count; ++o) if (!own.entries[o].on && !(matched >> o & 1) && same(same, t, o)) { matched |= 1u << o; return true; }
            return false;
        }()) continue;
        GearEntry& lent = plan.lend.entries[plan.lend.count++];
        lent = e;
        lent.on = uint8_t(e.on ? number[e.on - 1] : 0);
        number[t] = plan.lend.count;
    }
    for (uint32_t o = 0; o < own.count; ++o) {
        const uint32_t on = own.entries[o].on;
        if (on ? plan.hide >> (on - 1) & 1 : !(matched >> o & 1)) plan.hide |= 1u << o;
    }
    return plan;
}

// Both games play the same scene, each a little apart from the other: a difference counts once it has lasted.
// Which parts of a lent thing show can change faster than that and does not start the wait anew.
class GearLoan {
public:
    static constexpr uint32_t kWaitMs = 150;
    void Reset() { *this = {}; }
    // True: the plan holds from now on. False: leave all as it is.
    bool Step(const GearPlan& plan, uint32_t now) {
        if (!begun_) since_ = now - kWaitMs;
        else if (!SameThings(plan, last_)) since_ = now;
        begun_ = true;
        last_ = plan;
        return now - since_ >= kWaitMs;
    }

private:
    static bool SameThings(const GearPlan& a, const GearPlan& b) {
        if (a.hide != b.hide || a.lend.count != b.lend.count) return false;
        for (uint32_t i = 0; i < a.lend.count; ++i) {
            GearEntry other = b.lend.entries[i];
            other.hidden = a.lend.entries[i].hidden;
            if (!SameLink(a.lend.entries[i], other) || a.lend.entries[i].on != other.on) return false;
        }
        return true;
    }
    bool begun_ = false;
    GearPlan last_{};
    uint32_t since_ = 0;
};

}  // namespace coop

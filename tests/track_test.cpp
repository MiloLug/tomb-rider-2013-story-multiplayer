#include <stdio.h>
#include <initializer_list>
#include "selftest/track.h"

using namespace track;

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static Track g_track;
static Judge g_judge;
static void Add(int frame, std::initializer_list<Fact> facts) { g_track.Add(frame, facts.begin(), facts.size()); }
constexpr uint64_t kSpared = Key(1, 9, 0);
static void Watch(int from, int to, std::initializer_list<Fact> facts) {
    for (int f = from; f <= to; ++f)
        g_judge.Step(g_track, uint32_t(f) * 33, f, 15, facts.begin(), facts.size(), [](uint64_t key) { return key == kSpared ? ~0u : 500u; }, [](uint8_t kind) { return uint64_t(kind == 2 ? 3 : 0); });
}
constexpr uint64_t kPiece = Key(1, 5, 0), kDirt = Key(2, 7, 0), kLate = Key(1, 6, 0);

static void Remembers() {
    g_track.Clear();
    Add(1, {{kPiece, 3}});
    Add(100, {{kPiece, 7}, {kLate, 1}});
    Add(200, {{kPiece, 7}});
    CHECK(g_track.Was(kPiece, true, 3, 1, 99) && !g_track.Was(kPiece, true, 7, 1, 99) && g_track.Was(kPiece, true, 7, 90, 110));
    CHECK(!g_track.Was(kPiece, false, 0, 1, 200));
    CHECK(g_track.Was(kLate, false, 0, 1, 50) && !g_track.Was(kLate, false, 0, 120, 180) && g_track.Was(kLate, false, 0, 200, 210));
    CHECK(g_track.Was(Key(9, 9, 9), false, 0, 1, 2) && !g_track.Was(Key(9, 9, 9), true, 0, 1, 2));
    uint64_t value = 0;
    CHECK(g_track.At(kPiece, 150, &value) && value == 7 && !g_track.At(kLate, 50, &value));
    CHECK(g_track.keys() == 2 && g_track.changes() == 4);
}
static void SameIsNoFault() {
    g_track.Clear(); g_judge.Clear();
    Add(1, {{kPiece, 3}, {kDirt, 50}}); Add(100, {{kPiece, 7}, {kDirt, 60}}); Add(200, {{kPiece, 7}, {kDirt, 60}});
    Watch(1, 110, {{kPiece, 3}, {kDirt, 52}});
    Watch(111, 200, {{kPiece, 7}, {kDirt, 58}});
    CHECK(!g_judge.faults() && g_judge.seen() == 200);
}
static void Differences() {
    g_track.Clear(); g_judge.Clear();
    Add(1, {{kPiece, 3}, {kDirt, 50}}); Add(200, {{kPiece, 3}, {kDirt, 50}});
    Watch(1, 14, {{kPiece, 4}, {kDirt, 50}});  // a short one
    CHECK(!g_judge.faults());
    Watch(15, 60, {{kPiece, 3}, {kDirt, 50}});
    Watch(61, 120, {{kPiece, 4}, {kDirt, 50}});
    CHECK(g_judge.faults() == 1 && g_judge.fault(0).key == kPiece && g_judge.fault(0).value == 4);
    Watch(121, 150, {{kPiece, 3}});            // the look is missing
    CHECK(g_judge.faults() == 2 && g_judge.fault(1).key == kDirt && !g_judge.fault(1).there);
    Watch(151, 200, {{kPiece, 3}, {kDirt, 50}, {kLate, 1}});  // one too many
    CHECK(g_judge.faults() == 3 && g_judge.fault(2).key == kLate);
    Watch(151, 200, {{kPiece, 3}, {kDirt, 50}, {kLate, 1}, {kSpared, 1}});
    CHECK(g_judge.faults() == 3);
}
static void OutsideTheTrack() {
    g_track.Clear(); g_judge.Clear();
    Watch(1, 100, {{kPiece, 3}});
    CHECK(!g_judge.seen());  // an empty track compares nothing, which the caller must not take for good
}
static void Full() {
    g_track.Clear();
    for (int f = 0; f < int(Track::kChanges) + 5; ++f) { const Fact one{kPiece, uint64_t(f)}; g_track.Add(f, &one, 1); }
    CHECK(g_track.full());
    g_track.Clear();
    CHECK(!g_track.full());
}

int main() {
    Remembers();
    SameIsNoFault();
    Differences();
    OutsideTheTrack();
    Full();
    puts(failures ? "FAILED" : "track tests passed");
    return failures != 0;
}

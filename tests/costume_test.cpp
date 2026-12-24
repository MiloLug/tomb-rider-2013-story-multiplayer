#include <stdio.h>

#include "core/costume.h"

using namespace costume;

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static void Choice() {
    CHECK(Choose({{5, false}, {1, false}, 2, kRoomMb}) == 5);
    CHECK(Choose({{5, false}, {1, false}, 2, kRoomMb - 1}) == 1);
    CHECK(Choose({{5, true}, {1, false}, 2, 10}) == 5);   // loaded already: it costs nothing
    CHECK(Choose({{5, false}, {1, false}, 5, 10}) == 5);  // the same as Lara's
    CHECK(Choose({{0, false}, {1, false}, 2, 4000}) == 1);
    CHECK(Choose({{5, false}, {1, false}, 2, kStandardRoomMb}) == 1);
    CHECK(Choose({{5, false}, {1, false}, 2, kStandardRoomMb - 1}) == 2);
    CHECK(Choose({{5, false}, {1, true}, 2, 10}) == 1);
    CHECK(Choose({{5, false}, {2, false}, 2, 10}) == 2);
    CHECK(Choose({{0, true}, {0, true}, 0, 4000}) == 0);
}

static void Room() {
    CHECK(NeedsRoom({{5, false}, {1, true}, 2, 0}));
    CHECK(!NeedsRoom({{5, true}, {1, false}, 2, 0}) && !NeedsRoom({{5, false}, {1, false}, 5, 0}));
    CHECK(!NeedsRoom({{0, false}, {1, true}, 2, 0}) && !NeedsRoom({{0, false}, {1, false}, 1, 0}));  // not owned here, standard one there
    CHECK(NeedsRoom({{0, false}, {1, false}, 2, 0}) && !NeedsRoom({{0, false}, {0, false}, 2, 0}));
    Wardrobe w;
    w.Want(5, 0); w.Want(6, 0); w.Want(7, 0);
    CHECK(w.PendingMb() == 3 * kLargestMb);
    w.Loaded(5, true, 10);
    w.Loaded(6, false, kLoadMs);
    CHECK(w.PendingMb() == kLargestMb);
}

static void Loads() {
    Wardrobe w;
    CHECK(w.Want(5, 1000) && !w.Want(5, 1001) && w.Holds(5) && !w.Ready(5));  // two friends in one costume: one load
    w.Loaded(5, false, 2000);
    CHECK(!w.Ready(5) && !w.Failed(5));
    w.Loaded(5, true, 3000);
    CHECK(w.Ready(5));
    CHECK(w.Want(6, 3000));
    w.Loaded(6, false, 3000 + kLoadMs - 1);
    CHECK(!w.Failed(6));
    w.Loaded(6, false, 3000 + kLoadMs);
    CHECK(w.Failed(6) && !w.Failed(5));
    CHECK(w.TakeUnwanted(1000000) == 5 && w.TakeUnwanted(1000000) == 0 && w.Failed(6));

    Wardrobe u;
    u.Want(5, 1000); u.Want(6, 1000);
    u.Want(5, 9000);
    CHECK(u.TakeUnwanted(1000 + kKeepMs - 1) == 0);
    CHECK(u.TakeUnwanted(1000 + kKeepMs) == 6 && u.TakeUnwanted(1000 + kKeepMs) == 0 && u.Holds(5) && !u.Holds(6));
    CHECK(u.Want(6, 12000));

    Wardrobe full;
    for (uint32_t i = 1; i <= 16; ++i) CHECK(full.Want(i, 0));
    CHECK(!full.Want(17, 0) && !full.Holds(17) && full.size() == 16);
}

int main() {
    Choice();
    Room();
    Loads();
    printf("costume_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

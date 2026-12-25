#include <stdio.h>

#include "core/mesh_users.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

// The game's heap and its loader: one address per mesh, one release per reference.
struct Game {
    MeshUsers users;
    uint32_t next = 0x1000, kept[4]{};
    int made = 0, freed = 0;
    void Refer(uint32_t mesh) {
        uint32_t address = users.Join(mesh);
        if (!address) { address = next += 0x10; ++made; users.Made(mesh, address); }
        kept[mesh] = address;
    }
    void Drop(uint32_t mesh) { if (users.Leave(mesh)) ++freed; }
};

static void NamedTwice() {
    Game g;
    g.Refer(1);
    const uint32_t first = g.kept[1];
    g.Refer(1); g.Refer(2);
    CHECK(g.kept[1] == first && g.made == 2 && g.users.size() == 2);
    g.Drop(1);
    CHECK(g.freed == 0);
    g.Drop(2); g.Drop(1);
    CHECK(g.freed == 2 && g.users.size() == 0);
}

static void LoadedAgain() {
    Game g;
    for (int visit = 1; visit <= 3; ++visit) {
        g.Refer(1); g.Refer(1);
        CHECK(g.made == visit);
        g.Drop(1); g.Drop(1);
        CHECK(g.freed == visit && g.users.size() == 0);
    }
}

// The old level goes after the new one, which names the same mesh, has come.
static void TwoLevels() {
    Game g;
    g.Refer(1); g.Refer(1);
    g.Refer(1);
    g.Drop(1); g.Drop(1);
    CHECK(g.made == 1 && g.freed == 0 && g.users.size() == 1);
    g.Drop(1);
    CHECK(g.freed == 1 && g.users.size() == 0);
}

// Given up between the two references, then asked for again.
static void GivenUp() {
    Game g;
    g.Refer(1); g.Drop(1);
    CHECK(g.freed == 1 && g.users.size() == 0);
    g.Refer(1); g.Refer(1);
    g.Drop(1);
    CHECK(g.made == 2 && g.freed == 1);
    g.Drop(1);
    CHECK(g.freed == 2 && g.users.size() == 0);
}

static void NeverTold() {
    MeshUsers users;
    CHECK(users.Leave(7) && users.size() == 0 && !users.Join(7) && users.size() == 0);
}

int main() {
    NamedTwice(); LoadedAgain(); TwoLevels(); GivenUp(); NeverTold();
    printf("mesh_users_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

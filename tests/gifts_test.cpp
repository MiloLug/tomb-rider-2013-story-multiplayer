#include <stdio.h>
#include "core/gifts.h"

using namespace coop;
static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

constexpr SceneKey kA{1, 0}, kB{1, 1}, kC{2, 0};
static GiftEvent Gift(SceneKey key, uint32_t amount = 250) { return {key.unit, key.cine, {key.unit, 0x10, 60, 7, 99}, amount}; }

static void Acting() {
    SceneGifts g;
    SceneKey s[SceneGifts::kScenes]{};
    CHECK(!g.Follows(1, 1000, s));
    g.Acts(&kA, 1000);
    CHECK(g.Follows(1, 1000, s) == 1 && s[0] == kA);
    CHECK(!g.Follows(2, 1000, s));  // a script of another unit
    g.Acts(nullptr, 1100);
    CHECK(g.Follows(1, 1000 + kGiftMs, s) == 1 && s[0] == kA);
    CHECK(!g.Follows(1, 1001 + kGiftMs, s));
    // The next scene runs before the gift comes.
    g.Acts(&kA, 9000);
    g.Acts(&kB, 9100);
    CHECK(g.Follows(1, 9100, s) == 2 && (s[0] == kA || s[1] == kA) && (s[0] == kB || s[1] == kB));
    g.Acts(&kC, 9200);
    CHECK(g.Follows(2, 9200, s) == 1 && s[0] == kC);
    for (uint32_t i = 0; i < 9; ++i) { const SceneKey k{5, i}; g.Acts(&k, 20000 + i); }
    bool last = false;
    CHECK(g.Follows(5, 20010, s) == SceneGifts::kScenes);
    for (const SceneKey& k : s) last |= k.cine == 8;
    CHECK(last);
    g.Reset();
    CHECK(!g.Follows(5, 20010, s));
}

static void Watching() {
    SceneGifts g;
    GiftEvent e{};
    // Heard before the own copy is over, which can take longer than a gift is kept.
    g.Shows(&kA);
    g.Hear(Gift(kA), 1000);
    CHECK(!g.Due(1000, e));
    CHECK(!g.Due(1000 + kGiftKeepMs, e) && !g.Due(1000 + 2 * kGiftKeepMs, e));
    g.Shows(nullptr);
    g.Completed(kA, 70000);
    CHECK(g.Due(70000, e) && e.amount == 250 && e.node.index == 7 && !g.Due(70000, e));
    // Two gifts, both after the end.
    g.Hear(Gift(kA, 10), 71000);
    g.Hear(Gift(kA, 20), 71000);
    CHECK(g.Due(71000, e) && g.Due(71000, e) && !g.Due(71000, e));
    // The acting player paused in the scene.
    g.Hear(Gift(kA), 70000 + 10 * kGiftKeepMs);
    CHECK(g.Due(70000 + 10 * kGiftKeepMs, e));

    // Never shown, or another scene was.
    g.Reset();
    g.Hear(Gift(kA), 1000);
    g.Completed(kB, 1100);
    g.Completed(kC, 1100);
    CHECK(!g.Due(1100, e) && !g.Due(1001 + kGiftKeepMs, e));
    g.Completed(kA, 1002 + kGiftKeepMs);
    CHECK(!g.Due(1002 + kGiftKeepMs, e));  // no longer kept

    // Given up.
    g.Reset();
    g.Shows(&kA);
    g.Hear(Gift(kA), 1000);
    g.Shows(nullptr);
    CHECK(!g.Due(1000, e) && !g.Due(20000, e));

    // The own script plays it after all, or asks for it once more right after.
    g.Reset();
    g.Shows(&kA);
    g.Hear(Gift(kA), 1000);
    g.OwnScript(kA);
    CHECK(!g.Due(1000, e));
    g.Completed(kA, 2000);
    g.OwnScript(kA);
    g.Hear(Gift(kA), 2100);
    CHECK(!g.Due(2100, e));

    g.Reset();
    g.Completed(kA, 1000);
    g.Reset();
    g.Hear(Gift(kA), 1100);
    CHECK(!g.Due(1100, e));  // she died or loaded
    // A scene that follows another without a break is paid like any other once it was shown.
    g.Reset();
    g.Completed(kA, 1000);
    g.Shows(&kB);
    g.Hear(Gift(kB), 1100);
    CHECK(!g.Due(1100, e));
    g.Completed(kB, 9000);
    CHECK(g.Due(9000, e));
}

static void Marks() {
    CHECK(MayPay(0) && !MayPay(250) && !MayPay(kGivenByScript));
    CHECK(GivenBefore(0, 250) == 0 && GivenBefore(kGivenByScript, 250) == 0);
    CHECK(GivenBefore(250, 250) == 250 && GivenBefore(250, 300) == 250 && GivenBefore(250, 100) == 100);
    CHECK(GivenBefore(250, 0) == 0 && GivenBefore(250, -5) == 0);
}

int main() {
    Acting();
    Watching();
    Marks();
    puts(failures ? "gifts_test: FAILED" : "gifts_test: ok");
    return failures != 0;
}

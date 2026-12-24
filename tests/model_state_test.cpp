#include <stdio.h>
#include "core/model_state.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)
static void SolidFriends() {
    float lara[3]{}, at[3]{50, 0, 0};
    models::Solid s;
    const auto step = [&](float x, float target, bool passable = false) { at[0] = x; const float t[3]{target, 0, at[2]}; return s.Update(lara, t, at, passable); };
    CHECK(!step(50, 50) && !step(69, 69) && step(70, 70));  // born on top of her: only once they are apart
    CHECK(step(56, 56) && at[0] == 56 && step(20, 10) && at[0] == 37);  // walks into her: held where they touch
    CHECK(step(-30, -30) && at[0] == 37 && step(37, -90) && at[0] == 37);  // not through her, though he is past her in his game
    {   // nor does the model swing round her while he is past her
        const float beside[3]{-30, 20, 0};
        at[0] = 10; at[1] = 15; CHECK(s.Update(lara, beside, at, false) && at[0] == 37 && at[1] == 0);
    }
    {   // but she can step aside: then he is out of her way
        const float aside[3]{-30, 40, 0};
        CHECK(!s.Update(lara, aside, at, false) && !step(60, 60) && step(80, 80) && step(37, -30) && at[0] == 37);
    }
    CHECK(!step(37, -120) && step(-120, -120));  // too far past: let go
    s.Reset(); CHECK(!step(40, 40) && at[0] == 40 && step(80, 80));  // overlapping from the start: not moved
    CHECK(!step(80, 80, true) && !step(60, 60, false) && step(71, 71));  // climbing, then still near
    CHECK(step(200, 200) && !step(200, 40) && !step(150, 40) && !step(90, 40) && !step(41, 40) && step(90, 90));  // a leap that ends on her
    CHECK(!step(300, -300) && !step(0, -300) && step(-290, -300));  // or goes through her
    step(900, 900); CHECK(step(900, 900) && !step(0, 0) && at[0] == 0 && step(80, 80));  // the model came along at once
    CHECK(!step(200, 200, true) && step(200, 100) && step(100, 90));  // an ordinary step
    at[2] = 400; step(100, 100); CHECK(step(100, 100) && !step(10, 10)); at[2] = 0; step(200, 200);  // nobody stands on a friend's head
    CHECK(step(200, 200));
    lara[0] = 150; CHECK(!step(200, 200) && !step(200, 200));  // she was put there
    lara[0] = 100; CHECK(step(200, 200));
    s.Reset(); CHECK(!s.solid() && step(200, 200));
}

int main() {
    SolidFriends();
    coop::Snapshot local;
    local.flags = coop::Playing; local.instance = 1; strcpy(local.area, "ac_forest");
    coop::Snapshot remote = local; remote.instance = 2; remote.position[0] = 100;
    models::Pose pose;
    CHECK(pose.Update(local, &remote, 0));
    CHECK(pose.visible && pose.identity == 2 && pose.position[0] == 100);
    remote.position[0] = 200;
    CHECK(pose.Update(local, &remote, .016f));
    CHECK(pose.position[0] > 100 && pose.position[0] < 200);
    // A replacement remote actor must not glide from the previous lifetime's position.
    remote.instance = 3;
    CHECK(pose.Update(local, &remote, .016f) && pose.position[0] == 200);
    remote.position[0] = 1500;
    CHECK(pose.Update(local, &remote, .016f) && pose.position[0] == 1500);
    remote.position[0] = 2201;
    CHECK(!pose.Update(local, &remote, .016f) && !pose.visible);
    {   // on the border the model must not flicker
        coop::Snapshot far = remote;
        models::Pose edge;
        far.position[0] = local.position[0] + 2100; far.position[1] = local.position[1]; far.position[2] = local.position[2];
        CHECK(!edge.Update(local, &far, .016f));
        far.position[0] = local.position[0] + 1990;
        CHECK(edge.Update(local, &far, .016f));
        far.position[0] = local.position[0] + 2100;
        CHECK(edge.Update(local, &far, .016f));
        far.position[0] = local.position[0] + 2210;
        CHECK(!edge.Update(local, &far, .016f));
    }
    remote.position[0] = 200;
    remote.flags |= coop::Dead;
    CHECK(pose.Update(local, &remote, .016f)); // remote death is a visual pose, not a local death event
    remote.flags &= ~coop::Dead;
    strcpy(remote.area, "different_area");
    CHECK(!pose.Update(local, &remote, .016f));
    memset(remote.area, 0, sizeof remote.area); strcpy(remote.area, local.area);
    CHECK(!pose.Update(local, nullptr, .016f)); // stale/disconnected sample
    coop::Snapshot empty;
    CHECK(!pose.Update(empty, &remote, .016f));
    CHECK(!pose.Update(local, &empty, .016f));
    local.flags |= coop::Dead;
    CHECK(!pose.Update(local, &remote, .016f));
    local.flags &= ~coop::Dead;
    remote.position[0] = NAN;
    CHECK(!pose.Update(local, &remote, .016f));
    remote.position[0] = 100;
    remote.yaw = 3.13f;
    CHECK(pose.Update(local, &remote, 0));
    remote.yaw = -3.13f;
    CHECK(pose.Update(local, &remote, .016f));
    CHECK(pose.yaw > 3.13f && pose.yaw < 3.154f); // shortest turn across +/-pi
    remote.position[0] = 200;
    CHECK(pose.Update(local, &remote, NAN) && pose.position[0] == 100);
    CHECK(pose.Update(local, &remote, -1) && pose.position[0] == 100);
    CHECK(pose.Update(local, &remote, 100));
    CHECK(pose.position[0] > 100 && pose.position[0] < 180); // capped frame step
    models::Retry retry;
    uint32_t now = 0xfffffc00;  // the timer wraps during the first wait
    CHECK(retry.Due(now));
    uint32_t waited = 0;
    for (int i = 0; i < 40; ++i) {
        retry.Failed(now);
        CHECK(retry.wait >= 1000 && retry.wait <= 30000 && retry.wait >= waited);
        waited = retry.wait;
        CHECK(!retry.Due(now) && !retry.Due(now + waited - 1) && retry.Due(now + waited));
        now += waited;
    }
    CHECK(waited == 30000);
    retry.Worked();
    CHECK(retry.Due(now));
    retry.Failed(now);
    CHECK(retry.wait == 1000);
    printf("model_state_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

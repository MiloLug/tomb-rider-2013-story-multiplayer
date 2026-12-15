#include <stdio.h>
#include "model_state.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)
int main() {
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
    remote.position[0] = 2001;
    CHECK(!pose.Update(local, &remote, .016f) && !pose.visible);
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
    printf("model_state_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

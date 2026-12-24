#pragma once
#include <stdint.h>
#include "core/peers.h"
#include "core/world.h"
#include "platform/steam.h"

// The text and radar in the corner of the picture.
namespace panel {

struct View {
    bool ready, shooting, details, full, models, preview;
    const coop::Peers& peers;
    const coop::Link* ringing;
    const coop::World& world;
    const coop::Snapshot& local;
    const char* captureReason;
    const steam::Friend* friends;
    int friendCount, selected;  // selected: -1 while the friend list is closed
};
void Show(const View& view, uint32_t now);

}  // namespace panel

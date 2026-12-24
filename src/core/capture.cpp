#include "core/capture.h"

namespace game {
namespace {
struct Memory {
    ReadFn read; void* ctx;
    CaptureInfo& info;
    template<class T> bool Get(uint32_t address, T& out) {
        if (address && address <= UINT32_MAX - sizeof(T) && read(ctx, address, &out, sizeof out)) return true;
        info.failedAddress = address;
        return false;
    }
};
constexpr uint32_t kManager = 0x20c96d8, kMain = 0x1ddc048, kTracker = 0x1ddbe90, kKeptSave = 0x1cdec40, kInstances = 0x1d249e0;

// She hangs on a ledge, pole, rope or ladder. The engine forgets it once the object that carries the ledge is gone.
bool Hangs(Memory& m, uint32_t base, uint32_t player) {
    constexpr uint32_t kHanging = 0x4f480010;  // the engine's own list; she also attaches to beams and cover, on her feet
    uint32_t markup, owner[2], alive[2], kind;
    if (!m.Get(player + 0x1070, markup) || !markup || !m.Get(player + 0x1078, owner)) return false;
    if (!m.Get(markup + 0x28, kind) || !(kind & kHanging)) return false;
    if (!owner[0] && !owner[1]) return true;
    return owner[0] < 3000 && m.Get(base + kInstances + owner[0] * 0xd0 + 0xc8, alive) && !memcmp(owner, alive, sizeof owner);
}
}

bool Capture(ReadFn read, void* ctx, uint32_t base, coop::Snapshot* out, CaptureInfo* info) {
    *out = {};
    CaptureInfo unused;
    CaptureInfo& diag = info ? *info : unused;
    diag = {};
    diag.reason = "invalid-reader";
    if (!read || base > UINT32_MAX - 0x24c2000) return false;
    Memory m{read, ctx, diag};
    coop::Snapshot s{};
    uint32_t manager, count, array, player, instance, location;
    uint8_t dead;
    uint16_t flags;
    diag.reason = "main-state";
    if (!m.Get(base + kMain, diag.mainState) || diag.mainState != 1) return false;
    diag.reason = "level-transition";
    // StatePlayGame::Process runs the game loop for both 0 and 5 (RVA 0x33c9d8).
    if (!m.Get(base + kTracker + 0x101, diag.levelDone) || (diag.levelDone != 0 && diag.levelDone != 5)) return false;
    diag.reason = "game-mode";
    if (!m.Get(base + kTracker + 0xa5, diag.mode) ||
        (diag.mode != 0 && diag.mode != 2 && diag.mode != 4 && diag.mode != 5)) return false;
    diag.reason = "player-manager";
    if (!m.Get(base + kManager, manager) || !manager || manager > UINT32_MAX - 12 ||
        !m.Get(manager, count) || !count || count > 8 ||
        !m.Get(manager + 8, array) || !m.Get(array, player) || !player || player > UINT32_MAX - 0x3170) return false;
    diag.reason = "player-instance";
    if (
        !m.Get(player + 0x2dc4, location) || location != 0 ||
        !m.Get(player + 0x230c, instance) || !instance || instance > UINT32_MAX - 0xc0 ||
        !m.Get(instance + 0x5e, flags) || !(flags & 0x400) || (flags & 1) ||
        !m.Get(instance + 0x48, s.instance)) return false;
    diag.reason = "player-transform";
    if (!m.Get(instance, s.position) || !m.Get(instance + 0x28, s.yaw) ||
        !m.Get(player + 0x21a0, dead) || dead > 1) return false;
    diag.reason = "area-read";
    if (!m.Get(base + kTracker + kBaseAreaOffset, s.area)) return false;

    // Normalize unused tail bytes; do not silently truncate an invalid level name.
    char* end = static_cast<char*>(memchr(s.area, 0, sizeof s.area));
    diag.reason = "area-name";
    if (!end || end == s.area) return false;
    memset(end, 0, sizeof s.area - size_t(end - s.area));
    s.flags = coop::Playing | (dead ? coop::Dead : 0) | (diag.mode == 2 || diag.mode == 4 ? coop::Paused : 0);
    uint32_t global;
    int32_t unit, checkpoint;
    if (m.Get(base + 0x1cdd544, global) && global && global <= UINT32_MAX - 0x98 &&
        m.Get(global + 0x90, unit) && m.Get(global + 0x94, checkpoint) && unit >= 0 && checkpoint >= 0) {
        s.flags |= coop::Checkpoint;
        s.checkpointUnit = unit;
        s.checkpoint = checkpoint;
    }
    if (Hangs(m, base, player)) s.flags |= coop::Busy;
    // Unlike the checkpoint's number, this also changes with a second save at the same camp.
    uint32_t save;
    uint64_t savedAt;
    if (m.Get(base + kKeptSave, save) && m.Get(save, savedAt)) diag.savedAt = savedAt;
    // Detect teardown/replacement between guarded reads. No pointer is retained across ticks.
    diag.failedAddress = 0; // a failure to read these does not invalidate a player sample
    diag.reason = "state-changed";
    uint32_t after;
    uint8_t doneAfter;
    if (!m.Get(base + kMain, after) || after != diag.mainState ||
        !m.Get(base + kTracker + 0x101, doneAfter) || doneAfter != diag.levelDone ||
        !m.Get(base + kManager, after) || after != manager ||
        !m.Get(manager + 8, after) || after != array ||
        !m.Get(array, after) || after != player ||
        !m.Get(player + 0x230c, after) || after != instance ||
        !m.Get(instance + 0x48, after) || after != s.instance) return false;
    diag.reason = "invalid-snapshot";
    if (!coop::Valid(s)) return false;
    *out = s;
    diag.reason = "ok";
    return true;
}
} // namespace game

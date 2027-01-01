#include <stdio.h>
#include <string.h>
#include "core/capture.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)
struct Memory {
    struct Cell { uint32_t address; size_t size; unsigned char data[128]; } cells[60]{};
    int count = 0, calls = 0, failAt = 0;
    bool replace = false;
    game::CaptureInfo info;
    template<class T> void Put(uint32_t address, const T& value) {
        for (int i = 0; i < count; ++i) if (cells[i].address == address) {
            cells[i].size = sizeof value; memcpy(cells[i].data, &value, sizeof value); return;
        }
        auto& c = cells[count++]; c.address = address; c.size = sizeof value;
        memcpy(c.data, &value, sizeof value);
    }
    static bool Read(void* ctx, uint32_t address, void* out, size_t size) {
        auto& m = *static_cast<Memory*>(ctx);
        if (++m.calls == m.failAt) return false;
        for (int i = 0; i < m.count; ++i) {
            const auto& c = m.cells[i];
            if (c.address != address || c.size != size) continue;
            memcpy(out, c.data, size);
            if (m.replace && address == 0x30000 + 0x230c) m.Put(address, uint32_t(0x50000));
            return true;
        }
        return false;
    }
    Memory() {
        Put(0x1ddc048, uint32_t(1)); Put(0x1ddbe90 + 0x101, uint8_t(0));
        Put(0x1ddbe90 + 0xa5, uint8_t(0)); Put(0x20c96d8, uint32_t(0x10000));
        Put(0x10000, uint32_t(1)); Put(0x10008, uint32_t(0x20000));
        Put(0x20000, uint32_t(0x30000)); Put(0x30000 + 0x2dc4, uint32_t(0));
        Put(0x30000 + 0x230c, uint32_t(0x40000)); Put(0x40000 + 0x5e, uint16_t(0x400));
        Put(0x40000 + 0x48, uint32_t(99));
        float pos[3]{100, -200, 300}; Put(0x40000, pos); Put(0x40000 + 0x28, 1.5f);
        Put(0x30000 + 0x21a0, uint8_t(0));
        // First-camp regression: +0x24 was empty; +0x109 contained ac_forest.
        // Literal fixture offsets intentionally do not reuse the production constant.
        char wrongField[128]{}; Put(0x1ddbe90 + 0x24, wrongField);
        char area[128] = "ac_forest"; area[40] = 'x'; Put(0x1ddbe90 + 0x109, area);
        // She is in the second unit of the table; the first is another one, still loading under the same number.
        const uint32_t part[2]{7, 0x1234}, stamp = 0x1234, first[4]{2, 0, 1, 0}, second[4]{2, 0, 0x82, 0x90000};
        const float origin[3]{-3979, 5439, 517};
        Put(0x40000 + 0x50, part); Put(0xe34200 + 7 * 0x30 + 0x24, stamp); Put(0xe34200 + 7 * 0x30 + 0x12, uint16_t(2));
        Put(0x1dc7c00, first); Put(0x1dc7c00 + 0xe4, second); Put(0x90000, uint32_t(0x91000)); Put(0x91010, uint32_t(0x92000)); Put(0x92000, origin);
        Put(0x1cdd544, uint32_t(0x60000)); Put(0x60090, int32_t(12)); Put(0x60094, int32_t(7));
        Put(0x1cdec40, uint32_t(0x70000)); Put(0x70000, uint64_t(0x1dc0000000000005));
    }
    bool Capture(coop::Snapshot& out) { calls = 0; return game::Capture(Read, this, 0, &out, &info); }
};
int main() {
    Memory m;
    coop::Snapshot s;
    CHECK(m.Capture(s));
    CHECK(s.position[1] == -200 && s.yaw == 1.5f && s.instance == 99);
    CHECK(s.flags == (coop::Playing | coop::Checkpoint) && s.checkpoint == 7);
    CHECK(s.area[40] == 0);
    CHECK(strcmp(s.area, "ac_forest") == 0 && strcmp(m.info.reason, "ok") == 0);
    CHECK(m.info.savedAt == 0x1dc0000000000005);
    CHECK(s.unit == 2 && s.origin[0] == -3979 && s.origin[2] == 517);
    { Memory old; old.Put(0xe34200 + 7 * 0x30 + 0x24, uint32_t(0x1235)); CHECK(old.Capture(s) && !s.unit && !s.origin[0]); }  // the record is another thing's by now
    const int reads = m.calls;
    int whole = 0;
    // Every failed guarded read must either invalidate the sample or omit optional checkpoint data.
    for (int i = 1; i <= reads; ++i) {
        Memory broken; broken.failAt = i;
        if (broken.Capture(s)) { const int gone = !(s.flags & coop::Checkpoint) + !broken.info.savedAt + !s.unit; CHECK(s.unit || !s.origin[0]); CHECK(gone < 2); whole += !gone; }
        else {
            CHECK(!s.flags && s.instance == 0 && s.area[0] == 0);
            CHECK(strcmp(broken.info.reason, "ok") != 0 && broken.info.failedAddress != 0);
        }
    }
    CHECK(whole == 1);  // the one read that tells whether she hangs somewhere
    {   // hanging on a ledge: of the level, of a living object, of one that is gone
        Memory hangs; hangs.Put(0x30000 + 0x1070, uint32_t(0x80000)); const uint32_t none[2]{}, thing[2]{5, 77}, other[2]{5, 78}, far[2]{3000, 1};
        hangs.Put(0x30000 + 0x1078, none); hangs.Put(0x80000 + 0x28, uint32_t(0x10000)); CHECK(hangs.Capture(s) && !(s.flags & coop::Busy));  // on a beam
        hangs.Put(0x80000 + 0x28, uint32_t(0x40000000)); CHECK(hangs.Capture(s) && (s.flags & coop::Busy));
        hangs.Put(0x30000 + 0x1078, thing); CHECK(hangs.Capture(s) && !(s.flags & coop::Busy));
        hangs.Put(0x1d249e0 + 5 * 0xd0 + 0xc8, thing); CHECK(hangs.Capture(s) && (s.flags & coop::Busy));
        hangs.Put(0x1d249e0 + 5 * 0xd0 + 0xc8, other); CHECK(hangs.Capture(s) && !(s.flags & coop::Busy));
        hangs.Put(0x30000 + 0x1078, far); hangs.Put(0x1d249e0 + 3000 * 0xd0 + 0xc8, far); CHECK(hangs.Capture(s) && !(s.flags & coop::Busy));
    }
    m.Put(0x1ddc048, uint32_t(3)); CHECK(!m.Capture(s)); CHECK(!s.flags);
    CHECK(strcmp(m.info.reason, "main-state") == 0 && m.info.mainState == 3 && !m.info.failedAddress);
    m.Put(0x1ddc048, uint32_t(1)); m.Put(0x1ddbe90 + 0x101, uint8_t(3)); CHECK(!m.Capture(s));
    m.Put(0x1ddbe90 + 0x101, uint8_t(0)); m.Put(0x1ddbe90 + 0xa5, uint8_t(2));
    m.Put(0x30000 + 0x21a0, uint8_t(1)); CHECK(m.Capture(s));
    CHECK((s.flags & (coop::Dead | coop::Paused)) == (coop::Dead | coop::Paused));
    m.Put(0x30000 + 0x2dc4, uint32_t(1)); CHECK(!m.Capture(s));
    m.Put(0x30000 + 0x2dc4, uint32_t(0));
    m.replace = true; CHECK(!m.Capture(s));
    Memory invalid; float bad[3]{NAN, 0, 0}; invalid.Put(0x40000, bad); CHECK(!invalid.Capture(s));
    Memory unterminated; char area[128]; memset(area, 'a', sizeof area);
    unterminated.Put(0x1ddbe90 + 0x109, area); CHECK(!unterminated.Capture(s));
    Memory overflow; overflow.Put(0x20000, uint32_t(0xfffffff0)); CHECK(!overflow.Capture(s));
    Memory runningFive; runningFive.Put(0x1ddbe90 + 0x101, uint8_t(5)); CHECK(runningFive.Capture(s));
    for (uint8_t transition = 1; transition <= 4; ++transition) {
        runningFive.Put(0x1ddbe90 + 0x101, transition); CHECK(!runningFive.Capture(s));
        CHECK(strcmp(runningFive.info.reason, "level-transition") == 0);
    }
    Memory emptyArea; char empty[128]{}; emptyArea.Put(0x1ddbe90 + 0x109, empty);
    char misleading[128] = "village"; emptyArea.Put(0x1ddbe90 + 0x24, misleading);
    CHECK(!emptyArea.Capture(s)); CHECK(strcmp(emptyArea.info.reason, "area-name") == 0);
    printf("capture_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

#include <stdio.h>
#include "core/animation_capture.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)
using namespace animation;
static coop::Snapshot State() {
    coop::Snapshot s; s.flags = coop::Playing; s.instance = 7; strcpy(s.area, "ac_forest"); return s;
}
static Frame Sample(int count = 81) {
    Frame f; f.state = State(); f.object = 123; f.count = uint16_t(count);
    for (int i = 0; i < count; ++i) {
        float m[16]{1,0,0,0, 0,1,0,0, 0,0,1,0, float(i),3,200,1};
        CHECK(Pack(m, f.state.position, f.bones[i]));
    }
    return f;
}
static void Codec() {
    float m[16]{0,-1,0,0, 1,0,0,0, 0,0,1,0, 1000001.25f,-999999.5f,303.14f,1};
    const float origin[3]{1000000,-1000000,300};
    Bone bone; CHECK(Pack(m, origin, bone));
    float out[16]; Unpack(bone, origin, out);
    for (int i = 0; i < 16; ++i) CHECK(fabsf(m[i] - out[i]) <= .063f);
    const Bone saved = bone;
    m[0] = NAN; CHECK(!Pack(m, origin, bone)); CHECK(!memcmp(&bone, &saved, sizeof bone));
    m[0] = 4; CHECK(!Pack(m, origin, bone));
    m[0] = 1; m[12] = origin[0] + 5000; CHECK(!Pack(m, origin, bone));
    m[12] = origin[0]; m[15] = 0; CHECK(!Pack(m, origin, bone));
}
static void Transport() {
    const Frame f = Sample();
    Chunk parts[3];
    for (int i = 0; i < 3; ++i) CHECK(MakeChunk(f, 9, i, parts[i]));
    Assembler a;
    CHECK(!a.Receive(&parts[2], sizeof(Chunk), 1000, f.state));
    CHECK(!a.Receive(&parts[0], sizeof(Chunk), 1001, f.state));
    CHECK(!a.Receive(&parts[0], sizeof(Chunk), 1002, f.state)); // duplicate
    CHECK(!a.Current(1002, f.state));
    CHECK(a.Receive(&parts[1], sizeof(Chunk), 1003, f.state));
    CHECK(a.Current(1003, f.state) && !memcmp(a.Current(1003, f.state), &f, sizeof f));
    CHECK(!a.Receive(&parts[1], sizeof(Chunk), 1300, f.state));
    CHECK(!a.Current(1504, f.state)); // a duplicate cannot extend freshness
    a.Reset();
    CHECK(!a.Receive(&parts[0], sizeof(Chunk), 2000, f.state));
    CHECK(!a.Receive(&parts[1], sizeof(Chunk), 2251, f.state)); // assembly timed out
    CHECK(!a.Current(2251, f.state));
    for (int i = 0; i < 3; ++i) CHECK(MakeChunk(f, 10, i, parts[i]));
    for (int i = 0; i < 3; ++i) CHECK(a.Receive(&parts[i], sizeof(Chunk), 2300+i, f.state) == (i == 2));
    Chunk bad = parts[0];
    bad.sequence = 11; bad.count = 257; CHECK(!a.Receive(&bad, sizeof bad, 2400, f.state));
    bad = parts[0]; bad.protocol = 2; CHECK(!a.Receive(&bad, sizeof bad, 2400, f.state));
    bad = parts[0]; bad.sequence = 11; bad.part = 7; CHECK(!a.Receive(&bad, sizeof bad, 2400, f.state));
    CHECK(!a.Receive(&parts[0], sizeof(Chunk)-1, 2400, f.state));
    CHECK(!a.Receive(&parts[0], sizeof(Chunk)+1, 2400, f.state));
    bad = parts[2]; bad.sequence = 11; bad.bones[39].values[0] = 1;
    CHECK(!a.Receive(&bad, sizeof bad, 2400, f.state)); // nonzero padding
    bad = parts[0]; bad.sequence = 11; bad.state.instance = 99;
    CHECK(!a.Receive(&bad, sizeof bad, 2400, f.state));
    bad = parts[0]; bad.sequence = 11; bad.state.position[0] = NAN;
    CHECK(!a.Receive(&bad, sizeof bad, 2400, f.state));
    CHECK(a.Current(2400, State()) && !memcmp(a.Current(2400, State()), &f, sizeof f)); // malformed packets preserve last good frame
    a.Reset();
    for (int i = 0; i < 3; ++i) MakeChunk(f, 0xffffffffu, i, parts[i]);
    CHECK(!a.Receive(&parts[0], sizeof(Chunk), 100, f.state));
    bad = parts[1]; bad.state.position[0] = 1;
    CHECK(!a.Receive(&bad, sizeof bad, 101, f.state)); // mixed metadata must not poison pending frame
    CHECK(!a.Receive(&parts[1], sizeof(Chunk), 102, f.state));
    CHECK(a.Receive(&parts[2], sizeof(Chunk), 103, f.state));
    for (int i = 0; i < 3; ++i) MakeChunk(f, 0, i, parts[i]);
    for (int i = 0; i < 3; ++i) CHECK(a.Receive(&parts[i], sizeof(Chunk), 120+i, f.state) == (i == 2));
    // A respawn has a new lifetime, even if its sequence counter starts over.
    Frame respawn = f; respawn.state.instance++;
    CHECK(!a.Current(122, respawn.state));
    for (int i = 0; i < 3; ++i) MakeChunk(respawn, 1, i, parts[i]);
    for (int i = 0; i < 3; ++i) CHECK(a.Receive(&parts[i], sizeof(Chunk), 140+i, respawn.state) == (i == 2));
    // Maximum supported skeleton, all chunks arrive backwards; no truncation.
    const Frame max = Sample(kMaxBones); a.Reset();
    for (int i = Parts(max.count)-1; i >= 0; --i) {
        Chunk p; CHECK(MakeChunk(max, 1, i, p));
        CHECK(a.Receive(&p, sizeof p, 200, max.state) == (i == 0));
    }
    CHECK(a.Current(200, max.state) && !memcmp(a.Current(200, max.state), &max, sizeof max));
}
static unsigned char memory[0x2100000];
struct Fixture {
    int calls = 0, failAt = 0;
    bool replace = false;
    template<class T> void Put(uint32_t address, const T& value) { memcpy(memory + address, &value, sizeof value); }
    static bool Read(void* context, uint32_t address, void* out, size_t size) {
        auto& self = *static_cast<Fixture*>(context);
        if (++self.calls == self.failAt || address >= sizeof memory || size > sizeof memory - address) return false;
        memcpy(out, memory + address, size);
        if (self.replace && address == 0x80000) self.Put(0x30048, uint32_t(8));
        return true;
    }
    void Init() {
        memset(memory, 0, sizeof memory); calls = 0; failAt = 0; replace = false;
        Put(0x20c96d8, uint32_t(0x10000)); Put(0x10008, uint32_t(0x20000)); Put(0x20000, uint32_t(0x40000));
        Put(0x4230c, uint32_t(0x30000)); Put(0x30048, uint32_t(7));
        Put(0x30050, uint32_t(5)); Put(0x30054, uint32_t(44)); Put(0x30040, uint32_t(0x50000));
        Put(0xdd6490+5*0x40+0x3c, uint32_t(44)); Put(0xa0ec10+5*0x80+0x74, uint32_t(44));
        Put(0xa0ec10+5*0x80+0x30, uint32_t(0x80000));
        Put(0x5002e, uint16_t(1)); Put(0x5000c, uint32_t(123)); Put(0x50034, uint32_t(0x60000));
        Put(0x60000, uint32_t(0x70000)); Put(0x70004, uint32_t(3));
        const float pos[3]{100,200,300}; Put(0x30000, pos);
        for (int i = 0; i < 3; ++i) {
            float matrix[16]{1,0,0,0, 0,1,0,0, 0,0,1,0, 100.f+i,202,350,1}; Put(0x80000+i*64, matrix);
        }
    }
};
static void CaptureTests() {
    Fixture m; m.Init(); Frame out; const char* reason = "";
    CHECK(Capture(Fixture::Read, &m, 0, State(), out, &reason));
    CHECK(out.count == 3 && out.object == 123 && out.state.position[0] == 100);
    CHECK(out.bones[0].values[9] == 0 && out.bones[0].values[10] == 16 && out.bones[0].values[11] == 400);
    const int reads = m.calls;
    for (int i = 1; i <= reads; ++i) {
        m.Init(); m.failAt = i;
        CHECK(!Capture(Fixture::Read, &m, 0, State(), out));
        CHECK(!out.count);
    }
    m.Init(); m.replace = true; CHECK(!Capture(Fixture::Read, &m, 0, State(), out));
    m.Init(); m.Put(0x70004, uint32_t(257)); CHECK(!Capture(Fixture::Read, &m, 0, State(), out));
    m.Init(); m.Put(0xa0ec10+5*0x80+0x74, uint32_t(45)); CHECK(!Capture(Fixture::Read, &m, 0, State(), out));
    m.Init(); m.Put(0x80000, float(NAN)); CHECK(!Capture(Fixture::Read, &m, 0, State(), out));
    m.Init(); m.Put(0x7006c, uint32_t(0x90000)); m.Put(0x90000, uint32_t(2));
    CHECK(Capture(Fixture::Read, &m, 0, State(), out) && out.count == 2); // render skeleton overrides model count
}
// A model turning on the spot, drawn at 60 per second from poses 50 ms apart.
static void Faults() {
    const int parents[3]{-1, 0, 1};
    auto turned = [](float degrees, float* m) {
        const float a = degrees * 3.14159265f / 180, c = cosf(a), s = sinf(a);
        for (int i = 0; i < 3; ++i) {
            const float reach = 60.f * float(i);
            const float bone[16]{c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, c*reach, s*reach, 100, 1};
            memcpy(m + i*16, bone, sizeof bone);
        }
    };
    float a[48], b[48], mixed[48];
    turned(0, a); turned(90, b);
    CHECK(BoneFaults(a, a, parents, 3) == 0);
    for (int i = 0; i < 48; ++i) mixed[i] = (a[i] + b[i]) / 2;
    CHECK(BoneFaults(mixed, b, parents, 3) == 3);
    memcpy(mixed, a, sizeof mixed); mixed[2*16 + 12] += 6;
    CHECK(BoneFaults(mixed, a, parents, 3) == 1 && BoneFaults(mixed, a, nullptr, 3) == 0);
    memcpy(mixed, a, sizeof mixed); mixed[16] = NAN;
    CHECK(BoneFaults(mixed, a, parents, 3) == 1);
    memcpy(mixed, a, sizeof mixed); mixed[12] = NAN;
    CHECK(BoneFaults(mixed, a, nullptr, 3) == 1);
}
static void Smoothing() {
    const int parents[3]{-1, 0, 1};
    // One matrix per bone: turned about Z, stretched along X, mirrored in Z; an arm reaching along X.
    auto turned = [](float degrees, float* m) {
        const float a = degrees * 3.14159265f / 180, c = cosf(a), s = sinf(a);
        for (int i = 0; i < 3; ++i) {
            const float reach = 60.f * float(i);
            const float bone[16]{2*c, 2*s, 0, 0, -s, c, 0, 0, 0, 0, -1, 0, c*reach, s*reach, 100, 1};
            memcpy(m + i*16, bone, sizeof bone);
        }
    };
    float a[48], b[48], out[48];
    const float turns[]{20, 90, 150, -170};
    for (float turn : turns) {
        Smoother s;
        turned(0, a); turned(turn, b);
        s.Step(a, parents, 3, 1, out);
        CHECK(!memcmp(out, a, sizeof a) || BoneFaults(out, a, parents, 3) == 0);
        float last = 0;
        for (int i = 0; i < 60; ++i) {
            s.Step(b, parents, 3, .25f, out);
            CHECK(BoneFaults(out, b, parents, 3) == 0);
            const float at = atan2f(out[2*16 + 13], out[2*16 + 12]) * 180 / 3.14159265f;  // the hand goes round, the short way
            CHECK(fabsf(at) >= fabsf(last) - .01f && at * turn >= 0);
            last = at;
        }
        for (int i = 0; i < 48; ++i) CHECK(fabsf(out[i] - b[i]) < .05f);
    }
    {   // half a step is half the turn, for the axes and for the places
        Smoother s;
        float half[48];
        turned(0, a); turned(90, b); turned(45, half);
        s.Step(a, parents, 3, 1, out);
        s.Step(b, parents, 3, .5f, out);
        for (int i = 0; i < 48; ++i) CHECK(fabsf(out[i] - half[i]) < .05f);
    }
    {   // the body moves on while it turns
        Smoother s;
        turned(0, a); turned(0, b);
        for (int i = 0; i < 3; ++i) b[i*16 + 12] += 10;
        s.Step(a, parents, 3, 1, out);
        s.Step(b, parents, 3, .5f, out);
        CHECK(fabsf(out[12] - 5) < .01f && fabsf(out[2*16 + 12] - 125) < .01f);
    }
    {   // a pose without parents still arrives
        const int none[3]{-1, -1, -1};
        Smoother s;
        turned(0, a); turned(90, b);
        s.Step(a, none, 3, 1, out);
        for (int i = 0; i < 60; ++i) s.Step(b, none, 3, .25f, out);
        for (int i = 0; i < 48; ++i) CHECK(fabsf(out[i] - b[i]) < .05f);
    }
}
void Seen() {
    // Turned a quarter around z and twice as large: what is 2 ahead of it in the world is 1 along its own axis.
    const float first[16]{0, 2, 0, 0, -2, 0, 0, 0, 0, 0, 2, 0, 10, 20, 30, 1};
    const float ahead[16]{0, 2, 0, 0, -2, 0, 0, 0, 0, 0, 2, 0, 10, 22, 30, 1};
    float out[16];
    Relative(first, first, out);
    for (int i = 0; i < 16; ++i) CHECK(fabsf(out[i] - (i % 5 ? 0.f : 1.f)) < 1e-5f);
    Relative(first, ahead, out);
    CHECK(fabsf(out[12] - 1) < 1e-5f && fabsf(out[13]) < 1e-5f && fabsf(out[14]) < 1e-5f && out[15] == 1);
}
int main() {
    Seen();
    Faults(); Smoothing();
    Codec(); Transport(); CaptureTests();
    printf("animation_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

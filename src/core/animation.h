#pragma once
#include "core/link.h"

namespace animation {
constexpr uint32_t kMagic = 0x41435254; // TRCA
constexpr int kMaxBones = 256, kBonesPerChunk = 40;
constexpr uint32_t kEveryMs = 50, kFreshMs = 500, kAssemblyMs = 250;
// Column-major affine matrix: 3 basis columns, then translation relative to the avatar position.
// Basis resolution 1/8192, translation resolution 1/8 game unit. No addresses cross the network.
struct Bone { int16_t values[12]{}; };
struct Frame {
    coop::Snapshot state;
    uint32_t object = 0;
    uint16_t model = 0, count = 0;
    Bone bones[kMaxBones]{};
};
struct Chunk {
    uint32_t magic = kMagic;
    uint8_t protocol = coop::kProtocol, reserved = 0, part = 0, parts = 0;
    uint32_t sequence = 0, object = 0;
    uint16_t model = 0, count = 0;
    coop::Snapshot state;
    Bone bones[kBonesPerChunk]{};
};
static_assert(sizeof(Bone) == 24 && sizeof(Chunk) == 1156, "pose wire ABI; bump protocol on change");
static_assert(sizeof(Chunk) <= 1200, "Steam unreliable packet limit");

bool Pack(const float* matrix, const float* origin, Bone& out);
void Unpack(const Bone& bone, const float* origin, float* matrix);
void Relative(const float* first, const float* matrix, float* out);  // seen from the first one, whose axes are at right angles
bool Valid(const Frame& frame);
// Eases a skeleton from pose to pose by turning its bones: averaging the matrices would shorten every bone that turns.
class Smoother {
public:
    // Poses: 16 floats per bone. parents: a bone's parent comes before it; others follow no bone. amount 1 takes the pose.
    void Step(const float* pose, const int* parents, int count, float amount, float* out);
private:
    float turn_[kMaxBones][4]{}, place_[kMaxBones][3]{};
};
struct Fault { int bone = -1; float stretch = 0, off = 0; };  // the worst one: share of the length, units
// Bones that are not finite, more than 5% longer or shorter along an axis than in the pose they are blended towards, or
// more than 5 units off its distance to their parent. Both poses: 16 floats per bone; parents may be null.
int BoneFaults(const float* blended, const float* pose, const int* parents, int count, Fault* worst = nullptr);
bool MakeChunk(const Frame& frame, uint32_t sequence, int part, Chunk& out);
inline int Parts(int bones) { return (bones + kBonesPerChunk - 1) / kBonesPerChunk; }
inline bool SameActor(const coop::Snapshot& a, const coop::Snapshot& b) {
    return a.instance == b.instance && coop::SameArea(a, b);
}

// Bounded, one in-flight frame per peer. Incomplete/old frames never reach rendering.
class Assembler {
public:
    bool Receive(const void* data, size_t size, uint32_t now, const coop::Snapshot& expected);
    const Frame* Current(uint32_t now, const coop::Snapshot& expected) const;
    void Reset() { *this = {}; }
private:
    Frame pending_, complete_;
    uint32_t sequence_ = 0, started_ = 0, completedAt_ = 0, mask_ = 0;
    bool startedFrame_ = false, haveComplete_ = false;
};
} // namespace animation

#include "animation.h"

namespace animation {
bool Pack(const float* matrix, const float* origin, Bone& out) {
    Bone result;
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 3; ++r) {
        const float v = matrix[c*4+r] - (c == 3 ? origin[r] : 0.f);
        const float scaled = v * (c == 3 ? 8.f : 8192.f);
        if (!isfinite(scaled) || fabsf(scaled) > 32767.f) return false;
        result.values[c*3+r] = int16_t(lroundf(scaled));
    }
    for (int c = 0; c < 4; ++c)
        if (!isfinite(matrix[c*4+3]) || fabsf(matrix[c*4+3] - (c == 3 ? 1.f : 0.f)) > .01f) return false;
    out = result;
    return true;
}
void Unpack(const Bone& bone, const float* origin, float* matrix) {
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 3; ++r)
            matrix[c*4+r] = float(bone.values[c*3+r]) / (c == 3 ? 8.f : 8192.f) + (c == 3 ? origin[r] : 0.f);
        matrix[c*4+3] = c == 3 ? 1.f : 0.f;
    }
}
bool Valid(const Frame& frame) {
    return frame.count > 0 && frame.count <= kMaxBones && frame.model < 128 && frame.object &&
           (frame.state.flags & coop::Playing) && coop::Valid(frame.state);
}
bool MakeChunk(const Frame& frame, uint32_t sequence, int part, Chunk& out) {
    if (!Valid(frame) || part < 0 || part >= Parts(frame.count)) return false;
    out = {};
    out.part = uint8_t(part); out.parts = uint8_t(Parts(frame.count)); out.sequence = sequence;
    out.object = frame.object; out.model = frame.model; out.count = frame.count; out.state = frame.state;
    const int first = part*kBonesPerChunk;
    const int n = frame.count - first < kBonesPerChunk ? frame.count - first : kBonesPerChunk;
    memcpy(out.bones, frame.bones + first, n*sizeof(Bone));
    return true;
}
bool Assembler::Receive(const void* data, size_t size, uint32_t now, const coop::Snapshot& expected) {
    if (!data || size != sizeof(Chunk) || !coop::Valid(expected)) return false;
    Chunk p; memcpy(&p, data, sizeof p);
    if (p.magic != kMagic || p.protocol != coop::kProtocol || p.reserved || !p.object || p.model >= 128 ||
        !p.count || p.count > kMaxBones || p.parts != Parts(p.count) || p.part >= p.parts ||
        !coop::Valid(p.state) || !SameActor(p.state, expected)) return false;
    const int first = p.part*kBonesPerChunk;
    const int n = p.count - first < kBonesPerChunk ? p.count - first : kBonesPerChunk;
    const Bone empty{};
    for (int i = n; i < kBonesPerChunk; ++i) if (memcmp(&p.bones[i], &empty, sizeof empty)) return false;
    if (startedFrame_ && !SameActor(pending_.state, expected)) Reset();
    if (!startedFrame_ || int32_t(p.sequence - sequence_) > 0) {
        pending_ = {}; pending_.state = p.state; pending_.object = p.object;
        pending_.model = p.model; pending_.count = p.count;
        sequence_ = p.sequence; started_ = now; mask_ = 0; startedFrame_ = true;
    }
    if (p.sequence != sequence_ || now - started_ > kAssemblyMs ||
        p.object != pending_.object || p.model != pending_.model || p.count != pending_.count ||
        memcmp(&p.state, &pending_.state, sizeof p.state) || (mask_ & (1u << p.part))) return false;
    memcpy(pending_.bones + first, p.bones, n*sizeof(Bone));
    mask_ |= 1u << p.part;
    if (mask_ != (1u << p.parts) - 1) return false;
    complete_ = pending_; completedAt_ = now; haveComplete_ = true;
    return true;
}
const Frame* Assembler::Current(uint32_t now, const coop::Snapshot& expected) const {
    return haveComplete_ && now - completedAt_ <= kFreshMs && SameActor(complete_.state, expected)
        ? &complete_ : nullptr;
}
} // namespace animation

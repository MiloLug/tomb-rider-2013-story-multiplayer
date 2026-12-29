#include "core/animation.h"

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
void Relative(const float* first, const float* matrix, float* out) {
    for (int c = 0; c < 4; ++c) {
        const float* from = matrix + c * 4;
        const float v[3]{from[0] - (c == 3 ? first[12] : 0), from[1] - (c == 3 ? first[13] : 0), from[2] - (c == 3 ? first[14] : 0)};
        for (int r = 0; r < 3; ++r) {
            const float* axis = first + r * 4;
            const float length = axis[0]*axis[0] + axis[1]*axis[1] + axis[2]*axis[2];
            out[c*4+r] = length > 0 ? (v[0]*axis[0] + v[1]*axis[1] + v[2]*axis[2]) / length : 0;
        }
        out[c*4+3] = c == 3 ? 1.f : 0.f;
    }
}
namespace {
struct Quat { float x, y, z, w; };
Quat Times(Quat a, Quat b) {
    return {a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y, a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x,
            a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w, a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z};
}
void Rotate(Quat q, const float* v, float* out) {
    const float tx = 2*(q.y*v[2] - q.z*v[1]), ty = 2*(q.z*v[0] - q.x*v[2]), tz = 2*(q.x*v[1] - q.y*v[0]);
    const float x = v[0] + q.w*tx + q.y*tz - q.z*ty, y = v[1] + q.w*ty + q.z*tx - q.x*tz, z = v[2] + q.w*tz + q.x*ty - q.y*tx;
    out[0] = x; out[1] = y; out[2] = z;
}
// The direction of the first two axes; their lengths and a mirrored third axis do not matter.
Quat Direction(const float* m) {
    float a[3], b[3], c[3];
    const float la = sqrtf(m[0]*m[0] + m[1]*m[1] + m[2]*m[2]);
    if (!(la > 1e-6f)) return {0, 0, 0, 1};
    for (int i = 0; i < 3; ++i) a[i] = m[i] / la;
    const float along = m[4]*a[0] + m[5]*a[1] + m[6]*a[2];
    for (int i = 0; i < 3; ++i) b[i] = m[4+i] - along * a[i];
    const float lb = sqrtf(b[0]*b[0] + b[1]*b[1] + b[2]*b[2]);
    if (!(lb > 1e-6f)) return {0, 0, 0, 1};
    for (float& v : b) v /= lb;
    c[0] = a[1]*b[2] - a[2]*b[1]; c[1] = a[2]*b[0] - a[0]*b[2]; c[2] = a[0]*b[1] - a[1]*b[0];
    const float trace = a[0] + b[1] + c[2];
    Quat q;
    if (trace > 0) { const float s = 2*sqrtf(trace + 1); q = {(b[2]-c[1])/s, (c[0]-a[2])/s, (a[1]-b[0])/s, s/4}; }
    else if (a[0] > b[1] && a[0] > c[2]) { const float s = 2*sqrtf(1 + a[0] - b[1] - c[2]); q = {s/4, (b[0]+a[1])/s, (c[0]+a[2])/s, (b[2]-c[1])/s}; }
    else if (b[1] > c[2]) { const float s = 2*sqrtf(1 + b[1] - a[0] - c[2]); q = {(b[0]+a[1])/s, s/4, (c[1]+b[2])/s, (c[0]-a[2])/s}; }
    else { const float s = 2*sqrtf(1 + c[2] - a[0] - b[1]); q = {(c[0]+a[2])/s, (c[1]+b[2])/s, s/4, (a[1]-b[0])/s}; }
    return q;
}
Quat Between(Quat from, Quat to, float amount) {
    const float sign = from.x*to.x + from.y*to.y + from.z*to.z + from.w*to.w < 0 ? -1.f : 1.f, keep = (1 - amount) * sign;
    const Quat q{from.x*keep + to.x*amount, from.y*keep + to.y*amount, from.z*keep + to.z*amount, from.w*keep + to.w*amount};
    const float length = sqrtf(q.x*q.x + q.y*q.y + q.z*q.z + q.w*q.w);
    return length > 1e-6f ? Quat{q.x/length, q.y/length, q.z/length, q.w/length} : to;
}
} // namespace
void Smoother::Step(const float* pose, const int* parents, int count, float amount, float* out) {
    static_assert(sizeof(Quat) == sizeof turn_[0], "stored as four floats");
    Quat late[kMaxBones];  // how far each bone is still turned away from the pose
    for (int bone = 0; bone < count && bone < kMaxBones; ++bone) {
        const float* m = pose + bone*16;
        float* o = out + bone*16;
        const Quat wanted = Direction(m);
        Quat shown;
        memcpy(&shown, turn_[bone], sizeof shown);
        shown = amount >= 1 ? wanted : Between(shown, wanted, amount);
        memcpy(turn_[bone], &shown, sizeof shown);
        late[bone] = Times(shown, {-wanted.x, -wanted.y, -wanted.z, wanted.w});
        memcpy(o, m, 16 * sizeof *o);
        for (int axis = 0; axis < 3; ++axis) Rotate(late[bone], m + axis*4, o + axis*4);
        const int parent = parents[bone];
        if (parent >= 0 && parent < bone) {
            const float* p = pose + parent*16;
            const float reach[3]{m[12] - p[12], m[13] - p[13], m[14] - p[14]};
            Rotate(late[parent], reach, o + 12);
            for (int i = 0; i < 3; ++i) o[12+i] += out[parent*16 + 12 + i];
        } else for (int i = 0; i < 3; ++i) o[12+i] = amount >= 1 ? m[12+i] : place_[bone][i] + (m[12+i] - place_[bone][i]) * amount;
        memcpy(place_[bone], o + 12, sizeof place_[bone]);
    }
}
int BoneFaults(const float* blended, const float* pose, const int* parents, int count, Fault* worst) {
    auto length = [](const float* v) { return sqrtf(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]); };
    auto apart = [&](const float* m, int a, int b) {
        const float d[3]{m[a*16+12] - m[b*16+12], m[a*16+13] - m[b*16+13], m[a*16+14] - m[b*16+14]};
        return length(d);
    };
    int faults = 0;
    for (int bone = 0; bone < count; ++bone) {
        const float* m = blended + bone*16;
        bool good = true;
        float stretch = 0, off = 0;
        for (int i = 0; i < 16; ++i) good &= bool(isfinite(m[i]));
        for (int axis = 0; good && axis < 3; ++axis) {
            const float wanted = length(pose + bone*16 + axis*4), off = fabsf(length(m + axis*4) - wanted);
            stretch = fmaxf(stretch, wanted > 0 ? off / wanted : off);
            good = off <= .05f * wanted + .001f;
        }
        const int parent = parents ? parents[bone] : -1;
        if (good && parent >= 0 && parent < count) off = fabsf(apart(blended, bone, parent) - apart(pose, bone, parent));
        good &= off <= 5.f;
        if (!good && worst && (worst->bone < 0 || stretch > worst->stretch || off > worst->off)) *worst = {bone, stretch, off};
        faults += !good;
    }
    return faults;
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

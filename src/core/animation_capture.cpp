#include "core/animation_capture.h"
#include "core/addresses.h"

namespace animation {

namespace at = engine::at;

namespace {
struct Memory {
    game::ReadFn read; void* context;
    bool Bytes(uint32_t address, void* out, size_t size) const {
        return read && address && size <= UINT32_MAX && address <= UINT32_MAX - size &&
               read(context, address, out, size);
    }
    template<class T> bool Get(uint32_t address, T& out) const { return Bytes(address, &out, sizeof out); }
};
}
bool ReadRig(game::ReadFn read, void* context, uint32_t base, uint32_t instance, Rig& out) {
    out = {};
    if (base > UINT32_MAX - at::kImageSize || !instance || instance > UINT32_MAX - 0xd0) return false;
    Memory m{read, context};
    Rig r; r.instance = instance;
    uint32_t salt, modelArray, count, skeleton;
    uint16_t modelCount, flags;
    int8_t modelIndex;
    if (!m.Get(instance + 0x50, r.index) || r.index >= at::kInstanceMax || !m.Get(instance + 0x54, r.salt) || !r.salt ||
        !m.Get(instance + 0x5e, flags) || (flags & 1) ||
        !m.Get(instance + 0x40, r.object) || !r.object || r.object > UINT32_MAX - 0x50) return false;
    const uint32_t mesh = base + at::kMeshes + r.index*at::kMeshSize;
    r.transform = base + at::kTransforms + r.index*at::kTransformSize;
    if (!m.Get(mesh + 0x3c, salt) || salt != r.salt || !m.Get(r.transform + 0x74, salt) || salt != r.salt ||
        !m.Get(mesh + 0x14, modelIndex) || modelIndex < 0 || !m.Get(r.object + 0x2e, modelCount) ||
        modelIndex >= modelCount || !m.Get(r.object + 0xc, r.objectId) || !r.objectId ||
        !m.Get(r.object + 0x34, modelArray) || !modelArray || modelArray > UINT32_MAX - 512 ||
        !m.Get(modelArray + uint32_t(modelIndex)*4, r.model) || !r.model || r.model > UINT32_MAX - 0x70 ||
        !m.Get(r.model + 0x6c, skeleton)) return false;
    if (skeleton) { if (!m.Get(skeleton, count)) return false; }
    else if (!m.Get(r.model + 4, count)) return false;
    if (!count || count > kMaxBones || !m.Get(r.transform + 0x30, r.matrices) || !r.matrices ||
        r.matrices > UINT32_MAX - count*64) return false;
    r.modelIndex = uint16_t(modelIndex); r.count = uint16_t(count); out = r;
    return true;
}
bool Capture(game::ReadFn read, void* context, uint32_t base, const coop::Snapshot& state,
             Frame& out, const char** reason) {
    out = {};
    const char* unused = nullptr;
    const char*& why = reason ? *reason : unused;
    why = "no player state";
    if (!(state.flags & coop::Playing) || !coop::Valid(state) || base > UINT32_MAX - at::kImageSize) return false;
    Memory m{read, context};
    uint32_t manager, array, player, instance, identity, after;
    why = "player changed";
    if (!m.Get(base + at::kPlayers, manager) || !manager || manager > UINT32_MAX - 12 ||
        !m.Get(manager + 8, array) || !m.Get(array, player) || !player || player > UINT32_MAX - 0x3170 ||
        !m.Get(player + 0x230c, instance) || !instance || instance > UINT32_MAX - 0xd0 ||
        !m.Get(instance + 0x48, identity) || identity != state.instance) return false;
    Rig rig;
    why = "skeleton unavailable";
    if (!ReadRig(read, context, base, instance, rig)) return false;
    Frame result;
    result.state = state; result.object = rig.objectId; result.model = rig.modelIndex; result.count = rig.count;
    float matrices[kMaxBones][16];
    why = "bone matrices unavailable";
    if (!m.Get(instance, result.state.position) || !m.Get(instance + 0x28, result.state.yaw) ||
        !m.Bytes(rig.matrices, matrices, rig.count*64)) return false;
    why = "bone matrix outside limits";
    for (int i = 0; i < rig.count; ++i) if (!Pack(matrices[i], result.state.position, result.bones[i])) return false;
    why = "skeleton changed";
    Rig checked;
    if (!ReadRig(read, context, base, instance, checked) || memcmp(&rig, &checked, sizeof rig) ||
        !m.Get(player + 0x230c, after) || after != instance ||
        !m.Get(instance + 0x48, after) || after != identity || !Valid(result)) return false;
    out = result; why = "ok";
    return true;
}
} // namespace animation

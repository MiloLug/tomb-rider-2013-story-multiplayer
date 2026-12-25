#include "selftest/ledges.h"

#include <math.h>
#include <stdio.h>
#include <initializer_list>

#include "engine/engine.h"
#include "platform/log.h"
#include "selftest/hands.h"
#include "selftest/stage.h"

namespace ledges {
namespace {

using namespace engine;

constexpr uint32_t kLedge = 0x40000000, kLadder = 0x400000, kRope = 0x80000;
constexpr uint32_t kBoxes = 3000;  // the engine's pool
const struct { uint32_t flag; const char* name; } kKinds[] = {
    {kLedge, "ledge"}, {0x8000000, "pole"}, {0x4000000, "vertical pole"}, {0x2000000, "horizontal pole"},
    {0x1000000, "zipline"}, {kLadder, "ladder"}, {kRope, "rope"},
};

const char* Kind(uint32_t flags) {
    for (const auto& kind : kKinds) if (flags & kind.flag) return kind.name;
    return nullptr;
}

// The nearest point of the segment, seen from above.
float Away(const Vector& a, const Vector& b) {
    const float x = b.x - a.x, y = b.y - a.y, length = x * x + y * y;
    float t = length > 0 ? ((stage::lara[0] - a.x) * x + (stage::lara[1] - a.y) * y) / length : 0;
    t = fmaxf(0, fminf(1, t));
    return hypotf(a.x + t * x - stage::lara[0], a.y + t * y - stage::lara[1]);
}

}  // namespace

void Log(float within) {
    const uintptr_t manager = Function<uintptr_t (__cdecl*)()>(0x308570)();
    float home[3];
    stage::FromHome(0, 0, home);
    uint32_t seen = 0;
    for (const uint32_t list : {0x1cu, 0x14u}) {  // of the level, and of its objects
        uintptr_t box = Get<uint32_t>(manager + list);
        for (uint32_t n = 0; box && n < kBoxes; ++n, box = Get<uint32_t>(box + 4)) {
            const uint32_t flags = Get<uint32_t>(box + 0x28);
            const char* kind = Kind(flags);
            if (!kind || !Get<uint32_t>(box + 0x20)) continue;
            void* self = reinterpret_cast<void*>(box);
            const uint32_t stream = Get<uint32_t>(box + 0x48);
            const bool usable = Function<bool (__thiscall*)(void*)>(0x30be60)(self) && !(stream && Get<uint8_t>(stream + 9));
            const int segments = flags & kRope ? 1 : Get<int>(box + 0x40);
            for (int i = 0; i < segments; ++i) {
                Vector a, b, out{};
                if (!Function<bool (__thiscall*)(void*, int, Vector*, Vector*)>(0x309f00)(self, i, &a, &b)) break;
                if (Away(a, b) > within) continue;
                char faces[24] = "";
                if (flags & kLedge) {
                    Function<Vector* (__thiscall*)(void*, Vector*, int)>(0x309080)(self, &out, i);
                    snprintf(faces, sizeof faces, ", faces %.0f", double(atan2f(out.y, out.x) * hands::kDegrees));
                }
                ::Log("ledges: %s %x part %d, %.0f %.0f %.0f to %.0f %.0f %.0f from home%s%s", kind, unsigned(box), i,
                      double(a.x - home[0]), double(a.y - home[1]), double(a.z - home[2]), double(b.x - home[0]), double(b.y - home[1]), double(b.z - home[2]),
                      faces, usable ? "" : ", switched off");
                ++seen;
            }
        }
    }
    ::Log("ledges: %u within %.0f", seen, double(within));
}

}  // namespace ledges

#include "engine/game.h"
#include "core/capture.h"
#include "engine/engine.h"

#include <string.h>
#include <windows.h>

// Offsets: notes/tr2013-modding-knowledge (animation-camera-input, player-and-instances, types,
// ui-render-loader).
namespace game {
namespace {

constexpr DWORD kTimeDateStamp = 0x632CE0FA;
constexpr DWORD kSizeOfImage = 0x24C2000;
constexpr uint32_t kShotIncrementRva = 0x43AE2F;
constexpr uint8_t kShotIncrement[] = {0xff, 0x80, 0x08, 0x05, 0x00, 0x00};  // inc [eax+0x508]
constexpr uint32_t kRendererRva = 0x1712664;

}  // namespace

bool ReadSnapshot(const uint8_t* base, coop::Snapshot* out, CaptureInfo* info) {
    return Capture(engine::ReadBytes, nullptr, uint32_t(reinterpret_cast<uintptr_t>(base)), out, info);
}

bool Matches(const uint8_t* base) {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp || nt->OptionalHeader.SizeOfImage != kSizeOfImage)
        return false;
    // Independent check in the game's level-name writer: add edi, imm32.
    // A wrong capture offset now fails against the EXE, not only a matching fake-memory fixture.
    const uint8_t addEdi[] = {0x81, 0xc7};
    uint32_t areaOffset;
    memcpy(&areaOffset, base + 0x33fab2, sizeof areaOffset);
    return memcmp(base + kShotIncrementRva, kShotIncrement, sizeof kShotIncrement) == 0 &&
           memcmp(base + 0x33fab0, addEdi, sizeof addEdi) == 0 && areaOffset == kBaseAreaOffset;
}

int Renderer() {
    uint32_t value = 0;
    return engine::Read(engine::Base() + kRendererRva, value) && value <= 1 ? int(value) : -1;
}

bool ReadShots(uint32_t* owner, uint32_t* count) {
    const uintptr_t player = engine::LaraPlayer();
    const uint32_t combat = player ? engine::Get<uint32_t>(player + 0x2314) : 0;
    if (!combat || !engine::Read(combat + 0x508, *count)) return false;
    *owner = combat;
    return true;
}

}  // namespace game

#include "engine/game.h"
#include "core/capture.h"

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
constexpr uint32_t kPlayerManagerRva = 0x20C96D8;
constexpr uint32_t kRendererRva = 0x1712664;

// Game pointers go stale across level loads, so a bad one must fail instead of faulting.
bool Read(uint32_t address, uint32_t* out) {
    SIZE_T got = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(address)),
                                        out, sizeof *out, &got) && got == sizeof *out;
}

uint32_t Address(const uint8_t* base, uint32_t rva) {
    return uint32_t(reinterpret_cast<uintptr_t>(base)) + rva;
}

}  // namespace

bool ReadSnapshot(const uint8_t* base, coop::Snapshot* out, CaptureInfo* info) {
    return Capture([](void*, uint32_t address, void* dst, size_t size) {
        SIZE_T got = 0;
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(address)),
                                 dst, size, &got) && got == size;
    }, nullptr, uint32_t(reinterpret_cast<uintptr_t>(base)), out, info);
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

int Renderer(const uint8_t* base) {
    uint32_t value = 0;
    return Read(Address(base, kRendererRva), &value) && value <= 1 ? int(value) : -1;
}

bool ReadShots(const uint8_t* base, uint32_t* owner, uint32_t* count) {
    uint32_t manager = 0, players = 0, data = 0, player = 0, combat = 0;
    if (!Read(Address(base, kPlayerManagerRva), &manager) || !Read(manager, &players) || !players) return false;
    if (!Read(manager + 8, &data) || !Read(data, &player) || !Read(player + 0x2314, &combat)) return false;
    if (!Read(combat + 0x508, count)) return false;
    *owner = combat;
    return true;
}

}  // namespace game

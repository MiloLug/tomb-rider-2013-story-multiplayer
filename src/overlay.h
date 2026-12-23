#pragma once
#include <wchar.h>

struct IDXGISwapChain;

namespace overlay {

constexpr int kLines = 12;
constexpr int kLineChars = 96;
constexpr int kMargin = 16;  // panel position from the top left corner

enum class Color : unsigned char { grey, green, blue };

struct Panel {
    Color color = Color::grey;
    wchar_t lines[kLines][kLineChars] = {};  // the first empty line ends the text
    bool radar = false;
    struct Blip { int x = 0, y = 0; bool visible = false, dead = false; } blips[3];
};

// Swaps the Present slot shared by all DirectX 11 swap chains.
bool Install();
void Publish(const Panel& panel);
void Draw(IDXGISwapChain* chain);
unsigned long Frames();
#ifdef TRCOOP_AUTOTEST
void AfterDraw(void (*visit)(IDXGISwapChain*));  // called before every Present, on its thread
#endif

}  // namespace overlay

#include "platform/overlay.h"

#include <d3d11.h>
#include <stdint.h>
#include <string.h>

#include "platform/log.h"

namespace overlay {
namespace {

using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);

PresentFn g_present;
volatile LONG g_frames;
#ifdef TRCOOP_AUTOTEST
void (*g_afterDraw)(IDXGISwapChain*);
#endif

SRWLOCK g_lock = SRWLOCK_INIT;
Panel g_panel;
unsigned g_version = 1;

// Touched only by the presenting thread.
struct {
    ID3D11Device* device;
    ID3D11Texture2D* texture;
    DXGI_FORMAT format;
    int textHeight, width, height;
    unsigned version;
} g_cache;

DXGI_FORMAT Family(DXGI_FORMAT format) {
    switch (format) {
        case DXGI_FORMAT_R8G8B8A8_UNORM:
        case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case DXGI_FORMAT_B8G8R8A8_UNORM:
        case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: return DXGI_FORMAT_B8G8R8A8_UNORM;
        case DXGI_FORMAT_R10G10B10A2_UNORM: return DXGI_FORMAT_R10G10B10A2_UNORM;
        default: return DXGI_FORMAT_UNKNOWN;
    }
}

uint32_t Convert(uint32_t bgrx, DXGI_FORMAT format) {
    const uint32_t r = (bgrx >> 16) & 0xff, g = (bgrx >> 8) & 0xff, b = bgrx & 0xff;
    if (format == DXGI_FORMAT_R10G10B10A2_UNORM)
        return 0xC0000000u | ((b * 1023 / 255) << 20) | ((g * 1023 / 255) << 10) | (r * 1023 / 255);
    if (format == DXGI_FORMAT_R8G8B8A8_UNORM) return 0xff000000u | (b << 16) | (g << 8) | r;
    return 0xff000000u | bgrx;
}

void Paint(HDC dc, const Panel& panel) {
    const int w = g_cache.width, h = g_cache.height, text = g_cache.textHeight;
    RECT all{0, 0, w, h};
    HBRUSH back = CreateSolidBrush(RGB(16, 16, 16));
    FillRect(dc, &all, back);
    DeleteObject(back);

    const COLORREF colors[] = {RGB(110, 110, 110), RGB(0, 200, 60), RGB(0, 110, 255)};
    const int side = text * 3, pad = text / 2;
    RECT square{pad, pad, pad + side, pad + side};
    HBRUSH fill = CreateSolidBrush(colors[int(panel.color)]);
    FillRect(dc, &square, fill);
    DeleteObject(fill);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(235, 235, 235));
    if (panel.radar) {
        const int cx = pad + side / 2, cy = pad + side / 2, radius = side / 2 - 7;
        MoveToEx(dc, cx, pad, nullptr); LineTo(dc, cx, pad + side);
        MoveToEx(dc, pad, cy, nullptr); LineTo(dc, pad + side, cy);
        RECT local{cx - 2, cy - 2, cx + 3, cy + 3};
        FillRect(dc, &local, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        for (int i = 0; i < 3; ++i) {
            const auto& b = panel.blips[i];
            if (!b.visible) continue;
            const int x = cx + b.x * radius / 1000, y = cy - b.y * radius / 1000;
            HBRUSH dot = CreateSolidBrush(b.dead ? RGB(255, 75, 75) : RGB(255, 220, 30));
            RECT rect{x - 3, y - 3, x + 4, y + 4};
            FillRect(dc, &rect, dot); DeleteObject(dot);
            wchar_t label[] = {wchar_t(L'1' + i), 0};
            TextOutW(dc, x + 3, y - text, label, 1);
        }
    }
    for (int i = 0; i < kLines && panel.lines[i][0]; i++) {
        RECT line{square.right + pad, pad + i * (text + 4), w - pad, pad + (i + 1) * (text + 4)};
        DrawTextW(dc, panel.lines[i], -1, &line, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
}

// GDI renders the panel so that any Steam name draws with the system font fallback.
void Upload(ID3D11DeviceContext* context, const Panel& panel) {
    const int w = g_cache.width, h = g_cache.height;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap) {
        DeleteDC(dc);
        return;
    }
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    HFONT font = CreateFontW(-g_cache.textHeight, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(dc, font);

    Paint(dc, panel);
    GdiFlush();

    uint32_t* pixels = static_cast<uint32_t*>(bits);
    for (int i = 0; i < w * h; i++) pixels[i] = Convert(pixels[i], g_cache.format);
    context->UpdateSubresource(g_cache.texture, 0, nullptr, pixels, UINT(w) * 4, 0);

    SelectObject(dc, oldFont);
    SelectObject(dc, oldBitmap);
    DeleteObject(font);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

void Release() {
    if (g_cache.texture) g_cache.texture->Release();
    if (g_cache.device) g_cache.device->Release();
    g_cache = {};
}

HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* chain, UINT sync, UINT flags) {
    if (!(flags & DXGI_PRESENT_TEST)) {
        if (InterlockedIncrement(&g_frames) == 1) Log("present: first frame, thread %lu", GetCurrentThreadId());
        Draw(chain);
#ifdef TRCOOP_AUTOTEST
        if (g_afterDraw) g_afterDraw(chain);
#endif
    }
    return g_present(chain, sync, flags);
}

}  // namespace

void Publish(const Panel& panel) {
    AcquireSRWLockExclusive(&g_lock);
    // Member by member: the padding after color holds whatever the stack had.
    bool changed = g_panel.radar != panel.radar;
    for (int i = 0; i < 3; ++i) {
        const auto& a = g_panel.blips[i]; const auto& b = panel.blips[i];
        changed |= a.x != b.x || a.y != b.y || a.visible != b.visible || a.dead != b.dead;
    }
    if (changed || g_panel.color != panel.color || memcmp(g_panel.lines, panel.lines, sizeof panel.lines) != 0) {
        g_panel = panel;
        g_version++;
    }
    ReleaseSRWLockExclusive(&g_lock);
}

unsigned long Frames() { return g_frames; }
#ifdef TRCOOP_AUTOTEST
void AfterDraw(void (*visit)(IDXGISwapChain*)) { g_afterDraw = visit; }
#endif

void Draw(IDXGISwapChain* chain) {
    ID3D11Device* device = nullptr;
    ID3D11Texture2D* target = nullptr;
    ID3D11DeviceContext* context = nullptr;
    if (FAILED(chain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&device)))) return;
    device->GetImmediateContext(&context);
    // Held only for this call, or ResizeBuffers would fail.
    if (SUCCEEDED(chain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&target)))) {
        D3D11_TEXTURE2D_DESC desc;
        target->GetDesc(&desc);
        const DXGI_FORMAT family = Family(desc.Format);
        const int text = desc.Height / 50 > 14 ? int(desc.Height / 50) : 14;
        const int width = text * 24 + 2 * text, height = kLines * (text + 4) + text;
        const bool fits = desc.SampleDesc.Count == 1 && family != DXGI_FORMAT_UNKNOWN &&
                          width + kMargin <= int(desc.Width) && height + kMargin <= int(desc.Height);

        static DXGI_FORMAT logged = DXGI_FORMAT_UNKNOWN;
        if (logged != desc.Format) {
            logged = desc.Format;
            Log("present: back buffer %ux%u format %d samples %u%s", desc.Width, desc.Height, int(desc.Format),
                desc.SampleDesc.Count, fits ? "" : " (unsupported, panel not drawn)");
        }

        if (fits) {
            if (g_cache.device != device || g_cache.format != family || g_cache.textHeight != text) {
                Release();
                D3D11_TEXTURE2D_DESC own{};
                own.Width = width;
                own.Height = height;
                own.MipLevels = own.ArraySize = 1;
                own.Format = family;
                own.SampleDesc.Count = 1;
                if (SUCCEEDED(device->CreateTexture2D(&own, nullptr, &g_cache.texture))) {
                    device->AddRef();
                    g_cache.device = device;
                    g_cache.format = family;
                    g_cache.textHeight = text;
                    g_cache.width = width;
                    g_cache.height = height;
                }
            }
            if (g_cache.texture) {
                Panel panel;
                AcquireSRWLockShared(&g_lock);
                const unsigned version = g_version;
                const bool stale = version != g_cache.version;
                if (stale) panel = g_panel;
                ReleaseSRWLockShared(&g_lock);
                if (stale) {
                    Upload(context, panel);
                    g_cache.version = version;
                }
                context->CopySubresourceRegion(target, 0, kMargin, kMargin, 0, g_cache.texture, 0, nullptr);
            }
        }
        target->Release();
    }
    context->Release();
    device->Release();
}

bool Install() {
    HMODULE d3d11 = LoadLibraryW(L"d3d11.dll");
    const auto create = d3d11 ? reinterpret_cast<PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN>(
                                    reinterpret_cast<void*>(GetProcAddress(d3d11, "D3D11CreateDeviceAndSwapChain")))
                              : nullptr;
    if (!create) return false;

    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 8, 8, nullptr, nullptr, nullptr, nullptr);
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount = 1;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = window;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;

    IDXGISwapChain* chain = nullptr;
    ID3D11Device* device = nullptr;
    const HRESULT hr = create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &desc,
                              &chain, &device, nullptr, nullptr);
    bool hooked = false;
    if (SUCCEEDED(hr)) {
        void** slot = *reinterpret_cast<void***>(chain) + 8;  // IDXGISwapChain::Present
        DWORD old;
        if (VirtualProtect(slot, sizeof *slot, PAGE_EXECUTE_READWRITE, &old)) {
            g_present = reinterpret_cast<PresentFn>(*slot);
            *slot = reinterpret_cast<void*>(&HookedPresent);
            VirtualProtect(slot, sizeof *slot, old, &old);
            hooked = true;
        }
        chain->Release();
        device->Release();
    }
    DestroyWindow(window);
    if (!hooked) Log("present: hook failed, hr 0x%08lx", static_cast<unsigned long>(hr));
    return hooked;
}

}  // namespace overlay

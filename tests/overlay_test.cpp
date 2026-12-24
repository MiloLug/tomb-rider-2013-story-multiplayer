// Draws the panel on real DirectX 11 swap chains in a hidden window and reads the square back.
#include <d3d11.h>
#include <stdio.h>
#include <string.h>

#include "platform/overlay.h"

static int failures;

static void Check(bool ok, const char* what, int format) {
    if (!ok) {
        printf("format %d: %s\n", format, what);
        failures++;
    }
}

static unsigned Pixel(ID3D11Device* device, ID3D11DeviceContext* context, IDXGISwapChain* chain, int x, int y) {
    ID3D11Texture2D* back = nullptr;
    ID3D11Texture2D* copy = nullptr;
    chain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back));
    D3D11_TEXTURE2D_DESC desc;
    back->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = desc.MiscFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    device->CreateTexture2D(&desc, nullptr, &copy);
    context->CopyResource(copy, back);
    D3D11_MAPPED_SUBRESOURCE map{};
    unsigned value = 0;
    if (SUCCEEDED(context->Map(copy, 0, D3D11_MAP_READ, 0, &map))) {
        value = *reinterpret_cast<const unsigned*>(static_cast<const char*>(map.pData) + y * map.RowPitch + x * 4);
        context->Unmap(copy, 0);
    }
    copy->Release();
    back->Release();
    return value;
}

int main() {
    if (!overlay::Install()) {
        printf("overlay_test: FAILED, no hook\n");
        return 1;
    }
    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1280, 720, nullptr, nullptr, nullptr, nullptr);

    const struct { DXGI_FORMAT format; unsigned blue; } cases[] = {
        {DXGI_FORMAT_R8G8B8A8_UNORM, 0xffff6e00},
        {DXGI_FORMAT_B8G8R8A8_UNORM, 0xff006eff},
        {DXGI_FORMAT_R10G10B10A2_UNORM, 0xc0000000u | (1023u << 20) | ((110u * 1023 / 255) << 10)},
    };
    for (const auto& c : cases) {
        DXGI_SWAP_CHAIN_DESC desc{};
        desc.BufferCount = 1;
        desc.BufferDesc.Width = 1280;
        desc.BufferDesc.Height = 720;
        desc.BufferDesc.Format = c.format;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.OutputWindow = window;
        desc.SampleDesc.Count = 1;
        desc.Windowed = TRUE;
        IDXGISwapChain* chain = nullptr;
        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                                 D3D11_SDK_VERSION, &desc, &chain, &device, nullptr, &context))) {
            Check(false, "no device", c.format);
            continue;
        }

        overlay::Panel panel;
        panel.color = overlay::Color::blue;
        wcscpy(panel.lines[0], L"connected: direct, 12 ms Привет");
        overlay::Publish(panel);
        overlay::Draw(chain);
        const int x = overlay::kMargin + 20, y = overlay::kMargin + 20;
        Check(Pixel(device, context, chain, x, y) == c.blue, "square colour", c.format);

        panel.radar = true;
        panel.blips[0] = {1000, 0, true, false};
        overlay::Publish(panel); overlay::Draw(chain);
        Check(Pixel(device, context, chain, 44, 44) == 0xffffffffu, "radar local marker", c.format);
        const unsigned yellow = c.format == DXGI_FORMAT_R8G8B8A8_UNORM ? 0xff1edcffu :
                                c.format == DXGI_FORMAT_B8G8R8A8_UNORM ? 0xffffdc1eu :
                                0xc0000000u | ((30u * 1023 / 255) << 20) | ((220u * 1023 / 255) << 10) | 1023u;
        Check(Pixel(device, context, chain, 58, 44) == yellow, "radar peer marker", c.format);
        panel.blips[0].visible = false;
        overlay::Publish(panel); overlay::Draw(chain);
        Check(Pixel(device, context, chain, 58, 44) != yellow, "stale marker not removed", c.format);

        const unsigned long before = overlay::Frames();
        chain->Present(0, 0);
        Check(overlay::Frames() == before + 1, "Present not hooked", c.format);

        context->ClearState();
        context->Flush();
        Check(SUCCEEDED(chain->ResizeBuffers(1, 800, 600, c.format, 0)), "buffer still referenced", c.format);

        chain->Release();
        context->Release();
        device->Release();
    }
    DestroyWindow(window);
    printf("overlay_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}

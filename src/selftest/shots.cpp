#include "selftest/shots.h"

#include <d3d11.h>
#include <stdint.h>
#include <stdio.h>

#include "selftest/sceneprobe.h"
#include "selftest/selftest.h"

namespace shots {
namespace {

constexpr uint32_t kEveryMs = 2000, kEveryFrames = 60, kWidth = 1280;

uint32_t Pixel(uint32_t v, DXGI_FORMAT format) {
    switch (format) {
    case DXGI_FORMAT_R10G10B10A2_TYPELESS: case DXGI_FORMAT_R10G10B10A2_UNORM:
        return (v >> 2 & 0xff) << 16 | (v >> 12 & 0xff) << 8 | (v >> 22 & 0xff);
    case DXGI_FORMAT_B8G8R8A8_TYPELESS: case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
        return v & 0xffffff;
    default: return (v & 0xff) << 16 | (v & 0xff00) | (v >> 16 & 0xff);
    }
}

void Save(const char* path, const D3D11_MAPPED_SUBRESOURCE& from, const D3D11_TEXTURE2D_DESC& desc) {
    static uint32_t row[kWidth];
    const uint32_t step = (desc.Width + kWidth - 1) / kWidth, width = desc.Width / step, height = desc.Height / step;
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    BITMAPFILEHEADER head{};
    BITMAPINFOHEADER info{};
    head.bfType = 0x4d42;
    head.bfOffBits = sizeof head + sizeof info;
    head.bfSize = head.bfOffBits + width * height * 4;
    info.biSize = sizeof info;
    info.biWidth = LONG(width);
    info.biHeight = -LONG(height);
    info.biPlanes = 1;
    info.biBitCount = 32;
    DWORD wrote;
    WriteFile(file, &head, sizeof head, &wrote, nullptr);
    WriteFile(file, &info, sizeof info, &wrote, nullptr);
    for (uint32_t y = 0; y < height; ++y) {
        const auto* line = reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(from.pData) + size_t(y) * step * from.RowPitch);
        for (uint32_t x = 0; x < width; ++x) row[x] = Pixel(line[x * step], desc.Format);
        WriteFile(file, row, width * 4, &wrote, nullptr);
    }
    CloseHandle(file);
}

}  // namespace

void AfterDraw(IDXGISwapChain* chain) {
    static char dir[260];
    static uint32_t last = GetTickCount();
    static const bool wanted = (selftest::Option("shots", dir, sizeof dir), dir[0] != 0);
    const uint32_t now = GetTickCount();
    if (!wanted) return;
    // In a scene by its own frames, so that two plays of it are pictured at the same moments.
    static int part = -1;
    int frame = 0, count = 0;
    const bool scene = sceneprobe::Frame(&frame, &count);
    const int is = scene ? frame / int(kEveryFrames) : -1;
    if (scene ? is == part : now - last < kEveryMs) return;
    part = is;
    last = now;
    ID3D11Texture2D *target = nullptr, *copy = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    if (SUCCEEDED(chain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&target))) &&
        SUCCEEDED(chain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&device)))) {
        device->GetImmediateContext(&context);
        D3D11_TEXTURE2D_DESC desc;
        target->GetDesc(&desc);
        D3D11_TEXTURE2D_DESC plain = desc;
        plain.Usage = D3D11_USAGE_STAGING;
        plain.BindFlags = plain.MiscFlags = 0;
        plain.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        D3D11_MAPPED_SUBRESOURCE mapped;
        if (desc.SampleDesc.Count == 1 && SUCCEEDED(device->CreateTexture2D(&plain, nullptr, &copy))) {
            context->CopyResource(copy, target);
            if (SUCCEEDED(context->Map(copy, 0, D3D11_MAP_READ, 0, &mapped))) {
                SYSTEMTIME t;
                GetLocalTime(&t);
                char path[360];
                snprintf(path, sizeof path, scene ? "%s\\%02d%02d%02d-scene-%04d.bmp" : "%s\\%02d%02d%02d.bmp", dir, t.wHour, t.wMinute, t.wSecond, frame);
                Save(path, mapped, desc);
                context->Unmap(copy, 0);
            }
        }
    }
    if (copy) copy->Release();
    if (context) context->Release();
    if (device) device->Release();
    if (target) target->Release();
}

}  // namespace shots

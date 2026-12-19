// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstdint>

#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <wrl/client.h>

namespace {
    using Microsoft::WRL::ComPtr;

    bool check_pixel(const std::uint8_t* pixels, int x, int y,
                     std::uint8_t blue, std::uint8_t red,
                     std::uint8_t alpha) noexcept {
        const auto* pixel = pixels + (y * 8 + x) * 4;
        return pixel[0] == blue && pixel[2] == red && pixel[3] == alpha;
    }
}

int main() {
    HDC dc = CreateCompatibleDC(nullptr);
    if (dc == nullptr) {
        return 1;
    }
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = 8;
    info.bmiHeader.biHeight = -6;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits,
                                      nullptr, 0);
    if (bitmap == nullptr || bits == nullptr) {
        if (bitmap != nullptr) {
            DeleteObject(bitmap);
        }
        DeleteDC(dc);
        return 1;
    }
    SelectObject(dc, bitmap);

    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1DCRenderTarget> target;
    const auto factory_result = D2D1CreateFactory(
        D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf());
    const auto properties = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                          D2D1_ALPHA_MODE_PREMULTIPLIED));
    const auto target_result =
        SUCCEEDED(factory_result)
            ? factory->CreateDCRenderTarget(&properties, target.GetAddressOf())
            : E_FAIL;
    RECT target_rect = {0, 0, 8, 6};
    const auto bind_result = SUCCEEDED(target_result)
                                 ? target->BindDC(dc, &target_rect)
                                 : E_FAIL;
    ComPtr<ID2D1SolidColorBrush> red;
    ComPtr<ID2D1SolidColorBrush> blue;
    const auto red_result = SUCCEEDED(bind_result)
                                ? target->CreateSolidColorBrush(
                                      D2D1::ColorF(1.0f, 0.0f, 0.0f, 1.0f),
                                      red.GetAddressOf())
                                : E_FAIL;
    const auto blue_result = SUCCEEDED(red_result)
                                 ? target->CreateSolidColorBrush(
                                       D2D1::ColorF(0.0f, 0.0f, 1.0f, 1.0f),
                                       blue.GetAddressOf())
                                 : E_FAIL;
    bool scene_ok = SUCCEEDED(blue_result);
    if (scene_ok) {
        target->BeginDraw();
        target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        target->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
        target->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(1.0f, 1.0f, 7.0f, 5.0f), 2.0f,
                              2.0f),
            red.Get());
        target->PushAxisAlignedClip(D2D1::RectF(3.0f, 2.0f, 5.0f, 4.0f),
                                    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        target->FillRectangle(D2D1::RectF(0.0f, 0.0f, 8.0f, 6.0f),
                              blue.Get());
        target->PopAxisAlignedClip();
        scene_ok = SUCCEEDED(target->EndDraw());
    }

    ComPtr<IDWriteFactory> write_factory;
    ComPtr<IDWriteTextFormat> text_format;
    ComPtr<IDWriteTextLayout> text_layout;
    DWRITE_TEXT_METRICS metrics = {};
    const auto write_result = DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(write_factory.GetAddressOf()));
    const auto format_result = SUCCEEDED(write_result)
                                   ? write_factory->CreateTextFormat(
                                         L"Segoe UI", nullptr,
                                         DWRITE_FONT_WEIGHT_NORMAL,
                                         DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, 10.0f,
                                         L"en-us", text_format.GetAddressOf())
                                   : E_FAIL;
    const auto layout_result = SUCCEEDED(format_result)
                                   ? write_factory->CreateTextLayout(
                                         L"A", 1, text_format.Get(), 8.0f,
                                         6.0f, text_layout.GetAddressOf())
                                   : E_FAIL;
    const auto metrics_result = SUCCEEDED(layout_result)
                                    ? text_layout->GetMetrics(&metrics)
                                    : E_FAIL;
    GdiFlush();
    const auto* pixels = static_cast<const std::uint8_t*>(bits);
    scene_ok = scene_ok &&
               check_pixel(pixels, 2, 2, 0, 255, 255) &&
               check_pixel(pixels, 3, 2, 255, 0, 255) &&
               check_pixel(pixels, 0, 0, 0, 0, 0) &&
               pixels[(1 * 8 + 1) * 4 + 3] < 255 &&
               SUCCEEDED(metrics_result) && metrics.width > 0.0f &&
               metrics.height > 0.0f && metrics.width <= 8.0f &&
               metrics.height <= 16.0f;

    if (!scene_ok) {
        std::fprintf(stderr,
                     "D2D1 scene failed hr=%08lx/%08lx/%08lx/%08lx/%08lx "
                     "metrics=%f,%f pixels=%u,%u,%u,%u edge=%u\n",
                     static_cast<unsigned long>(factory_result),
                     static_cast<unsigned long>(target_result),
                     static_cast<unsigned long>(bind_result),
                     static_cast<unsigned long>(red_result),
                     static_cast<unsigned long>(metrics_result), metrics.width,
                     metrics.height, pixels[0], pixels[2], pixels[3],
                     pixels[(1 * 8 + 1) * 4 + 3],
                     pixels[(1 * 8 + 1) * 4 + 3]);
    }
    DeleteObject(bitmap);
    DeleteDC(dc);
    return scene_ok ? 0 : 1;
}

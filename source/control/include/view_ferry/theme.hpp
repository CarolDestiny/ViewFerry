// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_THEME_HPP_
#define VIEW_FERRY_THEME_HPP_

#include <cstdint>

namespace view_ferry {
    struct Theme;
    Theme light_theme() noexcept;
    Theme dark_theme() noexcept;
    bool valid_theme(const Theme& theme) noexcept;
}  // namespace view_ferry

// Opaque sRGB colors (0xRRGGBB). Metrics use client coordinate units.
struct view_ferry::Theme {
    std::uint32_t background = 0xFFFFFF;
    std::uint32_t surface = 0xF5F7FA;
    std::uint32_t text = 0x1F2937;
    std::uint32_t muted = 0x64748B;
    std::uint32_t border = 0xB8C2D0;
    std::uint32_t accent = 0x2563EB;
    std::uint32_t on_accent = 0xFFFFFF;
    std::uint32_t hover = 0xE8F1FF;
    std::uint32_t pressed = 0xD7E7FF;
    std::uint32_t focus = 0x2B6CB0;
    std::uint32_t disabled = 0xF0F1F3;
    std::uint32_t disabled_text = 0x818995;
    std::uint32_t error = 0xC02937;
    std::uint32_t track = 0xE6EBF1;
    std::uint32_t selection = 0xC9DFFE;
    wchar_t font_family[64] = L"Segoe UI";
    float font_size = 14.0f;
    float radius = 6.0f;
    int spacing = 8;
    unsigned int transition_ms = 120;
};

#endif  // VIEW_FERRY_THEME_HPP_

// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/drawing.hpp>

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr Color CLEAR = {0, 0, 0, 0};
    constexpr Color RED = {255, 0, 0, 255};
    constexpr Color BLUE = {0, 0, 255, 255};

    // Expected coverage for this radius-2 corner only. The pixel-center
    // reference and area sampling must agree on which side of 50% each
    // pixel lies. Never infer tolerances from the image under test.
    bool matches(const std::uint8_t* p, char expected) noexcept {
        if (expected == 'B') {
            return p[0] == 255 && !p[1] && !p[2] && p[3] == 255;
        }
        // Pure red on transparent black: only coverage may vary.
        if (p[0] || p[1] || p[2] != p[3]) {
            return false;
        }
        switch (expected) {
            case '.':
                return p[3] == 0;
            case 'R':
                return p[3] == 255;
            case 'o':
                return p[3] <= 96;
            case 'i':
                return p[3] >= 223;
            case 'g':
                return p[3] >= 127 && p[3] <= 129;
            default:
                return false;
        }
    }

    bool check_scene(DrawingSurface& surface,
                     const char (&expected)[49]) noexcept {
        const Rect bounds = surface.context().bounds();
        if (bounds.x || bounds.y || bounds.width != 8 || bounds.height != 6) {
            return false;
        }
        for (int i = 0; i < 48; ++i) {
            const auto* p = surface.pixels() + 4 * i;
            if (!matches(p, expected[i])) {
                std::fprintf(stderr,
                             "(%d,%d): expected %c, got BGRA %d %d %d %d\n",
                             i % 8, i / 8, expected[i], p[0], p[1], p[2], p[3]);
                return false;
            }
        }
        return true;
    }

    bool check_limits() noexcept {
        const std::uint8_t outer[] = {0, 0, 80, 80};
        const std::uint8_t inner[] = {0, 0, 232, 232};
        const std::uint8_t glyph[] = {0, 0, 127, 127};
        const std::uint8_t wrong_color[] = {0, 1, 232, 232};
        const std::uint8_t faded[] = {0, 0, 254, 254};
        return matches(outer, 'o') && matches(inner, 'i') &&
               matches(glyph, 'g') && !matches(outer, 'i') &&
               !matches(inner, 'o') && !matches(wrong_color, 'i') &&
               !matches(faded, 'R') && !matches(inner, 'g') &&
               !matches(outer, '.');
    }
}  // namespace

int main() {
    DrawingSurface surface;
    auto& ctx = surface.context();
    if (!check_limits() || surface.reset({8, 6}, CLEAR) != OK ||
        ctx.fill_rounded_rect({1, 1, 6, 4}, 2, RED) != OK ||
        !check_scene(surface,
                     "........"
                     ".oiRRio."
                     ".iRRRRi."
                     ".iRRRRi."
                     ".oiRRio."
                     "........")) {
        return 1;
    }

    // The blue overlay must cover the red interior only inside the clip.
    if (ctx.set_clip({3, 2, 2, 2}) != OK ||
        ctx.fill_rect(ctx.bounds(), BLUE) != OK ||
        !check_scene(surface,
                     "........"
                     ".oiRRio."
                     ".iRBBRi."
                     ".iRBBRi."
                     ".oiRRio."
                     "........")) {
        return 1;
    }

    const std::uint8_t masks[] = {128, 255, 0, 255, 255, 0, 255, 128};
    const BitmapFont font = {{2, 2}, U'A', masks, sizeof(masks)};
    const std::u32string text = U"AB";
    Size size = {};
    if (surface.reset({8, 6}, CLEAR) != OK ||
        ctx.measure_text(text, font, size) != OK || size.width != 4 ||
        size.height != 2 || ctx.draw_text({2, 2}, text, font, RED) != OK ||
        !check_scene(surface,
                     "........"
                     "........"
                     "..gRR..."
                     "...RRg.."
                     "........"
                     "........")) {
        return 1;
    }
    return 0;
}

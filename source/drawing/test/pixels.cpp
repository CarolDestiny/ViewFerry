// SPDX-License-Identifier: Apache-2.0

#include <climits>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <view_ferry/drawing.hpp>

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto BAD = ErrorCode::INVALID_ARGUMENT;
    constexpr Color CLEAR = {0, 0, 0, 0};
    constexpr Color RED = {255, 0, 0, 255};
    constexpr Color BLUE = {0, 0, 255, 255};
    static_assert(!std::is_copy_constructible<DrawingContext>::value,
                  "borrowed");
    static_assert(!std::is_move_constructible<DrawingSurface>::value, "stable");

    bool exact(const std::uint8_t* actual, const std::uint8_t* expected,
               int width, int height) noexcept {
        for (int i = 0; i < width * height * 4; ++i) {
            if (actual[i] != expected[i]) {
                std::fprintf(stderr, "(%d,%d) %c: expected %d, got %d\n",
                             i / 4 % width, i / 4 / width, "BGRA"[i % 4],
                             expected[i], actual[i]);
                return false;
            }
        }
        return true;
    }

    // Human-readable reference, independent of the production rasterizer.
    bool matches(DrawingSurface& surface, const char* pattern) noexcept {
        const auto bounds = surface.context().bounds();
        std::uint8_t expected[8 * 8 * 4] = {};
        if (bounds.width > 8 || bounds.height > 8 ||
            std::strlen(pattern) !=
                static_cast<std::size_t>(bounds.width * bounds.height)) {
            return false;
        }
        for (int i = 0; pattern[i]; ++i) {
            if (pattern[i] == '#' || pattern[i] == '+') {
                expected[4 * i + (pattern[i] == '#' ? 2 : 0)] = 255;
                expected[4 * i + 3] = 255;
            } else if (pattern[i] != '.') {
                return false;
            }
        }
        return exact(surface.pixels(), expected, bounds.width, bounds.height);
    }
}  // namespace

#define VF_CHECK(expr)                                         \
    do {                                                       \
        if (!(expr)) {                                         \
            std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); \
            return 1;                                          \
        }                                                      \
    } while (false)

int main() {
    DrawingSurface surface;
    auto& ctx = surface.context();
    VF_CHECK(!surface.pixels() &&
             ctx.fill_rect({0, 0, 1, 1}, RED) == ErrorCode::INVALID_STATE);
    VF_CHECK(surface.reset({7, 6}, CLEAR) == OK);
    VF_CHECK(ctx.fill_ellipse(ctx.bounds(), BLUE) == OK);
    VF_CHECK(ctx.draw_ellipse(ctx.bounds(), RED) == OK);
    VF_CHECK(matches(surface,
                     "..###.."
                     "##+++##"
                     "#+++++#"
                     "#+++++#"
                     "##+++##"
                     "..###.."));
    VF_CHECK(surface.reset({8, 6}, CLEAR) == OK);
    VF_CHECK(ctx.fill_rounded_rect(ctx.bounds(), 3, BLUE) == OK);
    VF_CHECK(ctx.draw_rounded_rect(ctx.bounds(), 3, RED, 2) == OK);
    VF_CHECK(matches(surface,
                     ".######."
                     "########"
                     "##++++##"
                     "##++++##"
                     "########"
                     ".######."));

    VF_CHECK(surface.reset({5, 4}, CLEAR) == OK);
    VF_CHECK(ctx.set_clip({1, 1, 4, 3}) == OK);
    VF_CHECK(ctx.fill_rect({-1, -1, 5, 4}, BLUE) == OK);
    VF_CHECK(ctx.draw_rect(ctx.bounds(), RED) == OK);
    VF_CHECK(matches(surface,
                     "....."
                     ".+++#"
                     ".+++#"
                     ".####"));
    VF_CHECK(ctx.set_clip({10, 10, 1, 1}) == OK);
    VF_CHECK(ctx.draw_line({4, 3}, {0, 0}, BLUE) == OK);
    VF_CHECK(matches(surface,
                     "....."
                     ".+++#"
                     ".+++#"
                     ".####"));
    for (int i = 0; i < 2; ++i) {
        VF_CHECK(surface.reset({5, 3}, CLEAR) == OK);
        const Point a = {0, 2}, b = {4, 0};
        VF_CHECK(ctx.draw_line(i ? a : b, i ? b : a, RED) == OK);
        VF_CHECK(ctx.draw_line({2, -3}, {2, 4}, BLUE) == OK);
        VF_CHECK(matches(surface,
                         "..+##"
                         ".#+.."
                         "#.+.."));
    }

    VF_CHECK(surface.reset({3, 1}, {67, 12, 175, 95}) == OK);
    VF_CHECK(ctx.fill_rect({1, 0, 2, 1}, {247, 115, 8, 127}) == OK);
    VF_CHECK(ctx.draw_line({2, 0}, {2, 0}, {12, 36, 93, 191}) == OK);
    VF_CHECK(ctx.fill_ellipse(ctx.bounds(), CLEAR) == OK);
    const std::uint8_t blend[] = {65,  4,   25, 95, 37, 59,
                                  136, 175, 79, 42, 43, 235};
    VF_CHECK(exact(surface.pixels(), blend, 3, 1));
    VF_CHECK(surface.reset({INT_MAX, 1}, RED) == BAD);
    VF_CHECK(surface.reset({16384, 1025}, RED) == BAD);
    VF_CHECK(ctx.set_clip({0, 0, 0, 1}) == BAD);
    VF_CHECK(ctx.fill_rect({INT_MIN, 0, 1, 1}, RED) == BAD);
    VF_CHECK(ctx.draw_rect(ctx.bounds(), RED, 0) == BAD);
    VF_CHECK(ctx.fill_rounded_rect(ctx.bounds(), 1, RED) == BAD);
    VF_CHECK(exact(surface.pixels(), blend, 3, 1));

    const std::uint8_t masks[] = {255, 0, 127, 255, 0, 128, 255, 1};
    const BitmapFont font = {{2, 2}, U'\u4e00', masks, sizeof(masks)};
    const std::u32string text = U"\u4e00\u4e01";
    Size size = {};
    VF_CHECK(ctx.measure_text(text, font, size) == OK && size.width == 4 &&
             size.height == 2);
    VF_CHECK(surface.reset({3, 2}, CLEAR) == OK);
    VF_CHECK(ctx.draw_text({-1, 0}, text, font, {255, 0, 0, 128}) == OK);
    VF_CHECK(ctx.draw_text({0, 0}, U"\u4e00X", font, BLUE) == BAD);
    VF_CHECK(ctx.measure_text(text, {{2, 2}, 0, masks, 7}, size) == BAD &&
             size.width == 4);
    const std::uint8_t glyphs[] = {0, 0, 0,   0,   0, 0, 0,   0,   0, 0, 64, 64,
                                   0, 0, 128, 128, 0, 0, 128, 128, 0, 0, 1,  1};
    VF_CHECK(exact(surface.pixels(), glyphs, 3, 2));
    VF_CHECK(surface.reset({1, 1}, CLEAR) == OK);
    VF_CHECK(ctx.fill_ellipse({-8192, -8192, 16384, 16384}, RED) == OK);
    VF_CHECK(matches(surface, "#"));
    return 0;
}

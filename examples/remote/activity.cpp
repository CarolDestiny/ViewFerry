// SPDX-License-Identifier: Apache-2.0

#include "activity.hpp"

#include <array>
#include <limits>

namespace remote {
    namespace {
        using namespace view_ferry;

        struct Sample {
            std::uint64_t tick = 0;
            unsigned level = 0;
        };

        bool decimal(const std::string& value, std::size_t start,
                     std::size_t end, std::uint64_t& out) noexcept {
            if (start >= end) {
                return false;
            }
            out = 0;
            for (auto i = start; i < end; ++i) {
                const unsigned digit = value[i] - '0';
                const auto limit = (std::numeric_limits<std::uint64_t>::max)();
                if (digit > 9 || out > (limit - digit) / 10) {
                    return false;
                }
                out = 10 * out + digit;
            }
            return true;
        }

        // An older reader can omit unknown fields. Missing or malformed
        // samples form gaps. They never become drawing coordinates.
        bool decode(const SharedFields::value_type& field,
                    Sample& sample) noexcept {
            const auto& name = field.first;
            const auto& text = field.second;
            const auto split = text.find(':');
            std::uint64_t slot = 0, level = 0;
            if (name.empty() || name.front() != 's' || split == text.npos ||
                !decimal(name, 1, name.size(), slot) || slot >= SAMPLES ||
                !decimal(text, 0, split, sample.tick) || !sample.tick ||
                sample.tick % SAMPLES != slot ||
                !decimal(text, split + 1, text.size(), level) || level > 100) {
                return false;
            }
            sample.level = static_cast<unsigned>(level);
            return true;
        }
    }  // namespace

    ErrorCode Activity::sample() noexcept {
        // A repeatable simulated load. The renderer consumes only samples.
        constexpr unsigned LEVELS[] = {
            24, 28, 23, 35, 41, 33, 36, 49, 69, 52, 81, 68, 59, 67, 47, 50,
            44, 31, 40, 33, 27, 44, 37, 52, 66, 59, 78, 88, 70, 61, 51, 57,
            49, 42, 46, 32, 37, 24, 45, 56, 63, 75, 61, 80, 70, 74, 56, 51};
        if (tick_ == (std::numeric_limits<std::uint64_t>::max)()) {
            return ErrorCode::INVALID_STATE;
        }
        const auto next = tick_ + 1;
        const auto level = LEVELS[tick_ % (sizeof(LEVELS) / sizeof(LEVELS[0]))];
        try {
            const auto result =
                set_field("s" + std::to_string(next % SAMPLES),
                          std::to_string(next) + ":" + std::to_string(level));
            if (result == ErrorCode::SUCCESS) {
                tick_ = next;
            }
            return result;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    void ActivityPainter::draw(const ControlDrawEvent& event,
                               const SharedFields& fields) noexcept {
        // The damage rectangle can cover just one strip. Project each
        // sample onto the same full control coordinates for every paint.
        const auto bounds = event.context.bounds();
        const int width = bounds.width;
        const int height = bounds.height;
        if (width < 32 || height < 28 || width > MAX_DRAWING_EXTENT ||
            height > MAX_DRAWING_EXTENT) {
            return;
        }
        std::array<Sample, SAMPLES> samples{};
        std::uint64_t latest = 0;
        for (const auto& field : fields) {
            Sample entry;
            if (decode(field, entry)) {
                samples[entry.tick % SAMPLES] = entry;
                if (entry.tick > latest) {
                    latest = entry.tick;
                }
            }
        }
        auto& canvas = event.context;
        constexpr Color LINE{29, 98, 230, 255};
        constexpr Color GRID{193, 208, 230, 150};
        (void)canvas.fill_rounded_rect({0, 0, width, height}, 9,
                                       {244, 248, 255, 255});
        for (int y = height / 4; y < height - 6; y += height / 4) {
            (void)canvas.draw_line({10, y}, {width - 11, y}, GRID);
        }
        Point last{};
        bool continuous = false;
        for (unsigned i = 0; i < SAMPLES; ++i) {
            const unsigned age = SAMPLES - 1 - i;
            if (latest <= age) {
                continue;
            }
            const auto tick = latest - age;
            const auto& current = samples[tick % SAMPLES];
            if (current.tick != tick) {
                continuous = false;
                continue;
            }
            const int x =
                10 + static_cast<int>(i) * (width - 21) / (SAMPLES - 1);
            const int y = height - 9 -
                          static_cast<int>(current.level) * (height - 18) / 100;
            if (continuous) {
                (void)canvas.draw_line(last, {x, y}, LINE);
                (void)canvas.draw_line({last.x, last.y + 1}, {x, y + 1}, LINE);
            }
            if (age == 0) {
                (void)canvas.fill_ellipse({x - 6, y - 6, 13, 13},
                                          {29, 98, 230, 50});
                (void)canvas.fill_ellipse({x - 3, y - 3, 7, 7}, LINE);
            }
            continuous = true;
            last = {x, y};
        }
    }
}  // namespace remote

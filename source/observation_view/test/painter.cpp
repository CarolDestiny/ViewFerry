// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <view_ferry/observation_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Renderer final : ObservationPainter {
        std::atomic<int> level{-1};

        void draw(const ControlDrawEvent& event,
                  const SharedFields& fields) noexcept override {
            const auto bounds = event.context.bounds();
            VF_CHECK(bounds.width == 124 && bounds.height == 60 &&
                     event.origin.x >= 0 && event.origin.y >= 0 &&
                     event.origin.x + event.size.width <= bounds.width &&
                     event.origin.y + event.size.height <= bounds.height);
            VF_CHECK(fields.size() == 1 && fields.begin()->first == "level");
            const auto& sample = fields.begin()->second;
            VF_CHECK(sample.size() == 1 && sample[0] >= '0' &&
                     sample[0] <= '9');
            const int next = sample[0] - '0';
            if (next) {
                VF_CHECK(event.context.fill_rect({0, 0, next * 10, 10},
                                                 {7, 56, 150, 255}) == OK);
            }
            level = next;
        }

        bool painted(int sample) const {
            const auto deadline =
                std::chrono::steady_clock::now() + std::chrono::seconds(4);
            while (level.load() != sample) {
                if (std::chrono::steady_clock::now() >= deadline) {
                    return false;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            return true;
        }
    };
}  // namespace

int main() {
    Renderer renderer;
    ObservationView view, fallback;
    VF_CHECK(view.register_painter("meter", renderer) ==
             ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(view.construct() == OK && fallback.construct() == OK);
    VF_CHECK(view.register_painter("button", renderer) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(view.register_painter("bad type", renderer) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(view.register_painter("meter", renderer) == OK);
    VF_CHECK(view.register_painter("meter", renderer) ==
             ErrorCode::INVALID_ARGUMENT);
    std::vector<std::string> types;
    VF_CHECK(view.available_types(types) == OK &&
             std::count(types.begin(), types.end(), "meter") == 1);
    VF_CHECK(fallback.available_types(types) == OK &&
             std::count(types.begin(), types.end(), "meter") == 0);

    ObservationControl meter;
    meter.type = "meter";
    meter.identity = 123;
    meter.properties = {{"width", "124"},
                        {"height", "60"},
                        {"text", "not a shared field"},
                        {"data.level", "3"}};
    ObservationSnapshot snapshot;
    snapshot.controls.push_back(meter);
    VF_CHECK(fallback.apply(snapshot) == OK &&
             fallback.placeholder_count() == 1);
    VF_CHECK(view.apply(snapshot) == OK && view.placeholder_count() == 0);
    VF_CHECK(view.register_painter("another", renderer) ==
             ErrorCode::INVALID_STATE);
    VF_CHECK(view.show() == OK && renderer.painted(3));

    auto& properties = snapshot.controls[0].properties;
    properties.push_back({"data.level", "4"});
    VF_CHECK(view.apply(snapshot) == ErrorCode::INVALID_ARGUMENT);
    properties.back().name = "data.";
    VF_CHECK(view.apply(snapshot) == ErrorCode::INVALID_ARGUMENT);
    properties.pop_back();
    properties.back().value.assign(1, '\0');
    VF_CHECK(view.apply(snapshot) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(renderer.level == 3);

    for (int i = 0; i < 30; ++i) {
        properties.back().value = std::to_string(i % 10);
        ++snapshot.revision;
        VF_CHECK(view.apply(snapshot) == OK);
    }
    VF_CHECK(renderer.painted(9));
    snapshot.controls.clear();
    VF_CHECK(view.apply(snapshot) == OK);
    VF_CHECK(view.register_painter("another", renderer) == OK);
    VF_CHECK(view.register_painter("slider", renderer) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(view.available_types(types) == OK);
    for (std::size_t i = types.size(); i < 64; ++i) {
        VF_CHECK(view.register_painter("extra-" + std::to_string(i),
                                       renderer) == OK);
    }
    VF_CHECK(view.register_painter("overflow", renderer) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(view.available_types(types) == OK && types.size() == 64);
    return 0;
}

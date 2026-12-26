// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstdlib>
#include <string>
#include <view_ferry/main_windows.hpp>

#include "../src/control_backend.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    using Phase = TextCompositionPhase;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Input final : Control {
        int commits = 0;
        int previews = 0;
        int cancelled = 0;

        void on_text_composition(
            const TextCompositionEvent& event) noexcept override {
            if (event.phase == Phase::CANCEL) {
                ++cancelled;
                return;
            }
            if (event.phase == Phase::UPDATE) {
                ++previews;
                VF_CHECK(event.text == (previews == 1 ? "preview" : "newer"));
                return;
            }
            ++commits;
            auto& backend = *Backend::get(*this);
            if (commits == 2) {
                SendMessageW(backend.window, WM_IME_ENDCOMPOSITION, 0, 0);
            } else if (commits == 3) {
                const std::string newer = "newer";
                backend.deliver_composition(nullptr, &newer);
            } else if (commits == 4) {
                VF_CHECK(disable() == OK && enable() == OK);
            }
            VF_CHECK(event.text == "committed");
        }
    };

    struct Probe final : control_detail::ExtensionRequest {
        explicit Probe(Input& input) noexcept : input(input) {}
        Input& input;
        ErrorCode apply() noexcept override {
            const std::string result = "committed", preview = "preview";
            auto& owner = *Backend::get(input);
            owner.deliver_composition(&result, &preview);
            VF_CHECK(input.commits == 1 && input.previews == 1);
            owner.deliver_composition(&result, &preview);
            VF_CHECK(input.commits == 2 && input.previews == 1 &&
                     input.cancelled == 1);
            owner.deliver_composition(&result, &preview);
            VF_CHECK(input.commits == 3 && input.previews == 2);
            owner.deliver_composition(&result, &preview);
            VF_CHECK(input.commits == 4 && input.previews == 2);
            return OK;
        }
    };
}  // namespace

int main() {
    Input input;
    MainWindows window;
    VF_CHECK(input.set_size({128, 40}) == OK && window.construct() == OK &&
             window.attach(input) == OK && window.show() == OK &&
             input.focus() == OK);
    Probe probe(input);
    VF_CHECK(Backend::run(Backend::get(input), probe) == OK);
    VF_CHECK(window.close() == OK && window.destruct() == OK);
    return 0;
}

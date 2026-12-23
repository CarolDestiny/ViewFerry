// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    struct Probe final : Control {
        int gained = 0;
        int lost = 0;

        void on_focus_gained() noexcept override { ++gained; }
        void on_focus_lost() noexcept override { ++lost; }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    MainWindows window;
    Probe first;
    Probe second;
    bool focused = false;

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(first) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(first.show() == ErrorCode::SUCCESS);
    VF_CHECK(second.show() == ErrorCode::SUCCESS);

    VF_CHECK(first.focus() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(first.gained == 1 && first.lost == 0);

    VF_CHECK(second.focus() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && focused);
    VF_CHECK(first.gained == 1 && first.lost == 1);
    VF_CHECK(second.gained == 1 && second.lost == 0);

    VF_CHECK(second.hide() == ErrorCode::SUCCESS);
    VF_CHECK(second.is_focused(focused) == ErrorCode::SUCCESS && !focused);
    VF_CHECK(second.lost == 1);
    VF_CHECK(first.focus() == ErrorCode::SUCCESS);
    VF_CHECK(first.is_focused(focused) == ErrorCode::SUCCESS && focused);

    VF_CHECK(window.detach(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(first) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}

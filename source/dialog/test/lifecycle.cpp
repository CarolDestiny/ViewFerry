// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/dialog.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    struct Probe final : view_ferry::Dialog {
        int opened = 0;
        int closed = 0;
        view_ferry::ErrorCode on_open() noexcept override {
            ++opened;
            return view_ferry::ErrorCode::SUCCESS;
        }
        void on_close(const view_ferry::DialogResult&) noexcept override {
            ++closed;
        }
    };
}

int main() {
    using namespace view_ferry;
    MainWindows owner;
    Probe dialog;
    VF_CHECK(owner.construct() == ErrorCode::SUCCESS);
    VF_CHECK(dialog.construct(owner, DialogMode::MODELESS) == ErrorCode::SUCCESS);
    DialogResult result;
    VF_CHECK(dialog.result(result) == ErrorCode::INVALID_STATE);
    VF_CHECK(dialog.open() == ErrorCode::SUCCESS &&
             dialog.state() == DialogState::OPEN && dialog.opened == 1);
    result.code = 7;
    result.accepted = true;
    VF_CHECK(dialog.close(result) == ErrorCode::SUCCESS &&
             dialog.state() == DialogState::CLOSED && dialog.closed == 1);
    DialogResult read;
    VF_CHECK(dialog.result(read) == ErrorCode::SUCCESS && read.code == 7 &&
             read.accepted && dialog.join() == ErrorCode::SUCCESS);
    VF_CHECK(owner.destruct() == ErrorCode::SUCCESS);
    return 0;
}

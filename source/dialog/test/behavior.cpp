// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <thread>
#include <view_ferry/dialog.hpp>
#include <view_ferry/main_windows.hpp>

namespace {
    struct Probe final : view_ferry::Dialog {
        std::atomic<int> opened{0};
        std::atomic<int> closed{0};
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
    if (owner.construct() != ErrorCode::SUCCESS) return 1;
    Probe dialog;
    DialogResult output;
    if (dialog.result(output) != ErrorCode::INVALID_STATE ||
        dialog.construct(owner, DialogMode::MODELESS) != ErrorCode::SUCCESS ||
        dialog.open() != ErrorCode::SUCCESS ||
        dialog.state() != DialogState::OPEN || dialog.opened != 1) return 2;
    DialogResult expected;
    expected.code = 7;
    expected.accepted = true;
    if (dialog.close(expected) != ErrorCode::SUCCESS ||
        dialog.join() != ErrorCode::SUCCESS || dialog.state() != DialogState::CLOSED ||
        dialog.closed != 1 || dialog.result(output) != ErrorCode::SUCCESS ||
        output.code != 7 || !output.accepted ||
        dialog.open() != ErrorCode::INVALID_STATE) return 3;

    Probe modal;
    if (modal.construct(owner, DialogMode::MODAL) != ErrorCode::SUCCESS) return 4;
    std::thread opener([&] { if (modal.open() != ErrorCode::SUCCESS) std::terminate(); });
    while (modal.state() != DialogState::OPEN) std::this_thread::yield();
    if (modal.close({9, false}) != ErrorCode::SUCCESS) return 5;
    opener.join();
    if (modal.state() != DialogState::CLOSED) return 6;
    if (owner.destruct() != ErrorCode::SUCCESS) return 7;
    return 0;
}

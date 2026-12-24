// SPDX-License-Identifier: Apache-2.0

#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>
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

    struct PendingOpen final : view_ferry::Dialog {
        std::mutex mutex;
        std::condition_variable condition;
        bool inside_open = false;
        bool release_open = false;
        int closed = 0;
        view_ferry::ErrorCode open_join = view_ferry::ErrorCode::SUCCESS;
        view_ferry::ErrorCode close_join = view_ferry::ErrorCode::SUCCESS;

        view_ferry::ErrorCode on_open() noexcept override {
            open_join = join();
            std::unique_lock<std::mutex> lock(mutex);
            inside_open = true;
            condition.notify_one();
            condition.wait(lock, [this] { return release_open; });
            return view_ferry::ErrorCode::SUCCESS;
        }

        void on_close(const view_ferry::DialogResult&) noexcept override {
            close_join = join();
            ++closed;
        }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    MainWindows owner;
    Probe dialog;
#if !defined(_WIN32) && !defined(VIEW_FERRY_X11)
    VF_CHECK(owner.construct() == ErrorCode::WINDOW_CREATION_FAILED);
    VF_CHECK(dialog.construct(owner, DialogMode::MODELESS) ==
             ErrorCode::INVALID_STATE);
    VF_CHECK(dialog.open() == ErrorCode::INVALID_STATE &&
             dialog.state() == DialogState::EMPTY && dialog.opened == 0);
#else
    VF_CHECK(owner.construct() == ErrorCode::SUCCESS);
    VF_CHECK(dialog.construct(owner, DialogMode::MODELESS) ==
             ErrorCode::SUCCESS);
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
    PendingOpen modal;
    VF_CHECK(modal.construct(owner, DialogMode::MODAL) == ErrorCode::SUCCESS);
    ErrorCode opened = ErrorCode::INVALID_STATE;
    std::thread opener([&] { opened = modal.open(); });
    {
        std::unique_lock<std::mutex> lock(modal.mutex);
        modal.condition.wait(lock, [&] { return modal.inside_open; });
    }
    const auto duplicate = modal.open();
    const auto queued = modal.close(result);
    const auto closing_duplicate = modal.close(result);
    const bool was_opening = modal.state() == DialogState::OPENING;
    const bool result_pending = modal.result(read) == ErrorCode::INVALID_STATE;
    {
        std::lock_guard<std::mutex> lock(modal.mutex);
        modal.release_open = true;
        modal.condition.notify_one();
    }
    opener.join();
    VF_CHECK(duplicate == ErrorCode::INVALID_STATE &&
             queued == ErrorCode::SUCCESS &&
             closing_duplicate == ErrorCode::INVALID_STATE && was_opening &&
             result_pending);
    VF_CHECK(opened == ErrorCode::SUCCESS && modal.closed == 1 &&
             modal.open_join == ErrorCode::SELF_JOIN &&
             modal.close_join == ErrorCode::SELF_JOIN);
    VF_CHECK(modal.join() == ErrorCode::SUCCESS &&
             modal.result(read) == ErrorCode::SUCCESS && read.code == 7 &&
             read.accepted);
#endif
    VF_CHECK(owner.destruct() == ErrorCode::SUCCESS);
    return 0;
}

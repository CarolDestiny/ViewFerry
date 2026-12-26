// SPDX-License-Identifier: Apache-2.0

#include "../gallery_task.hpp"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace demo;
    constexpr auto OK = ErrorCode::SUCCESS;
    struct Start final : Button {
        explicit Start(ProgressDriver& task) noexcept : task(task) {}
        void on_focus_gained() noexcept override { handle = GetFocus(); }
        void on_click(const ButtonClickEvent&) noexcept override {
            if (task.start()) ++accepted;
            ++clicks;
        }
        ProgressDriver& task;
        std::atomic<HWND> handle{nullptr};
        std::atomic<unsigned> clicks{0};
        std::atomic<unsigned> accepted{0};
    };

    void press(Start& start) {
        const HWND button = start.handle.load();
        VF_CHECK(button);
        SendMessageW(button, WM_KEYDOWN, VK_SPACE, 1);
        SendMessageW(button, WM_KEYUP, VK_SPACE, 0xc0000001u);
    }

    template <class Predicate>
    void wait_for(Predicate ready) {
        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(6);
        while (!ready()) {
            VF_CHECK(std::chrono::steady_clock::now() < deadline);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
}  // namespace

int main() {
    using namespace demo;
    Label caption;
    TransferSpeed speed(caption);
    ProgressBar progress;
    StatusBar status;
    MutableItemModel rows;
    ProgressDriver task(progress, status, speed, rows);
    Start start(task);
    MainWindows window;
    VF_CHECK(window.construct() == OK && window.set_size(340, 170) == OK);
    VF_CHECK(speed.set_range(10, 100) == OK && speed.set_value(10) == OK &&
             speed.update() == OK && speed.rate() == 10);
    const auto attach = [&](Control& control, int y) {
        VF_CHECK(control.set_position({8, y}) == OK &&
                 control.set_size({300, 32}) == OK &&
                 window.attach(control) == OK);
    };
    attach(speed, 8);
    attach(progress, 48);
    attach(start, 88);
    attach(status, 128);
    VF_CHECK(window.show() == OK && start.focus() == OK);

    unsigned int amount = 0, reported = 0;
    press(start);
    wait_for([&] { return progress.value(amount) == OK && amount > 0; });
    ModelItem item;
    VF_CHECK(rows.item(0, item) == OK && item.key == "active-transfer" &&
             !item.enabled && rows.revision() == 1);
    item.key = "user";
    item.enabled = true;
    item.text = "My file";
    ModelChange added;
    VF_CHECK(rows.insert(0, item, added) == OK && added.revision == 2);
    for (int i = 0; i < 24; ++i) press(start);
    VF_CHECK(start.accepted == 1 && start.clicks == 25 && task.running());
    // A live change should complete much sooner than the ten-second run.
    VF_CHECK(speed.focus() == OK);
    GUITHREADINFO info = {};
    info.cbSize = sizeof(info);
    const auto thread = GetWindowThreadProcessId(start.handle, nullptr);
    VF_CHECK(thread && GetGUIThreadInfo(thread, &info) && info.hwndFocus &&
             info.hwndFocus != start.handle &&
             GetParent(info.hwndFocus) == GetParent(start.handle));
    SendMessageW(info.hwndFocus, WM_KEYDOWN, VK_END, 1);
    SendMessageW(info.hwndFocus, WM_KEYUP, VK_END, 0xc0000001u);
    VF_CHECK(speed.rate() == 100);
    wait_for([&] { return !task.running(); });
    std::size_t count = 0;
    VF_CHECK(rows.item_count(count) == OK && count == 1 &&
             rows.item(0, item) == OK && item.key == "user" &&
             item.text == "My file" && rows.revision() == 3);
    std::string state;
    VF_CHECK(progress.value(amount) == OK && amount == 100 &&
             status.progress(reported) == OK && reported == 100 &&
             status.text(state) == OK && state == "Background task complete");

    VF_CHECK(start.focus() == OK);
    press(start);
    VF_CHECK(start.accepted == 2 && task.running());
    wait_for([&] {
        return progress.value(amount) == OK && amount > 0 && amount < 100;
    });
    VF_CHECK(window.close() == OK && window.wait_closed() == OK);
    task.join();
    VF_CHECK(rows.item_count(count) == OK && count == 1 &&
             rows.item(0, item) == OK && item.key == "user" &&
             rows.revision() == 5);
    VF_CHECK(!task.running() && window.destruct() == OK);
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/scroll_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Content final : Control {};

    struct SelectionProbe final : ListView {
        std::atomic<unsigned> calls{0};
        std::atomic<std::size_t> reported{NO_SELECTION};
        std::atomic<DWORD> thread{0};
        std::atomic<bool> coherent{true};

        void on_selection_changed(std::size_t index) noexcept override {
            std::size_t current = NO_SELECTION;
            if (current_index(current) != OK || current != index) {
                coherent = false;
            }
            reported = index;
            thread = GetCurrentThreadId();
            ++calls;
        }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    constexpr std::size_t COUNT = 16;
    constexpr std::size_t PAGE_ROWS = 3;
    constexpr auto LAST_FIRST_ROW = COUNT - PAGE_ROWS;
    MutableItemModel model;
    for (std::size_t index = 0; index < COUNT; ++index) {
        ModelItem item;
        item.key = std::to_string(index);
        item.text = "Task " + item.key;
        ModelChange change;
        VF_CHECK(model.insert(index, item, change) == OK);
    }

    ScrollView viewport;
    Content content;
    SelectionProbe list;
    MainWindows window;
    VF_CHECK(viewport.set_size({220, 132}) == OK);
    VF_CHECK(viewport.set_content_size({220, 640}) == OK);
    VF_CHECK(viewport.set_content(content) == OK);
    VF_CHECK(list.set_size({180, 84}) == OK);
    VF_CHECK(list.set_model(&model) == OK);
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.set_title("ViewFerry ListView Scrolling Test") == OK);
    VF_CHECK(window.attach(viewport) == OK);
    VF_CHECK(window.attach(list, content) == OK);

    const HWND parent =
        FindWindowW(nullptr, L"ViewFerry ListView Scrolling Test");
    VF_CHECK(parent);
    const auto child = [](HWND window) {
        return FindWindowExW(window, nullptr, L"ViewFerry.Control", nullptr);
    };
    const HWND native_viewport = child(parent);
    VF_CHECK(native_viewport);
    const HWND native_content = child(native_viewport);
    VF_CHECK(native_content);
    const HWND native_list = child(native_content);
    VF_CHECK(native_list);
    const DWORD ui_thread = GetWindowThreadProcessId(native_list, nullptr);
    VF_CHECK(window.show() == OK && list.focus() == OK);

    const auto click_top = [&] {
        SendMessageW(native_list, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(9, 4));
    };
    const auto key = [&](WPARAM code) {
        SendMessageW(native_list, WM_KEYDOWN, code, 0);
    };
    const auto selected = [&](std::size_t expected) {
        std::size_t index = ListView::NO_SELECTION;
        return list.current_index(index) == OK && index == expected &&
               list.reported == expected && list.coherent;
    };
    VF_CHECK(list.set_current_index(0) == OK && selected(0) &&
             list.calls == 1 && list.thread == ui_thread);
    key(VK_END);
    VF_CHECK(selected(COUNT - 1));
    click_top();
    VF_CHECK(selected(LAST_FIRST_ROW));
    key(VK_HOME);
    VF_CHECK(selected(0));
    VF_CHECK(list.calls == 4);

    UINT lines = 3;
    (void)SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    if (lines != 0) {
        const auto wheel = [&](short delta) {
            SendMessageW(native_list, WM_MOUSEWHEEL,
                         MAKEWPARAM(0, static_cast<WORD>(delta)), 0);
        };
        VF_CHECK(viewport.set_scroll_offset({0, 0}) == OK);
        wheel(-WHEEL_DELTA / 2);
        click_top();
        VF_CHECK(selected(0) && list.calls == 4);
        wheel(-WHEEL_DELTA / 2);
        VF_CHECK(selected(0));

        // An update to the selected row must leave manual browsing in place.
        ModelItem updated;
        VF_CHECK(model.item(0, updated) == OK);
        updated.text = "Updated progress";
        ModelChange change;
        VF_CHECK(model.update(0, updated, change) == OK);
        VF_CHECK(list.refresh() == OK);
        UpdateWindow(native_list);
        ControlPosition offset = {};
        VF_CHECK(viewport.scroll_offset(offset) == OK && offset.y == 0);
        click_top();
        const auto expected =
            lines == WHEEL_PAGESCROLL
                ? PAGE_ROWS
                : std::min(LAST_FIRST_ROW, static_cast<std::size_t>(lines));
        VF_CHECK(selected(expected) && list.calls == 5);

        key(VK_END);
        VF_CHECK(selected(COUNT - 1));
        wheel(-WHEEL_DELTA);
        VF_CHECK(viewport.scroll_offset(offset) == OK && offset.y > 0);
        const auto scrolled = offset.y;
        key(VK_HOME);
        VF_CHECK(selected(0));
        wheel(WHEEL_DELTA);
        VF_CHECK(viewport.scroll_offset(offset) == OK && offset.y < scrolled);
    }

    const auto calls = list.calls.load();
    VF_CHECK(list.set_current_index(ListView::NO_SELECTION) == OK);
    VF_CHECK(selected(ListView::NO_SELECTION) && list.calls == calls + 1);
    VF_CHECK(list.set_current_index(ListView::NO_SELECTION) == OK);
    VF_CHECK(list.calls == calls + 1);
    VF_CHECK(list.set_current_index(0) == OK && selected(0));
    ModelChange change;
    VF_CHECK(model.remove(0, change) == OK);
    // The callback can pump a state query while its own query is pending.
    // Wait for completion of the asynchronous notification itself.
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (list.calls < calls + 3 &&
           std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    VF_CHECK(selected(ListView::NO_SELECTION) && list.calls == calls + 3 &&
             list.thread == ui_thread);
    VF_CHECK(window.destruct() == OK);
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cwchar>
#include <thread>
#include <vector>

#include <view_ferry/main_windows.hpp>

namespace {
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;
    using view_ferry::MainWindowsState;

    constexpr wchar_t WINDOW_CLASS_NAME[] = L"ViewFerry.MainWindows";

    BOOL CALLBACK collect_windows(HWND hwnd, LPARAM parameter) {
        DWORD process_id = 0;
        wchar_t class_name[64] = {};
        if (GetWindowThreadProcessId(hwnd, &process_id) == 0 ||
            process_id != GetCurrentProcessId() ||
            GetClassNameW(hwnd, class_name, 64) == 0 ||
            wcscmp(class_name, WINDOW_CLASS_NAME) != 0) {
            return TRUE;
        }
        auto& windows = *reinterpret_cast<std::vector<HWND>*>(parameter);
        windows.push_back(hwnd);
        return TRUE;
    }

    std::vector<HWND> current_windows() {
        std::vector<HWND> windows;
        EnumWindows(collect_windows, reinterpret_cast<LPARAM>(&windows));
        return windows;
    }

    template <typename Predicate>
    bool wait_until(Predicate ready) noexcept {
        const auto start = GetTickCount();
        while (!ready()) {
            if (GetTickCount() - start > 2000) {
                return false;
            }
            std::this_thread::yield();
        }
        return true;
    }
}  // namespace

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    MainWindows first;
    MainWindows second;
    ErrorCode first_result = ErrorCode::INVALID_STATE;
    ErrorCode second_result = ErrorCode::INVALID_STATE;
    std::atomic<bool> creator_finished{false};
    std::atomic<unsigned int> caller_ticks{0};

    std::thread creator([&] {
        first_result = first.construct();
        second_result = second.construct();
        creator_finished = true;
    });
    while (!creator_finished.load()) {
        ++caller_ticks;
        Sleep(1);
    }
    creator.join();

    VF_CHECK(caller_ticks.load() > 0);
    VF_CHECK(first_result == ErrorCode::SUCCESS);
    VF_CHECK(second_result == ErrorCode::SUCCESS);
    VF_CHECK(first.state() == MainWindowsState::READY);
    VF_CHECK(second.state() == MainWindowsState::READY);

    const auto windows = current_windows();
    VF_CHECK(windows.size() == 2);
    const auto first_thread = GetWindowThreadProcessId(windows[0], nullptr);
    const auto second_thread = GetWindowThreadProcessId(windows[1], nullptr);
    VF_CHECK(first_thread != 0 && second_thread != 0);
    VF_CHECK(first_thread != second_thread);
    VF_CHECK(first_thread != GetCurrentThreadId());
    VF_CHECK(second_thread != GetCurrentThreadId());

    VF_CHECK(first.show() == ErrorCode::SUCCESS);
    VF_CHECK(second.show() == ErrorCode::SUCCESS);
    VF_CHECK(first.close() == ErrorCode::SUCCESS);
    VF_CHECK(first.state() == MainWindowsState::CLOSING);
    VF_CHECK(second.state() == MainWindowsState::READY);
    VF_CHECK(wait_until([] { return current_windows().size() == 1; }));

    bool visible = false;
    VF_CHECK(second.is_visible(visible) == ErrorCode::SUCCESS && visible);
    VF_CHECK(second.hide() == ErrorCode::SUCCESS);
    VF_CHECK(second.show() == ErrorCode::SUCCESS);
    VF_CHECK(second.is_visible(visible) == ErrorCode::SUCCESS && visible);

    VF_CHECK(first.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(first.state() == MainWindowsState::EMPTY);
    VF_CHECK(second.state() == MainWindowsState::READY);
    VF_CHECK(second.close() == ErrorCode::SUCCESS);
    VF_CHECK(second.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(second.state() == MainWindowsState::EMPTY);
    VF_CHECK(current_windows().empty());
    return 0;
}


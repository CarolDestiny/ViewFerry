// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <cwchar>
#include <view_ferry/main_windows.hpp>

namespace {
    BOOL CALLBACK find_window(HWND hwnd, LPARAM parameter) {
        DWORD process_id = 0;
        GetWindowThreadProcessId(hwnd, &process_id);
        wchar_t name[64] = {};
        if (process_id == GetCurrentProcessId() &&
            GetClassNameW(hwnd, name, 64) &&
            std::wcscmp(name, L"ViewFerry.MainWindows") == 0) {
            *reinterpret_cast<HWND*>(parameter) = hwnd;
            return FALSE;
        }
        return TRUE;
    }
}  // namespace

// Exercise the operations in release builds as well.
#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using view_ferry::ErrorCode;
    using view_ferry::MainWindowsState;
    view_ferry::MainWindows window;
    bool visible = true;
    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(window.show() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.hide() == ErrorCode::NOT_CONSTRUCTED);
    VF_CHECK(window.is_visible(visible) == ErrorCode::NOT_CONSTRUCTED &&
             visible);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.state() == MainWindowsState::READY);
    VF_CHECK(window.is_visible(visible) == ErrorCode::SUCCESS && !visible);

    HWND hwnd = nullptr;
    EnumWindows(find_window, reinterpret_cast<LPARAM>(&hwnd));
    VF_CHECK(hwnd != nullptr);
    const auto thread_id = GetWindowThreadProcessId(hwnd, nullptr);
    VF_CHECK(thread_id && thread_id != GetCurrentThreadId());
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(window.is_visible(visible) == ErrorCode::SUCCESS && visible);
    VF_CHECK(IsWindowVisible(hwnd));
    VF_CHECK(window.hide() == ErrorCode::SUCCESS);
    VF_CHECK(window.is_visible(visible) == ErrorCode::SUCCESS && !visible);
    VF_CHECK(IsWindow(hwnd) && !IsWindowVisible(hwnd));
    VF_CHECK(window.state() == MainWindowsState::READY);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(window.is_visible(visible) == ErrorCode::SUCCESS && visible);
    VF_CHECK(IsWindowVisible(hwnd));

    VF_CHECK(window.close() == ErrorCode::SUCCESS);
    VF_CHECK(!IsWindow(hwnd));
    VF_CHECK(window.state() == MainWindowsState::CLOSING);
    VF_CHECK(window.show() == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.hide() == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.is_visible(visible) == ErrorCode::WINDOW_CLOSING &&
             visible);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}

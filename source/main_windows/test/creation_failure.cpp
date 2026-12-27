// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <cwchar>
#include <thread>
#include <vector>

#include <view_ferry/d2d1_window_resources.hpp>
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
            std::wcscmp(class_name, WINDOW_CLASS_NAME) != 0) {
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
}  // namespace

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW conflicting_class = {};
    conflicting_class.cbSize = sizeof(conflicting_class);
    conflicting_class.hInstance = instance;
    conflicting_class.lpfnWndProc = DefWindowProcW;
    conflicting_class.lpszClassName = WINDOW_CLASS_NAME;
    VF_CHECK(RegisterClassExW(&conflicting_class) != 0);

    MainWindows window;
    VF_CHECK(window.construct() == ErrorCode::WINDOW_CLASS_REGISTRATION_FAILED);
    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(current_windows().empty());
    view_ferry::D2D1WindowResources resources;
    VF_CHECK(resources.construct_window(window) ==
             ErrorCode::WINDOW_CLASS_REGISTRATION_FAILED);
    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(current_windows().empty());
    VF_CHECK(UnregisterClassW(WINDOW_CLASS_NAME, instance) != FALSE);

    VF_CHECK(resources.construct_window(window) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(current_windows().empty());

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.close() == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(current_windows().empty());
    return 0;
}

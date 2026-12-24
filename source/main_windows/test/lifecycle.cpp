// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include <cstdio>
#include <cwchar>
#include <string>
#include <view_ferry/main_windows.hpp>

namespace {
#ifdef _WIN32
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

#endif
    struct TitleProbe final : view_ferry::Control {
        view_ferry::MainWindows* parent = nullptr;
        view_ferry::ErrorCode set_result = view_ferry::ErrorCode::INVALID_STATE;
        view_ferry::ErrorCode read_result = view_ferry::ErrorCode::INVALID_STATE;
        std::string observed;

    protected:
        view_ferry::ErrorCode on_create() noexcept override {
            const std::string value("UI thread title");
            set_result = parent->set_title(value);
            read_result = parent->title(observed);
            return view_ferry::ErrorCode::SUCCESS;
        }
    };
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
    std::string title;
    const std::string unicode_title("ViewFerry \xe7\xaa\x97\xe5\x8f\xa3");
    VF_CHECK(window.set_title("Synchronous title") == ErrorCode::SUCCESS);
    VF_CHECK(window.title(title) == ErrorCode::SUCCESS &&
             title == "Synchronous title");
    VF_CHECK(window.set_title(unicode_title) == ErrorCode::SUCCESS);
    VF_CHECK(window.title(title) == ErrorCode::SUCCESS &&
             title == unicode_title);
    const std::string invalid_utf8("\xc3\x28", 2);
    VF_CHECK(window.set_title(invalid_utf8) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(window.title(title) == ErrorCode::SUCCESS &&
             title == unicode_title);
    int x = 0;
    int y = 0;
    VF_CHECK(window.position(x, y) == ErrorCode::SUCCESS);
    VF_CHECK(window.set_position(120, 140) == ErrorCode::SUCCESS);
    VF_CHECK(window.position(x, y) == ErrorCode::SUCCESS && x == 120 &&
             y == 140);
    unsigned int width = 0;
    unsigned int height = 0;
    VF_CHECK(window.size(width, height) == ErrorCode::SUCCESS && width > 0 &&
             height > 0);
    VF_CHECK(window.set_size(800, 600) == ErrorCode::SUCCESS);
    VF_CHECK(window.size(width, height) == ErrorCode::SUCCESS && width == 800 &&
             height == 600);
    VF_CHECK(window.set_size(0, 600) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(window.size(width, height) == ErrorCode::SUCCESS && width == 800 &&
             height == 600);

    TitleProbe probe;
    probe.parent = &window;
    VF_CHECK(window.attach(probe) == ErrorCode::SUCCESS);
    VF_CHECK(probe.set_result == ErrorCode::SUCCESS &&
             probe.read_result == ErrorCode::SUCCESS &&
             probe.observed == "UI thread title");
    VF_CHECK(window.detach(probe) == ErrorCode::SUCCESS);

#ifdef _WIN32
    HWND hwnd = nullptr;
    EnumWindows(find_window, reinterpret_cast<LPARAM>(&hwnd));
    VF_CHECK(hwnd != nullptr);
    wchar_t native_title[64] = {};
    VF_CHECK(GetWindowTextW(hwnd, native_title, 64) > 0 &&
             std::wcscmp(native_title, L"UI thread title") == 0);
    const auto thread_id = GetWindowThreadProcessId(hwnd, nullptr);
    VF_CHECK(thread_id && thread_id != GetCurrentThreadId());
#endif
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(window.is_visible(visible) == ErrorCode::SUCCESS && visible);
#ifdef _WIN32
    VF_CHECK(IsWindowVisible(hwnd));
#endif
    VF_CHECK(window.hide() == ErrorCode::SUCCESS);
    VF_CHECK(window.is_visible(visible) == ErrorCode::SUCCESS && !visible);
#ifdef _WIN32
    VF_CHECK(IsWindow(hwnd) && !IsWindowVisible(hwnd));
#endif
    VF_CHECK(window.state() == MainWindowsState::READY);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(window.is_visible(visible) == ErrorCode::SUCCESS && visible);
#ifdef _WIN32
    VF_CHECK(IsWindowVisible(hwnd));
#endif

    VF_CHECK(window.close() == ErrorCode::SUCCESS);
#ifdef _WIN32
    VF_CHECK(!IsWindow(hwnd));
#endif
    VF_CHECK(window.state() == MainWindowsState::CLOSING);
    VF_CHECK(window.show() == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.hide() == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.is_visible(visible) == ErrorCode::WINDOW_CLOSING &&
             visible);
    VF_CHECK(window.set_position(0, 0) == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.size(width, height) == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}

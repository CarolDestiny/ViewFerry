// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <cwchar>
#include <vector>

#include <view_ferry/main_windows.hpp>

namespace {
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;
    using view_ferry::MainWindowsState;

    struct Interrupted final : view_ferry::Control {
        explicit Interrupted(MainWindows& owner) : owner(owner) {}
        MainWindows& owner;
        ErrorCode status = ErrorCode::INVALID_STATE;

        ErrorCode on_create() noexcept override {
            // Interrupt a local nested pump before its wake is consumed.
            // Its stack command must be removed before this callback returns.
            if (!PostThreadMessageW(GetCurrentThreadId(), WM_QUIT, 0, 0)) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            status = owner.set_title("cancelled");
            return ErrorCode::SUCCESS;
        }
    };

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
    MainWindows window;
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    const auto windows = current_windows();
    VF_CHECK(windows.size() == 1);
    const HWND hwnd = windows.front();
    const DWORD ui_thread_id = GetWindowThreadProcessId(hwnd, nullptr);
    VF_CHECK(ui_thread_id != 0 && ui_thread_id != GetCurrentThreadId());

    VF_CHECK(PostMessageW(hwnd, WM_CLOSE, 0, 0) != FALSE);
    VF_CHECK(window.set_title("queued after user close") ==
             ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.wait_closed() == ErrorCode::SUCCESS);
    VF_CHECK(current_windows().empty());
    VF_CHECK(window.state() == MainWindowsState::CLOSING);
    VF_CHECK(window.relayout() == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.set_title("after user close") == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(window.state() == MainWindowsState::EMPTY);
    VF_CHECK(window.join() == ErrorCode::NOT_CONSTRUCTED);

    Interrupted probe(window);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(probe) == ErrorCode::SUCCESS);
    VF_CHECK(probe.status == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.wait_closed() == ErrorCode::SUCCESS);
    VF_CHECK(window.set_title("after quit") == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.close() == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    VF_CHECK(current_windows().empty());
    return 0;
}

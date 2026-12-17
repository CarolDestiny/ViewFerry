// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cassert>
#include <view_ferry/main_windows.hpp>

int main() {
    view_ferry::MainWindows window;
    assert(window.state() == view_ferry::MainWindowsState::EMPTY);
    assert(window.show() == view_ferry::ErrorCode::NOT_CONSTRUCTED);
    assert(window.construct() == view_ferry::ErrorCode::SUCCESS);
    assert(window.state() == view_ferry::MainWindowsState::READY);

    const auto native_window =
        FindWindowW(L"ViewFerry.MainWindows", L"ViewFerry");
    assert(native_window != nullptr);
    const auto native_thread_id =
        GetWindowThreadProcessId(native_window, nullptr);
    assert(native_thread_id != 0);
    assert(native_thread_id != GetCurrentThreadId());

    assert(window.show() == view_ferry::ErrorCode::SUCCESS);
    assert(IsWindowVisible(native_window) != FALSE);
    assert(window.close() == view_ferry::ErrorCode::SUCCESS);
    assert(window.state() == view_ferry::MainWindowsState::CLOSING);
    assert(window.join() == view_ferry::ErrorCode::SUCCESS);
    assert(window.state() == view_ferry::MainWindowsState::STOPPED);
    assert(window.destruct() == view_ferry::ErrorCode::SUCCESS);
    assert(window.state() == view_ferry::MainWindowsState::EMPTY);
    return 0;
}

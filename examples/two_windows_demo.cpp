// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

#include <view_ferry/main_windows.hpp>

namespace {
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;
    using view_ferry::MainWindowsState;

    const char* state_name(MainWindowsState state) noexcept {
        switch (state) {
            case MainWindowsState::EMPTY:
                return "empty";
            case MainWindowsState::CONSTRUCTING:
                return "constructing";
            case MainWindowsState::READY:
                return "ready";
            case MainWindowsState::CLOSING:
                return "closing";
            case MainWindowsState::STOPPED:
                return "stopped";
            case MainWindowsState::DESTRUCTING:
                return "destructing";
            case MainWindowsState::FAILED:
                return "failed";
        }
        return "unknown";
    }

    void close_and_destruct(MainWindows& window) noexcept {
        if (window.state() == MainWindowsState::READY) {
            const auto close_result = window.close();
            std::printf("close result: 0x%08x\n",
                        static_cast<unsigned int>(close_result));
        }
        const auto destruct_result = window.destruct();
        std::printf("destruct result: 0x%08x\n",
                    static_cast<unsigned int>(destruct_result));
    }
}  // namespace

int main() {
    MainWindows first;
    MainWindows second;
    ErrorCode first_result = ErrorCode::INVALID_STATE;
    ErrorCode second_result = ErrorCode::INVALID_STATE;
    std::atomic<bool> constructed{false};

    std::thread creator([&] {
        first_result = first.construct();
        second_result = first_result == ErrorCode::SUCCESS
                            ? second.construct()
                            : ErrorCode::INVALID_STATE;
        constructed = true;
    });

    unsigned int counter = 0;
    while (!constructed.load()) {
        std::printf("caller counter %u while windows are starting\n", counter++);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    creator.join();

    if (first_result != ErrorCode::SUCCESS ||
        second_result != ErrorCode::SUCCESS) {
        std::fprintf(stderr, "window construction failed\n");
        close_and_destruct(first);
        close_and_destruct(second);
        return 1;
    }

    if (first.show() != ErrorCode::SUCCESS ||
        second.show() != ErrorCode::SUCCESS) {
        std::fprintf(stderr, "window display failed\n");
        close_and_destruct(first);
        close_and_destruct(second);
        return 1;
    }

    std::puts("two windows are running; close the first one after a few seconds");
    for (unsigned int tick = 0; tick < 50; ++tick) {
        std::printf("caller counter %u, first=%s, second=%s\n", counter++,
                    state_name(first.state()), state_name(second.state()));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    std::puts("requesting the first window to close");
    close_and_destruct(first);
    for (unsigned int tick = 0; tick < 50; ++tick) {
        std::printf("caller counter %u, second=%s\n", counter++,
                    state_name(second.state()));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    std::puts("requesting the second window to close");
    close_and_destruct(second);
    return 0;
}

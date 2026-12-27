// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

#include "control_backend.hpp"

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return false;                                                 \
        }                                                                 \
    } while (false)

    // Exercise the absent-painter path independently of which stock
    // controls happen to have gained a native painter.
    struct MissingPainter final : Control {
        MissingPainter() noexcept {
            control_detail::Backend::for_builtin(*this);
        }
    };

    bool retry_construction() {
        MissingPainter unsupported;
        MainWindows window;
        const auto* display_name = std::getenv("DISPLAY");
        VF_CHECK(display_name && display_name[0]);
        const std::string display(display_name);

        // This process has no window threads while changing its environment.
        VF_CHECK(unsetenv("DISPLAY") == 0);
        const auto failed = window.construct();
        VF_CHECK(setenv("DISPLAY", display.c_str(), 1) == 0);
        VF_CHECK(failed == ErrorCode::WINDOW_CREATION_FAILED);
        VF_CHECK(window.state() == MainWindowsState::EMPTY);
        VF_CHECK(window.show() == ErrorCode::NOT_CONSTRUCTED);
        VF_CHECK(window.destruct() == OK);
        VF_CHECK(window.construct() == OK);
        VF_CHECK(window.construct() == ErrorCode::ALREADY_CONSTRUCTED);
        VF_CHECK(window.attach(unsupported) ==
                 ErrorCode::WINDOW_CREATION_FAILED);
        bool attached = true;
        VF_CHECK(unsupported.is_attached(attached) == OK && !attached);
        ObservationSnapshot empty;
        VF_CHECK(window.observation_snapshot(empty) == OK &&
                 empty.controls.empty());

        std::string title;
        const std::string unicode_title("ViewFerry \xe7\xaa\x97\xe5\x8f\xa3");
        const std::string invalid_utf8("\xc3\x28", 2);
        VF_CHECK(window.set_title(unicode_title) == OK);
        VF_CHECK(window.title(title) == OK && title == unicode_title);
        VF_CHECK(window.set_title(invalid_utf8) == ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(window.title(title) == OK && title == unicode_title);

        VF_CHECK(window.set_size(176, 140) == OK);
        VF_CHECK(window.set_size(0, 140) == ErrorCode::INVALID_ARGUMENT);
        unsigned width = 0;
        unsigned height = 0;
        VF_CHECK(window.size(width, height) == OK && width == 176 &&
                 height == 140);
        VF_CHECK(window.close() == OK && window.wait_closed() == OK);
        VF_CHECK(window.state() == MainWindowsState::CLOSING);
        VF_CHECK(window.close() == ErrorCode::WINDOW_CLOSING);
        VF_CHECK(window.construct() == ErrorCode::ALREADY_CONSTRUCTED);
        VF_CHECK(window.destruct() == OK && window.destruct() == OK);
        VF_CHECK(window.state() == MainWindowsState::EMPTY);
        VF_CHECK(window.join() == ErrorCode::NOT_CONSTRUCTED);
        VF_CHECK(window.construct() == OK);
        return true;
    }

    bool update_window(MainWindows& window, const std::string& title,
                       unsigned start_width) {
        for (unsigned i = 0; i < 16; ++i) {
            const auto revised_title = title + std::to_string(i);
            VF_CHECK(window.set_title(revised_title) == OK);
            VF_CHECK(window.set_size(start_width + i, 140) == OK);
            std::string observed;
            VF_CHECK(window.title(observed) == OK && observed == revised_title);
            unsigned width = 0;
            unsigned height = 0;
            VF_CHECK(window.size(width, height) == OK &&
                     width == start_width + i && height == 140);
        }
        return true;
    }

    bool close_during_updates() {
        Button button;
        MainWindows first;
        MainWindows second;
        VF_CHECK(first.construct() == OK && second.construct() == OK);
        VF_CHECK(first.attach(button) == OK);
        std::atomic<unsigned> started{0};
        std::atomic<bool> valid{true};
        std::thread workers[4];
        for (auto& worker : workers) {
            worker = std::thread([&] {
                for (int i = 0; i < 64; ++i) {
                    const auto result = button.set_text(std::to_string(i));
                    if (result != OK && result != ErrorCode::WINDOW_CLOSING &&
                        result != ErrorCode::INVALID_STATE) {
                        valid = false;
                    }
                    if (!i) {
                        ++started;
                    }
                }
            });
        }
        while (started.load() != 4) {
            std::this_thread::yield();
        }
        // No request posted to the old owner may run on the new UI thread.
        const auto closed = first.close();
        const auto attached = second.attach(button);
        for (auto& worker : workers) {
            worker.join();
        }
        VF_CHECK(closed == OK && attached == OK && valid);
        VF_CHECK(first.wait_closed() == OK);
        ObservationSnapshot snapshot;
        VF_CHECK(first.observation_snapshot(snapshot) == OK &&
                 snapshot.controls.empty());
        VF_CHECK(button.set_text("second") == OK);
        std::string actual;
        VF_CHECK(button.text(actual) == OK && actual == "second");
        VF_CHECK(second.close() == OK);
        return true;
    }

    bool two_window_threads() {
        MainWindows first;
        MainWindows second;
        bool first_ok = false;
        bool second_ok = false;
        std::thread first_worker([&] {
            first_ok =
                first.construct() == OK && update_window(first, "first", 200);
        });
        std::thread second_worker([&] {
            second_ok = second.construct() == OK &&
                        update_window(second, "second", 300);
        });
        first_worker.join();
        second_worker.join();
        VF_CHECK(first_ok && second_ok);
        VF_CHECK(first.state() == MainWindowsState::READY &&
                 second.state() == MainWindowsState::READY);
        VF_CHECK(first.close() == OK && first.wait_closed() == OK);
        VF_CHECK(first.destruct() == OK);
        VF_CHECK(second.state() == MainWindowsState::READY &&
                 update_window(second, "still open", 350));
        VF_CHECK(second.close() == OK && second.wait_closed() == OK);
        return second.destruct() == OK;
    }
}  // namespace

int main() {
    return retry_construction() && two_window_threads() &&
                   close_during_updates()
               ? 0
               : 1;
}

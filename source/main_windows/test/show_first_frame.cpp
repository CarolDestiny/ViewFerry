// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <view_ferry/d2d1_control.hpp>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr DWORD SHOW_TIMEOUT_MS = 2500;
    constexpr DWORD EVENT_TIMEOUT_MS = 5500;

    class Event {
    public:
        Event() noexcept
            : handle_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {
            VF_CHECK(handle_);
        }

        ~Event() noexcept { CloseHandle(handle_); }

        Event(const Event&) = delete;
        Event& operator=(const Event&) = delete;

        bool wait(DWORD timeout_ms = EVENT_TIMEOUT_MS) const noexcept {
            return WaitForSingleObject(handle_, timeout_ms) == WAIT_OBJECT_0;
        }

        void signal() const noexcept { VF_CHECK(SetEvent(handle_)); }

    private:
        HANDLE handle_;
    };

    class Probe final : public D2D1Control {
    public:
        Event draw_entered;
        Event draw_resume;
        Event draw_finished;

    protected:
        ErrorCode on_draw_d2d1(const D2D1DrawEvent&) noexcept override {
            if (!had_first_frame_) {
                had_first_frame_ = true;
                draw_entered.signal();
                VF_CHECK(draw_resume.wait());
                draw_finished.signal();
            }
            return OK;
        }

    private:
        bool had_first_frame_ = false;
    };
}  // namespace

int main(int argc, char** argv) {
    const bool inactive = argc == 2 && std::strcmp(argv[1], "--inactive") == 0;
    VF_CHECK(argc == 1 || inactive);
    Probe child;
    MainWindows window;
    VF_CHECK(window.construct() == OK);
    VF_CHECK(child.set_position({12, 12}) == OK);
    VF_CHECK(child.set_size({120, 90}) == OK);
    VF_CHECK(window.attach(child) == OK);
    bool visible = true;
    VF_CHECK(window.is_visible(visible) == OK && !visible);

    Event show_finished;
    auto result = ErrorCode::INVALID_STATE;
    std::thread caller([&] {
        result = inactive ? window.show_inactive() : window.show();
        show_finished.signal();
    });

    VF_CHECK(child.draw_entered.wait());
    // The call may already have returned when the first paint starts. Either
    // way it must complete while the UI thread is paused in the callback.
    const bool returned_before_releasing_draw =
        show_finished.wait(SHOW_TIMEOUT_MS);
    child.draw_resume.signal();
    VF_CHECK(child.draw_finished.wait());
    VF_CHECK(show_finished.wait());
    caller.join();

    VF_CHECK(result == OK);
    VF_CHECK(window.is_visible(visible) == OK && visible);
    VF_CHECK(window.close() == OK && window.wait_closed() == OK);
    bool attached = true;
    VF_CHECK(child.is_attached(attached) == OK && !attached);
    VF_CHECK(window.destruct() == OK);
    VF_CHECK(returned_before_releasing_draw);
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <string>
#include <thread>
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

    class InputProbe final : public Control {
    public:
        std::atomic<HWND> native{nullptr};
        std::atomic<unsigned> gained{0};
        std::atomic<unsigned> lost{0};
        std::atomic<unsigned> keys{0};

    protected:
        void on_focus_gained() noexcept override { ++gained; }
        void on_focus_lost() noexcept override { ++lost; }

        void on_key_down(const KeyEvent& event) noexcept override {
            if (event.key == VK_F8) {
                VF_CHECK(native && GetFocus() == native);
                ++keys;
            }
        }
    };

    struct WindowTrace {
        std::atomic<HWND> window{nullptr};
        std::atomic<unsigned> passive_shows{0};
        std::atomic<unsigned> activating_shows{0};
        std::atomic<unsigned> activations{0};
    };

    WindowTrace trace;

    LRESULT CALLBACK trace_window(int code, WPARAM w, LPARAM l) noexcept {
        if (code >= 0) {
            const auto& message = *reinterpret_cast<const CWPSTRUCT*>(l);
            if (message.hwnd == trace.window) {
                if (message.message == WM_ACTIVATE &&
                    LOWORD(message.wParam) != WA_INACTIVE) {
                    ++trace.activations;
                } else if (message.message == WM_WINDOWPOSCHANGING) {
                    const auto& pos =
                        *reinterpret_cast<const WINDOWPOS*>(message.lParam);
                    if (pos.flags & SWP_SHOWWINDOW) {
                        if (pos.flags & SWP_NOACTIVATE) {
                            ++trace.passive_shows;
                        } else {
                            ++trace.activating_shows;
                        }
                    }
                }
            }
        }
        return CallNextHookEx(nullptr, code, w, l);
    }

    struct NativeWindow {
        HWND top;
        HWND child;
        DWORD thread;
    };

    NativeWindow prepare(MainWindows& window, InputProbe& input,
                         const wchar_t* label) {
        const auto title =
            std::wstring(label) + L" " + std::to_wstring(GetCurrentProcessId());
        VF_CHECK(window.construct() == OK);
        VF_CHECK(window.set_title(std::string(title.begin(), title.end())) ==
                 OK);
        VF_CHECK(input.set_position({10, 10}) == OK);
        VF_CHECK(input.set_size({100, 40}) == OK && window.attach(input) == OK);

        const auto top = FindWindowW(L"ViewFerry.MainWindows", title.c_str());
        VF_CHECK(top);
        const auto child = GetWindow(top, GW_CHILD);
        DWORD pid = 0;
        const auto thread = GetWindowThreadProcessId(top, &pid);
        VF_CHECK(child && thread && pid == GetCurrentProcessId() &&
                 thread != GetCurrentThreadId());
        VF_CHECK(GetWindowThreadProcessId(child, nullptr) == thread);
        input.native = child;
        return {top, child, thread};
    }

    GUITHREADINFO thread_info(DWORD thread) {
        GUITHREADINFO result = {};
        result.cbSize = sizeof(result);
        VF_CHECK(GetGUIThreadInfo(thread, &result));
        return result;
    }

    void check_visible(MainWindows& window, const NativeWindow& native,
                       bool expected) {
        bool visible = !expected;
        VF_CHECK(window.is_visible(visible) == OK && visible == expected);
        VF_CHECK((IsWindowVisible(native.top) != FALSE) == expected);
        VF_CHECK((IsWindowVisible(native.child) != FALSE) == expected);
    }

    ErrorCode show_from_worker(MainWindows& window) {
        std::promise<ErrorCode> result;
        auto finished = result.get_future();
        std::thread worker([&] { result.set_value(window.show_inactive()); });
        VF_CHECK(finished.wait_for(std::chrono::seconds(3)) ==
                 std::future_status::ready);
        worker.join();
        return finished.get();
    }

    void check_inactive_show(MainWindows& window, const NativeWindow& native,
                             bool hidden, bool worker = false) {
        const auto before = thread_info(native.thread);
        const auto passive_shows = trace.passive_shows.load();
        const auto activating_shows = trace.activating_shows.load();
        const auto activations = trace.activations.load();
        const auto style = GetWindowLongPtrW(native.top, GWL_EXSTYLE);

        VF_CHECK((worker ? show_from_worker(window) : window.show_inactive()) ==
                 OK);
        check_visible(window, native, true);
        const auto after = thread_info(native.thread);
        VF_CHECK(after.hwndActive == before.hwndActive &&
                 after.hwndFocus == before.hwndFocus);
        VF_CHECK(trace.activating_shows == activating_shows &&
                 trace.activations == activations);
        if (hidden) {
            // The request must carry the native no-activate flag even when
            // the system would not have promoted this thread to foreground.
            VF_CHECK(trace.passive_shows > passive_shows);
        }
        VF_CHECK((GetWindowLongPtrW(native.top, GWL_EXSTYLE) &
                  WS_EX_NOACTIVATE) == (style & WS_EX_NOACTIVATE));
    }

    void use_input(const NativeWindow& native, InputProbe& input) {
        VF_CHECK(input.focus() == OK);
        bool focused = false;
        VF_CHECK(input.is_focused(focused) == OK && focused);
        VF_CHECK(thread_info(native.thread).hwndFocus == native.child);
        const auto before = input.keys.load();
        DWORD_PTR response = 0;
        constexpr UINT FLAGS = SMTO_ABORTIFHUNG | SMTO_BLOCK;
        VF_CHECK(SendMessageTimeoutW(native.child, WM_KEYDOWN, VK_F8, 1, FLAGS,
                                     1500, &response));
        VF_CHECK(SendMessageTimeoutW(native.child, WM_KEYUP, VK_F8,
                                     static_cast<LPARAM>(0xc0000001u), FLAGS,
                                     1500, &response));
        VF_CHECK(input.keys == before + 1);
    }
}  // namespace

int main() {
    InputProbe first_input, second_input;
    MainWindows first, second;
    VF_CHECK(second.show_inactive() == ErrorCode::NOT_CONSTRUCTED);
    const auto anchor = prepare(first, first_input, L"ViewFerry focus anchor");
    const auto candidate =
        prepare(second, second_input, L"ViewFerry inactive show");
    VF_CHECK(anchor.thread != candidate.thread);

    trace.window = candidate.top;
    const auto hook = SetWindowsHookExW(WH_CALLWNDPROC, trace_window, nullptr,
                                        candidate.thread);
    VF_CHECK(hook);

    VF_CHECK(first.show() == OK && first_input.focus() == OK);
    const auto anchor_state = thread_info(anchor.thread);
    VF_CHECK(anchor_state.hwndFocus == anchor.child);
    const auto gained = first_input.gained.load();
    const auto lost = first_input.lost.load();
    const auto check_anchor = [&] {
        bool focused = false;
        VF_CHECK(first_input.is_focused(focused) == OK && focused);
        const auto state = thread_info(anchor.thread);
        VF_CHECK(state.hwndActive == anchor_state.hwndActive &&
                 state.hwndFocus == anchor.child);
        VF_CHECK(first_input.gained == gained && first_input.lost == lost);
        VF_CHECK(second_input.gained == 0 && second_input.lost == 0);
    };

    check_visible(second, candidate, false);
    check_inactive_show(second, candidate, true, true);
    check_anchor();
    check_inactive_show(second, candidate, false);
    check_anchor();

    VF_CHECK(second.hide() == OK);
    check_visible(second, candidate, false);
    check_inactive_show(second, candidate, true);
    check_anchor();

    // Showing without activation does not leave the window unfocusable.
    use_input(candidate, second_input);
    check_inactive_show(second, candidate, false);
    use_input(candidate, second_input);

    VF_CHECK(second.hide() == OK);
    check_visible(second, candidate, false);
    VF_CHECK(second.show() == OK);
    check_visible(second, candidate, true);
    use_input(candidate, second_input);

    VF_CHECK(UnhookWindowsHookEx(hook));
    VF_CHECK(second.close() == OK && second.wait_closed() == OK);
    VF_CHECK(second.show_inactive() == ErrorCode::WINDOW_CLOSING);
    VF_CHECK(second.destruct() == OK);
    VF_CHECK(second.show_inactive() == ErrorCode::NOT_CONSTRUCTED);

    VF_CHECK(first.close() == OK && first.wait_closed() == OK);
    VF_CHECK(first.destruct() == OK);
    return 0;
}

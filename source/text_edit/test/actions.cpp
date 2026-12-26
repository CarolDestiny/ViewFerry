// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

#include "control_backend.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    constexpr auto OK = ErrorCode::SUCCESS;

    void send(HWND window, UINT message, WPARAM key, LPARAM flags) noexcept {
        DWORD_PTR result = 0;
        VF_CHECK(SendMessageTimeoutW(window, message, key, flags,
                                     SMTO_BLOCK | SMTO_ABORTIFHUNG, 2500,
                                     &result));
    }

    void key(HWND window, WPARAM value) noexcept {
        send(window, WM_KEYDOWN, value, 1);
        send(window, WM_KEYUP, value, static_cast<LPARAM>(0xc0000001u));
    }

    class Probe final : public TextEdit {
    public:
        void expect_owner(DWORD thread) noexcept { thread_ = thread; }

        void check_actions(int submits, int cancels) const noexcept {
            VF_CHECK(submits_.load() == submits && cancels_.load() == cancels);
        }

    protected:
        void on_submit() noexcept override {
            check_thread();
            ++submits_;
        }

        void on_cancel() noexcept override {
            check_thread();
            ++cancels_;
        }

        void on_text_edited(const std::string&) noexcept override {
            VF_CHECK(false);
        }

    private:
        void check_thread() noexcept {
            VF_CHECK(GetCurrentThreadId() == thread_);
            std::string committed;
            VF_CHECK(text(committed) == OK && !committed.empty());
        }

        DWORD thread_ = 0;
        std::atomic<int> submits_{0};
        std::atomic<int> cancels_{0};
    };

    struct OtherControl final : Control {};

    struct QueryNative final : control_detail::ExtensionRequest {
        explicit QueryNative(Control& target) noexcept
            : backend(*Backend::get(target)) {}

        ErrorCode apply() noexcept override {
            window = backend.window;
            thread = GetCurrentThreadId();
            return window ? OK : ErrorCode::INVALID_STATE;
        }

        Backend& backend;
        HWND window = nullptr;
        DWORD thread = 0;
    };

    struct CompositionKeys final : control_detail::ExtensionRequest {
        explicit CompositionKeys(Probe& field) noexcept
            : backend(*Backend::get(field)), field(field) {}

        ErrorCode apply() noexcept override {
            const auto window = backend.window;
            const std::string preview = "\xe6\x8b\xbc\xe9\x9f\xb3";
            backend.deliver_composition(nullptr, &preview);
            const auto generation = backend.composition_generation;
            if (reset_preview) {
                const control_detail::Host::LayoutScope scope(*backend.owner);
                VF_CHECK(field.reset_text("draft") == OK &&
                         backend.composition_generation == generation + 1);
                VF_CHECK(ValidateRect(window, nullptr));
                send(window, WM_IME_ENDCOMPOSITION, 0, 0);
                VF_CHECK(!GetUpdateRect(window, nullptr, FALSE));
                return OK;
            }
            VF_CHECK(ValidateRect(window, nullptr));
            key(window, VK_RETURN);
            send(window, WM_CHAR, 0x0d, 1);
            key(window, VK_ESCAPE);
            send(window, WM_CHAR, 0x1b, 1);
            key(window, VK_PROCESSKEY);
            field.check_actions(1, 1);
            VF_CHECK(backend.composition_generation == generation &&
                     !GetUpdateRect(window, nullptr, FALSE));

            // A pending preview requests repaint when it is cancelled.
            send(window, WM_IME_ENDCOMPOSITION, 0, 0);
            VF_CHECK(GetUpdateRect(window, nullptr, FALSE));
            return OK;
        }

        Backend& backend;
        Probe& field;
        bool reset_preview = false;
    };

    ObservationRevision observation_revision(const MainWindows& window) {
        ObservationSnapshot snapshot;
        VF_CHECK(window.observation_snapshot(snapshot) == OK);
        return snapshot.revision;
    }
}  // namespace

int main() {
    Probe field;
    OtherControl other;
    MainWindows window;
    VF_CHECK(window.construct() == OK && window.set_size(340, 140) == OK);
    VF_CHECK(field.reset_text("draft") == OK &&
             field.set_position({10, 10}) == OK &&
             field.set_size({240, 40}) == OK);
    VF_CHECK(other.set_position({10, 66}) == OK &&
             other.set_size({90, 32}) == OK);
    VF_CHECK(window.attach(field) == OK && window.attach(other) == OK &&
             window.show() == OK && field.focus() == OK);
    QueryNative native(field);
    VF_CHECK(Backend::run(&native.backend, native) == OK);
    field.expect_owner(native.thread);
    const auto child = native.window;
    VF_CHECK(field.set_selection(1, 3) == OK);
    const auto revision = observation_revision(window);

    key(child, VK_RETURN);
    send(child, WM_CHAR, 0x0d, 1);
    key(child, VK_ESCAPE);
    send(child, WM_CHAR, 0x1b, 1);
    field.check_actions(1, 1);

    send(child, WM_KEYDOWN, VK_RETURN, (1L << 30) | 1);
    send(child, WM_KEYDOWN, VK_ESCAPE, (1L << 30) | 1);
    for (WPARAM modifier : {VK_SHIFT, VK_CONTROL}) {
        send(child, WM_KEYDOWN, modifier, 1);
        key(child, VK_RETURN);
        key(child, VK_ESCAPE);
        send(child, WM_KEYUP, modifier, static_cast<LPARAM>(0xc0000001u));
    }
    send(child, WM_SYSKEYDOWN, VK_RETURN, (1L << 29) | 1);
    send(child, WM_SYSKEYDOWN, VK_ESCAPE, (1L << 29) | 1);
    field.check_actions(1, 1);

    CompositionKeys composing(field);
    VF_CHECK(Backend::run(&composing.backend, composing) == OK);
    key(child, VK_RETURN);
    key(child, VK_ESCAPE);
    field.check_actions(2, 2);

    VF_CHECK(other.focus() == OK);
    key(child, VK_RETURN);
    key(child, VK_ESCAPE);
    field.check_actions(2, 2);
    VF_CHECK(field.focus() == OK);
    std::size_t start = 0, end = 0;
    VF_CHECK(field.selection(start, end) == OK && start == 1 && end == 3);
    VF_CHECK(observation_revision(window) == revision);
    composing.reset_preview = true;
    VF_CHECK(Backend::run(&composing.backend, composing) == OK);
    VF_CHECK(field.selection(start, end) == OK && start == 5 && end == 5);
    VF_CHECK(observation_revision(window) == revision);
    VF_CHECK(field.reset_text("other row") == OK);
    VF_CHECK(observation_revision(window) == revision + 1);
    field.check_actions(2, 2);
    VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
             window.destruct() == OK);
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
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
    constexpr auto RELEASE = static_cast<LPARAM>(0xc0000001u);

    struct Field final : TextEdit {
        void on_text_edited(const std::string&) noexcept override {
            VF_CHECK(false);
        }

        void on_submit() noexcept override { VF_CHECK(false); }
        void on_cancel() noexcept override { VF_CHECK(false); }
    };

    void send(HWND child, UINT message, WPARAM value, LPARAM flags) noexcept {
        DWORD_PTR result = 0;
        VF_CHECK(SendMessageTimeoutW(child, message, value, flags,
                                     SMTO_BLOCK | SMTO_ABORTIFHUNG, 2500,
                                     &result));
    }

    void key(HWND child, WPARAM value) noexcept {
        send(child, WM_KEYDOWN, value, 1);
        send(child, WM_KEYUP, value, RELEASE);
    }

    void check_selection(const Field& field, std::size_t start,
                         std::size_t end) noexcept {
        std::size_t actual_start = 0, actual_end = 0;
        VF_CHECK(field.selection(actual_start, actual_end) == OK);
        if (start != actual_start || end != actual_end) {
            std::fprintf(stderr, "Selected [%zu, %zu), expected [%zu, %zu)\n",
                         actual_start, actual_end, start, end);
            std::_Exit(1);
        }
    }

    ObservationRevision revision(const MainWindows& window) {
        ObservationSnapshot snapshot;
        VF_CHECK(window.observation_snapshot(snapshot) == OK);
        return snapshot.revision;
    }

    struct DuringPreview final : control_detail::ExtensionRequest {
        explicit DuringPreview(Field& field) noexcept
            : field(field), backend(*Backend::get(field)) {}

        ErrorCode apply() noexcept override {
            control_detail::Host::LayoutScope frame(*backend.owner);
            VF_CHECK(field.set_selection(2, 3) == OK);
            const auto child = backend.window;
            const std::string preview = "\xe6\x8b\xbc\xe9\x9f\xb3";
            backend.deliver_composition(nullptr, &preview);
            const auto generation = backend.composition_generation;
            VF_CHECK(ValidateRect(child, nullptr));

            key(child, VK_HOME);
            key(child, VK_END);
            send(child, WM_KEYDOWN, VK_SHIFT, 1);
            key(child, VK_HOME);
            send(child, WM_KEYUP, VK_SHIFT, RELEASE);
            send(child, WM_KEYDOWN, VK_CONTROL, 1);
            key(child, 'A');
            send(child, WM_KEYUP, VK_CONTROL, RELEASE);
            send(child, WM_CHAR, 1, 1);
            VF_CHECK(backend.composition_generation == generation &&
                     !GetUpdateRect(child, nullptr, FALSE));
            check_selection(field, 2, 3);

            VF_CHECK(field.select_all() == OK);
            check_selection(field, 0, 5);
            VF_CHECK(backend.composition_generation == generation + 1);
            VF_CHECK(ValidateRect(child, nullptr));
            // The explicit selection already discarded the local preview.
            send(child, WM_IME_ENDCOMPOSITION, 0, 0);
            VF_CHECK(!GetUpdateRect(child, nullptr, FALSE));
            return OK;
        }

        Field& field;
        Backend& backend;
    };
}  // namespace

int main() {
    Field field;
    MainWindows window;
    constexpr char VALUE[] = "A\xc2\xb5\xe5\xae\x87\xf0\x9f\x98\x80Z";
    const auto title = std::string("ViewFerry text navigation ") +
                       std::to_string(GetCurrentProcessId());

    // Both history stacks contain an entry when the keyboard tests begin.
    VF_CHECK(field.reset_text("earlier") == OK && field.set_text(VALUE) == OK &&
             field.set_text("later") == OK && field.undo() == OK);
    VF_CHECK(field.set_position({10, 10}) == OK &&
             field.set_size({220, 36}) == OK && window.construct() == OK &&
             window.set_title(title) == OK && window.set_size(280, 90) == OK &&
             window.attach(field) == OK && window.show() == OK &&
             field.focus() == OK);
    const auto root = FindWindowA("ViewFerry.MainWindows", title.c_str());
    const auto child = GetWindow(root, GW_CHILD);
    DWORD process = 0;
    VF_CHECK(root && child && GetWindowThreadProcessId(child, &process) &&
             process == GetCurrentProcessId());
    const auto before = revision(window);

    VF_CHECK(field.set_selection(2, 4) == OK);
    send(child, WM_KEYDOWN, VK_CONTROL, 1);
    key(child, VK_NUMPAD1);
    key(child, VK_F10);
    key(child, VK_F11);
    check_selection(field, 2, 4);
    send(child, WM_KEYDOWN, VK_SHIFT, 1);
    key(child, 'A');
    check_selection(field, 2, 4);
    send(child, WM_KEYUP, VK_SHIFT, RELEASE);

    key(child, VK_HOME);
    check_selection(field, 0, 0);
    key(child, VK_END);
    check_selection(field, 5, 5);
    VF_CHECK(field.set_selection(2, 2) == OK);
    send(child, WM_KEYDOWN, VK_SHIFT, 1);
    key(child, VK_HOME);
    check_selection(field, 0, 2);
    key(child, VK_END);
    check_selection(field, 2, 5);
    send(child, WM_KEYUP, VK_SHIFT, RELEASE);
    key(child, 'A');
    check_selection(field, 0, 5);
    send(child, WM_KEYUP, VK_CONTROL, RELEASE);

    // Ctrl+A leaves the anchor at the start and the active end at the right.
    send(child, WM_KEYDOWN, VK_SHIFT, 1);
    key(child, VK_LEFT);
    check_selection(field, 0, 4);
    send(child, WM_KEYUP, VK_SHIFT, RELEASE);

    VF_CHECK(field.set_selection(2, 4) == OK);
    send(child, WM_KEYDOWN, VK_SHIFT, 1);
    key(child, VK_HOME);
    check_selection(field, 0, 2);
    key(child, VK_RIGHT);
    check_selection(field, 1, 2);
    key(child, VK_RIGHT);
    check_selection(field, 2, 2);
    key(child, VK_END);
    check_selection(field, 2, 5);
    key(child, VK_HOME);
    check_selection(field, 0, 2);
    send(child, WM_KEYUP, VK_SHIFT, RELEASE);

    key(child, VK_END);
    check_selection(field, 5, 5);
    send(child, WM_KEYDOWN, VK_SHIFT, 1);
    key(child, VK_HOME);
    check_selection(field, 0, 5);
    key(child, VK_RIGHT);
    check_selection(field, 1, 5);
    send(child, WM_KEYUP, VK_SHIFT, RELEASE);
    key(child, VK_HOME);
    check_selection(field, 0, 0);

    std::thread worker([&] { VF_CHECK(field.select_all() == OK); });
    worker.join();
    check_selection(field, 0, 5);

    DuringPreview preview(field);
    VF_CHECK(Backend::run(&preview.backend, preview) == OK);
    VF_CHECK(revision(window) == before);
    std::string value;
    VF_CHECK(field.text(value) == OK && value == VALUE);

    // Navigation did not clear redo or add an undo step.
    VF_CHECK(field.redo() == OK && field.text(value) == OK && value == "later");
    VF_CHECK(field.undo() == OK && field.text(value) == OK && value == VALUE);
    check_selection(field, 0, 5);
    VF_CHECK(field.undo() == OK && field.text(value) == OK &&
             value == "earlier");
    VF_CHECK(window.close() == OK && window.destruct() == OK);
    return 0;
}

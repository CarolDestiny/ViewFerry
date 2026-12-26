// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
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
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    ObservationRevision check_observed(const MainWindows& window,
                                       const std::string& text) {
        ObservationSnapshot snapshot;
        VF_CHECK(window.observation_snapshot(snapshot) == OK &&
                 snapshot.controls.size() == 1);
        const auto& control = snapshot.controls.front();
        VF_CHECK(control.type == "text_edit");
        for (const auto& property : control.properties) {
            if (property.name == "text") {
                VF_CHECK(property.value == text);
                return snapshot.revision;
            }
        }
        VF_CHECK(false);
        return 0;
    }

    // Dispatch a composition event through the base virtual function. This
    // uses the same input phases without depending on an installed IME.
    struct CompositionDriver : Control {
        static void deliver(Control& control,
                            const TextCompositionEvent& event) noexcept {
            const auto callback = &CompositionDriver::on_text_composition;
            (control.*callback)(event);
        }
    };

    struct ExpectedEdit {
        const std::string& text;
        ObservationRevision revision;
        std::size_t caret;
        DWORD thread;
        const char* reentrant_text;
        bool echo;
    };

    class Probe final : public TextEdit {
    public:
        explicit Probe(MainWindows& window) noexcept : window_(window) {}

        void expect(const ExpectedEdit& event) noexcept {
            VF_CHECK(expected_.exchange(&event) == nullptr);
        }

        bool complete() const noexcept { return expected_.load() == nullptr; }

        void stage(const TextCompositionEvent& event) noexcept {
            VF_CHECK(composition_.exchange(&event) == nullptr);
        }

    protected:
        void on_text_edited(const std::string& value) noexcept override {
            const auto* expected = expected_.exchange(nullptr);
            VF_CHECK(expected && value == expected->text &&
                     GetCurrentThreadId() == expected->thread);

            std::string current;
            std::size_t start = 0, end = 0;
            VF_CHECK(text(current) == OK && current == value);
            VF_CHECK(selection(start, end) == OK && start == expected->caret &&
                     end == expected->caret);
            VF_CHECK(check_observed(window_, value) == expected->revision);
            if (expected->echo) {
                VF_CHECK(set_text_if_changed(value) == OK);
                VF_CHECK(selection(start, end) == OK &&
                         start == expected->caret && end == expected->caret);
                VF_CHECK(check_observed(window_, value) == expected->revision);
            }
            if (expected->reentrant_text) {
                VF_CHECK(set_text(expected->reentrant_text) == OK);
                VF_CHECK(text(current) == OK &&
                         current == expected->reentrant_text);
                // Reentrant replacement updates the control without
                // changing the borrowed value for the original event.
                VF_CHECK(value == expected->text);
                VF_CHECK(check_observed(window_, current) ==
                         expected->revision + 1);
            }
        }

        bool on_context_menu(const ContextMenuEvent&) noexcept override {
            const auto* event = composition_.exchange(nullptr);
            VF_CHECK(event);
            CompositionDriver::deliver(*this, *event);
            return true;
        }

    private:
        MainWindows& window_;
        std::atomic<const ExpectedEdit*> expected_{nullptr};
        std::atomic<const TextCompositionEvent*> composition_{nullptr};
    };

    void send(HWND target, UINT message, WPARAM w, LPARAM l) noexcept {
        DWORD_PTR sent = 0;
        VF_CHECK(SendMessageTimeoutW(
            target, message, w, l, SMTO_ABORTIFHUNG | SMTO_BLOCK, 2500, &sent));
    }

    void key(HWND target, WPARAM value) noexcept {
        send(target, WM_KEYDOWN, value, 1);
        send(target, WM_KEYUP, value, static_cast<LPARAM>(0xc0000001u));
    }

    void control_key(HWND target, WPARAM value) noexcept {
        send(target, WM_KEYDOWN, VK_CONTROL, 1);
        key(target, value);
        send(target, WM_KEYUP, VK_CONTROL, static_cast<LPARAM>(0xc0000001u));
    }

    void compose(Probe& field, HWND target, TextCompositionPhase phase,
                 const std::string& value) noexcept {
        const TextCompositionEvent event = {phase, value};
        field.stage(event);
        send(target, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(target), -1);
    }

    struct PairedComposition final : control_detail::ExtensionRequest {
        PairedComposition(control_detail::Backend& backend,
                          const std::string& committed,
                          const std::string& preview,
                          bool keep_preview = false) noexcept
            : backend(backend),
              committed(committed),
              preview(preview),
              keep_preview(keep_preview) {}

        control_detail::Backend& backend;
        const std::string& committed;
        const std::string& preview;
        bool keep_preview;

        ErrorCode apply() noexcept override {
            const auto serial = backend.composition_generation;
            backend.deliver_composition(&committed, &preview);
            // The old setter invalidates a preview queued with this commit.
            // A same-value echo leaves the preview eligible for delivery.
            VF_CHECK(backend.composition_generation ==
                     serial + (keep_preview ? 1 : 2));
            VF_CHECK(ValidateRect(backend.window, nullptr));
            const std::string empty;
            CompositionDriver::deliver(backend.control,
                                       {TextCompositionPhase::CANCEL, empty});
            // Cancelling an active preview requests a fresh paint.
            VF_CHECK((GetUpdateRect(backend.window, nullptr, FALSE) != FALSE) ==
                     keep_preview);
            return OK;
        }
    };

    struct PreviewWrites final : control_detail::ExtensionRequest {
        PreviewWrites(control_detail::Backend& backend, Probe& field,
                      const std::string& value) noexcept
            : backend(backend), field(field), value(value) {}

        ErrorCode apply() noexcept override {
            // Keep the test's damage checks in one UI operation.
            control_detail::Host::LayoutScope scope(*backend.owner);
            const std::string preview = "temporary text";
            const std::string empty;
            CompositionDriver::deliver(field,
                                       {TextCompositionPhase::UPDATE, preview});
            VF_CHECK(ValidateRect(backend.window, nullptr));
            const auto serial = backend.composition_generation;
            VF_CHECK(field.set_text_if_changed(value) == OK &&
                     backend.composition_generation == serial &&
                     !GetUpdateRect(backend.window, nullptr, FALSE));
            std::size_t start = 0, end = 0;
            VF_CHECK(field.selection(start, end) == OK && start == 1 &&
                     end == 3);
            CompositionDriver::deliver(field,
                                       {TextCompositionPhase::CANCEL, empty});
            VF_CHECK(GetUpdateRect(backend.window, nullptr, FALSE));

            CompositionDriver::deliver(field,
                                       {TextCompositionPhase::UPDATE, preview});
            VF_CHECK(field.set_text(value) == OK &&
                     backend.composition_generation == serial + 1);
            VF_CHECK(field.selection(start, end) == OK &&
                     start == value.size() && end == value.size());
            VF_CHECK(ValidateRect(backend.window, nullptr));
            CompositionDriver::deliver(field,
                                       {TextCompositionPhase::CANCEL, empty});
            VF_CHECK(!GetUpdateRect(backend.window, nullptr, FALSE));
            return OK;
        }

        control_detail::Backend& backend;
        Probe& field;
        const std::string& value;
    };

    struct Check {
        MainWindows& window;
        Probe& field;
        DWORD thread;
        ObservationRevision cursor;
        std::string committed;

        void state(const std::string& value, ObservationRevision changes) {
            cursor += changes;
            committed = value;
            std::string current;
            VF_CHECK(field.text(current) == OK && current == value);
            VF_CHECK(check_observed(window, current) == cursor);
        }

        template <typename Input>
        void edit(const std::string& value, std::size_t caret, Input input,
                  const char* reentrant_text = nullptr, bool echo = false) {
            const ExpectedEdit expected = {value,  cursor + 1,     caret,
                                           thread, reentrant_text, echo};
            field.expect(expected);
            input();
            VF_CHECK(field.complete());
            if (reentrant_text) {
                state(reentrant_text, 2);
            } else {
                state(value, 1);
            }
        }

        void unchanged() { state(committed, 0); }
    };
}  // namespace

int main() {
    MainWindows window;
    Probe field(window);
    const auto title = std::wstring(L"ViewFerry TextEdit edits ") +
                       std::to_wstring(GetCurrentProcessId());

    VF_CHECK(field.set_text("abc") == OK);
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.set_title(std::string(title.begin(), title.end())) == OK);
    VF_CHECK(field.set_position({20, 20}) == OK);
    VF_CHECK(field.set_size({240, 40}) == OK);
    VF_CHECK(window.attach(field) == OK && window.show() == OK);
    VF_CHECK(field.focus() == OK);
    const auto top = FindWindowW(L"ViewFerry.MainWindows", title.c_str());
    VF_CHECK(top);
    const auto child = GetWindow(top, GW_CHILD);
    DWORD process = 0;
    const auto thread = GetWindowThreadProcessId(child, &process);
    VF_CHECK(child && thread && process == GetCurrentProcessId());

    Check check = {window, field, thread, check_observed(window, "abc"), "abc"};
    VF_CHECK(field.set_text("abc") == OK);
    check.unchanged();
    VF_CHECK(field.set_text("abcd") == OK);
    check.state("abcd", 1);
    VF_CHECK(field.undo() == OK);
    check.state("abc", 1);
    VF_CHECK(field.redo() == OK);
    check.state("abcd", 1);
    VF_CHECK(field.set_text("abc") == OK);
    check.state("abc", 1);

    VF_CHECK(field.set_selection(1, 2) == OK);
    send(child, WM_CHAR, L'b', 1);
    check.unchanged();
    std::size_t start = 0, end = 0;
    VF_CHECK(field.selection(start, end) == OK && start == 2 && end == 2);
    // Replacing the selected character with itself did not create an undo step.
    VF_CHECK(field.undo() == OK);
    check.state("abcd", 1);
    VF_CHECK(field.redo() == OK);
    check.state("abc", 1);
    VF_CHECK(field.set_selection(2, 2) == OK);
    key(child, VK_LEFT);
    key(child, VK_RIGHT);
    check.unchanged();

    send(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(6, 20));
    send(child, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(120, 20));
    send(child, WM_LBUTTONUP, 0, MAKELPARAM(120, 20));
    VF_CHECK(field.selection(start, end) == OK && start == 0 && end == 3);
    check.unchanged();
    VF_CHECK(field.set_selection(2, 2) == OK);

    check.edit(
        "abXc", 3, [&] { send(child, WM_CHAR, L'X', 1); }, nullptr, true);
    check.edit(
        "abXYc", 4, [&] { send(child, WM_CHAR, L'Y', 1); }, nullptr, true);
    check.edit("abXc", 3, [&] { key(child, VK_BACK); });
    check.edit("abc", 2, [&] { key(child, VK_BACK); });
    check.edit("ab", 2, [&] { key(child, VK_DELETE); });
    key(child, VK_DELETE);
    check.unchanged();
    check.edit("abc", 2, [&] { control_key(child, 'Z'); });
    check.edit("ab", 2, [&] { control_key(child, 'Y'); });

    send(child, WM_CHAR, 0xd83d, 1);
    check.unchanged();
    const std::string face = "\xf0\x9f\x98\x83";
    check.edit("ab" + face, 3, [&] { send(child, WM_CHAR, 0xde03, 1); });

    VF_CHECK(field.set_selection(1, 2) == OK);
    send(child, WM_IME_COMPOSITION, 0, 0);
    check.unchanged();
    compose(field, child, TextCompositionPhase::UPDATE, "preedit");
    check.unchanged();
    send(child, WM_IME_ENDCOMPOSITION, 0, 0);
    check.unchanged();
    compose(field, child, TextCompositionPhase::UPDATE, "another preview");
    compose(field, child, TextCompositionPhase::CANCEL, "");
    check.unchanged();
    compose(field, child, TextCompositionPhase::COMMIT, "b");
    check.unchanged();
    VF_CHECK(field.selection(start, end) == OK && start == 2 && end == 2);

    VF_CHECK(field.set_selection(1, 2) == OK);
    const std::string ime = "\xe7\x95\x8c";
    check.edit("a" + ime + face, 2, [&] {
        compose(field, child, TextCompositionPhase::COMMIT, ime);
    });
    VF_CHECK(field.set_selection(0, 1) == OK);
    check.edit(ime + face, 0, [&] { key(child, VK_DELETE); });
    key(child, VK_BACK);
    check.unchanged();

    check.edit(
        "!" + ime + face, 1, [&] { send(child, WM_CHAR, L'!', 1); },
        "replacement from edit handler");
    check.unchanged();

    VF_CHECK(field.set_text("start") == OK);
    check.state("start", 1);
    const std::string preview = "obsolete preview";
    auto* backend = control_detail::Backend::get(field);
    VF_CHECK(backend);
    PairedComposition composition(*backend, ime, preview);
    check.edit(
        "start" + ime, 6,
        [&] {
            VF_CHECK(control_detail::Backend::run(backend, composition) == OK);
        },
        "replacement from IME handler");
    check.unchanged();

    VF_CHECK(field.set_text("start") == OK);
    check.state("start", 1);
    VF_CHECK(field.set_selection(1, 1) == OK);
    PairedComposition with_echo(*backend, ime, preview, true);
    check.edit(
        "s" + ime + "tart", 2,
        [&] {
            VF_CHECK(control_detail::Backend::run(backend, with_echo) == OK);
        },
        nullptr, true);

    const std::string worker_value = "model text";
    VF_CHECK(field.set_text_if_changed(worker_value) == OK);
    check.state(worker_value, 1);
    VF_CHECK(field.set_selection(1, 3) == OK);
    PreviewWrites preview_writes(*backend, field, worker_value);
    VF_CHECK(control_detail::Backend::run(backend, preview_writes) == OK);
    check.unchanged();

    VF_CHECK(field.set_selection(2, 4) == OK);
    std::thread matching_worker([&] {
        VF_CHECK(field.set_text_if_changed(worker_value) == OK &&
                 field.set_text_if_changed("\x80") ==
                     ErrorCode::INVALID_ARGUMENT);
        std::size_t first = 0, last = 0;
        VF_CHECK(field.selection(first, last) == OK && first == 2 && last == 4);
    });
    matching_worker.join();
    check.unchanged();

    std::thread changing_worker(
        [&] { VF_CHECK(field.set_text_if_changed("updated") == OK); });
    changing_worker.join();
    check.state("updated", 1);
    VF_CHECK(field.selection(start, end) == OK && start == 7 && end == 7);

    VF_CHECK(window.close() == OK && window.wait_closed() == OK);
    VF_CHECK(window.destruct() == OK);
    return 0;
}

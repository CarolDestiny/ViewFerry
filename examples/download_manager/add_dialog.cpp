// SPDX-License-Identifier: Apache-2.0

#include "add_dialog.hpp"

#include <atomic>
#include <new>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/check_box.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/text_edit.hpp>

#include "../responsive.hpp"
#include "queue.hpp"

namespace downloads {
    namespace {
        using namespace view_ferry;

        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr auto CLOSE_RETRY = ErrorCode::INVALID_STATE;
        constexpr int FIELD_PADDING = 20;
        constexpr int COLUMN_BREAKPOINT = 380;

        bool is_blank(const std::string& text) noexcept {
            return text.find_first_not_of(" \t\r\n") == std::string::npos;
        }

        bool mount_field(Panel& field_group, Label& caption,
                         Control& control) noexcept {
            return field_group.set_flow_layout(demo::column(0, 4)) == OK &&
                   field_group.add_child(caption) == OK &&
                   field_group.add_child(control, demo::field(36)) == OK;
        }
    }  // namespace

    struct AddDialog::Impl {
        template <typename T>
        class Field final : public T {
        public:
            explicit Field(AddDialog::Impl& form) noexcept : form_(form) {}

        private:
            void on_submit() noexcept override { (void)form_.submit(); }
            void on_cancel() noexcept override { form_.request_close(); }
            AddDialog::Impl& form_;
        };

        class Option final : public CheckBox {
        public:
            explicit Option(AddDialog::Impl& form) noexcept : form_(form) {}

        private:
            void on_cancel() noexcept override { form_.request_close(); }
            AddDialog::Impl& form_;
        };

        class ActionButton final : public Button {
        public:
            ActionButton(AddDialog::Impl& form, bool accept) noexcept
                : form_(form), accept_(accept) {}

        private:
            void on_click(const ButtonClickEvent&) noexcept override {
                if (accept_) {
                    (void)form_.submit();
                } else {
                    form_.request_close();
                }
            }

            void on_cancel() noexcept override { form_.request_close(); }

            void on_destroy() noexcept override {
                // The title-bar close also destroys the button.
                form_.request_close();
            }

            AddDialog::Impl& form_;
            bool accept_;
        };

        Impl(Queue& queue, Wakeup& signal) noexcept
            : queue(queue), signal(signal) {}

        void request_close() noexcept {
            if (!close_requested.exchange(true)) {
                signal.wake();
            }
        }

        bool populate(const Options& defaults) {
            const std::vector<std::string> mirrors{"Primary", "Mirror A",
                                                   "Mirror B"};
            const std::vector<std::string> priorities{"1 - Lowest", "2 - Low",
                                                      "3 - Normal", "4 - High",
                                                      "5 - Highest"};
            if (defaults.priority < 1 || defaults.priority > 5) {
                return false;
            }

            return heading.set_style(LabelStyle::TITLE) == OK &&
                   heading.set_text("Download details") == OK &&
                   note.set_style(LabelStyle::MUTED) == OK &&
                   note.set_text("Simulated transfer. No files are created.") ==
                       OK &&
                   destination_caption.set_text("Destination") == OK &&
                   destination.set_text(defaults.destination) == OK &&
                   destination.select_all() == OK &&
                   mirror_caption.set_text("Mirror") == OK &&
                   mirror.set_items(mirrors) == OK &&
                   mirror.set_editable(true) == OK &&
                   (defaults.mirror.empty()
                        ? mirror.set_current_index(0)
                        : mirror.set_text(defaults.mirror)) == OK &&
                   priority_caption.set_text("Priority") == OK &&
                   priority.set_items(priorities) == OK &&
                   priority.set_current_index(
                       static_cast<std::size_t>(defaults.priority - 1)) == OK &&
                   failure.set_text(
                       "Simulate a failure on the first attempt") == OK &&
                   failure.set_checked(defaults.fail_once) == OK &&
                   retry.set_text("Retry automatically once") == OK &&
                   retry.set_checked(defaults.auto_retry) == OK &&
                   feedback.set_style(LabelStyle::MUTED) == OK &&
                   feedback.set_text(
                       "Enter in a text field to add. Esc to cancel.") == OK &&
                   cancel.set_text("Cancel") == OK &&
                   add.set_text("Add to queue") == OK;
        }

        bool layout() noexcept {
            return page.set_flow_layout(demo::column(FIELD_PADDING, 10)) ==
                       OK &&
                   heading_group.set_flow_layout(demo::column(0, 4)) == OK &&
                   heading_group.add_child(heading) == OK &&
                   heading_group.add_child(note) == OK &&
                   mount_field(destination_group, destination_caption,
                               destination) &&
                   mount_field(mirror_group, mirror_caption, mirror) &&
                   mount_field(priority_group, priority_caption, priority) &&
                   route.set_flow_layout(demo::grid(COLUMN_BREAKPOINT)) == OK &&
                   route.add_child(mirror_group) == OK &&
                   route.add_child(priority_group) == OK &&
                   actions.set_flow_layout(demo::row(220)) == OK &&
                   actions.add_child(cancel, demo::field(36)) == OK &&
                   actions.add_child(add, demo::field(36)) == OK &&
                   page.add_child(heading_group) == OK &&
                   page.add_child(destination_group) == OK &&
                   page.add_child(route) == OK &&
                   page.add_child(failure, demo::field()) == OK &&
                   page.add_child(retry, demo::field()) == OK &&
                   page.add_child(feedback, demo::field(22)) == OK &&
                   page.add_child(actions) == OK &&
                   demo::mount(window, viewport, page);
        }

        void show_feedback(const char* message) noexcept {
            try {
                (void)feedback.set_text(message);
            } catch (...) {
                // A failed allocation must not escape the UI callback.
            }
        }

        bool submit() noexcept {
            // Same-window control requests can pump messages in callbacks.
            if (close_requested.load() || submitting.exchange(true)) {
                return false;
            }
            const bool accepted = validate_and_add();
            if (accepted) {
                request_close();
            }
            submitting.store(false);
            return accepted;
        }

        bool validate_and_add() noexcept {
            Options options;
            std::size_t index = ComboBox::NO_SELECTION;
            if (destination.text(options.destination) != OK ||
                mirror.text(options.mirror) != OK ||
                priority.current_index(index) != OK || index >= 5 ||
                failure.is_checked(options.fail_once) != OK ||
                retry.is_checked(options.auto_retry) != OK) {
                show_feedback("Could not read the form.");
                return false;
            }
            options.priority = static_cast<int>(index) + 1;

            const bool missing_path = is_blank(options.destination);
            const bool missing_mirror = is_blank(options.mirror);
            (void)destination.set_error(missing_path);
            (void)mirror.set_error(missing_mirror);
            if (missing_path || missing_mirror) {
                show_feedback(missing_path ? "Enter a destination."
                                           : "Enter or select a mirror.");
                (void)(missing_path ? destination.focus() : mirror.focus());
                return false;
            }
            if (close_requested.load()) {
                return false;
            }
            unsigned added = 0;
            if (queue.add(options, added) != OK) {
                show_feedback("Could not add the download.");
                return false;
            }
            id.store(added);
            return true;
        }

        bool check_columns(unsigned width, bool stacked) noexcept {
            ControlPosition left{}, right{};
            ControlSize left_size{}, right_size{}, route_size{};
            return window.set_size(width, 330) == OK &&
                   window.relayout() == OK &&
                   mirror_group.position(left) == OK &&
                   priority_group.position(right) == OK &&
                   mirror_group.size(left_size) == OK &&
                   priority_group.size(right_size) == OK &&
                   route.size(route_size) == OK && left_size.width > 0 &&
                   right_size.width > 0 &&
                   right.x + right_size.width <= route_size.width &&
                   (stacked ? right.y >= left.y + left_size.height
                            : right.x >= left.x + left_size.width);
        }

        Queue& queue;
        Wakeup& signal;
        std::atomic<bool> close_requested{false};
        std::atomic<bool> submitting{false};
        std::atomic<unsigned> id{0};
        Label heading, note, destination_caption, mirror_caption,
            priority_caption, feedback;
        Field<TextEdit> destination{*this};
        Field<ComboBox> mirror{*this}, priority{*this};
        Option failure{*this}, retry{*this};
        ActionButton cancel{*this, false};
        ActionButton add{*this, true};
        Panel heading_group, destination_group, mirror_group, priority_group,
            route, actions, page;
        ScrollView viewport;
        MainWindows window;
        bool opened = false;
        bool hidden = false;
    };

    AddDialog::AddDialog(Queue& queue, Wakeup& signal) noexcept
        : impl_(new (std::nothrow) Impl(queue, signal)) {}

    AddDialog::~AddDialog() noexcept {
        if (impl_) {
            impl_->close_requested.store(true);
            // A close can race a control callback that pumps the UI queue.
            // Retrying lets the callback finish before its controls expire.
            while (impl_->window.destruct() == CLOSE_RETRY) {
                std::this_thread::yield();
            }
            if (state() == DialogState::OPEN) {
                DialogResult result;
                result.accepted = added_id() != 0;
                (void)close(result);
            }
        }
    }

    bool AddDialog::show_form(MainWindows& owner, const Theme& theme,
                              const Options& defaults, bool hidden) noexcept {
        if (!impl_ || impl_->opened) {
            return false;
        }
        impl_->opened = true;
        impl_->hidden = hidden;
        try {
            return construct(owner, DialogMode::MODELESS) == OK &&
                   impl_->window.construct() == OK &&
                   impl_->window.set_title("New download - ViewFerry") == OK &&
                   impl_->window.set_size(550, 425) == OK &&
                   impl_->window.set_theme(theme) == OK &&
                   impl_->populate(defaults) && impl_->layout() &&
                   open() == OK &&
                   (hidden ||
                    (impl_->window.show() == OK &&
                     (impl_->destination.focus_if_unset() == OK || closing())));
        } catch (...) {
            return false;
        }
    }

    bool AddDialog::closing() const noexcept {
        return impl_ && impl_->close_requested.load();
    }

    bool AddDialog::finished() noexcept {
        if (!impl_) {
            return false;
        }
        if (!impl_->close_requested.load() || impl_->window.destruct() != OK) {
            return false;
        }
        if (state() == DialogState::CLOSED) {
            return true;
        }
        DialogResult result;
        result.accepted = added_id() != 0;
        return close(result) == OK;
    }

    void AddDialog::on_close(const DialogResult&) noexcept {
        if (impl_) {
            impl_->request_close();
        }
    }

    unsigned AddDialog::added_id() const noexcept {
        return impl_ ? impl_->id.load() : 0;
    }

    bool AddDialog::focus_mirror_for_smoke() noexcept {
        return impl_ && impl_->mirror.focus() == OK;
    }

#ifndef _WIN32
    bool AddDialog::title_for_smoke(const std::string& title) noexcept {
        return impl_ && impl_->window.set_title(title) == OK;
    }

    bool AddDialog::field_focused_for_smoke(std::size_t index) const noexcept {
        if (!impl_) {
            return false;
        }
        const Control* fields[] = {&impl_->destination, &impl_->mirror,
                                   &impl_->priority,    &impl_->failure,
                                   &impl_->retry,       &impl_->cancel,
                                   &impl_->add};
        bool focused = false;
        return index < sizeof(fields) / sizeof(fields[0]) &&
               fields[index]->is_focused(focused) == OK && focused;
    }

    bool AddDialog::mirror_popup_probe_for_smoke(
        ControlPosition& result) const noexcept {
        if (!impl_) {
            return false;
        }
        ControlSize size{};
        if (impl_->mirror.size(size) != OK || size.width < 50) {
            return false;
        }
        // Probe near the trailing edge of the first selected popup row,
        // away from the option text, border and check mark.
        ControlPosition position{size.width - 16, size.height + 12};
        Control* control = &impl_->mirror;
        while (control) {
            ControlPosition current{};
            if (control->position(current) != OK) {
                return false;
            }
            position.x += current.x;
            position.y += current.y;
            if (control->parent(control) != OK) {
                return false;
            }
        }
        result = position;
        return true;
    }

    bool AddDialog::mirror_text_for_smoke(std::string& result) const noexcept {
        return impl_ && impl_->mirror.text(result) == OK;
    }
#endif

    bool AddDialog::smoke() noexcept {
        if (!impl_ || !impl_->hidden || state() != DialogState::OPEN ||
            !impl_->check_columns(320, true) ||
            !impl_->check_columns(580, false)) {
            return false;
        }
        try {
            std::string path;
            bool invalid = false;
            return impl_->destination.text(path) == OK &&
                   impl_->destination.set_text("   ") == OK &&
                   !impl_->submit() && added_id() == 0 &&
                   impl_->destination.has_error(invalid) == OK && invalid &&
                   impl_->destination.set_text(path) == OK &&
                   impl_->mirror.set_text(" ") == OK && !impl_->submit() &&
                   impl_->mirror.has_error(invalid) == OK && invalid &&
                   impl_->mirror.set_text("Local mirror") == OK &&
                   impl_->submit() && impl_->mirror.has_error(invalid) == OK &&
                   !invalid && impl_->destination.has_error(invalid) == OK &&
                   !invalid;
        } catch (...) {
            return false;
        }
    }
}  // namespace downloads

// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_GALLERY_LIST_HPP_
#define VIEW_FERRY_EXAMPLES_GALLERY_LIST_HPP_

#include <functional>
#include <string>
#include <utility>
#include <view_ferry/button.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/menu_binding.hpp>
#include <view_ferry/text_edit.hpp>

namespace demo {
    using namespace view_ferry;

    inline bool add_model_items(MutableItemModel& model) {
        const char* entries[] = {"Design", "Build", "Test", "Release"};
        for (std::size_t index = 0; index < 4; ++index) {
            ModelItem item;
            item.key = entries[index];
            item.text = entries[index];
            ModelChange change;
            if (model.insert(index, item, change) != ErrorCode::SUCCESS) {
                return false;
            }
        }
        return true;
    }

    class ActionButton final : public Button {
    public:
        explicit ActionButton(std::function<void()> action) noexcept
            : action_(std::move(action)) {}

    private:
        void on_click(const ButtonClickEvent&) noexcept override { action_(); }
        std::function<void()> action_;
    };

    class GalleryList final : public ListView {
    public:
        explicit GalleryList(MutableItemModel& commands) noexcept
            : commands_(commands) {}

        bool prepare_commands(Menu& menu) {
            menu_ = &menu;
            const char* keys[] = {"add", "rename", "remove"};
            const char* labels[] = {"Add", "Rename", "Remove"};
            for (std::size_t i = 0; i < 3; ++i) {
                ModelItem item;
                item.key = keys[i];
                item.text = labels[i];
                item.enabled = i == 0;
                ModelChange change;
                if (commands_.insert(i, item, change) != ErrorCode::SUCCESS) {
                    return false;
                }
            }
            return true;
        }

    private:
        void on_selection_changed(std::size_t selected) noexcept override {
            // Only the window thread changes these commands after setup.
            for (std::size_t i = 1; i < 3; ++i) {
                ModelItem item;
                ModelChange change;
                if (commands_.item(i, item) != ErrorCode::SUCCESS) {
                    break;
                }
                const bool enabled = selected != NO_SELECTION;
                if (item.enabled == enabled) {
                    continue;
                }
                item.enabled = enabled;
                if (commands_.update(i, item, change) != ErrorCode::SUCCESS) {
                    break;
                }
            }
        }

        void on_edit_requested() noexcept override {
            if (menu_) {
                (void)menu_->activate("rename");
            }
        }

        MutableItemModel& commands_;
        Menu* menu_ = nullptr;
    };

    // Editing state belongs to the window thread. A worker may change the
    // rows at any point, including between a selection read and a write.
    class GalleryMenu final : public Menu {
        static constexpr auto OK = ErrorCode::SUCCESS;

        class NameField final : public TextEdit {
        public:
            explicit NameField(GalleryMenu& owner) noexcept : owner_(owner) {}

        private:
            void on_submit() noexcept override { owner_.save(false); }
            void on_cancel() noexcept override { owner_.cancel(); }
            GalleryMenu& owner_;
        };

    public:
        GalleryMenu(Label& status, MutableItemModel& model, ListView& list)
            : field(*this),
              save_button([this] { save(true); }),
              cancel_button([this] { cancel(); }),
              status_(status),
              model_(model),
              list_(list) {}

        bool prepare() {
            return save_button.set_text("Save") == OK &&
                   cancel_button.set_text("Cancel") == OK &&
                   field.disable() == OK && save_button.disable() == OK &&
                   cancel_button.disable() == OK;
        }

        NameField field;
        ActionButton save_button;
        ActionButton cancel_button;

    private:
        enum class Mode { BROWSE, EDIT, COPY_ONLY };

        void message(const char* value) noexcept {
            try {
                (void)status_.set_text(value);
            } catch (...) {
                (void)status_.set_error(true);
            }
        }

        void on_action(const MenuAction& action) noexcept override {
            if (mode_ != Mode::BROWSE) return;
            try {
                if (action.id == "add") {
                    add(nullptr);
                    return;
                }
                ListSelection row;
                if (list_.selection(row) != OK || row.item.key.empty()) {
                    message("Select a list item first.");
                    return;
                }
                if (action.id == "remove") {
                    ModelChange change;
                    const auto result = model_.remove_if_revision(
                        row.index, row.revision, change);
                    if (result == OK) {
                        (void)list_.refresh();
                        message("Item removed.");
                    } else if (result == ErrorCode::INVALID_STATE) {
                        message("List changed. Check the selection.");
                    } else {
                        message("Could not remove item.");
                    }
                } else if (action.id == "rename") {
                    begin(std::move(row));
                }
            } catch (...) {
                message("List update failed.");
            }
        }

        void add(const std::string* draft) {
            ModelItem item;
            item.key = std::to_string(model_.revision() + 1);
            item.text = draft ? *draft : "Item " + item.key;
            ModelChange change;
            if (model_.insert(0, item, change) != OK) {
                message("Could not add item.");
                return;
            }
            // A worker may already have inserted another row at index zero.
            const auto selected = list_.set_current_key(item.key);
            if (draft) finish();
            message(selected != OK ? "Added. Select the new item."
                    : draft        ? "Copy saved."
                                   : "Item added.");
        }

        void begin(ListSelection row) {
            original_ = std::move(row);
            std::size_t start = 0, end = 0;
            if (field.reset_text(original_.item.text) != OK ||
                field.selection(start, end) != OK ||
                field.set_selection(0, end) != OK || field.enable() != OK ||
                save_button.enable() != OK || cancel_button.enable() != OK ||
                disable() != OK || list_.disable() != OK) {
                finish();
                message("Could not start editing.");
                return;
            }
            mode_ = Mode::EDIT;
            message("Enter to save. Esc to cancel.");
            (void)field.focus();
        }

        void finish() noexcept {
            mode_ = Mode::BROWSE;
            (void)enable();
            (void)list_.enable();
            (void)field.disable();
            (void)field.set_error(false);
            (void)field.reset_text({});
            (void)save_button.disable();
            (void)cancel_button.disable();
            (void)save_button.set_text("Save");
            (void)list_.focus();
        }

        void cancel() noexcept {
            if (mode_ == Mode::BROWSE) return;
            finish();
            message("Edit cancelled.");
        }

        void conflict() {
            ListSelection current;
            (void)field.set_error(true);
            if (list_.selection(current) == OK &&
                current.item.key == original_.item.key &&
                current.item.text == original_.item.text) {
                // Only an explicit second save can commit at the new version.
                original_ = std::move(current);
                message("List changed. Save again to confirm.");
            } else {
                // The original row was edited or removed. Never overwrite it.
                mode_ = Mode::COPY_ONLY;
                (void)save_button.set_text("Save copy");
                message("Item changed. Save a copy or cancel.");
            }
            (void)field.focus();
        }

        void save(bool button) noexcept {
            if (mode_ == Mode::BROWSE) return;
            try {
                ModelItem replacement = original_.item;
                if (field.text(replacement.text) != OK) {
                    message("Could not read the item name.");
                    return;
                }
                if (replacement.text.find_first_not_of(" \t\r\n") ==
                    std::string::npos) {
                    (void)field.set_error(true);
                    message("Enter an item name.");
                    (void)field.focus();
                    return;
                }
                if (mode_ == Mode::COPY_ONLY) {
                    if (button) {
                        add(&replacement.text);
                    } else {
                        message("Choose Save copy or cancel.");
                    }
                    return;
                }
                ModelChange change;
                const auto result = model_.update_if_revision(
                    original_.index, replacement, original_.revision, change);
                if (result == ErrorCode::INVALID_STATE) {
                    conflict();
                } else if (result != OK) {
                    message("Could not save the item.");
                } else {
                    finish();
                    message(change.count ? "Name saved." : "No changes.");
                }
            } catch (...) {
                message("List update failed.");
            }
        }

        Label& status_;
        MutableItemModel& model_;
        ListView& list_;
        Mode mode_ = Mode::BROWSE;
        ListSelection original_;
    };
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_GALLERY_LIST_HPP_

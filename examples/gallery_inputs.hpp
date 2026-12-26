// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_GALLERY_INPUTS_HPP_
#define VIEW_FERRY_EXAMPLES_GALLERY_INPUTS_HPP_

#include <atomic>
#include <cstddef>
#include <string>
#include <view_ferry/check_box.hpp>
#include <view_ferry/combo_box_binding.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/radio_button.hpp>
#include <view_ferry/scroll_view.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/tab_view.hpp>
#include <view_ferry/text_edit_binding.hpp>
#include <view_ferry/toggle_switch.hpp>
#include <view_ferry/value_model.hpp>

namespace demo {
    using namespace view_ferry;

    // All edits to the preview run on the same window thread.
    class TransferSummary {
    public:
        explicit TransferSummary(Label& summary) noexcept : summary_(summary) {}

        ErrorCode file(const std::string& value) noexcept {
            return update(file_, value, "Untitled");
        }

        ErrorCode mirror(const std::string& value) noexcept {
            return update(mirror_, value, "Choose a source");
        }

    private:
        ErrorCode update(std::string& field, const std::string& value,
                         const char* fallback) noexcept {
            try {
                // Bound the preview without splitting a UTF-8 code point.
                std::size_t length = 0;
                unsigned count = 0;
                while (length < value.size() && count < 24) {
                    ++count;
                    do {
                        ++length;
                    } while (length < value.size() &&
                             (static_cast<unsigned char>(value[length]) &
                              0xc0) == 0x80);
                }
                field = value.empty() ? fallback : value.substr(0, length);
                if (length < value.size()) {
                    field += "...";
                }
                return summary_.set_text(file_ + "   /   " + mirror_);
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        Label& summary_;
        std::string file_;
        std::string mirror_;
    };

    inline ModelValue file_name(const std::string& name) {
        ModelValue value;
        value.kind = ModelValueKind::TEXT;
        value.text_value = name;
        return value;
    }

    class FileName final : public TextEdit {
    public:
        FileName(TransferSummary& summary, ValueModel& model) noexcept
            : summary_(summary), model_(model) {}

    private:
        void on_text_edited(const std::string& value) noexcept override {
            try {
                ModelChange change;
                const auto result = model_.write(file_name(value), change);
                if (result != ErrorCode::SUCCESS) {
                    (void)set_error(true);
                    return;
                }
                (void)set_error(summary_.file(value) != ErrorCode::SUCCESS);
            } catch (...) {
                (void)set_error(true);
            }
        }
        TransferSummary& summary_;
        ValueModel& model_;
    };

    inline bool load_mirrors(MutableItemModel& model) {
        const char* keys[] = {"primary", "maintenance", "backup", "secondary"};
        const char* labels[] = {"Primary", "Mirror A (offline)", "Mirror B",
                                "Mirror C"};
        for (std::size_t i = 0; i < 4; ++i) {
            ModelItem item;
            item.key = keys[i];
            item.text = labels[i];
            item.enabled = i != 1;
            ModelChange change;
            if (model.insert(i, item, change) != ErrorCode::SUCCESS) {
                return false;
            }
        }
        return true;
    }

    class Mirror final : public ComboBox {
    public:
        explicit Mirror(TransferSummary& summary) noexcept
            : summary_(summary) {}

    private:
        void on_selection_edited(std::size_t) noexcept override {
            std::string name;
            if (text(name) == ErrorCode::SUCCESS) {
                (void)summary_.mirror(name);
            }
        }

        void on_text_edited(const std::string& text) noexcept override {
            (void)summary_.mirror(text);
        }
        TransferSummary& summary_;
    };

    class AllowCustomMirror final : public CheckBox {
    public:
        AllowCustomMirror(ComboBox& mirror, Label& hint) noexcept
            : mirror_(mirror), hint_(hint) {}

    private:
        void on_toggled(bool editable) noexcept override {
            if (mirror_.set_editable(editable) == ErrorCode::SUCCESS) {
                try {
                    (void)hint_.set_text(
                        editable
                            ? "Press F4 to choose a mirror, or type your own."
                            : "Press F4 to choose a mirror.");
                } catch (...) {
                    (void)set_error(true);
                }
            }
        }

        ComboBox& mirror_;
        Label& hint_;
    };

    class TransferSpeed final : public Slider {
    public:
        explicit TransferSpeed(Label& caption) noexcept : caption_(caption) {}

        unsigned rate() const noexcept { return rate_.load(); }

        void set_percent(bool percent) noexcept {
            percent_ = percent;
            update();
        }

        void set_limited(bool limited) noexcept {
            if ((limited ? enable() : disable()) == ErrorCode::SUCCESS) {
                update();
            }
        }

        // Programmatic writes are silent, so update the preview explicitly.
        ErrorCode update() noexcept {
            bool limited = true;
            int speed = 0;
            if (is_enabled(limited) != ErrorCode::SUCCESS ||
                value(speed) != ErrorCode::SUCCESS) {
                return ErrorCode::INVALID_STATE;
            }
            return display(limited, speed);
        }

    private:
        void on_value_edited(int speed) noexcept override {
            (void)display(true, speed);
        }

        ErrorCode display(bool limited, int speed) noexcept {
            rate_ = limited ? static_cast<unsigned>(speed) : 100u;
            try {
                if (!limited) {
                    return caption_.set_text("Speed limit off");
                }
                return caption_.set_text("Speed limit   " +
                                         std::to_string(speed) +
                                         (percent_ ? "%" : " / 100"));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        Label& caption_;
        std::atomic<unsigned> rate_{100};
        bool percent_ = true;
    };

    class SpeedFormat final : public RadioButton {
    public:
        SpeedFormat(TransferSpeed& slider, bool percent) noexcept
            : slider_(slider), percent_(percent) {}

    private:
        void on_selected() noexcept override { slider_.set_percent(percent_); }
        TransferSpeed& slider_;
        bool percent_;
    };

    class LimitSpeed final : public ToggleSwitch {
    public:
        explicit LimitSpeed(TransferSpeed& slider) noexcept : slider_(slider) {}

    private:
        void on_toggled(bool limited) noexcept override {
            slider_.set_limited(limited);
        }
        TransferSpeed& slider_;
    };

    class GalleryTabs final : public TabView {
    public:
        explicit GalleryTabs(ScrollView& preview) noexcept
            : preview_(preview) {}

        void select(std::size_t index) noexcept {
            if (set_current_index(index) == ErrorCode::SUCCESS) {
                show_section(index);
            }
        }

    private:
        void on_selection_edited(std::size_t index) noexcept override {
            show_section(index);
        }
        void show_section(std::size_t index) noexcept {
            (void)preview_.set_scroll_offset({0, index ? 86 : 0});
        }

        ScrollView& preview_;
    };
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_GALLERY_INPUTS_HPP_

// SPDX-License-Identifier: Apache-2.0

#include "replica_values.hpp"

#include <new>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/radio_button.hpp>
#include <view_ferry/separator.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/status_bar.hpp>
#include <view_ferry/text_edit.hpp>
#include <view_ferry/toggle_switch.hpp>
#include <view_ferry/toolbar.hpp>

namespace view_ferry {
    namespace observation_view_detail {
        namespace {
            constexpr auto OK = ErrorCode::SUCCESS;

            template <typename T>
            std::unique_ptr<Control> make() noexcept {
                return std::unique_ptr<Control>(new (std::nothrow) T);
            }

            template <typename Value, typename T>
            ErrorCode apply_range(T& control, const Values& next,
                                  const Values* previous) noexcept {
                const bool changed = !previous ||
                                     previous->minimum != next.minimum ||
                                     previous->maximum != next.maximum;
                if (changed) {
                    const auto status =
                        control.set_range(static_cast<Value>(next.minimum),
                                          static_cast<Value>(next.maximum));
                    if (status != OK) {
                        return status;
                    }
                }
                return changed || previous->value != next.value
                           ? control.set_value(static_cast<Value>(next.value))
                           : OK;
            }

            template <typename T>
            ErrorCode apply_check(T& box, const Values& next,
                                  const Values* previous) noexcept {
                if (!previous || next.text != previous->text) {
                    const auto result = box.set_text(next.text);
                    if (result != OK) {
                        return result;
                    }
                }
                return !previous || previous->checked != next.checked
                           ? box.set_checked(next.checked)
                           : OK;
            }

            ErrorCode apply_combo(ComboBox& box, const Values& next,
                                  const Values* previous) noexcept {
                const bool changed = !previous || previous->text != next.text;
                if (!changed && previous->editable == next.editable) {
                    return OK;
                }
                // Only display the host's published text. Never invent or
                // request the underlying items. Input stays disabled.
                if (changed) {
                    auto status = box.set_editable(true);
                    if (status == OK) {
                        status = box.set_text(next.text);
                    }
                    if (status != OK || next.editable) {
                        return status;
                    }
                }
                return box.set_editable(next.editable);
            }

            ErrorCode apply_status(StatusBar& bar, const Values& next,
                                   const Values* previous) noexcept {
                if (!previous || previous->text != next.text) {
                    const auto status = bar.set_text(next.text);
                    if (status != OK) {
                        return status;
                    }
                }
                const bool changed = !previous || previous->value != next.value;
                if (changed) {
                    const auto status =
                        bar.set_progress(static_cast<unsigned int>(next.value));
                    if (status != OK) {
                        return status;
                    }
                }
                // set_progress makes the indicator visible even if this
                // revision changed only a hidden bar's numerical value.
                const bool visible = changed || previous->progress_visible;
                return visible != next.progress_visible
                           ? bar.set_progress_visible(next.progress_visible)
                           : OK;
            }

            ErrorCode apply_slider(Slider& slider, const Values& next,
                                   const Values* previous) noexcept {
                if (!previous || previous->vertical != next.vertical) {
                    const auto status = slider.set_orientation(
                        next.vertical ? SliderOrientation::VERTICAL
                                      : SliderOrientation::HORIZONTAL);
                    if (status != OK) {
                        return status;
                    }
                }
                if (!previous || previous->step != next.step) {
                    const auto status = slider.set_step(next.step);
                    if (status != OK) {
                        return status;
                    }
                }
                return apply_range<int>(slider, next, previous);
            }
        }  // namespace

        std::unique_ptr<Control> make_passive(Kind kind) noexcept {
            switch (kind) {
                case Kind::LABEL:
                case Kind::PLACEHOLDER:
                    return make<Label>();
                case Kind::PROGRESS_BAR:
                    return make<ProgressBar>();
                case Kind::CHECK_BOX:
                    return make<CheckBox>();
                case Kind::TEXT_EDIT:
                    return make<TextEdit>();
                case Kind::COMBO_BOX:
                    return make<ComboBox>();
                case Kind::TOGGLE_SWITCH:
                    return make<ToggleSwitch>();
                case Kind::RADIO_BUTTON:
                    return make<RadioButton>();
                case Kind::SLIDER:
                    return make<Slider>();
                case Kind::SEPARATOR:
                    return make<Separator>();
                case Kind::STATUS_BAR:
                    return make<StatusBar>();
                case Kind::PANEL:
                    return make<Panel>();
                case Kind::TOOLBAR:
                    return make<Toolbar>();
                case Kind::BUTTON:
                case Kind::CUSTOM:
                    return nullptr;
            }
            return nullptr;
        }

        bool requires_disable(Kind kind) noexcept {
            return kind == Kind::CHECK_BOX || kind == Kind::TEXT_EDIT ||
                   kind == Kind::COMBO_BOX || kind == Kind::TOGGLE_SWITCH ||
                   kind == Kind::RADIO_BUTTON || kind == Kind::SLIDER;
        }

        ErrorCode apply_values(Control& control, Kind kind, const Values& next,
                               const Values* previous) noexcept {
            const bool text_changed = !previous || previous->text != next.text;
            switch (kind) {
                case Kind::BUTTON:
                    return text_changed
                               ? static_cast<Button&>(control).set_text(
                                     next.text)
                               : OK;
                case Kind::LABEL:
                case Kind::PLACEHOLDER: {
                    auto& label = static_cast<Label&>(control);
                    if (text_changed) {
                        const auto status = label.set_text(next.text);
                        if (status != OK) {
                            return status;
                        }
                    }
                    return !previous ||
                                   previous->label_style != next.label_style
                               ? label.set_style(next.label_style)
                               : OK;
                }
                case Kind::PROGRESS_BAR:
                    return apply_range<unsigned int>(
                        static_cast<ProgressBar&>(control), next, previous);
                case Kind::CHECK_BOX:
                    return apply_check(static_cast<CheckBox&>(control), next,
                                       previous);
                case Kind::RADIO_BUTTON:
                    // Group behavior belongs to the host. Display each
                    // published checked value independently.
                    return apply_check(static_cast<RadioButton&>(control), next,
                                       previous);
                case Kind::TOGGLE_SWITCH:
                    return !previous || previous->checked != next.checked
                               ? static_cast<ToggleSwitch&>(control)
                                     .set_checked(next.checked)
                               : OK;
                case Kind::TEXT_EDIT:
                    // A local undo stack must not retain older remote text.
                    return text_changed
                               ? static_cast<TextEdit&>(control).reset_text(
                                     next.text)
                               : OK;
                case Kind::COMBO_BOX:
                    return apply_combo(static_cast<ComboBox&>(control), next,
                                       previous);
                case Kind::SLIDER:
                    return apply_slider(static_cast<Slider&>(control), next,
                                        previous);
                case Kind::STATUS_BAR:
                    return apply_status(static_cast<StatusBar&>(control), next,
                                        previous);
                case Kind::SEPARATOR:
                    return !previous || previous->vertical != next.vertical
                               ? static_cast<Separator&>(control)
                                     .set_orientation(
                                         next.vertical
                                             ? SeparatorOrientation::VERTICAL
                                             : SeparatorOrientation::HORIZONTAL)
                               : OK;
                case Kind::PANEL:
                case Kind::TOOLBAR:
                    // Child geometry is already resolved by the host.
                    return OK;
                case Kind::CUSTOM:
                    return ErrorCode::INVALID_STATE;
            }
            return ErrorCode::INVALID_STATE;
        }
    }  // namespace observation_view_detail
}  // namespace view_ferry

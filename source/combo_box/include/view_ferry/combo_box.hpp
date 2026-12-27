// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_COMBO_BOX_HPP_
#define VIEW_FERRY_COMBO_BOX_HPP_

#include <cstddef>
#include <string>
#include <vector>
#include <view_ferry/control.hpp>
#include <view_ferry/item_model.hpp>

namespace view_ferry {
    class ComboBox;
}

class view_ferry::ComboBox : public view_ferry::Control {
public:
    static constexpr std::size_t NO_SELECTION = static_cast<std::size_t>(-1);

    ComboBox() noexcept;
    ~ComboBox() noexcept override;

    ErrorCode set_items(const std::vector<std::string>& items) noexcept;
    ErrorCode items(std::vector<std::string>& result) const noexcept;
    ErrorCode set_options(const std::vector<ModelItem>& options) noexcept;
    ErrorCode options(std::vector<ModelItem>& result) const noexcept;
    ErrorCode selected_item(ModelItem& result) const noexcept;
    ErrorCode set_current_index(std::size_t index) noexcept;
    ErrorCode current_index(std::size_t& result) const noexcept;
    ErrorCode set_editable(bool editable) noexcept;
    ErrorCode is_editable(bool& editable) const noexcept;
    ErrorCode set_text(const std::string& text) noexcept;
    ErrorCode text(std::string& result) const noexcept;

protected:
    // Local edits only. Programmatic updates never call these hooks.
    virtual void on_selection_edited(std::size_t) noexcept {}
    virtual void on_text_edited(const std::string&) noexcept {}

    // Enter in editable mode or Escape in either mode with the list closed.
    virtual void on_submit() noexcept {}
    virtual void on_cancel() noexcept {}

    ErrorCode on_measure(int available_width,
                         ControlSize& result) const noexcept override;
    const char* on_observation_type() const noexcept override {
        return "combo_box";
    }
    ErrorCode on_observation_attached() noexcept override;
    void on_mouse_down(const MouseEvent& event) noexcept override;
    void on_mouse_move(const MouseEvent& event) noexcept override;
    void on_mouse_up(const MouseEvent& event) noexcept override;
    void on_mouse_capture_lost() noexcept override;
    void on_cancel_interaction() noexcept override;
    void on_key_down(const KeyEvent& event) noexcept override;
    void on_text_input(const TextInputEvent& event) noexcept override;
    void on_text_composition(
        const TextCompositionEvent& event) noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
};

#endif  // VIEW_FERRY_COMBO_BOX_HPP_

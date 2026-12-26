// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TEXT_EDIT_HPP_
#define VIEW_FERRY_TEXT_EDIT_HPP_

#include <cstddef>
#include <string>
#include <view_ferry/control.hpp>

namespace view_ferry {
    class TextEdit;
}  // namespace view_ferry

class view_ferry::TextEdit : public view_ferry::Control {
public:
    TextEdit() noexcept;
    ~TextEdit() noexcept override;

    ErrorCode set_text(const std::string& text) noexcept;
    // Leave the editor state intact when the committed UTF-8 bytes match.
    ErrorCode set_text_if_changed(const std::string& text) noexcept;
    // Replace the text and discard the history of the previous editing session.
    ErrorCode reset_text(const std::string& text) noexcept;
    ErrorCode text(std::string& result) const noexcept;
    ErrorCode set_selection(std::size_t start, std::size_t end) noexcept;
    ErrorCode select_all() noexcept;
    ErrorCode selection(std::size_t& start, std::size_t& end) const noexcept;
    ErrorCode copy_selection() noexcept;
    ErrorCode cut_selection() noexcept;
    ErrorCode paste() noexcept;
    ErrorCode undo() noexcept;
    ErrorCode redo() noexcept;

protected:
    ErrorCode on_measure(int available_width,
                         ControlSize& result) const noexcept override;
    const char* on_observation_type() const noexcept override {
        return "text_edit";
    }
    ErrorCode on_observation_attached() noexcept override;
    // Called on the owning UI thread. The committed value is borrowed only
    // for this call and stays stable across reentrant edits.
    virtual void on_text_edited(const std::string&) noexcept {}
    // Called on the owning UI thread for an unmodified local action key.
    virtual void on_submit() noexcept {}
    virtual void on_cancel() noexcept {}

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept final;
    void on_mouse_down(const MouseEvent& event) noexcept final;
    void on_mouse_move(const MouseEvent& event) noexcept final;
    void on_mouse_up(const MouseEvent& event) noexcept final;
    void on_mouse_capture_lost() noexcept final;
    void on_key_down(const KeyEvent& event) noexcept final;
    void on_text_input(const TextInputEvent& event) noexcept final;
    void on_text_composition(const TextCompositionEvent& event) noexcept final;
    void on_cancel_interaction() noexcept final;
};

#endif  // VIEW_FERRY_TEXT_EDIT_HPP_

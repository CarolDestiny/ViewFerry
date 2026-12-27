// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CONTROL_HPP_
#define VIEW_FERRY_CONTROL_HPP_

#include <cstddef>
#include <cstdint>
#include <string>
#include <view_ferry/drawing.hpp>
#include <view_ferry/error.hpp>
#include <view_ferry/theme.hpp>

namespace view_ferry {
    class Control;
    struct ControlPosition;
    struct ControlSize;
    struct ControlDrawEvent;
    enum class MouseButton;
    struct MouseEvent;
    struct ContextMenuEvent;
    struct KeyEvent;
    struct TextInputEvent;
    enum class TextCompositionPhase;
    struct TextCompositionEvent;

    namespace control_detail {
        struct Backend;
    }
}  // namespace view_ferry

struct view_ferry::ControlPosition {
    int x;
    int y;
};

struct view_ferry::ControlSize {
    int width;
    int height;
};

struct view_ferry::ControlDrawEvent {
    ControlPosition origin;
    ControlSize size;
    // Borrowed for this callback only, on the owning UI thread.
    DrawingContext& context;
};

enum class view_ferry::MouseButton { NONE, LEFT, MIDDLE, RIGHT };

struct view_ferry::MouseEvent {
    ControlPosition position;
    MouseButton button;
};

struct view_ferry::ContextMenuEvent {
    ControlPosition position;
    bool keyboard;
};

struct view_ferry::KeyEvent {
    unsigned int key;
    bool repeat;
    bool shift;
    bool control;
};

struct view_ferry::TextInputEvent {
    std::uint32_t code_point;
};

enum class view_ferry::TextCompositionPhase { UPDATE, COMMIT, CANCEL };

struct view_ferry::TextCompositionEvent {
    TextCompositionPhase phase;
    const std::string& text;
};

class view_ferry::Control {
public:
    virtual ~Control() noexcept;

    Control(const Control&) = delete;
    Control& operator=(const Control&) = delete;
    Control(Control&&) = delete;
    Control& operator=(Control&&) = delete;

    ErrorCode set_position(const ControlPosition& position) noexcept;
    ErrorCode position(ControlPosition& result) const noexcept;
    ErrorCode set_size(const ControlSize& size) noexcept;
    ErrorCode size(ControlSize& result) const noexcept;

    ErrorCode measure(int available_width, ControlSize& result) const noexcept;
    ErrorCode theme(Theme& result) const noexcept;
    ErrorCode set_error(bool value) noexcept;
    ErrorCode has_error(bool& result) const noexcept;

    ErrorCode show() noexcept;
    ErrorCode hide() noexcept;
    ErrorCode is_visible(bool& visible) const noexcept;
    ErrorCode enable() noexcept;
    ErrorCode disable() noexcept;
    ErrorCode is_enabled(bool& enabled) const noexcept;
    ErrorCode is_attached(bool& attached) const noexcept;
    ErrorCode parent(Control*& result) const noexcept;
    ErrorCode child_count(std::size_t& result) const noexcept;
    ErrorCode invalidate() noexcept;
    ErrorCode focus() noexcept;
    // Preserve a child that gained focus before this queued request ran.
    ErrorCode focus_if_unset() noexcept;
    ErrorCode is_focused(bool& focused) const noexcept;
    const char* observation_type() const noexcept;

protected:
    Control() noexcept;
    ErrorCode attach_child(Control& child) noexcept;
    ErrorCode detach_child(Control& child) noexcept;
    virtual const char* on_observation_type() const noexcept { return "control"; }
    virtual ErrorCode on_observation_attached() noexcept {
        return ErrorCode::SUCCESS;
    }
    virtual ErrorCode on_create() noexcept { return ErrorCode::SUCCESS; }
    // Measurement may also run detached, under the control lock.
    // Read local state and theme() directly. Only measure child controls here.
    virtual ErrorCode on_measure(int available_width,
                                 ControlSize& result) const noexcept;
    virtual ErrorCode on_layout() noexcept { return ErrorCode::SUCCESS; }
    virtual bool on_mouse_wheel(int) noexcept { return false; }
    virtual void on_descendant_focus(Control&) noexcept {}
    virtual bool on_tab_stop() const noexcept { return true; }
    virtual void on_destroy() noexcept {}
    virtual void on_draw(const ControlDrawEvent&) noexcept {}
    virtual void on_draw_error(ErrorCode) noexcept {}
    virtual void on_mouse_down(const MouseEvent&) noexcept {}
    virtual void on_mouse_up(const MouseEvent&) noexcept {}
    virtual void on_mouse_move(const MouseEvent&) noexcept {}
    virtual void on_mouse_enter() noexcept {}
    virtual void on_mouse_leave() noexcept {}
    virtual void on_mouse_capture_lost() noexcept {}
    virtual void on_focus_gained() noexcept {}
    virtual void on_focus_lost() noexcept {}
    virtual void on_cancel_interaction() noexcept {}
    virtual void on_key_down(const KeyEvent&) noexcept {}
    virtual void on_key_up(const KeyEvent&) noexcept {}
    virtual void on_text_input(const TextInputEvent&) noexcept {}
    virtual void on_text_composition(const TextCompositionEvent&) noexcept {}
    virtual bool on_context_menu(const ContextMenuEvent&) noexcept {
        return false;
    }

private:
    friend struct control_detail::Backend;
    control_detail::Backend* backend_;
};

#endif  // VIEW_FERRY_CONTROL_HPP_

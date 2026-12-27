// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TEXT_EDIT_IMPL_HPP_
#define VIEW_FERRY_TEXT_EDIT_IMPL_HPP_

#include <vector>
#include <view_ferry/text_edit.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <dwrite.h>
#endif

struct view_ferry::TextEdit::Impl {
    struct TextRequest;
    struct SelectionRequest;
    struct ClipboardRequest;
    struct HistoryEntry {
        std::string value;
        std::size_t selection_start = 0;
        std::size_t selection_end = 0;
    };
    struct HistoryRequest;
    struct EditNotification {
        std::string text;
        bool ready = false;
    };
    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    std::string value;
    std::string composition;
    bool composition_active = false;
    std::size_t selection_start = 0;
    std::size_t selection_end = 0;
    std::size_t selection_anchor = 0;
    bool selection_extending = false;
    bool selection_reversed = false;
    bool dragging = false;
    std::size_t drag_anchor = 0;
    float horizontal_offset = 0.0f;
    std::vector<HistoryEntry> undo_stack;
    std::vector<HistoryEntry> redo_stack;
    void refresh() noexcept;
    std::size_t text_length() const noexcept;
    void set_selection_range(std::size_t anchor, std::size_t caret,
                             bool extending) noexcept;
    void move_caret(std::size_t caret, bool extend) noexcept;
    void select_all() noexcept;
    void discard_composition() noexcept;
    ErrorCode publish_text() noexcept;
    ErrorCode publish_text(const std::string& committed) noexcept;
    void record_history() noexcept;
    ErrorCode move_history(bool redo,
                           EditNotification* notification = nullptr) noexcept;
    std::size_t value_byte_offset(std::size_t code_point) const noexcept;
    void replace_local_text(std::size_t start, std::size_t end,
                            const std::string& replacement, std::size_t caret,
                            EditNotification& notification) noexcept;
    void notify_text_edited(const EditNotification& notification) noexcept;
#ifdef VIEW_FERRY_X11
    std::uint64_t edit_generation = 0;
    void edit_clipboard(unsigned key) noexcept;
#endif
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
    int horizontal_inset() const noexcept { return host.theme.spacing; }
    static constexpr int VERTICAL_INSET = 3;
    static bool point_to_code_point(Impl& state, ControlPosition point,
                                    std::size_t& result) noexcept;
    static void update_drag_selection(Impl& state,
                                      ControlPosition point) noexcept;
#endif
#ifdef _WIN32
    bool cancelling_native_preedit = false;
    bool has_native_preedit() const noexcept;
    ErrorCode cancel_native_preedit() noexcept;

    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    ErrorCode text_layout(
        const std::string& presented, float height,
        Microsoft::WRL::ComPtr<IDWriteTextLayout>& layout) noexcept;
    static bool update_horizontal_offset(Impl& state, const std::string& value,
                                         std::size_t caret,
                                         IDWriteTextLayout& layout,
                                         float viewport_width) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
#elif defined(VIEW_FERRY_X11)
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif
};

#endif  // VIEW_FERRY_TEXT_EDIT_IMPL_HPP_

// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_LIST_VIEW_IMPL_HPP_
#define VIEW_FERRY_LIST_VIEW_IMPL_HPP_

#include <mutex>
#include <vector>
#include <view_ferry/list_view.hpp>

#include "control_backend.hpp"

#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#endif

struct view_ferry::ListView::Impl final : view_ferry::ModelObserver {
    struct ModelRequest;
    struct SelectionChange {
        explicit SelectionChange(Impl& state) noexcept
            : state(state), previous(state.selection_generation) {}
        ~SelectionChange() noexcept {
            if (previous != state.selection_generation) {
                state.list().on_selection_changed(state.current);
            }
        }
        Impl& state;
        std::uint64_t previous;
    };

    explicit Impl(control_detail::Backend& host) noexcept : host(host) {}
    ListView& list() const noexcept {
        return static_cast<ListView&>(host.control);
    }

    control_detail::Backend& host;
    ItemModel* model = nullptr;
    ModelSubscription subscription;
    std::vector<ModelItem> items;
    std::size_t current = ListView::NO_SELECTION;
    std::uint64_t selection_generation = 0;
    ModelRevision revision = 0;
    int row_height() const noexcept {
        const int height =
            static_cast<int>(host.theme.font_size * 1.4f) + host.theme.spacing;
        return height < 28 ? 28 : height;
    }
    std::size_t first_visible = 0;
    std::size_t page_rows(int height) const noexcept;
    std::size_t last_first_row(int height) const noexcept;
    void clamp_first_row(int height) noexcept;

    ErrorCode set_model(ItemModel* value) noexcept;
    ErrorCode reload(bool force, bool publish = false) noexcept;
    ErrorCode set_index(std::size_t index) noexcept;
    ErrorCode set_key(const std::string& key) noexcept;
    void set_selection(std::size_t index) noexcept;
    ErrorCode selected(ModelItem& result) const noexcept;
    ErrorCode publish_state() noexcept;
    void refresh_native() noexcept;
    void keep_selection_visible(int height) noexcept;

#ifdef _WIN32
    int wheel_remainder = 0;
    ErrorCode attach_notifications() noexcept;
    void detach_notifications() noexcept;
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
#elif defined(VIEW_FERRY_X11)
    int wheel_remainder = 0;
    void attach_notifications() noexcept;
    void detach_notifications() noexcept;
    static void refresh_from_model(Control& control) noexcept;
    static ErrorCode paint(Control& control, cairo_t* target) noexcept;
#endif

private:
    void on_model_change(const ModelChange&) noexcept override;
    std::mutex notification_mutex_;
    bool needs_reload_ = false;
#ifdef _WIN32
    static LRESULT CALLBACK refresh_window(HWND window, UINT message, WPARAM w,
                                           LPARAM l, UINT_PTR id,
                                           DWORD_PTR reference) noexcept;
    HWND notification_window_ = nullptr;
    bool refresh_posted_ = false;
#elif defined(VIEW_FERRY_X11)
    control_detail::Host* notification_owner_ = nullptr;
    std::uint64_t notification_identity_ = 0;
    bool refresh_posted_ = false;
#endif
};

#endif  // VIEW_FERRY_LIST_VIEW_IMPL_HPP_

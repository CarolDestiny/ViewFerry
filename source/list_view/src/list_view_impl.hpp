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

    explicit Impl(control_detail::Backend& host) noexcept : host(host) {}

    control_detail::Backend& host;
    ItemModel* model = nullptr;
    ModelSubscription subscription;
    std::vector<ModelItem> items;
    std::size_t current = ListView::NO_SELECTION;
    ModelRevision revision = 0;
    int row_height() const noexcept {
        const int height =
            static_cast<int>(host.theme.font_size * 1.4f) + host.theme.spacing;
        return height < 28 ? 28 : height;
    }
    std::size_t first_visible = 0;

    ErrorCode set_model(ItemModel* value) noexcept;
    ErrorCode reload(bool force, bool publish = false) noexcept;
    ErrorCode set_index(std::size_t index) noexcept;
    ErrorCode selected(ModelItem& result) const noexcept;
    ErrorCode publish_state() noexcept;
    void refresh_native() noexcept;
    void keep_selection_visible(int height) noexcept;

#ifdef _WIN32
    ErrorCode attach_notifications() noexcept;
    void detach_notifications() noexcept;
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
    std::uint64_t text_format_revision = 0;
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
#endif
};

#endif  // VIEW_FERRY_LIST_VIEW_IMPL_HPP_

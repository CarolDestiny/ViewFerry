// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_LIST_VIEW_IMPL_HPP_
#define VIEW_FERRY_LIST_VIEW_IMPL_HPP_

#include <condition_variable>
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
    struct IndexRequest;
    struct QueryRequest;

    explicit Impl(ListView& owner, control_detail::Backend& host) noexcept
        : owner(owner), host(host) {}
    ~Impl() noexcept override;

    ListView& owner;
    control_detail::Backend& host;
    mutable std::mutex mutex;
    std::condition_variable callbacks_done;
    ItemModel* model = nullptr;
    ModelSubscription subscription;
    std::vector<ModelItem> items;
    std::size_t current = ListView::NO_SELECTION;
    ModelRevision revision = 0;
    std::size_t callbacks = 0;
    bool stopping = false;

    ErrorCode set_model(ItemModel* value) noexcept;
    ErrorCode reload() noexcept;
    ErrorCode set_index(std::size_t index) noexcept;
    ErrorCode selected(ModelItem& result) const noexcept;
    ErrorCode publish_state() noexcept;
    void on_model_change(const ModelChange&) noexcept override;
    void refresh_native() noexcept;

#ifdef _WIN32
    static ErrorCode paint(Control& control, ID2D1HwndRenderTarget& target,
                           const RECT& client) noexcept;
    Microsoft::WRL::ComPtr<IDWriteFactory> write_factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> text_format;
#endif
};

#endif  // VIEW_FERRY_LIST_VIEW_IMPL_HPP_

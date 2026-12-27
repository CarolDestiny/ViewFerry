// SPDX-License-Identifier: Apache-2.0

#include "../list_view_impl.hpp"

namespace view_ferry {
    void ListView::Impl::attach_notifications() noexcept {
        std::lock_guard<std::mutex> lock(notification_mutex_);
        notification_owner_ = host.owner;
        notification_identity_ = host.owner->model_refresh_identity(host);
    }

    void ListView::Impl::detach_notifications() noexcept {
        std::lock_guard<std::mutex> lock(notification_mutex_);
        notification_owner_ = nullptr;
        notification_identity_ = 0;
        refresh_posted_ = false;
    }

    void ListView::Impl::on_model_change(const ModelChange&) noexcept {
        std::lock_guard<std::mutex> lock(notification_mutex_);
        needs_reload_ = true;
        if (notification_owner_ && !refresh_posted_) {
            // Replacing the subscription can wait for this callback, so
            // the model writer must never wait for the owning UI thread.
            refresh_posted_ = notification_owner_->post_control_refresh(
                notification_identity_);
        }
    }

    void ListView::Impl::refresh_from_model(Control& control) noexcept {
        auto& state = *static_cast<ListView&>(control).impl_;
        {
            std::lock_guard<std::mutex> lock(state.notification_mutex_);
            state.refresh_posted_ = false;
        }
        SelectionChange change(state);
        (void)state.reload(false);
    }
}  // namespace view_ferry

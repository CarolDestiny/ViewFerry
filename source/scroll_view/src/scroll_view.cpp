// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>
#include <string>

#include "scroll_view_impl.hpp"

namespace view_ferry {
    namespace {
        ErrorCode publish_number(control_detail::Backend& host,
                                 const char* name, int value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode publish_bool(control_detail::Backend& host, const char* name,
                               bool value) noexcept {
            return host.publish_property(name, value ? "true" : "false");
        }
    }  // namespace

    ControlSize ScrollView::Impl::viewport() const noexcept {
        return host.size;
    }

    ControlPosition ScrollView::Impl::clamp(ControlPosition value) const noexcept {
        const auto view = viewport();
        const int max_x = std::max(0, extent.width - std::max(0, view.width));
        const int max_y = std::max(0, extent.height - std::max(0, view.height));
        value.x = std::max(0, std::min(value.x, max_x));
        value.y = std::max(0, std::min(value.y, max_y));
        return value;
    }

    ErrorCode ScrollView::Impl::apply_geometry() noexcept {
        if (!content) {
            return ErrorCode::SUCCESS;
        }
        const auto resized = content->set_size(extent);
        if (resized != ErrorCode::SUCCESS) {
            return resized;
        }
        return content->set_position({-offset.x, -offset.y});
    }

    ErrorCode ScrollView::Impl::publish_state() noexcept {
        const auto width = publish_number(host, "content_width", extent.width);
        if (width != ErrorCode::SUCCESS) {
            return width;
        }
        const auto height = publish_number(host, "content_height", extent.height);
        if (height != ErrorCode::SUCCESS) {
            return height;
        }
        const auto x = publish_number(host, "offset_x", offset.x);
        if (x != ErrorCode::SUCCESS) {
            return x;
        }
        const auto y = publish_number(host, "offset_y", offset.y);
        if (y != ErrorCode::SUCCESS) {
            return y;
        }
        return publish_bool(host, "has_content", content != nullptr);
    }

    void ScrollView::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#endif
    }

    struct ScrollView::Impl::ContentRequest final
        : control_detail::ExtensionRequest {
        explicit ContentRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        Control* value = nullptr;
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.content;
                return ErrorCode::SUCCESS;
            }
            if (value == state.content) {
                return ErrorCode::SUCCESS;
            }
            if (state.content && value) {
                return ErrorCode::INVALID_STATE;
            }
            if (state.content && !value) {
#ifdef _WIN32
                if (state.host.owner) {
                    const auto detached = state_host_detach(
                        state, *state.content);
                    if (detached != ErrorCode::SUCCESS) {
                        return detached;
                    }
                }
#endif
                state.content = nullptr;
                ++state.content_generation;
                return state.publish_state();
            }
            if (value) {
#ifdef _WIN32
                if (state.host.owner) {
                    const auto attached = state_host_attach(state, *value);
                    if (attached != ErrorCode::SUCCESS) {
                        return attached;
                    }
                }
#endif
                state.content = value;
                ++state.content_generation;
                const auto geometry = state.apply_geometry();
                if (geometry != ErrorCode::SUCCESS) {
                    (void)state_host_detach(state, *value);
                    state.content = nullptr;
                    return geometry;
                }
            }
            return state.publish_state();
        }

        static ErrorCode state_host_attach(Impl& state, Control& child) noexcept {
            return static_cast<ScrollView&>(state.host.control).attach_child(child);
        }
        static ErrorCode state_host_detach(Impl& state, Control& child) noexcept {
            return static_cast<ScrollView&>(state.host.control).detach_child(child);
        }
    };

    struct ScrollView::Impl::ContentSizeRequest final
        : control_detail::ExtensionRequest {
        explicit ContentSizeRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        ControlSize value = {};
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.extent;
                return ErrorCode::SUCCESS;
            }
            if (value.width < 0 || value.height < 0) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            state.extent = value;
            state.offset = state.clamp(state.offset);
            const auto geometry = state.apply_geometry();
            if (geometry != ErrorCode::SUCCESS) {
                return geometry;
            }
            state.refresh();
            return state.publish_state();
        }
    };

    struct ScrollView::Impl::OffsetRequest final
        : control_detail::ExtensionRequest {
        explicit OffsetRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        ControlPosition value = {};
        bool write = false;

        ErrorCode apply() noexcept override {
            if (!write) {
                value = state.offset;
                return ErrorCode::SUCCESS;
            }
            const auto clamped = state.clamp(value);
            if (clamped.x == state.offset.x && clamped.y == state.offset.y) {
                value = clamped;
                return ErrorCode::SUCCESS;
            }
            state.offset = clamped;
            value = clamped;
            const auto geometry = state.apply_geometry();
            if (geometry != ErrorCode::SUCCESS) {
                return geometry;
            }
            state.refresh();
            return state.publish_state();
        }
    };

    struct ScrollView::Impl::ViewportRequest final
        : control_detail::ExtensionRequest {
        explicit ViewportRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        ControlSize value = {};

        ErrorCode apply() noexcept override {
            value = state.viewport();
            return ErrorCode::SUCCESS;
        }
    };

    ScrollView::ScrollView() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
        }
    }

    ScrollView::~ScrollView() noexcept { delete impl_; }

    ErrorCode ScrollView::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode ScrollView::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (impl_->content) {
            const auto attached = attach_child(*impl_->content);
            if (attached != ErrorCode::SUCCESS) {
                return attached;
            }
            const auto geometry = impl_->apply_geometry();
            if (geometry != ErrorCode::SUCCESS) {
                return geometry;
            }
        }
        return impl_->publish_state();
    }

    void ScrollView::on_destroy() noexcept {
        if (impl_) {
            impl_->content = nullptr;
            ++impl_->content_generation;
        }
    }

    ErrorCode ScrollView::set_content(Control& content) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ContentRequest request(*impl_);
        request.write = true;
        request.value = &content;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::clear_content() noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ContentRequest request(*impl_);
        request.write = true;
        request.value = nullptr;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::has_content(bool& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ContentRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.value != nullptr;
        return status;
    }

    ErrorCode ScrollView::set_content_size(const ControlSize& size) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ContentSizeRequest request(*impl_);
        request.write = true;
        request.value = size;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::content_size(ControlSize& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ContentSizeRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.value;
        return status;
    }

    ErrorCode ScrollView::viewport_size(ControlSize& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ViewportRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.value;
        return status;
    }

    ErrorCode ScrollView::set_scroll_offset(const ControlPosition& offset) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::OffsetRequest request(*impl_);
        request.write = true;
        request.value = offset;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::scroll_offset(ControlPosition& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::OffsetRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.value;
        return status;
    }
}  // namespace view_ferry

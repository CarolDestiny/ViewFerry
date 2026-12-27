// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>
#include <string>
#include <typeinfo>
#include <utility>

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
    }  // namespace

    struct ScrollView::Impl::Update {
        explicit Update(Impl& state) noexcept : state(state) {
            state.updating = true;
        }

        ~Update() noexcept {
            state.updating = false;
            if (state.layout_pending) {
                state.layout_pending = false;
                state.host.request_layout();
            }
        }

        Impl& state;
    };

    ControlSize ScrollView::Impl::viewport() const noexcept {
        auto result = host.size;
        if (vertical_scrollbar) {
            result.width = std::max(1, result.width - 12);
        }
        return result;
    }

    bool ScrollView::Impl::attached() const noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        return host.owner && host.ready && !host.destroying;
#else
        return false;
#endif
    }

    ControlPosition ScrollView::Impl::limit(
        ControlPosition value, const ControlSize& bounds) const noexcept {
        const auto view = viewport();
        const int max_x = std::max(0, bounds.width - view.width);
        const int max_y = std::max(0, bounds.height - view.height);
        return {std::max(0, std::min(value.x, max_x)),
                std::max(0, std::min(value.y, max_y))};
    }

    ErrorCode ScrollView::Impl::apply_geometry(ControlSize bounds,
                                               ControlPosition next) noexcept {
        const auto position = limit(next, bounds);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (content && attached()) {
            const auto* child = control_detail::Backend::get(*content);
            if (!child || child->parent != &host) {
                return ErrorCode::INVALID_STATE;
            }
            // The public extent may be empty. Win32 controls use a nonempty
            // size even when their logical content has no scrollable area.
            const ControlSize child_size = {std::max(1, bounds.width),
                                            std::max(1, bounds.height)};
            if (child->size.width != child_size.width ||
                child->size.height != child_size.height) {
                const auto changed = content->set_size(child_size);
                if (changed != ErrorCode::SUCCESS) {
                    return changed;
                }
            }
            if (child->position.x != -position.x ||
                child->position.y != -position.y) {
                const auto moved =
                    content->set_position({-position.x, -position.y});
                if (moved != ErrorCode::SUCCESS) {
                    return moved;
                }
            }
#ifdef _WIN32
            const auto clipped =
                clip_content(child->window, child_size, position);
            if (clipped != ErrorCode::SUCCESS) {
                return clipped;
            }
#endif
        }
#endif
#ifdef VIEW_FERRY_X11
        host.child_clip_right_inset = host.size.width - viewport().width;
#endif
        const bool changed = extent.width != bounds.width ||
                             extent.height != bounds.height ||
                             offset.x != position.x || offset.y != position.y;
        extent = bounds;
        offset = position;
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (vertical_scrollbar) {
            VerticalBar bar = {};
            if (!vertical_bar(bar)) {
                cancel_bar(true);
            }
            if (changed) {
                repaint_bar();
            }
        }
#else
        (void)changed;
#endif
        return ErrorCode::SUCCESS;
    }

    ErrorCode ScrollView::Impl::resolve_extent(bool automatic,
                                               ControlSize& result) noexcept {
        result = extent;
        if (!automatic || !attached()) {
            return ErrorCode::SUCCESS;
        }
        const auto view = viewport();
        result = view;
        if (content) {
            ControlSize preferred = {};
            const auto measured = content->measure(view.width, preferred);
            if (measured != ErrorCode::SUCCESS) {
                return measured;
            }
            result.width = std::max(view.width, preferred.width);
            result.height = std::max(view.height, preferred.height);
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode ScrollView::Impl::relayout(bool publish) noexcept {
        const auto previous_size = extent;
        const auto previous_offset = offset;
        ControlSize bounds = {};
        auto result = resolve_extent(auto_size, bounds);
        if (result == ErrorCode::SUCCESS) {
            result = apply_geometry(bounds, previous_offset);
        }
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        if (publish || extent.width != previous_size.width ||
            extent.height != previous_size.height ||
            offset.x != previous_offset.x || offset.y != previous_offset.y) {
            return publish_state();
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode ScrollView::Impl::set_offset(ControlPosition value) noexcept {
        if (updating) {
            return ErrorCode::INVALID_STATE;
        }
        const auto next = clamp(value);
        if (next.x == offset.x && next.y == offset.y) {
            return ErrorCode::SUCCESS;
        }
        Update guard(*this);
        const auto result = apply_geometry(extent, next);
        return result == ErrorCode::SUCCESS ? publish_state() : result;
    }

    ErrorCode ScrollView::Impl::publish_state() noexcept {
        for (const auto& field :
             {std::make_pair("content_width", extent.width),
              std::make_pair("content_height", extent.height),
              std::make_pair("offset_x", offset.x),
              std::make_pair("offset_y", offset.y)}) {
            const auto result = publish_number(host, field.first, field.second);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }
        try {
            return host.publish_property("has_content",
                                         content ? "true" : "false");
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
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
            if (state.updating) {
                return ErrorCode::INVALID_STATE;
            }
            if (value == state.content) {
                return ErrorCode::SUCCESS;
            }
            if (state.content && value) {
                return ErrorCode::INVALID_STATE;
            }
            Update guard(state);
            auto& view = static_cast<ScrollView&>(state.host.control);
            if (state.content) {
                if (state.attached()) {
                    const auto detached = view.detach_child(*state.content);
                    if (detached != ErrorCode::SUCCESS) {
                        return detached;
                    }
                }
                state.content = nullptr;
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
                state.wheel_remainder = 0;
#ifdef _WIN32
                state.content_clipped = false;
#endif
                state.cancel_bar(true);
                state.repaint_bar();
#endif
                return state.relayout(true);
            }
            if (state.attached()) {
                const auto attached = view.attach_child(*value);
                if (attached != ErrorCode::SUCCESS) {
                    return attached;
                }
            }
            state.content = value;
            ControlSize bounds = {};
            auto result = state.resolve_extent(state.auto_size, bounds);
            if (result == ErrorCode::SUCCESS) {
                result = state.apply_geometry(bounds, state.offset);
            }
            if (result != ErrorCode::SUCCESS) {
                if (state.attached()) {
                    const auto detached = view.detach_child(*value);
                    if (detached != ErrorCode::SUCCESS) {
                        return detached;
                    }
                }
                state.content = nullptr;
#ifdef _WIN32
                state.content_clipped = false;
#endif
                return result;
            }
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            state.repaint_bar();
#endif
            return state.publish_state();
        }
    };

    struct ScrollView::Impl::ContentSizeRequest final
        : control_detail::ExtensionRequest {
        enum class Kind { GET, SET_MANUAL, SET_AUTO };

        ContentSizeRequest(Impl& state, Kind kind) noexcept
            : state(state), kind(kind) {}
        Impl& state;
        Kind kind;
        ControlSize value = {};
        bool enabled = false;

        ErrorCode apply() noexcept override {
            if (kind == Kind::GET) {
                value = state.extent;
                return ErrorCode::SUCCESS;
            }
            if (state.updating) {
                return ErrorCode::INVALID_STATE;
            }
            Update guard(state);
            if (kind == Kind::SET_MANUAL &&
                (value.width < 0 || value.height < 0)) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto measured = kind == Kind::SET_AUTO
                                      ? state.resolve_extent(enabled, value)
                                      : ErrorCode::SUCCESS;
            if (measured != ErrorCode::SUCCESS) {
                return measured;
            }
            const auto arranged = state.apply_geometry(value, state.offset);
            if (arranged != ErrorCode::SUCCESS) {
                return arranged;
            }
            state.auto_size = kind == Kind::SET_AUTO && enabled;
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
            return state.set_offset(value);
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

    struct ScrollView::Impl::ScrollbarRequest final
        : control_detail::ExtensionRequest {
        ScrollbarRequest(Impl& state, bool enabled) noexcept
            : state(state), enabled(enabled) {}
        Impl& state;
        bool enabled;

        ErrorCode apply() noexcept override {
            if (state.updating) {
                return ErrorCode::INVALID_STATE;
            }
            if (enabled && typeid(state.host.control) != typeid(ScrollView)) {
                return ErrorCode::INVALID_STATE;
            }
            if (state.vertical_scrollbar == enabled) {
                return ErrorCode::SUCCESS;
            }
            Update guard(state);
            const auto previous_extent = state.extent;
            const auto previous_offset = state.offset;
            state.vertical_scrollbar = enabled;
            ControlSize bounds = {};
            auto result = state.resolve_extent(state.auto_size, bounds);
            if (result == ErrorCode::SUCCESS) {
                result = state.apply_geometry(bounds, previous_offset);
            }
            if (result != ErrorCode::SUCCESS) {
                state.vertical_scrollbar = !enabled;
                (void)state.apply_geometry(previous_extent, previous_offset);
                return result;
            }
#ifdef _WIN32
            if (!enabled) {
                state.cancel_bar(true);
            }
            if (state.attached()) {
                InvalidateRect(state.host.window, nullptr, FALSE);
            }
#elif defined(VIEW_FERRY_X11)
            if (!enabled) {
                state.cancel_bar(true);
            }
            state.host.repaint();
#endif
            return state.publish_state();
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
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        // Choose the paint path for this attachment. The scrollbar option
        // changes the native painter's geometry without switching paths.
        const bool native = typeid(*this) == typeid(ScrollView);
        impl_->host.background_only = native;
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        impl_->host.native_paint = native ? &Impl::paint : nullptr;
#endif
        return ErrorCode::SUCCESS;
    }

    ErrorCode ScrollView::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::Update guard(*impl_);
        if (impl_->content) {
            const auto attached = attach_child(*impl_->content);
            if (attached != ErrorCode::SUCCESS) {
                return attached;
            }
        }
        return impl_->relayout(true);
    }

    ErrorCode ScrollView::on_layout() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (impl_->updating) {
            impl_->layout_pending = true;
            return ErrorCode::SUCCESS;
        }
        Impl::Update guard(*impl_);
        return impl_->relayout(false);
    }

    void ScrollView::on_destroy() noexcept {
        if (impl_) {
            impl_->content = nullptr;
            impl_->layout_pending = false;
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            impl_->wheel_remainder = 0;
#ifdef _WIN32
            impl_->content_clipped = false;
#endif
            impl_->cancel_bar(false);
#endif
        }
    }

#if !defined(_WIN32) && !defined(VIEW_FERRY_X11)
    bool ScrollView::on_mouse_wheel(int) noexcept { return false; }
    void ScrollView::on_descendant_focus(Control&) noexcept {}
    void ScrollView::on_mouse_down(const MouseEvent&) noexcept {}
    void ScrollView::on_mouse_up(const MouseEvent&) noexcept {}
    void ScrollView::on_mouse_move(const MouseEvent&) noexcept {}
    void ScrollView::on_mouse_leave() noexcept {}
    void ScrollView::on_mouse_capture_lost() noexcept {}
    void ScrollView::on_cancel_interaction() noexcept {}
#endif

    ErrorCode ScrollView::set_content(Control& content) noexcept {
        if (&content == this) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ContentRequest request(*impl_);
        request.write = true;
        request.value = &content;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::clear_content() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ContentRequest request(*impl_);
        request.write = true;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::has_content(bool& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ContentRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.value != nullptr;
        }
        return status;
    }

    ErrorCode ScrollView::set_content_size(const ControlSize& size) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ContentSizeRequest request(
            *impl_, Impl::ContentSizeRequest::Kind::SET_MANUAL);
        request.value = size;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::set_auto_size(bool enabled) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ContentSizeRequest request(
            *impl_, Impl::ContentSizeRequest::Kind::SET_AUTO);
        request.enabled = enabled;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::set_vertical_scrollbar(bool enabled) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ScrollbarRequest request(*impl_, enabled);
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::content_size(ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ContentSizeRequest request(*impl_,
                                         Impl::ContentSizeRequest::Kind::GET);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.value;
        }
        return status;
    }

    ErrorCode ScrollView::viewport_size(ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ViewportRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.value;
        }
        return status;
    }

    ErrorCode ScrollView::set_scroll_offset(
        const ControlPosition& offset) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::OffsetRequest request(*impl_);
        request.write = true;
        request.value = offset;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode ScrollView::scroll_offset(
        ControlPosition& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::OffsetRequest request(*impl_);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.value;
        }
        return status;
    }
}  // namespace view_ferry

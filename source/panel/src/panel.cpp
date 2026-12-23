// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "panel_impl.hpp"

namespace view_ferry {
    struct Panel::Impl::ChildRequest final
        : control_detail::ExtensionRequest {
        enum class Kind { ADD, REMOVE, SET_LAYOUT, CLEAR_LAYOUT, COUNT, RELAYOUT };

        ChildRequest(Impl& state, Kind kind) noexcept
            : state(state), kind(kind) {}

        Impl& state;
        Kind kind;
        Control* child = nullptr;
        LayoutConstraints constraints;
        std::size_t count = 0;

        ErrorCode apply() noexcept override {
            switch (kind) {
                case Kind::ADD:
                    return state.add_child(*child, constraints);
                case Kind::REMOVE:
                    return state.remove_child(*child);
                case Kind::SET_LAYOUT:
                    return state.set_child_layout(*child, constraints);
                case Kind::CLEAR_LAYOUT:
                    return state.clear_child_layout(*child);
                case Kind::COUNT:
                    return state.child_count(count);
                case Kind::RELAYOUT:
                    return state.relayout();
            }
            return ErrorCode::INVALID_STATE;
        }
    };

    Panel::Panel() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
        }
    }

    Panel::~Panel() noexcept { delete impl_; }

    ErrorCode Panel::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Panel::on_observation_attached() noexcept {
        return impl_ ? impl_->attach_pending() : ErrorCode::OUT_OF_MEMORY;
    }

    void Panel::on_destroy() noexcept {
        if (impl_) {
            impl_->children.clear();
        }
    }

    ErrorCode Panel::add_child(
        Control& child, const LayoutConstraints& constraints) noexcept {
        if (!impl_ || &child == this) {
            return &child == this ? ErrorCode::INVALID_ARGUMENT
                                  : ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ChildRequest request(*impl_, Impl::ChildRequest::Kind::ADD);
        request.child = &child;
        request.constraints = constraints;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Panel::remove_child(Control& child) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ChildRequest request(*impl_, Impl::ChildRequest::Kind::REMOVE);
        request.child = &child;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Panel::set_child_layout(
        Control& child, const LayoutConstraints& constraints) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ChildRequest request(*impl_, Impl::ChildRequest::Kind::SET_LAYOUT);
        request.child = &child;
        request.constraints = constraints;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Panel::clear_child_layout(Control& child) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ChildRequest request(*impl_, Impl::ChildRequest::Kind::CLEAR_LAYOUT);
        request.child = &child;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Panel::child_count(std::size_t& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ChildRequest request(*impl_, Impl::ChildRequest::Kind::COUNT);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.count;
        }
        return status;
    }

    ErrorCode Panel::relayout() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ChildRequest request(*impl_, Impl::ChildRequest::Kind::RELAYOUT);
        return control_detail::Backend::run(&impl_->host, request);
    }

    Panel::Impl::Child* Panel::Impl::find_child(Control& child) noexcept {
        for (auto& item : children) {
            if (item.control == &child) {
                return &item;
            }
        }
        return nullptr;
    }

    const Panel::Impl::Child* Panel::Impl::find_child(
        Control& child) const noexcept {
        for (const auto& item : children) {
            if (item.control == &child) {
                return &item;
            }
        }
        return nullptr;
    }

    ErrorCode Panel::Impl::apply_layout(Child& child) noexcept {
        if (!child.has_layout) {
            return ErrorCode::SUCCESS;
        }
        bool attached = false;
        auto status = child.control->is_attached(attached);
        if (status != ErrorCode::SUCCESS || !attached) {
            return status == ErrorCode::SUCCESS ? ErrorCode::INVALID_STATE
                                                : status;
        }
        ControlSize panel_size = {};
        status = owner.size(panel_size);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        LayoutRect parent;
        parent.x = 0;
        parent.y = 0;
        parent.width = panel_size.width;
        parent.height = panel_size.height;
        LayoutRect result;
        status = layout_resolve(parent, child.constraints, result);
        if (status != ErrorCode::SUCCESS || result.width <= 0 ||
            result.height <= 0) {
            return status == ErrorCode::SUCCESS ? ErrorCode::INVALID_ARGUMENT
                                                : status;
        }
        status = child.control->set_size({result.width, result.height});
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        return child.control->set_position({result.x, result.y});
    }

    ErrorCode Panel::Impl::add_child(
        Control& child, const LayoutConstraints& constraints) noexcept {
        if (find_child(child)) {
            return ErrorCode::INVALID_STATE;
        }
        bool child_attached = false;
        auto status = child.is_attached(child_attached);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        if (child_attached) {
            return ErrorCode::INVALID_STATE;
        }
        try {
            Child record;
            record.control = &child;
            record.constraints = constraints;
            record.has_layout = true;
            children.push_back(record);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const bool panel_attached = attached();
        if (!panel_attached) {
            return ErrorCode::SUCCESS;
        }
        status = owner.attach_child(child);
        if (status == ErrorCode::SUCCESS) {
            status = apply_layout(children.back());
        }
        if (status != ErrorCode::SUCCESS) {
            if (child.is_attached(child_attached) == ErrorCode::SUCCESS &&
                child_attached) {
                (void)owner.detach_child(child);
            }
            children.pop_back();
        }
        return status;
    }

    ErrorCode Panel::Impl::remove_child(Control& child) noexcept {
        auto* item = find_child(child);
        if (!item) {
            return ErrorCode::INVALID_STATE;
        }
        const bool panel_attached = attached();
        ErrorCode status = ErrorCode::SUCCESS;
        if (panel_attached) {
            bool attached = false;
            status = child.is_attached(attached);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            if (attached) {
                status = owner.detach_child(child);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
            }
        }
        children.erase(std::remove_if(children.begin(), children.end(),
                                      [&child](const Child& value) {
                                          return value.control == &child;
                                      }),
                       children.end());
        return ErrorCode::SUCCESS;
    }

    ErrorCode Panel::Impl::set_child_layout(
        Control& child, const LayoutConstraints& constraints) noexcept {
        auto* item = find_child(child);
        if (!item) {
            return ErrorCode::INVALID_STATE;
        }
        item->constraints = constraints;
        item->has_layout = true;
        const bool panel_attached = attached();
        if (!panel_attached) {
            return ErrorCode::SUCCESS;
        }
        return apply_layout(*item);
    }

    ErrorCode Panel::Impl::clear_child_layout(Control& child) noexcept {
        auto* item = find_child(child);
        if (!item) {
            return ErrorCode::INVALID_STATE;
        }
        item->has_layout = false;
        item->constraints = LayoutConstraints();
        return ErrorCode::SUCCESS;
    }

    ErrorCode Panel::Impl::child_count(std::size_t& result) const noexcept {
        result = children.size();
        return ErrorCode::SUCCESS;
    }

    ErrorCode Panel::Impl::relayout() noexcept {
        if (!attached()) {
            return ErrorCode::SUCCESS;
        }
        ErrorCode first = ErrorCode::SUCCESS;
        for (auto& child : children) {
            const auto current = apply_layout(child);
            if (first == ErrorCode::SUCCESS && current != ErrorCode::SUCCESS) {
                first = current;
            }
        }
        return first;
    }

    ErrorCode Panel::Impl::attach_pending() noexcept {
        std::size_t attached_count = 0;
        for (auto& child : children) {
            const auto status = owner.attach_child(*child.control);
            if (status != ErrorCode::SUCCESS) {
                for (std::size_t index = 0; index < attached_count; ++index) {
                    bool attached = false;
                    if (children[index].control->is_attached(attached) ==
                            ErrorCode::SUCCESS &&
                        attached) {
                        (void)owner.detach_child(*children[index].control);
                    }
                }
                return status;
            }
            const auto layout_status = apply_layout(child);
            if (layout_status != ErrorCode::SUCCESS) {
                (void)owner.detach_child(*child.control);
                for (std::size_t index = 0; index < attached_count; ++index) {
                    bool attached = false;
                    if (children[index].control->is_attached(attached) ==
                            ErrorCode::SUCCESS &&
                        attached) {
                        (void)owner.detach_child(*children[index].control);
                    }
                }
                return layout_status;
            }
            ++attached_count;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

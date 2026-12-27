// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <mutex>
#include <new>
#include <typeinfo>
#include <unordered_map>

#include "panel_impl.hpp"

namespace view_ferry {
    namespace {
        // A pending child cannot be observed through the native attachment
        // tree. Reserve its parent before taking another backend mutex.
        struct ChildRegistry {
            std::mutex mutex;
            std::unordered_map<const Control*, const Control*> parents;

            ErrorCode add(Control& parent, Control& child) noexcept {
                std::lock_guard<std::mutex> lock(mutex);
                if (parents.count(&child)) {
                    return ErrorCode::INVALID_STATE;
                }
                for (const Control* node = &parent; node != nullptr;) {
                    if (node == &child) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                    const auto found = parents.find(node);
                    node = found == parents.end() ? nullptr : found->second;
                }
                try {
                    parents.emplace(&child, &parent);
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                return ErrorCode::SUCCESS;
            }

            void erase(const Control* child) noexcept {
                std::lock_guard<std::mutex> lock(mutex);
                parents.erase(child);
            }
        };

        ChildRegistry& registry() noexcept {
            static ChildRegistry value;
            return value;
        }

        struct Activity {
            explicit Activity(bool& busy) noexcept : busy(busy) { busy = true; }
            ~Activity() noexcept { busy = false; }
            bool& busy;
        };

        bool valid_layout(const PanelFlowLayout& value) noexcept {
            return (value.mode == PanelLayoutMode::CONSTRAINTS ||
                    value.mode == PanelLayoutMode::ROW ||
                    value.mode == PanelLayoutMode::COLUMN ||
                    value.mode == PanelLayoutMode::GRID) &&
                   value.padding.left >= 0 && value.padding.right >= 0 &&
                   value.padding.top >= 0 && value.padding.bottom >= 0 &&
                   value.gap >= -1 && value.columns != 0 &&
                   value.collapse_below >= 0;
        }
    }  // namespace

    struct Panel::Impl::ChildRequest final : control_detail::ExtensionRequest {
        enum class Kind {
            ADD,
            REMOVE,
            SET_LAYOUT,
            CLEAR_LAYOUT,
            COUNT,
            RELAYOUT,
            SET_FLOW
        };

        ChildRequest(Impl& state, Kind kind) noexcept
            : state(state), kind(kind) {}

        Impl& state;
        Kind kind;
        Control* child = nullptr;
        LayoutConstraints constraints;
        PanelFlowLayout flow;
        std::size_t count = 0;

        ErrorCode apply() noexcept override {
            if (state.busy) {
                return ErrorCode::INVALID_STATE;
            }
            Activity active(state.busy);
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
                    count = state.children.size();
                    return ErrorCode::SUCCESS;
                case Kind::RELAYOUT:
                    return state.relayout();
                case Kind::SET_FLOW:
                    return state.set_flow_layout(flow);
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

    Panel::Impl::Impl(Panel& owner, control_detail::Backend& host) noexcept
        : owner(owner), host(host) {
        // Keep the registry alive until all static-duration panels are gone.
        (void)registry();
    }

    Panel::Impl::~Impl() noexcept { clear_children(); }

    ErrorCode Panel::on_create() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        // A derived Panel can implement custom drawing.
        impl_->host.background_only = typeid(*this) == typeid(Panel);
#ifdef VIEW_FERRY_X11
        impl_->host.native_paint =
            impl_->host.background_only ? &Impl::paint : nullptr;
#endif
        return ErrorCode::SUCCESS;
    }

    ErrorCode Panel::on_measure(int available_width,
                                ControlSize& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (impl_->busy) {
            return ErrorCode::INVALID_STATE;
        }
        Activity active(impl_->busy);
        return impl_->measure(available_width, result);
    }

    ErrorCode Panel::on_layout() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (impl_->busy) {
            return ErrorCode::SUCCESS;
        }
        Activity active(impl_->busy);
        return impl_->relayout();
    }

    ErrorCode Panel::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Activity active(impl_->busy);
        return impl_->attach_pending();
    }

    void Panel::on_destroy() noexcept {
        if (impl_) {
            impl_->clear_children();
        }
    }

    ErrorCode Panel::set_flow_layout(const PanelFlowLayout& value) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ChildRequest request(*impl_, Impl::ChildRequest::Kind::SET_FLOW);
        request.flow = value;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Panel::add_child(Control& child,
                               const LayoutConstraints& constraints) noexcept {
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
        Impl::ChildRequest request(*impl_,
                                   Impl::ChildRequest::Kind::SET_LAYOUT);
        request.child = &child;
        request.constraints = constraints;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Panel::clear_child_layout(Control& child) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ChildRequest request(*impl_,
                                   Impl::ChildRequest::Kind::CLEAR_LAYOUT);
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
        for (auto& entry : children) {
            if (entry.control == &child) {
                return &entry;
            }
        }
        return nullptr;
    }

    ErrorCode Panel::Impl::set_flow_layout(
        const PanelFlowLayout& value) noexcept {
        if (!valid_layout(value)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto old = flow;
        flow = value;
        const auto status = relayout();
        if (status != ErrorCode::SUCCESS) {
            flow = old;
            (void)relayout();
        } else {
            host.request_layout();
        }
        return status;
    }

    ErrorCode Panel::Impl::add_child(
        Control& child, const LayoutConstraints& constraints) noexcept {
        if (layout_validate(constraints) != ErrorCode::SUCCESS) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        auto status = registry().add(owner, child);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        bool is_attached = false;
        status = child.is_attached(is_attached);
        if (status != ErrorCode::SUCCESS || is_attached) {
            registry().erase(&child);
            return is_attached ? ErrorCode::INVALID_STATE : status;
        }
        try {
            children.emplace_back(child, constraints);
        } catch (...) {
            registry().erase(&child);
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!attached()) {
            return ErrorCode::SUCCESS;
        }
        status = owner.attach_child(child);
        if (status == ErrorCode::SUCCESS) {
            status = relayout();
            if (status != ErrorCode::SUCCESS &&
                owner.detach_child(child) != ErrorCode::SUCCESS) {
                return ErrorCode::DESTRUCTION_FAILED;
            }
        }
        if (status != ErrorCode::SUCCESS) {
            children.pop_back();
            registry().erase(&child);
            (void)relayout();
        } else {
            host.request_layout();
        }
        return status;
    }

    ErrorCode Panel::Impl::remove_child(Control& child) noexcept {
        const auto entry = std::find_if(
            children.begin(), children.end(),
            [&child](const Child& value) { return value.control == &child; });
        if (entry == children.end()) {
            return ErrorCode::INVALID_STATE;
        }
        if (attached()) {
            Control* current_parent = nullptr;
            auto status = child.parent(current_parent);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            if (current_parent == &owner) {
                status = owner.detach_child(child);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
            }
        }
        children.erase(entry);
        registry().erase(&child);
        const auto status = relayout();
        host.request_layout();
        return status;
    }

    ErrorCode Panel::Impl::set_child_layout(
        Control& child, const LayoutConstraints& constraints) noexcept {
        auto* entry = find_child(child);
        if (!entry) {
            return ErrorCode::INVALID_STATE;
        }
        if (layout_validate(constraints) != ErrorCode::SUCCESS) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto old = *entry;
        entry->constraints = constraints;
        entry->has_layout = true;
        const auto status = relayout();
        if (status != ErrorCode::SUCCESS) {
            *entry = old;
            (void)relayout();
        } else {
            host.request_layout();
        }
        return status;
    }

    ErrorCode Panel::Impl::clear_child_layout(Control& child) noexcept {
        auto* entry = find_child(child);
        if (!entry) {
            return ErrorCode::INVALID_STATE;
        }
        entry->has_layout = false;
        entry->constraints = LayoutConstraints();
        const auto status = relayout();
        host.request_layout();
        return status;
    }

    void Panel::Impl::clear_children() noexcept {
        for (const auto& child : children) {
            registry().erase(child.control);
        }
        children.clear();
    }

    ErrorCode Panel::Impl::relayout() noexcept {
        if (!attached()) {
            return ErrorCode::SUCCESS;
        }
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        control_detail::Host::LayoutScope scope(*host.owner);
#endif
        ControlSize ignored;
        return layout(host.size, true, ignored);
    }

    ErrorCode Panel::Impl::measure(int available_width,
                                   ControlSize& result) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (host.owner) {
            control_detail::Host::LayoutScope scope(*host.owner);
            return layout({available_width, 0}, false, result);
        }
#endif
        return layout({available_width, 0}, false, result);
    }

    ErrorCode Panel::Impl::attach_pending() noexcept {
        std::size_t attached_count = 0;
        ErrorCode status = ErrorCode::SUCCESS;
        for (auto& child : children) {
            status = owner.attach_child(*child.control);
            if (status != ErrorCode::SUCCESS) {
                break;
            }
            ++attached_count;
        }
        if (status == ErrorCode::SUCCESS) {
            status = relayout();
        }
        if (status != ErrorCode::SUCCESS) {
            while (attached_count != 0) {
                --attached_count;
                (void)owner.detach_child(*children[attached_count].control);
            }
        }
        return status;
    }
}  // namespace view_ferry

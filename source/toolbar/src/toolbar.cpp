// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "control_layout.hpp"
#include "toolbar_impl.hpp"

namespace view_ferry {
    struct Toolbar::Impl::ItemRequest final
        : control_detail::ExtensionRequest {
        enum class Kind { ADD, REMOVE, SET_LAYOUT, COUNT, RELAYOUT };

        ItemRequest(Impl& state, Kind kind) noexcept
            : state(state), kind(kind) {}

        Impl& state;
        Kind kind;
        Control* item = nullptr;
        LayoutConstraints constraints;
        std::size_t count = 0;

        ErrorCode apply() noexcept override {
            switch (kind) {
                case Kind::ADD:
                    return state.add_item(*item, constraints);
                case Kind::REMOVE:
                    return state.remove_item(*item);
                case Kind::SET_LAYOUT:
                    return state.set_item_layout(*item, constraints);
                case Kind::COUNT:
                    return state.item_count(count);
                case Kind::RELAYOUT:
                    return state.relayout();
            }
            return ErrorCode::INVALID_STATE;
        }
    };

    Toolbar::Toolbar() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            if (impl_) {
                host->native_paint = &Impl::paint;
            }
#endif
        }
    }

    Toolbar::~Toolbar() noexcept { delete impl_; }

    ErrorCode Toolbar::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode Toolbar::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto result = impl_->attach_pending();
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        try {
            return impl_->host.publish_property("item_count",
                                                std::to_string(impl_->items.size()));
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode Toolbar::on_layout() noexcept {
        return impl_ ? impl_->relayout() : ErrorCode::OUT_OF_MEMORY;
    }

    void Toolbar::on_destroy() noexcept {
        if (impl_) {
            impl_->items.clear();
        }
    }

    ErrorCode Toolbar::add_item(
        Control& item, const LayoutConstraints& constraints) noexcept {
        if (!impl_ || &item == this) {
            return &item == this ? ErrorCode::INVALID_ARGUMENT
                                 : ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemRequest request(*impl_, Impl::ItemRequest::Kind::ADD);
        request.item = &item;
        request.constraints = constraints;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Toolbar::remove_item(Control& item) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemRequest request(*impl_, Impl::ItemRequest::Kind::REMOVE);
        request.item = &item;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Toolbar::set_item_layout(
        Control& item, const LayoutConstraints& constraints) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemRequest request(*impl_, Impl::ItemRequest::Kind::SET_LAYOUT);
        request.item = &item;
        request.constraints = constraints;
        return control_detail::Backend::run(&impl_->host, request);
    }

    ErrorCode Toolbar::item_count(std::size_t& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemRequest request(*impl_, Impl::ItemRequest::Kind::COUNT);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.count;
        }
        return status;
    }

    ErrorCode Toolbar::relayout() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ItemRequest request(*impl_, Impl::ItemRequest::Kind::RELAYOUT);
        return control_detail::Backend::run(&impl_->host, request);
    }

    Toolbar::Impl::Item* Toolbar::Impl::find_item(Control& item) noexcept {
        for (auto& value : items) {
            if (value.control == &item) {
                return &value;
            }
        }
        return nullptr;
    }

    ErrorCode Toolbar::Impl::apply_layout(Item& item) noexcept {
        if (!item.has_layout) {
            return ErrorCode::SUCCESS;
        }
        bool attached_item = false;
        auto status = item.control->is_attached(attached_item);
        if (status != ErrorCode::SUCCESS || !attached_item) {
            return status == ErrorCode::SUCCESS ? ErrorCode::INVALID_STATE : status;
        }
        ControlSize toolbar_size = {};
        status = owner.size(toolbar_size);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        LayoutRect parent;
        parent.width = toolbar_size.width;
        parent.height = toolbar_size.height;
        LayoutRect resolved = {};
        status = control_detail::resolve_child(*item.control, parent,
                                               item.constraints, resolved);
        if (status != ErrorCode::SUCCESS || resolved.width <= 0 ||
            resolved.height <= 0) {
            return status == ErrorCode::SUCCESS ? ErrorCode::INVALID_ARGUMENT : status;
        }
        status = item.control->set_size({resolved.width, resolved.height});
        return status == ErrorCode::SUCCESS
                   ? item.control->set_position({resolved.x, resolved.y})
                   : status;
    }

    ErrorCode Toolbar::Impl::add_item(
        Control& item, const LayoutConstraints& constraints) noexcept {
        if (find_item(item)) {
            return ErrorCode::INVALID_STATE;
        }
        bool attached_item = false;
        auto status = item.is_attached(attached_item);
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        if (attached_item) {
            return ErrorCode::INVALID_STATE;
        }
        try {
            Item record;
            record.control = &item;
            record.constraints = constraints;
            items.push_back(record);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!attached()) {
            return ErrorCode::SUCCESS;
        }
        status = owner.attach_child(item);
        if (status == ErrorCode::SUCCESS) {
            status = apply_layout(items.back());
        }
        if (status != ErrorCode::SUCCESS) {
            bool now_attached = false;
            if (item.is_attached(now_attached) == ErrorCode::SUCCESS &&
                now_attached) {
                (void)owner.detach_child(item);
            }
            items.pop_back();
        }
        return status;
    }

    ErrorCode Toolbar::Impl::remove_item(Control& item) noexcept {
        auto* found = find_item(item);
        if (!found) {
            return ErrorCode::INVALID_STATE;
        }
        if (attached()) {
            bool item_attached = false;
            auto status = item.is_attached(item_attached);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            if (item_attached) {
                status = owner.detach_child(item);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
            }
        }
        items.erase(std::remove_if(items.begin(), items.end(),
                                   [&item](const Item& value) {
                                       return value.control == &item;
                                   }),
                    items.end());
        try {
            return host.publish_property("item_count",
                                         std::to_string(items.size()));
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode Toolbar::Impl::set_item_layout(
        Control& item, const LayoutConstraints& constraints) noexcept {
        auto* found = find_item(item);
        if (!found) {
            return ErrorCode::INVALID_STATE;
        }
        found->constraints = constraints;
        found->has_layout = true;
        return attached() ? apply_layout(*found) : ErrorCode::SUCCESS;
    }

    ErrorCode Toolbar::Impl::item_count(std::size_t& result) const noexcept {
        result = items.size();
        return ErrorCode::SUCCESS;
    }

    ErrorCode Toolbar::Impl::relayout() noexcept {
        if (!attached()) {
            return ErrorCode::SUCCESS;
        }
        ErrorCode first = ErrorCode::SUCCESS;
        for (auto& item : items) {
            const auto current = apply_layout(item);
            if (first == ErrorCode::SUCCESS && current != ErrorCode::SUCCESS) {
                first = current;
            }
        }
        return first;
    }

    ErrorCode Toolbar::Impl::attach_pending() noexcept {
        std::size_t attached_count = 0;
        for (auto& item : items) {
            const auto status = owner.attach_child(*item.control);
            if (status != ErrorCode::SUCCESS) {
                for (std::size_t index = 0; index < attached_count; ++index) {
                    (void)owner.detach_child(*items[index].control);
                }
                return status;
            }
            const auto layout_status = apply_layout(item);
            if (layout_status != ErrorCode::SUCCESS) {
                (void)owner.detach_child(*item.control);
                for (std::size_t index = 0; index < attached_count; ++index) {
                    (void)owner.detach_child(*items[index].control);
                }
                return layout_status;
            }
            ++attached_count;
        }
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

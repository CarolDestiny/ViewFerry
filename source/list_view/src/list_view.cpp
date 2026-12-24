// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>
#include <string>
#include <utility>

#include "list_view_impl.hpp"

namespace view_ferry {
    constexpr std::size_t ListView::NO_SELECTION;

    namespace {
        template <class Integer>
        ErrorCode publish_number(control_detail::Backend& host,
                                 const char* name, Integer value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        std::size_t retained_selection(const std::vector<ModelItem>& items,
                                       const ModelItem& selected,
                                       std::size_t previous_index) noexcept {
            if (selected.key.empty()) {
                return previous_index < items.size() &&
                               items[previous_index].key.empty() &&
                               items[previous_index].enabled
                           ? previous_index
                           : ListView::NO_SELECTION;
            }
            if (previous_index < items.size() &&
                items[previous_index].key == selected.key) {
                return items[previous_index].enabled ? previous_index
                                                     : ListView::NO_SELECTION;
            }
            const auto match = std::find_if(items.begin(), items.end(),
                                            [&](const ModelItem& item) {
                                                return item.key == selected.key;
                                            });
            if (match == items.end() || !match->enabled) {
                return ListView::NO_SELECTION;
            }
            return static_cast<std::size_t>(match - items.begin());
        }
    }  // namespace

    ErrorCode ListView::Impl::reload(bool force, bool publish) noexcept {
        bool dirty = false;
        {
            std::lock_guard<std::mutex> lock(notification_mutex_);
            dirty = needs_reload_;
            // Notifications received during the read can request another pass.
            needs_reload_ = false;
        }
        if (model && (force || dirty || revision != model->revision())) {
            std::vector<ModelItem> next;
            ModelRevision next_revision = 0;
            const auto status = model->snapshot(next, next_revision);
            if (status != ErrorCode::SUCCESS) {
                std::lock_guard<std::mutex> lock(notification_mutex_);
                needs_reload_ = true;
                return status;
            }
            if (current != ListView::NO_SELECTION) {
                current = retained_selection(next, items[current], current);
            }
            items.swap(next);
            revision = next_revision;
            keep_selection_visible(host.size.height);
            refresh_native();
            publish = true;
        }
        return publish ? publish_state() : ErrorCode::SUCCESS;
    }

#ifndef _WIN32
    void ListView::Impl::on_model_change(const ModelChange&) noexcept {
        std::lock_guard<std::mutex> lock(notification_mutex_);
        needs_reload_ = true;
    }
#endif

    ErrorCode ListView::Impl::set_model(ItemModel* value) noexcept {
        if (value == model) {
            return reload(true);
        }
        (void)subscription.reset();
        model = nullptr;
        items.clear();
        current = ListView::NO_SELECTION;
        first_visible = 0;
        revision = 0;
        if (value) {
            auto status = value->subscribe(*this, subscription);
            if (status == ErrorCode::SUCCESS) {
                model = value;
                status = reload(true);
            }
            if (status != ErrorCode::SUCCESS) {
                (void)subscription.reset();
                model = nullptr;
                items.clear();
                revision = 0;
                refresh_native();
                (void)publish_state();
                return status;
            }
            return ErrorCode::SUCCESS;
        }
        refresh_native();
        return publish_state();
    }

    ErrorCode ListView::Impl::set_index(std::size_t index) noexcept {
        if (index != ListView::NO_SELECTION &&
            (index >= items.size() || !items[index].enabled)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (current == index) {
            return ErrorCode::SUCCESS;
        }
        current = index;
        keep_selection_visible(host.size.height);
        refresh_native();
        return publish_state();
    }

    ErrorCode ListView::Impl::selected(ModelItem& result) const noexcept {
        if (current == ListView::NO_SELECTION) {
            return ErrorCode::INVALID_STATE;
        }
        try {
            result = items[current];
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode ListView::Impl::publish_state() noexcept {
        auto status = publish_number(host, "item_count", items.size());
        if (status == ErrorCode::SUCCESS) {
            status = publish_number(host, "current_index", current);
        }
        if (status == ErrorCode::SUCCESS) {
            status = publish_number(host, "model_revision", revision);
        }
        return status;
    }

    void ListView::Impl::refresh_native() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#endif
    }

    void ListView::Impl::keep_selection_visible(int height) noexcept {
        if (first_visible >= items.size()) {
            first_visible = 0;
        }
        if (current == ListView::NO_SELECTION) {
            return;
        }
        const auto visible =
            static_cast<std::size_t>(std::max(1, height / row_height()));
        if (current < first_visible) {
            first_visible = current;
        } else if (current - first_visible >= visible) {
            first_visible = current - visible + 1;
        }
    }

    struct ListView::Impl::ModelRequest final
        : control_detail::ExtensionRequest {
        enum class Kind {
            SET_MODEL,
            REFRESH,
            HAS_MODEL,
            COUNT,
            INDEX,
            SELECT,
            ITEM,
            REVISION
        };
        ModelRequest(Impl& state, Kind kind) noexcept
            : state(state), kind(kind) {}
        Impl& state;
        Kind kind;
        ItemModel* model = nullptr;
        ModelItem* item = nullptr;
        bool flag = false;
        std::size_t index = 0;
        ModelRevision revision = 0;

        ErrorCode apply() noexcept override {
            switch (kind) {
                case Kind::SET_MODEL:
                    return state.set_model(model);
                case Kind::REFRESH:
                    return state.reload(true);
                case Kind::HAS_MODEL:
                    flag = state.model != nullptr;
                    return ErrorCode::SUCCESS;
                default:
                    break;
            }
            const auto status = state.reload(false);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            switch (kind) {
                case Kind::COUNT:
                    index = state.items.size();
                    break;
                case Kind::INDEX:
                    index = state.current;
                    break;
                case Kind::SELECT:
                    return state.set_index(index);
                case Kind::ITEM:
                    return state.selected(*item);
                case Kind::REVISION:
                    revision = state.revision;
                    break;
                default:
                    return ErrorCode::INVALID_STATE;
            }
            return ErrorCode::SUCCESS;
        }
    };

    ListView::ListView() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
            if (impl_) {
                host->native_paint = &Impl::paint;
            }
#endif
        }
    }

    ListView::~ListView() noexcept {
        if (impl_) {
            // Close the observer before its virtual destructor starts.
            (void)impl_->subscription.reset();
            delete impl_;
        }
    }

    ErrorCode ListView::on_create() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#ifdef _WIN32
        return impl_->attach_notifications();
#else
        return ErrorCode::SUCCESS;
#endif
    }
    ErrorCode ListView::on_observation_attached() noexcept {
        return impl_ ? impl_->reload(false, true) : ErrorCode::OUT_OF_MEMORY;
    }
    void ListView::on_destroy() noexcept {
#ifdef _WIN32
        if (impl_) {
            impl_->detach_notifications();
        }
#endif
    }

    ErrorCode ListView::set_model(ItemModel* model) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::SET_MODEL);
        request.model = model;
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode ListView::has_model(bool& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::HAS_MODEL);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.flag;
        }
        return status;
    }
    ErrorCode ListView::refresh() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::REFRESH);
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode ListView::item_count(std::size_t& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::COUNT);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.index;
        }
        return status;
    }
    ErrorCode ListView::model_revision(ModelRevision& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::REVISION);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.revision;
        }
        return status;
    }
    ErrorCode ListView::set_current_index(std::size_t index) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::SELECT);
        request.index = index;
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode ListView::current_index(std::size_t& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::INDEX);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.index;
        }
        return status;
    }
    ErrorCode ListView::selected_item(ModelItem& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::ITEM);
        request.item = &result;
        return control_detail::Backend::run(&impl_->host, request);
    }

    void ListView::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (!impl_ || !impl_->host.accepts_input() ||
            impl_->reload(false) != ErrorCode::SUCCESS) {
            return;
        }
        const auto count = impl_->items.size();
        const auto current = impl_->current;
        if (event.key == VK_DOWN || event.key == VK_HOME) {
            const auto start = event.key == VK_HOME || current == NO_SELECTION
                                   ? 0
                                   : current + 1;
            for (auto index = start; index < count; ++index) {
                if (impl_->items[index].enabled) {
                    (void)impl_->set_index(index);
                    break;
                }
            }
        } else if (event.key == VK_UP || event.key == VK_END) {
            auto index = event.key == VK_END || current == NO_SELECTION
                             ? count
                             : current;
            while (index != 0) {
                if (impl_->items[--index].enabled) {
                    (void)impl_->set_index(index);
                    break;
                }
            }
        }
#else
        (void)event;
#endif
    }

    void ListView::on_mouse_down(const MouseEvent& event) noexcept {
#ifdef _WIN32
        if (!impl_ || event.button != MouseButton::LEFT ||
            !impl_->host.accepts_input() ||
            !impl_->host.contains(event.position) ||
            impl_->reload(false) != ErrorCode::SUCCESS) {
            return;
        }
        SetFocus(impl_->host.window);
        const auto index =
            impl_->first_visible +
            static_cast<std::size_t>(event.position.y / impl_->row_height());
        if (index < impl_->items.size()) {
            (void)impl_->set_index(index);
        }
#else
        (void)event;
#endif
    }
}  // namespace view_ferry

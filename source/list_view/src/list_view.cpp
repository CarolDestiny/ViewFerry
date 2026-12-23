// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>
#include <string>

#include "list_view_impl.hpp"

namespace view_ferry {
    namespace {
        ErrorCode publish_number(control_detail::Backend& host,
                                 const char* name, std::size_t value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    }

    ListView::Impl::~Impl() noexcept {
        ModelSubscription old;
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
            model = nullptr;
            old = std::move(subscription);
        }
        (void)old.reset();
        std::unique_lock<std::mutex> lock(mutex);
        callbacks_done.wait(lock, [this] { return callbacks == 0; });
    }

    ErrorCode ListView::Impl::reload() noexcept {
        ItemModel* current_model = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex);
            current_model = model;
        }
        if (!current_model) {
            std::lock_guard<std::mutex> lock(mutex);
            items.clear();
            current = ListView::NO_SELECTION;
            revision = 0;
            return ErrorCode::SUCCESS;
        }
        std::size_t count = 0;
        auto status = current_model->item_count(count);
        if (status != ErrorCode::SUCCESS) return status;
        std::vector<ModelItem> next;
        try {
            next.reserve(count);
            for (std::size_t index = 0; index < count; ++index) {
                ModelItem item;
                status = current_model->item(index, item);
                if (status != ErrorCode::SUCCESS) return status;
                next.push_back(item);
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        const auto next_revision = current_model->revision();
        {
            std::lock_guard<std::mutex> lock(mutex);
            items.swap(next);
            revision = next_revision;
            if (current >= items.size()) {
                current = items.empty() ? ListView::NO_SELECTION : 0;
            }
        }
        return ErrorCode::SUCCESS;
    }

    void ListView::Impl::on_model_change(const ModelChange&) noexcept {
        ItemModel* current_model = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (stopping || !model) return;
            ++callbacks;
            current_model = model;
        }
        (void)current_model;
        (void)reload();
        (void)owner.invalidate();
        {
            std::lock_guard<std::mutex> lock(mutex);
            --callbacks;
        }
        callbacks_done.notify_all();
    }

    ErrorCode ListView::Impl::set_model(ItemModel* value) noexcept {
        ModelSubscription old;
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
            model = nullptr;
            old = std::move(subscription);
        }
        (void)old.reset();
        {
            std::unique_lock<std::mutex> lock(mutex);
            callbacks_done.wait(lock, [this] { return callbacks == 0; });
            stopping = false;
            model = value;
            items.clear();
            current = ListView::NO_SELECTION;
            revision = 0;
        }
        if (!value) return publish_state();
        auto status = value->subscribe(*this, subscription);
        if (status != ErrorCode::SUCCESS) {
            std::lock_guard<std::mutex> lock(mutex);
            model = nullptr;
            return status;
        }
        status = reload();
        if (status != ErrorCode::SUCCESS) {
            ModelSubscription failed;
            {
                std::lock_guard<std::mutex> lock(mutex);
                model = nullptr;
                stopping = true;
                failed = std::move(subscription);
            }
            (void)failed.reset();
            std::lock_guard<std::mutex> lock(mutex);
            stopping = false;
            return status;
        }
        return publish_state();
    }

    ErrorCode ListView::Impl::set_index(std::size_t index) noexcept {
        std::lock_guard<std::mutex> lock(mutex);
        if (index != ListView::NO_SELECTION && index >= items.size()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        current = index;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ListView::Impl::selected(ModelItem& result) const noexcept {
        std::lock_guard<std::mutex> lock(mutex);
        if (current == ListView::NO_SELECTION || current >= items.size()) {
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
        std::size_t count = 0;
        std::size_t index = ListView::NO_SELECTION;
        {
            std::lock_guard<std::mutex> lock(mutex);
            count = items.size();
            index = current;
        }
        const auto first = publish_number(host, "item_count", count);
        return first == ErrorCode::SUCCESS
                   ? publish_number(host, "current_index", index)
                   : first;
    }

    void ListView::Impl::refresh_native() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#endif
    }

    struct ListView::Impl::ModelRequest final
        : control_detail::ExtensionRequest {
        enum class Kind { SET_MODEL, REFRESH, HAS_MODEL, COUNT };
        ModelRequest(Impl& state, Kind kind) noexcept : state(state), kind(kind) {}
        Impl& state;
        Kind kind;
        ItemModel* model = nullptr;
        bool flag = false;
        std::size_t count = 0;
        ErrorCode apply() noexcept override {
            switch (kind) {
                case Kind::SET_MODEL: return state.set_model(model);
                case Kind::REFRESH: {
                    const auto status = state.reload();
                    if (status != ErrorCode::SUCCESS) return status;
                    state.refresh_native();
                    return state.publish_state();
                }
                case Kind::HAS_MODEL: {
                    std::lock_guard<std::mutex> lock(state.mutex);
                    flag = state.model != nullptr;
                    return ErrorCode::SUCCESS;
                }
                case Kind::COUNT: {
                    std::lock_guard<std::mutex> lock(state.mutex);
                    count = state.items.size();
                    return ErrorCode::SUCCESS;
                }
            }
            return ErrorCode::INVALID_STATE;
        }
    };

    struct ListView::Impl::IndexRequest final
        : control_detail::ExtensionRequest {
        explicit IndexRequest(Impl& state) noexcept : state(state) {}
        Impl& state;
        std::size_t index = ListView::NO_SELECTION;
        ErrorCode apply() noexcept override {
            const auto status = state.set_index(index);
            if (status != ErrorCode::SUCCESS) return status;
            state.refresh_native();
            return state.publish_state();
        }
    };

    ListView::ListView() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
#ifdef _WIN32
            if (impl_) host->native_paint = &Impl::paint;
#endif
        }
    }

    ListView::~ListView() noexcept { delete impl_; }
    ErrorCode ListView::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }
    ErrorCode ListView::on_observation_attached() noexcept {
        return impl_ ? impl_->publish_state() : ErrorCode::OUT_OF_MEMORY;
    }
    void ListView::on_destroy() noexcept { (void)impl_; }

    ErrorCode ListView::set_model(ItemModel* model) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::SET_MODEL);
        request.model = model;
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode ListView::has_model(bool& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::HAS_MODEL);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.flag;
        return status;
    }
    ErrorCode ListView::refresh() noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::REFRESH);
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode ListView::item_count(std::size_t& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::COUNT);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.count;
        return status;
    }
    ErrorCode ListView::set_current_index(std::size_t index) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::IndexRequest request(*impl_);
        request.index = index;
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode ListView::current_index(std::size_t& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        std::lock_guard<std::mutex> lock(impl_->mutex);
        result = impl_->current;
        return ErrorCode::SUCCESS;
    }
    ErrorCode ListView::selected_item(ModelItem& result) const noexcept {
        return impl_ ? impl_->selected(result) : ErrorCode::OUT_OF_MEMORY;
    }
    void ListView::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (event.repeat) return;
        std::size_t current = ListView::NO_SELECTION;
        std::size_t count = 0;
        if (current_index(current) != ErrorCode::SUCCESS ||
            item_count(count) != ErrorCode::SUCCESS || count == 0) return;
        if (event.key == VK_DOWN) {
            const auto next = current == NO_SELECTION ? 0 : std::min(current + 1, count - 1);
            (void)set_current_index(next);
        } else if (event.key == VK_UP && current != NO_SELECTION) {
            (void)set_current_index(current == 0 ? 0 : current - 1);
        }
#else
        (void)event;
#endif
    }
}  // namespace view_ferry

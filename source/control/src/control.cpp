// SPDX-License-Identifier: Apache-2.0

#include <cassert>
#include <new>

#include "control_backend.hpp"

namespace view_ferry {
    using namespace control_detail;

    Control::Control() noexcept : backend_(new (std::nothrow) Backend(*this)) {}
    Control::~Control() noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        // The owner must finish detachment before derived destruction starts.
        assert(!backend_ || !backend_->owner);
#endif
        delete backend_;
    }

    ErrorCode Backend::run(Backend* backend, Request& request) noexcept {
        if (!backend) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::unique_lock<std::mutex> lock(backend->mutex);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (backend->owner) {
            request.generation = backend->generation;
            return backend->owner->submit(*backend, request, lock);
        }
#endif
        return (backend->*request.handler)(request);
    }

    ErrorCode Backend::run_extension(Request& request) noexcept {
        return static_cast<ExtensionRequest&>(request).apply();
    }

    ErrorCode Backend::publish_property(const char* name,
                                        const std::string& value) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!owner) {
            return ErrorCode::SUCCESS;
        }
        try {
            return owner->publish_property(*this, name, value);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#else
        (void)name;
        (void)value;
        return ErrorCode::SUCCESS;
#endif
    }

    ErrorCode Backend::notify_observation_attached() noexcept {
        return control.on_observation_attached();
    }

    ErrorCode Backend::publish_action(const char* action) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!owner) {
            return ErrorCode::SUCCESS;
        }
        try {
            return owner->publish_action(*this, action);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#else
        (void)action;
        return ErrorCode::SUCCESS;
#endif
    }

    ErrorCode Control::is_attached(bool& attached) const noexcept {
        Request request(&Backend::query_attachment);
        const auto result = Backend::run(backend_, request);
        if (result == ErrorCode::SUCCESS) {
            attached = request.flag;
        }
        return result;
    }

    ErrorCode Control::parent(Control*& result) const noexcept {
        Request request(&Backend::query_parent);
        const auto status = Backend::run(backend_, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.backend ? &request.backend->control : nullptr;
        }
        return status;
    }

    ErrorCode Control::child_count(std::size_t& result) const noexcept {
        Request request(&Backend::query_child_count);
        const auto status = Backend::run(backend_, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.count;
        }
        return status;
    }

    ErrorCode Control::attach_child(Control& child) noexcept {
        auto* child_backend = Backend::get(child);
        if (!backend_ || !child_backend) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!backend_->owner) {
            return ErrorCode::INVALID_STATE;
        }
        return backend_->owner->attach_child(*backend_, *child_backend);
#else
        return ErrorCode::INVALID_STATE;
#endif
    }

    ErrorCode Control::detach_child(Control& child) noexcept {
        auto* child_backend = Backend::get(child);
        if (!backend_ || !child_backend) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!backend_->owner) {
            return ErrorCode::INVALID_STATE;
        }
        return backend_->owner->detach_child(*backend_, *child_backend);
#else
        return ErrorCode::INVALID_STATE;
#endif
    }

    const char* Control::observation_type() const noexcept {
        const char* type = on_observation_type();
        return type && type[0] != '\0' ? type : "control";
    }

    ErrorCode Backend::query_attachment(Request& request) noexcept {
#ifdef _WIN32
        request.flag = window != nullptr;
#elif defined(VIEW_FERRY_X11)
        request.flag = owner != nullptr;
#else
        request.flag = false;
#endif
        return ErrorCode::SUCCESS;
    }

    ErrorCode Backend::query_parent(Request& request) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        request.backend = parent;
#else
        request.backend = nullptr;
#endif
        return ErrorCode::SUCCESS;
    }

    ErrorCode Backend::query_child_count(Request& request) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (owner) {
            return owner->child_count(*this, request.count);
        }
#endif
        request.count = 0;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

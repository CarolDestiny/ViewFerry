// SPDX-License-Identifier: Apache-2.0

#include <cassert>
#include <new>

#include "control_backend.hpp"

namespace view_ferry {
    using namespace control_detail;

    Control::Control() noexcept : backend_(new (std::nothrow) Backend(*this)) {}
    Control::~Control() noexcept {
#ifdef _WIN32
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
#ifdef _WIN32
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
#ifdef _WIN32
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
#ifdef _WIN32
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

    const char* Control::observation_type() const noexcept {
        const char* type = on_observation_type();
        return type && type[0] != '\0' ? type : "control";
    }

    ErrorCode Backend::query_attachment(Request& request) noexcept {
#ifdef _WIN32
        request.flag = window != nullptr;
#else
        request.flag = false;
#endif
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

// SPDX-License-Identifier: Apache-2.0

#include "control_backend.hpp"

namespace view_ferry {
    using namespace control_detail;

    ErrorCode Control::set_position(const ControlPosition& value) noexcept {
        Request request(&Backend::set_position);
        request.position = value;
        return Backend::run(backend_, request);
    }

    ErrorCode Control::position(ControlPosition& value) const noexcept {
        Request request(&Backend::query_position);
        const auto result = Backend::run(backend_, request);
        if (result == ErrorCode::SUCCESS) {
            value = request.position;
        }
        return result;
    }

    ErrorCode Backend::set_position(Request& request) noexcept {
#ifdef _WIN32
        if (window &&
            !SetWindowPos(window, nullptr, request.position.x,
                          request.position.y, 0, 0,
                          SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER)) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
#endif
        position = request.position;
        return ErrorCode::SUCCESS;
    }

    ErrorCode Backend::query_position(Request& request) noexcept {
        request.position = position;
        return ErrorCode::SUCCESS;
    }

    ErrorCode Control::set_size(const ControlSize& value) noexcept {
        Request request(&Backend::set_size);
        request.size = value;
        return Backend::run(backend_, request);
    }

    ErrorCode Control::size(ControlSize& value) const noexcept {
        Request request(&Backend::query_size);
        const auto result = Backend::run(backend_, request);
        if (result == ErrorCode::SUCCESS) {
            value = request.size;
        }
        return result;
    }

    ErrorCode Backend::set_size(Request& request) noexcept {
        if (request.size.width <= 0 || request.size.height <= 0) {
            return ErrorCode::INVALID_ARGUMENT;
        }
#ifdef _WIN32
        if (window &&
            !SetWindowPos(window, nullptr, 0, 0, request.size.width,
                          request.size.height,
                          SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER)) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
#endif
        size = request.size;
        return ErrorCode::SUCCESS;
    }

    ErrorCode Backend::query_size(Request& request) noexcept {
        request.size = size;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

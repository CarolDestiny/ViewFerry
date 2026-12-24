// SPDX-License-Identifier: Apache-2.0

#include "control_backend.hpp"

namespace view_ferry {
    using namespace control_detail;

    namespace {
        ErrorCode publish_integer(Backend& backend, const char* name,
                                  int value) noexcept {
            try {
                return backend.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    }  // namespace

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
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (position.x == request.position.x &&
            position.y == request.position.y) {
            return ErrorCode::SUCCESS;
        }
#endif
#ifdef _WIN32
        // A moved container can include independently presented child HWNDs.
        // Copying its old client pixels can duplicate a clipped descendant
        // when a ScrollView crosses the viewport edge.
        const UINT flags =
            SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER |
            (window && GetWindow(window, GW_CHILD) ? SWP_NOCOPYBITS : 0);
        if (window && !SetWindowPos(window, nullptr, request.position.x,
                                    request.position.y, 0, 0, flags)) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
#endif
        position = request.position;
#ifdef VIEW_FERRY_X11
        repaint();
#endif
        const auto x = publish_integer(*this, "x", position.x);
        return x == ErrorCode::SUCCESS ? publish_integer(*this, "y", position.y)
                                       : x;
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
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (size.width == request.size.width &&
            size.height == request.size.height) {
            return ErrorCode::SUCCESS;
        }
#endif
#ifdef _WIN32
        // SetWindowPos sends WM_SIZE synchronously. Descendants must see
        // the new bounds when measuring against their parent.
        const auto previous = size;
        size = request.size;
        if (window &&
            !SetWindowPos(window, nullptr, 0, 0, request.size.width,
                          request.size.height,
                          SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER)) {
            size = previous;
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
#endif
        size = request.size;
#ifdef VIEW_FERRY_X11
        if (owner && ready && !destroying) {
            owner->on_control_resized(*this);
            repaint();
        }
#endif
        const auto width = publish_integer(*this, "width", size.width);
        return width == ErrorCode::SUCCESS
                   ? publish_integer(*this, "height", size.height)
                   : width;
    }

    ErrorCode Backend::query_size(Request& request) noexcept {
        request.size = size;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

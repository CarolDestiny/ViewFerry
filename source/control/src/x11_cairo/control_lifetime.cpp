// SPDX-License-Identifier: Apache-2.0

#include "../control_backend.hpp"

namespace view_ferry {
    namespace control_detail {
        ErrorCode Backend::attach(Host& host,
                                  Backend* logical_parent) noexcept {
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (owner) {
                    return ErrorCode::INVALID_STATE;
                }
                ++generation;
                owner = &host;
                parent = logical_parent;
                apply_theme(host.theme);
            }

            // A missing built-in painter must fail attachment instead of
            // silently drawing a blank control on this backend.
            Host::Activity guard(host);
            if (builtin && !native_paint) {
                unbind();
                return ErrorCode::WINDOW_CREATION_FAILED;
            }
            const auto status = control.on_create();
            if (status != ErrorCode::SUCCESS) {
                unbind();
                return status;
            }
            ready = true;
            repaint();
            return ErrorCode::SUCCESS;
        }

        ErrorCode Backend::detach(Host& host, std::uint64_t expected) noexcept {
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (owner != &host || generation != expected || destroying) {
                    return ErrorCode::INVALID_STATE;
                }
                destroying = true;
            }
            Host::Activity guard(host);
            if (ready) {
                host.cancel_subtree_input(*this);
                control.on_destroy();
            }
            unbind();
            host.repaint();
            return ErrorCode::SUCCESS;
        }

        void Backend::unbind() noexcept {
            std::lock_guard<std::mutex> lock(mutex);
            ready = false;
            destroying = false;
            tracking_mouse = false;
            pointer_pressed = false;
            hover_progress = 0.0f;
            owner = nullptr;
            parent = nullptr;
            apply_theme(light_theme());
        }

        ErrorCode Backend::dispatch(Host& host, Request& request) noexcept {
            {
                // A stale command can arrive after reattachment on another
                // window thread. Read its route under the same lock as run().
                std::lock_guard<std::mutex> lock(mutex);
                if (owner != &host || generation != request.generation ||
                    destroying) {
                    return ErrorCode::INVALID_STATE;
                }
            }
            Host::Activity guard(host);
            return (this->*request.handler)(request);
        }

        void Backend::apply_theme(const Theme& value) noexcept {
            theme = value;
            ++theme_revision;
            repaint();
        }

        void Backend::repaint() noexcept {
            if (owner && ready && !destroying) {
                owner->repaint();
            }
        }
    }  // namespace control_detail
}  // namespace view_ferry

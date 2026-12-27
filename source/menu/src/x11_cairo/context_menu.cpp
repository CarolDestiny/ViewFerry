// SPDX-License-Identifier: Apache-2.0

#include <climits>
#include <thread>
#include <utility>
#include <view_ferry/context_menu.hpp>

#include "../menu_items.hpp"
#include "control_backend.hpp"

namespace view_ferry {
    namespace {
        using control_detail::Backend;
        using control_detail::ExtensionRequest;
        using control_detail::PopupItem;
        constexpr auto NO_SELECTION = static_cast<std::size_t>(-1);

        struct ShowRequest final : ExtensionRequest {
            ShowRequest(Backend& anchor, ControlPosition point) noexcept
                : anchor(anchor), point(point) {}

            ErrorCode apply() noexcept override {
                auto* host = anchor.owner;
                // Workers dispatch here on the owner thread. Detached
                // requests execute in place and must never start a popup.
                if (caller != std::this_thread::get_id() || !host ||
                    host->layout_depth || !anchor.accepts_input()) {
                    return ErrorCode::INVALID_STATE;
                }
                for (const auto& entry : entries) {
                    if (!entry.separator &&
                        entry.text.size() > static_cast<std::size_t>(INT_MAX)) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                }
                auto selection = NO_SELECTION;
                const auto generation = anchor.generation;
                const auto status = host->show_popup(anchor, point, entries,
                                                     NO_SELECTION, selection);
                if (status == ErrorCode::SUCCESS &&
                    selection < entries.size() && anchor.owner == host &&
                    anchor.generation == generation && anchor.accepts_input() &&
                    entries[selection].enabled &&
                    !entries[selection].separator) {
                    result.swap(ids[selection]);
                }
                return status;
            }

            Backend& anchor;
            ControlPosition point;
            const std::thread::id caller = std::this_thread::get_id();
            std::vector<PopupItem> entries;
            std::vector<std::string> ids;
            std::string result;
        };
    }  // namespace

    ErrorCode ContextMenu::show(Control& anchor, ControlPosition position,
                                const std::vector<MenuItem>& items,
                                std::string& selected_id) noexcept {
        if (items.empty() || items.size() > static_cast<std::size_t>(INT_MAX) ||
            !menu_detail::valid_items(items)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        for (const auto& item : items) {
            if (item.kind == MenuItemKind::SUBMENU ||
                item.text.find('\0') != std::string::npos) {
                return ErrorCode::INVALID_ARGUMENT;
            }
        }
        auto* backend = Backend::get(anchor);
        if (!backend) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        try {
            ShowRequest request(*backend, position);
            request.entries.reserve(items.size());
            request.ids.reserve(items.size());
            // Both display rows and command IDs survive application reentry
            // while the host is waiting for a selection.
            for (const auto& item : items) {
                PopupItem entry;
                entry.text = item.text;
                entry.enabled = item.enabled;
                entry.separator = item.kind == MenuItemKind::SEPARATOR;
                entry.checked = item.checked;
                request.entries.push_back(std::move(entry));
                request.ids.push_back(item.id);
            }
            const auto status = Backend::run(backend, request);
            if (status == ErrorCode::SUCCESS) {
                selected_id.swap(request.result);
            }
            return status;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }
}  // namespace view_ferry

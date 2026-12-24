// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_interaction.hpp>

namespace view_ferry {
    ObservationIdentity InteractionResult::find_unique(
        const std::string& role, const std::string& name) const noexcept {
        if (status != InteractionStatus::SNAPSHOT || name.empty()) {
            return OBSERVATION_ROOT;
        }
        ObservationIdentity match = OBSERVATION_ROOT;
        for (const auto& control : snapshot.controls) {
            if (control.type != role) {
                continue;
            }
            for (const auto& property : control.properties) {
                if (property.name == "text" && property.value == name) {
                    if (match != OBSERVATION_ROOT) {
                        return OBSERVATION_ROOT;
                    }
                    match = control.identity;
                    break;
                }
            }
        }
        return match;
    }

    bool InteractionResult::can_click(
        ObservationIdentity identity) const noexcept {
        if (status == InteractionStatus::SNAPSHOT &&
            identity != OBSERVATION_ROOT) {
            for (const auto allowed : click_targets) {
                if (identity == allowed) {
                    return true;
                }
            }
        }
        return false;
    }
}  // namespace view_ferry

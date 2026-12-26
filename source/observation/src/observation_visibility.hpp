// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_VISIBILITY_HPP_
#define VIEW_FERRY_OBSERVATION_VISIBILITY_HPP_

#include <algorithm>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <view_ferry/observation_session.hpp>

namespace view_ferry {
    namespace observation_detail {
        inline bool policy_hides_property(
            const ObservationSessionAccessPolicy& policy,
            const std::string& name) noexcept {
            const auto& hidden = policy.hidden_properties;
            return std::find(hidden.begin(), hidden.end(), name) !=
                   hidden.end();
        }

        // Resolve a positive selection and its ancestors once per request.
        // The caller supplies either a validated snapshot or the live host.
        class Visibility {
        public:
            ErrorCode resolve(
                const ObservationSnapshot& snapshot,
                const ObservationSessionAccessPolicy& policy) noexcept {
                visible_.reset();
                if (policy.visible_controls.empty()) {
                    return ErrorCode::SUCCESS;
                }
                try {
                    visible_.reset(new Ids);
                    std::unordered_map<ObservationIdentity, ObservationIdentity>
                        parents;
                    parents.reserve(snapshot.controls.size());
                    for (const auto& control : snapshot.controls) {
                        parents.emplace(control.identity, control.parent);
                    }
                    std::unordered_set<ObservationIdentity> selected;
                    for (auto id : policy.visible_controls) {
                        if (id == OBSERVATION_ROOT ||
                            !selected.insert(id).second) {
                            return ErrorCode::INVALID_ARGUMENT;
                        }
                        while (id != OBSERVATION_ROOT &&
                               visible_->insert(id).second) {
                            const auto found = parents.find(id);
                            if (found == parents.end()) {
                                return ErrorCode::INVALID_ARGUMENT;
                            }
                            id = found->second;
                        }
                    }
                    return ErrorCode::SUCCESS;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
            }

            bool includes(ObservationIdentity id) const noexcept {
                return !visible_ || visible_->count(id) != 0;
            }

        private:
            using Ids = std::unordered_set<ObservationIdentity>;
            std::unique_ptr<Ids> visible_;
        };
    }  // namespace observation_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_VISIBILITY_HPP_

// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_TREE_HPP_
#define VIEW_FERRY_OBSERVATION_TREE_HPP_

#include <unordered_map>
#include <view_ferry/observation.hpp>

namespace view_ferry {
    namespace observation_detail {
        // Controls may precede their parents. Walk each edge at most twice
        // without using the call stack for untrusted tree depth.
        inline bool valid_tree(const ObservationSnapshot& snapshot) noexcept {
            struct Node {
                ObservationIdentity parent;
                bool visiting;
            };
            try {
                std::unordered_map<ObservationIdentity, Node> nodes;
                nodes.reserve(snapshot.controls.size());
                for (const auto& control : snapshot.controls) {
                    if (control.identity == OBSERVATION_ROOT ||
                        control.type.empty() ||
                        !nodes
                             .emplace(control.identity,
                                      Node{control.parent, false})
                             .second) {
                        return false;
                    }
                }
                for (const auto& control : snapshot.controls) {
                    auto id = control.identity;
                    while (id != OBSERVATION_ROOT) {
                        const auto it = nodes.find(id);
                        if (it == nodes.end() || it->second.visiting) {
                            return false;
                        }
                        it->second.visiting = true;
                        id = it->second.parent;
                    }
                    // Collapse the verified path in the scratch index only.
                    id = control.identity;
                    while (id != OBSERVATION_ROOT) {
                        auto& node = nodes.find(id)->second;
                        id = node.parent;
                        node = Node{OBSERVATION_ROOT, false};
                    }
                }
                return true;
            } catch (...) {
                return false;
            }
        }
    }  // namespace observation_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_TREE_HPP_

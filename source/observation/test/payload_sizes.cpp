// SPDX-License-Identifier: Apache-2.0

#include <cstddef>
#include <cstdio>
#include <string>
#include <view_ferry/observation.hpp>

namespace {
    constexpr std::size_t U32 = 4;
    constexpr std::size_t U64 = 8;
    constexpr std::size_t CHANGE_KIND = 1;

    std::size_t encoded_string(const std::string& value) noexcept {
        return U32 + value.size();
    }

    std::size_t snapshot_size(const view_ferry::ObservationSnapshot& snapshot)
        noexcept {
        std::size_t result = U64 + U64 + U32;
        for (const auto& control : snapshot.controls) {
            result += U64 + U64 + encoded_string(control.type) + U32;
            for (const auto& property : control.properties) {
                result += encoded_string(property.name) +
                          encoded_string(property.value);
            }
        }
        return result;
    }

    std::size_t change_size(const view_ferry::ObservationChange& change)
        noexcept {
        std::size_t result = U64 + CHANGE_KIND + U64;
        if (change.kind == view_ferry::ObservationChangeKind::PROPERTY) {
            result += encoded_string(change.property_name) +
                      encoded_string(change.property_value);
        } else if (change.kind == view_ferry::ObservationChangeKind::ACTION) {
            result += encoded_string(change.action);
        }
        return result;
    }
}

int main() {
    using namespace view_ferry;
    ObservationHost host;
    ObservationIdentity identity = 0;
    ObservationChange change;
    ObservationSnapshot snapshot;
    if (host.attach(OBSERVATION_ROOT, "button", identity, change) !=
        ErrorCode::SUCCESS) {
        return 1;
    }
    for (const auto& property : {ObservationProperty{"x", "0"},
                                 {"y", "0"},
                                 {"width", "1"},
                                 {"height", "1"},
                                 {"visible", "true"},
                                 {"enabled", "true"},
                                 {"text", "Save"}}) {
        if (host.set_property(identity, property.name, property.value,
                              change) != ErrorCode::SUCCESS) {
            return 2;
        }
    }
    if (host.snapshot(snapshot) != ErrorCode::SUCCESS) {
        return 3;
    }
    const auto snapshot_bytes = snapshot_size(snapshot);
    if (snapshot_bytes != 153) {
        return 4;
    }
    if (host.set_property(identity, "text", "Save now", change) !=
        ErrorCode::SUCCESS) {
        return 5;
    }
    const auto property_bytes = change_size(change);
    if (property_bytes != 37) {
        return 6;
    }
    if (host.record_action(identity, "click", change) != ErrorCode::SUCCESS) {
        return 7;
    }
    const auto action_bytes = change_size(change);
    if (action_bytes != 26) {
        return 8;
    }
    std::printf("logical_snapshot_bytes=%zu\n", snapshot_bytes);
    std::printf("logical_property_change_bytes=%zu\n", property_bytes);
    std::printf("logical_action_change_bytes=%zu\n", action_bytes);
    return 0;
}

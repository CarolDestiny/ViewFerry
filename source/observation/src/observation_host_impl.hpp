// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_HOST_IMPL_HPP_
#define VIEW_FERRY_OBSERVATION_HOST_IMPL_HPP_

#include <mutex>
#include <vector>
#include <view_ferry/observation.hpp>

struct view_ferry::ObservationHost::Impl {
    explicit Impl(ObservationIdentity window) noexcept {
        state.window = window;
    }

    // The snapshot and retained log advance together under this mutex.
    std::mutex mutex;
    ObservationSnapshot state;
    ObservationIdentity next_identity = 1;
    std::vector<ObservationChange> changes;
};

#endif  // VIEW_FERRY_OBSERVATION_HOST_IMPL_HPP_

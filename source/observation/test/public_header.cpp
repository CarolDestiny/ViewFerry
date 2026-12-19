// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation.hpp>
#include <view_ferry/observation_session.hpp>
#include <view_ferry/observation_transport.hpp>

struct HeaderProbe final {
    view_ferry::ObservationHost host;
    view_ferry::ObservationReplica replica;
};

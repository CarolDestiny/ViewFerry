// SPDX-License-Identifier: Apache-2.0

#include "main_windows_impl.hpp"

namespace view_ferry {
    ErrorCode MainWindows::observation_snapshot(
        ObservationSnapshot& result) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_OBSERVATION_SNAPSHOT);
        command.output_observation = &result;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::observation_subscribe(
        ObservationSnapshot& result, ObservationRevision& cursor) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_OBSERVATION_SUBSCRIBE);
        command.output_observation = &result;
        command.output_observation_cursor = &cursor;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::observation_changes(
        ObservationRevision after,
        std::vector<ObservationChange>& result) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_OBSERVATION_CHANGES);
        command.observation_after = after;
        command.output_changes = &result;
        return impl_->post_and_wait(command);
    }
}  // namespace view_ferry

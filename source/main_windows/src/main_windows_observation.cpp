// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_transport.hpp>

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
        ObservationSnapshot& result,
        ObservationRevision& cursor) const noexcept {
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

    ErrorCode MainWindows::observation_prepare(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        Impl::Command command(Impl::CommandType::QUERY_OBSERVATION_PREPARE);
        command.observation_hello = &hello;
        command.observation_policy = &policy;
        command.observation_batch = &batch;
        command.observation_decision = &decision;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::Impl::prepare_observation(
        const Command& command) const noexcept {
        const ObservationTransportPublisher publisher(observation);
        return publisher.prepare(
            *command.observation_hello, *command.observation_policy,
            *command.observation_batch, *command.observation_decision);
    }
}  // namespace view_ferry

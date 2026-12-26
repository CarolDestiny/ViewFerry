// SPDX-License-Identifier: Apache-2.0

#include <utility>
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

    ErrorCode MainWindows::observation_page(
        ObservationCursor after, std::size_t limit, ObservationPage& result,
        ObservationRevision through) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        // Keep replacement of the caller's previous page off the UI thread
        // when a worker submits the request.
        ObservationPage page;
        Impl::Command command(Impl::CommandType::QUERY_OBSERVATION_PAGE);
        command.observation_cursor = after;
        command.observation_through = through;
        command.observation_limit = limit;
        command.output_page = &page;
        const auto status = impl_->post_and_wait(command);
        if (status == ErrorCode::SUCCESS) {
            result = std::move(page);
        }
        return status;
    }

    ErrorCode MainWindows::observation_prepare(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        const Impl::ObservationPreparation request = {
            hello, policy, &batch, &decision, nullptr, 0};
        Impl::Command command(Impl::CommandType::QUERY_OBSERVATION_PREPARE);
        command.observation_preparation = &request;
        return impl_->post_and_wait(command);
    }

    ErrorCode MainWindows::observation_prepare_page(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportPage& result,
        ObservationRevision through) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        ObservationTransportPage page;
        const Impl::ObservationPreparation request = {hello,   policy, nullptr,
                                                      nullptr, &page,  through};
        Impl::Command command(Impl::CommandType::QUERY_OBSERVATION_PREPARE);
        command.observation_preparation = &request;
        const auto status = impl_->post_and_wait(command);
        if (status == ErrorCode::SUCCESS) {
            // Replace any previous encoded frames on the caller's thread.
            result = std::move(page);
        }
        return status;
    }

    ErrorCode MainWindows::Impl::prepare_observation(
        const ObservationPreparation& request) const noexcept {
        const ObservationTransportPublisher publisher(observation);
        if (request.page) {
            return publisher.prepare_page(request.hello, request.policy,
                                          *request.page, request.through);
        }
        if (!request.batch || !request.decision) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        return publisher.prepare(request.hello, request.policy, *request.batch,
                                 *request.decision);
    }
}  // namespace view_ferry

// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_transport.hpp>

#include <utility>

namespace view_ferry {
    ErrorCode ObservationTransportPublisher::prepare(
        const ObservationSessionHello& hello,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept {
        if (!host_) {
            return ErrorCode::INVALID_STATE;
        }

        ObservationSnapshot current;
        const auto snapshot_result = host_->snapshot(current);
        if (snapshot_result != ErrorCode::SUCCESS) {
            return snapshot_result;
        }

        ObservationSessionHostState host_state;
        host_state.window = current.window;
        host_state.current_revision = current.revision;
        host_state.first_retained_revision = 1;
        ObservationSessionDecisionResult next_decision;
        const auto decision_result = observation_session_decide(
            hello, host_state, next_decision);
        if (decision_result != ErrorCode::SUCCESS) {
            return decision_result;
        }

        ObservationTransportBatch next_batch;
        next_batch.decision = next_decision.decision;
        next_batch.rejection = next_decision.rejection;
        next_batch.window = next_decision.window;
        if (next_decision.decision == ObservationSessionDecision::REJECTED) {
            batch = std::move(next_batch);
            decision = next_decision;
            return ErrorCode::SUCCESS;
        }

        if (next_decision.decision == ObservationSessionDecision::SNAPSHOT) {
            std::vector<std::uint8_t> frame;
            const auto encode_result = observation_wire_encode_snapshot(
                current, frame);
            if (encode_result != ErrorCode::SUCCESS) {
                return encode_result;
            }
            try {
                next_batch.frames.push_back(std::move(frame));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        } else {
            std::vector<ObservationChange> changes;
            const auto changes_result = host_->changes_since(
                hello.last_revision, changes);
            if (changes_result != ErrorCode::SUCCESS) {
                return changes_result;
            }
            for (const auto& change : changes) {
                std::vector<std::uint8_t> frame;
                const auto encode_result = observation_wire_encode_change(
                    current.window, change, frame);
                if (encode_result != ErrorCode::SUCCESS) {
                    return encode_result;
                }
                try {
                    next_batch.frames.push_back(std::move(frame));
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
            }

            ObservationSnapshot after_changes;
            const auto after_result = host_->snapshot(after_changes);
            if (after_result != ErrorCode::SUCCESS) {
                return after_result;
            }
            if (after_changes.window != current.window ||
                after_changes.revision != current.revision) {
                return ErrorCode::INVALID_STATE;
            }
        }

        batch = std::move(next_batch);
        decision = next_decision;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationTransportConnection::begin(
        const ObservationTransportBatch& batch) noexcept {
        if (state_ == ObservationTransportConnectionState::CLOSED ||
            state_ == ObservationTransportConnectionState::SYNCHRONIZING) {
            return ErrorCode::INVALID_STATE;
        }
        if (batch.rejection != ObservationSessionRejection::NONE ||
            (batch.decision != ObservationSessionDecision::SNAPSHOT &&
             batch.decision != ObservationSessionDecision::CHANGES) ||
            batch.window == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (batch.decision == ObservationSessionDecision::SNAPSHOT &&
            batch.frames.size() != 1) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (batch.decision == ObservationSessionDecision::CHANGES &&
            batch.frames.empty()) {
            frames_.clear();
            revisions_.clear();
            next_frame_ = 0;
            state_ = ObservationTransportConnectionState::LIVE;
            return ErrorCode::SUCCESS;
        }

        std::vector<std::vector<std::uint8_t>> next_frames;
        std::vector<ObservationRevision> next_revisions;
        try {
            next_frames.reserve(batch.frames.size());
            next_revisions.reserve(batch.frames.size());
            ObservationRevision previous_revision = 0;
            bool have_previous = false;
            for (const auto& frame : batch.frames) {
                ObservationWireFrameHeader header;
                if (observation_wire_validate_frame(
                        frame.data(), frame.size(), header) !=
                    ErrorCode::SUCCESS ||
                    header.window != batch.window ||
                    (batch.decision == ObservationSessionDecision::SNAPSHOT
                         ? header.kind != ObservationWireFrameKind::SNAPSHOT
                         : header.kind != ObservationWireFrameKind::CHANGE) ||
                    (have_previous && header.revision <= previous_revision)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                next_frames.push_back(frame);
                next_revisions.push_back(header.revision);
                previous_revision = header.revision;
                have_previous = true;
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }

        frames_.swap(next_frames);
        revisions_.swap(next_revisions);
        next_frame_ = 0;
        last_sent_revision_ = 0;
        last_acknowledged_revision_ = 0;
        state_ = ObservationTransportConnectionState::SYNCHRONIZING;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationTransportConnection::send_next(
        ObservationTransportSink& sink, bool& complete) noexcept {
        if (state_ == ObservationTransportConnectionState::NEW ||
            state_ == ObservationTransportConnectionState::CLOSED) {
            return ErrorCode::INVALID_STATE;
        }
        if (state_ == ObservationTransportConnectionState::LIVE) {
            complete = true;
            return ErrorCode::SUCCESS;
        }

        const auto& frame = frames_[next_frame_];
        const auto send_result = sink.send_frame(frame.data(), frame.size());
        if (send_result != ErrorCode::SUCCESS) {
            return send_result;
        }
        ++next_frame_;
        last_sent_revision_ = revisions_[next_frame_ - 1];
        complete = next_frame_ == frames_.size();
        if (complete) {
            state_ = ObservationTransportConnectionState::LIVE;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationTransportConnection::acknowledge(
        ObservationRevision revision) noexcept {
        if (state_ == ObservationTransportConnectionState::NEW ||
            state_ == ObservationTransportConnectionState::CLOSED) {
            return ErrorCode::INVALID_STATE;
        }
        if (revision > last_sent_revision_) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (revision < last_acknowledged_revision_) {
            return ErrorCode::INVALID_STATE;
        }
        last_acknowledged_revision_ = revision;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationTransportConnection::close() noexcept {
        if (state_ == ObservationTransportConnectionState::CLOSED) {
            return ErrorCode::INVALID_STATE;
        }
        frames_.clear();
        revisions_.clear();
        next_frame_ = 0;
        state_ = ObservationTransportConnectionState::CLOSED;
        return ErrorCode::SUCCESS;
    }

    std::size_t ObservationTransportConnection::pending_frames() const noexcept {
        if (state_ != ObservationTransportConnectionState::SYNCHRONIZING) {
            return 0;
        }
        return frames_.size() - next_frame_;
    }
}  // namespace view_ferry

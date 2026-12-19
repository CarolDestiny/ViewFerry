// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_transport.hpp>

#include <limits>
#include <utility>

namespace view_ferry {
    ErrorCode observation_transport_summarize_batch(
        const ObservationTransportBatch& batch,
        ObservationTransportBatchSummary& result) noexcept {
        ObservationTransportBatchSummary next;
        next.frame_count = batch.frames.size();
        for (const auto& frame : batch.frames) {
            if (frame.size() >
                (std::numeric_limits<std::size_t>::max)() -
                    next.complete_frame_bytes) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            next.complete_frame_bytes += frame.size();
        }
        next.within_limits =
            next.frame_count <= OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES &&
            next.complete_frame_bytes <= OBSERVATION_TRANSPORT_MAX_BATCH_BYTES;
        result = next;
        return ErrorCode::SUCCESS;
    }

    ErrorCode observation_transport_validate_batch(
        const ObservationTransportBatch& batch,
        ObservationTransportBatchValidationResult& result) noexcept {
        ObservationTransportBatchValidationResult next;
        if (batch.rejection != ObservationSessionRejection::NONE) {
            next.reason =
                ObservationTransportBatchValidationReason::SESSION_REJECTED;
        } else if (batch.decision != ObservationSessionDecision::SNAPSHOT &&
                   batch.decision != ObservationSessionDecision::CHANGES) {
            next.reason =
                ObservationTransportBatchValidationReason::INVALID_DECISION;
        } else if (batch.window == OBSERVATION_ROOT) {
            next.reason =
                ObservationTransportBatchValidationReason::MISSING_WINDOW;
        } else {
            ObservationTransportBatchSummary summary;
            if (observation_transport_summarize_batch(batch, summary) !=
                ErrorCode::SUCCESS) {
                next.reason =
                    ObservationTransportBatchValidationReason::TOO_MANY_BYTES;
            } else if (summary.frame_count >
                       OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES) {
                next.reason =
                    ObservationTransportBatchValidationReason::TOO_MANY_FRAMES;
            } else if (summary.complete_frame_bytes >
                       OBSERVATION_TRANSPORT_MAX_BATCH_BYTES) {
                next.reason =
                    ObservationTransportBatchValidationReason::TOO_MANY_BYTES;
            } else if (batch.decision == ObservationSessionDecision::SNAPSHOT &&
                       summary.frame_count != 1) {
                next.reason = ObservationTransportBatchValidationReason::
                    SNAPSHOT_FRAME_COUNT;
            } else {
                next.accepted = true;
            }
        }
        if (!next.accepted) {
            next.error = ErrorCode::INVALID_ARGUMENT;
        }
        result = next;
        return next.error;
    }

    ErrorCode ObservationTransportPublisher::prepare(
        const ObservationSessionHello& hello,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept {
        ObservationSessionAccessPolicy full_policy;
        full_policy.sharing_enabled = true;
        return prepare(hello, full_policy, batch, decision);
    }

    ErrorCode ObservationTransportPublisher::prepare(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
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
            ObservationSnapshot visible;
            const auto filter_result = observation_session_filter_snapshot(
                current, policy, visible);
            if (filter_result != ErrorCode::SUCCESS) {
                return filter_result;
            }
            std::vector<std::uint8_t> frame;
            const auto encode_result = observation_wire_encode_snapshot(
                visible, frame);
            if (encode_result != ErrorCode::SUCCESS) {
                return encode_result;
            }
            try {
                next_batch.frames.push_back(std::move(frame));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        } else {
            if (!policy.sharing_enabled) {
                ObservationSnapshot visible;
                const auto filter_result = observation_session_filter_snapshot(
                    current, policy, visible);
                if (filter_result != ErrorCode::SUCCESS) {
                    return filter_result;
                }
                std::vector<std::uint8_t> frame;
                const auto encode_result = observation_wire_encode_snapshot(
                    visible, frame);
                if (encode_result != ErrorCode::SUCCESS) {
                    return encode_result;
                }
                try {
                    next_batch.decision = ObservationSessionDecision::SNAPSHOT;
                    next_batch.frames.push_back(std::move(frame));
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                next_decision.decision = ObservationSessionDecision::SNAPSHOT;
                next_decision.revision = current.revision;
                batch = std::move(next_batch);
                decision = next_decision;
                return ErrorCode::SUCCESS;
            }

            std::vector<ObservationChange> changes;
            ObservationSnapshot paired_snapshot;
            const auto paired_result = host_->snapshot_and_changes_since(
                hello.last_revision, paired_snapshot, changes);
            if (paired_result != ErrorCode::SUCCESS) {
                return paired_result;
            }
            current = std::move(paired_snapshot);
            next_decision.revision = current.revision;
            std::vector<ObservationChange> visible_changes;
            if (policy.visible_controls.empty()) {
                visible_changes = std::move(changes);
            } else {
                ObservationSnapshot baseline;
                const auto baseline_result = host_->snapshot_at(
                    hello.last_revision, baseline);
                if (baseline_result != ErrorCode::SUCCESS) {
                    return baseline_result;
                }
                const auto filter_result = observation_session_filter_changes(
                    baseline, changes, policy, visible_changes);
                if (filter_result == ErrorCode::INVALID_STATE) {
                    ObservationSnapshot visible;
                    const auto snapshot_filter_result =
                        observation_session_filter_snapshot(
                            current, policy, visible);
                    if (snapshot_filter_result != ErrorCode::SUCCESS) {
                        return snapshot_filter_result;
                    }
                    std::vector<std::uint8_t> frame;
                    const auto encode_result = observation_wire_encode_snapshot(
                        visible, frame);
                    if (encode_result != ErrorCode::SUCCESS) {
                        return encode_result;
                    }
                    try {
                        next_batch.decision =
                            ObservationSessionDecision::SNAPSHOT;
                        next_batch.frames.push_back(std::move(frame));
                    } catch (...) {
                        return ErrorCode::OUT_OF_MEMORY;
                    }
                    next_decision.decision =
                        ObservationSessionDecision::SNAPSHOT;
                    batch = std::move(next_batch);
                    decision = next_decision;
                    return ErrorCode::SUCCESS;
                }
                if (filter_result != ErrorCode::SUCCESS) {
                    return filter_result;
                }
            }
            if (visible_changes.size() > OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            std::size_t encoded_bytes = 0;
            for (const auto& change : visible_changes) {
                std::vector<std::uint8_t> frame;
                const auto encode_result = observation_wire_encode_change(
                    current.window, change, frame);
                if (encode_result != ErrorCode::SUCCESS) {
                    return encode_result;
                }
                if (frame.size() > OBSERVATION_TRANSPORT_MAX_BATCH_BYTES -
                                      encoded_bytes) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                encoded_bytes += frame.size();
                try {
                    next_batch.frames.push_back(std::move(frame));
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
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
        ObservationTransportBatchValidationResult validation;
        if (observation_transport_validate_batch(batch, validation) !=
            ErrorCode::SUCCESS) {
            ++metrics_.rejected_batches;
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (batch.decision == ObservationSessionDecision::SNAPSHOT &&
            batch.frames.size() != 1) {
            ++metrics_.rejected_batches;
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (batch.decision == ObservationSessionDecision::CHANGES &&
            batch.frames.empty()) {
            window_ = batch.window;
            frames_.clear();
            revisions_.clear();
            next_frame_ = 0;
            last_sent_revision_ = 0;
            last_acknowledged_revision_ = 0;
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
                    ++metrics_.rejected_batches;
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
        window_ = batch.window;
        next_frame_ = 0;
        last_sent_revision_ = 0;
        last_acknowledged_revision_ = 0;
        state_ = ObservationTransportConnectionState::SYNCHRONIZING;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationTransportConnection::send_next(
        ObservationTransportSink& sink,
        ObservationTransportSendResult& result) noexcept {
        ObservationTransportSendResult next;
        if (state_ == ObservationTransportConnectionState::NEW ||
            state_ == ObservationTransportConnectionState::CLOSED) {
            next.error = ErrorCode::INVALID_STATE;
            next.status =
                ObservationTransportSendStatus::RECONNECT_REQUIRED;
            result = next;
            return next.error;
        }
        if (state_ == ObservationTransportConnectionState::LIVE) {
            next.status = ObservationTransportSendStatus::COMPLETE;
            next.complete = true;
            result = next;
            return ErrorCode::SUCCESS;
        }

        const auto& frame = frames_[next_frame_];
        const auto send_result = sink.send_frame(frame.data(), frame.size());
        if (send_result != ErrorCode::SUCCESS) {
            ++metrics_.retried_frames;
            next.error = send_result;
            next.status = ObservationTransportSendStatus::RETRY_SAME_FRAME;
            next.pending_frames = pending_frames();
            result = next;
            return send_result;
        }
        ++next_frame_;
        last_sent_revision_ = revisions_[next_frame_ - 1];
        ++metrics_.delivered_frames;
        if (metrics_.delivered_bytes >
            (std::numeric_limits<std::size_t>::max)() - frame.size()) {
            metrics_.delivered_bytes = (std::numeric_limits<std::size_t>::max)();
        } else {
            metrics_.delivered_bytes += frame.size();
        }
        next.complete = next_frame_ == frames_.size();
        next.pending_frames = pending_frames();
        next.status = next.complete
                          ? ObservationTransportSendStatus::COMPLETE
                          : ObservationTransportSendStatus::DELIVERED;
        if (next.complete) {
            state_ = ObservationTransportConnectionState::LIVE;
        }
        result = next;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationTransportConnection::send_next(
        ObservationTransportSink& sink, bool& complete) noexcept {
        ObservationTransportSendResult result;
        const auto send_result = send_next(sink, result);
        if (send_result == ErrorCode::SUCCESS) {
            complete = result.complete;
        }
        return send_result;
    }

    ErrorCode ObservationTransportConnection::acknowledge(
        ObservationRevision revision) noexcept {
        ObservationTransportAcknowledgeResult result;
        return acknowledge(revision, result);
    }

    ErrorCode ObservationTransportConnection::acknowledge(
        ObservationRevision revision,
        ObservationTransportAcknowledgeResult& result) noexcept {
        ObservationTransportAcknowledgeResult next;
        next.acknowledged_revision = last_acknowledged_revision_;
        if (state_ == ObservationTransportConnectionState::NEW ||
            state_ == ObservationTransportConnectionState::CLOSED) {
            next.error = ErrorCode::INVALID_STATE;
            result = next;
            return next.error;
        }
        if (revision > last_sent_revision_) {
            next.error = ErrorCode::INVALID_ARGUMENT;
            result = next;
            return next.error;
        }
        if (revision < last_acknowledged_revision_) {
            next.error = ErrorCode::INVALID_STATE;
            result = next;
            return next.error;
        }
        if (revision != last_acknowledged_revision_ &&
            !is_revision_delivered(revision)) {
            next.error = ErrorCode::INVALID_ARGUMENT;
            result = next;
            return next.error;
        }
        next.advanced = revision != last_acknowledged_revision_;
        last_acknowledged_revision_ = revision;
        next.acknowledged_revision = revision;
        result = next;
        return ErrorCode::SUCCESS;
    }

    bool ObservationTransportConnection::is_revision_delivered(
        ObservationRevision revision) const noexcept {
        for (std::size_t index = 0; index < next_frame_; ++index) {
            if (revisions_[index] == revision) {
                return true;
            }
        }
        return false;
    }

    ErrorCode ObservationTransportConnection::make_resume_hello(
        ObservationSessionHello& result) const noexcept {
        if (state_ == ObservationTransportConnectionState::NEW ||
            window_ == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_STATE;
        }
        ObservationSessionHello next;
        next.requested_window = window_;
        next.last_window = window_;
        next.last_revision = last_acknowledged_revision_;
        result = next;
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

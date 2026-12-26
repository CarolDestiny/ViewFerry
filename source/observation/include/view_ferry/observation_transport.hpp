// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_TRANSPORT_HPP_
#define VIEW_FERRY_OBSERVATION_TRANSPORT_HPP_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <vector>
#include <view_ferry/error.hpp>
#include <view_ferry/observation.hpp>
#include <view_ferry/observation_session.hpp>
#include <view_ferry/observation_wire.hpp>

namespace view_ferry {
    constexpr std::size_t OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES = 1024;
    constexpr std::size_t OBSERVATION_TRANSPORT_MAX_BATCH_BYTES =
        64u * 1024u * 1024u;

    enum class ObservationTransportConnectionState : std::uint8_t;
    struct ObservationTransportBatch;
    struct ObservationTransportPage;
    struct ObservationTransportBatchSummary;
    enum class ObservationTransportBatchValidationReason : std::uint8_t;
    struct ObservationTransportBatchValidationResult;
    class ObservationTransportSink;
    enum class ObservationTransportQueuePopStatus : std::uint8_t;
    struct ObservationTransportQueuePopResult;
    class ObservationTransportQueueSink;
    enum class ObservationTransportSendStatus : std::uint8_t;
    struct ObservationTransportSendResult;
    struct ObservationTransportMetrics;
    struct ObservationTransportAcknowledgeResult;
    class ObservationTransportPublisher;
    class ObservationTransportConnection;

    ErrorCode observation_transport_summarize_batch(
        const ObservationTransportBatch& batch,
        ObservationTransportBatchSummary& result) noexcept;

    ErrorCode observation_transport_validate_batch(
        const ObservationTransportBatch& batch,
        ObservationTransportBatchValidationResult& result) noexcept;
}  // namespace view_ferry

enum class view_ferry::ObservationTransportConnectionState : std::uint8_t {
    NEW,
    SYNCHRONIZING,
    LIVE,
    CLOSED,
};

struct view_ferry::ObservationTransportBatch {
    ObservationSessionDecision decision = ObservationSessionDecision::REJECTED;
    ObservationSessionRejection rejection = ObservationSessionRejection::NONE;
    ObservationIdentity window = OBSERVATION_ROOT;
    std::vector<std::vector<std::uint8_t>> frames;
};

struct view_ferry::ObservationTransportPage {
    ObservationTransportBatch batch;
    ObservationSessionDecisionResult decision;
    ObservationRevision through = 0;

    bool has_more() const noexcept {
        return decision.decision == ObservationSessionDecision::CHANGES &&
               decision.revision < through;
    }
};

struct view_ferry::ObservationTransportBatchSummary {
    std::size_t frame_count = 0;
    std::size_t complete_frame_bytes = 0;
    bool within_limits = false;
};

enum class view_ferry::ObservationTransportBatchValidationReason : std::
    uint8_t {
        NONE,
        SESSION_REJECTED,
        INVALID_DECISION,
        MISSING_WINDOW,
        TOO_MANY_FRAMES,
        TOO_MANY_BYTES,
        SNAPSHOT_FRAME_COUNT,
    };

struct view_ferry::ObservationTransportBatchValidationResult {
    ErrorCode error = ErrorCode::SUCCESS;
    ObservationTransportBatchValidationReason reason =
        ObservationTransportBatchValidationReason::NONE;
    bool accepted = false;
};

class view_ferry::ObservationTransportSink {
public:
    virtual ~ObservationTransportSink() noexcept {}

    virtual ErrorCode send_frame(const std::uint8_t* bytes,
                                 std::size_t size) noexcept = 0;
};

enum class view_ferry::ObservationTransportQueuePopStatus : std::uint8_t {
    FRAME,
    EMPTY,
    CLOSED,
};

struct view_ferry::ObservationTransportQueuePopResult {
    ErrorCode error = ErrorCode::SUCCESS;
    ObservationTransportQueuePopStatus status =
        ObservationTransportQueuePopStatus::EMPTY;
    std::size_t pending_frames = 0;
};

class view_ferry::ObservationTransportQueueSink final
    : public ObservationTransportSink {
public:
    explicit ObservationTransportQueueSink(
        std::size_t max_frames = OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES,
        std::size_t max_bytes = OBSERVATION_TRANSPORT_MAX_BATCH_BYTES) noexcept
        : max_frames_(max_frames), max_bytes_(max_bytes) {}
    ~ObservationTransportQueueSink() noexcept override = default;

    ObservationTransportQueueSink(const ObservationTransportQueueSink&) =
        delete;
    ObservationTransportQueueSink& operator=(
        const ObservationTransportQueueSink&) = delete;
    ObservationTransportQueueSink(ObservationTransportQueueSink&&) = delete;
    ObservationTransportQueueSink& operator=(ObservationTransportQueueSink&&) =
        delete;

    ErrorCode send_frame(const std::uint8_t* bytes,
                         std::size_t size) noexcept override;
    ErrorCode pop_frame(std::vector<std::uint8_t>& result) noexcept;
    ErrorCode pop_frame(std::vector<std::uint8_t>& result,
                        ObservationTransportQueuePopResult& status) noexcept;
    ErrorCode close() noexcept;

    bool is_closed() const noexcept;
    std::size_t pending_frames() const noexcept;
    std::size_t pending_bytes() const noexcept;

private:
    mutable std::mutex mutex_;
    std::deque<std::vector<std::uint8_t>> frames_;
    std::size_t max_frames_;
    std::size_t max_bytes_;
    std::size_t pending_bytes_ = 0;
    bool closed_ = false;
};

enum class view_ferry::ObservationTransportSendStatus : std::uint8_t {
    NONE,
    DELIVERED,
    COMPLETE,
    RETRY_SAME_FRAME,
    RECONNECT_REQUIRED,
};

struct view_ferry::ObservationTransportSendResult {
    ErrorCode error = ErrorCode::SUCCESS;
    ObservationTransportSendStatus status =
        ObservationTransportSendStatus::NONE;
    bool complete = false;
    std::size_t pending_frames = 0;
};

struct view_ferry::ObservationTransportMetrics {
    std::size_t delivered_frames = 0;
    std::size_t delivered_bytes = 0;
    std::size_t retried_frames = 0;
    std::size_t rejected_batches = 0;
};

struct view_ferry::ObservationTransportAcknowledgeResult {
    ErrorCode error = ErrorCode::SUCCESS;
    bool advanced = false;
    ObservationRevision acknowledged_revision = 0;
};

class view_ferry::ObservationTransportPublisher {
public:
    explicit ObservationTransportPublisher(const ObservationHost& host) noexcept
        : host_(&host) {}

    ErrorCode prepare(
        const ObservationSessionHello& hello, ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept;
    ErrorCode prepare(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept;

    // Announce only the revisions encoded in this page. Keep through local.
    ErrorCode prepare_page(const ObservationSessionHello& hello,
                           const ObservationSessionAccessPolicy& policy,
                           ObservationTransportPage& result,
                           ObservationRevision through = 0) const noexcept;

private:
    ErrorCode prepare_impl(const ObservationSessionHello& hello,
                           const ObservationSessionAccessPolicy& policy,
                           ObservationTransportPage& result,
                           ObservationRevision through,
                           bool allow_partial) const noexcept;
    const ObservationHost* host_;
};

class view_ferry::ObservationTransportConnection {
public:
    ObservationTransportConnection() noexcept = default;
    ~ObservationTransportConnection() noexcept = default;

    ObservationTransportConnection(const ObservationTransportConnection&) =
        delete;
    ObservationTransportConnection& operator=(
        const ObservationTransportConnection&) = delete;
    ObservationTransportConnection(ObservationTransportConnection&&) = delete;
    ObservationTransportConnection& operator=(
        ObservationTransportConnection&&) = delete;

    ErrorCode begin(const ObservationTransportBatch& batch) noexcept;
    ErrorCode send_next(ObservationTransportSink& sink,
                        ObservationTransportSendResult& result) noexcept;
    ErrorCode send_next(ObservationTransportSink& sink,
                        bool& complete) noexcept;
    ErrorCode acknowledge(ObservationRevision revision) noexcept;
    ErrorCode acknowledge(
        ObservationRevision revision,
        ObservationTransportAcknowledgeResult& result) noexcept;
    ErrorCode make_resume_hello(ObservationSessionHello& result) const noexcept;
    ErrorCode close() noexcept;

    ObservationTransportConnectionState state() const noexcept {
        return state_;
    }

    std::size_t pending_frames() const noexcept;
    ObservationRevision last_sent_revision() const noexcept {
        return last_sent_revision_;
    }
    ObservationRevision last_acknowledged_revision() const noexcept {
        return last_acknowledged_revision_;
    }
    ObservationTransportMetrics metrics() const noexcept { return metrics_; }

private:
    bool is_revision_delivered(ObservationRevision revision) const noexcept;

    ObservationTransportConnectionState state_ =
        ObservationTransportConnectionState::NEW;
    std::vector<std::vector<std::uint8_t>> frames_;
    std::vector<ObservationRevision> revisions_;
    ObservationIdentity window_ = OBSERVATION_ROOT;
    std::size_t next_frame_ = 0;
    ObservationRevision last_sent_revision_ = 0;
    ObservationRevision last_acknowledged_revision_ = 0;
    ObservationTransportMetrics metrics_;
};

#endif  // VIEW_FERRY_OBSERVATION_TRANSPORT_HPP_

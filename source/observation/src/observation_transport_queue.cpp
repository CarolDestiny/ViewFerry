// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/observation_transport.hpp>

namespace view_ferry {
    ErrorCode ObservationTransportQueueSink::send_frame(
        const std::uint8_t* bytes, std::size_t size) noexcept {
        if (size != 0 && bytes == nullptr) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            return ErrorCode::INVALID_STATE;
        }
        if (frames_.size() >= max_frames_ ||
            size > max_bytes_ - (pending_bytes_ <= max_bytes_
                                     ? pending_bytes_
                                     : max_bytes_)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            if (size == 0) {
                frames_.emplace_back();
            } else {
                frames_.emplace_back(bytes, bytes + size);
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        pending_bytes_ += size;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationTransportQueueSink::pop_frame(
        std::vector<std::uint8_t>& result) noexcept {
        ObservationTransportQueuePopResult status;
        return pop_frame(result, status);
    }

    ErrorCode ObservationTransportQueueSink::pop_frame(
        std::vector<std::uint8_t>& result,
        ObservationTransportQueuePopResult& status) noexcept {
        ObservationTransportQueuePopResult next_status;
        std::lock_guard<std::mutex> lock(mutex_);
        if (frames_.empty()) {
            next_status.error = ErrorCode::INVALID_STATE;
            next_status.status =
                closed_ ? ObservationTransportQueuePopStatus::CLOSED
                        : ObservationTransportQueuePopStatus::EMPTY;
            status = next_status;
            return next_status.error;
        }
        std::vector<std::uint8_t> next_frame;
        try {
            next_frame = std::move(frames_.front());
        } catch (...) {
            next_status.error = ErrorCode::OUT_OF_MEMORY;
            status = next_status;
            status.error = ErrorCode::OUT_OF_MEMORY;
            return status.error;
        }
        pending_bytes_ -= next_frame.size();
        frames_.pop_front();
        result = std::move(next_frame);
        status = next_status;
        status.status = ObservationTransportQueuePopStatus::FRAME;
        status.pending_frames = frames_.size();
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationTransportQueueSink::close() noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            return ErrorCode::INVALID_STATE;
        }
        frames_.clear();
        pending_bytes_ = 0;
        closed_ = true;
        return ErrorCode::SUCCESS;
    }

    bool ObservationTransportQueueSink::is_closed() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return closed_;
    }

    std::size_t ObservationTransportQueueSink::pending_frames() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return frames_.size();
    }

    std::size_t ObservationTransportQueueSink::pending_bytes() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return pending_bytes_;
    }
}  // namespace view_ferry

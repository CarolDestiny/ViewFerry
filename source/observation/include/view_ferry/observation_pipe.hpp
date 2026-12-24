// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_PIPE_HPP_
#define VIEW_FERRY_OBSERVATION_PIPE_HPP_

#ifdef _WIN32

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>
#include <view_ferry/error.hpp>

namespace view_ferry {
    class ObservationPipe;
}  // namespace view_ferry

// A local duplex named pipe. Calls on each endpoint are serialized.
// Each call with a timeout uses one deadline after acquiring the endpoint.
// An incomplete transfer closes the endpoint after pending I/O retires.
// The caller can then listen or connect again.
class view_ferry::ObservationPipe {
public:
    ObservationPipe() noexcept = default;
    ~ObservationPipe() noexcept;

    ObservationPipe(const ObservationPipe&) = delete;
    ObservationPipe& operator=(const ObservationPipe&) = delete;
    ObservationPipe(ObservationPipe&&) = delete;
    ObservationPipe& operator=(ObservationPipe&&) = delete;

    // Use 1 to 64 ASCII letters, digits, periods, underscores, or hyphens.
    ErrorCode listen(const std::string& name) noexcept;
    ErrorCode accept(unsigned int timeout_ms) noexcept;
    ErrorCode connect(const std::string& name,
                      unsigned int timeout_ms) noexcept;

    // Transfer one length-prefixed message. Receive preserves the output on
    // failure. Timeouts and operating system errors return
    // WINDOW_OPERATION_FAILED.
    ErrorCode send(const std::vector<std::uint8_t>& frame,
                   unsigned int timeout_ms) noexcept;
    ErrorCode receive(std::vector<std::uint8_t>& frame,
                      unsigned int timeout_ms) noexcept;
    void close() noexcept;

    // An unconnected endpoint returns zero. Compare this identifier with the
    // expected local process before sending data that requires access control.
    std::uint32_t peer_process_id() const noexcept;

private:
    void close_locked() noexcept;

    mutable std::mutex mutex_;
    void* handle_ = nullptr;
    std::uint32_t peer_process_id_ = 0;
};

#endif  // _WIN32
#endif  // VIEW_FERRY_OBSERVATION_PIPE_HPP_

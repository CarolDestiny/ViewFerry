// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_READ_ONLY_LINK_HPP_
#define VIEW_FERRY_EXAMPLES_READ_ONLY_LINK_HPP_

#include <cstdio>
#include <view_ferry/observation_pipe.hpp>
#include <view_ferry/observation_read_only.hpp>

namespace demo {
    using namespace view_ferry;
    using Message = ObservationReadOnlyMessage;
    using Kind = ObservationReadOnlyKind;
    using Bytes = std::vector<std::uint8_t>;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr unsigned TIMEOUT = 5000;

    struct Link {
        ObservationPipe pipe;
        std::size_t sent = 0;
        std::size_t received = 0;

        bool send(const Bytes& bytes) noexcept {
            if (pipe.send(bytes, TIMEOUT) != OK) {
                return false;
            }
            sent += 4 + bytes.size();
            return true;
        }

        bool send(const Message& message) noexcept {
            Bytes bytes;
            return observation_read_only_encode(message, bytes) == OK &&
                   send(bytes);
        }

        bool receive(Bytes& bytes) noexcept {
            if (pipe.receive(bytes, TIMEOUT) != OK) {
                return false;
            }
            received += 4 + bytes.size();
            return true;
        }

        bool receive(Message& message) noexcept {
            Bytes bytes;
            return receive(bytes) &&
                   observation_read_only_decode(bytes, message) == OK;
        }
    };

    inline bool same_cursor(const Message& a, const Message& b) noexcept {
        return a.session == b.session && a.window == b.window &&
               a.revision == b.revision;
    }
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_READ_ONLY_LINK_HPP_

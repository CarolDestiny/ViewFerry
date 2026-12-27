// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_REMOTE_SEQUENCE_HPP_
#define VIEW_FERRY_EXAMPLES_REMOTE_SEQUENCE_HPP_

#include <algorithm>
#include <cstdint>
#include <limits>
#include <mutex>
#include <vector>
#include <view_ferry/remote_channel.hpp>

namespace remote {
    // The CLI and the native replica can share one principal. Reserve a new
    // number for each intent, independent of the observed window revision.
    class ActionNumbers {
    public:
        std::uint64_t reserve() noexcept {
            std::lock_guard<std::mutex> lock(mutex_);
            return last_ == (std::numeric_limits<std::uint64_t>::max)()
                       ? 0
                       : ++last_;
        }

        void observe(std::uint64_t number) noexcept {
            std::lock_guard<std::mutex> lock(mutex_);
            last_ = (std::max)(last_, number);
        }

    private:
        std::mutex mutex_;
        std::uint64_t last_ = 0;
    };

    // This sample-specific preface is separate from the VFIA v1 record.
    inline std::vector<std::uint8_t> number_request() {
        return {'V', 'F', 'S', 'Q', 1, 0, 0, 0};
    }

    inline std::vector<std::uint8_t> number_reply(std::uint64_t number) {
        auto result = number_request();
        for (unsigned i = 0; i < 8; ++i) {
            result.push_back(static_cast<std::uint8_t>(number >> (i * 8)));
        }
        return result;
    }

    inline std::uint64_t reserve_number(view_ferry::RemoteChannel& channel,
                                        unsigned timeout_ms) {
        const auto request = number_request();
        std::vector<std::uint8_t> reply;
        constexpr auto OK = view_ferry::ErrorCode::SUCCESS;
        if (channel.send(request, timeout_ms) != OK ||
            channel.receive(reply, timeout_ms) != OK ||
            reply.size() != request.size() + 8 ||
            !std::equal(request.begin(), request.end(), reply.begin())) {
            return 0;
        }
        std::uint64_t result = 0;
        for (unsigned i = 0; i < 8; ++i) {
            result |= static_cast<std::uint64_t>(reply[request.size() + i])
                      << (i * 8);
        }
        return result;
    }
}  // namespace remote

#endif  // VIEW_FERRY_EXAMPLES_REMOTE_SEQUENCE_HPP_

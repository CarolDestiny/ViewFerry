// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_REMOTE_STATION_HPP_
#define VIEW_FERRY_EXAMPLES_REMOTE_STATION_HPP_

#include <cstdint>
#include <memory>
#include <string>
#include <view_ferry/observation_interaction.hpp>

#include "tls.hpp"

namespace remote {
    constexpr unsigned TIMEOUT_MS = 4000;
    constexpr char ADVANCE[] = "Complete task";
    constexpr char RESET[] = "Reset counter";
    constexpr char ALLOWED[] = "Remote actions enabled";
    constexpr char LOCKED[] = "Remote actions paused";
    constexpr char PRIVATE_NOTE[] = "Host only";
    constexpr char HOST_TITLE[] = "ViewFerry | Task station";

    struct Endpoint {
        std::string directory;
        std::string address = "127.0.0.1";
        std::uint16_t port = 45401;
        // Leave placement to the native window system by default.
        int x = -1;
        int y = -1;
    };

    Credentials credentials(const Endpoint& endpoint, const std::string& name);

    // One owner starts and stops the station. Certificates select users.
    // Every worker retires before the controls or their data are released.
    class Station {
    public:
        Station() noexcept;
        ~Station() noexcept;

        Station(const Station&) = delete;
        Station& operator=(const Station&) = delete;

        ErrorCode start(const Endpoint& endpoint, bool allow_actions,
                        bool visible = true) noexcept;
        bool running() const noexcept;
        std::uint16_t port() const noexcept;
        unsigned completed() const noexcept;
        ErrorCode set_actions(bool enabled) noexcept;
        void stop() noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
}  // namespace remote

#endif  // VIEW_FERRY_EXAMPLES_REMOTE_STATION_HPP_

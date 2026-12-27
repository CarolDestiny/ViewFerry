// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_REMOTE_TLS_SOCKET_HPP_
#define VIEW_FERRY_EXAMPLES_REMOTE_TLS_SOCKET_HPP_

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdint>
#include <string>
#include <view_ferry/error.hpp>

namespace remote {
    namespace tls_detail {
        using view_ferry::ErrorCode;
#ifdef _WIN32
        using NativeSocket = SOCKET;
        using AddressSize = int;
        constexpr auto INVALID_SOCKET_VALUE = INVALID_SOCKET;
#else
        using NativeSocket = int;
        using AddressSize = socklen_t;
        constexpr auto INVALID_SOCKET_VALUE = -1;
#endif

        class Socket {
        public:
            Socket() noexcept = default;
            ~Socket() noexcept {
                if (valid()) {
#ifdef _WIN32
                    closesocket(value_);
#else
                    ::close(value_);
#endif
                }
            }
            Socket(const Socket&) = delete;
            Socket& operator=(const Socket&) = delete;

            bool valid() const noexcept {
                return value_ != INVALID_SOCKET_VALUE;
            }

            NativeSocket get() const noexcept { return value_; }
            void adopt(NativeSocket value) noexcept { value_ = value; }

        private:
            NativeSocket value_ = INVALID_SOCKET_VALUE;
        };

        class NetworkRuntime {
        public:
            NetworkRuntime() noexcept {
#ifdef _WIN32
                WSADATA data = {};
                ready_ = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#endif
            }
            ~NetworkRuntime() noexcept {
#ifdef _WIN32
                if (ready_) {
                    WSACleanup();
                }
#endif
            }

            NetworkRuntime(const NetworkRuntime&) = delete;
            NetworkRuntime& operator=(const NetworkRuntime&) = delete;

            bool ready() const noexcept { return ready_; }

        private:
            bool ready_ = true;
        };

        class Deadline {
        public:
            using Clock = std::chrono::steady_clock;

            explicit Deadline(unsigned timeout_ms) noexcept
                : end_(Clock::now() + std::chrono::milliseconds(timeout_ms)) {}

            bool expired() const noexcept { return Clock::now() >= end_; }

            int remaining_millis() const noexcept {
                const auto remaining = end_ - Clock::now();
                if (remaining <= Clock::duration::zero()) {
                    return 0;
                }
                auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    remaining);
                if (ms < remaining) {
                    ++ms;
                }
                return ms.count() > INT_MAX ? INT_MAX
                                            : static_cast<int>(ms.count());
            }

        private:
            const Clock::time_point end_;
        };

        inline int socket_error() noexcept {
#ifdef _WIN32
            return WSAGetLastError();
#else
            return errno;
#endif
        }

        inline bool interrupted(int error) noexcept {
#ifdef _WIN32
            return error == WSAEINTR;
#else
            return error == EINTR;
#endif
        }

        inline bool would_block(int error) noexcept {
#ifdef _WIN32
            return error == WSAEWOULDBLOCK;
#else
            return error == EAGAIN || error == EWOULDBLOCK;
#endif
        }

        inline bool connect_pending(int error) noexcept {
#ifdef _WIN32
            return would_block(error) || error == WSAEINPROGRESS ||
                   interrupted(error);
#else
            return would_block(error) || error == EINPROGRESS ||
                   interrupted(error);
#endif
        }

        inline bool contains_nul(const std::string& text) noexcept {
            return text.find('\0') != std::string::npos;
        }

        inline bool parse_address(const std::string& address,
                                  std::uint16_t port,
                                  sockaddr_in& result) noexcept {
            result = {};
            result.sin_family = AF_INET;
            result.sin_port = htons(port);
            if (address.empty() || contains_nul(address) ||
                inet_pton(AF_INET, address.c_str(), &result.sin_addr) != 1) {
                return false;
            }
            const auto numeric = ntohl(result.sin_addr.s_addr);
            constexpr std::uint32_t MULTICAST_MASK = 0xf0000000u;
            constexpr std::uint32_t MULTICAST_PREFIX = 0xe0000000u;
            return numeric != INADDR_ANY && numeric != INADDR_BROADCAST &&
                   (numeric & MULTICAST_MASK) != MULTICAST_PREFIX;
        }

        inline bool configure(Socket& socket) noexcept {
#ifdef _WIN32
            u_long nonblocking = 1;
            return SetHandleInformation(reinterpret_cast<HANDLE>(socket.get()),
                                        HANDLE_FLAG_INHERIT, 0) &&
                   ioctlsocket(socket.get(), FIONBIO, &nonblocking) == 0;
#else
            return socket.valid();
#endif
        }

        inline bool open_socket(Socket& socket) noexcept {
#ifdef _WIN32
            socket.adopt(WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, nullptr,
                                    0, WSA_FLAG_NO_HANDLE_INHERIT));
#else
            socket.adopt(::socket(AF_INET,
                                  SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK,
                                  IPPROTO_TCP));
#endif
            return socket.valid() && configure(socket);
        }

        inline bool enable_no_delay(NativeSocket socket) noexcept {
            const int on = 1;
            return setsockopt(socket, IPPROTO_TCP, TCP_NODELAY,
                              reinterpret_cast<const char*>(&on),
                              sizeof(on)) == 0;
        }

        inline ErrorCode wait_socket(NativeSocket socket, bool writing,
                                     const Deadline& deadline,
                                     bool probe_only = false) noexcept {
            for (;;) {
                const int ms = probe_only ? 0 : deadline.remaining_millis();
                if (!probe_only && ms == 0) {
                    return ErrorCode::TRANSPORT_TIMEOUT;
                }
#ifdef _WIN32
                fd_set ready = {};
                FD_SET(socket, &ready);
                fd_set failed = {};
                FD_SET(socket, &failed);
                timeval timeout = {ms / 1000, (ms % 1000) * 1000};
                const int count =
                    select(0, writing ? nullptr : &ready,
                           writing ? &ready : nullptr, &failed, &timeout);
#else
                pollfd item = {
                    socket, static_cast<short>(writing ? POLLOUT : POLLIN), 0};
                const int count = poll(&item, 1, ms);
#endif
                if (count > 0) {
                    return !probe_only && deadline.expired()
                               ? ErrorCode::TRANSPORT_TIMEOUT
                               : ErrorCode::SUCCESS;
                }
                if (count < 0 && !interrupted(socket_error())) {
                    return ErrorCode::TRANSPORT_FAILED;
                }
                if (probe_only) {
                    return ErrorCode::TRANSPORT_TIMEOUT;
                }
            }
        }

        inline ErrorCode open_connection(Socket& socket,
                                         const sockaddr_in& address,
                                         const Deadline& deadline) noexcept {
            if (deadline.expired()) {
                return ErrorCode::TRANSPORT_TIMEOUT;
            }
            if (::connect(socket.get(),
                          reinterpret_cast<const sockaddr*>(&address),
                          sizeof(address)) == 0) {
                return ErrorCode::SUCCESS;
            }
            if (!connect_pending(socket_error())) {
                return ErrorCode::TRANSPORT_FAILED;
            }
            const auto status = wait_socket(socket.get(), true, deadline);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            int error = 0;
            AddressSize size = sizeof(error);
            return getsockopt(socket.get(), SOL_SOCKET, SO_ERROR,
                              reinterpret_cast<char*>(&error), &size) == 0 &&
                           error == 0
                       ? ErrorCode::SUCCESS
                       : ErrorCode::TRANSPORT_FAILED;
        }

        inline ErrorCode accept_connection(NativeSocket listener, Socket& next,
                                           const Deadline& deadline) noexcept {
            for (;;) {
                if (deadline.expired()) {
                    return ErrorCode::TRANSPORT_TIMEOUT;
                }
#ifdef _WIN32
                next.adopt(::accept(listener, nullptr, nullptr));
#else
                next.adopt(::accept4(listener, nullptr, nullptr,
                                     SOCK_NONBLOCK | SOCK_CLOEXEC));
#endif
                if (next.valid()) {
                    return configure(next) ? ErrorCode::SUCCESS
                                           : ErrorCode::TRANSPORT_FAILED;
                }
                const auto error = socket_error();
                if (interrupted(error)) {
                    continue;
                }
                if (!would_block(error)) {
                    return ErrorCode::TRANSPORT_FAILED;
                }
                const auto status = wait_socket(listener, false, deadline);
                if (status != ErrorCode::SUCCESS) {
                    return status;
                }
            }
        }
    }  // namespace tls_detail
}  // namespace remote

#endif  // VIEW_FERRY_EXAMPLES_REMOTE_TLS_SOCKET_HPP_

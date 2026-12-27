// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_REMOTE_TLS_HPP_
#define VIEW_FERRY_EXAMPLES_REMOTE_TLS_HPP_

#include <cstdint>
#include <memory>
#include <string>
#include <view_ferry/remote_channel.hpp>

namespace remote {
    using view_ferry::ErrorCode;
    class TlsChannel;
    class TlsListener;

    struct Credentials {
        // PEM trust roots, leaf-first certificate chain and unencrypted key.
        std::string authority;
        std::string certificate;
        std::string private_key;
    };

    struct TlsStatistics {
        // TLS bytes transferred over TCP, including the handshake.
        std::uint64_t written = 0;
        std::uint64_t read = 0;
        // Bytes in successfully transferred records, including length prefixes.
        std::uint64_t sent = 0;
        std::uint64_t received = 0;
    };

    // Lowercase SHA-256 of the first PEM certificate's DER encoding.
    ErrorCode certificate_fingerprint(const std::string& path,
                                      std::string& result) noexcept;

    class TlsChannel final : public view_ferry::RemoteChannel {
    public:
        TlsChannel() noexcept;
        ~TlsChannel() noexcept override;
        TlsChannel(const TlsChannel&) = delete;
        TlsChannel& operator=(const TlsChannel&) = delete;

        // Verify the server chain and its IP SAN during TLS 1.3 setup.
        // The server's client-certificate rejection may arrive on first I/O.
        ErrorCode connect(const Credentials& credentials,
                          const std::string& address, std::uint16_t port,
                          unsigned timeout_ms) noexcept;
        // Server side only, after accept. Run away from the accept loop.
        ErrorCode authenticate(unsigned timeout_ms) noexcept;
        // Available after local peer verification succeeds.
        ErrorCode peer_fingerprint(std::string& result) const noexcept;
        // Record failures after I/O begins discard the connection.
        ErrorCode send(const std::vector<std::uint8_t>& record,
                       unsigned timeout_ms) noexcept override;
        ErrorCode receive(std::vector<std::uint8_t>& record,
                          unsigned timeout_ms) noexcept override;
        // Check for buffered TLS input, socket data or peer closure. Zero
        // probes immediately. This consumes no data and keeps the channel
        // intact on timeout. SUCCESS can precede an incomplete record or EOF.
        ErrorCode wait_readable(unsigned timeout_ms) noexcept;
        // Measured on the channel's owning thread. Retained after close
        // until the channel begins serving a new connection.
        TlsStatistics statistics() const noexcept;
        void close() noexcept;

    private:
        friend class TlsListener;
        struct Impl;
        TlsStatistics statistics_{};
        std::unique_ptr<Impl> impl_;
    };

    class TlsListener {
    public:
        TlsListener() noexcept;
        ~TlsListener() noexcept;
        TlsListener(const TlsListener&) = delete;
        TlsListener& operator=(const TlsListener&) = delete;

        // Bind a numeric unicast IPv4 address. Port zero selects a port.
        ErrorCode listen(const Credentials& credentials,
                         const std::string& address,
                         std::uint16_t port) noexcept;
        std::uint16_t port() const noexcept;
        // The accepted channel still needs authenticate() on its own worker.
        ErrorCode accept(TlsChannel& channel, unsigned timeout_ms) noexcept;
        void close() noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
}  // namespace remote

#endif  // VIEW_FERRY_EXAMPLES_REMOTE_TLS_HPP_

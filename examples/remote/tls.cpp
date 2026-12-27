// SPDX-License-Identifier: Apache-2.0

#include "tls.hpp"

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

#include <algorithm>
#include <array>
#include <memory>
#include <new>
#include <utility>

#include "tls_socket.hpp"

namespace remote {
    namespace {
        using namespace tls_detail;
        using Bytes = std::vector<std::uint8_t>;
        using Fingerprint = std::array<unsigned char, 32>;
        using Context = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;
        using Certificate = std::unique_ptr<X509, decltype(&X509_free)>;
        using Bio = std::unique_ptr<BIO, decltype(&BIO_free)>;
        using BioMethod = std::unique_ptr<BIO_METHOD, decltype(&BIO_meth_free)>;
        using Session = std::unique_ptr<SSL, decltype(&SSL_free)>;

        constexpr auto OK = ErrorCode::SUCCESS;
        constexpr auto FAILED = ErrorCode::TRANSPORT_FAILED;
        constexpr auto TIMEOUT = ErrorCode::TRANSPORT_TIMEOUT;
        constexpr auto REJECTED = ErrorCode::PEER_REJECTED;
        constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;
        constexpr auto STATE = ErrorCode::INVALID_STATE;
        constexpr auto NO_MEMORY = ErrorCode::OUT_OF_MEMORY;
        constexpr std::size_t HEADER_SIZE = 4;
        constexpr std::size_t TLS_CHUNK_SIZE = 16u * 1024u;

        struct Wire {
            NativeSocket socket = INVALID_SOCKET_VALUE;
            TlsStatistics* statistics = nullptr;
        };

        // OpenSSL 3.0's socket BIO does not suppress Linux SIGPIPE.
        // Borrow a native socket in the BIO so every send has local flags.
        int socket_read(BIO* bio, char* data, std::size_t size,
                        std::size_t* read) noexcept {
            BIO_clear_retry_flags(bio);
            *read = 0;
            const auto& wire = *static_cast<Wire*>(BIO_get_data(bio));
            const int count = static_cast<int>(
                (std::min)(size, static_cast<std::size_t>(INT_MAX)));
            const auto result = recv(wire.socket, data, count, 0);
            if (result > 0) {
                *read = static_cast<std::size_t>(result);
                wire.statistics->read += *read;
                return 1;
            }
            if (result < 0) {
                const auto error = socket_error();
                if (would_block(error) || interrupted(error)) {
                    BIO_set_retry_read(bio);
                }
                return -1;
            }
            return 0;  // Orderly EOF.
        }

        int socket_write(BIO* bio, const char* data, std::size_t size,
                         std::size_t* written) noexcept {
            BIO_clear_retry_flags(bio);
            *written = 0;
            const auto& wire = *static_cast<Wire*>(BIO_get_data(bio));
            const int count = static_cast<int>(
                (std::min)(size, static_cast<std::size_t>(INT_MAX)));
#ifdef _WIN32
            constexpr int FLAGS = 0;
#else
            constexpr int FLAGS = MSG_NOSIGNAL;
#endif
            const auto result = send(wire.socket, data, count, FLAGS);
            if (result > 0) {
                *written = static_cast<std::size_t>(result);
                wire.statistics->written += *written;
                return 1;
            }
            if (result < 0) {
                const auto error = socket_error();
                if (would_block(error) || interrupted(error)) {
                    BIO_set_retry_write(bio);
                }
            }
            // The TLS record layer also calls BIO_write. A zero return
            // there can denote a successful empty fragment. Propagate a
            // socket error as a negative result so a partial record cannot
            // be acknowledged or reused during close_notify.
            return -1;
        }

        long socket_control(BIO*, int command, long, void*) noexcept {
            // The BIO does not buffer writes.
            return command == BIO_CTRL_FLUSH ? 1 : 0;
        }

        int no_password(char*, int, int, void*) noexcept { return 0; }

        bool valid_path(const std::string& path) noexcept {
            return !path.empty() && !contains_nul(path);
        }

        bool valid_credentials(const Credentials& credentials) noexcept {
            return valid_path(credentials.authority) &&
                   valid_path(credentials.certificate) &&
                   valid_path(credentials.private_key);
        }

        Context make_context(const Credentials& credentials,
                             bool server) noexcept {
            Context context(SSL_CTX_new(TLS_method()), SSL_CTX_free);
            if (!context) {
                return context;
            }

            SSL_CTX_set_default_passwd_cb(context.get(), no_password);
            SSL_CTX_set_verify(
                context.get(),
                server ? SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT
                       : SSL_VERIFY_PEER,
                nullptr);
            SSL_CTX_set_session_cache_mode(context.get(), SSL_SESS_CACHE_OFF);
            // Require a fresh certificate-authenticated TLS handshake on
            // each connection, with no resumption or early data.
            if (SSL_CTX_set_min_proto_version(context.get(), TLS1_3_VERSION) !=
                    1 ||
                SSL_CTX_set_num_tickets(context.get(), 0) != 1 ||
                SSL_CTX_load_verify_locations(context.get(),
                                              credentials.authority.c_str(),
                                              nullptr) != 1 ||
                SSL_CTX_use_certificate_chain_file(
                    context.get(), credentials.certificate.c_str()) != 1 ||
                SSL_CTX_use_PrivateKey_file(context.get(),
                                            credentials.private_key.c_str(),
                                            SSL_FILETYPE_PEM) != 1 ||
                SSL_CTX_check_private_key(context.get()) != 1) {
                context.reset();
            }
            return context;
        }

        bool digest_certificate(X509* certificate,
                                Fingerprint& digest) noexcept {
            unsigned length = 0;
            return certificate &&
                   X509_digest(certificate, EVP_sha256(), digest.data(),
                               &length) == 1 &&
                   length == digest.size();
        }

        ErrorCode digest_text(const Fingerprint& digest,
                              std::string& result) noexcept {
            constexpr char HEX[] = "0123456789abcdef";
            char text[64];
            for (std::size_t index = 0; index < digest.size(); ++index) {
                const auto byte = digest[index];
                text[2 * index] = HEX[byte >> 4];
                text[2 * index + 1] = HEX[byte & 0xf];
            }
            try {
                std::string next(text, sizeof(text));
                result.swap(next);
                return OK;
            } catch (...) {
                return NO_MEMORY;
            }
        }

        ErrorCode wait_tls(NativeSocket socket, int error,
                           const Deadline& deadline,
                           bool handshaking) noexcept {
            if (error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE) {
                return wait_socket(socket, error == SSL_ERROR_WANT_WRITE,
                                   deadline);
            }
            return handshaking && error == SSL_ERROR_SSL ? REJECTED : FAILED;
        }
    }  // namespace

    struct TlsChannel::Impl {
        NetworkRuntime network;
        Socket socket;
        Wire wire;
        BioMethod method{nullptr, BIO_meth_free};
        Session session{nullptr, SSL_free};
        Fingerprint digest{};
        bool server = false;
        bool ready = false;

        bool configure(SSL_CTX* context, const std::string* ip,
                       TlsStatistics& statistics) noexcept {
            static const int type = BIO_get_new_index();
            if (type < 0) {
                return false;
            }
            method.reset(BIO_meth_new(type | BIO_TYPE_SOURCE_SINK,
                                      "ViewFerry TCP socket"));
            if (!method ||
                BIO_meth_set_read_ex(method.get(), socket_read) != 1 ||
                BIO_meth_set_write_ex(method.get(), socket_write) != 1 ||
                BIO_meth_set_ctrl(method.get(), socket_control) != 1) {
                return false;
            }
            session.reset(SSL_new(context));
            Bio bio(BIO_new(method.get()), BIO_free);
            if (!session || !bio) {
                return false;
            }
            wire.socket = socket.get();
            wire.statistics = &statistics;
            BIO_set_data(bio.get(), &wire);
            BIO_set_init(bio.get(), 1);
            BIO* const socket_bio = bio.release();
            SSL_set_bio(session.get(), socket_bio, socket_bio);
            server = ip == nullptr;
            if (server) {
                SSL_set_accept_state(session.get());
                return true;
            }
            SSL_set_connect_state(session.get());
            return X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(session.get()),
                                                 ip->c_str()) == 1;
        }

        ErrorCode handshake(const Deadline& deadline) noexcept {
            for (;;) {
                if (deadline.expired()) {
                    return TIMEOUT;
                }
                // SSL_get_error relies on an empty queue when the operation
                // starts and must immediately follow the failing call.
                ERR_clear_error();
                const auto status = SSL_do_handshake(session.get());
                if (status == 1) {
                    break;
                }
                const auto error = SSL_get_error(session.get(), status);
                const auto wait = wait_tls(socket.get(), error, deadline, true);
                if (wait != OK) {
                    return wait;
                }
            }
            if (deadline.expired()) {
                return TIMEOUT;
            }
            auto* const peer = SSL_get0_peer_certificate(session.get());
            if (!peer || SSL_get_verify_result(session.get()) != X509_V_OK) {
                return REJECTED;
            }
            // OpenSSL returns a borrowed X509*. The session retains it.
            if (!digest_certificate(peer, digest)) {
                return FAILED;
            }
            ready = true;
            return OK;
        }

        template <typename Byte, typename Operation>
        ErrorCode transfer(Byte* data, std::size_t size,
                           const Deadline& deadline,
                           Operation operation) noexcept {
            while (size != 0) {
                if (deadline.expired()) {
                    return TIMEOUT;
                }
                std::size_t done = 0;
                // A retry uses the same buffer and length. Bounded chunks
                // let the deadline apply even to an always-ready socket.
                const auto chunk = (std::min)(size, TLS_CHUNK_SIZE);
                ERR_clear_error();
                const auto status =
                    operation(session.get(), data, chunk, &done);
                if (status != 1) {
                    const auto error = SSL_get_error(session.get(), status);
                    const auto wait =
                        wait_tls(socket.get(), error, deadline, false);
                    if (wait != OK) {
                        return wait;
                    }
                    continue;
                }
                if (done == 0 || done > chunk) {
                    return FAILED;
                }
                size -= done;
                data += done;
            }
            return deadline.expired() ? TIMEOUT : OK;
        }
    };

    struct TlsListener::Impl {
        NetworkRuntime network;
        Socket socket;
        Context context{nullptr, SSL_CTX_free};
        std::uint16_t port = 0;
    };

    ErrorCode certificate_fingerprint(const std::string& path,
                                      std::string& result) noexcept {
        if (!valid_path(path)) {
            return INVALID;
        }
        Bio file(BIO_new_file(path.c_str(), "rb"), BIO_free);
        if (!file) {
            return FAILED;
        }
        Certificate certificate(
            PEM_read_bio_X509(file.get(), nullptr, no_password, nullptr),
            X509_free);
        Fingerprint digest = {};
        return digest_certificate(certificate.get(), digest)
                   ? digest_text(digest, result)
                   : FAILED;
    }

    TlsChannel::TlsChannel() noexcept = default;
    TlsChannel::~TlsChannel() noexcept { close(); }

    ErrorCode TlsChannel::connect(const Credentials& credentials,
                                  const std::string& address,
                                  std::uint16_t port,
                                  unsigned timeout_ms) noexcept {
        if (impl_) {
            return STATE;
        }
        if (!port || !valid_credentials(credentials)) {
            return INVALID;
        }
        const Deadline deadline(timeout_ms);
        std::unique_ptr<Impl> next(new (std::nothrow) Impl);
        if (!next) {
            return NO_MEMORY;
        }
        if (!next->network.ready()) {
            return FAILED;
        }
        sockaddr_in endpoint = {};
        if (!parse_address(address, port, endpoint)) {
            return INVALID;
        }
        auto context = make_context(credentials, false);
        if (!context || !open_socket(next->socket)) {
            return FAILED;
        }
        if (!enable_no_delay(next->socket.get()) ||
            !next->configure(context.get(), &address, statistics_)) {
            return FAILED;
        }
        statistics_ = {};
        auto status = open_connection(next->socket, endpoint, deadline);
        if (status == OK) {
            status = next->handshake(deadline);
        }
        if (status == OK) {
            impl_ = std::move(next);
        }
        return status;
    }

    ErrorCode TlsChannel::authenticate(unsigned timeout_ms) noexcept {
        if (!impl_ || !impl_->server || impl_->ready) {
            return STATE;
        }
        const auto status = impl_->handshake(Deadline(timeout_ms));
        if (status != OK) {
            impl_.reset();
        }
        return status;
    }

    ErrorCode TlsChannel::peer_fingerprint(std::string& result) const noexcept {
        return impl_ && impl_->ready ? digest_text(impl_->digest, result)
                                     : STATE;
    }

    ErrorCode TlsChannel::send(const Bytes& record,
                               unsigned timeout_ms) noexcept {
        if (!impl_ || !impl_->ready) {
            return STATE;
        }
        if (record.empty() ||
            record.size() > view_ferry::REMOTE_MAX_RECORD_BYTES) {
            return INVALID;
        }
        const Deadline deadline(timeout_ms);
        auto size = record.size();
        std::uint8_t header[HEADER_SIZE];
        for (auto& byte : header) {
            byte = static_cast<std::uint8_t>(size);
            size >>= 8;
        }
        auto status =
            impl_->transfer(header, sizeof(header), deadline, SSL_write_ex);
        if (status == OK) {
            status = impl_->transfer(record.data(), record.size(), deadline,
                                     SSL_write_ex);
        }
        if (status != OK) {
            impl_.reset();
        } else {
            statistics_.sent += record.size() + HEADER_SIZE;
        }
        return status;
    }

    ErrorCode TlsChannel::receive(Bytes& record, unsigned timeout_ms) noexcept {
        if (!impl_ || !impl_->ready) {
            return STATE;
        }
        const Deadline deadline(timeout_ms);
        std::uint8_t header[HEADER_SIZE] = {};
        auto status =
            impl_->transfer(header, sizeof(header), deadline, SSL_read_ex);
        if (status != OK) {
            impl_.reset();
            return status;
        }
        std::uint32_t size = 0;
        for (std::size_t index = 0; index < sizeof(header); ++index) {
            size |= static_cast<std::uint32_t>(header[index]) << (8 * index);
        }
        if (size == 0 || size > view_ferry::REMOTE_MAX_RECORD_BYTES) {
            impl_.reset();
            return ErrorCode::PROTOCOL_ERROR;
        }
        try {
            Bytes next(size);
            status = impl_->transfer(next.data(), next.size(), deadline,
                                     SSL_read_ex);
            if (status == OK) {
                record.swap(next);
                statistics_.received += size + HEADER_SIZE;
                return OK;
            }
        } catch (...) {
            status = NO_MEMORY;
        }
        impl_.reset();
        return status;
    }

    ErrorCode TlsChannel::wait_readable(unsigned timeout_ms) noexcept {
        if (!impl_ || !impl_->ready) {
            return STATE;
        }
        if (SSL_has_pending(impl_->session.get())) {
            return OK;
        }
        return wait_socket(impl_->socket.get(), false, Deadline(timeout_ms),
                           timeout_ms == 0);
    }

    TlsStatistics TlsChannel::statistics() const noexcept {
        return statistics_;
    }

    void TlsChannel::close() noexcept {
        if (impl_ && impl_->ready) {
            // Attempt close_notify once without waiting for the peer.
            ERR_clear_error();
            (void)SSL_shutdown(impl_->session.get());
        }
        impl_.reset();
    }

    TlsListener::TlsListener() noexcept = default;
    TlsListener::~TlsListener() noexcept = default;

    ErrorCode TlsListener::listen(const Credentials& credentials,
                                  const std::string& address,
                                  std::uint16_t port) noexcept {
        if (impl_) {
            return STATE;
        }
        if (!valid_credentials(credentials)) {
            return INVALID;
        }
        std::unique_ptr<Impl> next(new (std::nothrow) Impl);
        if (!next) {
            return NO_MEMORY;
        }
        if (!next->network.ready()) {
            return FAILED;
        }
        sockaddr_in endpoint = {};
        if (!parse_address(address, port, endpoint)) {
            return INVALID;
        }
        next->context = make_context(credentials, true);
        if (!next->context || !open_socket(next->socket)) {
            return FAILED;
        }
        const auto socket = next->socket.get();
        const int on = 1;
#ifdef _WIN32
        constexpr int BIND_OPTION = SO_EXCLUSIVEADDRUSE;
#else
        constexpr int BIND_OPTION = SO_REUSEADDR;
#endif
        if (setsockopt(socket, SOL_SOCKET, BIND_OPTION,
                       reinterpret_cast<const char*>(&on), sizeof(on)) != 0) {
            return FAILED;
        }
        if (::bind(socket, reinterpret_cast<const sockaddr*>(&endpoint),
                   sizeof(endpoint)) != 0 ||
            ::listen(socket, SOMAXCONN) != 0) {
            return FAILED;
        }
        AddressSize size = sizeof(endpoint);
        if (getsockname(socket, reinterpret_cast<sockaddr*>(&endpoint),
                        &size) != 0) {
            return FAILED;
        }
        next->port = ntohs(endpoint.sin_port);
        impl_ = std::move(next);
        return OK;
    }

    std::uint16_t TlsListener::port() const noexcept {
        return impl_ ? impl_->port : 0;
    }

    ErrorCode TlsListener::accept(TlsChannel& channel,
                                  unsigned timeout_ms) noexcept {
        if (!impl_ || channel.impl_) {
            return STATE;
        }
        const Deadline deadline(timeout_ms);
        std::unique_ptr<TlsChannel::Impl> next(new (std::nothrow)
                                                   TlsChannel::Impl);
        if (!next) {
            return NO_MEMORY;
        }
        if (!next->network.ready()) {
            return FAILED;
        }
        const auto status =
            accept_connection(impl_->socket.get(), next->socket, deadline);
        if (status != OK) {
            return status;
        }
        if (!enable_no_delay(next->socket.get()) ||
            !next->configure(impl_->context.get(), nullptr,
                             channel.statistics_)) {
            return FAILED;
        }
        channel.statistics_ = {};
        channel.impl_ = std::move(next);
        return OK;
    }

    void TlsListener::close() noexcept { impl_.reset(); }
}  // namespace remote

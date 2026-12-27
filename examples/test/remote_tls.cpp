// SPDX-License-Identifier: Apache-2.0

#include <openssl/bio.h>
#include <openssl/ssl.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "../remote/tls.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using remote::Credentials;
    using remote::TlsChannel;
    using remote::TlsListener;
    using remote::TlsStatistics;
    using view_ferry::ErrorCode;
    using Bytes = std::vector<std::uint8_t>;
    using Clock = std::chrono::steady_clock;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto STATE = ErrorCode::INVALID_STATE;
    constexpr auto FAILED = ErrorCode::TRANSPORT_FAILED;
    constexpr auto TIMEOUT = ErrorCode::TRANSPORT_TIMEOUT;
    constexpr auto REJECTED = ErrorCode::PEER_REJECTED;
    constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;
    constexpr auto PROTOCOL_ERROR = ErrorCode::PROTOCOL_ERROR;
    constexpr auto MAX_RECORD = view_ferry::REMOTE_MAX_RECORD_BYTES;
    constexpr auto WAIT = 5000u;
    constexpr std::size_t PREFIX_SIZE = 4;
    constexpr char LOOPBACK[] = "127.0.0.1";

    Credentials credentials(const std::string& folder, const char* identity) {
        return {folder + "/ca.pem", folder + "/" + identity + ".pem",
                folder + "/" + identity + ".key"};
    }

    void exchange(TlsListener& listener, const Credentials& server,
                  const Credentials& client) {
        std::string server_fingerprint;
        std::string client_fingerprint;
        VF_CHECK(remote::certificate_fingerprint(server.certificate,
                                                 server_fingerprint) == OK);
        VF_CHECK(remote::certificate_fingerprint(client.certificate,
                                                 client_fingerprint) == OK);
        VF_CHECK(server_fingerprint != client_fingerprint &&
                 server_fingerprint.size() == 64 &&
                 client_fingerprint.size() == 64 &&
                 client_fingerprint.find_first_not_of("0123456789abcdef") ==
                     std::string::npos);
        const Bytes request = {13, 10, 26, 0xff, 0x00, 0x0d};
        Bytes reply(MAX_RECORD);
        for (std::size_t index = 0; index < reply.size(); ++index) {
            reply[index] = static_cast<std::uint8_t>(index % 239);
        }

        std::promise<TlsStatistics> sent;
        auto receipt = sent.get_future();
        std::promise<void> inspected;
        const auto allow_close = inspected.get_future();
        const auto port = listener.port();
        std::thread worker([&] {
            TlsChannel peer;
            VF_CHECK(listener.accept(peer, WAIT) == OK);
            VF_CHECK(peer.statistics().written == 0 &&
                     peer.statistics().read == 0);
            std::string fingerprint = "sentinel";
            VF_CHECK(peer.peer_fingerprint(fingerprint) == STATE &&
                     fingerprint == "sentinel");
            Bytes input{0x55};
            VF_CHECK(peer.send(request, WAIT) == STATE &&
                     peer.receive(input, WAIT) == STATE &&
                     input == Bytes{0x55});
            VF_CHECK(peer.authenticate(WAIT) == OK);
            const auto handshake = peer.statistics();
            VF_CHECK(handshake.written > 0 && handshake.read > 0 &&
                     handshake.sent == 0 && handshake.received == 0);
            VF_CHECK(peer.authenticate(WAIT) == STATE &&
                     peer.peer_fingerprint(fingerprint) == OK &&
                     fingerprint == client_fingerprint);
            VF_CHECK(peer.receive(input, WAIT) == OK && input == request);
            VF_CHECK(peer.send({}, WAIT) == INVALID);
            VF_CHECK(peer.send(reply, WAIT) == OK);
            sent.set_value(peer.statistics());
            allow_close.wait();
        });

        TlsChannel peer;
        VF_CHECK(peer.connect(client, LOOPBACK, port, WAIT) == OK);
        const auto handshake = peer.statistics();
        VF_CHECK(handshake.written > 0 && handshake.read > 0 &&
                 handshake.sent == 0 && handshake.received == 0);
        VF_CHECK(peer.connect(client, LOOPBACK, port, WAIT) == STATE);
        std::string fingerprint;
        VF_CHECK(peer.authenticate(WAIT) == STATE &&
                 peer.peer_fingerprint(fingerprint) == OK &&
                 fingerprint == server_fingerprint);
        VF_CHECK(peer.send(request, WAIT) == OK);
        Bytes received;
        VF_CHECK(peer.receive(received, WAIT) == OK && received == reply);
        const auto client_statistics = peer.statistics();
        const auto server_statistics = receipt.get();
        VF_CHECK(client_statistics.sent == request.size() + PREFIX_SIZE &&
                 client_statistics.received == reply.size() + PREFIX_SIZE);
        VF_CHECK(server_statistics.sent == client_statistics.received &&
                 server_statistics.received == client_statistics.sent);
        VF_CHECK(client_statistics.written == server_statistics.read &&
                 client_statistics.read == server_statistics.written);
        VF_CHECK(client_statistics.written > client_statistics.sent &&
                 client_statistics.read > client_statistics.received &&
                 client_statistics.written > handshake.written &&
                 client_statistics.read > handshake.read);
        inspected.set_value();
        worker.join();
        VF_CHECK(peer.receive(received, WAIT) == FAILED && received == reply);
        VF_CHECK(peer.send(request, WAIT) == STATE);
        const auto after_failure = peer.statistics();
        VF_CHECK(after_failure.sent == client_statistics.sent &&
                 after_failure.received == client_statistics.received &&
                 after_failure.written == client_statistics.written &&
                 after_failure.read >= client_statistics.read);
        peer.close();
        VF_CHECK(peer.statistics().received == after_failure.received);
        VF_CHECK(peer.connect(client, LOOPBACK, port, 0) == TIMEOUT);
        const auto new_attempt = peer.statistics();
        VF_CHECK(new_attempt.written == 0 && new_attempt.read == 0 &&
                 new_attempt.sent == 0 && new_attempt.received == 0);
    }

    using Context = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;
    using Bio = std::unique_ptr<BIO, decltype(&BIO_free_all)>;

    Bio raw_client(std::uint16_t port, const Credentials& credentials,
                   bool with_certificate = true) {
        Context context(SSL_CTX_new(TLS_client_method()), SSL_CTX_free);
        VF_CHECK(context);
        if (with_certificate) {
            VF_CHECK(SSL_CTX_use_certificate_chain_file(
                         context.get(), credentials.certificate.c_str()) == 1 &&
                     SSL_CTX_use_PrivateKey_file(
                         context.get(), credentials.private_key.c_str(),
                         SSL_FILETYPE_PEM) == 1);
        }
        SSL_CTX_set_verify(context.get(), SSL_VERIFY_PEER, nullptr);
        VF_CHECK(SSL_CTX_load_verify_locations(context.get(),
                                               credentials.authority.c_str(),
                                               nullptr) == 1);
        Bio bio(BIO_new_ssl_connect(context.get()), BIO_free_all);
        VF_CHECK(bio);
        SSL* ssl = nullptr;
        VF_CHECK(BIO_get_ssl(bio.get(), &ssl) && ssl);
        VF_CHECK(X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(ssl), LOOPBACK) ==
                 1);
        const auto target = std::string(LOOPBACK) + ":" + std::to_string(port);
        VF_CHECK(BIO_set_conn_hostname(bio.get(), target.c_str()) == 1);
        return bio;
    }

    void lost_reply(TlsListener& listener, const Credentials& client) {
        // A client may leave after its request has arrived but before it
        // reads a receipt. Keep the peer alive until the request is read.
        const auto port = listener.port();
        std::promise<void> accepted;
        const auto read = accepted.get_future();
        std::thread sender([&] {
            TlsChannel channel;
            VF_CHECK(channel.connect(client, LOOPBACK, port, WAIT) == OK);
            VF_CHECK(channel.send({0x10}, WAIT) == OK);
            read.wait();
            channel.close();
        });
        TlsChannel peer;
        Bytes request;
        VF_CHECK(listener.accept(peer, WAIT) == OK &&
                 peer.authenticate(WAIT) == OK &&
                 peer.receive(request, WAIT) == OK && request == Bytes{0x10});
        accepted.set_value();
        sender.join();
        VF_CHECK(peer.wait_readable(WAIT) == OK);

        // TCP can accept a few writes before reporting a reset. A failed
        // socket write can never count as a successful application record.
        const Bytes response(64, 0x20);
        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(3);
        for (;;) {
            const auto before = peer.statistics();
            const auto status = peer.send(response, WAIT);
            const auto after = peer.statistics();
            if (status != OK) {
                VF_CHECK(status == FAILED && after.sent == before.sent);
                VF_CHECK(peer.send(response, WAIT) == STATE);
                break;
            }
            VF_CHECK(after.sent ==
                         before.sent + response.size() + PREFIX_SIZE &&
                     after.written >=
                         before.written + response.size() + PREFIX_SIZE);
            VF_CHECK(std::chrono::steady_clock::now() < deadline);
            std::this_thread::yield();
        }
    }

    void wait_readable(TlsListener& listener, const Credentials& client) {
        const auto port = listener.port();
        std::promise<void> checked_idle;
        const auto ready = checked_idle.get_future();
        const Bytes first = {0x42};
        const Bytes second = {0x17, 0x18};
        std::thread worker([&] {
            TlsChannel peer;
            VF_CHECK(peer.wait_readable(0) == STATE);
            VF_CHECK(listener.accept(peer, WAIT) == OK);
            VF_CHECK(peer.wait_readable(0) == STATE);
            VF_CHECK(peer.authenticate(WAIT) == OK);
            const auto idle = peer.statistics();
            VF_CHECK(peer.wait_readable(0) == TIMEOUT);
            VF_CHECK(peer.wait_readable(30) == TIMEOUT);
            VF_CHECK(peer.statistics().read == idle.read);
            checked_idle.set_value();

            VF_CHECK(peer.wait_readable(WAIT) == OK);
            VF_CHECK(peer.statistics().read == idle.read);
            Bytes output;
            VF_CHECK(peer.receive(output, WAIT) == OK && output == first);
            const auto buffered = peer.statistics();
            VF_CHECK(buffered.read > idle.read);
            VF_CHECK(peer.wait_readable(0) == OK);
            VF_CHECK(peer.wait_readable(WAIT) == OK);
            VF_CHECK(peer.receive(output, WAIT) == OK && output == second);
            // Both length-prefixed records arrived in one TLS record.
            VF_CHECK(peer.statistics().read == buffered.read);
            VF_CHECK(peer.send(first, WAIT) == OK);

            VF_CHECK(peer.wait_readable(WAIT) == OK);
            VF_CHECK(peer.receive(output, WAIT) == FAILED && output == second);
            VF_CHECK(peer.wait_readable(WAIT) == STATE);
        });
        auto peer = raw_client(port, client);
        VF_CHECK(BIO_do_handshake(peer.get()) == 1);
        VF_CHECK(ready.wait_for(std::chrono::milliseconds(WAIT)) ==
                 std::future_status::ready);
        const Bytes combined = {1, 0, 0, 0,         first[0], 2,
                                0, 0, 0, second[0], second[1]};
        std::size_t written = 0;
        VF_CHECK(BIO_write_ex(peer.get(), combined.data(), combined.size(),
                              &written) == 1 &&
                 written == combined.size());
        // Read the framed response before disconnecting, so the server
        // proves it can still write after an idle wait.
        for (auto expected : {1, 0, 0, 0, static_cast<int>(first[0])}) {
            std::uint8_t byte = 0;
            VF_CHECK(BIO_read(peer.get(), &byte, 1) == 1 && byte == expected);
        }
        peer.reset();
        worker.join();
    }

    void raw_input(TlsListener& listener, const Credentials& client,
                   const Bytes& supplied, ErrorCode expected,
                   bool keep_open = false) {
        const auto port = listener.port();
        std::promise<void> finished;
        const auto done = finished.get_future();
        std::thread worker([&] {
            TlsChannel peer;
            VF_CHECK(listener.accept(peer, WAIT) == OK &&
                     peer.authenticate(WAIT) == OK);
            const auto handshake = peer.statistics();
            Bytes output = {0xab};
            const auto start = Clock::now();
            const auto status = peer.receive(output, keep_open ? 120u : WAIT);
            const auto elapsed = Clock::now() - start;
            VF_CHECK(status == expected && output == Bytes{0xab});
            if (keep_open) {
                VF_CHECK(elapsed >= std::chrono::milliseconds(100) &&
                         elapsed < std::chrono::seconds(4));
            }
            VF_CHECK(peer.receive(output, WAIT) == STATE &&
                     output == Bytes{0xab});
            const auto statistics = peer.statistics();
            VF_CHECK(statistics.read > handshake.read && statistics.sent == 0 &&
                     statistics.received == 0);
            finished.set_value();
        });
        auto peer = raw_client(port, client);
        VF_CHECK(BIO_do_handshake(peer.get()) == 1);
        std::size_t written = 0;
        VF_CHECK(BIO_write_ex(peer.get(), supplied.data(), supplied.size(),
                              &written) == 1 &&
                 written == supplied.size());
        if (!keep_open) {
            // Close the TCP connection without a TLS close notification.
            peer.reset();
        }
        done.wait();
        worker.join();
    }

    void missing_certificate(TlsListener& listener, const Credentials& viewer) {
        const auto port = listener.port();
        std::thread worker([&] {
            TlsChannel peer;
            VF_CHECK(listener.accept(peer, WAIT) == OK &&
                     peer.authenticate(WAIT) == REJECTED);
            std::string untouched = "sentinel";
            VF_CHECK(peer.peer_fingerprint(untouched) == STATE &&
                     untouched == "sentinel");
            const auto statistics = peer.statistics();
            VF_CHECK(statistics.written > 0 && statistics.read > 0 &&
                     statistics.sent == 0 && statistics.received == 0);
        });
        auto peer = raw_client(port, viewer, false);
        // TLS 1.3 clients can finish locally before receiving the server's
        // decision on the client certificate.
        if (BIO_do_handshake(peer.get()) == 1) {
            char scratch = 0;
            VF_CHECK(BIO_read(peer.get(), &scratch, 1) <= 0);
        }
        worker.join();
    }

    void untrusted_client(TlsListener& listener, const Credentials& rogue) {
        const auto port = listener.port();
        std::thread worker([&] {
            TlsChannel peer;
            VF_CHECK(listener.accept(peer, WAIT) == OK &&
                     peer.authenticate(WAIT) == REJECTED);
        });
        TlsChannel peer;
        const auto connected = peer.connect(rogue, LOOPBACK, port, WAIT);
        VF_CHECK(connected == OK || connected == REJECTED ||
                 connected == FAILED);
        if (connected == OK) {
            Bytes output{1};
            VF_CHECK(peer.receive(output, WAIT) == FAILED &&
                     output == Bytes{1});
        }
        worker.join();
    }

    void stalled_handshake(TlsListener& listener, const Credentials& client) {
        const auto port = listener.port();
        std::promise<void> accepted;
        const auto ready = accepted.get_future();
        std::thread worker([&] {
            TlsChannel peer;
            VF_CHECK(listener.accept(peer, WAIT) == OK);
            accepted.set_value();
            VF_CHECK(peer.authenticate(120) == TIMEOUT);
        });
        auto idle = raw_client(port, client);
        // Open the TCP stream without entering the SSL BIO.
        BIO* socket = BIO_next(idle.get());
        VF_CHECK(socket && BIO_do_connect(socket) == 1);
        ready.wait();
        worker.join();
    }

    void wrong_server_ip(const std::string& folder) {
        // This fixture's CA and serverAuth are valid, but its IP SAN is
        // 127.0.0.2. Both sockets still use the 127.0.0.1 interface.
        const auto server = credentials(folder, "server");
        const auto viewer = credentials(folder, "viewer");
        TlsListener listener;
        VF_CHECK(listener.listen(server, LOOPBACK, 0) == OK);
        const auto port = listener.port();
        std::thread worker([&] {
            TlsChannel peer;
            VF_CHECK(listener.accept(peer, WAIT) == OK);
            const auto result = peer.authenticate(WAIT);
            VF_CHECK(result == REJECTED || result == FAILED);
        });
        TlsChannel peer;
        VF_CHECK(peer.connect(viewer, LOOPBACK, port, WAIT) == REJECTED);
        worker.join();
    }
}  // namespace

int main(int argc, char** argv) {
    VF_CHECK(argc == 2 || argc == 3);
    const std::string folder = argv[1];
    const auto server = credentials(folder, "server");
    const auto client = credentials(folder, "viewer");
    const auto rogue = credentials(folder, "rogue");

    TlsListener listener;
    TlsChannel unused;
    VF_CHECK(listener.port() == 0 && listener.accept(unused, WAIT) == STATE);
    VF_CHECK(listener.listen(server, "", 0) == INVALID);
    VF_CHECK(listener.listen(server, "0.0.0.0", 0) == INVALID);
    VF_CHECK(listener.listen(server, "255.255.255.255", 0) == INVALID);
    VF_CHECK(listener.listen(server, "224.0.0.1", 0) == INVALID);
    VF_CHECK(listener.listen(server, "localhost", 0) == INVALID);
    VF_CHECK(unused.connect(client, LOOPBACK, 0, WAIT) == INVALID);
    VF_CHECK(listener.listen(server, LOOPBACK, 0) == OK &&
             listener.port() != 0);
    VF_CHECK(listener.listen(server, LOOPBACK, 0) == STATE);
    VF_CHECK(listener.accept(unused, 25) == TIMEOUT);

    lost_reply(listener, client);
    exchange(listener, server, client);
    wait_readable(listener, client);
    missing_certificate(listener, client);
    untrusted_client(listener, rogue);
    stalled_handshake(listener, client);

    raw_input(listener, client, {0, 0, 0, 0}, PROTOCOL_ERROR);
    raw_input(listener, client, {0xff, 0xff, 0xff, 0xff}, PROTOCOL_ERROR);
    raw_input(listener, client, {5, 0}, FAILED);
    raw_input(listener, client, {5, 0, 0, 0, 0x42}, FAILED);
    raw_input(listener, client, {5, 0, 0, 0, 0x42}, TIMEOUT, true);
    listener.close();
    VF_CHECK(listener.port() == 0);
    if (argc == 3) {
        wrong_server_ip(argv[2]);
    }
    return 0;
}

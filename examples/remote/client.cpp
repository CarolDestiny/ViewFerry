// SPDX-License-Identifier: Apache-2.0

#include "client.hpp"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <thread>
#include <utility>
#include <view_ferry/observation_interaction_wire.hpp>
#include <view_ferry/observation_view.hpp>

#include "activity.hpp"
#include "sequence.hpp"
#include "stream.hpp"

namespace remote {
    namespace {
        using namespace view_ferry;
        using Kind = ObservationReadOnlyKind;
        using Status = InteractionStatus;
        constexpr auto OK = ErrorCode::SUCCESS;

        const char* status_name(Status status) noexcept {
            switch (status) {
                case Status::SNAPSHOT:
                    return "snapshot";
                case Status::APPLIED:
                    return "applied";
                case Status::DENIED:
                    return "denied";
                case Status::INVALID_REQUEST:
                    return "invalid";
                case Status::STALE:
                    return "stale";
                case Status::UNAVAILABLE:
                    return "unavailable";
                case Status::CONFLICT:
                    return "conflict";
                case Status::PENDING:
                    return "pending";
                case Status::UNKNOWN:
                    break;
            }
            return "unknown";
        }

        std::string quote(const std::string& input) {
            std::string result(1, '"');
            constexpr char HEX[] = "0123456789abcdef";
            for (const unsigned char byte : input) {
                if (byte < 0x20) {
                    result += "\\u00";
                    result += HEX[byte / 16];
                    result += HEX[byte % 16];
                } else {
                    if (byte == '"' || byte == '\\') {
                        result += '\\';
                    }
                    result += static_cast<char>(byte);
                }
            }
            return result + '"';
        }

        void append_snapshot(std::string& out,
                             const ObservationSnapshot& state) {
            out += ",\"window\":\"" + std::to_string(state.window) +
                   "\",\"revision\":" + std::to_string(state.revision) +
                   ",\"controls\":[";
            bool first = true;
            for (const auto& node : state.controls) {
                if (!first) {
                    out += ',';
                }
                first = false;
                out += "{\"id\":" + std::to_string(node.identity) +
                       ",\"parent\":" + std::to_string(node.parent) +
                       ",\"type\":" + quote(node.type) + ",\"properties\":{";
                bool initial = true;
                for (const auto& field : node.properties) {
                    if (!initial) {
                        out += ',';
                    }
                    initial = false;
                    out += quote(field.name) + ":" + quote(field.value);
                }
                out += "}}";
            }
            out += "]";
        }

        void report(const InteractionResult& result) {
            auto line = std::string("{\"status\":\"") +
                        status_name(result.status) +
                        "\",\"sequence\":" + std::to_string(result.sequence);
            if (result.status == Status::SNAPSHOT) {
                append_snapshot(line, result.snapshot);
                line += ",\"click_targets\":[";
                for (const auto id : result.click_targets) {
                    if (line.back() != '[') {
                        line += ',';
                    }
                    line += std::to_string(id);
                }
                line += "]";
            } else if (result.status == Status::APPLIED) {
                line += ",\"action_revision\":" +
                        std::to_string(result.action_revision) +
                        ",\"result_revision\":" +
                        std::to_string(result.result_revision);
            }
            line += "}";
            std::puts(line.c_str());
            std::fflush(stdout);
        }

        ErrorCode connect(const Client& client, TlsChannel& channel) {
            return channel.connect(
                credentials(client.endpoint, client.identity),
                client.endpoint.address, client.endpoint.port, TIMEOUT_MS);
        }

        ErrorCode transact(TlsChannel& channel,
                           const InteractionRequest& request,
                           InteractionResult& result) {
            std::vector<std::uint8_t> bytes;
            auto status = interaction_encode_request(request, bytes);
            if (status == OK) {
                status = channel.send(bytes, TIMEOUT_MS);
            }
            if (status == OK) {
                status = channel.receive(bytes, TIMEOUT_MS);
            }
            if (status != OK) {
                return status;
            }
            if (interaction_decode_result(bytes.data(), bytes.size(), result) !=
                    OK ||
                result.sequence != request.sequence) {
                return ErrorCode::PROTOCOL_ERROR;
            }
            return OK;
        }

        // One caller owns the connection. Only a query or a reservation
        // can be retried without checking for a previous effect.
        class CommandLink {
        public:
            explicit CommandLink(const Client& client) noexcept
                : client_(client) {}

            ErrorCode query(InteractionResult& state) {
                const bool reused = active_;
                auto result = read(InteractionRequest{}, state);
                if (reused && result == ErrorCode::TRANSPORT_FAILED) {
                    result = read(InteractionRequest{}, state);
                }
                return result;
            }

            bool invoke(ObservationIdentity window,
                        ObservationRevision revision,
                        ObservationIdentity button, InteractionResult& result) {
                if (!window || !button) {
                    return false;
                }
                InteractionRequest request;
                request.kind = InteractionKind::INVOKE;
                request.window = window;
                request.identity = button;
                request.expected_revision = revision;
                request.action = "click";
                request.sequence = next_number();
                if (!request.sequence) {
                    return false;
                }
                if (transact(channel_, request, result) != OK) {
                    reset();
                    request.kind = InteractionKind::RECEIPT;
                    if (read(request, result) != OK) {
                        result = InteractionResult{};
                        result.sequence = request.sequence;
                    }
                }
                return true;
            }

        private:
            ErrorCode open() {
                if (active_) {
                    return OK;
                }
                const auto result = connect(client_, channel_);
                active_ = result == OK;
                return result;
            }

            void reset() noexcept {
                channel_.close();
                active_ = false;
            }

            std::uint64_t next_number() {
                const bool reused = active_;
                if (open() != OK) {
                    return 0;
                }
                auto number = reserve_number(channel_, TIMEOUT_MS);
                if (!number) {
                    reset();
                    if (reused && open() == OK) {
                        number = reserve_number(channel_, TIMEOUT_MS);
                        if (!number) {
                            reset();
                        }
                    }
                }
                return number;
            }

            ErrorCode read(const InteractionRequest& request,
                           InteractionResult& result) {
                auto status = open();
                if (status == OK) {
                    status = transact(channel_, request, result);
                    if (status != OK) {
                        reset();
                    }
                }
                return status;
            }

            const Client& client_;
            TlsChannel channel_;
            bool active_ = false;
        };

        int perform(CommandLink& link, const std::string& button) {
            InteractionResult state;
            if (link.query(state) != OK) {
                std::puts("{\"status\":\"unavailable\"}");
                std::fflush(stdout);
                return 2;
            }
            if (button.empty() || state.status != Status::SNAPSHOT) {
                report(state);
                return state.status == Status::SNAPSHOT ? 0 : 3;
            }
            const auto target = state.find_unique("button", button);
            InteractionResult result;
            if (!target || !state.can_click(target)) {
                result.status = Status::DENIED;
            } else if (!link.invoke(state.snapshot.window,
                                    state.snapshot.revision, target, result)) {
                result.status = Status::UNAVAILABLE;
            }
            report(result);
            return result.status == Status::APPLIED ? 0 : 3;
        }

        class Actions final : public ObservationClickHandler {
        public:
            explicit Actions(const Client& client) : client_(client) {}

            ~Actions() noexcept override {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    stop_ = true;
                }
                ready_.notify_one();
                if (worker_.joinable()) {
                    worker_.join();
                }
            }

            void start() { worker_ = std::thread(&Actions::work, this); }

            void authorize(ObservationIdentity window) noexcept {
                std::lock_guard<std::mutex> lock(mutex_);
                if (window_ != window) {
                    // Disconnect invalidates requests still waiting locally.
                    count_ = 0;
                    window_ = window;
                }
            }

            void on_click(const ObservationClick& event) noexcept override {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (!window_ || count_ == pending_.size()) {
                        return;
                    }
                    pending_[(first_ + count_) % pending_.size()] = event;
                    ++count_;
                }
                ready_.notify_one();
            }

        private:
            void work() noexcept {
                CommandLink link(client_);
                for (;;) {
                    std::unique_lock<std::mutex> lock(mutex_);
                    ready_.wait(lock, [this] { return stop_ || count_; });
                    if (stop_) {
                        return;
                    }
                    const auto next = pending_[first_];
                    const auto window = window_;
                    first_ = (first_ + 1) % pending_.size();
                    --count_;
                    lock.unlock();
                    try {
                        InteractionResult result;
                        if (!link.invoke(window, next.revision, next.identity,
                                         result)) {
                            result.status = Status::UNAVAILABLE;
                        }
                        report(result);
                    } catch (...) {
                        std::fputs("Could not dispatch this click.\n", stderr);
                    }
                }
            }

            const Client& client_;
            std::mutex mutex_;
            std::condition_variable ready_;
            ObservationIdentity window_ = 0;
            std::array<ObservationClick, 16> pending_{};
            std::size_t first_ = 0, count_ = 0;
            bool stop_ = false;
            std::thread worker_;
        };

        void print_page(const ObservationSnapshot& state, Kind kind,
                        const TlsStatistics& stats) {
            auto line = std::string("{\"status\":\"") +
                        (kind == Kind::SNAPSHOT ? "snapshot" : "changes") +
                        "\",\"records_in\":" + std::to_string(stats.received) +
                        ",\"records_out\":" + std::to_string(stats.sent) +
                        ",\"tls_in\":" + std::to_string(stats.read) +
                        ",\"tls_out\":" + std::to_string(stats.written);
            append_snapshot(line, state);
            std::puts((line + "}").c_str());
            std::fflush(stdout);
        }
    }  // namespace

    int command(const Client& client, const std::string& button) {
        CommandLink link(client);
        return perform(link, button);
    }

    int session(const Client& client) {
        CommandLink link(client);
        std::string line;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line == "quit") {
                return 0;
            }
            if (line == "query") {
                (void)perform(link, "");
            } else if (line == "complete" || line == "reset") {
                (void)perform(link, line == "complete" ? ADVANCE : RESET);
            } else {
                std::puts("{\"status\":\"invalid\"}");
                std::fflush(stdout);
            }
        }
        return std::cin.eof() ? 0 : 1;
    }

    int observe(const Client& client, bool display, bool interactive,
                unsigned max_pages) {
        ActivityPainter painter;
        Actions actions(client);
        ObservationView view;
        if (display && (interactive ? view.construct_interactive(actions)
                                    : view.construct()) != OK) {
            return 1;
        }
        if (display && client.endpoint.x >= 0 &&
            view.set_position(client.endpoint.x, client.endpoint.y) != OK) {
            return 1;
        }
        if (display && view.register_painter(ACTIVITY_TYPE, painter) != OK) {
            return 1;
        }
        if (interactive) {
            actions.start();
        }
        Replica replica;
        unsigned failures = 0, pages = 0;
        bool shown = false;
        while (!display || view.is_open()) {
            TlsChannel channel;
            auto status = connect(client, channel);
            if (status == OK) {
                status = replica.begin(channel, display ? &view : nullptr);
            }
            bool first = true;
            InteractionResult grants;
            while (status == OK && (!display || view.is_open())) {
                ObservationReadOnlyMessage offer;
                status = replica.receive(channel, offer);
                if (status != OK) {
                    break;
                }
                if (offer.kind == Kind::FINISH) {
                    return replica.acknowledge(channel) == OK ? 0 : 2;
                }
                const auto& state = replica.snapshot();
                if (display) {
                    if (offer.width &&
                        view.set_size(offer.width, offer.height) != OK) {
                        return view.is_open() ? 1 : 0;
                    }
                    if (interactive &&
                        (first || offer.kind == Kind::SNAPSHOT)) {
                        // The permission switch is host-only. Changing it
                        // causes a gap and a filtered snapshot. Ask the host
                        // for the current grants instead of reading UI text.
                        CommandLink query(client);
                        if (query.query(grants) != OK ||
                            grants.status != Status::SNAPSHOT) {
                            status = ErrorCode::TRANSPORT_FAILED;
                            break;
                        }
                        actions.authorize(grants.click_targets.empty()
                                              ? OBSERVATION_ROOT
                                              : grants.snapshot.window);
                    }
                    const auto updated = interactive
                                             ? view.apply_interactive(
                                                   state, grants.click_targets)
                                             : view.apply(state);
                    if (updated != OK || (!shown && view.show() != OK)) {
                        return view.is_open() ? 1 : 0;
                    }
                    shown = true;
                }
                status = replica.acknowledge(channel);
                if (status != OK) {
                    break;
                }
                first = false;
                failures = 0;
                ++pages;
                if (!display) {
                    print_page(state, offer.kind, channel.statistics());
                }
                if (max_pages && pages >= max_pages) {
                    return 0;
                }
            }
            actions.authorize(OBSERVATION_ROOT);
            if (display && !view.is_open()) {
                return 0;
            }
            if (interactive && shown && view.apply(replica.snapshot()) != OK) {
                return 1;
            }
            if (status == ErrorCode::PEER_REJECTED ||
                status == ErrorCode::PROTOCOL_ERROR || ++failures >= 8) {
                std::fputs("Remote session could not be restored.\n", stderr);
                return 2;
            }
            channel.close();
            std::this_thread::sleep_for(
                std::chrono::milliseconds(250 * failures));
        }
        return 0;
    }
}  // namespace remote

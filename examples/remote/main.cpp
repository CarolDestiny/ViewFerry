// SPDX-License-Identifier: Apache-2.0

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

#include "client.hpp"

namespace {
    int usage() {
        std::fputs(
            "Usage: view_ferry_remote "
            "host|view|control|watch|query|click|session\n"
            "  --dir CERTIFICATE_DIRECTORY [--address IPv4] [--port PORT]\n"
            "  host    [--allow-actions] [--seconds N] [--headless]\n"
            "  host, view, control    [--at X Y]\n"
            "  watch   [--pages N]\n"
            "  session Read query, complete, reset or quit from stdin.\n"
            "  click   --button \"Complete task\"|\"Reset counter\"\n"
            "  clients [--identity viewer|controller|agent]\n"
            "Defaults: 127.0.0.1, port 45401. Only host opens a listener.\n",
            stderr);
        return 1;
    }

    bool number(const std::string& input, unsigned maximum, unsigned& value) {
        if (input.empty()) {
            return false;
        }
        unsigned next = 0;
        for (char ch : input) {
            if (ch < '0' || ch > '9') {
                return false;
            }
            const unsigned digit = static_cast<unsigned>(ch - '0');
            if (next > (maximum - digit) / 10) {
                return false;
            }
            next = 10 * next + digit;
        }
        value = next;
        return true;
    }

    int run(int argc, char** argv) {
        using namespace remote;
        if (argc < 2) {
            return usage();
        }
        const std::string operation = argv[1];
        const bool host = operation == "host";
        const bool control = operation == "control";
        const bool view = operation == "view";
        const bool watch = operation == "watch";
        const bool click = operation == "click";
        if (!host && !control && !view && !watch && !click &&
            operation != "query" && operation != "session") {
            return usage();
        }
        Client client;
        client.identity = control ? "controller" : view ? "viewer" : "agent";
        auto& endpoint = client.endpoint;
        bool allow = false, visible = true;
        unsigned duration = 0, pages = 0;
        std::string button;
        for (int i = 2; i < argc; ++i) {
            const std::string option = argv[i];
            if (host && option == "--allow-actions") {
                allow = true;
                continue;
            }
            if (host && option == "--headless") {
                visible = false;
                continue;
            }
            if (++i == argc || !*argv[i]) {
                return usage();
            }
            const std::string value = argv[i];
            if (option == "--dir") {
                endpoint.directory = value;
            } else if (option == "--address") {
                endpoint.address = value;
            } else if (option == "--port") {
                unsigned port = 0;
                if (!number(value, 65535, port) || (!host && port == 0)) {
                    return usage();
                }
                endpoint.port = static_cast<std::uint16_t>(port);
            } else if ((host || view || control) && option == "--at") {
                unsigned x = 0, y = 0;
                if (++i == argc || !number(value, 32767, x) ||
                    !number(argv[i], 32767, y)) {
                    return usage();
                }
                endpoint.x = static_cast<int>(x);
                endpoint.y = static_cast<int>(y);
            } else if (host && option == "--seconds") {
                if (!number(value, 86400, duration) || !duration) {
                    return usage();
                }
            } else if (!host && option == "--identity" &&
                       (value == "viewer" || value == "controller" ||
                        value == "agent")) {
                client.identity = value;
            } else if (watch && option == "--pages") {
                if (!number(value, 1000000, pages) || !pages) {
                    return usage();
                }
            } else if (click && option == "--button") {
                button = value;
            } else {
                return usage();
            }
        }
        if (endpoint.directory.empty() || (click && button.empty())) {
            return usage();
        }
        if (host) {
            Station station;
            const auto status = station.start(endpoint, allow, visible);
            if (status != ErrorCode::SUCCESS) {
                std::fprintf(stderr, "Station startup failed (0x%08x).\n",
                             static_cast<unsigned>(status));
                return 2;
            }
            std::printf("{\"status\":\"listening\",\"port\":%u}\n",
                        static_cast<unsigned>(station.port()));
            std::fflush(stdout);
            using Clock = std::chrono::steady_clock;
            const auto until = Clock::now() + std::chrono::seconds(duration);
            while (station.running() && (!duration || Clock::now() < until)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            station.stop();
            return 0;
        }
        if (view || control || watch) {
            return observe(client, !watch, control, pages);
        }
        return operation == "session" ? session(client)
                                      : command(client, button);
    }
}  // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (...) {
        std::fputs("Could not run the ViewFerry task station.\n", stderr);
        return 1;
    }
}

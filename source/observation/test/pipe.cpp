// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <future>
#include <string>
#include <vector>
#include <view_ferry/observation_pipe.hpp>
#include <view_ferry/observation_wire.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using view_ferry::ErrorCode;
    using view_ferry::ObservationPipe;

    constexpr unsigned int TIMEOUT_MS = 5000;
    const std::string PIPE_NAME =
        "ViewFerry-pipe-test-" + std::to_string(GetCurrentProcessId());

    int transfer_and_reconnect() {
        ObservationPipe server;
        ObservationPipe client;
        ObservationPipe duplicate;
        const auto pid = GetCurrentProcessId();
        VF_CHECK(server.peer_process_id() == 0);
        VF_CHECK(client.peer_process_id() == 0);
        VF_CHECK(server.listen(PIPE_NAME) == ErrorCode::SUCCESS);
        VF_CHECK(server.listen(PIPE_NAME) == ErrorCode::INVALID_STATE);
        VF_CHECK(duplicate.listen(PIPE_NAME) ==
                 ErrorCode::WINDOW_OPERATION_FAILED);
        VF_CHECK(client.connect(PIPE_NAME, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(server.accept(TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(duplicate.connect(PIPE_NAME, 25) ==
                 ErrorCode::WINDOW_OPERATION_FAILED);
        VF_CHECK(server.accept(TIMEOUT_MS) == ErrorCode::INVALID_STATE);
        VF_CHECK(server.peer_process_id() == pid);
        VF_CHECK(client.peer_process_id() == pid);

        const std::vector<std::uint8_t> request{1, 3, 7, 9};
        std::vector<std::uint8_t> received;
        VF_CHECK(client.send(request, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(server.receive(received, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(received == request);

        std::vector<std::uint8_t> response(1024 * 1024);
        for (std::size_t index = 0; index < response.size(); ++index) {
            response[index] = static_cast<std::uint8_t>(index % 199);
        }
        auto sender = std::async(std::launch::async, [&] {
            return server.send(response, TIMEOUT_MS);
        });
        VF_CHECK(client.receive(received, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(sender.get() == ErrorCode::SUCCESS);
        VF_CHECK(received == response);

        VF_CHECK(client.send(request, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(client.send(request, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(server.receive(received, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(received == request);
        VF_CHECK(server.receive(received, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(received == request);

        client.close();
        client.close();
        VF_CHECK(client.peer_process_id() == 0);
        VF_CHECK(server.receive(received, TIMEOUT_MS) ==
                 ErrorCode::WINDOW_OPERATION_FAILED);
        VF_CHECK(received == request);
        VF_CHECK(server.peer_process_id() == 0);
        VF_CHECK(server.listen(PIPE_NAME) == ErrorCode::SUCCESS);

        auto acceptor = std::async(std::launch::async,
                                   [&] { return server.accept(TIMEOUT_MS); });
        VF_CHECK(client.connect(PIPE_NAME, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(acceptor.get() == ErrorCode::SUCCESS);
        VF_CHECK(client.send({9}, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(server.receive(received, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(received == std::vector<std::uint8_t>{9});
        return 0;
    }

    int errors_and_timeouts() {
        ObservationPipe server;
        ObservationPipe client;
        const std::vector<std::uint8_t> sentinel{42};
        std::vector<std::uint8_t> received = sentinel;
        VF_CHECK(server.listen("") == ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(server.listen("invalid\\name") == ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(server.listen(std::string(65, 'a')) ==
                 ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(client.connect("\\\\remote\\pipe\\target", TIMEOUT_MS) ==
                 ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(server.accept(TIMEOUT_MS) == ErrorCode::INVALID_STATE);
        VF_CHECK(server.send(sentinel, TIMEOUT_MS) == ErrorCode::INVALID_STATE);
        VF_CHECK(server.receive(received, TIMEOUT_MS) ==
                 ErrorCode::INVALID_STATE);
        VF_CHECK(received == sentinel);
        VF_CHECK(client.connect(PIPE_NAME, 25) ==
                 ErrorCode::WINDOW_OPERATION_FAILED);

        VF_CHECK(server.listen(PIPE_NAME) == ErrorCode::SUCCESS);
        VF_CHECK(server.accept(INFINITE) == ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(server.accept(25) == ErrorCode::WINDOW_OPERATION_FAILED);
        VF_CHECK(server.listen(PIPE_NAME) == ErrorCode::SUCCESS);
        VF_CHECK(client.connect(PIPE_NAME, TIMEOUT_MS) == ErrorCode::SUCCESS);
        VF_CHECK(server.accept(TIMEOUT_MS) == ErrorCode::SUCCESS);

        VF_CHECK(server.send({}, TIMEOUT_MS) == ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(server.send(sentinel, INFINITE) ==
                 ErrorCode::INVALID_ARGUMENT);
        const std::vector<std::uint8_t> oversized(
            view_ferry::OBSERVATION_WIRE_MAX_PAYLOAD +
            view_ferry::OBSERVATION_WIRE_HEADER_SIZE + 1);
        VF_CHECK(server.send(oversized, TIMEOUT_MS) ==
                 ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(server.receive(received, 25) ==
                 ErrorCode::WINDOW_OPERATION_FAILED);
        VF_CHECK(received == sentinel);
        VF_CHECK(server.peer_process_id() == 0);
        VF_CHECK(server.receive(received, TIMEOUT_MS) ==
                 ErrorCode::INVALID_STATE);
        return 0;
    }

    int rejected_frame(const std::vector<std::uint8_t>& unfinished_frame,
                       ErrorCode expected_error) {
        ObservationPipe server;
        VF_CHECK(server.listen(PIPE_NAME) == ErrorCode::SUCCESS);
        const auto path = "\\\\.\\pipe\\" + PIPE_NAME;
        const auto client = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr,
                                        OPEN_EXISTING, 0, nullptr);
        VF_CHECK(client != INVALID_HANDLE_VALUE);
        const auto accepted = server.accept(TIMEOUT_MS);
        const auto count = static_cast<DWORD>(unfinished_frame.size());
        DWORD written = 0;
        const auto sent = WriteFile(client, unfinished_frame.data(), count,
                                    &written, nullptr);
        std::vector<std::uint8_t> received{7};
        const auto result = server.receive(received, 25);
        CloseHandle(client);
        VF_CHECK(accepted == ErrorCode::SUCCESS);
        VF_CHECK(sent && written == count);
        VF_CHECK(result == expected_error);
        VF_CHECK(received == std::vector<std::uint8_t>{7});
        VF_CHECK(server.peer_process_id() == 0);
        return 0;
    }
}  // namespace

int main() {
    if (transfer_and_reconnect() != 0 || errors_and_timeouts() != 0 ||
        rejected_frame({0xff, 0xff, 0xff, 0xff}, ErrorCode::INVALID_ARGUMENT) !=
            0 ||
        rejected_frame({4, 0, 0, 0, 7}, ErrorCode::WINDOW_OPERATION_FAILED) !=
            0) {
        return 1;
    }
    return 0;
}

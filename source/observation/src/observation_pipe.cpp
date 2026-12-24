// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <view_ferry/observation_pipe.hpp>
#include <view_ferry/observation_wire.hpp>

namespace view_ferry {
    namespace {
        constexpr char PIPE_PREFIX[] = "\\\\.\\pipe\\";
        constexpr std::size_t MAX_NAME = 64;
        constexpr DWORD PIPE_BUFFER_SIZE = 64 * 1024;
        constexpr std::size_t FRAME_SIZE_BYTES = 4;
        constexpr auto MAX_FRAME =
            OBSERVATION_WIRE_MAX_PAYLOAD + OBSERVATION_WIRE_HEADER_SIZE;

        bool pipe_path(const std::string& name,
                       char (&path)[sizeof(PIPE_PREFIX) + MAX_NAME]) noexcept {
            if (name.empty() || name.size() > MAX_NAME) {
                return false;
            }
            for (const auto c : name) {
                if ((c < 'A' || c > 'Z') && (c < 'a' || c > 'z') &&
                    (c < '0' || c > '9') && c != '.' && c != '_' && c != '-') {
                    return false;
                }
            }
            auto* end = std::copy_n(PIPE_PREFIX, sizeof(PIPE_PREFIX) - 1, path);
            *std::copy(name.begin(), name.end(), end) = '\0';
            return true;
        }

        class Deadline {
        public:
            explicit Deadline(unsigned int timeout_ms) noexcept
                : start_(GetTickCount64()), timeout_(timeout_ms) {}

            DWORD remaining() const noexcept {
                const auto elapsed = GetTickCount64() - start_;
                return elapsed >= timeout_
                           ? 0
                           : timeout_ - static_cast<DWORD>(elapsed);
            }

        private:
            ULONGLONG start_;
            DWORD timeout_;
        };

        class Event {
        public:
            Event() noexcept
                : handle_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
            ~Event() noexcept {
                if (handle_) {
                    CloseHandle(handle_);
                }
            }
            Event(const Event&) = delete;
            Event& operator=(const Event&) = delete;

            HANDLE get() const noexcept { return handle_; }

        private:
            HANDLE handle_;
        };

        bool finish_io(HANDLE pipe, OVERLAPPED& pending,
                       const Deadline& deadline, DWORD& bytes) noexcept {
            if (WaitForSingleObject(pending.hEvent, deadline.remaining()) ==
                WAIT_OBJECT_0) {
                return GetOverlappedResult(pipe, &pending, &bytes, FALSE) != 0;
            }

            CancelIoEx(pipe, &pending);
            // Cancellation is asynchronous. Keep the buffer and operation
            // alive until the kernel reports completion.
            GetOverlappedResult(pipe, &pending, &bytes, TRUE);
            return false;
        }

        template <typename Byte, typename Transfer>
        bool transfer_exact(HANDLE pipe, HANDLE event, const Deadline& deadline,
                            Byte* bytes, std::size_t count,
                            Transfer transfer) noexcept {
            while (count != 0) {
                OVERLAPPED pending = {};
                pending.hEvent = event;
                if (!ResetEvent(event)) {
                    return false;
                }
                DWORD transferred = 0;
                if (!transfer(pipe, bytes, static_cast<DWORD>(count),
                              &transferred, &pending) &&
                    (GetLastError() != ERROR_IO_PENDING ||
                     !finish_io(pipe, pending, deadline, transferred))) {
                    return false;
                }
                if (transferred == 0 || transferred > count) {
                    return false;
                }
                bytes += transferred;
                count -= transferred;
            }
            return true;
        }
    }  // namespace

    ObservationPipe::~ObservationPipe() noexcept { close(); }

    ErrorCode ObservationPipe::listen(const std::string& name) noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        if (handle_) {
            return ErrorCode::INVALID_STATE;
        }
        char path[sizeof(PIPE_PREFIX) + MAX_NAME];
        if (!pipe_path(name, path)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const auto pipe =
            CreateNamedPipeA(path,
                             PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED |
                                 FILE_FLAG_FIRST_PIPE_INSTANCE,
                             PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT |
                                 PIPE_REJECT_REMOTE_CLIENTS,
                             1, PIPE_BUFFER_SIZE, PIPE_BUFFER_SIZE, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        handle_ = pipe;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationPipe::accept(unsigned int timeout_ms) noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!handle_ || peer_process_id_ != 0) {
            return ErrorCode::INVALID_STATE;
        }
        if (timeout_ms == INFINITE) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Deadline deadline(timeout_ms);
        Event event;
        if (!event.get()) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        OVERLAPPED pending = {};
        pending.hEvent = event.get();
        if (!ConnectNamedPipe(handle_, &pending)) {
            const auto failure = GetLastError();
            DWORD transferred = 0;
            if (failure != ERROR_PIPE_CONNECTED &&
                (failure != ERROR_IO_PENDING ||
                 !finish_io(handle_, pending, deadline, transferred))) {
                close_locked();
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
        }
        ULONG process_id = 0;
        if (!GetNamedPipeClientProcessId(handle_, &process_id) ||
            process_id == 0) {
            close_locked();
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        peer_process_id_ = process_id;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationPipe::connect(const std::string& name,
                                       unsigned int timeout_ms) noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        if (handle_) {
            return ErrorCode::INVALID_STATE;
        }
        char path[sizeof(PIPE_PREFIX) + MAX_NAME];
        if (!pipe_path(name, path) || timeout_ms == INFINITE) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Deadline deadline(timeout_ms);
        HANDLE pipe = INVALID_HANDLE_VALUE;
        for (;;) {
            pipe = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                               OPEN_EXISTING,
                               FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT |
                                   SECURITY_IDENTIFICATION,
                               nullptr);
            if (pipe != INVALID_HANDLE_VALUE) {
                break;
            }
            const auto failure = GetLastError();
            const auto remaining = deadline.remaining();
            if ((failure != ERROR_PIPE_BUSY &&
                 failure != ERROR_FILE_NOT_FOUND) ||
                remaining == 0) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            Sleep((std::min)(remaining, DWORD{4}));
        }
        ULONG process_id = 0;
        if (!GetNamedPipeServerProcessId(pipe, &process_id) ||
            process_id == 0) {
            CloseHandle(pipe);
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        handle_ = pipe;
        peer_process_id_ = process_id;
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationPipe::send(const std::vector<std::uint8_t>& frame,
                                    unsigned int timeout_ms) noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!handle_ || peer_process_id_ == 0) {
            return ErrorCode::INVALID_STATE;
        }
        if (frame.empty() || frame.size() > MAX_FRAME ||
            timeout_ms == INFINITE) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Deadline deadline(timeout_ms);
        Event event;
        if (!event.get()) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        std::uint8_t header[FRAME_SIZE_BYTES];
        auto size = frame.size();
        for (auto& byte : header) {
            byte = static_cast<std::uint8_t>(size & 0xffu);
            size >>= 8;
        }
        if (!transfer_exact(handle_, event.get(), deadline, header,
                            sizeof(header), WriteFile) ||
            !transfer_exact(handle_, event.get(), deadline, frame.data(),
                            frame.size(), WriteFile)) {
            close_locked();
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode ObservationPipe::receive(std::vector<std::uint8_t>& frame,
                                       unsigned int timeout_ms) noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!handle_ || peer_process_id_ == 0) {
            return ErrorCode::INVALID_STATE;
        }
        if (timeout_ms == INFINITE) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        Deadline deadline(timeout_ms);
        Event event;
        if (!event.get()) {
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        std::uint8_t header[FRAME_SIZE_BYTES];
        if (!transfer_exact(handle_, event.get(), deadline, header,
                            sizeof(header), ReadFile)) {
            close_locked();
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        std::uint32_t size = 0;
        for (std::size_t index = 0; index < FRAME_SIZE_BYTES; ++index) {
            size |= static_cast<std::uint32_t>(header[index]) << (index * 8);
        }
        if (size == 0 || size > MAX_FRAME) {
            close_locked();
            return ErrorCode::INVALID_ARGUMENT;
        }
        std::vector<std::uint8_t> received;
        try {
            received.resize(size);
        } catch (...) {
            close_locked();
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!transfer_exact(handle_, event.get(), deadline, received.data(),
                            received.size(), ReadFile)) {
            close_locked();
            return ErrorCode::WINDOW_OPERATION_FAILED;
        }
        frame.swap(received);
        return ErrorCode::SUCCESS;
    }

    void ObservationPipe::close() noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        close_locked();
    }

    void ObservationPipe::close_locked() noexcept {
        if (handle_) {
            CloseHandle(handle_);
            handle_ = nullptr;
        }
        peer_process_id_ = 0;
    }

    std::uint32_t ObservationPipe::peer_process_id() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return peer_process_id_;
    }
}  // namespace view_ferry

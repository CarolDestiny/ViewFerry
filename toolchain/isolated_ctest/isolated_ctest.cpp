// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstddef>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

namespace {
    constexpr DWORD LAUNCH_ERROR = 125;

    DWORD fail(const wchar_t* operation) noexcept {
        const DWORD error = GetLastError();
        std::fwprintf(stderr, L"%ls failed (%lu)\n", operation, error);
        return LAUNCH_ERROR;
    }

    class Handle {
    public:
        explicit Handle(HANDLE value) noexcept : value_(value) {}

        ~Handle() noexcept {
            if (valid()) {
                CloseHandle(value_);
            }
        }

        Handle(const Handle&) = delete;
        Handle& operator=(const Handle&) = delete;

        HANDLE get() const noexcept { return value_; }
        bool valid() const noexcept {
            return value_ && value_ != INVALID_HANDLE_VALUE;
        }

    private:
        HANDLE value_;
    };

    class Desktop {
    public:
        explicit Desktop(HDESK value) noexcept : value_(value) {}

        ~Desktop() noexcept {
            if (value_) {
                CloseDesktop(value_);
            }
        }

        Desktop(const Desktop&) = delete;
        Desktop& operator=(const Desktop&) = delete;

        HDESK get() const noexcept { return value_; }

    private:
        HDESK value_;
    };

    std::wstring object_name(HANDLE object) {
        wchar_t name[256] = {};
        if (!object || !GetUserObjectInformationW(object, UOI_NAME, name,
                                                  sizeof(name), nullptr)) {
            return {};
        }
        return name;
    }

    std::wstring quote(const std::wstring& value) {
        std::wstring quoted(1, L'"');
        std::size_t slashes = 0;
        for (wchar_t character : value) {
            if (character == L'\\') {
                ++slashes;
                continue;
            }
            quoted.append(character == L'"' ? 2 * slashes + 1 : slashes, L'\\');
            quoted += character;
            slashes = 0;
        }
        quoted.append(2 * slashes, L'\\');
        return quoted + L'"';
    }

    std::wstring arguments(int argc, wchar_t** argv) {
        std::wstring command;
        for (int i = 0; i < argc; ++i) {
            if (i != 0) {
                command += L' ';
            }
            command += quote(argv[i]);
        }
        return command;
    }

    DWORD run(const wchar_t* executable, const std::wstring& command,
              const std::wstring& desktop_path, HANDLE input, HANDLE output) {
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        std::vector<wchar_t> desktop(desktop_path.begin(), desktop_path.end());
        desktop.push_back(L'\0');
        startup.lpDesktop = desktop.data();
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = input;
        startup.hStdOutput = output;
        startup.hStdError = output;

        std::vector<wchar_t> mutable_command(command.begin(), command.end());
        mutable_command.push_back(L'\0');
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(executable, mutable_command.data(), nullptr,
                            nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr,
                            &startup, &process)) {
            return fail(L"CreateProcessW");
        }
        const Handle process_handle(process.hProcess);
        const Handle thread_handle(process.hThread);
        if (WaitForSingleObject(process_handle.get(), INFINITE) !=
            WAIT_OBJECT_0) {
            return fail(L"WaitForSingleObject");
        }
        DWORD result = 0;
        if (!GetExitCodeProcess(process_handle.get(), &result)) {
            return fail(L"GetExitCodeProcess");
        }
        return result;
    }

    DWORD check_and_run(int argc, wchar_t** argv) {
        // Verify that STARTUPINFO selected the private desktop before running
        // the requested command and letting it inherit that desktop.
        const auto thread_name =
            object_name(GetThreadDesktop(GetCurrentThreadId()));
        const auto station_name = object_name(GetProcessWindowStation());
        const Desktop input(OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS));
        const auto input_name = object_name(input.get());
        std::fwprintf(stderr, L"Test desktop %ls\\%ls, input desktop %ls\n",
                      station_name.c_str(), thread_name.c_str(),
                      input_name.c_str());
        std::fflush(stderr);
        if (thread_name.empty() || station_name.empty() || input_name.empty() ||
            _wcsicmp(thread_name.c_str(), input_name.c_str()) == 0 ||
            _wcsicmp((station_name + L"\\" + thread_name).c_str(), argv[2]) !=
                0) {
            std::fwprintf(
                stderr, L"Desktop isolation check failed. Command skipped.\n");
            return LAUNCH_ERROR;
        }
        return run(argv[3], arguments(argc - 3, argv + 3), argv[2],
                   GetStdHandle(STD_INPUT_HANDLE),
                   GetStdHandle(STD_OUTPUT_HANDLE));
    }

    DWORD launch(int argc, wchar_t** argv) {
        if (argc >= 4 && std::wcscmp(argv[1], L"--check-and-run") == 0) {
            return check_and_run(argc, argv);
        }
        if (argc < 3) {
            std::fwprintf(
                stderr, L"Usage: isolated_ctest <log> <absolute exe> [args]\n");
            return LAUNCH_ERROR;
        }
        const auto station = object_name(GetProcessWindowStation());
        if (station.empty()) {
            return fail(L"Read process window station");
        }
        const auto name = L"ViewFerryTests_" +
                          std::to_wstring(GetCurrentProcessId()) + L"_" +
                          std::to_wstring(GetTickCount64());
        const auto desktop_path = station + L"\\" + name;
        const Desktop desktop(CreateDesktopW(
            name.c_str(), nullptr, nullptr, 0,
            DESKTOP_CREATEWINDOW | DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS,
            nullptr));
        if (!desktop.get()) {
            return fail(L"CreateDesktopW");
        }

        SECURITY_ATTRIBUTES inheritable{sizeof(inheritable), nullptr, TRUE};
        const Handle input(CreateFileW(
            L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
            &inheritable, OPEN_EXISTING, 0, nullptr));
        if (!input.valid()) {
            return fail(L"CreateFileW NUL");
        }
        const Handle output(CreateFileW(argv[1], GENERIC_WRITE, FILE_SHARE_READ,
                                        &inheritable, CREATE_ALWAYS,
                                        FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!output.valid()) {
            return fail(L"CreateFileW log");
        }

        std::wstring self(32768, L'\0');
        const DWORD length = GetModuleFileNameW(
            nullptr, &self[0], static_cast<DWORD>(self.size()));
        if (!length || length == self.size()) {
            return fail(L"GetModuleFileNameW");
        }
        self.resize(length);
        return run(self.c_str(),
                   quote(self) + L" --check-and-run " + quote(desktop_path) +
                       L" " + arguments(argc - 2, argv + 2),
                   desktop_path, input.get(), output.get());
    }
}  // namespace

int wmain(int argc, wchar_t** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX |
                 SEM_NOOPENFILEERRORBOX);
    try {
        return static_cast<int>(launch(argc, argv));
    } catch (...) {
        std::fwprintf(stderr, L"Could not prepare the isolated command.\n");
        return static_cast<int>(LAUNCH_ERROR);
    }
}

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include "interaction.hpp"

namespace interaction_demo {
    Process::~Process() noexcept {
        if (handle_) {
            CloseHandle(handle_);
        }
    }

    std::uint32_t Process::current_id() noexcept {
        return GetCurrentProcessId();
    }

    bool Process::launch(InteractionRole role, bool smoke) {
        std::vector<wchar_t> image(32768);
        const auto length = GetModuleFileNameW(
            nullptr, image.data(), static_cast<DWORD>(image.size()));
        if (handle_ || !length || length >= image.size()) {
            return false;
        }

        const std::wstring path(image.data(), length);
        const auto* kind = endpoint(role);
        const std::string mode(kind);
        auto command = L"\"" + path + L"\" --child " +
                       std::wstring(mode.begin(), mode.end()) + L" " +
                       std::to_wstring(current_id()) +
                       (smoke ? L" --smoke" : L"");

        // Preserve the host desktop when the example runs in isolation.
        wchar_t desktop[256] = {};
        DWORD needed = 0;
        if (!GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),
                                       UOI_NAME, desktop, sizeof(desktop),
                                       &needed)) {
            return false;
        }
        STARTUPINFOW startup = {};
        startup.cb = sizeof(startup);
        startup.lpDesktop = desktop;
        PROCESS_INFORMATION process = {};
        if (!CreateProcessW(path.c_str(), &command[0], nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, nullptr, &startup,
                            &process)) {
            return false;
        }
        CloseHandle(process.hThread);
        handle_ = process.hProcess;
        id_ = process.dwProcessId;
        return true;
    }

    bool Process::exited(unsigned timeout_ms) const noexcept {
        return handle_ &&
               WaitForSingleObject(handle_, timeout_ms) == WAIT_OBJECT_0;
    }

    bool Process::succeeded() const noexcept {
        DWORD code = 1;
        return exited() && GetExitCodeProcess(handle_, &code) && code == 0;
    }
}  // namespace interaction_demo

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <vector>

#include "process.hpp"

namespace demo {
    ViewerProcess::~ViewerProcess() noexcept {
        if (handle_) {
            CloseHandle(handle_);
        }
    }

    std::uint32_t ViewerProcess::host_id() noexcept {
        return GetCurrentProcessId();
    }

    bool ViewerProcess::launch(const std::string& name, bool smoke) {
        std::vector<wchar_t> image(32768);
        const auto length = GetModuleFileNameW(
            nullptr, image.data(), static_cast<DWORD>(image.size()));
        if (!length || length >= image.size()) {
            return false;
        }
        const std::wstring path(image.data(), length);
        const auto sibling = path.substr(0, path.find_last_of(L"\\/") + 1) +
                             L"view_ferry_read_only_viewer.exe";
        auto command = L"\"" + sibling + L"\" " +
                       std::wstring(name.begin(), name.end()) + L" " +
                       std::to_wstring(host_id()) + (smoke ? L" --smoke" : L"");
        // Stay on the host's desktop, including during isolated testing.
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
        if (!CreateProcessW(sibling.c_str(), &command[0], nullptr, nullptr,
                            FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup,
                            &process)) {
            return false;
        }
        CloseHandle(process.hThread);
        handle_ = process.hProcess;
        id_ = process.dwProcessId;
        return true;
    }

    bool ViewerProcess::exited(unsigned int timeout_ms) const noexcept {
        return handle_ &&
               WaitForSingleObject(handle_, timeout_ms) == WAIT_OBJECT_0;
    }

    bool ViewerProcess::finished() const noexcept {
        DWORD code = 1;
        return handle_ && WaitForSingleObject(handle_, 6000) == WAIT_OBJECT_0 &&
               GetExitCodeProcess(handle_, &code) && code == 0;
    }
}  // namespace demo

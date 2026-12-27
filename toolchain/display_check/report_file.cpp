// SPDX-License-Identifier: Apache-2.0

#include "report_file.hpp"

#include <algorithm>
#include <string>

namespace display_check {
    ReportFile::ReportFile(const std::filesystem::path& destination)
        : destination_(destination) {
        const auto flags = GetFileAttributesW(destination_.c_str());
        if (flags != INVALID_FILE_ATTRIBUTES &&
            (flags & FILE_ATTRIBUTE_DIRECTORY)) {
            error_ = ERROR_DIRECTORY;
            return;
        }

        const auto base = destination_.wstring() + L".stage-" +
                          std::to_wstring(GetCurrentProcessId()) + L"-" +
                          std::to_wstring(GetTickCount64()) + L"-";
        for (unsigned index = 0; index < 16; ++index) {
            staging_ = base + std::to_wstring(index);
            handle_ = CreateFileW(staging_.c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle_ != INVALID_HANDLE_VALUE) {
                staged_ = true;
                error_ = ERROR_SUCCESS;
                return;
            }
            error_ = GetLastError();
            if (error_ != ERROR_FILE_EXISTS && error_ != ERROR_ALREADY_EXISTS) {
                return;
            }
        }
    }

    ReportFile::~ReportFile() {
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
        }
        if (staged_) {
            DeleteFileW(staging_.c_str());
        }
    }

    bool ReportFile::publish(std::string_view report) noexcept {
        if (handle_ == INVALID_HANDLE_VALUE) {
            return false;
        }
        while (!report.empty()) {
            const auto chunk = static_cast<DWORD>(
                (std::min<std::size_t>)(report.size(), 65536));
            DWORD written = 0;
            if (!WriteFile(handle_, report.data(), chunk, &written, nullptr)) {
                error_ = GetLastError();
                return false;
            }
            if (!written) {
                error_ = ERROR_WRITE_FAULT;
                return false;
            }
            report.remove_prefix(written);
        }
        if (!FlushFileBuffers(handle_)) {
            error_ = GetLastError();
            return false;
        }
        if (!CloseHandle(handle_)) {
            error_ = GetLastError();
            return false;
        }
        handle_ = INVALID_HANDLE_VALUE;
        if (!MoveFileExW(staging_.c_str(), destination_.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            error_ = GetLastError();
            return false;
        }
        staged_ = false;
        return true;
    }
}  // namespace display_check

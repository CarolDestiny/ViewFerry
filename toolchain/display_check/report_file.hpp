// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_DISPLAY_CHECK_REPORT_FILE_HPP_
#define VIEW_FERRY_DISPLAY_CHECK_REPORT_FILE_HPP_

#include <windows.h>

#include <filesystem>
#include <string_view>

namespace display_check {
    // Stage in the destination directory, then replace only after all bytes
    // have been written and flushed. Clean up our own incomplete file.
    class ReportFile {
    public:
        explicit ReportFile(const std::filesystem::path& destination);
        ~ReportFile();
        ReportFile(const ReportFile&) = delete;
        ReportFile& operator=(const ReportFile&) = delete;

        DWORD error() const noexcept { return error_; }
        bool publish(std::string_view report) noexcept;

    private:
        std::filesystem::path destination_;
        std::filesystem::path staging_;
        HANDLE handle_ = INVALID_HANDLE_VALUE;
        DWORD error_ = ERROR_SUCCESS;
        bool staged_ = false;
    };
}  // namespace display_check

#endif  // VIEW_FERRY_DISPLAY_CHECK_REPORT_FILE_HPP_

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

// MinGW requires the Win32 types before the process status API.
#include <psapi.h>

#include <cstdio>
#include <cstring>
#include <cwchar>
#include <set>
#include <thread>
#include <vector>
#include <view_ferry/main_windows.hpp>

namespace {
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;

    constexpr wchar_t WINDOW_CLASS_NAME[] = L"ViewFerry.MainWindows";
    constexpr unsigned int ITERATIONS = 12;
    constexpr unsigned int WINDOWS_PER_ITERATION = 3;

    BOOL CALLBACK collect_windows(HWND hwnd, LPARAM parameter) {
        DWORD process_id = 0;
        wchar_t class_name[64] = {};
        if (GetWindowThreadProcessId(hwnd, &process_id) == 0 ||
            process_id != GetCurrentProcessId() ||
            GetClassNameW(hwnd, class_name, 64) == 0 ||
            std::wcscmp(class_name, WINDOW_CLASS_NAME) != 0) {
            return TRUE;
        }
        auto& windows = *reinterpret_cast<std::vector<HWND>*>(parameter);
        windows.push_back(hwnd);
        return TRUE;
    }

    std::vector<HWND> current_windows() {
        std::vector<HWND> windows;
        EnumWindows(collect_windows, reinterpret_cast<LPARAM>(&windows));
        return windows;
    }

    SIZE_T gui_resources(DWORD flags) noexcept {
        return static_cast<SIZE_T>(GetGuiResources(GetCurrentProcess(), flags));
    }

    SIZE_T committed_bytes() noexcept {
        PROCESS_MEMORY_COUNTERS counters = {};
        if (GetProcessMemoryInfo(GetCurrentProcess(), &counters,
                                 sizeof(counters)) == FALSE) {
            return 0;
        }
        return static_cast<SIZE_T>(counters.PagefileUsage);
    }

    template <typename Predicate>
    bool wait_until(Predicate ready) noexcept {
        const DWORD start = GetTickCount();
        while (!ready()) {
            if (GetTickCount() - start > 2000) {
                return false;
            }
            std::this_thread::yield();
        }
        return true;
    }
}  // namespace

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main(int argc, char** argv) {
    const bool inactive = argc == 2 && std::strcmp(argv[1], "--inactive") == 0;
    VF_CHECK(argc == 1 || inactive);
    const SIZE_T initial_user_objects = gui_resources(GR_USEROBJECTS);
    const SIZE_T initial_gdi_objects = gui_resources(GR_GDIOBJECTS);
    const SIZE_T initial_committed_bytes = committed_bytes();
    std::set<DWORD> thread_ids;

    for (unsigned int iteration = 0; iteration < ITERATIONS; ++iteration) {
        MainWindows windows[WINDOWS_PER_ITERATION];
        for (unsigned int index = 0; index < WINDOWS_PER_ITERATION; ++index) {
            VF_CHECK(windows[index].construct() == ErrorCode::SUCCESS);
        }

        const auto live_windows = current_windows();
        VF_CHECK(live_windows.size() == WINDOWS_PER_ITERATION);
        for (const HWND hwnd : live_windows) {
            const DWORD thread_id = GetWindowThreadProcessId(hwnd, nullptr);
            VF_CHECK(thread_id != 0);
            thread_ids.insert(thread_id);
            VF_CHECK(thread_id != GetCurrentThreadId());
        }

        for (unsigned int index = 0; index < WINDOWS_PER_ITERATION; ++index) {
            auto& window = windows[index];
            const auto result =
                inactive ? window.show_inactive() : window.show();
            VF_CHECK(result == ErrorCode::SUCCESS);
            if (inactive) {
                bool visible = false;
                VF_CHECK(window.is_visible(visible) == ErrorCode::SUCCESS &&
                         visible);
            }
        }
        for (unsigned int index = 0; index < WINDOWS_PER_ITERATION; ++index) {
            VF_CHECK(windows[index].close() == ErrorCode::SUCCESS);
            VF_CHECK(windows[index].destruct() == ErrorCode::SUCCESS);
        }
        VF_CHECK(wait_until([] { return current_windows().empty(); }));
    }

    const SIZE_T final_user_objects = gui_resources(GR_USEROBJECTS);
    const SIZE_T final_gdi_objects = gui_resources(GR_GDIOBJECTS);
    const SIZE_T final_committed_bytes = committed_bytes();
    std::printf(
        "lifecycle_stress iterations=%u windows_per_iteration=%u "
        "unique_ui_threads=%zu user_objects=%llu->%llu gdi_objects=%llu->%llu "
        "committed_bytes=%llu->%llu\n",
        ITERATIONS, WINDOWS_PER_ITERATION, thread_ids.size(),
        static_cast<unsigned long long>(initial_user_objects),
        static_cast<unsigned long long>(final_user_objects),
        static_cast<unsigned long long>(initial_gdi_objects),
        static_cast<unsigned long long>(final_gdi_objects),
        static_cast<unsigned long long>(initial_committed_bytes),
        static_cast<unsigned long long>(final_committed_bytes));
    return 0;
}

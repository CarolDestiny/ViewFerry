// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <cstdio>
#include <vector>

#include <view_ferry/main_windows.hpp>

namespace {
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;

    struct MonitorArea {
        int x;
        int y;
    };

    BOOL CALLBACK collect_work_areas(HMONITOR monitor, HDC, LPRECT,
                                     LPARAM parameter) {
        MONITORINFO info = {};
        info.cbSize = sizeof(info);
        if (!GetMonitorInfoW(monitor, &info)) {
            return FALSE;
        }
        auto& areas = *reinterpret_cast<std::vector<MonitorArea>*>(parameter);
        areas.push_back({info.rcWork.left, info.rcWork.top});
        return TRUE;
    }

    std::vector<MonitorArea> work_areas() {
        std::vector<MonitorArea> areas;
        EnumDisplayMonitors(nullptr, nullptr, collect_work_areas,
                            reinterpret_cast<LPARAM>(&areas));
        return areas;
    }
}  // namespace

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    MainWindows window;
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);

    const auto areas = work_areas();
    VF_CHECK(!areas.empty());
    for (const auto& area : areas) {
        VF_CHECK(window.set_position(area.x, area.y) == ErrorCode::SUCCESS);
        int x = 0;
        int y = 0;
        VF_CHECK(window.position(x, y) == ErrorCode::SUCCESS);
        VF_CHECK(x == area.x && y == area.y);
    }

    VF_CHECK(window.close() == ErrorCode::SUCCESS);
    VF_CHECK(window.wait_closed() == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}

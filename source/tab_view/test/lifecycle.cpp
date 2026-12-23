// SPDX-License-Identifier: Apache-2.0

#include <cstdio>

#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/tab_view.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    MainWindows window;
    TabView tabs;
    Label first;
    Label second;
    VF_CHECK(tabs.add_page(first, "First") == ErrorCode::SUCCESS);
    VF_CHECK(tabs.add_page(second, "Second") == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(tabs) == ErrorCode::SUCCESS);
    bool attached = false;
    VF_CHECK(first.is_attached(attached) == ErrorCode::SUCCESS && attached);
    VF_CHECK(second.is_attached(attached) == ErrorCode::SUCCESS && attached);
    VF_CHECK(second.is_visible(attached) == ErrorCode::SUCCESS && !attached);
    VF_CHECK(tabs.set_current_index(1) == ErrorCode::SUCCESS);
    VF_CHECK(first.is_visible(attached) == ErrorCode::SUCCESS && !attached);
    VF_CHECK(second.is_visible(attached) == ErrorCode::SUCCESS && attached);
    VF_CHECK(tabs.remove_page(first) == ErrorCode::SUCCESS);
    VF_CHECK(tabs.remove_page(second) == ErrorCode::SUCCESS);
    VF_CHECK(window.detach(tabs) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}

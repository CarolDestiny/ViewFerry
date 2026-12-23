// SPDX-License-Identifier: Apache-2.0

#include <string>

#include <view_ferry/tab_view.hpp>

namespace {
    struct Probe final : view_ferry::Control {};
}

int main() {
    using namespace view_ferry;
    TabView tabs;
    Probe first;
    Probe second;
    std::size_t count = 0;
    std::size_t index = 0;
    std::string title;
    if (tabs.page_count(count) != ErrorCode::SUCCESS || count != 0 ||
        tabs.current_index(index) != ErrorCode::SUCCESS ||
        index != TabView::NO_SELECTION ||
        tabs.add_page(first, "First") != ErrorCode::SUCCESS ||
        tabs.add_page(second, "Second") != ErrorCode::SUCCESS ||
        tabs.page_count(count) != ErrorCode::SUCCESS || count != 2 ||
        tabs.current_index(index) != ErrorCode::SUCCESS || index != 0 ||
        tabs.title(first, title) != ErrorCode::SUCCESS || title != "First" ||
        tabs.set_current_index(1) != ErrorCode::SUCCESS ||
        tabs.current_index(index) != ErrorCode::SUCCESS || index != 1 ||
        tabs.set_current_index(5) != ErrorCode::INVALID_ARGUMENT ||
        tabs.set_title(second, "Updated") != ErrorCode::SUCCESS ||
        tabs.title(second, title) != ErrorCode::SUCCESS || title != "Updated" ||
        tabs.remove_page(first) != ErrorCode::SUCCESS ||
        tabs.current_index(index) != ErrorCode::SUCCESS || index != 0) {
        return 1;
    }
    return 0;
}

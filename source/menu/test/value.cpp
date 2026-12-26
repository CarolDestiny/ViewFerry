// SPDX-License-Identifier: Apache-2.0

#include <string>
#include <vector>

#include <view_ferry/menu.hpp>

int main() {
    using namespace view_ferry;
    Menu menu;
    MenuItem open;
    open.id = "open";
    open.text = "Open";
    MenuItem line;
    line.id = "line";
    line.kind = MenuItemKind::SEPARATOR;
    line.enabled = false;
    MenuItem more;
    more.id = "more";
    more.text = "More";
    more.kind = MenuItemKind::SUBMENU;
    std::vector<MenuItem> items;
    items.push_back(open);
    items.push_back(line);
    items.push_back(more);
    std::vector<MenuItem> read;
    if (menu.set_items(items) != ErrorCode::SUCCESS ||
        menu.items(read) != ErrorCode::SUCCESS || read.size() != 3 ||
        menu.set_checked("open", true) != ErrorCode::SUCCESS ||
        menu.set_enabled("open", false) != ErrorCode::SUCCESS ||
        menu.activate("open") != ErrorCode::INVALID_STATE ||
        menu.activate("line") != ErrorCode::INVALID_STATE ||
        menu.set_items(std::vector<MenuItem>{open, open}) !=
            ErrorCode::INVALID_ARGUMENT) {
        return 1;
    }
    auto invalid = open;
    invalid.id = std::string("open\0other", 10);
    if (menu.set_items({invalid}) != ErrorCode::INVALID_ARGUMENT ||
        menu.items(read) != ErrorCode::SUCCESS || read.size() != 3 ||
        read[0].id != "open" || read[0].enabled || !read[0].checked) {
        return 2;
    }
    return 0;
}

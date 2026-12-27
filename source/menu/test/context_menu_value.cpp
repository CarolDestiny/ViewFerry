// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <view_ferry/context_menu.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    class Anchor : public view_ferry::Control {};
}  // namespace

int main() {
    using namespace view_ferry;

    Anchor anchor;
    MenuItem command;
    command.id = "copy";
    command.text = "Copy";
    std::string selected = "unchanged";
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {command}, selected) ==
             ErrorCode::INVALID_STATE);
    VF_CHECK(selected == "unchanged");

#if defined(_WIN32) || defined(VIEW_FERRY_X11)
    constexpr auto BAD = ErrorCode::INVALID_ARGUMENT;
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {}, selected) == BAD);
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {command, command}, selected) ==
             BAD);

    command.text = std::string("Hidden\0text", 11);
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {command}, selected) == BAD);
    command.text = "\xc3\x28";
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {command}, selected) == BAD);
    command.text = "Copy";

    command.kind = MenuItemKind::SUBMENU;
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {command}, selected) == BAD);
    command.kind = MenuItemKind::SEPARATOR;
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {command}, selected) == BAD);

    command.kind = MenuItemKind::COMMAND;
    command.id = std::string("copy\0other", 10);
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {command}, selected) == BAD);
    command.id.clear();
    VF_CHECK(ContextMenu::show(anchor, {0, 0}, {command}, selected) == BAD);
    VF_CHECK(selected == "unchanged");
#endif
    return 0;
}

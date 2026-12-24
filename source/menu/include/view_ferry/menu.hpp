// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MENU_HPP_
#define VIEW_FERRY_MENU_HPP_

#include <string>
#include <vector>

#include <view_ferry/control.hpp>

namespace view_ferry {
    enum class MenuItemKind;
    enum class MenuActionSource;
    struct MenuItem;
    struct MenuAction;
    class Menu;
}  // namespace view_ferry

enum class view_ferry::MenuItemKind {
    COMMAND,
    SEPARATOR,
    SUBMENU,
};

enum class view_ferry::MenuActionSource {
    MOUSE,
    KEYBOARD,
    AGENT,
};

struct view_ferry::MenuItem {
    std::string id;
    std::string text;
    MenuItemKind kind = MenuItemKind::COMMAND;
    bool enabled = true;
    bool checked = false;
};

struct view_ferry::MenuAction {
    std::string id;
    MenuActionSource source = MenuActionSource::KEYBOARD;
};

class view_ferry::Menu : public view_ferry::Control {
public:
    Menu() noexcept;
    ~Menu() noexcept override;

    ErrorCode set_items(const std::vector<MenuItem>& items) noexcept;
    ErrorCode items(std::vector<MenuItem>& result) const noexcept;
    ErrorCode set_enabled(const std::string& id, bool enabled) noexcept;
    ErrorCode set_checked(const std::string& id, bool checked) noexcept;
    ErrorCode activate(const std::string& id,
                       MenuActionSource source = MenuActionSource::KEYBOARD) noexcept;

protected:
    const char* on_observation_type() const noexcept override { return "menu"; }
    ErrorCode on_observation_attached() noexcept override;
    virtual void on_action(const MenuAction& action) noexcept;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
    void on_mouse_down(const MouseEvent& event) noexcept override;
    void on_mouse_up(const MouseEvent& event) noexcept override;
    void on_mouse_capture_lost() noexcept override;
    void on_key_down(const KeyEvent& event) noexcept override;
    void on_key_up(const KeyEvent& event) noexcept override;
    void on_cancel_interaction() noexcept override;
};

#endif  // VIEW_FERRY_MENU_HPP_

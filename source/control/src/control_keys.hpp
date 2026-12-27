// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CONTROL_KEYS_HPP_
#define VIEW_FERRY_CONTROL_KEYS_HPP_

#include <view_ferry/control.hpp>

#ifdef _WIN32
#include <windows.h>
#elif defined(VIEW_FERRY_X11)
#include <X11/keysym.h>
#endif

namespace view_ferry {
    namespace control_detail {
        inline bool cancel_key(const KeyEvent& event) noexcept {
            if (event.repeat || event.shift || event.control) {
                return false;
            }
#ifdef _WIN32
            return event.key == VK_ESCAPE && !(GetKeyState(VK_MENU) & 0x8000) &&
                   !(GetKeyState(VK_LWIN) & 0x8000) &&
                   !(GetKeyState(VK_RWIN) & 0x8000);
#elif defined(VIEW_FERRY_X11)
            return event.key == XK_Escape;
#else
            return false;
#endif
        }
    }  // namespace control_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_CONTROL_KEYS_HPP_

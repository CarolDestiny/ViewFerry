// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_X11_REQUESTS_HPP_
#define VIEW_FERRY_X11_REQUESTS_HPP_

#include <xcb/xcb.h>

#include <cstdlib>
#include <cstring>
#include <memory>

namespace view_ferry {
    namespace main_windows_detail {
        template <class T>
        std::unique_ptr<T, decltype(&std::free)> reply(T* value) noexcept {
            return {value, &std::free};
        }

        inline bool checked(xcb_connection_t* connection,
                            xcb_void_cookie_t cookie) noexcept {
            auto error = reply(xcb_request_check(connection, cookie));
            return !error && !xcb_connection_has_error(connection);
        }

        inline xcb_atom_t atom(xcb_connection_t* connection,
                               const char* name) noexcept {
            auto result = reply(xcb_intern_atom_reply(
                connection,
                xcb_intern_atom(connection, 0, std::strlen(name), name),
                nullptr));
            return result ? result->atom : XCB_NONE;
        }
    }  // namespace main_windows_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_X11_REQUESTS_HPP_

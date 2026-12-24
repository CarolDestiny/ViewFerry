// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_WIN32_MESSAGE_IDS_HPP_
#define VIEW_FERRY_WIN32_MESSAGE_IDS_HPP_

#include <windows.h>

namespace view_ferry {
    namespace main_windows_detail {
        constexpr UINT DISPATCH_COMMAND = WM_APP + 1;

        constexpr UINT REFLOW = WM_APP + 2;
        enum class CommandType {
            SET_THEME,
            QUERY_THEME,
            NEED_CREATE_WINDOW,
            NEED_DESTROY_RUNTIME,
            NEED_CLOSE_WINDOW,
            SET_VISIBILITY,
            QUERY_VISIBILITY,
            SET_TITLE,
            QUERY_TITLE,
            SET_POSITION,
            QUERY_POSITION,
            SET_SIZE,
            QUERY_SIZE,
            QUERY_STATE,
            QUERY_OBSERVATION_SNAPSHOT,
            QUERY_OBSERVATION_SUBSCRIBE,
            QUERY_OBSERVATION_CHANGES,
            QUERY_OBSERVATION_PREPARE,
            INTERACT,
            ATTACH_CONTROL,
            DETACH_CONTROL,
            SET_CONTROL_LAYOUT,
            CLEAR_CONTROL_LAYOUT,
            RELAYOUT,
            CONTROL_REQUEST,
        };
    }  // namespace main_windows_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_WIN32_MESSAGE_IDS_HPP_

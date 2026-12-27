// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_REPLICA_VALUES_HPP_
#define VIEW_FERRY_REPLICA_VALUES_HPP_

#include <cstdint>
#include <memory>
#include <string>
#include <view_ferry/label.hpp>

namespace view_ferry {
    namespace observation_view_detail {
        enum class Kind {
            LABEL,
            PROGRESS_BAR,
            BUTTON,
            CHECK_BOX,
            TEXT_EDIT,
            COMBO_BOX,
            TOGGLE_SWITCH,
            RADIO_BUTTON,
            SLIDER,
            SEPARATOR,
            STATUS_BAR,
            PANEL,
            TOOLBAR,
            CUSTOM,
            PLACEHOLDER
        };

        struct Values {
            std::string text;
            LabelStyle label_style = LabelStyle::BODY;
            // A progress value may use the full unsigned range. Sliders
            // accept negative bounds. Parse each with its native limits.
            std::int64_t minimum = 0;
            std::int64_t maximum = 100;
            std::int64_t value = 0;
            unsigned int step = 1;
            bool checked = false;
            bool vertical = false;
            bool editable = false;
            bool progress_visible = false;
        };

        std::unique_ptr<Control> make_passive(Kind kind) noexcept;
        bool requires_disable(Kind kind) noexcept;
        ErrorCode apply_values(Control& control, Kind kind, const Values& next,
                               const Values* previous) noexcept;
    }  // namespace observation_view_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_REPLICA_VALUES_HPP_

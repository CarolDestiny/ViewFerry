// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_LIST_VIEW_HPP_
#define VIEW_FERRY_LIST_VIEW_HPP_

#include <cstddef>
#include <view_ferry/control.hpp>
#include <view_ferry/item_model.hpp>

namespace view_ferry {
    class ListView;
}

class view_ferry::ListView : public view_ferry::Control {
public:
    static constexpr std::size_t NO_SELECTION = static_cast<std::size_t>(-1);

    ListView() noexcept;
    ~ListView() noexcept override;

    ErrorCode set_model(ItemModel* model) noexcept;
    ErrorCode has_model(bool& result) const noexcept;
    ErrorCode refresh() noexcept;
    ErrorCode item_count(std::size_t& result) const noexcept;
    // The revision of the displayed snapshot, or zero without a model.
    ErrorCode model_revision(ModelRevision& result) const noexcept;
    ErrorCode set_current_index(std::size_t index) noexcept;
    ErrorCode current_index(std::size_t& result) const noexcept;
    ErrorCode selected_item(ModelItem& result) const noexcept;

protected:
    const char* on_observation_type() const noexcept override {
        return "list_view";
    }
    ErrorCode on_observation_attached() noexcept override;
    void on_destroy() noexcept override;

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
    void on_key_down(const KeyEvent& event) noexcept override;
    void on_mouse_down(const MouseEvent& event) noexcept override;
};

#endif  // VIEW_FERRY_LIST_VIEW_HPP_

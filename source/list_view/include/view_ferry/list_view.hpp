// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_LIST_VIEW_HPP_
#define VIEW_FERRY_LIST_VIEW_HPP_

#include <cstddef>
#include <string>
#include <view_ferry/control.hpp>
#include <view_ferry/item_model.hpp>

namespace view_ferry {
    struct ListSelection;
    class ListView;
}  // namespace view_ferry

struct view_ferry::ListSelection {
    std::size_t index = static_cast<std::size_t>(-1);
    ModelItem item;
    ModelRevision revision = 0;
};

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
    ErrorCode set_current_key(const std::string& key) noexcept;
    ErrorCode current_index(std::size_t& result) const noexcept;
    ErrorCode selected_item(ModelItem& result) const noexcept;
    ErrorCode selection(ListSelection& result) const noexcept;

protected:
    ErrorCode on_measure(int available_width,
                         ControlSize& result) const noexcept override;
    const char* on_observation_type() const noexcept override {
        return "list_view";
    }
    ErrorCode on_observation_attached() noexcept override;
    void on_destroy() noexcept override;
    // Runs on the window thread when attached, or the caller when detached.
    // An index of NO_SELECTION indicates that the selection was cleared.
    virtual void on_selection_changed(std::size_t index) noexcept;
    // F2 requests an editor for the current selection on the window thread.
    virtual void on_edit_requested() noexcept {}

private:
    struct Impl;
    Impl* impl_;

    ErrorCode on_create() noexcept override;
    void on_key_down(const KeyEvent& event) noexcept override;
    void on_mouse_down(const MouseEvent& event) noexcept override;
    bool on_mouse_wheel(int delta) noexcept override;
};

#endif  // VIEW_FERRY_LIST_VIEW_HPP_

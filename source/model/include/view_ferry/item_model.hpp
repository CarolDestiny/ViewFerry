// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_ITEM_MODEL_HPP_
#define VIEW_FERRY_ITEM_MODEL_HPP_

#include <string>
#include <view_ferry/model.hpp>

namespace view_ferry {
    struct ModelItem;
    class MutableItemModel;
}  // namespace view_ferry

struct view_ferry::ModelItem {
    std::string key;
    std::string text;
    bool enabled = true;
};

class view_ferry::MutableItemModel final : public ItemModel {
public:
    MutableItemModel() noexcept;
    ~MutableItemModel() noexcept override;

    MutableItemModel(const MutableItemModel&) = delete;
    MutableItemModel& operator=(const MutableItemModel&) = delete;
    MutableItemModel(MutableItemModel&&) = delete;
    MutableItemModel& operator=(MutableItemModel&&) = delete;

    ErrorCode item_count(std::size_t& result) const noexcept override;
    ErrorCode snapshot(std::vector<ModelItem>& items,
                       ModelRevision& revision) const noexcept override;
    ErrorCode item(std::size_t index,
                   ModelItem& result) const noexcept override;
    ErrorCode insert(std::size_t index, const ModelItem& item,
                     ModelChange& change) noexcept override;
    ErrorCode update(std::size_t index, const ModelItem& item,
                     ModelChange& change) noexcept override;
    // Update only if expected matches the current model revision.
    ErrorCode update_if_revision(std::size_t index, const ModelItem& item,
                                 ModelRevision expected,
                                 ModelChange& change) noexcept;
    ErrorCode remove(std::size_t index, ModelChange& change) noexcept override;
    // Remove only if expected_revision matches the current model revision.
    ErrorCode remove_if_revision(std::size_t index,
                                 ModelRevision expected_revision,
                                 ModelChange& change) noexcept;
    ErrorCode clear(ModelChange& change) noexcept override;
    ErrorCode subscribe(ModelObserver& observer,
                        ModelSubscription& subscription) noexcept override;
    ErrorCode changes_since(
        ModelRevision after,
        std::vector<ModelChange>& result) const noexcept override;
    ModelRevision revision() const noexcept override;

private:
    struct Impl;
    Impl* impl_;
};

#endif  // VIEW_FERRY_ITEM_MODEL_HPP_

// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_ITEM_MODEL_HPP_
#define VIEW_FERRY_ITEM_MODEL_HPP_

#include <string>
#include <view_ferry/model.hpp>

namespace view_ferry {
    struct ModelItem {
        std::string key;
        std::string text;
        bool enabled = true;
    };

    class MutableItemModel final : public ItemModel {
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
        ErrorCode remove(std::size_t index,
                         ModelChange& change) noexcept override;
        ErrorCode clear(ModelChange& change) noexcept override;
        ErrorCode subscribe(ModelObserver& observer,
                            ModelSubscription& subscription) noexcept override;
        ErrorCode changes_since(
            ModelRevision after, std::vector<ModelChange>& result) const noexcept override;
        ModelRevision revision() const noexcept override;

    private:
        struct Impl;
        Impl* impl_;
    };
}  // namespace view_ferry

#endif  // VIEW_FERRY_ITEM_MODEL_HPP_

// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_VALUE_MODEL_HPP_
#define VIEW_FERRY_VALUE_MODEL_HPP_

#include <view_ferry/model.hpp>

namespace view_ferry {
    class MutableValueModel final : public ValueModel {
    public:
        explicit MutableValueModel(const ModelValue& initial = ModelValue()) noexcept;
        ~MutableValueModel() noexcept override;

        MutableValueModel(const MutableValueModel&) = delete;
        MutableValueModel& operator=(const MutableValueModel&) = delete;
        MutableValueModel(MutableValueModel&&) = delete;
        MutableValueModel& operator=(MutableValueModel&&) = delete;

        ErrorCode read(ModelValue& result) const noexcept override;
        ErrorCode snapshot(ModelValue& value,
                           ModelRevision& revision) const noexcept override;
        ErrorCode write(const ModelValue& value,
                        ModelChange& change) noexcept override;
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

#endif  // VIEW_FERRY_VALUE_MODEL_HPP_

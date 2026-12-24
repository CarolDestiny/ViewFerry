// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MODEL_HPP_
#define VIEW_FERRY_MODEL_HPP_

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <view_ferry/error.hpp>

namespace view_ferry {
    using ModelRevision = std::uint64_t;

    enum class ModelChangeKind : std::uint8_t {
        VALUE,
        INSERT,
        REMOVE,
        UPDATE,
        RESET,
    };

    struct ModelChange {
        ModelRevision revision = 0;
        ModelChangeKind kind = ModelChangeKind::RESET;
        std::size_t index = 0;
        std::size_t count = 0;
    };

    enum class ModelValueKind : std::uint8_t {
        EMPTY,
        BOOLEAN,
        INTEGER,
        REAL,
        TEXT,
    };

    struct ModelValue {
        ModelValueKind kind = ModelValueKind::EMPTY;
        bool boolean_value = false;
        std::int64_t integer_value = 0;
        double real_value = 0.0;
        std::string text_value;
    };

    struct ModelItem;

    class ModelObserver {
    public:
        virtual ~ModelObserver() noexcept {}
        virtual void on_model_change(const ModelChange& change) noexcept = 0;
    };

    struct ModelSubscriptionState;

    class ModelSubscription {
    public:
        ModelSubscription() noexcept = default;
        ~ModelSubscription() noexcept;

        ModelSubscription(const ModelSubscription&) = delete;
        ModelSubscription& operator=(const ModelSubscription&) = delete;
        ModelSubscription(ModelSubscription&& other) noexcept;
        ModelSubscription& operator=(ModelSubscription&& other) noexcept;

        ErrorCode reset() noexcept;
        bool active() const noexcept;

    private:
        friend class ValueModel;
        friend class ItemModel;
        friend class MutableValueModel;
        friend class MutableItemModel;
        void install(std::shared_ptr<ModelSubscriptionState> state) noexcept;
        mutable std::mutex mutex_;
        std::shared_ptr<ModelSubscriptionState> state_;
    };

    class ValueModel {
    public:
        virtual ~ValueModel() noexcept {}

        ValueModel(const ValueModel&) = delete;
        ValueModel& operator=(const ValueModel&) = delete;
        ValueModel(ValueModel&&) = delete;
        ValueModel& operator=(ValueModel&&) = delete;

        virtual ErrorCode read(ModelValue& result) const noexcept = 0;
        // Returns the revision associated with the current value snapshot.
        // Legacy implementations that do not override this method report zero.
        virtual ModelRevision revision() const noexcept { return 0; }
        // Override to read the pair under one lock. The default checks for
        // concurrent writes and also supports legacy revision-zero models.
        virtual ErrorCode snapshot(ModelValue& value,
                                   ModelRevision& revision) const noexcept;
        virtual ErrorCode write(const ModelValue& value,
                                ModelChange& change) noexcept = 0;
        virtual ErrorCode subscribe(ModelObserver& observer,
                                    ModelSubscription& subscription) noexcept = 0;
        virtual ErrorCode changes_since(
            ModelRevision after, std::vector<ModelChange>& result) const noexcept = 0;

    protected:
        ValueModel() noexcept = default;
    };

    class ItemModel {
    public:
        virtual ~ItemModel() noexcept {}

        ItemModel(const ItemModel&) = delete;
        ItemModel& operator=(const ItemModel&) = delete;
        ItemModel(ItemModel&&) = delete;
        ItemModel& operator=(ItemModel&&) = delete;

        virtual ErrorCode item_count(std::size_t& result) const noexcept = 0;
        // Returns the revision associated with the current item snapshot.
        // Legacy implementations that do not override this method report zero.
        virtual ModelRevision revision() const noexcept { return 0; }
        virtual ErrorCode snapshot(std::vector<ModelItem>& items,
                                   ModelRevision& revision) const noexcept;
        virtual ErrorCode item(std::size_t index,
                               struct ModelItem& result) const noexcept = 0;
        virtual ErrorCode insert(std::size_t index, const struct ModelItem& item,
                                 ModelChange& change) noexcept = 0;
        virtual ErrorCode update(std::size_t index, const struct ModelItem& item,
                                 ModelChange& change) noexcept = 0;
        virtual ErrorCode remove(std::size_t index,
                                 ModelChange& change) noexcept = 0;
        virtual ErrorCode clear(ModelChange& change) noexcept = 0;
        virtual ErrorCode subscribe(ModelObserver& observer,
                                    ModelSubscription& subscription) noexcept = 0;
        virtual ErrorCode changes_since(
            ModelRevision after, std::vector<ModelChange>& result) const noexcept = 0;

    protected:
        ItemModel() noexcept = default;
    };
}  // namespace view_ferry

#endif  // VIEW_FERRY_MODEL_HPP_

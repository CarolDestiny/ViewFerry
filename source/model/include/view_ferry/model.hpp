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

    enum class ModelChangeKind : std::uint8_t;
    struct ModelChange;
    enum class ModelValueKind : std::uint8_t;
    struct ModelValue;
    struct ModelItem;
    class ModelObserver;
    struct ModelSubscriptionState;
    class ModelSubscription;
    class ModelChangeSource;
    class ValueModel;
    class ItemModel;
}  // namespace view_ferry

enum class view_ferry::ModelChangeKind : std::uint8_t {
    VALUE,
    INSERT,
    REMOVE,
    UPDATE,
    RESET,
};

struct view_ferry::ModelChange {
    ModelRevision revision = 0;
    ModelChangeKind kind = ModelChangeKind::RESET;
    std::size_t index = 0;
    std::size_t count = 0;
};

enum class view_ferry::ModelValueKind : std::uint8_t {
    EMPTY,
    BOOLEAN,
    INTEGER,
    REAL,
    TEXT,
};

struct view_ferry::ModelValue {
    ModelValueKind kind = ModelValueKind::EMPTY;
    bool boolean_value = false;
    std::int64_t integer_value = 0;
    double real_value = 0.0;
    std::string text_value;
};

class view_ferry::ModelObserver {
public:
    virtual ~ModelObserver() noexcept {}
    // Borrowed for the callback. Copy the change to keep it afterwards.
    virtual void on_model_change(const ModelChange& change) noexcept = 0;
};

class view_ferry::ModelSubscription {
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
    friend class ModelChangeSource;
    friend class MutableValueModel;
    friend class MutableItemModel;
    void install(std::shared_ptr<ModelSubscriptionState> state) noexcept;
    mutable std::mutex mutex_;
    std::shared_ptr<ModelSubscriptionState> state_;
};

// Record under the model lock. Notify after unlocking.
class view_ferry::ModelChangeSource {
public:
    ModelChangeSource() noexcept;
    ~ModelChangeSource() noexcept;

    ModelChangeSource(const ModelChangeSource&) = delete;
    ModelChangeSource& operator=(const ModelChangeSource&) = delete;

    ErrorCode subscribe(ModelObserver& observer,
                        ModelSubscription& subscription) noexcept;
    ErrorCode record(ModelChange& change) noexcept;
    ErrorCode notify_through(ModelRevision revision) noexcept;
    ModelRevision revision() const noexcept;
    ErrorCode changes_since(ModelRevision after,
                            std::vector<ModelChange>& result) const noexcept;

private:
    struct Impl;
    Impl* impl_;
};

class view_ferry::ValueModel {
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
        ModelRevision after,
        std::vector<ModelChange>& result) const noexcept = 0;

protected:
    ValueModel() noexcept = default;
};

class view_ferry::ItemModel {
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
        ModelRevision after,
        std::vector<ModelChange>& result) const noexcept = 0;

protected:
    ItemModel() noexcept = default;
};

#endif  // VIEW_FERRY_MODEL_HPP_

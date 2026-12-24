// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <thread>
#include <vector>

#include <view_ferry/item_model.hpp>
#include <view_ferry/value_model.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    class Observer final : public view_ferry::ModelObserver {
    public:
        void on_model_change(
            const view_ferry::ModelChange& change) noexcept override {
            last_revision.store(change.revision, std::memory_order_release);
            ++notifications;
        }

        std::atomic<view_ferry::ModelRevision> last_revision{0};
        std::atomic<int> notifications{0};
    };
}

int main() {
    using namespace view_ferry;

    ModelValue initial;
    initial.kind = ModelValueKind::TEXT;
    initial.text_value = "initial";
    MutableValueModel values(initial);
    const ValueModel& value_interface = values;
    VF_CHECK(value_interface.revision() == 0);
    Observer value_observer;
    ModelSubscription value_subscription;
    ModelChange change;
    VF_CHECK(values.subscribe(value_observer, value_subscription) ==
             ErrorCode::SUCCESS);

    ModelValue next = initial;
    next.text_value = "updated";
    VF_CHECK(values.write(next, change) == ErrorCode::SUCCESS &&
             change.revision == 1 && values.revision() == 1 &&
             value_interface.revision() == 1 &&
             value_observer.notifications.load() == 1);
    std::vector<ModelChange> history;
    VF_CHECK(values.changes_since(0, history) == ErrorCode::SUCCESS &&
             history.size() == 1 && history[0].revision == 1);
    VF_CHECK(values.changes_since(2, history) == ErrorCode::INVALID_ARGUMENT);
    value_subscription.reset();
    next.text_value = "detached";
    VF_CHECK(values.write(next, change) == ErrorCode::SUCCESS &&
             value_observer.notifications.load() == 1);

    MutableItemModel items;
    const ItemModel& item_interface = items;
    VF_CHECK(item_interface.revision() == 0);
    Observer item_observer;
    ModelSubscription item_subscription;
    VF_CHECK(items.subscribe(item_observer, item_subscription) ==
             ErrorCode::SUCCESS);
    ModelItem item;
    item.key = "one";
    item.text = "One";
    VF_CHECK(items.insert(0, item, change) == ErrorCode::SUCCESS &&
             change.kind == ModelChangeKind::INSERT && change.revision == 1 &&
             item_interface.revision() == 1);
    std::size_t count = 0;
    VF_CHECK(items.item_count(count) == ErrorCode::SUCCESS && count == 1);
    item.text = "Updated";
    VF_CHECK(items.update(0, item, change) == ErrorCode::SUCCESS &&
             change.kind == ModelChangeKind::UPDATE && change.revision == 2 &&
             item_interface.revision() == 2);
    std::vector<ModelItem> rows;
    ModelRevision version = 0;
    VF_CHECK(item_interface.snapshot(rows, version) == ErrorCode::SUCCESS &&
             version == 2 && rows.size() == 1 &&
             rows.front().text == "Updated");
    ModelItem read_item;
    VF_CHECK(items.item(0, read_item) == ErrorCode::SUCCESS &&
             read_item.text == "Updated");
    VF_CHECK(items.remove(0, change) == ErrorCode::SUCCESS &&
             change.kind == ModelChangeKind::REMOVE && change.revision == 3 &&
             item_interface.revision() == 3);
    VF_CHECK(items.item(0, read_item) == ErrorCode::MODEL_INDEX_OUT_OF_RANGE);

    MutableValueModel concurrent;
    const int update_count = 64;
    std::thread writer([&concurrent, update_count]() {
        for (int index = 0; index < update_count; ++index) {
            ModelValue value;
            value.kind = ModelValueKind::INTEGER;
            value.integer_value = index;
            ModelChange local_change;
            if (concurrent.write(value, local_change) != ErrorCode::SUCCESS) {
                std::abort();
            }
        }
    });
    writer.join();
    VF_CHECK(concurrent.revision() == static_cast<ModelRevision>(update_count));
    return 0;
}

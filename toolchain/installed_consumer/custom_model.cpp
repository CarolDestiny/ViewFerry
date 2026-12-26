// SPDX-License-Identifier: Apache-2.0

#include <mutex>
#include <thread>
#include <utility>
#include <vector>
#include <view_ferry/binding.hpp>
#include <view_ferry/combo_box_binding.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/menu_binding.hpp>

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    // All storage belongs to the application. Only the subscription and
    // ordered revision log are supplied by the installed library.
    class Counter final : public ValueModel {
    public:
        ErrorCode read(ModelValue& result) const noexcept override {
            std::lock_guard<std::mutex> lock(mutex_);
            result = ModelValue{};
            result.kind = ModelValueKind::INTEGER;
            result.integer_value = value_;
            return OK;
        }

        ErrorCode write(const ModelValue& value,
                        ModelChange& change) noexcept override {
            if (value.kind != ModelValueKind::INTEGER) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            ModelChange next;
            next.kind = ModelChangeKind::VALUE;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (value_ == value.integer_value) {
                    next.revision = changes_.revision();
                    change = next;
                    return OK;
                }
                next.count = 1;
                const auto status = changes_.record(next);
                if (status != OK) {
                    return status;
                }
                value_ = value.integer_value;
                change = next;
            }
            return changes_.notify_through(next.revision);
        }

        ErrorCode subscribe(ModelObserver& observer,
                            ModelSubscription& token) noexcept override {
            return changes_.subscribe(observer, token);
        }

        ModelRevision revision() const noexcept override {
            std::lock_guard<std::mutex> lock(mutex_);
            return changes_.revision();
        }

        ErrorCode changes_since(
            ModelRevision after,
            std::vector<ModelChange>& result) const noexcept override {
            std::lock_guard<std::mutex> lock(mutex_);
            return changes_.changes_since(after, result);
        }

    private:
        mutable std::mutex mutex_;
        std::int64_t value_ = 0;
        ModelChangeSource changes_;
    };

    struct Target final : ValueBindingTarget {
        ModelRevision last = 0;
        int calls = 0;

        ErrorCode apply_value(const ModelValue& value,
                              ModelRevision revision) noexcept override {
            ++calls;
            last = revision;
            return value.kind == ModelValueKind::INTEGER &&
                           value.integer_value ==
                               static_cast<std::int64_t>(revision)
                       ? OK
                       : ErrorCode::INVALID_STATE;
        }
    };

    struct StopAfterTwo final : ModelObserver {
        ModelSubscription token;
        int calls = 0;
        bool ordered = true;

        void on_model_change(const ModelChange& change) noexcept override {
            ordered = ordered &&
                      change.revision == static_cast<ModelRevision>(++calls);
            if (calls == 2) {
                token.reset();
            }
        }
    };

    bool check_counter() {
        Counter counter;
        Target target;
        StopAfterTwo observer;
        ValueBinding binding;
        if (binding.bind(counter, target) != OK || target.calls != 1 ||
            counter.subscribe(observer, observer.token) != OK) {
            return false;
        }
        bool ok = true;
        std::thread writer([&] {
            ModelChange change;
            ModelValue value;
            ok = counter.write(value, change) == ErrorCode::INVALID_ARGUMENT;
            value.kind = ModelValueKind::INTEGER;
            for (int i = 1; i <= 3; ++i) {
                value.integer_value = i;
                ok = ok && counter.write(value, change) == OK &&
                     change.count == 1 && counter.write(value, change) == OK &&
                     change.count == 0;
            }
        });
        writer.join();
        std::vector<ModelChange> history;
        return ok && binding.last_error() == OK && target.calls == 4 &&
               target.last == 3 && !observer.token.active() &&
               observer.ordered && observer.calls == 2 &&
               counter.changes_since(0, history) == OK && history.size() == 3 &&
               history[0].revision == 1 && history[1].revision == 2 &&
               history[2].revision == 3 && binding.unbind() == OK;
    }

    // A fixed-size data source exposes one editable row to a detached ListView.
    class StatusRow final : public ItemModel {
    public:
        ErrorCode item_count(std::size_t& result) const noexcept override {
            result = 1;
            return OK;
        }

        ErrorCode item(std::size_t index,
                       ModelItem& result) const noexcept override {
            if (index != 0) {
                return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
            }
            std::lock_guard<std::mutex> lock(mutex_);
            try {
                ModelItem row;
                row.key = "job";
                row.text = done_ ? "Done" : "Pending";
                result = std::move(row);
                return OK;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode update(std::size_t index, const ModelItem& item,
                         ModelChange& change) noexcept override {
            if (index != 0) {
                return ErrorCode::MODEL_INDEX_OUT_OF_RANGE;
            }
            if (item.key != "job" || !item.enabled ||
                (item.text != "Done" && item.text != "Pending")) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            ModelChange next;
            next.kind = ModelChangeKind::UPDATE;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                const bool done = item.text == "Done";
                if (done == done_) {
                    next.revision = changes_.revision();
                    change = next;
                    return OK;
                }
                next.count = 1;
                const auto status = changes_.record(next);
                if (status != OK) {
                    return status;
                }
                done_ = done;
                change = next;
            }
            return changes_.notify_through(next.revision);
        }

        ErrorCode insert(std::size_t, const ModelItem&,
                         ModelChange&) noexcept override {
            return ErrorCode::MODEL_READ_ONLY;
        }
        ErrorCode remove(std::size_t, ModelChange&) noexcept override {
            return ErrorCode::MODEL_READ_ONLY;
        }
        ErrorCode clear(ModelChange&) noexcept override {
            return ErrorCode::MODEL_READ_ONLY;
        }
        ErrorCode subscribe(ModelObserver& observer,
                            ModelSubscription& token) noexcept override {
            return changes_.subscribe(observer, token);
        }
        ModelRevision revision() const noexcept override {
            std::lock_guard<std::mutex> lock(mutex_);
            return changes_.revision();
        }
        ErrorCode changes_since(
            ModelRevision after,
            std::vector<ModelChange>& result) const noexcept override {
            std::lock_guard<std::mutex> lock(mutex_);
            return changes_.changes_since(after, result);
        }

    private:
        mutable std::mutex mutex_;
        bool done_ = false;
        ModelChangeSource changes_;
    };

    bool check_row() {
        StatusRow model;
        ListView list;
        ComboBox choice;
        ComboBoxBindingTarget options(choice);
        ItemBinding option_link;
        if (option_link.bind(model, options) != OK ||
            choice.set_current_index(0) != OK) {
            return false;
        }
        Menu menu;
        MenuBindingTarget commands(menu);
        ItemBinding menu_link;
        std::vector<MenuItem> items;
        if (menu_link.bind(model, commands) != OK || menu.items(items) != OK ||
            items.size() != 1 || items[0].id != "job" ||
            items[0].text != "Pending") {
            return false;
        }
        ModelItem row;
        ListSelection snapshot;
        if (list.set_model(&model) != OK || list.set_current_key("job") != OK ||
            list.selection(snapshot) != OK || snapshot.index != 0 ||
            snapshot.item.key != "job" || snapshot.revision != 0 ||
            list.selected_item(row) != OK || row.text != "Pending") {
            return false;
        }
        row.text = "Done";
        ModelChange change;
        ModelRevision revision = 0;
        ModelItem selected;
        std::vector<ModelChange> history;
        return model.update(0, row, change) == OK &&
               list.selection(snapshot) == OK && snapshot.revision == 1 &&
               snapshot.item.text == "Done" && snapshot.item.key == "job" &&
               list.selected_item(selected) == OK && selected.text == "Done" &&
               option_link.applied_revision() == 1 &&
               choice.selected_item(selected) == OK && selected.key == "job" &&
               selected.text == "Done" && menu_link.applied_revision() == 1 &&
               menu.items(items) == OK && items.size() == 1 &&
               items[0].id == "job" && items[0].text == "Done" &&
               list.model_revision(revision) == OK && revision == 1 &&
               model.changes_since(0, history) == OK && history.size() == 1 &&
               history[0].kind == ModelChangeKind::UPDATE &&
               list.set_model(nullptr) == OK;
    }
}  // namespace

int main() {
    if (!check_counter()) {
        return 1;
    }
    return check_row() ? 0 : 2;
}

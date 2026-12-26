// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <thread>
#include <vector>
#include <view_ferry/item_model.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::exit(EXIT_FAILURE);                                      \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto STALE = ErrorCode::INVALID_STATE;

    ModelItem item(const char* key) {
        ModelItem row;
        row.key = key;
        row.text = key;
        return row;
    }

    ModelChange sentinel() noexcept {
        ModelChange change;
        change.revision = 61;
        change.kind = ModelChangeKind::UPDATE;
        change.index = 42;
        change.count = 9;
        return change;
    }

    bool same_change(const ModelChange& a, const ModelChange& b) noexcept {
        return a.revision == b.revision && a.kind == b.kind &&
               a.index == b.index && a.count == b.count;
    }

    struct Recorder final : ModelObserver {
        std::atomic<unsigned int> calls{0};
        void on_model_change(const ModelChange&) noexcept override { ++calls; }
    };

    void reject_stale_index() {
        MutableItemModel model;
        Recorder observer;
        ModelSubscription token;
        auto result = sentinel();
        VF_CHECK(model.remove_if_revision(0, 0, result) ==
                     ErrorCode::MODEL_INDEX_OUT_OF_RANGE &&
                 same_change(result, sentinel()));
        VF_CHECK(model.insert(0, item("original"), result) == OK);
        VF_CHECK(model.subscribe(observer, token) == OK);
        std::vector<ModelItem> data;
        ModelRevision expected = 0;
        VF_CHECK(model.snapshot(data, expected) == OK && expected == 1 &&
                 data.size() == 1 && data[0].key == "original");
        std::thread writer([&] {
            ModelChange inserted;
            VF_CHECK(model.insert(0, item("new"), inserted) == OK);
        });
        writer.join();

        result = sentinel();
        VF_CHECK(model.remove_if_revision(0, expected, result) == STALE);
        VF_CHECK(model.remove_if_revision(9, expected, result) == STALE);
        VF_CHECK(model.remove_if_revision(0, 0, result) == STALE);
        VF_CHECK(model.remove_if_revision(9, 2, result) ==
                 ErrorCode::MODEL_INDEX_OUT_OF_RANGE);
        VF_CHECK(same_change(result, sentinel()) && observer.calls == 1);
        VF_CHECK(model.snapshot(data, expected) == OK && expected == 2 &&
                 data.size() == 2 && data[0].key == "new" &&
                 data[1].key == "original");
        std::vector<ModelChange> history;
        VF_CHECK(model.changes_since(0, history) == OK && history.size() == 2 &&
                 history[0].revision == 1 && history[1].revision == 2 &&
                 history[0].kind == ModelChangeKind::INSERT &&
                 history[1].kind == ModelChangeKind::INSERT);

        // Use an index resolved from the replacement snapshot.
        VF_CHECK(model.remove_if_revision(1, expected, result) == OK &&
                 result.revision == 3 &&
                 result.kind == ModelChangeKind::REMOVE && result.index == 1 &&
                 result.count == 1 && observer.calls == 2);
        VF_CHECK(model.snapshot(data, expected) == OK && expected == 3 &&
                 data.size() == 1 && data[0].key == "new");
    }

    void contest_one_revision() {
        MutableItemModel model;
        Recorder observer;
        ModelSubscription token;
        ModelChange inserted;
        VF_CHECK(model.insert(0, item("first"), inserted) == OK &&
                 model.insert(1, item("second"), inserted) == OK);
        VF_CHECK(model.subscribe(observer, token) == OK);

        const auto expected = model.revision();
        ModelChange results[] = {sentinel(), sentinel()};
        ErrorCode status[] = {ErrorCode::INVALID_ARGUMENT,
                              ErrorCode::INVALID_ARGUMENT};
        std::promise<void> ready[2], go;
        std::future<void> waiting[] = {ready[0].get_future(),
                                       ready[1].get_future()};
        auto release = go.get_future().share();
        const auto remove = [&](std::size_t id) {
            ready[id].set_value();
            release.wait();
            status[id] = model.remove_if_revision(0, expected, results[id]);
        };
        std::thread first(remove, 0), second(remove, 1);
        for (auto& writer : waiting) {
            VF_CHECK(writer.wait_for(std::chrono::seconds(5)) ==
                     std::future_status::ready);
        }
        go.set_value();
        first.join();
        second.join();

        const std::size_t winner = status[0] == OK ? 0 : 1;
        const std::size_t loser = 1 - winner;
        VF_CHECK(status[winner] == OK && status[loser] == STALE &&
                 same_change(results[loser], sentinel()) &&
                 observer.calls == 1);
        std::vector<ModelItem> data;
        ModelRevision revision = 0;
        VF_CHECK(model.snapshot(data, revision) == OK &&
                 revision == expected + 1 && data.size() == 1 &&
                 data[0].key == "second");
        std::vector<ModelChange> history;
        VF_CHECK(model.changes_since(expected, history) == OK &&
                 history.size() == 1 &&
                 history[0].kind == ModelChangeKind::REMOVE &&
                 same_change(history[0], results[winner]));
    }

    struct Reentrant final : ModelObserver {
        Reentrant(MutableItemModel& model, ModelChange& output) noexcept
            : model_(model), output_(output) {}

        unsigned int calls = 0;

        void on_model_change(const ModelChange& change) noexcept override {
            ++calls;
            VF_CHECK(change.kind == ModelChangeKind::REMOVE &&
                     change.index == 0 && change.count == 1);
            if (change.revision == 3) {
                std::vector<ModelItem> data;
                ModelRevision revision = 0;
                VF_CHECK(model_.snapshot(data, revision) == OK &&
                         revision == 3 && data.size() == 1 &&
                         data[0].key == "second");
                const auto outer = change;
                VF_CHECK(model_.remove_if_revision(0, 2, output_) == STALE &&
                         same_change(output_, outer));
                VF_CHECK(model_.remove_if_revision(0, revision, output_) ==
                             OK &&
                         output_.revision == 4 && same_change(change, outer));
            } else {
                VF_CHECK(change.revision == 4 && calls == 2);
            }
        }

    private:
        MutableItemModel& model_;
        ModelChange& output_;
    };

    void reentrant_remove() {
        MutableItemModel model;
        ModelChange change;
        Reentrant observer(model, change);
        ModelSubscription token;
        VF_CHECK(model.insert(0, item("first"), change) == OK &&
                 model.insert(1, item("second"), change) == OK &&
                 model.subscribe(observer, token) == OK);
        VF_CHECK(model.remove_if_revision(0, 2, change) == OK &&
                 observer.calls == 2);
        std::size_t count = 1;
        VF_CHECK(model.item_count(count) == OK && count == 0);
        std::vector<ModelChange> history;
        VF_CHECK(model.changes_since(2, history) == OK && history.size() == 2 &&
                 history[0].revision == 3 && history[1].revision == 4);
    }
}  // namespace

int main() {
    reject_stale_index();
    contest_one_revision();
    reentrant_remove();
    return EXIT_SUCCESS;
}

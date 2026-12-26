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

    ModelItem row(const char* key, const char* text) {
        ModelItem result;
        result.key = key;
        result.text = text;
        return result;
    }

    ModelChange sentinel() noexcept {
        ModelChange result;
        result.revision = 71;
        result.kind = ModelChangeKind::REMOVE;
        result.index = 19;
        result.count = 43;
        return result;
    }

    bool same_change(const ModelChange& a, const ModelChange& b) noexcept {
        return a.revision == b.revision && a.kind == b.kind &&
               a.index == b.index && a.count == b.count;
    }

    struct Recorder final : ModelObserver {
        std::atomic<unsigned int> calls{0};
        std::atomic<ModelRevision> last{0};

        void on_model_change(const ModelChange& change) noexcept override {
            last.store(change.revision);
            ++calls;
        }
    };

    void reject_reordered_index() {
        MutableItemModel model;
        Recorder observer;
        ModelSubscription token;
        ModelChange change;
        VF_CHECK(model.insert(0, row("original", "Original"), change) == OK);
        VF_CHECK(model.subscribe(observer, token) == OK);
        std::vector<ModelItem> rows;
        ModelRevision read_revision = 0;
        VF_CHECK(model.snapshot(rows, read_revision) == OK &&
                 rows.size() == 1 && read_revision == 1 &&
                 rows[0].key == "original");
        rows[0].text = "Edited";
        const auto wanted = rows[0];

        std::thread worker([&] {
            ModelChange inserted;
            VF_CHECK(model.insert(0, row("new", "New"), inserted) == OK &&
                     inserted.revision == 2);
        });
        worker.join();
        VF_CHECK(observer.calls == 1 && observer.last == 2);

        change = sentinel();
        VF_CHECK(model.update_if_revision(0, wanted, read_revision, change) ==
                 STALE);
        // An invalid index is checked only against the requested revision.
        VF_CHECK(model.update_if_revision(10, wanted, read_revision, change) ==
                 STALE);
        // Zero is a revision to check, including a no-op write to a live row.
        VF_CHECK(model.update_if_revision(0, row("new", "New"), 0, change) ==
                 STALE);
        VF_CHECK(model.update_if_revision(10, wanted, 2, change) ==
                 ErrorCode::MODEL_INDEX_OUT_OF_RANGE);
        VF_CHECK(same_change(change, sentinel()) && observer.calls == 1);
        VF_CHECK(model.snapshot(rows, read_revision) == OK &&
                 read_revision == 2 && rows.size() == 2 &&
                 rows[0].key == "new" && rows[0].text == "New" &&
                 rows[1].key == "original" && rows[1].text == "Original");
        std::vector<ModelChange> history;
        VF_CHECK(model.changes_since(0, history) == OK && history.size() == 2);
        VF_CHECK(history[0].revision == 1 &&
                 history[0].kind == ModelChangeKind::INSERT &&
                 history[1].revision == 2 &&
                 history[1].kind == ModelChangeKind::INSERT);

        VF_CHECK(
            model.update_if_revision(1, wanted, read_revision, change) == OK &&
            change.revision == 3 && change.kind == ModelChangeKind::UPDATE &&
            change.index == 1 && change.count == 1 && observer.calls == 2 &&
            observer.last == 3);
        VF_CHECK(model.update_if_revision(1, wanted, 3, change) == OK &&
                 change.revision == 3 &&
                 change.kind == ModelChangeKind::UPDATE && change.index == 1 &&
                 change.count == 0 && observer.calls == 2);
        VF_CHECK(model.changes_since(2, history) == OK && history.size() == 1 &&
                 history.front().revision == 3 && history.front().count == 1);
    }

    void contest_one_revision() {
        MutableItemModel model;
        Recorder observer;
        ModelSubscription token;
        ModelChange inserted;
        VF_CHECK(model.insert(0, row("task", "Before"), inserted) == OK);
        VF_CHECK(model.subscribe(observer, token) == OK);

        const auto expected = model.revision();
        const ModelItem proposed[] = {row("task", "First"),
                                      row("task", "Second")};
        ModelChange output[] = {sentinel(), sentinel()};
        ErrorCode status[] = {ErrorCode::INVALID_ARGUMENT,
                              ErrorCode::INVALID_ARGUMENT};
        std::promise<void> ready[2], go;
        std::future<void> waiting[] = {ready[0].get_future(),
                                       ready[1].get_future()};
        auto release = go.get_future().share();
        const auto write = [&](std::size_t id) {
            ready[id].set_value();
            release.wait();
            status[id] =
                model.update_if_revision(0, proposed[id], expected, output[id]);
        };
        std::thread first(write, 0), second(write, 1);
        for (auto& writer : waiting) {
            VF_CHECK(writer.wait_for(std::chrono::seconds(5)) ==
                     std::future_status::ready);
        }
        go.set_value();
        first.join();
        second.join();

        const std::size_t winner = status[0] == OK ? 0 : 1;
        const std::size_t loser = 1 - winner;
        VF_CHECK(status[winner] == OK && status[loser] == STALE);
        VF_CHECK(same_change(output[loser], sentinel()) &&
                 observer.calls == 1 && observer.last == expected + 1);
        std::vector<ModelItem> rows;
        ModelRevision revision = 0;
        VF_CHECK(model.snapshot(rows, revision) == OK && rows.size() == 1 &&
                 rows[0].text == proposed[winner].text &&
                 revision == expected + 1);
        std::vector<ModelChange> history;
        VF_CHECK(model.changes_since(expected, history) == OK &&
                 history.size() == 1 &&
                 same_change(history[0], output[winner]));
    }

    struct Reentrant final : ModelObserver {
        Reentrant(MutableItemModel& model, ModelChange& output)
            : outer_item(row("task", "Outer")),
              inner_item(row("task", "Inner")),
              model_(model),
              output_(output) {}

        ModelItem outer_item;
        ModelItem inner_item;
        unsigned int calls = 0;

        void on_model_change(const ModelChange& notice) noexcept override {
            ++calls;
            if (notice.revision == 2) {
                std::vector<ModelItem> rows;
                ModelRevision observed = 0;
                VF_CHECK(model_.snapshot(rows, observed) == OK &&
                         observed == 2 && rows.size() == 1 &&
                         rows[0].text == "Outer");
                const auto outer_notice = notice;
                VF_CHECK(model_.update_if_revision(0, inner_item, 1, output_) ==
                             STALE &&
                         same_change(output_, outer_notice));
                VF_CHECK(model_.update_if_revision(0, inner_item, observed,
                                                   output_) == OK &&
                         output_.revision == 3 &&
                         same_change(notice, outer_notice));
            } else {
                VF_CHECK(notice.revision == 3 && calls == 2);
            }
        }

    private:
        MutableItemModel& model_;
        ModelChange& output_;
    };

    void reentrant_update() {
        MutableItemModel model;
        ModelChange change;
        Reentrant observer(model, change);
        ModelSubscription token;
        VF_CHECK(model.insert(0, row("task", "Before"), change) == OK);
        VF_CHECK(model.subscribe(observer, token) == OK);
        VF_CHECK(model.update_if_revision(0, observer.outer_item, 1, change) ==
                 OK);
        VF_CHECK(observer.calls == 2);
        ModelItem last;
        VF_CHECK(model.item(0, last) == OK && last.text == "Inner");
        std::vector<ModelChange> history;
        VF_CHECK(model.changes_since(1, history) == OK && history.size() == 2 &&
                 history[0].revision == 2 && history[1].revision == 3);
    }
}  // namespace

int main() {
    reject_reordered_index();
    contest_one_revision();
    reentrant_update();
    return EXIT_SUCCESS;
}

// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/list_view.hpp>
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
#include <view_ferry/main_windows.hpp>
#endif

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto BAD = ErrorCode::INVALID_ARGUMENT;
    constexpr auto NONE = ErrorCode::INVALID_STATE;

    ModelItem row(const std::string& key, const std::string& text,
                  bool enabled = true) {
        ModelItem item;
        item.key = key;
        item.text = text;
        item.enabled = enabled;
        return item;
    }

    bool matches(const ListSelection& selection, std::size_t index,
                 const ModelItem& item, ModelRevision revision) {
        return selection.index == index && selection.item.key == item.key &&
               selection.item.text == item.text &&
               selection.item.enabled == item.enabled &&
               selection.revision == revision;
    }

    void expect_selection(const ListView& list, std::size_t index,
                          const ModelItem& item, ModelRevision revision) {
        ListSelection actual = {};
        VF_CHECK(list.selection(actual) == OK &&
                 matches(actual, index, item, revision));
    }

    void expect_no_selection(const ListView& list) {
        const auto marker = row("untouched", "Keep this result", false);
        ListSelection snapshot;
        snapshot.index = 31;
        snapshot.item = marker;
        snapshot.revision = 67;
        VF_CHECK(list.selection(snapshot) == NONE &&
                 matches(snapshot, 31, marker, 67));
    }

    void keys() {
        const ListSelection initial;
        VF_CHECK(initial.index == ListView::NO_SELECTION &&
                 initial.revision == 0 && initial.item.key.empty());
        MutableItemModel model;
        ListView list;
        expect_no_selection(list);
        VF_CHECK(list.set_current_key("absent") == BAD);

        ModelChange change;
        const auto selected = row("target", "Chosen");
        VF_CHECK(model.insert(0, selected, change) == OK);
        VF_CHECK(model.insert(1, row("disabled", "Disabled", false), change) ==
                 OK);
        VF_CHECK(model.insert(2, row("duplicate", "Enabled"), change) == OK);
        VF_CHECK(model.insert(3, row("duplicate", "Also disabled", false),
                              change) == OK);
        VF_CHECK(model.insert(4, row("", "Unkeyed"), change) == OK);
        VF_CHECK(list.set_model(&model) == OK);
        expect_no_selection(list);
        VF_CHECK(list.set_current_key("target") == OK);
        expect_selection(list, 0, selected, change.revision);

        VF_CHECK(list.set_current_key("") == BAD);
        VF_CHECK(list.set_current_key("disabled") == BAD);
        VF_CHECK(list.set_current_key("duplicate") == BAD);
        VF_CHECK(model.insert(0, row("prefix", "Before selected"), change) ==
                 OK);
        // The invalid key request still incorporates the pending model change.
        VF_CHECK(list.set_current_key("missing") == BAD);
        expect_selection(list, 1, selected, change.revision);

        VF_CHECK(model.remove(0, change) == OK);
        expect_selection(list, 0, selected, change.revision);
        auto replacement = row("target", "Edited");
        VF_CHECK(model.update(0, replacement, change) == OK);
        expect_selection(list, 0, replacement, change.revision);
        replacement.enabled = false;
        VF_CHECK(model.update(0, replacement, change) == OK);
        VF_CHECK(list.set_current_key("target") == BAD);
        expect_no_selection(list);

        VF_CHECK(list.set_current_index(2) == OK);
        expect_selection(list, 2, row("duplicate", "Enabled"), change.revision);
        VF_CHECK(list.set_current_key("duplicate") == BAD);
        expect_selection(list, 2, row("duplicate", "Enabled"), change.revision);
        VF_CHECK(model.remove(2, change) == OK);
        expect_no_selection(list);

        VF_CHECK(list.set_current_index(ListView::NO_SELECTION) == OK);
        expect_no_selection(list);
        VF_CHECK(list.set_model(nullptr) == OK);
        expect_no_selection(list);
    }

    class FailingSnapshot final : public ItemModel {
    public:
        MutableItemModel data;
        bool fail = false;

        ErrorCode snapshot(std::vector<ModelItem>& result,
                           ModelRevision& revision) const noexcept override {
            return fail ? NONE : data.snapshot(result, revision);
        }

        ModelRevision revision() const noexcept override {
            return data.revision();
        }

        ErrorCode subscribe(ModelObserver& observer,
                            ModelSubscription& subscription) noexcept override {
            return data.subscribe(observer, subscription);
        }

        ErrorCode item_count(std::size_t& count) const noexcept override {
            return data.item_count(count);
        }

        ErrorCode item(std::size_t index,
                       ModelItem& result) const noexcept override {
            return data.item(index, result);
        }

        ErrorCode changes_since(
            ModelRevision after,
            std::vector<ModelChange>& result) const noexcept override {
            return data.changes_since(after, result);
        }

        ErrorCode insert(std::size_t, const ModelItem&,
                         ModelChange&) noexcept override {
            return ErrorCode::MODEL_READ_ONLY;
        }

        ErrorCode update(std::size_t, const ModelItem&,
                         ModelChange&) noexcept override {
            return ErrorCode::MODEL_READ_ONLY;
        }

        ErrorCode remove(std::size_t, ModelChange&) noexcept override {
            return ErrorCode::MODEL_READ_ONLY;
        }

        ErrorCode clear(ModelChange&) noexcept override {
            return ErrorCode::MODEL_READ_ONLY;
        }
    };

    void snapshot_failure() {
        FailingSnapshot model;
        ListView list;
        ModelChange change;
        const auto before = row("same", "First");
        const auto after = row("same", "Second");
        VF_CHECK(model.data.insert(0, before, change) == OK);
        VF_CHECK(list.set_model(&model) == OK &&
                 list.set_current_key("same") == OK);
        ListSelection result = {};
        VF_CHECK(list.selection(result) == OK &&
                 matches(result, 0, before, change.revision));
        const auto revision = change.revision;
        model.fail = true;
        VF_CHECK(model.data.update(0, after, change) == OK);
        VF_CHECK(list.selection(result) == NONE &&
                 matches(result, 0, before, revision));
        VF_CHECK(list.set_current_key("same") == NONE);
        model.fail = false;
        expect_selection(list, 0, after, change.revision);
    }

    class ReentryProbe final : public ListView {
    public:
        bool armed = false;
        bool called = false;
        std::size_t expected_index = NO_SELECTION;
        ModelRevision expected_revision = 0;

    protected:
        void on_selection_changed(std::size_t index) noexcept override {
            if (!armed) {
                return;
            }
            armed = false;
            called = true;
            VF_CHECK(index == expected_index);
            ListSelection nested = {};
            VF_CHECK(selection(nested) == OK &&
                     matches(nested, index, row("target", "Original"),
                             expected_revision));
            VF_CHECK(set_current_key("other") == OK);
        }
    };

    void reentry(bool attached) {
        MutableItemModel model;
        ReentryProbe list;
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        MainWindows window;
        if (attached) {
            VF_CHECK(window.construct() == OK && window.attach(list) == OK);
        }
#else
        VF_CHECK(!attached);
#endif
        ModelChange change;
        const auto original = row("target", "Original");
        const auto other = row("other", "Reentrant choice");
        VF_CHECK(model.insert(0, original, change) == OK);
        VF_CHECK(model.insert(1, other, change) == OK);
        VF_CHECK(list.set_model(&model) == OK);
        if (attached) {
            list.expected_revision = change.revision;
            list.expected_index = 0;
            list.armed = true;
            VF_CHECK(list.set_current_key(original.key) == OK && list.called);
            expect_selection(list, 1, other, change.revision);
        } else {
            VF_CHECK(list.set_current_key(original.key) == OK);
            VF_CHECK(model.insert(0, row("before", "Before selection"),
                                  change) == OK);
            list.expected_revision = change.revision;
            list.expected_index = 1;
            list.armed = true;
            // The callback runs after capturing the result. Its nested
            // selection and write must not deadlock or alter that snapshot.
            expect_selection(list, 1, original, change.revision);
            VF_CHECK(list.called);
            expect_selection(list, 2, other, change.revision);
        }
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (attached) {
            VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
                     window.destruct() == OK);
        }
#endif
    }

    template <class Future>
    void await(Future& future) {
        VF_CHECK(future.wait_for(std::chrono::seconds(5)) ==
                 std::future_status::ready);
    }

    void edits_while_reading() {
        MutableItemModel model;
        ListView list;
        ModelChange change;
        constexpr unsigned UPDATES = 256;
        VF_CHECK(model.insert(0, row("target", "0"), change) == OK);
        VF_CHECK(list.set_model(&model) == OK &&
                 list.set_current_key("target") == OK);

        std::promise<void> inserted, resume;
        auto first_insert = inserted.get_future();
        auto start_writes = resume.get_future();
        std::atomic<bool> complete{false};
        std::thread writer([&] {
            ModelChange write;
            for (unsigned update = 1; update <= UPDATES; ++update) {
                VF_CHECK(model.insert(0, row("prefix", "Added"), write) == OK);
                if (update == 1) {
                    inserted.set_value();
                    await(start_writes);
                }
                VF_CHECK(model.update(1, row("target", std::to_string(update)),
                                      write) == OK);
                VF_CHECK(model.remove(0, write) == OK);
            }
            complete = true;
        });

        await(first_insert);
        expect_selection(list, 1, row("target", "0"), 2);
        resume.set_value();
        do {
            ListSelection selection = {};
            VF_CHECK(list.selection(selection) == OK &&
                     selection.revision >= 2 &&
                     selection.revision <= 1 + 3 * UPDATES);
            // Every three revisions insert a prefix, update the selected
            // item, and remove the prefix. Each field must agree with one
            // position in that sequence.
            const auto cycle = selection.revision - 1;
            const auto phase = cycle % 3;
            const auto value = (cycle / 3) + (phase == 2 ? 1 : 0);
            VF_CHECK(matches(selection, phase == 0 ? 0 : 1,
                             row("target", std::to_string(value)),
                             selection.revision));
        } while (!complete.load());
        writer.join();
        expect_selection(list, 0, row("target", std::to_string(UPDATES)),
                         1 + 3 * UPDATES);
    }

    void replacements_while_reading() {
        MutableItemModel first, second;
        ListView list;
        ModelChange change;
        const auto a = row("a", "First model");
        const auto b = row("b", "Second model");
        VF_CHECK(first.insert(0, a, change) == OK);
        VF_CHECK(second.insert(0, row("prefix", "Prefix"), change) == OK);
        VF_CHECK(second.insert(1, b, change) == OK);
        VF_CHECK(list.set_model(&first) == OK &&
                 list.set_current_key("a") == OK);

        std::promise<void> replaced, resume;
        auto first_replacement = replaced.get_future();
        auto start_writes = resume.get_future();
        std::atomic<bool> complete{false};
        std::thread writer([&] {
            for (unsigned pass = 0; pass < 256; ++pass) {
                VF_CHECK(list.set_model(&second) == OK);
                if (pass == 0) {
                    replaced.set_value();
                    await(start_writes);
                }
                VF_CHECK(list.set_current_key("b") == OK);
                VF_CHECK(list.set_model(&first) == OK &&
                         list.set_current_key("a") == OK);
            }
            complete = true;
        });
        await(first_replacement);
        expect_no_selection(list);
        resume.set_value();

        const auto marker = row("untouched", "Keep this result", false);
        do {
            ListSelection snapshot;
            snapshot.index = 31;
            snapshot.item = marker;
            snapshot.revision = 67;
            const auto status = list.selection(snapshot);
            if (status == NONE) {
                // Replacing the model clears selection before the writer's
                // next selection request.
                VF_CHECK(matches(snapshot, 31, marker, 67));
            } else {
                VF_CHECK(status == OK && (matches(snapshot, 0, a, 1) ||
                                          matches(snapshot, 1, b, 2)));
            }
        } while (!complete.load());
        writer.join();
        expect_selection(list, 0, a, 1);
    }
}  // namespace

int main(int argc, char** argv) {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
    if (argc == 2 && std::strcmp(argv[1], "--window") == 0) {
        reentry(true);
        return 0;
    }
#else
    (void)argv;
#endif
    VF_CHECK(argc == 1);
    keys();
    snapshot_failure();
    reentry(false);
    edits_while_reading();
    replacements_while_reading();
    return 0;
}

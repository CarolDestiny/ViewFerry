// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>

#include "../../main_windows/test/x11_test_window.hpp"

namespace {
    using namespace view_ferry;
    using view_ferry_test::wait_until;
    constexpr auto OK = ErrorCode::SUCCESS;

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

    void wait(const std::atomic<bool>& ready) {
        VF_CHECK(wait_until([&] { return ready.load(); }));
    }

    void insert(MutableItemModel& model, std::size_t index, const char* key) {
        ModelItem item;
        item.key = key;
        item.text = key;
        ModelChange change;
        VF_CHECK(model.insert(index, item, change) == OK);
    }

    ObservationIdentity observe_list(const MainWindows& window,
                                     ModelRevision revision, std::size_t count,
                                     std::size_t current) {
        const auto expected_revision = std::to_string(revision);
        const auto expected_count = std::to_string(count);
        const auto expected_index = std::to_string(current);
        ObservationIdentity found = OBSERVATION_ROOT;
        VF_CHECK(wait_until([&] {
            ObservationSnapshot snapshot;
            if (window.observation_snapshot(snapshot) != OK) {
                return false;
            }
            for (const auto& node : snapshot.controls) {
                if (node.type != "list_view") {
                    continue;
                }
                bool revision_matches = false;
                bool count_matches = false;
                bool index_matches = false;
                for (const auto& field : node.properties) {
                    if (field.name == "model_revision") {
                        revision_matches = field.value == expected_revision;
                    } else if (field.name == "item_count") {
                        count_matches = field.value == expected_count;
                    } else if (field.name == "current_index") {
                        index_matches = field.value == expected_index;
                    }
                }
                if (revision_matches && count_matches && index_matches) {
                    found = node.identity;
                    return true;
                }
            }
            return false;
        }));
        return found;
    }

    class SwitchingList final : public ListView {
    public:
        MutableItemModel* replacement = nullptr;
        std::atomic<bool> callback_entered{false};
        std::atomic<bool> replace_now{false};

    protected:
        void on_selection_changed(std::size_t index) noexcept override {
            if (index == 0 && replacement) {
                auto* next = replacement;
                replacement = nullptr;
                callback_entered = true;
                wait(replace_now);
                VF_CHECK(set_model(next) == OK);
            }
        }
    };

    void replace_model_with_a_refresh_pending() {
        MutableItemModel original, replacement;
        insert(original, 0, "old");
        insert(replacement, 0, "new");

        SwitchingList list;
        list.replacement = &replacement;
        MainWindows window;
        VF_CHECK(list.set_model(&original) == OK && window.construct() == OK &&
                 window.attach(list) == OK);
        std::thread select(
            [&] { VF_CHECK(list.set_current_key("old") == OK); });
        wait(list.callback_entered);
        // The UI is paused in a selection callback. The old model's writer
        // has to finish before the callback can replace the subscription.
        insert(original, 0, "old-pending");
        list.replace_now = true;
        select.join();

        observe_list(window, replacement.revision(), 1, ListView::NO_SELECTION);
        insert(original, 0, "old-after-replacement");
        VF_CHECK(list.set_current_key("new") == OK);
        insert(replacement, 0, "new-prefix");
        observe_list(window, replacement.revision(), 2, 1);
        ListSelection selected;
        VF_CHECK(list.selection(selected) == OK && selected.index == 1 &&
                 selected.item.key == "new");
        VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
                 window.destruct() == OK);
    }

    class PausedDestruction final : public ListView {
    public:
        std::atomic<bool> pause{false};
        std::atomic<bool> destroying{false};
        std::atomic<bool> finish{false};

        void prepare() noexcept {
            destroying = false;
            finish = false;
            pause = true;
        }

    protected:
        void on_destroy() noexcept override {
            if (pause.exchange(false)) {
                destroying = true;
                wait(finish);
            }
            ListView::on_destroy();
        }
    };

    void reattach_and_close_with_writers() {
        MutableItemModel model;
        insert(model, 0, "chosen");

        PausedDestruction list;
        MainWindows window;
        VF_CHECK(list.set_model(&model) == OK && window.construct() == OK &&
                 window.attach(list) == OK &&
                 list.set_current_key("chosen") == OK);
        const auto first = observe_list(window, model.revision(), 1, 0);

        list.prepare();
        std::thread detach([&] { VF_CHECK(window.detach(list) == OK); });
        wait(list.destroying);
        insert(model, 0, "before-detach");
        list.finish = true;
        detach.join();
        insert(model, 0, "while-detached");
        VF_CHECK(window.attach(list) == OK);
        const auto second = observe_list(window, model.revision(), 3, 2);
        VF_CHECK(first != second);
        insert(model, 0, "after-reattach");
        VF_CHECK(observe_list(window, model.revision(), 4, 3) == second);

        list.prepare();
        std::atomic<bool> closed{false};
        std::thread close([&] {
            VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
                     window.destruct() == OK);
            closed = true;
        });
        wait(list.destroying);
        std::atomic<bool> wrote_during_close{false};
        std::thread write([&] {
            insert(model, 0, "during-close");
            wrote_during_close = true;
            ModelItem changed;
            changed.key = "during-close";
            changed.text = "Updating while closing";
            ModelChange change;
            for (unsigned n = 0; n < 64 && !closed; ++n) {
                VF_CHECK(model.update(0, changed, change) == OK);
                changed.enabled = !changed.enabled;
            }
            wait(closed);
            insert(model, 0, "after-close");
        });
        wait(wrote_during_close);
        list.finish = true;
        close.join();
        write.join();

        // A new host has its own refresh queue and observation binding.
        MainWindows other;
        VF_CHECK(other.construct() == OK && other.attach(list) == OK);
        observe_list(other, model.revision(), 6, 5);
        insert(model, 0, "in-other-window");
        observe_list(other, model.revision(), 7, 6);
        VF_CHECK(other.destruct() == OK);
    }
}  // namespace

int main() {
    replace_model_with_a_refresh_pending();
    reattach_and_close_with_writers();
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <thread>
#include <view_ferry/menu_binding.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    ModelItem row(const char* key, const char* text, bool enabled = true) {
        ModelItem item;
        item.key = key;
        item.text = text;
        item.enabled = enabled;
        return item;
    }

    // The initial callback waits for another writer. That writer must not
    // block on this delivery or enter the target recursively.
    struct ConcurrentTarget final : ItemBindingTarget {
        MutableItemModel model;
        ItemBinding link;
        unsigned calls = 0;
        bool valid = true;

        ErrorCode apply_items(const std::vector<ModelItem>& items,
                              ModelRevision revision) noexcept override {
            ++calls;
            if (revision == 0) {
                std::thread worker([&] {
                    ModelChange change;
                    for (int i = 0; i != 32; ++i) {
                        if (model.insert(i, row("a", "A"), change) != OK) {
                            valid = false;
                        }
                    }
                });
                worker.join();
                valid = valid && items.empty() && calls == 1;
            } else if (revision == 32) {
                ModelChange change;
                valid = valid && calls == 2 && items.size() == 32 &&
                        model.clear(change) == OK && items.size() == 32;
            } else if (revision == 33) {
                valid = valid && calls == 3 && items.empty();
            } else {
                valid = valid && revision == 34 && link.unbind() == OK;
            }
            return OK;
        }
    };
}  // namespace

int main() {
    using namespace view_ferry;
    MutableItemModel model;
    Menu menu;
    MenuBindingTarget target(menu);
    ItemBinding link;
    ModelChange change;
    std::vector<MenuItem> items;
    VF_CHECK(model.insert(0, row("run", "Run"), change) == OK);
    VF_CHECK(model.insert(1, row("", "Disabled", false), change) == OK);
    VF_CHECK(link.bind(model, target) == ErrorCode::INVALID_ARGUMENT &&
             !link.active() && link.applied_revision() == 0);
    VF_CHECK(model.update(1, row("quit", "Exit", false), change) == OK);
    VF_CHECK(menu.items(items) == OK && items.empty());
    VF_CHECK(link.bind(model, target) == OK && link.active() &&
             link.applied_revision() == 3);
    VF_CHECK(link.bind(model, target) == ErrorCode::INVALID_STATE);
    VF_CHECK(menu.items(items) == OK && items.size() == 2 &&
             items[0].id == "run" && items[0].text == "Run" &&
             items[1].id == "quit" && !items[1].enabled &&
             menu.activate("quit") == ErrorCode::INVALID_STATE);
    VF_CHECK(menu.set_checked("run", true) == OK);
    VF_CHECK(model.update(0, row("quit", "Duplicate"), change) == OK &&
             link.active() &&
             link.last_error() == ErrorCode::INVALID_ARGUMENT &&
             link.applied_revision() == 3);
    VF_CHECK(menu.items(items) == OK && items.size() == 2 &&
             items[0].id == "run" && items[0].checked);
    VF_CHECK(model.update(0, row("run", "Resume"), change) == OK &&
             link.last_error() == OK && link.applied_revision() == 5);
    VF_CHECK(menu.items(items) == OK && items[0].text == "Resume" &&
             !items[0].checked);
    VF_CHECK(model.remove(0, change) == OK && menu.items(items) == OK &&
             items.size() == 1 && items[0].id == "quit");
    VF_CHECK(model.clear(change) == OK && menu.items(items) == OK &&
             items.empty() && link.applied_revision() == 7);
    VF_CHECK(link.unbind() == OK && link.unbind() == OK && !link.active());
    VF_CHECK(model.insert(0, row("new", "New"), change) == OK &&
             menu.items(items) == OK && items.empty());

    auto nul = row("run", "Invalid");
    nul.key.push_back('\0');
    nul.key += "other";
    VF_CHECK(model.update(0, nul, change) == OK &&
             link.bind(model, target) == ErrorCode::INVALID_ARGUMENT &&
             !link.active() && menu.items(items) == OK && items.empty());

    ConcurrentTarget target2;
    VF_CHECK(target2.link.bind(target2.model, target2) == OK &&
             target2.link.applied_revision() == 33 && target2.calls == 3);
    VF_CHECK(target2.model.insert(0, row("b", "B"), change) == OK &&
             !target2.link.active() && target2.valid && target2.calls == 4);
    std::vector<ModelChange> history;
    VF_CHECK(target2.model.changes_since(0, history) == OK &&
             history.size() == 34);
    for (std::size_t i = 0; i < history.size(); ++i) {
        VF_CHECK(history[i].revision == i + 1);
    }
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/item_model.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>

namespace {
    using namespace view_ferry;

    class UpdateProbe final : public Control {
    public:
        explicit UpdateProbe(MutableItemModel& model) noexcept
            : model_(model) {}
        std::atomic<bool> completed{false};

    private:
        void on_key_down(const KeyEvent&) noexcept override {
            // The model writer must finish even when the UI thread waits
            // without pumping messages.
            try {
                std::thread writer([this] {
                    ModelItem row;
                    row.key = "worker";
                    row.text = "From worker";
                    ModelChange change;
                    completed =
                        model_.insert(0, row, change) == ErrorCode::SUCCESS;
                });
                writer.join();
            } catch (...) {
                completed = false;
            }
        }

        MutableItemModel& model_;
    };

    bool observed(const MainWindows& window, const char* property,
                  const std::string& expected) {
        ObservationSnapshot snapshot;
        if (window.observation_snapshot(snapshot) != ErrorCode::SUCCESS) {
            return false;
        }
        for (const auto& control : snapshot.controls) {
            if (control.type != "list_view") {
                continue;
            }
            for (const auto& value : control.properties) {
                if (value.name == property && value.value == expected) {
                    return true;
                }
            }
        }
        return false;
    }
}  // namespace

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    MutableItemModel model;
    MutableItemModel replacement;
    ModelItem item;
    item.key = "one";
    item.text = "One";
    ModelChange change;
    VF_CHECK(model.insert(0, item, change) == ErrorCode::SUCCESS);
    item.key = "disabled";
    item.enabled = false;
    VF_CHECK(model.insert(1, item, change) == ErrorCode::SUCCESS);
    item.key = "last";
    item.enabled = true;
    VF_CHECK(model.insert(2, item, change) == ErrorCode::SUCCESS);

    ListView list;
    UpdateProbe probe(model);
    MainWindows window;
    VF_CHECK(list.set_model(&model) == ErrorCode::SUCCESS);
    VF_CHECK(list.set_size({160, 112}) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.set_title("ViewFerry ListView Lifecycle Test") ==
             ErrorCode::SUCCESS);
    VF_CHECK(window.attach(list) == ErrorCode::SUCCESS);
    const HWND parent =
        FindWindowW(nullptr, L"ViewFerry ListView Lifecycle Test");
    VF_CHECK(parent);
    const HWND child =
        FindWindowExW(parent, nullptr, L"ViewFerry.Control", nullptr);
    VF_CHECK(child);
    VF_CHECK(window.attach(probe) == ErrorCode::SUCCESS);
    const HWND probe_window =
        FindWindowExW(parent, child, L"ViewFerry.Control", nullptr);
    VF_CHECK(probe_window);

    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    VF_CHECK(list.set_current_index(0) == ErrorCode::SUCCESS);
    SendMessageW(probe_window, WM_KEYDOWN, VK_F8, 0);
    VF_CHECK(probe.completed);
    // No ListView call pumps a refresh before observation is inspected.
    VF_CHECK(observed(window, "item_count", "4"));
    VF_CHECK(observed(window, "current_index", "1"));
    VF_CHECK(observed(window, "model_revision", "4"));

    SendMessageW(child, WM_KEYDOWN, VK_DOWN, 0);
    std::size_t index = ListView::NO_SELECTION;
    VF_CHECK(list.current_index(index) == ErrorCode::SUCCESS && index == 3);
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(9, 5));
    VF_CHECK(list.current_index(index) == ErrorCode::SUCCESS && index == 0);
    auto theme = dark_theme();
    theme.font_size = 24.0f;
    VF_CHECK(window.set_theme(theme) == ErrorCode::SUCCESS);
    // At the default 28-unit row height, y=34 would select the second item.
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(9, 34));
    VF_CHECK(list.current_index(index) == ErrorCode::SUCCESS && index == 0);
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(9, 48));
    VF_CHECK(list.current_index(index) == ErrorCode::SUCCESS && index == 1);
    VF_CHECK(list.set_current_index(0) == ErrorCode::SUCCESS);
    VF_CHECK(list.disable() == ErrorCode::SUCCESS);
    SendMessageW(child, WM_KEYDOWN, VK_END, 0);
    SendMessageW(child, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(9, 90));
    VF_CHECK(list.current_index(index) == ErrorCode::SUCCESS && index == 0);

    VF_CHECK(window.hide() == ErrorCode::SUCCESS);
    item.text = "Hidden update";
    VF_CHECK(model.update(3, item, change) == ErrorCode::SUCCESS);
    VF_CHECK(observed(window, "model_revision", "5"));

    VF_CHECK(window.detach(list) == ErrorCode::SUCCESS);
    VF_CHECK(model.remove(0, change) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(list) == ErrorCode::SUCCESS);
    VF_CHECK(observed(window, "item_count", "3"));
    VF_CHECK(observed(window, "current_index",
                      std::to_string(ListView::NO_SELECTION)));

    VF_CHECK(list.set_model(&replacement) == ErrorCode::SUCCESS);
    VF_CHECK(model.clear(change) == ErrorCode::SUCCESS);
    VF_CHECK(observed(window, "model_revision", "0"));
    std::vector<ModelChange> history;
    VF_CHECK(model.changes_since(0, history) == ErrorCode::SUCCESS &&
             history.size() == 7);
    for (std::size_t entry = 0; entry < history.size(); ++entry) {
        VF_CHECK(history[entry].revision == entry + 1);
    }
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}

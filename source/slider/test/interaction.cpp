// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>
#include <view_ferry/control_binding.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/value_model.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr int REPEAT_MOVES = 128;

    void pointer(HWND child, UINT message, int x) noexcept {
        SendMessageW(child, message, message == WM_LBUTTONUP ? 0 : MK_LBUTTON,
                     MAKELPARAM(x, 16));
    }

    ObservationSnapshot snapshot(const MainWindows& window) noexcept {
        ObservationSnapshot result;
        VF_CHECK(window.observation_snapshot(result) == OK);
        VF_CHECK(result.controls.size() == 1);
        return result;
    }

    struct Field {
        const char* name;
        const char* value;
    };

    bool has_field(const ObservationControl& control, Field expected) noexcept {
        for (const auto& property : control.properties) {
            if (property.name == expected.name &&
                property.value == expected.value) {
                return true;
            }
        }
        return false;
    }

    void check_changes(const MainWindows& window,
                       const ObservationSnapshot& before,
                       std::initializer_list<Field> expected) {
        std::vector<ObservationChange> changes;
        VF_CHECK(window.observation_changes(before.revision, changes) == OK);
        VF_CHECK(changes.size() == expected.size());
        std::size_t index = 0;
        for (const auto& field : expected) {
            const auto& row = changes[index];
            VF_CHECK(row.revision == before.revision + index + 1 &&
                     row.identity == before.controls.front().identity &&
                     row.window == before.window &&
                     row.kind == ObservationChangeKind::PROPERTY &&
                     row.property_name == field.name &&
                     row.property_value == field.value);
            ++index;
        }
    }

    ModelValue integer_value(int value) {
        ModelValue result;
        result.kind = ModelValueKind::INTEGER;
        result.integer_value = value;
        return result;
    }

    class EditingSlider final : public Slider {
    public:
        void direct_to(const MainWindows& window, HWND child,
                       DWORD thread) noexcept {
            window_ = &window;
            child_ = child;
            thread_ = thread;
        }

        void reenter_on_release(MutableValueModel& model) noexcept {
            model_.store(&model, std::memory_order_release);
        }

        void check_edits(std::initializer_list<int> expected) const noexcept {
            VF_CHECK(count_.load(std::memory_order_acquire) == expected.size());
            std::size_t index = 0;
            for (auto value : expected) {
                VF_CHECK(edits_[index++] == value);
            }
        }

    protected:
        void on_value_edited(int edited) noexcept override {
            VF_CHECK(window_ && GetCurrentThreadId() == thread_);
            int committed = 0;
            VF_CHECK(value(committed) == OK && committed == edited);
            char expected[32] = {};
            std::snprintf(expected, sizeof(expected), "%d", edited);
            VF_CHECK(has_field(snapshot(*window_).controls.front(),
                               {"value", expected}));

            const auto index = count_.load(std::memory_order_relaxed);
            VF_CHECK(index < edits_.size());
            edits_[index] = edited;
            count_.store(index + 1, std::memory_order_release);
            if (edited == 82) {
                auto* model =
                    model_.exchange(nullptr, std::memory_order_acquire);
                VF_CHECK(model && GetCapture() != child_);
                // Binding writes back through set_value() while the edit is
                // being delivered. A nested press then takes a new capture.
                ModelChange change;
                VF_CHECK(model->write(integer_value(45), change) == OK);
                VF_CHECK(value(committed) == OK && committed == 45);
                pointer(child_, WM_LBUTTONDOWN, 130);
                VF_CHECK(GetCapture() == child_);
            }
        }

    private:
        const MainWindows* window_ = nullptr;
        HWND child_ = nullptr;
        DWORD thread_ = 0;
        std::atomic<MutableValueModel*> model_{nullptr};
        std::array<int, 16> edits_ = {};
        std::atomic<std::size_t> count_{0};
    };
}  // namespace

int main() {
    EditingSlider slider;
    MainWindows window;
    const auto title = std::string("ViewFerry slider test ") +
                       std::to_string(GetCurrentProcessId());
    VF_CHECK(slider.set_value(10) == OK &&
             slider.set_position({10, 10}) == OK &&
             slider.set_size({200, 32}) == OK);
    slider.check_edits({});
    VF_CHECK(window.construct() == OK && window.set_title(title) == OK &&
             window.set_size(250, 80) == OK && window.attach(slider) == OK &&
             window.show() == OK);
    slider.check_edits({});

    const HWND root = FindWindowA("ViewFerry.MainWindows", title.c_str());
    const HWND child = GetWindow(root, GW_CHILD);
    DWORD process = 0;
    const auto thread = GetWindowThreadProcessId(child, &process);
    VF_CHECK(root && child && thread && process == GetCurrentProcessId());
    slider.direct_to(window, child, thread);

    auto before = snapshot(window);
    for (const auto& field :
         {Field{"minimum", "0"}, Field{"maximum", "100"}, Field{"value", "10"},
          Field{"step", "1"}, Field{"orientation", "horizontal"}}) {
        VF_CHECK(has_field(before.controls.front(), field));
    }
    VF_CHECK(slider.set_range(0, 100) == OK && slider.set_value(10) == OK &&
             slider.set_step(1) == OK &&
             slider.set_orientation(SliderOrientation::HORIZONTAL) == OK);
    check_changes(window, before, {});

    VF_CHECK(slider.set_range(30, 80) == OK);
    check_changes(window, before,
                  {{"value", "30"}, {"minimum", "30"}, {"maximum", "80"}});
    before = snapshot(window);
    VF_CHECK(slider.set_range(0, 100) == OK && slider.set_step(3) == OK &&
             slider.set_orientation(SliderOrientation::VERTICAL) == OK &&
             slider.set_orientation(SliderOrientation::HORIZONTAL) == OK);
    check_changes(window, before,
                  {{"minimum", "0"},
                   {"maximum", "100"},
                   {"step", "3"},
                   {"orientation", "vertical"},
                   {"orientation", "horizontal"}});
    before = snapshot(window);
    VF_CHECK(slider.set_range(110, 130) == OK &&
             slider.set_range(0, 100) == OK);
    check_changes(window, before,
                  {{"maximum", "130"},
                   {"value", "110"},
                   {"minimum", "110"},
                   {"minimum", "0"},
                   {"value", "100"},
                   {"maximum", "100"}});
    slider.check_edits({});

    before = snapshot(window);
    MutableValueModel model(integer_value(49));
    IntegerBindingTarget<Slider> target(slider);
    ValueBinding binding;
    VF_CHECK(binding.bind(model, target) == OK);
    ModelChange change;
    VF_CHECK(model.write(integer_value(53), change) == OK &&
             model.write(integer_value(53), change) == OK);
    check_changes(window, before, {{"value", "49"}, {"value", "53"}});
    slider.check_edits({});

    before = snapshot(window);
    pointer(child, WM_LBUTTONDOWN, 20);
    pointer(child, WM_MOUSEMOVE, 190);
    for (int i = 0; i < REPEAT_MOVES; ++i) {
        pointer(child, WM_MOUSEMOVE, 190);
    }
    pointer(child, WM_LBUTTONUP, 190);
    check_changes(window, before, {{"value", "7"}, {"value", "98"}});
    slider.check_edits({7, 98});
    std::printf("%d repeated moves, 2 observation revisions\n", REPEAT_MOVES);

    before = snapshot(window);
    slider.reenter_on_release(model);
    pointer(child, WM_LBUTTONDOWN, 20);
    pointer(child, WM_LBUTTONUP, 160);
    pointer(child, WM_MOUSEMOVE, 140);
    SendMessageW(child, WM_CANCELMODE, 0, 0);
    pointer(child, WM_MOUSEMOVE, 190);
    pointer(child, WM_LBUTTONUP, 190);
    check_changes(window, before,
                  {{"value", "7"},
                   {"value", "82"},
                   {"value", "45"},
                   {"value", "66"},
                   {"value", "72"}});
    slider.check_edits({7, 98, 7, 82, 66, 72});

    before = snapshot(window);
    SendMessageW(child, WM_KEYDOWN, VK_RIGHT, 1);
    SendMessageW(child, WM_KEYDOWN, VK_RIGHT, (1L << 30) | 1);
    SendMessageW(child, WM_KEYDOWN, VK_LEFT, 1);
    VF_CHECK(slider.set_value(100) == OK);
    SendMessageW(child, WM_KEYDOWN, VK_RIGHT, 1);
    check_changes(window, before,
                  {{"value", "75"}, {"value", "72"}, {"value", "100"}});
    slider.check_edits({7, 98, 7, 82, 66, 72, 75, 72});

    VF_CHECK(slider.set_range(-30, 99) == OK);
    before = snapshot(window);
    SendMessageW(child, WM_KEYDOWN, VK_HOME, 1);
    SendMessageW(child, WM_KEYDOWN, VK_END, (1L << 30) | 1);
    SendMessageW(child, WM_KEYDOWN, VK_HOME, 1);
    SendMessageW(child, WM_KEYDOWN, VK_END, 1);
    check_changes(window, before, {{"value", "-30"}, {"value", "99"}});
    VF_CHECK(binding.unbind() == OK && window.detach(slider) == OK &&
             slider.set_value(12) == OK && window.destruct() == OK);
    slider.check_edits({7, 98, 7, 82, 66, 72, 75, 72, -30, 99});
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <thread>
#include <view_ferry/check_box.hpp>
#include <view_ferry/control_binding.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/value_model.hpp>

#define VF_CHECK(test)                                              \
    do {                                                            \
        if (!(test)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #test); \
            return 1;                                               \
        }                                                           \
    } while (false)

int main() {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    Label status;
    ProgressBar progress;
    Slider slider;
    CheckBox retry;
    MainWindows window;

    ModelValue value;
    value.kind = ModelValueKind::INTEGER;
    value.integer_value = 10;
    MutableValueModel model(value);
    IntegerBindingTarget<ProgressBar> amount(progress);
    IntegerBindingTarget<Slider> position(slider);
    TextBindingTarget<Label> label(status);
    CheckedBindingTarget<CheckBox> checked(retry);
    VF_CHECK(label.apply_value(value, 0) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(checked.apply_value(value, 0) == ErrorCode::INVALID_ARGUMENT);
    value.integer_value = -1;
    VF_CHECK(amount.apply_value(value, 0) == ErrorCode::INVALID_ARGUMENT);
    value.integer_value = 1LL << 32;
    VF_CHECK(position.apply_value(value, 0) == ErrorCode::INVALID_ARGUMENT);

    ModelValue text;
    text.kind = ModelValueKind::TEXT;
    text.text_value = "Ready";
    ModelValue flag;
    flag.kind = ModelValueKind::BOOLEAN;
    flag.boolean_value = true;
    MutableValueModel message(text), option(flag);
    ValueBinding text_link, flag_link;
    VF_CHECK(text_link.bind(message, label) == OK &&
             flag_link.bind(option, checked) == OK);
    VF_CHECK(window.construct() == OK && window.attach(status) == OK &&
             window.attach(retry) == OK && window.attach(progress) == OK);
    bool enabled = false;
    std::string observed;
    VF_CHECK(retry.is_checked(enabled) == OK && enabled &&
             status.text(observed) == OK && observed == "Ready");
    unsigned int result = 0;
    ModelChange change;
    {
        ValueBinding link;
        VF_CHECK(link.bind(model, amount) == OK);
        VF_CHECK(progress.value(result) == OK && result == 10);
        VF_CHECK(window.detach(progress) == OK);
        value.integer_value = 20;
        VF_CHECK(model.write(value, change) == OK && link.last_error() == OK);
        VF_CHECK(window.attach(progress) == OK &&
                 progress.value(result) == OK && result == 20);
        std::thread worker([&] {
            text.text_value = "Working";
            message.write(text, change);
            for (int i = 21; i <= 100; ++i) {
                value.integer_value = i;
                model.write(value, change);
            }
        });
        worker.join();
        VF_CHECK(link.last_error() == OK && progress.value(result) == OK &&
                 result == 100 && status.text(observed) == OK &&
                 observed == "Working");
    }
    value.integer_value = 40;
    VF_CHECK(model.write(value, change) == OK && progress.value(result) == OK &&
             result == 100);
    std::vector<ModelChange> history;
    VF_CHECK(model.changes_since(0, history) == OK && history.size() == 82);
    VF_CHECK(window.close() == OK && window.destruct() == OK);
    return 0;
}

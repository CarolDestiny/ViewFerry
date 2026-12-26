// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <thread>
#include <view_ferry/text_edit_binding.hpp>
#include <view_ferry/value_model.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    TextEdit edit;
    TextEditBindingTarget target(edit);
    ModelValue value;
    value.kind = ModelValueKind::TEXT;
    value.text_value = "sample";
    MutableValueModel model(value);
    ValueBinding link;
    VF_CHECK(edit.set_text(value.text_value) == OK &&
             edit.set_selection(1, 3) == OK && link.bind(model, target) == OK);
    std::size_t start = 0, end = 0;
    VF_CHECK(edit.selection(start, end) == OK && start == 1 && end == 3);

    // Even a bad model revision must not erase the current selection.
    ModelChange change;
    ModelValue wrong;
    wrong.kind = ModelValueKind::BOOLEAN;
    VF_CHECK(model.write(wrong, change) == OK &&
             link.last_error() == ErrorCode::INVALID_ARGUMENT &&
             link.applied_revision() == 0);
    VF_CHECK(model.write(value, change) == OK && link.last_error() == OK &&
             link.applied_revision() == 2 && edit.selection(start, end) == OK &&
             start == 1 && end == 3);

    value.text_value = "other";
    ErrorCode result = ErrorCode::INVALID_STATE;
    std::thread worker([&] { result = model.write(value, change); });
    worker.join();
    std::string text;
    VF_CHECK(result == OK && link.applied_revision() == 3 &&
             edit.text(text) == OK && text == "other" &&
             edit.selection(start, end) == OK && start == 5 && end == 5);
    VF_CHECK(link.unbind() == OK);
    value.text_value = "unbound";
    VF_CHECK(model.write(value, change) == OK && edit.text(text) == OK &&
             text == "other");
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <string>
#include <view_ferry/label.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    Label label;
    std::string value = "unchanged";
    VF_CHECK(label.text(value) == ErrorCode::SUCCESS && value.empty());
    VF_CHECK(label.set_text("Hello, 世界") == ErrorCode::SUCCESS);
    VF_CHECK(label.text(value) == ErrorCode::SUCCESS && value == "Hello, 世界");
    const auto OK = ErrorCode::SUCCESS;
    LabelStyle style = LabelStyle::MUTED;
    VF_CHECK(label.style(style) == OK && style == LabelStyle::BODY);
    ControlSize body = {};
    VF_CHECK(label.measure(300, body) == OK);
    VF_CHECK(label.set_style(LabelStyle::TITLE) == OK);
    VF_CHECK(label.style(style) == OK && style == LabelStyle::TITLE);
    ControlSize title = {};
    VF_CHECK(label.measure(300, title) == OK);
    VF_CHECK(title.height > body.height && title.width > body.width);
    VF_CHECK(label.set_style(static_cast<LabelStyle>(99)) ==
             ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(label.style(style) == OK && style == LabelStyle::TITLE);
    VF_CHECK(label.set_style(LabelStyle::BODY) == OK);
    VF_CHECK(
        label.set_text(
            "Paths with several words need extra height in narrow columns") ==
        OK);
    ControlSize narrow = {};
    ControlSize wide = {};
    VF_CHECK(label.measure(100, narrow) == OK);
    VF_CHECK(label.measure(600, wide) == OK);
    VF_CHECK(narrow.width <= 100 && narrow.height > wide.height);
    VF_CHECK(label.set_text("Hello, 世界") == OK);
    const std::string invalid("\xC0\x80", 2);
    VF_CHECK(label.set_text(invalid) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(label.text(value) == ErrorCode::SUCCESS && value == "Hello, 世界");
    return 0;
}

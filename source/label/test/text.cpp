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
    const std::string invalid("\xC0\x80", 2);
    VF_CHECK(label.set_text(invalid) == ErrorCode::INVALID_ARGUMENT);
    VF_CHECK(label.text(value) == ErrorCode::SUCCESS && value == "Hello, 世界");
    return 0;
}

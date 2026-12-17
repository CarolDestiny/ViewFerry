// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/button.hpp>

int main() {
    using namespace view_ferry;
    Button button;
    const auto& query = button;
    std::string result = "unchanged";
    const std::string label = "\xe4\xbf\x9d\xe5\xad\x98 \xf0\x9f\x92\xbe";
    if (query.text(result) != ErrorCode::SUCCESS || !result.empty() ||
        button.set_text(label) != ErrorCode::SUCCESS) {
        return 1;
    }
    for (const char* invalid : {"\x80", "\xc0\xaf", "\xe2\x82", "\xed\xa0\x80",
                                "\xf0\x80\x80\x80", "\xf4\x90\x80\x80"}) {
        if (button.set_text(invalid) != ErrorCode::INVALID_ARGUMENT ||
            query.text(result) != ErrorCode::SUCCESS || result != label) {
            return 2;
        }
    }
    return button.set_text("") == ErrorCode::SUCCESS &&
                   query.text(result) == ErrorCode::SUCCESS && result.empty()
               ? 0
               : 3;
}

// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/text_edit.hpp>

int main() {
    using namespace view_ferry;
    TextEdit edit;
    const auto& query = edit;
    std::string result = "unchanged";
    const std::string value = "\xe4\xb8\x96\xe7\x95\x8c \xf0\x9f\x8c\x8d";
    if (query.text(result) != ErrorCode::SUCCESS || !result.empty() ||
        edit.set_text(value) != ErrorCode::SUCCESS ||
        query.text(result) != ErrorCode::SUCCESS || result != value) {
        return 1;
    }
    for (const char* invalid : {"\x80", "\xc0\xaf", "\xe2\x82", "\xed\xa0\x80",
                                "\xf0\x80\x80\x80", "\xf4\x90\x80\x80"}) {
        if (edit.set_text(invalid) != ErrorCode::INVALID_ARGUMENT ||
            query.text(result) != ErrorCode::SUCCESS || result != value) {
            return 2;
        }
    }
    return edit.set_text("") == ErrorCode::SUCCESS &&
                   query.text(result) == ErrorCode::SUCCESS && result.empty()
               ? 0
               : 3;
}

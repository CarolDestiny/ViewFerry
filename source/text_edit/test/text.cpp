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
    std::size_t start = 0, end = 0;
    if (edit.set_selection(1, 3) != ErrorCode::SUCCESS ||
        edit.set_text_if_changed(value) != ErrorCode::SUCCESS ||
        query.selection(start, end) != ErrorCode::SUCCESS || start != 1 ||
        end != 3) {
        return 2;
    }
    for (const char* invalid : {"\x80", "\xc0\xaf", "\xe2\x82", "\xed\xa0\x80",
                                "\xf0\x80\x80\x80", "\xf4\x90\x80\x80"}) {
        if (edit.set_text(invalid) != ErrorCode::INVALID_ARGUMENT ||
            edit.set_text_if_changed(invalid) != ErrorCode::INVALID_ARGUMENT ||
            query.text(result) != ErrorCode::SUCCESS || result != value ||
            query.selection(start, end) != ErrorCode::SUCCESS || start != 1 ||
            end != 3) {
            return 3;
        }
    }
    const std::string replacement = "\xe7\x95\x8c!";
    if (edit.set_text_if_changed(replacement) != ErrorCode::SUCCESS ||
        query.selection(start, end) != ErrorCode::SUCCESS || start != 2 ||
        end != 2 || edit.undo() != ErrorCode::SUCCESS ||
        query.text(result) != ErrorCode::SUCCESS || result != value ||
        query.selection(start, end) != ErrorCode::SUCCESS || start != 1 ||
        end != 3 || edit.set_text_if_changed(value) != ErrorCode::SUCCESS ||
        edit.redo() != ErrorCode::SUCCESS ||
        query.text(result) != ErrorCode::SUCCESS || result != replacement) {
        return 4;
    }
    if (edit.set_selection(0, 1) != ErrorCode::SUCCESS ||
        edit.set_text(replacement) != ErrorCode::SUCCESS ||
        query.selection(start, end) != ErrorCode::SUCCESS || start != 2 ||
        end != 2) {
        return 5;
    }
    return edit.set_text_if_changed("") == ErrorCode::SUCCESS &&
                   query.text(result) == ErrorCode::SUCCESS && result.empty()
               ? 0
               : 6;
}

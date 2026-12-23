// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/list_view.hpp>

int main() {
    view_ferry::ListView list;
    bool has_model = true;
    std::size_t count = 1;
    return list.has_model(has_model) == view_ferry::ErrorCode::SUCCESS &&
                   !has_model &&
                   list.item_count(count) == view_ferry::ErrorCode::SUCCESS &&
                   count == 0
               ? 0
               : 1;
}

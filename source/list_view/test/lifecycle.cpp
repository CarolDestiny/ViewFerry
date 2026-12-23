// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/item_model.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>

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
    ModelItem item;
    item.key = "one";
    item.text = "One";
    ModelChange change;
    VF_CHECK(model.insert(0, item, change) == ErrorCode::SUCCESS);
    MainWindows window;
    ListView list;
    VF_CHECK(list.set_model(&model) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(list) == ErrorCode::SUCCESS);
    std::size_t count = 0;
    VF_CHECK(list.item_count(count) == ErrorCode::SUCCESS && count == 1);
    VF_CHECK(window.detach(list) == ErrorCode::SUCCESS);
    VF_CHECK(list.set_model(nullptr) == ErrorCode::SUCCESS);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}

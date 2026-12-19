// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <atomic>
#include <string>
#include <thread>

#include <windows.h>

#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

int main() {
    using namespace view_ferry;
    TextEdit edit;
    MainWindows window;
    const std::string initial = "before attach";
    const std::string updated = "worker update \xe4\xb8\x96\xe7\x95\x8c";
    VF_CHECK(edit.set_text(initial) == ErrorCode::SUCCESS);
    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(edit) == ErrorCode::SUCCESS);
    VF_CHECK(window.show() == ErrorCode::SUCCESS);
    Sleep(30);

    std::atomic<bool> worker_ok{false};
    std::thread worker([&edit, &updated, &worker_ok] {
        worker_ok = edit.set_text(updated) == ErrorCode::SUCCESS;
    });
    worker.join();
    VF_CHECK(worker_ok.load());
    Sleep(30);

    std::string result;
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS);
    VF_CHECK(result == updated);
    VF_CHECK(window.detach(edit) == ErrorCode::SUCCESS);
    VF_CHECK(edit.text(result) == ErrorCode::SUCCESS);
    VF_CHECK(result == updated);
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}

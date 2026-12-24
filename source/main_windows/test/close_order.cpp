// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Probe final : Control {
        explicit Probe(MainWindows& owner) : owner(owner) {}
        MainWindows& owner;
        std::atomic<bool> entered{false};
        std::atomic<bool> resume{false};
        std::atomic<unsigned> destroyed{0};

        void on_destroy() noexcept override {
            VF_CHECK(owner.wait_closed() == ErrorCode::SELF_JOIN);
            VF_CHECK(owner.destruct() == ErrorCode::SELF_JOIN);
            VF_CHECK(owner.close() == ErrorCode::WINDOW_CLOSING);
            entered = true;
            while (!resume) {
                Sleep(1);
            }
            ++destroyed;
        }
    };
}  // namespace

int main() {
    MainWindows window;
    Probe child(window);
    struct Parent : Control {
    } parent;
    const auto title = std::string("ViewFerry close test ") +
                       std::to_string(GetCurrentProcessId());
    VF_CHECK(window.construct() == OK && window.set_title(title) == OK);
    VF_CHECK(window.attach(parent) == OK && window.attach(child, parent) == OK);
    const auto root = FindWindowA("ViewFerry.MainWindows", title.c_str());
    DWORD pid = 0;
    VF_CHECK(root && GetWindowThreadProcessId(root, &pid) &&
             pid == GetCurrentProcessId());
    VF_CHECK(PostMessageW(root, WM_CLOSE, 0, 0));
    while (!child.entered) {
        Sleep(1);
    }

    // The parent received WM_DESTROY, but the nested child still borrows
    // application storage. No waiter may return yet.
    std::atomic<unsigned> started{0};
    std::atomic<unsigned> finished{0};
    std::thread requests[4];
    for (auto& request : requests) {
        request = std::thread([&] {
            ++started;
            std::string value = "unchanged";
            VF_CHECK(window.title(value) == ErrorCode::WINDOW_CLOSING);
            VF_CHECK(value == "unchanged");
            ++finished;
        });
    }
    std::thread waiters[3];
    for (auto& waiter : waiters) {
        waiter = std::thread([&] {
            ++started;
            VF_CHECK(window.wait_closed() == OK);
            VF_CHECK(child.destroyed == 1);
            bool attached = true;
            VF_CHECK(child.is_attached(attached) == OK && !attached);
            VF_CHECK(parent.is_attached(attached) == OK && !attached);
            ++finished;
        });
    }
    while (started != 7) {
        Sleep(1);
    }
    Sleep(100);
    VF_CHECK(finished == 0);
    child.resume = true;
    for (auto& waiter : waiters) {
        waiter.join();
    }
    for (auto& request : requests) {
        request.join();
    }
    VF_CHECK(finished == 7 && child.destroyed == 1);
    VF_CHECK(window.wait_closed() == OK);
    VF_CHECK(window.destruct() == OK);
    return 0;
}

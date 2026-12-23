// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <vector>
#include <view_ferry/main_windows.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;

    struct Probe final : Control {
        Probe(int identity, std::vector<int>& events) noexcept
            : identity(identity), events(events) {}

        void on_destroy() noexcept override { events.push_back(identity); }

        int identity;
        std::vector<int>& events;
    };
}  // namespace

int main() {
    using namespace view_ferry;
    std::vector<int> destroys;
    MainWindows window;
    Probe parent(1, destroys);
    Probe child(2, destroys);

    VF_CHECK(window.construct() == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.attach(child, parent) == ErrorCode::SUCCESS);
    VF_CHECK(window.close() == ErrorCode::SUCCESS);

    bool attached = true;
    VF_CHECK(parent.is_attached(attached) == ErrorCode::SUCCESS && !attached);
    VF_CHECK(child.is_attached(attached) == ErrorCode::SUCCESS && !attached);
    VF_CHECK(destroys.size() == 2 && ((destroys[0] == 1 && destroys[1] == 2) ||
             (destroys[0] == 2 && destroys[1] == 1)));
    VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
    return 0;
}


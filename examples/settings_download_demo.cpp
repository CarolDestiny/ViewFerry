// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstring>

#include "download_manager/manager.hpp"

int main(int argc, char** argv) {
    using namespace downloads;
    try {
        if (argc == 2 && std::strcmp(argv[1], "--smoke") == 0) {
            return smoke() ? 0 : 1;
        }
        if (argc == 2 && std::strcmp(argv[1], "--smoke-popup-close") == 0) {
            return smoke_popup_close() ? 0 : 1;
        }
        if (argc == 2 && std::strcmp(argv[1], "--smoke-keyboard") == 0) {
            return smoke_keyboard() ? 0 : 1;
        }
        Session session;
        if (session.queue.start(16, SUBSTEPS) !=
            view_ferry::ErrorCode::SUCCESS) {
            return 1;
        }

        // Only this scope owns the queue. Each screen is a fresh set of
        // controls, bindings and native resources with its own UI thread.
        auto next = Screen::MANAGER;
        while (next == Screen::MANAGER || next == Screen::COMPACT) {
            next = next == Screen::MANAGER ? Manager(session).run()
                                           : Compact(session).run();
        }
        return next == Screen::QUIT ? 0 : 1;
    } catch (...) {
        std::fputs("Could not run the simulated download manager.\n", stderr);
        return 1;
    }
}

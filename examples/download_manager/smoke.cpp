// SPDX-License-Identifier: Apache-2.0

#include "manager.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <chrono>
#include <cstdio>
#include <cwchar>
#include <thread>

namespace downloads {
    namespace {
        constexpr auto OK = view_ferry::ErrorCode::SUCCESS;

#define CHECK(expression)                                           \
    do {                                                            \
        if (!(expression)) {                                        \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, \
                         #expression);                              \
            return false;                                           \
        }                                                           \
    } while (false)

        template <class Condition>
        bool eventually(Condition condition) {
            const auto until =
                std::chrono::steady_clock::now() + std::chrono::seconds(8);
            do {
                if (condition()) return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            } while (std::chrono::steady_clock::now() < until);
            return false;
        }

        struct WindowSearch {
            const wchar_t* title;
            HWND result;
        };

        BOOL CALLBACK match_window(HWND window, LPARAM parameter) noexcept {
            auto& search = *reinterpret_cast<WindowSearch*>(parameter);
            DWORD process_id = 0;
            wchar_t title[64] = {};
            GetWindowThreadProcessId(window, &process_id);
            if (process_id != GetCurrentProcessId() ||
                !IsWindowVisible(window) ||
                GetWindowTextW(window, title, 64) == 0 ||
                std::wcscmp(title, search.title) != 0) {
                return TRUE;
            }
            search.result = window;
            return FALSE;
        }

        HWND find_own_window(const wchar_t* title) noexcept {
            WindowSearch search{title, nullptr};
            EnumWindows(match_window, reinterpret_cast<LPARAM>(&search));
            return search.result;
        }
    }  // namespace

    bool smoke() {
        using namespace view_ferry;
        Session session;
        auto& queue = session.queue;
        CHECK(queue.start(60000, SUBSTEPS) == OK);
        unsigned before = 0;
        {
            Manager first(session);
            CHECK(first.open(true));
            CHECK(first.tabs_.set_current_index(1) == OK);
            CHECK(first.limit_.set_current_index(0) == OK);
            CHECK(first.priority_.set_value(4) == OK);
            CHECK(first.dark_.set_checked(true) == OK);
            CHECK(first.retry_.set_checked(true) == OK);
            first.apply_.request();
            CHECK(first.update(true));
            CHECK(first.shown_.limit == 1 && session.dark &&
                  session.auto_retry);
            CHECK(first.tabs_.set_current_index(0) == OK);
            first.add_.request();
            CHECK(first.update(true) && first.dialog_);
            CHECK(first.dialog_->smoke());
            CHECK(eventually(
                [&] { return first.update(true) && !first.dialog_; }));
            CHECK(first.shown_.tasks.size() == 1);
            const auto options = first.shown_.tasks[0].options;
            CHECK(options.auto_retry && options.priority == 4 &&
                  options.mirror == "Local mirror");

            first.samples_.request();
            CHECK(first.update(true));
            CHECK(first.shown_.tasks.size() == 4 &&
                  first.shown_.tasks[1].state == State::QUEUED);
            CHECK(first.menu_.activate("pause") == OK && first.update(true));
            CHECK(first.shown_.tasks[1].state == State::PAUSED);
            CHECK(first.menu_.activate("resume") == OK && first.update(true));
            CHECK(first.tasks_.set_current_index(0) == OK &&
                  first.update(true));
            CHECK(first.menu_.activate("cancel") == OK && first.update(true));
            CHECK(first.shown_.tasks[0].state == State::CANCELLED);
            CHECK(first.limit_.set_current_index(1) == OK);
            first.apply_.request();
            CHECK(first.tasks_.set_current_index(2) == OK &&
                  first.update(true));
            CHECK(first.shown_.tasks[1].state == State::RUNNING &&
                  first.shown_.tasks[2].state == State::RUNNING &&
                  first.shown_.tasks[3].state == State::QUEUED);
            for (unsigned width : {335u, 852u}) {
                ControlPosition left{}, right{};
                ControlSize size{};
                CHECK(first.window_.set_size(width, 380) == OK &&
                      first.window_.relayout() == OK);
                CHECK(first.list_.position(left) == OK &&
                      first.list_.size(size) == OK &&
                      first.details_.position(right) == OK);
                CHECK(width < 400 ? right.y >= left.y + size.height
                                  : right.x >= left.x + size.width);
            }
            // Start ticking before the manager goes away. The same worker
            // stays active throughout the two subsequent window lifetimes.
            queue.stop();
            CHECK(queue.start(8, 1) == OK);
            CHECK(eventually([&] {
                return first.update(true) &&
                       first.progress_.value(before) == OK &&
                       before >= SUBSTEPS;
            }));
            CHECK(first.window_.close() == OK &&
                  first.window_.wait_closed() == OK);
            CHECK(first.next_screen() == Screen::COMPACT);
        }
        Snapshot closed;
        CHECK(queue.snapshot(closed) == OK);
        {
            Compact small(session);
            CHECK(small.open(true));
            Snapshot live;
            CHECK(eventually([&] {
                return small.update() && queue.snapshot(live) == OK &&
                       live.tasks[1].progress > closed.tasks[1].progress &&
                       live.tasks[2].progress > closed.tasks[2].progress;
            }));
            small.reopen_.request();
            CHECK(small.next_screen() == Screen::MANAGER);
        }
        {
            Manager second(session);
            CHECK(second.open(true));
            unsigned restored = 0;
            Theme theme;
            ModelItem item;
            CHECK(second.window_.theme(theme) == OK &&
                  theme.background == dark_theme().background);
            CHECK(second.tasks_.selected_item(item) == OK && item.key == "3");
            CHECK(second.progress_.value(restored) == OK && restored > before);
            CHECK(eventually([&] {
                return second.update(true) &&
                       second.shown_.tasks[2].state == State::FAILED;
            }));
            CHECK(second.menu_.activate("retry") == OK && second.update(true));
            CHECK(second.shown_.tasks[2].attempt == 2);
            CHECK(second.tabs_.set_current_index(2) == OK);
            CHECK(eventually([&] {
                return second.update(true) &&
                       second.shown_.tasks[1].state == State::COMPLETED &&
                       second.shown_.tasks[2].state == State::COMPLETED &&
                       second.shown_.tasks[3].state == State::COMPLETED;
            }));
            unsigned amount = 0;
            std::string message;
            CHECK(second.progress_.value(amount) == OK &&
                  amount == 100 * SUBSTEPS);
            CHECK(second.status_.text(message) == OK &&
                  message.find("3 complete") != std::string::npos);
            CHECK(second.log_.set_current_index(0) == OK &&
                  second.log_.selected_item(item) == OK &&
                  item.text.find("completed") != std::string::npos);
            // Destroying an owner also retires a still-open form.
            second.add_.request();
            CHECK(second.update(true) && second.dialog_);
            CHECK(second.window_.close() == OK &&
                  second.window_.wait_closed() == OK);
            CHECK(second.next_screen() == Screen::QUIT && !second.dialog_);
        }
        Snapshot final;
        CHECK(queue.snapshot(final) == OK && final.tasks.size() == 4);

        // Close concurrently with a render pass. A parent may reject a
        // control write before the child's on_destroy callback can wake us.
        for (int i = 0; i < 6; ++i) {
            Manager live(session);
            CHECK(live.open(true));
            live.samples_.request();
            CHECK(live.dispatch(true) == Screen::MANAGER);
            CHECK(live.tasks_.set_current_index(live.shown_.tasks.size() - 1) ==
                  OK);
            ErrorCode result = ErrorCode::INVALID_STATE;
            std::thread close([&] { result = live.window_.close(); });
            auto screen = live.dispatch(true);
            close.join();
            CHECK(result == OK);
            if (screen == Screen::MANAGER) screen = live.dispatch(true);
            CHECK(screen == Screen::COMPACT);
        }
        return true;
    }

    bool smoke_popup_close() {
        Session session;
        CHECK(session.queue.start(60000, SUBSTEPS) == OK);
        Manager manager(session);
        CHECK(manager.open(false));
        manager.add_.request();
        CHECK(manager.dispatch(false) == Screen::MANAGER && manager.dialog_);

        const auto main_window = find_own_window(L"ViewFerry Download Manager");
        const auto form = find_own_window(L"New download - ViewFerry");
        CHECK(main_window && form);
        CHECK(manager.dialog_->focus_mirror_for_smoke());
        const auto thread = GetWindowThreadProcessId(form, nullptr);
        CHECK(thread != 0);
        GUITHREADINFO info = {};
        info.cbSize = sizeof(info);
        CHECK(GetGUIThreadInfo(thread, &info));
        const auto mirror = info.hwndFocus;
        CHECK(mirror && IsChild(form, mirror));
        CHECK(PostMessageW(mirror, WM_KEYDOWN, VK_F4, 1));
        CHECK(eventually([&] {
            return GetGUIThreadInfo(thread, &info) &&
                   (info.flags & GUI_INMENUMODE) &&
                   info.hwndMenuOwner == mirror;
        }));

        // Close the owner while the form's native menu is still running.
        // The demo must retire the form through its ordinary shutdown path.
        CHECK(PostMessageW(main_window, WM_CLOSE, 0, 0));
        CHECK(eventually([&] { return manager.add_.closed(); }));
        std::fputs("Owner closing with the Mirror popup open.\n", stderr);
        CHECK(manager.dispatch(false) == Screen::QUIT);
        CHECK(!manager.dialog_ && !IsWindow(form));
        return true;
    }
}  // namespace downloads

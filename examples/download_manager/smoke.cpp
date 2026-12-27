// SPDX-License-Identifier: Apache-2.0

#include "manager.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cwchar>
#else
#include <unistd.h>

#include "x11_test_window.hpp"
#endif

#include <chrono>
#include <cstdint>
#include <cstdio>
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

#ifdef _WIN32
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

        HWND focused_child(HWND window) noexcept {
            GUITHREADINFO info = {};
            info.cbSize = sizeof(info);
            const auto thread = GetWindowThreadProcessId(window, nullptr);
            return thread && GetGUIThreadInfo(thread, &info) &&
                           IsChild(window, info.hwndFocus)
                       ? info.hwndFocus
                       : nullptr;
        }

        bool send(HWND child, UINT message, WPARAM key,
                  LPARAM flags = 1) noexcept {
            DWORD_PTR result = 0;
            return child &&
                   SendMessageTimeoutW(child, message, key, flags,
                                       SMTO_ABORTIFHUNG, 3000, &result);
        }

        bool press(HWND child, WPARAM key) noexcept {
            return send(child, WM_KEYDOWN, key) &&
                   send(child, WM_KEYUP, key, 0xc0000001u);
        }

        HWND tab(HWND window, HWND before, bool reverse) {
            // Tab is routed by the message loop, not the child window proc.
            if (focused_child(window) != before ||
                (reverse && !send(before, WM_KEYDOWN, VK_SHIFT)) ||
                !PostMessageW(before, WM_KEYDOWN, VK_TAB, 1)) {
                return nullptr;
            }
            HWND after = nullptr;
            if (!eventually([&] {
                    after = focused_child(window);
                    return after && after != before;
                }) ||
                !send(after, WM_KEYUP, VK_TAB, 0xc0000001u) ||
                (reverse && !send(after, WM_KEYUP, VK_SHIFT, 0xc0000001u))) {
                return nullptr;
            }
            return after;
        }
#else
        std::string probe_title(const char* title) {
            return std::string(title) + " - smoke " + std::to_string(getpid());
        }
#endif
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

#ifdef _WIN32
    bool smoke_keyboard() {
        Session session;
        CHECK(session.queue.start(60000, SUBSTEPS) == OK);
        Manager manager(session);
        CHECK(manager.open(false));
        const auto owner = find_own_window(L"ViewFerry Download Manager");
        const auto launcher = focused_child(owner);
        bool focused = false;
        CHECK(owner && launcher && manager.add_.is_focused(focused) == OK &&
              focused);

        const auto open_form = [&]() -> HWND {
            if (!press(launcher, VK_RETURN) ||
                manager.dispatch(false) != Screen::MANAGER ||
                !manager.dialog_) {
                return nullptr;
            }
            return find_own_window(L"New download - ViewFerry");
        };
        const auto closed = [&] {
            return manager.dispatch(false) == Screen::MANAGER &&
                   !manager.dialog_ && focused_child(owner) == launcher;
        };

        const HWND form = open_form();
        CHECK(form);
        HWND fields[7] = {};
        fields[0] = focused_child(form);
        CHECK(fields[0]);
        for (int i = 1; i < 7; ++i) {
            fields[i] = tab(form, fields[i - 1], false);
            CHECK(fields[i]);
            for (int j = 0; j < i; ++j) {
                CHECK(fields[j] != fields[i]);
            }
        }
        CHECK(tab(form, fields[6], false) == fields[0]);
        for (int i = 6; i >= 0; --i) {
            CHECK(tab(form, fields[(i + 1) % 7], true) == fields[i]);
        }

        // All selected by default. Reject a blank destination even when
        // submission came from Mirror, then focus the first invalid field.
        const auto path = fields[0];
        const auto mirror = fields[1];
        CHECK(press(path, VK_DELETE) && tab(form, path, false) == mirror);
        CHECK(press(mirror, VK_RETURN) && focused_child(form) == path &&
              !manager.dialog_->closing());
        CHECK(send(path, WM_CHAR, 0x4e2d) && send(path, WM_CHAR, '1'));
        CHECK(tab(form, path, false) == mirror);
        CHECK(send(mirror, WM_KEYDOWN, VK_CONTROL) && press(mirror, 'A') &&
              send(mirror, WM_KEYUP, VK_CONTROL) && press(mirror, VK_DELETE));
        CHECK(tab(form, mirror, true) == path && press(path, VK_RETURN) &&
              focused_child(form) == mirror && !manager.dialog_->closing());

        // Use a custom mirror, select the next priority and enable just the
        // first checkbox. The resulting task identifies the visited fields.
        CHECK(send(mirror, WM_CHAR, 'X') &&
              tab(form, mirror, false) == fields[2] &&
              press(fields[2], VK_DOWN) &&
              tab(form, fields[2], false) == fields[3] &&
              press(fields[3], VK_SPACE) &&
              tab(form, fields[3], true) == fields[2] &&
              tab(form, fields[2], true) == mirror);
        CHECK(send(mirror, WM_KEYDOWN, VK_RETURN, 1L << 30) &&
              !manager.dialog_->closing());
        CHECK(press(mirror, VK_RETURN) && manager.dialog_->closing() &&
              press(mirror, VK_RETURN));
        CHECK(eventually(closed));
        CHECK(!IsWindow(form) && manager.shown_.tasks.size() == 1);
        const auto& options = manager.shown_.tasks.front().options;
        CHECK(options.destination ==
                  "\xe4\xb8\xad"
                  "1" &&
              options.mirror == "X" && options.priority == 4 &&
              options.fail_once && !options.auto_retry);

        const HWND second = open_form();
        CHECK(second && press(focused_child(second), VK_ESCAPE));
        CHECK(eventually(closed) && manager.shown_.tasks.size() == 1);
        const HWND third = open_form();
        CHECK(third && press(focused_child(third), VK_RETURN));
        CHECK(eventually(closed) && manager.shown_.tasks.size() == 2);
        CHECK(manager.shown_.tasks[1].options.destination ==
              "downloads/file-2.bin");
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
#else
    bool smoke_keyboard() {
        using view_ferry_test::NativeWindow;
        Session session;
        CHECK(session.queue.start(60000, SUBSTEPS) == OK);
        Manager manager(session);
        CHECK(manager.open(false));
        const auto owner_title = probe_title("ViewFerry Download Manager");
        const auto form_title = probe_title("New download - ViewFerry");
        CHECK(manager.window_.set_title(owner_title) == OK);
        NativeWindow owner, form;
        CHECK(owner.ready() && form.ready() &&
              eventually([&] { return owner.find(owner_title); }));

        const auto launcher_focused = [&] {
            bool focused = false;
            return manager.add_.is_focused(focused) == OK && focused;
        };
        CHECK(eventually(launcher_focused));

        const auto open_form = [&] {
            return owner.stroke(XK_Return) && eventually([&] {
                       return manager.dispatch(false) == Screen::MANAGER &&
                              manager.dialog_;
                   }) &&
                   manager.dialog_->title_for_smoke(form_title) &&
                   eventually([&] {
                       return form.find(form_title) && form.is_mapped(true) &&
                              manager.dialog_->field_focused_for_smoke(0);
                   });
        };
        const auto closed = [&] {
            return manager.dispatch(false) == Screen::MANAGER &&
                   !manager.dialog_ && !form.exists() && launcher_focused();
        };
        const auto focused = [&](std::size_t field) {
            return eventually([&] {
                return manager.dialog_->field_focused_for_smoke(field);
            });
        };
        const auto tab = [&](std::size_t field, bool reverse = false) {
            return form.stroke(XK_Tab, reverse ? XCB_MOD_MASK_SHIFT : 0) &&
                   focused(field);
        };
        CHECK(open_form());
        for (std::size_t field = 1; field < 7; ++field) {
            CHECK(tab(field));
        }
        CHECK(tab(0));
        for (std::size_t field = 7; field > 0; --field) {
            CHECK(tab(field - 1, true));
        }

        // Only the focused field can handle the synthetic native keys.
        CHECK(form.stroke(XK_Delete) && tab(1));
        CHECK(form.stroke(XK_Return) && focused(0) &&
              !manager.dialog_->closing());
        CHECK(form.stroke(XK_n) && form.stroke(XK_1) && tab(1));
        CHECK(form.stroke(XK_a, XCB_MOD_MASK_CONTROL) &&
              form.stroke(XK_Delete) && tab(0, true));
        CHECK(form.stroke(XK_Return) && focused(1) &&
              !manager.dialog_->closing());
        CHECK(form.stroke(XK_x, XCB_MOD_MASK_SHIFT) && tab(2) &&
              form.stroke(XK_Down) && tab(3) && form.stroke(XK_space) &&
              tab(2, true) && tab(1, true));

        // Keep the form alive while more presses enter its native queue.
        CHECK(form.stroke(XK_Return) &&
              eventually([&] { return manager.dialog_->closing(); }) &&
              form.stroke(XK_Return) && eventually(closed));
        CHECK(manager.shown_.tasks.size() == 1);
        const auto& options = manager.shown_.tasks.front().options;
        CHECK(options.destination == "n1" && options.mirror == "X" &&
              options.priority == 4 && options.fail_once &&
              !options.auto_retry);

        CHECK(open_form() && tab(1));
        view_ferry::ControlPosition sample{};
        CHECK(manager.dialog_->mirror_popup_probe_for_smoke(sample));
        const auto pixel = [&](std::uint32_t color) {
            return form.has_color(static_cast<std::int16_t>(sample.x),
                                  static_cast<std::int16_t>(sample.y), color);
        };
        const auto theme = session.theme();
        CHECK(form.stroke(XK_F4) &&
              eventually([&] { return pixel(theme.selection); }));
        CHECK(form.stroke(XK_Down) && form.stroke(XK_Return) && eventually([&] {
                  std::string text;
                  return manager.dialog_->mirror_text_for_smoke(text) &&
                         text == "Mirror A" && !pixel(theme.selection);
              }) &&
              !manager.dialog_->closing());
        // Reopen from a checked second row, move to the first and cancel it.
        CHECK(form.stroke(XK_F4) && form.stroke(XK_Up) &&
              eventually([&] { return pixel(theme.selection); }));
        CHECK(form.stroke(XK_Escape) &&
              eventually([&] { return !pixel(theme.selection); }) &&
              !manager.dialog_->closing());
        std::string mirror;
        CHECK(manager.dialog_->mirror_text_for_smoke(mirror) &&
              mirror == "Mirror A" && focused(1));
        CHECK(form.stroke(XK_Escape) && eventually(closed) &&
              manager.shown_.tasks.size() == 1);

        CHECK(open_form() && form.stroke(XK_Return) && eventually(closed));
        CHECK(manager.shown_.tasks.size() == 2 &&
              manager.shown_.tasks[1].options.destination ==
                  "downloads/file-2.bin");
        return true;
    }

    bool smoke_popup_close() {
        using view_ferry_test::NativeWindow;
        Session session;
        CHECK(session.queue.start(60000, SUBSTEPS) == OK);
        Manager manager(session);
        CHECK(manager.open(false));
        manager.add_.request();
        CHECK(manager.dispatch(false) == Screen::MANAGER && manager.dialog_);
        const auto owner_title = probe_title("ViewFerry Download Manager");
        const auto form_title = probe_title("New download - ViewFerry");
        CHECK(manager.window_.set_title(owner_title) == OK &&
              manager.dialog_->title_for_smoke(form_title));
        NativeWindow owner, form;
        CHECK(owner.ready() && form.ready() && eventually([&] {
                  return owner.find(owner_title) && form.find(form_title);
              }));
        CHECK(manager.dialog_->focus_mirror_for_smoke());
        view_ferry::ControlPosition sample{};
        CHECK(manager.dialog_->mirror_popup_probe_for_smoke(sample));
        CHECK(form.stroke(XK_F4) && eventually([&] {
                  return form.has_color(static_cast<std::int16_t>(sample.x),
                                        static_cast<std::int16_t>(sample.y),
                                        session.theme().selection);
              }));
        CHECK(owner.request_close());
        CHECK(eventually([&] { return manager.add_.closed(); }));
        CHECK(manager.dispatch(false) == Screen::QUIT);
        CHECK(!manager.dialog_ &&
              eventually([&] { return !form.exists() && !owner.exists(); }));
        return true;
    }
#endif
}  // namespace downloads

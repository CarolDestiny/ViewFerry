// SPDX-License-Identifier: Apache-2.0

#include "manager.hpp"

#include <algorithm>
#include <chrono>
#include <thread>
#include <utility>

#include "../responsive.hpp"

namespace downloads {
    using namespace view_ferry;
    using namespace demo;

    namespace {
        constexpr auto OK = ErrorCode::SUCCESS;

        const char* name(State state) noexcept {
            switch (state) {
                case State::QUEUED:
                    return "Queued";
                case State::RUNNING:
                    return "Running";
                case State::PAUSED:
                    return "Paused";
                case State::CANCELLED:
                    return "Cancelled";
                case State::FAILED:
                    return "Failed";
                case State::COMPLETED:
                    return "Complete";
            }
            return "";
        }

        bool pending(State state) noexcept {
            return state == State::RUNNING || state == State::QUEUED ||
                   state == State::PAUSED;
        }

        std::string summary(const Snapshot& snapshot) {
            unsigned running = 0, queued = 0, paused = 0, failed = 0, done = 0;
            for (const auto& task : snapshot.tasks) {
                running += task.state == State::RUNNING;
                queued += task.state == State::QUEUED;
                paused += task.state == State::PAUSED;
                failed += task.state == State::FAILED;
                done += task.state == State::COMPLETED;
            }
            std::string text = std::to_string(running) + " / " +
                               std::to_string(snapshot.limit) + " running";
            if (queued) text += "    " + std::to_string(queued) + " queued";
            if (paused) text += "    " + std::to_string(paused) + " paused";
            if (failed) text += "    " + std::to_string(failed) + " failed";
            if (done) text += "    " + std::to_string(done) + " complete";
            return text;
        }

        ModelValue value(ModelValueKind kind) {
            ModelValue initial;
            initial.kind = kind;
            return initial;
        }

        // A small BGRA download glyph, rendered through the public Image API.
        std::vector<std::uint8_t> icon_pixels() {
            std::vector<std::uint8_t> pixels(80 * 80 * 4);
            for (int y = 0; y < 80; ++y) {
                for (int x = 0; x < 80; ++x) {
                    const int dx = std::abs(2 * x - 79);
                    const int dy = std::abs(2 * y - 79);
                    const int cx = std::max(0, dx - 40);
                    const int cy = std::max(0, dy - 40);
                    if (cx * cx + cy * cy > 39 * 39) continue;
                    const bool white =
                        (dx < 8 && y >= 16 && y <= 47) ||
                        (dx < 34 && std::abs(dx + y * 2 - 96) < 10) ||
                        (dx < 44 && y >= 57 && y < 64);
                    const auto i = (80 * y + x) * 4;
                    pixels[i] = white ? 255 : 235;
                    pixels[i + 1] = white ? 255 : 147 - y;
                    pixels[i + 2] = white ? 255 : 30 + y / 2;
                    pixels[i + 3] = 255;
                }
            }
            return pixels;
        }

        void retire(MainWindows& window) noexcept {
            // A nested dispatch can reject teardown during a control callback.
            // Keep the controls alive until the owner thread can finish.
            while (window.destruct() == ErrorCode::INVALID_STATE) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        bool closing(MainWindows& window) noexcept {
            const auto state = window.state();
            return state == MainWindowsState::CLOSING ||
                   state == MainWindowsState::STOPPED;
        }

        bool page(TabView& tabs, ScrollView& viewport, Panel& content,
                  const char* title) {
            return viewport.set_auto_size(true) == OK &&
                   viewport.set_vertical_scrollbar(true) == OK &&
                   viewport.set_content(content) == OK &&
                   tabs.add_page(viewport, title) == OK;
        }

        LayoutConstraints stretch(int minimum) noexcept {
            auto rule = field(minimum);
            rule.height = layout_stretch();
            return rule;
        }
    }  // namespace

    void Signal::wake() noexcept {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            pending_ = true;
        }
        ready_.notify_one();
    }

    void Signal::wait(bool retry_close) {
        std::unique_lock<std::mutex> lock(mutex_);
        const auto pending = [this] { return pending_; };
        if (retry_close) {
            // A callback still pumping its own queue can defer teardown.
            ready_.wait_for(lock, std::chrono::milliseconds(16), pending);
        } else {
            ready_.wait(lock, pending);
        }
        pending_ = false;
    }

    Theme Session::theme() const noexcept {
        return dark ? dark_theme() : light_theme();
    }

    void Action::request() noexcept {
        pending_ = true;
        signal_.wake();
    }

    void Action::on_click(const ButtonClickEvent&) noexcept { request(); }

    void Action::on_destroy() noexcept {
        closed_ = true;
        signal_.wake();
    }

    void TaskList::on_selection_changed(std::size_t index) noexcept {
        // The queue is append-only. IDs are stable and one-based.
        selected_ =
            index == NO_SELECTION ? 0 : static_cast<unsigned>(index + 1);
        signal_.wake();
    }

    bool TaskMenu::configure() {
        std::vector<MenuItem> items(4);
        items[0].id = "pause";
        items[0].text = "Pause";
        items[1].id = "resume";
        items[1].text = "Resume";
        items[2].id = "cancel";
        items[2].text = "Cancel task";
        items[3].id = "retry";
        items[3].text = "Retry from start";
        for (auto& item : items) item.enabled = false;
        return set_items(items) == OK;
    }

    bool TaskMenu::display(const Task* task) {
        const auto state = task ? task->state : State::CANCELLED;
        return set_enabled("pause", state == State::QUEUED ||
                                        state == State::RUNNING) == OK &&
               set_enabled("resume", state == State::PAUSED) == OK &&
               set_enabled("cancel", pending(state)) == OK &&
               set_enabled("retry", state == State::FAILED) == OK;
    }

    void TaskMenu::on_action(const MenuAction& action) noexcept {
        // Resolve the key at activation. The selection may change again
        // before the application thread receives the next snapshot.
        const auto id = tasks_.selected_id();
        if (!id) return;
        if (action.id == "pause") session_.queue.pause(id);
        if (action.id == "resume") session_.queue.resume(id);
        if (action.id == "cancel") session_.queue.cancel(id);
        if (action.id == "retry") session_.queue.retry(id);
        // Completion may have won the race. Always reconcile with the queue.
        session_.signal.wake();
    }

    Manager::Manager(Session& session)
        : session_(session),
          amount_(value(ModelValueKind::INTEGER)),
          summary_(value(ModelValueKind::TEXT)),
          tasks_(session.signal),
          menu_(session, tasks_),
          add_(session.signal),
          samples_(session.signal),
          apply_(session.signal),
          compact_(session.signal),
          quit_(session.signal) {}

    Manager::~Manager() noexcept {
        dialog_.reset();
        retire(window_);
    }

    bool Manager::build_queue() {
        auto icon = caption(40);
        icon.height = layout_pixels(40);
        auto toolbar = band(38);
        toolbar.width = layout_pixels(268);
        toolbar.vertical_alignment = LayoutAlignment::CENTER;
        LayoutConstraints fill;
        fill.min_width = fill.min_height = 1;
        auto split = row(620);
        split.gap = 20;
        auto left = stretch(0);
        left.width = layout_stretch(1.2f);

        return title_.set_text("Downloads") == OK &&
               title_.set_style(LabelStyle::TITLE) == OK &&
               subtitle_.set_text(
                   "Simulation only   /   No files or network") == OK &&
               subtitle_.set_style(LabelStyle::MUTED) == OK &&
               icon_.set_pixels({80, 80}, icon_pixels()) == OK &&
               titles_.set_flow_layout(column(0, 0)) == OK &&
               titles_.add_child(title_) == OK &&
               titles_.add_child(subtitle_) == OK &&
               identity_.set_flow_layout(row()) == OK &&
               identity_.add_child(icon_, icon) == OK &&
               identity_.add_child(titles_, field()) == OK &&
               add_.set_text("+  New task") == OK &&
               samples_.set_text("Try 3 samples") == OK &&
               tools_.set_flow_layout(row()) == OK &&
               tools_.add_child(add_, field(36)) == OK &&
               tools_.add_child(samples_, field(36)) == OK &&
               toolbar_.add_item(tools_, fill) == OK &&
               header_.set_flow_layout(row(600)) == OK &&
               header_.add_child(identity_, field()) == OK &&
               header_.add_child(toolbar_, toolbar) == OK &&
               list_title_.set_text("No tasks yet") == OK &&
               list_title_.set_style(LabelStyle::HEADING) == OK &&
               tasks_.set_model(&rows_) == OK &&
               list_.set_flow_layout(column()) == OK &&
               list_.add_child(list_title_, field(26)) == OK &&
               list_.add_child(tasks_, stretch(112)) == OK &&
               detail_title_.set_text("Task details") == OK &&
               detail_title_.set_style(LabelStyle::HEADING) == OK &&
               destination_.set_text("Select a task to see its progress.") ==
                   OK &&
               metadata_.set_text("Try 3 samples to see queuing and retry.") ==
                   OK &&
               metadata_.set_style(LabelStyle::MUTED) == OK &&
               progress_text_.set_text("Idle") == OK &&
               progress_.set_range(0, 100 * SUBSTEPS) == OK &&
               amount_binding_.bind(amount_, amount_target_) == OK &&
               menu_.configure() && details_.set_flow_layout(column()) == OK &&
               details_.add_child(detail_title_, field(26)) == OK &&
               details_.add_child(destination_) == OK &&
               details_.add_child(metadata_) == OK &&
               details_.add_child(progress_text_, field(22)) == OK &&
               details_.add_child(progress_, band(12)) == OK &&
               details_.add_child(menu_, band(120)) == OK &&
               columns_.set_flow_layout(split) == OK &&
               columns_.add_child(list_, left) == OK &&
               columns_.add_child(details_, stretch(0)) == OK &&
               compact_.set_text("Compact view") == OK &&
               quit_.set_text("Quit") == OK &&
               status_.set_progress_visible(false) == OK &&
               status_binding_.bind(summary_, status_target_) == OK &&
               footer_.set_flow_layout(row(540)) == OK &&
               footer_.add_child(status_, field(38)) == OK &&
               footer_.add_child(compact_, caption(130)) == OK &&
               footer_.add_child(quit_, caption(74)) == OK &&
               queue_page_.set_flow_layout(column(18, 14)) == OK &&
               queue_page_.add_child(header_) == OK &&
               queue_page_.add_child(rule_, band(2)) == OK &&
               queue_page_.add_child(columns_, stretch(0)) == OK &&
               queue_page_.add_child(footer_) == OK &&
               page(tabs_, queue_view_, queue_page_, "Downloads");
    }

    bool Manager::build_settings() {
        return settings_title_.set_style(LabelStyle::TITLE) == OK &&
               settings_title_.set_text("Settings") == OK &&
               limit_text_.set_text("Maximum simultaneous tasks") == OK &&
               limit_.set_items({"1 task", "2 tasks", "3 tasks", "4 tasks"}) ==
                   OK &&
               limit_.set_current_index(shown_.limit - 1) == OK &&
               limit_help_.set_text(
                   "Reducing the limit puts lower-priority tasks back in the "
                   "queue. They keep their progress.") == OK &&
               limit_help_.set_style(LabelStyle::MUTED) == OK &&
               theme_text_.set_text("Window theme") == OK &&
               light_.set_text("Light") == OK && dark_.set_text("Dark") == OK &&
               light_.set_group("theme") == OK &&
               dark_.set_group("theme") == OK &&
               (session_.dark ? dark_ : light_).set_checked(true) == OK &&
               palette_.set_flow_layout(row()) == OK &&
               palette_.add_child(light_, field()) == OK &&
               palette_.add_child(dark_, field()) == OK &&
               retry_text_.set_text("Retry once by default for new tasks") ==
                   OK &&
               retry_.set_checked(session_.auto_retry) == OK &&
               priority_text_.set_text("Default priority  (1 low to 5 high)") ==
                   OK &&
               priority_.set_range(1, 5) == OK && priority_.set_step(1) == OK &&
               priority_.set_value(session_.priority) == OK &&
               fields_.set_flow_layout(grid(530)) == OK &&
               fields_.add_child(limit_text_, field()) == OK &&
               fields_.add_child(limit_, field(36)) == OK &&
               fields_.add_child(priority_text_, field()) == OK &&
               fields_.add_child(priority_, band(34)) == OK &&
               fields_.add_child(retry_text_, field()) == OK &&
               fields_.add_child(retry_, caption(52)) == OK &&
               fields_.add_child(theme_text_, field()) == OK &&
               fields_.add_child(palette_) == OK &&
               apply_.set_text("Apply settings") == OK &&
               confirmation_.set_style(LabelStyle::MUTED) == OK &&
               confirmation_.set_text("Settings last until you quit.") == OK &&
               settings_page_.set_flow_layout(column(22, 16)) == OK &&
               settings_page_.add_child(settings_title_) == OK &&
               settings_page_.add_child(fields_) == OK &&
               settings_page_.add_child(limit_help_) == OK &&
               settings_page_.add_child(settings_rule_, band(2)) == OK &&
               settings_page_.add_child(apply_, caption(160)) == OK &&
               settings_page_.add_child(confirmation_) == OK &&
               page(tabs_, settings_view_, settings_page_, "Settings");
    }

    bool Manager::build_log() {
        return log_title_.set_style(LabelStyle::TITLE) == OK &&
               log_title_.set_text("Activity") == OK &&
               log_help_.set_text(
                   "Latest events first   /   Last 64 entries") == OK &&
               log_help_.set_style(LabelStyle::MUTED) == OK &&
               log_.set_model(&history_) == OK &&
               log_page_.set_flow_layout(column(18, 10)) == OK &&
               log_page_.add_child(log_title_) == OK &&
               log_page_.add_child(log_help_) == OK &&
               log_page_.add_child(log_, stretch(196)) == OK &&
               page(tabs_, log_view_, log_page_, "Activity");
    }

    bool Manager::open(bool hidden) {
        Snapshot initial;
        if (session_.queue.snapshot(initial) != OK) return false;
        shown_.limit = initial.limit;
        return window_.construct() == OK &&
               window_.set_title("ViewFerry Download Manager") == OK &&
               window_.set_size(852, 546) == OK &&
               window_.set_theme(session_.theme()) == OK && build_queue() &&
               build_settings() && build_log() && window_.attach(tabs_) == OK &&
               window_.set_layout(tabs_, {}) == OK &&
               window_.relayout() == OK && update(hidden) &&
               (hidden ||
                (window_.show() == OK && add_.focus_if_unset() == OK));
    }

    bool Manager::apply_settings() {
        std::size_t index = 0;
        bool dark = false, retry = false;
        int priority = 0;
        if (limit_.current_index(index) != OK || index >= 4 ||
            dark_.is_checked(dark) != OK || retry_.is_checked(retry) != OK ||
            priority_.value(priority) != OK ||
            session_.queue.set_limit(static_cast<unsigned>(index + 1)) != OK) {
            return false;
        }
        session_.dark = dark;
        session_.auto_retry = retry;
        session_.priority = priority;
        return window_.set_theme(session_.theme()) == OK &&
               confirmation_.set_text(
                   "Applied for this session. New tasks start at priority " +
                   std::to_string(priority) + ".") == OK;
    }

    bool Manager::add_examples(unsigned& first_id) {
        const char* files[] = {"design-assets.zip", "city-map.bin",
                               "notes.pdf"};
        const char* mirrors[] = {"Primary", "Mirror A", "Mirror B"};
        for (unsigned i = 0; i < 3; ++i) {
            Options options;
            options.destination = std::string("downloads/") + files[i];
            options.mirror = mirrors[i];
            options.fail_once = i == 1;
            options.auto_retry = false;
            unsigned id = 0;
            if (session_.queue.add(options, id) != OK) return false;
            if (i == 0) first_id = id;
        }
        return true;
    }

    bool Manager::update(bool hidden) {
        unsigned select_id = shown_.tasks.empty() ? session_.selection : 0;
        if (apply_.take() && !apply_settings()) return false;
        if (samples_.take() && !add_examples(select_id)) return false;
        if (add_.take() && !dialog_) {
            Options defaults;
            defaults.destination = "downloads/file-" +
                                   std::to_string(shown_.tasks.size() + 1) +
                                   ".bin";
            defaults.priority = session_.priority;
            defaults.auto_retry = session_.auto_retry;
            dialog_.reset(new AddDialog(session_.queue, session_.signal));
            if (add_.disable() != OK ||
                !dialog_->show_form(window_, session_.theme(), defaults,
                                    hidden)) {
                return false;
            }
        }
        if (dialog_ && dialog_->finished()) {
            const unsigned added = dialog_->added_id();
            dialog_.reset();
            if (add_.enable() != OK) return false;
            if (added) {
                select_id = added;
                if (tabs_.set_current_index(0) != OK) return false;
            }
            // A modeless form can be cancelled while the owner shows
            // Settings or Activity. Keep focus on that page in this case.
            std::size_t page = 0;
            if (!hidden && tabs_.current_index(page) == OK && page == 0) {
                (void)add_.focus_if_unset();
            }
        }

        Snapshot next;
        return session_.queue.snapshot(next) == OK && present(next, select_id);
    }

    bool Manager::show_details(const Task* task, const Task* previous) {
        if (!task) return true;
        const auto& options = task->options;
        if (!previous || task->id != previous->id ||
            task->attempt != previous->attempt ||
            task->state != previous->state) {
            auto message = options.mirror + "   /   Priority " +
                           std::to_string(options.priority) +
                           "   /   Attempt " + std::to_string(task->attempt);
            if (task->state == State::FAILED) {
                message += "\nSimulated failure. Retry to finish.";
            } else if (options.fail_once && task->attempt == 1 &&
                       pending(task->state)) {
                message += options.auto_retry
                               ? "\nWill retry automatically at 40%."
                               : "\nWill simulate a failure at 40%.";
            }
            if (detail_title_.set_text("Task #" + std::to_string(task->id)) !=
                    OK ||
                destination_.set_text(options.destination) != OK ||
                metadata_.set_text(message) != OK ||
                progress_text_.set_text(name(task->state)) != OK ||
                progress_text_.set_error(task->state == State::FAILED) != OK ||
                !menu_.display(task))
                return false;
        }
        ModelChange change;
        auto progress = value(ModelValueKind::INTEGER);
        progress.integer_value = task->progress * SUBSTEPS + task->substep;
        return amount_.write(progress, change) == OK &&
               amount_binding_.last_error() == OK;
    }

    bool Manager::present(Snapshot& next, unsigned select_id) {
        ModelChange change;
        if (next.tasks.size() != shown_.tasks.size() &&
            list_title_.set_text("Task queue   /   " +
                                 std::to_string(next.tasks.size())) != OK) {
            return false;
        }
        for (std::size_t i = 0; i < next.tasks.size(); ++i) {
            const auto& task = next.tasks[i];
            const bool insert = i >= shown_.tasks.size();
            if (!insert && shown_.tasks[i].progress == task.progress &&
                shown_.tasks[i].state == task.state)
                continue;
            ModelItem row;
            row.key = std::to_string(task.id);
            row.text = "#" + row.key + "    " + std::to_string(task.progress) +
                       "%    " + name(task.state) + "    " +
                       task.options.destination;
            if ((insert ? rows_.insert(i, row, change)
                        : rows_.update(i, row, change)) != OK)
                return false;
        }

        // Publish only unseen events, retaining the identity of older entries
        // even when several equal messages arrive in the same update.
        if (next.log_sequence != shown_.log_sequence) {
            std::size_t count = shown_.log.size();
            for (std::size_t i = 0; i < next.log.size(); ++i) {
                const auto sequence =
                    next.log_sequence - next.log.size() + i + 1;
                if (sequence <= shown_.log_sequence) continue;
                if (count == next.log.size()) {
                    if (history_.remove(count - 1, change) != OK) return false;
                    --count;
                }
                ModelItem item;
                item.key = std::to_string(sequence);
                item.text = item.key + "     " + next.log[i];
                if (history_.insert(0, item, change) != OK) return false;
                ++count;
            }
            auto text = value(ModelValueKind::TEXT);
            text.text_value = summary(next);
            if (summary_.write(text, change) != OK ||
                status_binding_.last_error() != OK)
                return false;
        }

        if (!next.tasks.empty() && shown_.tasks.empty() && !select_id)
            select_id = 1;
        if (select_id && tasks_.set_current_index(select_id - 1) != OK)
            return false;
        const auto current = tasks_.selected_id();
        const auto old = session_.selection;
        const auto* previous = old && old <= shown_.tasks.size()
                                   ? &shown_.tasks[old - 1]
                                   : nullptr;
        const auto* task = current && current <= next.tasks.size()
                               ? &next.tasks[current - 1]
                               : nullptr;
        if (!show_details(task, previous)) return false;
        session_.selection = task ? task->id : 0;
        shown_ = std::move(next);
        return true;
    }

    Screen Manager::after_close() {
        dialog_.reset();
        Snapshot last;
        if (session_.queue.snapshot(last) != OK) return Screen::ERROR;
        for (const auto& task : last.tasks) {
            if (pending(task.state)) return Screen::COMPACT;
        }
        return Screen::QUIT;
    }

    Screen Manager::next_screen() {
        if (quit_.take()) return Screen::QUIT;
        if (compact_.take()) return Screen::COMPACT;
        return add_.closed() ? after_close() : Screen::MANAGER;
    }

    Screen Manager::dispatch(bool hidden) {
        const auto next = next_screen();
        if (next != Screen::MANAGER) return next;
        if (update(hidden)) return Screen::MANAGER;
        // Win32 can reject an update during parent destruction, before
        // the child button receives its own destruction notification.
        return closing(window_) ? after_close() : Screen::ERROR;
    }

    Screen Manager::run() {
        if (!open(false)) return Screen::ERROR;
        for (;;) {
            session_.signal.wait(dialog_ && dialog_->closing());
            const auto next = dispatch(false);
            if (next != Screen::MANAGER) return next;
        }
    }

    Compact::Compact(Session& session)
        : session_(session), reopen_(session.signal), quit_(session.signal) {}

    Compact::~Compact() noexcept { retire(window_); }

    bool Compact::open(bool hidden) {
        return window_.construct() == OK &&
               window_.set_title("ViewFerry Downloads") == OK &&
               window_.set_size(440, 232) == OK &&
               window_.set_theme(session_.theme()) == OK &&
               title_.set_style(LabelStyle::HEADING) == OK &&
               title_.set_text("Download activity") == OK &&
               note_.set_text(
                   "Closing this window stops all tasks and quits.") == OK &&
               note_.set_style(LabelStyle::MUTED) == OK &&
               reopen_.set_text("Open manager") == OK &&
               quit_.set_text("Quit") == OK &&
               progress_.set_range(0, 100 * SUBSTEPS) == OK &&
               actions_.set_flow_layout(row(255)) == OK &&
               actions_.add_child(reopen_, field(36)) == OK &&
               actions_.add_child(quit_, field(36)) == OK &&
               page_.set_flow_layout(column(16, 10)) == OK &&
               page_.add_child(title_) == OK &&
               page_.add_child(status_) == OK &&
               page_.add_child(progress_, band(12)) == OK &&
               page_.add_child(note_) == OK &&
               page_.add_child(actions_) == OK &&
               mount(window_, viewport_, page_) && update() &&
               (hidden || window_.show() == OK);
    }

    bool Compact::update() {
        Snapshot snapshot;
        if (session_.queue.snapshot(snapshot) != OK) return false;
        std::uint64_t amount = 0, count = 0;
        for (const auto& task : snapshot.tasks) {
            if (task.state == State::CANCELLED) continue;
            amount += task.progress * SUBSTEPS + task.substep;
            ++count;
        }
        const auto text = summary(snapshot);
        std::string before;
        return status_.text(before) == OK &&
               (before == text || status_.set_text(text) == OK) &&
               progress_.set_value(count ? static_cast<unsigned>(amount / count)
                                         : 0) == OK;
    }

    Screen Compact::next_screen() {
        if (quit_.take() || reopen_.closed()) return Screen::QUIT;
        return reopen_.take() ? Screen::MANAGER : Screen::COMPACT;
    }

    Screen Compact::run() {
        if (!open(false)) return Screen::ERROR;
        for (;;) {
            session_.signal.wait(false);
            const auto next = next_screen();
            if (next != Screen::COMPACT) return next;
            if (!update())
                return closing(window_) ? Screen::QUIT : Screen::ERROR;
        }
    }
}  // namespace downloads

// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_MANAGER_HPP_
#define VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_MANAGER_HPP_

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <view_ferry/button.hpp>
#include <view_ferry/combo_box.hpp>
#include <view_ferry/control_binding.hpp>
#include <view_ferry/image.hpp>
#include <view_ferry/item_model.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/list_view.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/menu.hpp>
#include <view_ferry/panel.hpp>
#include <view_ferry/progress_bar.hpp>
#include <view_ferry/radio_button.hpp>
#include <view_ferry/scroll_view.hpp>
#include <view_ferry/separator.hpp>
#include <view_ferry/slider.hpp>
#include <view_ferry/status_bar.hpp>
#include <view_ferry/tab_view.hpp>
#include <view_ferry/toggle_switch.hpp>
#include <view_ferry/toolbar.hpp>
#include <view_ferry/value_model.hpp>

#include "add_dialog.hpp"
#include "queue.hpp"

namespace downloads {
    constexpr unsigned SUBSTEPS = 8;

    class Signal final : public Wakeup {
    public:
        void wake() noexcept override;
        void wait(bool retry_close);

    private:
        std::mutex mutex_;
        std::condition_variable ready_;
        bool pending_ = false;
    };

    struct Session {
        Signal signal;
        Queue queue{&signal};
        bool dark = false;
        bool auto_retry = false;
        int priority = 3;
        unsigned selection = 0;

        view_ferry::Theme theme() const noexcept;
    };

    enum class Screen { MANAGER, COMPACT, QUIT, ERROR };

    // Only the application thread creates or tears down a window. Its buttons
    // post requests and wake that thread, including on a title-bar close.
    class Action final : public view_ferry::Button {
    public:
        explicit Action(Signal& signal) noexcept : signal_(signal) {}
        bool take() noexcept { return pending_.exchange(false); }
        bool closed() const noexcept { return closed_.load(); }
        void request() noexcept;

    private:
        void on_click(const view_ferry::ButtonClickEvent&) noexcept override;
        void on_destroy() noexcept override;
        Signal& signal_;
        std::atomic<bool> pending_{false};
        std::atomic<bool> closed_{false};
    };

    class TaskList final : public view_ferry::ListView {
    public:
        explicit TaskList(Signal& signal) noexcept : signal_(signal) {}
        unsigned selected_id() const noexcept { return selected_.load(); }

    private:
        void on_selection_changed(std::size_t) noexcept override;
        Signal& signal_;
        std::atomic<unsigned> selected_{0};
    };

    class TaskMenu final : public view_ferry::Menu {
    public:
        TaskMenu(Session& session, TaskList& tasks) noexcept
            : session_(session), tasks_(tasks) {}
        bool configure();
        bool display(const Task* task);

    private:
        void on_action(const view_ferry::MenuAction& action) noexcept override;
        Session& session_;
        TaskList& tasks_;
    };

    bool smoke();
    bool smoke_popup_close();
    bool smoke_keyboard();

    class Manager {
    public:
        explicit Manager(Session& session);
        ~Manager() noexcept;
        Screen run();

    private:
        friend bool smoke();
        friend bool smoke_popup_close();
        friend bool smoke_keyboard();
        bool open(bool hidden);
        bool build_queue();
        bool build_settings();
        bool build_log();
        bool apply_settings();
        bool add_examples(unsigned& first_id);
        bool update(bool hidden);
        bool present(Snapshot& snapshot, unsigned select_id);
        bool show_details(const Task* task, const Task* previous);
        Screen after_close();
        Screen next_screen();
        Screen dispatch(bool hidden);

        Session& session_;
        Snapshot shown_;
        view_ferry::MutableItemModel rows_, history_;
        view_ferry::MutableValueModel amount_, summary_;
        TaskList tasks_;
        TaskMenu menu_;
        Action add_, samples_, apply_, compact_, quit_;
        view_ferry::Label title_, subtitle_, list_title_, detail_title_,
            destination_, metadata_, progress_text_, settings_title_,
            limit_text_, limit_help_, priority_text_, retry_text_, theme_text_,
            confirmation_, log_title_, log_help_;
        view_ferry::Image icon_;
        view_ferry::Separator rule_, settings_rule_;
        view_ferry::ComboBox limit_;
        view_ferry::RadioButton light_, dark_;
        view_ferry::ToggleSwitch retry_;
        view_ferry::Slider priority_;
        view_ferry::ListView log_;
        view_ferry::StatusBar status_;
        view_ferry::ProgressBar progress_;
        view_ferry::TextBindingTarget<view_ferry::StatusBar> status_target_{
            status_};
        view_ferry::IntegerBindingTarget<view_ferry::ProgressBar>
            amount_target_{progress_};
        view_ferry::ValueBinding status_binding_, amount_binding_;
        view_ferry::Panel tools_, identity_, titles_;
        view_ferry::Toolbar toolbar_;
        view_ferry::Panel header_, list_, details_, columns_, footer_,
            queue_page_, palette_, fields_, settings_page_, log_page_;
        view_ferry::ScrollView queue_view_, settings_view_, log_view_;
        view_ferry::TabView tabs_;
        // Reverse destruction closes the dialog before the owner. No model
        // publisher retains a control or binding across window lifetimes.
        view_ferry::MainWindows window_;
        std::unique_ptr<AddDialog> dialog_;
    };

    class Compact {
    public:
        explicit Compact(Session& session);
        ~Compact() noexcept;
        Screen run();

    private:
        friend bool smoke();
        bool open(bool hidden);
        bool update();
        Screen next_screen();

        Session& session_;
        Action reopen_, quit_;
        view_ferry::Label title_, status_, note_;
        view_ferry::ProgressBar progress_;
        view_ferry::Panel actions_, page_;
        view_ferry::ScrollView viewport_;
        view_ferry::MainWindows window_;
    };
}  // namespace downloads

#endif  // VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_MANAGER_HPP_

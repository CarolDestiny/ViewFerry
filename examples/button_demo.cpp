// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <view_ferry/button.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>

namespace {
    using namespace view_ferry;

    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr int INSET = 28;
    constexpr unsigned int CLIENT_WIDTH = 448;
    constexpr unsigned int CLIENT_HEIGHT = 236;
    const char WINDOW_TITLE[] = "ViewFerry Task Tally";
    const char BUTTON_TEXT[] = "Mark task complete";
    const char INITIAL_STATUS[] = "0 tasks completed";
    const char FIRST_STATUS[] = "1 task completed";

    bool check(bool passed, const char* message) noexcept {
        if (!passed) {
            std::fprintf(stderr, "Task tally: %s\n", message);
        }
        return passed;
    }

    LayoutConstraints row(int y, int height) noexcept {
        LayoutConstraints result(layout_pixels(INSET), layout_pixels(y),
                                 layout_pixels(INSET), {}, layout_stretch(),
                                 layout_pixels(height));
        result.min_width = 1;
        return result;
    }

    class CompleteButton final : public Button {
    public:
        explicit CompleteButton(Label& status) noexcept : status_(status) {}

    private:
        void on_click(const ButtonClickEvent&) noexcept override {
            if (completed_ == (std::numeric_limits<unsigned int>::max)()) {
                return;
            }
            ++completed_;
            try {
                const auto text =
                    std::to_string(completed_) +
                    (completed_ == 1 ? " task completed" : " tasks completed");
                check(status_.set_text(text) == OK, "could not update status");
            } catch (...) {
                check(false, "could not format status");
            }
        }

        Label& status_;
        unsigned int completed_ = 0;
    };

    class TaskTally {
    public:
        bool start() {
            return check(title_.set_style(LabelStyle::TITLE) == OK &&
                             title_.set_text("Task tally") == OK &&
                             hint_.set_style(LabelStyle::MUTED) == OK &&
                             hint_.set_text(
                                 "Record each task as you finish it.") == OK &&
                             status_.set_style(LabelStyle::HEADING) == OK &&
                             status_.set_text(INITIAL_STATUS) == OK &&
                             complete_.set_text(BUTTON_TEXT) == OK,
                         "could not initialize controls") &&
                   check(
                       window_.construct() == OK &&
                           window_.set_title(WINDOW_TITLE) == OK &&
                           window_.set_size(CLIENT_WIDTH, CLIENT_HEIGHT) == OK,
                       "could not create window") &&
                   check(window_.attach(title_) == OK &&
                             window_.attach(hint_) == OK &&
                             window_.attach(status_) == OK &&
                             window_.attach(complete_) == OK &&
                             window_.set_layout(title_, row(24, 38)) == OK &&
                             window_.set_layout(hint_, row(64, 34)) == OK &&
                             window_.set_layout(status_, row(108, 32)) == OK &&
                             window_.set_layout(complete_, row(154, 44)) == OK,
                         "could not lay out controls");
        }

        bool run() noexcept {
            return check(window_.show() == OK && complete_.focus() == OK,
                         "could not show window and focus the button") &&
                   check(
                       window_.wait_closed() == OK && window_.destruct() == OK,
                       "could not release the window");
        }

        bool smoke() {
            ControlSize size = {};
            constexpr unsigned int EXTRA_WIDTH = 96;
            if (!check(window_.state() == MainWindowsState::READY &&
                           window_.set_size(CLIENT_WIDTH + EXTRA_WIDTH,
                                            CLIENT_HEIGHT) == OK &&
                           window_.relayout() == OK &&
                           complete_.size(size) == OK &&
                           size.width == CLIENT_WIDTH + EXTRA_WIDTH - 2 * INSET,
                       "the button did not follow the client width")) {
                return false;
            }

            InteractionAccess controller;
            controller.client = 1;
            controller.role = InteractionRole::CONTROLLER;
            controller.connection = ObservationSessionConnectionState::OPEN;
            controller.policy.sharing_enabled = true;
            InteractionResult result;
            if (!check(window_.interact(controller, {}, result) == OK &&
                           result.status == InteractionStatus::SNAPSHOT &&
                           result.snapshot.controls.size() == 4,
                       "could not query the controls")) {
                return false;
            }
            const auto button = result.find_unique("button", BUTTON_TEXT);
            const auto status = result.find_unique("label", INITIAL_STATUS);
            if (!check(button != OBSERVATION_ROOT &&
                           status != OBSERVATION_ROOT &&
                           !result.can_click(button),
                       "could not discover the button and status label")) {
                return false;
            }

            controller.click_targets.push_back(button);
            if (!check(window_.interact(controller, {}, result) == OK &&
                           result.status == InteractionStatus::SNAPSHOT &&
                           result.can_click(button),
                       "could not authorize the button")) {
                return false;
            }

            InteractionRequest click;
            click.kind = InteractionKind::INVOKE;
            click.sequence = 1;
            click.window = result.snapshot.window;
            click.expected_revision = result.snapshot.revision;
            click.identity = button;
            click.action = "click";
            if (!check(window_.interact(controller, click, result) == OK &&
                           result.status == InteractionStatus::APPLIED &&
                           result.action_revision > click.expected_revision &&
                           result.result_revision > result.action_revision,
                       "click did not publish the action and updated status")) {
                return false;
            }

            std::string text;
            bool attached = true;
            return check(
                       status_.text(text) == OK && text == FIRST_STATUS &&
                           window_.interact(controller, {}, result) == OK &&
                           result.status == InteractionStatus::SNAPSHOT &&
                           result.find_unique("label", FIRST_STATUS) == status,
                       "the local and observed status did not match") &&
                   check(window_.close() == OK && window_.wait_closed() == OK &&
                             complete_.is_attached(attached) == OK &&
                             !attached && status_.is_attached(attached) == OK &&
                             !attached && window_.destruct() == OK &&
                             window_.state() == MainWindowsState::EMPTY,
                         "closing did not release the controls");
        }

    private:
        Label title_;
        Label hint_;
        Label status_;
        CompleteButton complete_{status_};
        // Release the window before destroying any controls it can call.
        MainWindows window_;
    };
}  // namespace

int main(int argc, char** argv) {
    const bool smoke = argc == 2 && std::strcmp(argv[1], "--smoke") == 0;
    if (argc != 1 && !smoke) {
        std::fprintf(stderr, "Usage: %s [--smoke]\n", argv[0]);
        return 2;
    }
    TaskTally demo;
    return demo.start() && (smoke ? demo.smoke() : demo.run()) ? 0 : 1;
}

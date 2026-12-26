// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_READ_ONLY_HOST_HPP_
#define VIEW_FERRY_EXAMPLES_READ_ONLY_HOST_HPP_

#include <atomic>
#include <chrono>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>

#include "link.hpp"
#include "process.hpp"

namespace demo {
    using Clock = std::chrono::steady_clock;

    class PauseButton final : public Button {
    public:
        std::atomic<bool> paused{false};

    private:
        void on_click(const ButtonClickEvent&) noexcept override {
            paused.store(!paused.load());
        }
    };

    class Rate final : public Label {
        const char* on_observation_type() const noexcept override {
            return "transfer_rate";
        }
    };

    struct Host {
        Label file;
        Label status;
        ProgressBar progress;
        PauseButton pause;
        CheckBox repeat;
        Rate rate;
        Label local;
        MainWindows window;
        ObservationSessionAccessPolicy policy;
        bool construct(bool smoke);
    };

    struct Session {
        Host host;
        ViewerProcess viewer;
        Link link;
        const std::string name =
            "ViewFerry.read-only." + std::to_string(ViewerProcess::host_id());
        std::uint64_t session = 0;
        ObservationSessionHello request;
        Message confirmed;
        ObservationRevision pending_through = 0;
        std::vector<std::string> types;
        Clock::time_point last_update;
        unsigned int width = 0;
        unsigned int height = 0;
        bool open(bool smoke);
        bool reconnect();
        bool publish(bool smoke = false, bool drop_first = false);
        bool finish();

        Kind last_offer = Kind::HELLO;
        std::size_t frame_bytes = 0;
        std::size_t frames = 0;
        double round_trip_us = 0;

    private:
        enum class PublishResult { DONE, RESYNC, FAILED };
        PublishResult publish_page(bool smoke, bool drop_first);
    };

    bool smoke_test(Session& session);
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_READ_ONLY_HOST_HPP_

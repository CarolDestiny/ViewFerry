// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_INTERACTION_HPP_
#define VIEW_FERRY_EXAMPLES_INTERACTION_HPP_

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <view_ferry/control.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/observation_interaction_wire.hpp>
#include <view_ferry/observation_pipe.hpp>

namespace demo {
    struct Link;
}

namespace interaction_demo {
    using namespace view_ferry;
    using Bytes = std::vector<std::uint8_t>;
    using Clock = std::chrono::steady_clock;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr unsigned CONNECT_TIMEOUT = 3000;
    constexpr unsigned IO_TIMEOUT = 1500;
    constexpr unsigned WIDTH = 360;
    constexpr unsigned HEIGHT = 218;
    constexpr char APPROVE[] = "Record approval";
    constexpr char PRIVATE_NOTE[] = "Internal review note: staging only";
    constexpr char PRIVATE_FIELD[] = "enabled";

    inline const char* endpoint(InteractionRole role) noexcept {
        switch (role) {
            case InteractionRole::VIEWER:
                return "viewer";
            case InteractionRole::CONTROLLER:
                return "controller";
            case InteractionRole::AGENT:
                return "agent";
        }
        return "";
    }

    inline std::string pipe_name(std::uint32_t host, InteractionRole role) {
        return "ViewFerry.interaction." + std::to_string(host) + "." +
               endpoint(role);
    }

    inline bool place(MainWindows& window, Control& control, int x, int y,
                      int w, int h) noexcept {
        return control.set_position({x, y}) == OK &&
               control.set_size({w, h}) == OK && window.attach(control) == OK;
    }

    inline std::string approval_text(unsigned count, const char* source) {
        return "Approvals: " + std::to_string(count) +
               (count ? std::string("    Last source: ") + source : "");
    }

    inline const std::string* property(const ObservationControl& control,
                                       const char* name) noexcept {
        for (const auto& field : control.properties) {
            if (field.name == name) {
                return &field.value;
            }
        }
        return nullptr;
    }

    inline const std::string* approval_status(
        const ObservationSnapshot& snapshot) noexcept {
        for (const auto& control : snapshot.controls) {
            const auto* text = property(control, "text");
            if (control.type == "label" && text &&
                text->compare(0, 11, "Approvals: ") == 0) {
                return text;
            }
        }
        return nullptr;
    }

    class Process {
    public:
        Process() noexcept = default;
        ~Process() noexcept;
        Process(const Process&) = delete;
        Process& operator=(const Process&) = delete;

        static std::uint32_t current_id() noexcept;
        bool launch(InteractionRole role, bool smoke);
        bool exited(unsigned timeout_ms = 0) const noexcept;
        bool succeeded() const noexcept;
        std::uint32_t id() const noexcept { return id_; }

    private:
        void* handle_ = nullptr;
        std::uint32_t id_ = 0;
    };

    void publish_read_only(demo::Link& link, MainWindows& window,
                           const ObservationSessionAccessPolicy& policy,
                           const std::atomic<bool>& stopping);
    bool view_read_only(std::uint32_t host);

    int run_client(InteractionRole role, std::uint32_t host, bool smoke);
}  // namespace interaction_demo

#endif  // VIEW_FERRY_EXAMPLES_INTERACTION_HPP_

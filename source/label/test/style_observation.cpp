// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>

#include "control_backend.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using namespace view_ferry::control_detail;
    constexpr auto OK = ErrorCode::SUCCESS;

    class PublicationHost final : public Host {
    public:
        explicit PublicationHost(Label& label) noexcept
            : backend_(*Backend::get(label)) {
            backend_.owner = this;
        }

        ~PublicationHost() noexcept { backend_.owner = nullptr; }

        ErrorCode status = ErrorCode::OUT_OF_MEMORY;
        unsigned style_calls = 0;

    private:
        ErrorCode submit(Backend& backend, Request& request,
                         std::unique_lock<std::mutex>& lock) noexcept override {
            lock.unlock();
            // This test host has no native window. Run only the request path
            // so the publication result can be controlled independently.
            return (backend.*request.handler)(request);
        }

        ErrorCode publish_property(Backend&, const char* property,
                                   const std::string&) noexcept override {
            if (std::strcmp(property, "style") != 0) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            ++style_calls;
            return status;
        }

        ErrorCode publish_action(Backend&, const char*) noexcept override {
            return ErrorCode::INVALID_STATE;
        }
        void on_control_resized(Backend&) noexcept override {}
        ErrorCode attach_child(Backend&, Backend&) noexcept override {
            return ErrorCode::INVALID_STATE;
        }
        ErrorCode detach_child(Backend&, Backend&) noexcept override {
            return ErrorCode::INVALID_STATE;
        }
        ErrorCode child_count(Backend&, std::size_t&) const noexcept override {
            return ErrorCode::INVALID_STATE;
        }
#ifndef _WIN32
        void repaint() noexcept override {}
        std::uint64_t model_refresh_identity(Backend&) noexcept override {
            return 0;
        }
        bool post_control_refresh(std::uint64_t) noexcept override {
            return false;
        }
        ErrorCode focus(Backend*, bool) noexcept override {
            return ErrorCode::INVALID_STATE;
        }
        bool focused(const Backend&) const noexcept override { return false; }
        bool inside_clip(const Backend&,
                         ControlPosition) const noexcept override {
            return false;
        }
        Backend* adjacent_sibling(const Backend&,
                                  bool) const noexcept override {
            return nullptr;
        }
        void cancel_subtree_input(Backend&) noexcept override {}
#endif

        Backend& backend_;
    };

    const std::string* style_property(
        const ObservationControl& control) noexcept {
        for (const auto& property : control.properties) {
            if (property.name == "style") {
                return &property.value;
            }
        }
        return nullptr;
    }

    struct StyleValue {
        LabelStyle style;
        const char* name;
    };

    int check_failed_publication() {
        Label label;
        PublicationHost host(label);
        LabelStyle current = LabelStyle::MUTED;

        VF_CHECK(label.set_style(LabelStyle::TITLE) ==
                 ErrorCode::OUT_OF_MEMORY);
        VF_CHECK(label.style(current) == OK && current == LabelStyle::BODY);
        VF_CHECK(host.style_calls == 1);
        VF_CHECK(label.set_style(LabelStyle::BODY) == OK);
        VF_CHECK(host.style_calls == 1);

        host.status = OK;
        VF_CHECK(label.set_style(LabelStyle::TITLE) == OK);
        VF_CHECK(label.style(current) == OK && current == LabelStyle::TITLE);
        VF_CHECK(label.set_style(LabelStyle::TITLE) == OK);
        VF_CHECK(host.style_calls == 2);

        host.status = ErrorCode::OUT_OF_MEMORY;
        VF_CHECK(label.set_style(LabelStyle::BODY) == ErrorCode::OUT_OF_MEMORY);
        VF_CHECK(label.style(current) == OK && current == LabelStyle::TITLE);
        VF_CHECK(host.style_calls == 3);
        return 0;
    }
}  // namespace

int main() {
    VF_CHECK(check_failed_publication() == 0);
    Label label;
    Label preset;
    MainWindows window;
    VF_CHECK(window.construct() == OK);
    VF_CHECK(window.attach(label) == OK);
    ObservationSnapshot snapshot;
    VF_CHECK(window.observation_snapshot(snapshot) == OK);
    VF_CHECK(snapshot.controls.size() == 1);
    VF_CHECK(!style_property(snapshot.controls.front()));
    const auto label_id = snapshot.controls.front().identity;

    for (const StyleValue& next : {StyleValue{LabelStyle::TITLE, "title"},
                                   StyleValue{LabelStyle::HEADING, "heading"},
                                   StyleValue{LabelStyle::MUTED, "muted"},
                                   StyleValue{LabelStyle::BODY, "body"}}) {
        const auto previous = snapshot.revision;
        VF_CHECK(label.set_style(next.style) == OK);
        VF_CHECK(window.observation_snapshot(snapshot) == OK);
        VF_CHECK(snapshot.revision == previous + 1);
        const auto* style = style_property(snapshot.controls.front());
        VF_CHECK(style && *style == next.name);
        std::vector<ObservationChange> changes;
        VF_CHECK(window.observation_changes(previous, changes) == OK);
        VF_CHECK(changes.size() == 1 && changes.front().identity == label_id &&
                 changes.front().kind == ObservationChangeKind::PROPERTY &&
                 changes.front().property_name == "style" &&
                 changes.front().property_value == next.name);
        VF_CHECK(label.set_style(next.style) == OK);
        VF_CHECK(label.set_style(static_cast<LabelStyle>(99)) ==
                 ErrorCode::INVALID_ARGUMENT);
        VF_CHECK(window.observation_snapshot(snapshot) == OK);
        VF_CHECK(snapshot.revision == previous + 1);
    }

    VF_CHECK(preset.set_style(LabelStyle::HEADING) == OK);
    VF_CHECK(window.attach(preset) == OK);
    VF_CHECK(window.observation_snapshot(snapshot) == OK);
    VF_CHECK(snapshot.controls.size() == 2);
    const auto* style = style_property(snapshot.controls.back());
    VF_CHECK(style && *style == "heading");

    VF_CHECK(window.detach(label) == OK);
    VF_CHECK(window.attach(label) == OK);
    VF_CHECK(window.observation_snapshot(snapshot) == OK);
    VF_CHECK(snapshot.controls.size() == 2);
    VF_CHECK(snapshot.controls.back().identity != label_id);
    VF_CHECK(!style_property(snapshot.controls.back()));
    VF_CHECK(window.destruct() == OK);
    return 0;
}

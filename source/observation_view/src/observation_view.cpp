// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <utility>
#include <view_ferry/button.hpp>
#include <view_ferry/check_box.hpp>
#include <view_ferry/label.hpp>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/observation_view.hpp>
#include <view_ferry/progress_bar.hpp>

#include "painted_replica.hpp"

namespace view_ferry {
    namespace {
        using Painters = std::map<std::string, ObservationPainter*>;
        using observation_view_detail::PaintedReplica;
        enum class Kind {
            LABEL,
            PROGRESS_BAR,
            BUTTON,
            CHECK_BOX,
            CUSTOM,
            PLACEHOLDER
        };

        struct SupportedControl {
            const char* type;
            Kind kind;
        };

        constexpr SupportedControl SUPPORTED_CONTROLS[] = {
            {"label", Kind::LABEL},
            {"progress_bar", Kind::PROGRESS_BAR},
            {"button", Kind::BUTTON},
            {"check_box", Kind::CHECK_BOX},
        };

        // Keep callbacks independent of the viewer owner's mutable tree.
        // Never hold this lock while dispatching to the UI thread or user.
        class Clicks {
        public:
            explicit Clicks(ObservationClickHandler* handler) noexcept
                : handler_(handler) {}

            bool interactive() const noexcept { return handler_ != nullptr; }

            void set_source(ObservationIdentity window = OBSERVATION_ROOT,
                            ObservationRevision revision = 0) noexcept {
                if (handler_) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    window_ = window;
                    revision_ = revision;
                }
            }

            void request(ObservationIdentity identity) noexcept {
                if (!handler_) {
                    return;
                }
                ObservationClick event{};
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (!window_) {
                        return;
                    }
                    event = {window_, revision_, identity};
                }
                handler_->on_click(event);
            }

        private:
            ObservationClickHandler* const handler_;
            std::mutex mutex_;
            ObservationIdentity window_ = OBSERVATION_ROOT;
            ObservationRevision revision_ = 0;
        };

        class ReplicaButton final : public Button {
        public:
            ReplicaButton(Clicks& clicks, ObservationIdentity id) noexcept
                : clicks_(clicks), identity_(id) {}

        private:
            void on_click(const ButtonClickEvent&) noexcept override {
                clicks_.request(identity_);
            }
            Clicks& clicks_;
            ObservationIdentity identity_;
        };

        struct Visual {
            ControlPosition position = {0, 0};
            ControlSize size = {1, 1};
            std::string text;
            const Painters::value_type* painter = nullptr;
            observation_view_detail::Frame frame;
            LabelStyle label_style = LabelStyle::BODY;
            unsigned int minimum = 0;
            unsigned int maximum = 100;
            unsigned int value = 0;
            bool visible = true;
            bool enabled = true;
            bool clickable = false;
            bool checked = false;
            bool has_error = false;
        };

        struct Entry {
            ObservationIdentity parent = OBSERVATION_ROOT;
            std::string type;
            Kind kind = Kind::PLACEHOLDER;
            Visual visual;
            bool applied = false;
            std::unique_ptr<Control> control;
        };

        struct PlannedControl {
            const ObservationControl* source = nullptr;
            std::vector<std::size_t> children;
            Visual visual;
            bool reuse = false;
            bool requested = false;
        };

        using TreeIndex = std::map<ObservationIdentity, std::size_t>;
        using Entries = std::map<ObservationIdentity, Entry>;

        struct ControlTree {
            Painters painters;
            Entries entries;
            std::vector<ObservationIdentity> attached;
        };

        struct UpdatePlan {
            std::vector<PlannedControl> controls;
            TreeIndex lookup;
            std::vector<std::size_t> order;
            Entries replacements;
        };

        Kind control_kind(const std::string& type) noexcept {
            for (const auto& supported : SUPPORTED_CONTROLS) {
                if (type == supported.type) {
                    return supported.kind;
                }
            }
            return Kind::PLACEHOLDER;
        }

        std::unique_ptr<Control> new_control(Kind kind, Clicks& clicks,
                                             ObservationIdentity id,
                                             const Visual& visual) noexcept {
            switch (kind) {
                case Kind::CUSTOM:
                    return std::unique_ptr<Control>(
                        new (std::nothrow) PaintedReplica(
                            visual.painter->first, *visual.painter->second));
                case Kind::LABEL:
                case Kind::PLACEHOLDER:
                    return std::unique_ptr<Control>(new (std::nothrow) Label);
                case Kind::BUTTON:
                    return std::unique_ptr<Control>(
                        new (std::nothrow) ReplicaButton(clicks, id));
                case Kind::CHECK_BOX:
                    return std::unique_ptr<Control>(new (std::nothrow)
                                                        CheckBox);
                case Kind::PROGRESS_BAR:
                    return std::unique_ptr<Control>(new (std::nothrow)
                                                        ProgressBar);
            }
            return nullptr;
        }

        bool read_decimal(const std::string& text, std::size_t offset,
                          unsigned int limit, unsigned int& result) noexcept {
            if (offset == text.size()) {
                return false;
            }
            unsigned int value = 0;
            for (; offset < text.size(); ++offset) {
                const auto ch = text[offset];
                if (ch < '0' || ch > '9') {
                    return false;
                }
                const auto digit = static_cast<unsigned int>(ch - '0');
                if (value > limit / 10u ||
                    (value == limit / 10u && digit > limit % 10u)) {
                    return false;
                }
                value = value * 10u + digit;
            }
            result = value;
            return true;
        }

        int read_coordinate(const std::string& text, int fallback) noexcept {
            const bool negative = !text.empty() && text.front() == '-';
            const auto limit =
                static_cast<unsigned int>((std::numeric_limits<int>::max)()) +
                (negative ? 1u : 0u);
            unsigned int value = 0;
            if (!read_decimal(text, negative ? 1u : 0u, limit, value)) {
                return fallback;
            }
            if (negative && value == limit) {
                return (std::numeric_limits<int>::min)();
            }
            return negative ? -static_cast<int>(value)
                            : static_cast<int>(value);
        }

        unsigned int read_unsigned(const std::string& text,
                                   unsigned int fallback) noexcept {
            unsigned int value = 0;
            return read_decimal(text, 0,
                                (std::numeric_limits<unsigned int>::max)(),
                                value)
                       ? value
                       : fallback;
        }

        LabelStyle read_label_style(const std::string& text) noexcept {
            if (text == "title") {
                return LabelStyle::TITLE;
            }
            if (text == "heading") {
                return LabelStyle::HEADING;
            }
            if (text == "muted") {
                return LabelStyle::MUTED;
            }
            return LabelStyle::BODY;
        }

        ErrorCode parse_visual(const ObservationControl& source, Kind kind,
                               Visual& visual) noexcept {
            const std::string* text = nullptr;
            if (kind == Kind::PLACEHOLDER) {
                visual.size = {220, 24};
            }
            for (const auto& property : source.properties) {
                const auto& name = property.name;
                const auto& value = property.value;
                if (name == "x") {
                    visual.position.x = read_coordinate(value, 0);
                } else if (name == "y") {
                    visual.position.y = read_coordinate(value, 0);
                } else if (name == "width") {
                    visual.size.width =
                        (std::max)(1,
                                   read_coordinate(value, visual.size.width));
                } else if (name == "height") {
                    visual.size.height =
                        (std::max)(1,
                                   read_coordinate(value, visual.size.height));
                } else if (name == "visible") {
                    visual.visible = value != "false";
                } else if (name == "enabled") {
                    visual.enabled = value == "true";
                } else if (name == "error") {
                    visual.has_error = value == "true";
                } else if (name == "text" && kind != Kind::PLACEHOLDER) {
                    text = &value;
                } else if (name == "style" && kind == Kind::LABEL) {
                    visual.label_style = read_label_style(value);
                } else if (name == "checked" && kind == Kind::CHECK_BOX) {
                    visual.checked = value == "true";
                } else if (kind == Kind::PROGRESS_BAR) {
                    if (name == "minimum") {
                        visual.minimum = read_unsigned(value, 0);
                    } else if (name == "maximum") {
                        visual.maximum = read_unsigned(value, 100);
                    } else if (name == "value") {
                        visual.value = read_unsigned(value, 0);
                    }
                }
            }
            // The range endpoints can arrive in different revisions.
            if (visual.minimum >= visual.maximum) {
                visual.minimum = 0;
                visual.maximum = 100;
            }
            visual.value = (std::min)(visual.maximum,
                                      (std::max)(visual.minimum, visual.value));
            try {
                if (kind == Kind::PLACEHOLDER) {
                    visual.text = "Unsupported control (" + source.type + ")";
                } else if (text) {
                    visual.text = *text;
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return ErrorCode::SUCCESS;
        }

        ErrorCode apply_specialized(Entry& entry, const Visual& next,
                                    const Visual* previous) noexcept {
            if (entry.kind == Kind::CUSTOM) {
                if (previous && *previous->frame == *next.frame) {
                    return ErrorCode::SUCCESS;
                }
                return static_cast<PaintedReplica&>(*entry.control)
                    .update(next.frame);
            }
            if (entry.kind == Kind::PROGRESS_BAR) {
                auto& progress = static_cast<ProgressBar&>(*entry.control);
                const bool range_changed = !previous ||
                                           previous->minimum != next.minimum ||
                                           previous->maximum != next.maximum;
                if (range_changed) {
                    const auto result =
                        progress.set_range(next.minimum, next.maximum);
                    if (result != ErrorCode::SUCCESS) {
                        return result;
                    }
                }
                return range_changed || previous->value != next.value
                           ? progress.set_value(next.value)
                           : ErrorCode::SUCCESS;
            }
            const bool text_changed = !previous || previous->text != next.text;
            if (entry.kind == Kind::BUTTON) {
                return text_changed ? static_cast<Button&>(*entry.control)
                                          .set_text(next.text)
                                    : ErrorCode::SUCCESS;
            }
            if (entry.kind == Kind::CHECK_BOX) {
                auto& box = static_cast<CheckBox&>(*entry.control);
                if (text_changed) {
                    const auto result = box.set_text(next.text);
                    if (result != ErrorCode::SUCCESS) {
                        return result;
                    }
                }
                return !previous || previous->checked != next.checked
                           ? box.set_checked(next.checked)
                           : ErrorCode::SUCCESS;
            }
            auto& label = static_cast<Label&>(*entry.control);
            if (text_changed) {
                const auto result = label.set_text(next.text);
                if (result != ErrorCode::SUCCESS) {
                    return result;
                }
            }
            return !previous || previous->label_style != next.label_style
                       ? label.set_style(next.label_style)
                       : ErrorCode::SUCCESS;
        }

        ErrorCode apply_visual(Entry& entry, Visual&& next) noexcept {
            auto& control = *entry.control;
            const auto* previous = entry.applied ? &entry.visual : nullptr;
            entry.applied = false;
            auto result = ErrorCode::SUCCESS;
            const bool visibility_changed =
                !previous || previous->visible != next.visible;
            if (visibility_changed && !next.visible) {
                result = control.hide();
            }
            if (result == ErrorCode::SUCCESS &&
                (!previous || previous->position.x != next.position.x ||
                 previous->position.y != next.position.y)) {
                result = control.set_position(next.position);
            }
            if (result == ErrorCode::SUCCESS &&
                (!previous || previous->size.width != next.size.width ||
                 previous->size.height != next.size.height)) {
                result = control.set_size(next.size);
            }
            if (result == ErrorCode::SUCCESS &&
                (!previous || previous->has_error != next.has_error)) {
                result = control.set_error(next.has_error);
            }
            if (result == ErrorCode::SUCCESS) {
                result = apply_specialized(entry, next, previous);
            }
            if (result == ErrorCode::SUCCESS && entry.kind == Kind::BUTTON &&
                (!previous || previous->clickable != next.clickable)) {
                result = next.clickable ? control.enable() : control.disable();
            }
            if (result == ErrorCode::SUCCESS && visibility_changed &&
                next.visible) {
                result = control.show();
            }
            if (result == ErrorCode::SUCCESS) {
                try {
                    entry.visual = std::move(next);
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                entry.applied = true;
            }
            return result;
        }

        ErrorCode prepare_tree(const ObservationSnapshot& snapshot,
                               UpdatePlan& update) noexcept {
            auto& plan = update.controls;
            auto& lookup = update.lookup;
            auto& order = update.order;
            try {
                plan.resize(snapshot.controls.size());
                order.reserve(plan.size());
                for (std::size_t i = 0; i < plan.size(); ++i) {
                    const auto& node = snapshot.controls[i];
                    if (node.identity == OBSERVATION_ROOT ||
                        node.type.empty() ||
                        !lookup.emplace(node.identity, i).second) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                    plan[i].source = &node;
                }
                for (std::size_t i = 0; i < plan.size(); ++i) {
                    const auto parent = plan[i].source->parent;
                    if (parent == OBSERVATION_ROOT) {
                        order.push_back(i);
                    } else {
                        const auto it = lookup.find(parent);
                        if (it == lookup.end()) {
                            return ErrorCode::INVALID_ARGUMENT;
                        }
                        plan[it->second].children.push_back(i);
                    }
                }
                for (std::size_t i = 0; i < order.size(); ++i) {
                    const auto& children = plan[order[i]].children;
                    order.insert(order.end(), children.begin(), children.end());
                }
                return order.size() == plan.size()
                           ? ErrorCode::SUCCESS
                           : ErrorCode::INVALID_ARGUMENT;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        ErrorCode prepare_replacement(const ObservationControl& source,
                                      Kind kind, Clicks& clicks,
                                      Visual&& visual,
                                      Entries& replacements) noexcept {
            try {
                Entry replacement;
                replacement.parent = source.parent;
                replacement.type = source.type;
                replacement.kind = kind;
                replacement.control =
                    new_control(kind, clicks, source.identity, visual);
                if (!replacement.control) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                if (kind == Kind::CHECK_BOX) {
                    const auto result = replacement.control->disable();
                    if (result != ErrorCode::SUCCESS) {
                        return result;
                    }
                }
                const auto result =
                    apply_visual(replacement, std::move(visual));
                if (result != ErrorCode::SUCCESS) {
                    return result;
                }
                replacements.emplace(source.identity, std::move(replacement));
                return ErrorCode::SUCCESS;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
    }  // namespace

    struct ObservationView::Impl {
        Impl(ObservationClickHandler* handler,
             std::unique_ptr<ControlTree> control_tree) noexcept
            : clicks(handler), tree(std::move(control_tree)) {}
        ErrorCode apply(
            const ObservationSnapshot& snapshot,
            const std::vector<ObservationIdentity>* targets) noexcept;
        ErrorCode apply_plan(const ObservationSnapshot& snapshot,
                             const std::vector<ObservationIdentity>* targets,
                             UpdatePlan& update) noexcept;
        ErrorCode remove_replaced(const std::vector<PlannedControl>& plan,
                                  const TreeIndex& lookup) noexcept;

        ObservationIdentity source_window = OBSERVATION_ROOT;
        Clicks clicks;
        std::unique_ptr<ControlTree> tree;
        // Destroy the HWND tree before releasing its C++ controls.
        MainWindows window;
    };

    ErrorCode ObservationView::Impl::remove_replaced(
        const std::vector<PlannedControl>& plan,
        const TreeIndex& lookup) noexcept {
        auto& entries = tree->entries;
        auto& attached = tree->attached;
        auto result = ErrorCode::SUCCESS;
        for (auto it = attached.rbegin(); it != attached.rend(); ++it) {
            const auto wanted = lookup.find(*it);
            if (wanted != lookup.end() && plan[wanted->second].reuse) {
                continue;
            }
            const auto entry = entries.find(*it);
            result = window.detach(*entry->second.control);
            if (result != ErrorCode::SUCCESS) {
                break;
            }
            entries.erase(entry);
            *it = OBSERVATION_ROOT;
        }
        attached.erase(
            std::remove(attached.begin(), attached.end(), OBSERVATION_ROOT),
            attached.end());
        return result;
    }

    ErrorCode ObservationView::Impl::apply(
        const ObservationSnapshot& snapshot,
        const std::vector<ObservationIdentity>* targets) noexcept {
        try {
            UpdatePlan update;
            return apply_plan(snapshot, targets, update);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode ObservationView::Impl::apply_plan(
        const ObservationSnapshot& snapshot,
        const std::vector<ObservationIdentity>* targets,
        UpdatePlan& update) noexcept {
        auto& plan = update.controls;
        const auto& lookup = update.lookup;
        const auto& order = update.order;
        auto& entries = tree->entries;
        auto& attached = tree->attached;
        auto result = prepare_tree(snapshot, update);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }

        if (targets) {
            for (const auto id : *targets) {
                const auto found = lookup.find(id);
                if (found == lookup.end()) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                auto& node = plan[found->second];
                if (node.requested || node.source->type != "button") {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                node.requested = true;
            }
        }

        for (const auto index : order) {
            auto& node = plan[index];
            const auto& source = *node.source;
            auto kind = control_kind(source.type);
            if (kind == Kind::PLACEHOLDER) {
                const auto found = tree->painters.find(source.type);
                if (found != tree->painters.end()) {
                    kind = Kind::CUSTOM;
                    node.visual.painter = &*found;
                    result = observation_view_detail::read_fields(
                        source, node.visual.frame);
                    if (result != ErrorCode::SUCCESS) {
                        return result;
                    }
                }
            }
            result = parse_visual(source, kind, node.visual);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            if (source.parent != OBSERVATION_ROOT) {
                const auto& parent = plan[lookup.find(source.parent)->second];
                node.visual.enabled = node.visual.enabled &&
                                      parent.visual.enabled &&
                                      parent.visual.visible;
            }
            node.visual.clickable =
                node.requested && node.visual.enabled && node.visual.visible;
            const auto old = entries.find(source.identity);
            const bool reuse_parent =
                source.parent == OBSERVATION_ROOT ||
                plan[lookup.find(source.parent)->second].reuse;
            if (snapshot.window == source_window && old != entries.end() &&
                old->second.parent == source.parent &&
                old->second.type == source.type && reuse_parent) {
                node.reuse = true;
                continue;
            }

            result = prepare_replacement(source, kind, clicks,
                                         std::move(node.visual),
                                         update.replacements);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }

        try {
            attached.reserve(plan.size());
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        // While native updates are in flight, a click must never mix the
        // previous revision with a partially applied replacement.
        clicks.set_source();
        result = remove_replaced(plan, lookup);
        if (result != ErrorCode::SUCCESS) {
            return result;
        }
        source_window = snapshot.window;

        for (const auto index : order) {
            auto& node = plan[index];
            const auto id = node.source->identity;
            if (node.reuse) {
                result = apply_visual(entries.find(id)->second,
                                      std::move(node.visual));
            } else {
                auto& replacement = update.replacements.find(id)->second;
                Entry* inserted = nullptr;
                try {
                    inserted = &entries.emplace(id, std::move(replacement))
                                    .first->second;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                auto& entry = *inserted;
                attached.push_back(id);
                result = entry.parent == OBSERVATION_ROOT
                             ? window.attach(*entry.control)
                             : window.attach(
                                   *entry.control,
                                   *entries.find(entry.parent)->second.control);
                if (result != ErrorCode::SUCCESS) {
                    bool bound = true;
                    if (entry.control->is_attached(bound) ==
                            ErrorCode::SUCCESS &&
                        !bound) {
                        entries.erase(id);
                        attached.pop_back();
                    }
                }
            }
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }
        if (targets && !targets->empty()) {
            clicks.set_source(snapshot.window, snapshot.revision);
        }
        return ErrorCode::SUCCESS;
    }

    ObservationView::ObservationView() noexcept : impl_(nullptr) {}

    ObservationView::~ObservationView() noexcept { delete impl_; }

    ErrorCode ObservationView::construct() noexcept { return create(nullptr); }

    ErrorCode ObservationView::construct_interactive(
        ObservationClickHandler& handler) noexcept {
        return create(&handler);
    }

    ErrorCode ObservationView::create(
        ObservationClickHandler* handler) noexcept {
        if (impl_) {
            return ErrorCode::ALREADY_CONSTRUCTED;
        }
        std::unique_ptr<ControlTree> tree;
        try {
            tree.reset(new ControlTree);
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::unique_ptr<Impl> candidate(new (std::nothrow)
                                            Impl(handler, std::move(tree)));
        if (!candidate) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        auto result = candidate->window.construct();
        if (result == ErrorCode::SUCCESS) {
            try {
                result = candidate->window.set_title(
                    handler ? "ViewFerry | Remote control"
                            : "ViewFerry | Read-only viewer");
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        if (result == ErrorCode::SUCCESS) {
            impl_ = candidate.release();
        }
        return result;
    }

    ErrorCode ObservationView::register_painter(
        const std::string& type, ObservationPainter& painter) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (!is_open()) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (!impl_->tree->entries.empty()) {
            return ErrorCode::INVALID_STATE;
        }
        if (type.empty() || type.size() > 63 ||
            control_kind(type) != Kind::PLACEHOLDER) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        for (const unsigned char byte : type) {
            if (byte < 33 || byte > 126) {
                return ErrorCode::INVALID_ARGUMENT;
            }
        }
        // VFRO v1 advertises at most 64 types in a single HELLO.
        auto& painters = impl_->tree->painters;
        const auto builtins =
            sizeof(SUPPORTED_CONTROLS) / sizeof(SupportedControl);
        if (painters.size() + builtins >= 64) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        try {
            return painters.emplace(type, &painter).second
                       ? ErrorCode::SUCCESS
                       : ErrorCode::INVALID_ARGUMENT;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode ObservationView::available_types(
        std::vector<std::string>& types) const noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        try {
            std::vector<std::string> next;
            const auto result = capabilities(next);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
            for (const auto& entry : impl_->tree->painters) {
                next.push_back(entry.first);
            }
            types.swap(next);
            return ErrorCode::SUCCESS;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    ErrorCode ObservationView::show() noexcept {
        return impl_ ? impl_->window.show() : ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode ObservationView::set_position(int x, int y) noexcept {
        return impl_ ? impl_->window.set_position(x, y)
                     : ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode ObservationView::set_size(unsigned int width,
                                        unsigned int height) noexcept {
        return impl_ ? impl_->window.set_size(width, height)
                     : ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode ObservationView::size(unsigned int& width,
                                    unsigned int& height) const noexcept {
        return impl_ ? impl_->window.size(width, height)
                     : ErrorCode::NOT_CONSTRUCTED;
    }

    bool ObservationView::is_open() const noexcept {
        return impl_ && impl_->window.state() == MainWindowsState::READY;
    }

    ErrorCode ObservationView::apply(
        const ObservationSnapshot& snapshot) noexcept {
        return update(snapshot, nullptr);
    }

    ErrorCode ObservationView::apply_interactive(
        const ObservationSnapshot& snapshot,
        const std::vector<ObservationIdentity>& click_targets) noexcept {
        return update(snapshot, &click_targets);
    }

    ErrorCode ObservationView::update(
        const ObservationSnapshot& snapshot,
        const std::vector<ObservationIdentity>* targets) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        if (snapshot.window == OBSERVATION_ROOT) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (!is_open()) {
            return ErrorCode::WINDOW_CLOSING;
        }
        if (targets && !impl_->clicks.interactive()) {
            return ErrorCode::INVALID_STATE;
        }
        return impl_->apply(snapshot, targets);
    }

    ErrorCode ObservationView::capabilities(
        std::vector<std::string>& types) noexcept {
        try {
            std::vector<std::string> result;
            for (const auto& supported : SUPPORTED_CONTROLS) {
                result.emplace_back(supported.type);
            }
            types.swap(result);
            return ErrorCode::SUCCESS;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
    }

    std::size_t ObservationView::placeholder_count() const noexcept {
        if (!impl_) {
            return 0;
        }
        const auto& entries = impl_->tree->entries;
        return static_cast<std::size_t>(
            std::count_if(entries.begin(), entries.end(),
                          [](const Entries::value_type& entry) {
                              return entry.second.kind == Kind::PLACEHOLDER;
                          }));
    }

    ErrorCode ObservationView::rendered_snapshot(
        ObservationSnapshot& result) const noexcept {
        return impl_ ? impl_->window.observation_snapshot(result)
                     : ErrorCode::NOT_CONSTRUCTED;
    }
}  // namespace view_ferry

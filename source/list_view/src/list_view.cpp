// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>
#include <string>
#include <utility>

#include "list_view_impl.hpp"

namespace view_ferry {
    constexpr std::size_t ListView::NO_SELECTION;

    namespace {
        template <class Integer>
        ErrorCode publish_number(control_detail::Backend& host,
                                 const char* name, Integer value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        std::size_t retained_selection(const std::vector<ModelItem>& items,
                                       const ModelItem& selected,
                                       std::size_t previous_index) noexcept {
            if (selected.key.empty()) {
                return previous_index < items.size() &&
                               items[previous_index].key.empty() &&
                               items[previous_index].enabled
                           ? previous_index
                           : ListView::NO_SELECTION;
            }
            if (previous_index < items.size() &&
                items[previous_index].key == selected.key) {
                return items[previous_index].enabled ? previous_index
                                                     : ListView::NO_SELECTION;
            }
            const auto match = std::find_if(items.begin(), items.end(),
                                            [&](const ModelItem& item) {
                                                return item.key == selected.key;
                                            });
            if (match == items.end() || !match->enabled) {
                return ListView::NO_SELECTION;
            }
            return static_cast<std::size_t>(match - items.begin());
        }
    }  // namespace

    ErrorCode ListView::Impl::reload(bool force, bool publish) noexcept {
        bool dirty = false;
        {
            std::lock_guard<std::mutex> lock(notification_mutex_);
            dirty = needs_reload_;
            // Notifications received during the read can request another pass.
            needs_reload_ = false;
        }
        if (model && (force || dirty || revision != model->revision())) {
            std::vector<ModelItem> next;
            ModelRevision next_revision = 0;
            const auto status = model->snapshot(next, next_revision);
            if (status != ErrorCode::SUCCESS) {
                std::lock_guard<std::mutex> lock(notification_mutex_);
                needs_reload_ = true;
                return status;
            }
            const auto previous = current;
            const bool selection_was_visible =
                current != ListView::NO_SELECTION && current >= first_visible &&
                current - first_visible < page_rows(host.size.height);
            if (current != ListView::NO_SELECTION) {
                set_selection(
                    retained_selection(next, items[current], current));
            }
            items.swap(next);
            revision = next_revision;
            clamp_first_row(host.size.height);
            if (selection_was_visible && previous != current) {
                keep_selection_visible(host.size.height);
            }
            refresh_native();
            publish = true;
        }
        return publish ? publish_state() : ErrorCode::SUCCESS;
    }

#if !defined(_WIN32) && !defined(VIEW_FERRY_X11)
    void ListView::Impl::on_model_change(const ModelChange&) noexcept {
        std::lock_guard<std::mutex> lock(notification_mutex_);
        needs_reload_ = true;
    }
#endif

    ErrorCode ListView::Impl::set_model(ItemModel* value) noexcept {
        if (value == model) {
            return reload(true);
        }
        (void)subscription.reset();
        model = nullptr;
        items.clear();
        set_selection(ListView::NO_SELECTION);
        first_visible = 0;
        revision = 0;
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        wheel_remainder = 0;
#endif
        if (value) {
            auto status = value->subscribe(*this, subscription);
            if (status == ErrorCode::SUCCESS) {
                model = value;
                status = reload(true);
            }
            if (status != ErrorCode::SUCCESS) {
                (void)subscription.reset();
                model = nullptr;
                items.clear();
                revision = 0;
                refresh_native();
                (void)publish_state();
                return status;
            }
            return ErrorCode::SUCCESS;
        }
        refresh_native();
        return publish_state();
    }

    ErrorCode ListView::Impl::set_index(std::size_t index) noexcept {
        if (index != ListView::NO_SELECTION &&
            (index >= items.size() || !items[index].enabled)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (current == index) {
            const auto previous = first_visible;
            keep_selection_visible(host.size.height);
            if (first_visible != previous) {
                refresh_native();
            }
            return ErrorCode::SUCCESS;
        }
        set_selection(index);
        keep_selection_visible(host.size.height);
        refresh_native();
        return publish_state();
    }

    ErrorCode ListView::Impl::set_key(const std::string& key) noexcept {
        if (key.empty()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        auto match = ListView::NO_SELECTION;
        for (std::size_t index = 0; index < items.size(); ++index) {
            if (items[index].key != key) {
                continue;
            }
            if (match != ListView::NO_SELECTION || !items[index].enabled) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            match = index;
        }
        return match == ListView::NO_SELECTION ? ErrorCode::INVALID_ARGUMENT
                                               : set_index(match);
    }

    void ListView::Impl::set_selection(std::size_t index) noexcept {
        if (current != index) {
            current = index;
            ++selection_generation;
        }
    }

    ErrorCode ListView::Impl::selected(ModelItem& result) const noexcept {
        if (current == ListView::NO_SELECTION) {
            return ErrorCode::INVALID_STATE;
        }
        try {
            result = items[current];
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        return ErrorCode::SUCCESS;
    }

    ErrorCode ListView::Impl::publish_state() noexcept {
        auto status = publish_number(host, "item_count", items.size());
        if (status == ErrorCode::SUCCESS) {
            status = publish_number(host, "current_index", current);
        }
        if (status == ErrorCode::SUCCESS) {
            status = publish_number(host, "model_revision", revision);
        }
        return status;
    }

    void ListView::Impl::refresh_native() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) {
            InvalidateRect(host.window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }

    std::size_t ListView::Impl::page_rows(int height) const noexcept {
        return static_cast<std::size_t>(std::max(1, height / row_height()));
    }

    std::size_t ListView::Impl::last_first_row(int height) const noexcept {
        const auto visible = page_rows(height);
        return items.size() > visible ? items.size() - visible : 0;
    }

    void ListView::Impl::clamp_first_row(int height) noexcept {
        first_visible = std::min(first_visible, last_first_row(height));
    }

    void ListView::Impl::keep_selection_visible(int height) noexcept {
        clamp_first_row(height);
        if (current == ListView::NO_SELECTION) {
            return;
        }
        const auto visible = page_rows(height);
        if (current < first_visible) {
            first_visible = current;
        } else if (current - first_visible >= visible) {
            first_visible = current - visible + 1;
        }
    }

    struct ListView::Impl::ModelRequest final
        : control_detail::ExtensionRequest {
        enum class Kind {
            SET_MODEL,
            REFRESH,
            HAS_MODEL,
            COUNT,
            INDEX,
            SELECT,
            SELECT_KEY,
            ITEM,
            SELECTION,
            REVISION
        };
        ModelRequest(Impl& state, Kind kind) noexcept
            : state(state), kind(kind) {}
        Impl& state;
        Kind kind;
        ItemModel* model = nullptr;
        ModelItem* item = nullptr;
        const std::string* key = nullptr;
        ListSelection* selection = nullptr;
        bool flag = false;
        std::size_t index = 0;
        ModelRevision revision = 0;
        bool notify_after_dispatch = false;
        std::size_t changed_index = 0;

        ErrorCode run() noexcept {
            const auto status =
                control_detail::Backend::run(&state.host, *this);
            if (notify_after_dispatch) {
                state.list().on_selection_changed(changed_index);
            }
            return status;
        }

        ErrorCode apply() noexcept override {
            const auto previous = state.selection_generation;
            const auto status = perform();
            if (previous != state.selection_generation) {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
                if (state.host.owner) {
                    state.list().on_selection_changed(state.current);
                    return status;
                }
#endif
                // Detached requests hold the backend mutex during apply().
                notify_after_dispatch = true;
                changed_index = state.current;
            }
            return status;
        }

        ErrorCode perform() noexcept {
            switch (kind) {
                case Kind::SET_MODEL:
                    return state.set_model(model);
                case Kind::REFRESH:
                    return state.reload(true);
                case Kind::HAS_MODEL:
                    flag = state.model != nullptr;
                    return ErrorCode::SUCCESS;
                default:
                    break;
            }
            const auto status = state.reload(false);
            if (status != ErrorCode::SUCCESS) {
                return status;
            }
            switch (kind) {
                case Kind::COUNT:
                    index = state.items.size();
                    break;
                case Kind::INDEX:
                    index = state.current;
                    break;
                case Kind::SELECT:
                    return state.set_index(index);
                case Kind::SELECT_KEY:
                    return state.set_key(*key);
                case Kind::ITEM:
                    return state.selected(*item);
                case Kind::SELECTION: {
                    const auto copied = state.selected(selection->item);
                    if (copied == ErrorCode::SUCCESS) {
                        selection->index = state.current;
                        selection->revision = state.revision;
                    }
                    return copied;
                }
                case Kind::REVISION:
                    revision = state.revision;
                    break;
                default:
                    return ErrorCode::INVALID_STATE;
            }
            return ErrorCode::SUCCESS;
        }
    };

    ListView::ListView() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*host);
#ifdef _WIN32
            if (impl_) {
                host->native_paint = &Impl::paint;
            }
#elif defined(VIEW_FERRY_X11)
            if (impl_) {
                host->native_paint = &Impl::paint;
                host->refresh_from_model = &Impl::refresh_from_model;
            }
#endif
        }
    }

    ListView::~ListView() noexcept {
        if (impl_) {
            // Close the observer before its virtual destructor starts.
            (void)impl_->subscription.reset();
            delete impl_;
        }
    }

    ErrorCode ListView::on_measure(int width,
                                   ControlSize& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        // A previous stretch allocation must not become the minimum height
        // when a wide task list is stacked into a narrow scrolling column.
        result = {std::min(width, 240), 4 * impl_->row_height()};
        return ErrorCode::SUCCESS;
    }

    ErrorCode ListView::on_create() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#ifdef _WIN32
        return impl_->attach_notifications();
#else
        return ErrorCode::SUCCESS;
#endif
    }
    ErrorCode ListView::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
#ifdef VIEW_FERRY_X11
        impl_->attach_notifications();
#endif
        Impl::SelectionChange change(*impl_);
        return impl_->reload(false, true);
    }
    void ListView::on_destroy() noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (impl_) {
            impl_->detach_notifications();
            impl_->wheel_remainder = 0;
        }
#endif
    }

    void ListView::on_selection_changed(std::size_t) noexcept {}

    ErrorCode ListView::set_model(ItemModel* model) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::SET_MODEL);
        request.model = model;
        return request.run();
    }
    ErrorCode ListView::has_model(bool& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::HAS_MODEL);
        const auto status = request.run();
        if (status == ErrorCode::SUCCESS) {
            result = request.flag;
        }
        return status;
    }
    ErrorCode ListView::refresh() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::REFRESH);
        return request.run();
    }
    ErrorCode ListView::item_count(std::size_t& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::COUNT);
        const auto status = request.run();
        if (status == ErrorCode::SUCCESS) {
            result = request.index;
        }
        return status;
    }
    ErrorCode ListView::model_revision(ModelRevision& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::REVISION);
        const auto status = request.run();
        if (status == ErrorCode::SUCCESS) {
            result = request.revision;
        }
        return status;
    }
    ErrorCode ListView::set_current_index(std::size_t index) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::SELECT);
        request.index = index;
        return request.run();
    }
    ErrorCode ListView::set_current_key(const std::string& key) noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        std::string key_copy;
        try {
            key_copy = key;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_,
                                   Impl::ModelRequest::Kind::SELECT_KEY);
        request.key = &key_copy;
        return request.run();
    }
    ErrorCode ListView::current_index(std::size_t& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::INDEX);
        const auto status = request.run();
        if (status == ErrorCode::SUCCESS) {
            result = request.index;
        }
        return status;
    }
    ErrorCode ListView::selected_item(ModelItem& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::ITEM);
        request.item = &result;
        return request.run();
    }

    ErrorCode ListView::selection(ListSelection& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        ListSelection snapshot = {};
        Impl::ModelRequest request(*impl_, Impl::ModelRequest::Kind::SELECTION);
        request.selection = &snapshot;
        const auto status = request.run();
        if (status == ErrorCode::SUCCESS) {
            result.index = snapshot.index;
            result.item.key.swap(snapshot.item.key);
            result.item.text.swap(snapshot.item.text);
            result.item.enabled = snapshot.item.enabled;
            result.revision = snapshot.revision;
        }
        return status;
    }

#ifndef VIEW_FERRY_X11
    void ListView::on_key_down(const KeyEvent& event) noexcept {
#ifdef _WIN32
        if (!impl_ || !impl_->host.accepts_input()) {
            return;
        }
        if (event.key == VK_F2) {
            if (event.repeat || event.shift || event.control ||
                GetFocus() != impl_->host.window ||
                (GetKeyState(VK_MENU) & 0x8000) != 0 ||
                (GetKeyState(VK_LWIN) & 0x8000) != 0 ||
                (GetKeyState(VK_RWIN) & 0x8000) != 0) {
                return;
            }
            {
                // Dispatch any selection change before starting an editor.
                Impl::SelectionChange change(*impl_);
                if (impl_->reload(false) != ErrorCode::SUCCESS) return;
            }
            if (impl_->current != NO_SELECTION && impl_->host.accepts_input() &&
                GetFocus() == impl_->host.window) {
                on_edit_requested();
            }
            return;
        }
        Impl::SelectionChange change(*impl_);
        if (impl_->reload(false) != ErrorCode::SUCCESS) {
            return;
        }
        const auto count = impl_->items.size();
        const auto current = impl_->current;
        if (event.key == VK_DOWN || event.key == VK_HOME) {
            const auto start = event.key == VK_HOME || current == NO_SELECTION
                                   ? 0
                                   : current + 1;
            for (auto index = start; index < count; ++index) {
                if (impl_->items[index].enabled) {
                    (void)impl_->set_index(index);
                    break;
                }
            }
        } else if (event.key == VK_UP || event.key == VK_END) {
            auto index = event.key == VK_END || current == NO_SELECTION
                             ? count
                             : current;
            while (index != 0) {
                if (impl_->items[--index].enabled) {
                    (void)impl_->set_index(index);
                    break;
                }
            }
        }
#else
        (void)event;
#endif
    }

    void ListView::on_mouse_down(const MouseEvent& event) noexcept {
#ifdef _WIN32
        if (!impl_ || event.button != MouseButton::LEFT ||
            !impl_->host.accepts_input() ||
            !impl_->host.contains(event.position)) {
            return;
        }
        SetFocus(impl_->host.window);
        Impl::SelectionChange change(*impl_);
        if (!impl_->host.accepts_input() ||
            !impl_->host.contains(event.position) ||
            impl_->reload(false) != ErrorCode::SUCCESS) {
            return;
        }
        impl_->clamp_first_row(impl_->host.size.height);
        const auto row =
            static_cast<std::size_t>(event.position.y / impl_->row_height());
        if (row < impl_->items.size() - impl_->first_visible) {
            (void)impl_->set_index(impl_->first_visible + row);
        }
#else
        (void)event;
#endif
    }

    bool ListView::on_mouse_wheel(int delta) noexcept {
#ifdef _WIN32
        if (!impl_ || delta == 0) {
            return false;
        }
        auto& state = *impl_;
        const auto height = state.host.size.height;
        state.clamp_first_row(height);
        const auto last = state.last_first_row(height);
        if ((delta > 0 && state.first_visible == 0) ||
            (delta < 0 && state.first_visible == last)) {
            state.wheel_remainder = 0;
            return false;
        }

        UINT lines = 3;
        (void)SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        if (lines == 0) {
            state.wheel_remainder = 0;
            return false;
        }
        const auto accumulated =
            static_cast<std::int64_t>(state.wheel_remainder) + delta;
        const auto notches = accumulated / WHEEL_DELTA;
        state.wheel_remainder = static_cast<int>(accumulated % WHEEL_DELTA);
        if (notches == 0) {
            return true;
        }
        const auto step = lines == WHEEL_PAGESCROLL
                              ? state.page_rows(height)
                              : static_cast<std::size_t>(lines);
        const auto amount =
            step * static_cast<std::uint64_t>(notches > 0 ? notches : -notches);
        if (notches > 0) {
            const auto moved =
                std::min<std::uint64_t>(amount, state.first_visible);
            state.first_visible -= static_cast<std::size_t>(moved);
        } else {
            const auto moved =
                std::min<std::uint64_t>(amount, last - state.first_visible);
            state.first_visible += static_cast<std::size_t>(moved);
        }
        if (state.first_visible == 0 || state.first_visible == last) {
            state.wheel_remainder = 0;
        }
        state.refresh_native();
        return true;
#else
        (void)delta;
        return false;
#endif
    }
#endif
}  // namespace view_ferry

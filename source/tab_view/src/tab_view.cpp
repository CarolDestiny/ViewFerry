// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <climits>
#include <cmath>
#include <new>
#include <utility>

#include "tab_view_impl.hpp"

#ifdef VIEW_FERRY_X11
#include <glib.h>
#endif

namespace view_ferry {
    constexpr std::size_t TabView::NO_SELECTION;

    namespace {
        ErrorCode publish_number(control_detail::Backend& host,
                                 const char* name, std::size_t value) noexcept {
            try {
                return host.publish_property(name, std::to_string(value));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

#ifdef _WIN32
        ErrorCode native_title(const std::string& text,
                               std::wstring& result) noexcept {
            if (text.empty()) {
                result.clear();
                return ErrorCode::SUCCESS;
            }
            if (text.size() > INT_MAX) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto length = static_cast<int>(text.size());
            const int required = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, nullptr, 0);
            if (required == 0) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            try {
                result.resize(static_cast<std::size_t>(required));
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                       text.data(), length, &result[0],
                                       required) == required
                       ? ErrorCode::SUCCESS
                       : ErrorCode::INVALID_ARGUMENT;
        }
#endif
    }  // namespace

    struct TabView::Impl::PageRequest final
        : control_detail::ExtensionRequest {
        enum class Kind { ADD, REMOVE, SET_TITLE, GET_TITLE, COUNT, SET_INDEX,
                          GET_INDEX };

        PageRequest(Impl& state, Kind kind) noexcept : state(state), kind(kind) {}

        Impl& state;
        Kind kind;
        Control* page = nullptr;
        std::string title;
        std::size_t index = TabView::NO_SELECTION;

        ErrorCode apply() noexcept override {
            auto* item = page ? state.find(*page) : nullptr;
            switch (kind) {
                case Kind::GET_TITLE:
                    if (!item) return ErrorCode::INVALID_STATE;
                    try {
                        title = item->title;
                    } catch (...) {
                        return ErrorCode::OUT_OF_MEMORY;
                    }
                    return ErrorCode::SUCCESS;
                case Kind::COUNT:
                    index = state.pages.size();
                    return ErrorCode::SUCCESS;
                case Kind::GET_INDEX:
                    index = state.current;
                    return ErrorCode::SUCCESS;
                case Kind::SET_INDEX:
                    return state.select_page(index);
                default:
                    break;
            }
            if (state.updating) {
                return ErrorCode::INVALID_STATE;
            }
            Update guard(state);
            ErrorCode result = ErrorCode::SUCCESS;
            switch (kind) {
                case Kind::ADD:
                {
                    if (!page || item) return ErrorCode::INVALID_STATE;
                    Page record;
                    record.control = page;
                    record.title.swap(title);
#ifdef _WIN32
                    result = native_title(record.title, record.native_title);
                    if (result != ErrorCode::SUCCESS) return result;
#elif defined(VIEW_FERRY_X11)
                    if (record.title.size() > INT_MAX ||
                        !g_utf8_validate(record.title.data(),
                                         record.title.size(), nullptr)) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
#endif
                    bool page_attached = false;
                    result = page->is_attached(page_attached);
                    if (result != ErrorCode::SUCCESS) return result;
                    if (page_attached) return ErrorCode::INVALID_STATE;
                    state.owner.TabView::on_cancel_interaction();
                    if (state.attached()) {
                        result = state.owner.attach_child(*page);
                        if (result != ErrorCode::SUCCESS) return result;
                    }
                    try {
                        state.pages.push_back(std::move(record));
                    } catch (...) {
                        if (state.attached()) (void)state.owner.detach_child(*page);
                        return ErrorCode::OUT_OF_MEMORY;
                    }
                    if (state.current == TabView::NO_SELECTION) state.current = 0;
                    result = state.apply_page_geometry(state.pages.back());
                    if (result == ErrorCode::SUCCESS) result = state.apply_visibility();
                    if (result != ErrorCode::SUCCESS) {
                        if (state.attached()) (void)state.owner.detach_child(*page);
                        state.pages.pop_back();
                        if (state.pages.empty()) state.current = TabView::NO_SELECTION;
                        return result;
                    }
                    state.refresh();
                    return state.publish_state();
                }
                case Kind::REMOVE:
                    if (!item) return ErrorCode::INVALID_STATE;
                    state.owner.TabView::on_cancel_interaction();
                    if (state.attached()) {
                        const auto result = state.owner.detach_child(*page);
                        if (result != ErrorCode::SUCCESS) return result;
                    }
                    for (auto it = state.pages.begin(); it != state.pages.end(); ++it) {
                        if (it->control == page) {
                            const auto removed = static_cast<std::size_t>(it - state.pages.begin());
                            state.pages.erase(it);
                            if (state.pages.empty()) state.current = TabView::NO_SELECTION;
                            else if (state.current == removed) state.current = 0;
                            else if (state.current > removed) --state.current;
                            break;
                        }
                    }
                    result = state.apply_visibility();
                    state.refresh();
                    if (result != ErrorCode::SUCCESS) return result;
                    return state.publish_state();
                case Kind::SET_TITLE:
                    if (!item) return ErrorCode::INVALID_STATE;
#ifdef _WIN32
                    {
                        std::wstring converted;
                        result = native_title(title, converted);
                        if (result != ErrorCode::SUCCESS) return result;
                        item->native_title.swap(converted);
                        item->title_layout.Reset();
                    }
#elif defined(VIEW_FERRY_X11)
                    if (title.size() > INT_MAX ||
                        !g_utf8_validate(title.data(), title.size(), nullptr)) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
#endif
                    item->title.swap(title);
                    state.refresh();
                    return state.publish_state();
                default:
                    return ErrorCode::INVALID_STATE;
            }
        }
    };

    TabView::TabView() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::for_builtin(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            if (impl_) host->native_paint = &Impl::paint;
#endif
        }
    }

    TabView::~TabView() noexcept { delete impl_; }

    ErrorCode TabView::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode TabView::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Impl::Update guard(*impl_);
        const auto attached = impl_->attach_pending();
        return attached == ErrorCode::SUCCESS ? impl_->publish_state()
                                              : attached;
    }

    ErrorCode TabView::on_layout() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        if (!impl_->attached()) {
            return ErrorCode::SUCCESS;
        }
        if (impl_->updating) {
            impl_->layout_pending = true;
            return ErrorCode::SUCCESS;
        }
        Impl::Update guard(*impl_);
        ErrorCode first_error = ErrorCode::SUCCESS;
        for (auto& page : impl_->pages) {
            const auto status = impl_->apply_page_geometry(page);
            if (first_error == ErrorCode::SUCCESS) {
                first_error = status;
            }
        }
        return first_error;
    }

    void TabView::on_destroy() noexcept {
        if (impl_) {
            impl_->pages.clear();
            impl_->current = NO_SELECTION;
            impl_->layout_pending = false;
        }
    }

    ErrorCode TabView::add_page(Control& page, const std::string& title) noexcept {
        if (!impl_ || &page == this) return ErrorCode::INVALID_ARGUMENT;
        Impl::PageRequest request(*impl_, Impl::PageRequest::Kind::ADD);
        request.page = &page;
        try { request.title = title; } catch (...) { return ErrorCode::OUT_OF_MEMORY; }
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode TabView::remove_page(Control& page) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::PageRequest request(*impl_, Impl::PageRequest::Kind::REMOVE);
        request.page = &page;
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode TabView::set_title(Control& page, const std::string& title) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::PageRequest request(*impl_, Impl::PageRequest::Kind::SET_TITLE);
        request.page = &page;
        try { request.title = title; } catch (...) { return ErrorCode::OUT_OF_MEMORY; }
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode TabView::title(Control& page, std::string& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::PageRequest request(*impl_, Impl::PageRequest::Kind::GET_TITLE);
        request.page = &page;
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result.swap(request.title);
        return status;
    }
    ErrorCode TabView::page_count(std::size_t& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::PageRequest request(*impl_, Impl::PageRequest::Kind::COUNT);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.index;
        return status;
    }
    ErrorCode TabView::set_current_index(std::size_t index) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::PageRequest request(*impl_, Impl::PageRequest::Kind::SET_INDEX);
        request.index = index;
        return control_detail::Backend::run(&impl_->host, request);
    }
    ErrorCode TabView::current_index(std::size_t& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        Impl::PageRequest request(*impl_, Impl::PageRequest::Kind::GET_INDEX);
        const auto status = control_detail::Backend::run(&impl_->host, request);
        if (status == ErrorCode::SUCCESS) result = request.index;
        return status;
    }

    TabView::Impl::Page* TabView::Impl::find(Control& page) noexcept {
        for (auto& item : pages) if (item.control == &page) return &item;
        return nullptr;
    }
    const TabView::Impl::Page* TabView::Impl::find(Control& page) const noexcept {
        for (const auto& item : pages) if (item.control == &page) return &item;
        return nullptr;
    }
    int TabView::Impl::header_height() const noexcept {
        const auto text_height =
            static_cast<int>(std::ceil(host.theme.font_size * 1.5f));
        return (std::max)(30, text_height + host.theme.spacing);
    }

    ErrorCode TabView::Impl::apply_page_geometry(Page& page) noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!attached()) {
            return ErrorCode::SUCCESS;
        }
        const auto* child = control_detail::Backend::get(*page.control);
        if (!child || child->parent != &host) {
            return ErrorCode::INVALID_STATE;
        }
        const int top = std::min(host.size.height, header_height());
        const int width = host.size.width;
        const int height = std::max(1, host.size.height - top);
        if (child->position.x != 0 || child->position.y != top) {
            const auto moved = page.control->set_position({0, top});
            if (moved != ErrorCode::SUCCESS) {
                return moved;
            }
        }
        if (child->size.width != width || child->size.height != height) {
            return page.control->set_size({width, height});
        }
#else
        (void)page;
#endif
        return ErrorCode::SUCCESS;
    }
    ErrorCode TabView::Impl::apply_visibility() noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!attached()) return ErrorCode::SUCCESS;
        control_detail::Request request(
            &control_detail::Backend::set_visibility);
        for (std::size_t i = 0; i < pages.size(); ++i) {
            auto* page = control_detail::Backend::get(*pages[i].control);
            if (!page || page->parent != &host) {
                return ErrorCode::INVALID_STATE;
            }
            request.flag = i == current;
            if (page->visible == request.flag) {
                continue;
            }
            const auto result = page->set_visibility(request);
            if (result != ErrorCode::SUCCESS) return result;
        }
#endif
        return ErrorCode::SUCCESS;
    }

    ErrorCode TabView::Impl::select_page(std::size_t index) noexcept {
        if (index != NO_SELECTION && index >= pages.size()) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (updating) {
            return ErrorCode::INVALID_STATE;
        }
        Update guard(*this);
        owner.TabView::on_cancel_interaction();
#ifdef _WIN32
        bool restore_focus = false;
        if (attached() && current != NO_SELECTION && current != index) {
            const auto* old =
                control_detail::Backend::get(*pages[current].control);
            const auto focused = GetFocus();
            restore_focus = old->window && (focused == old->window ||
                                            IsChild(old->window, focused));
        }
#elif defined(VIEW_FERRY_X11)
        bool restore_focus = false;
        if (attached() && current != NO_SELECTION && current != index) {
            const auto* old =
                control_detail::Backend::get(*pages[current].control);
            restore_focus = old && host.owner->focused_subtree(*old);
        }
#endif
        const auto previous = current;
        current = index;
        const auto changed = apply_visibility();
        if (changed != ErrorCode::SUCCESS) {
            current = previous;
            (void)apply_visibility();
            return changed;
        }
#ifdef _WIN32
        if (restore_focus && host.accepts_input()) {
            SetFocus(host.window);
        }
#elif defined(VIEW_FERRY_X11)
        if (restore_focus && host.accepts_input()) {
            (void)host.owner->focus(&host, true);
        }
#endif
        refresh();
        return publish_state();
    }
    ErrorCode TabView::Impl::attach_pending() noexcept {
        for (auto& page : pages) {
            const auto result = owner.attach_child(*page.control);
            if (result != ErrorCode::SUCCESS) return result;
            const auto geometry = apply_page_geometry(page);
            if (geometry != ErrorCode::SUCCESS) return geometry;
        }
        return apply_visibility();
    }
    ErrorCode TabView::Impl::publish_state() noexcept {
        const auto count = publish_number(host, "page_count", pages.size());
        if (count != ErrorCode::SUCCESS) return count;
        return publish_number(host, "current_index", current);
    }
    void TabView::Impl::refresh() noexcept {
#ifdef _WIN32
        if (host.ready && !host.destroying) InvalidateRect(host.window, nullptr, FALSE);
#elif defined(VIEW_FERRY_X11)
        host.repaint();
#endif
    }
#if !defined(_WIN32) && !defined(VIEW_FERRY_X11)
    void TabView::on_mouse_down(const MouseEvent&) noexcept {}
    void TabView::on_mouse_up(const MouseEvent&) noexcept {}
    void TabView::on_mouse_capture_lost() noexcept {}
    void TabView::on_cancel_interaction() noexcept {}
    void TabView::on_key_down(const KeyEvent&) noexcept {}
#endif
}  // namespace view_ferry

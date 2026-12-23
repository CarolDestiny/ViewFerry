// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <new>

#include "tab_view_impl.hpp"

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
            ErrorCode result = ErrorCode::SUCCESS;
            switch (kind) {
                case Kind::ADD:
                {
                    if (!page || item) return ErrorCode::INVALID_STATE;
                    bool page_attached = false;
                    result = page->is_attached(page_attached);
                    if (result != ErrorCode::SUCCESS) return result;
                    if (page_attached) return ErrorCode::INVALID_STATE;
                    if (state.attached()) {
                        result = state.owner.attach_child(*page);
                        if (result != ErrorCode::SUCCESS) return result;
                    }
                    try {
                        Page record;
                        record.control = page;
                        record.title = title;
                        state.pages.push_back(record);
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
                    return state.publish_state();
                }
                case Kind::REMOVE:
                    if (!item) return ErrorCode::INVALID_STATE;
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
                    (void)state.apply_visibility();
                    return state.publish_state();
                case Kind::SET_TITLE:
                    if (!item) return ErrorCode::INVALID_STATE;
                    item->title.swap(title);
                    state.refresh();
                    return state.publish_state();
                case Kind::GET_TITLE:
                    if (!item) return ErrorCode::INVALID_STATE;
                    try { title = item->title; } catch (...) { return ErrorCode::OUT_OF_MEMORY; }
                    return ErrorCode::SUCCESS;
                case Kind::COUNT:
                    index = state.pages.size();
                    return ErrorCode::SUCCESS;
                case Kind::SET_INDEX:
                    if (index != TabView::NO_SELECTION && index >= state.pages.size()) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                    state.current = index;
                    result = state.apply_visibility();
                    if (result != ErrorCode::SUCCESS) return result;
                    state.refresh();
                    return state.publish_state();
                case Kind::GET_INDEX:
                    index = state.current;
                    return ErrorCode::SUCCESS;
            }
            return ErrorCode::INVALID_STATE;
        }
    };

    TabView::TabView() noexcept : impl_(nullptr) {
        auto* host = control_detail::Backend::get(*this);
        if (host) {
            impl_ = new (std::nothrow) Impl(*this, *host);
#ifdef _WIN32
            if (impl_) host->native_paint = &Impl::paint;
#endif
        }
    }

    TabView::~TabView() noexcept { delete impl_; }

    ErrorCode TabView::on_create() noexcept {
        return impl_ ? ErrorCode::SUCCESS : ErrorCode::OUT_OF_MEMORY;
    }

    ErrorCode TabView::on_observation_attached() noexcept {
        return impl_ ? impl_->attach_pending() : ErrorCode::OUT_OF_MEMORY;
    }

    void TabView::on_destroy() noexcept {
        if (impl_) {
            impl_->pages.clear();
            impl_->current = NO_SELECTION;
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
    ErrorCode TabView::Impl::apply_page_geometry(Page& page) noexcept {
        if (!attached()) return ErrorCode::SUCCESS;
        const int header = 30;
        const int width = std::max(1, host.size.width);
        const int height = std::max(1, host.size.height - header);
        auto result = page.control->set_position({0, header});
        if (result != ErrorCode::SUCCESS) return result;
        return page.control->set_size({width, height});
    }
    ErrorCode TabView::Impl::apply_visibility() noexcept {
        if (!attached()) return ErrorCode::SUCCESS;
        for (std::size_t i = 0; i < pages.size(); ++i) {
            const auto result = i == current ? pages[i].control->show()
                                             : pages[i].control->hide();
            if (result != ErrorCode::SUCCESS) return result;
        }
        return ErrorCode::SUCCESS;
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
#endif
    }
}  // namespace view_ferry

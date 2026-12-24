// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <climits>
#include <cmath>
#include <cwchar>

#include "control_backend.hpp"
#ifdef VIEW_FERRY_X11
#include "x11_cairo/control_paint.hpp"
#endif

namespace view_ferry {
    using namespace control_detail;

    Theme light_theme() noexcept { return Theme(); }

    Theme dark_theme() noexcept {
        Theme t;
        t.background = 0x171B24;
        t.surface = 0x262D39;
        t.text = 0xEEF2FA;
        t.muted = 0xB5C2D5;
        t.border = 0x566279;
        t.accent = 0x80B0FF;
        t.on_accent = 0x102342;
        t.hover = 0x314462;
        t.pressed = 0x243859;
        t.focus = 0xA6CBFF;
        t.disabled = 0x282F3A;
        t.disabled_text = 0x8995A8;
        t.error = 0xFF8993;
        t.track = 0x374459;
        t.selection = 0x2B4771;
        return t;
    }

    bool valid_theme(const Theme& t) noexcept {
        const auto colors = t.background | t.surface | t.text | t.muted |
                            t.border | t.accent | t.on_accent | t.hover |
                            t.pressed | t.focus | t.disabled | t.disabled_text |
                            t.error | t.track | t.selection;
        return colors <= 0xFFFFFF && t.font_family[0] &&
               std::wmemchr(t.font_family, L'\0', 64) && t.font_size >= 6 &&
               t.font_size <= 96 && t.radius >= 0 && t.radius <= 128 &&
               t.spacing >= 0 && t.spacing <= 256 && t.transition_ms <= 2000;
    }

    namespace {
        struct ThemeRequest : Request {
            explicit ThemeRequest(Theme& result) noexcept
                : Request(&Backend::query_theme), output(result) {}
            Theme& output;
        };

        struct MeasureFrame {
            const Control* control;
            MeasureFrame* parent;
        };
        thread_local MeasureFrame* measuring = nullptr;
    }  // namespace

    ErrorCode Control::measure(int width, ControlSize& result) const noexcept {
        if (width <= 0) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        // Reject circular composition before taking a detached lock twice.
        for (auto* frame = measuring; frame; frame = frame->parent) {
            if (frame->control == this) {
                return ErrorCode::INVALID_STATE;
            }
        }
        Request request(&Backend::measure);
        request.size.width = width;
        const auto status = Backend::run(backend_, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.size;
        }
        return status;
    }

    ErrorCode Backend::measure(Request& request) noexcept {
        MeasureFrame frame{&control, measuring};
        measuring = &frame;
        ControlSize desired = {};
        ErrorCode status;
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (owner) {
            Host::LayoutScope scope(*owner);
            status = control.on_measure(request.size.width, desired);
        } else
#endif
        {
            status = control.on_measure(request.size.width, desired);
        }
        measuring = frame.parent;
        if (status != ErrorCode::SUCCESS) {
            return status;
        }
        if (desired.width <= 0 || desired.height <= 0) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        request.size = desired;
        return ErrorCode::SUCCESS;
    }

    ErrorCode Control::on_measure(int width,
                                  ControlSize& result) const noexcept {
        result = {(std::min)(width, backend_->size.width),
                  backend_->size.height};
        return ErrorCode::SUCCESS;
    }

    ErrorCode Backend::measure_text(const std::string& text, int width, int dx,
                                    int dy, ControlSize& result,
                                    float font_size) const noexcept {
        if (font_size == 0) {
            font_size = theme.font_size;
        }
        if (width <= 0 || dx < 0 || dy < 0 || dx > MAX_DRAWING_EXTENT ||
            dy > MAX_DRAWING_EXTENT || text.size() > INT_MAX) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        const int inner = (std::max)(1, width - dx);
#ifdef _WIN32
        if (measured_font != font_size) {
            measure_format.Reset();
            measured_width = 0;
            measured_font = font_size;
        }
        if (measured_width != inner || measured_text != text) {
            if (!measure_factory &&
                FAILED(DWriteCreateFactory(
                    DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                    reinterpret_cast<IUnknown**>(
                        measure_factory.GetAddressOf())))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            if (!measure_format &&
                FAILED(measure_factory->CreateTextFormat(
                    theme.font_family, nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    font_size, L"", measure_format.GetAddressOf()))) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            try {
                std::wstring wide(text.empty() ? 1 : text.size(), L' ');
                const int count =
                    text.empty()
                        ? 1
                        : MultiByteToWideChar(
                              CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                              static_cast<int>(text.size()), &wide[0],
                              static_cast<int>(wide.size()));
                if (!count) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
                DWRITE_TEXT_METRICS metrics = {};
                if (FAILED(measure_factory->CreateTextLayout(
                        wide.c_str(), count, measure_format.Get(),
                        static_cast<float>(inner), 1.0e7f,
                        layout.GetAddressOf())) ||
                    FAILED(layout->GetMetrics(&metrics)) ||
                    !(metrics.height < 1.0e7f) ||
                    !(metrics.widthIncludingTrailingWhitespace < 1.0e9f)) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                measured_text = text;
                measured_width = inner;
                measured_size = {
                    (std::max)(1,
                               static_cast<int>(std::ceil(
                                   metrics.widthIncludingTrailingWhitespace))),
                    (std::max)(1, static_cast<int>(std::ceil(metrics.height)))};
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }
        result = {(std::min)(width, measured_size.width + dx),
                  measured_size.height + dy};
        return ErrorCode::SUCCESS;
#elif defined(VIEW_FERRY_X11)
        return x11_detail::measure_text(text, theme, font_size, inner, dx, dy,
                                        width, result);
#else
        // Approximate metrics for non-native property tests.
        const int line = static_cast<int>(std::ceil(font_size * 1.4f));
        const long long extent =
            (std::max)(1LL, static_cast<long long>(text.size()) * line / 2);
        const auto height = (extent + inner - 1) / inner * line + dy;
        if (height > INT_MAX) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        result = {static_cast<int>((std::min<long long>)(width, extent + dx)),
                  static_cast<int>(height)};
        return ErrorCode::SUCCESS;
#endif
    }

    ErrorCode Control::theme(Theme& result) const noexcept {
        // A custom measurement can query inherited metrics before attach.
        if (measuring && measuring->control == this) {
            result = backend_->theme;
            return ErrorCode::SUCCESS;
        }
        ThemeRequest request(result);
        return Backend::run(backend_, request);
    }

    ErrorCode Backend::query_theme(Request& request) noexcept {
        static_cast<ThemeRequest&>(request).output = theme;
        return ErrorCode::SUCCESS;
    }

    ErrorCode Control::set_error(bool value) noexcept {
        Request request(&Backend::set_error);
        request.flag = value;
        return Backend::run(backend_, request);
    }

    ErrorCode Control::has_error(bool& result) const noexcept {
        Request request(&Backend::query_error);
        const auto status = Backend::run(backend_, request);
        if (status == ErrorCode::SUCCESS) {
            result = request.flag;
        }
        return status;
    }

    ErrorCode Backend::query_error(Request& request) noexcept {
        request.flag = has_error;
        return ErrorCode::SUCCESS;
    }

    ErrorCode Backend::set_error(Request& request) noexcept {
        has_error = request.flag;
#ifdef _WIN32
        if (window) {
            InvalidateRect(window, nullptr, FALSE);
        }
#elif defined(VIEW_FERRY_X11)
        repaint();
#endif
        return publish_property("error", has_error ? "true" : "false");
    }

    void Backend::request_layout() noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (owner && ready && !destroying) {
            owner->request_layout();
        }
#endif
    }

    ErrorCode Backend::layout() noexcept {
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        if (!ready || destroying || laying_out) {
            return ErrorCode::SUCCESS;
        }
        laying_out = true;
        Host::LayoutScope scope(*owner);
        const auto result = control.on_layout();
        laying_out = false;
        return result;
#else
        return ErrorCode::SUCCESS;
#endif
    }

    std::uint32_t Backend::hover_color(std::uint32_t from,
                                       std::uint32_t to) const noexcept {
        // Bound brush cache growth to 17 shades per transition.
        const auto step = static_cast<unsigned>(hover_progress * 16 + 0.5f);
        std::uint32_t rgb = 0;
        for (unsigned shift = 0; shift < 24; shift += 8) {
            const auto a = (from >> shift) & 255;
            const auto b = (to >> shift) & 255;
            rgb |= ((a * (16 - step) + b * step + 8) / 16) << shift;
        }
        return rgb;
    }

#ifdef _WIN32
    void Backend::apply_theme(const Theme& value) noexcept {
        theme = value;
        ++theme_revision;
        d2d_brushes.clear();
        measure_format.Reset();
        measured_width = 0;
        if (window) {
            if (animating) {
                KillTimer(window, HOVER_TIMER);
            }
            animating = false;
            hover_progress = tracking_mouse ? 1.0f : 0.0f;
            InvalidateRect(window, nullptr, FALSE);
        }
    }

    void Backend::animate_hover() noexcept {
        if (!animate_on_hover || !native_paint || destroying) {
            return;
        }
        hover_tick = GetTickCount();
        if (theme.transition_ms && accepts_input() &&
            SetTimer(window, HOVER_TIMER, 16, nullptr)) {
            animating = true;
            return;
        }
        hover_progress = tracking_mouse ? 1.0f : 0.0f;
        if (animating) {
            KillTimer(window, HOVER_TIMER);
            animating = false;
        }
        InvalidateRect(window, nullptr, FALSE);
    }

    void Backend::advance_hover() noexcept {
        if (!animating) {
            return;
        }
        const DWORD now = GetTickCount();
        const float delta = static_cast<float>(now - hover_tick) /
                            (std::max)(1u, theme.transition_ms);
        hover_tick = now;
        hover_progress = tracking_mouse
                             ? (std::min)(1.0f, hover_progress + delta)
                             : (std::max)(0.0f, hover_progress - delta);
        if (hover_progress == (tracking_mouse ? 1.0f : 0.0f)) {
            KillTimer(window, HOVER_TIMER);
            animating = false;
        }
        InvalidateRect(window, nullptr, FALSE);
    }
#endif
}  // namespace view_ferry

// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <view_ferry/d2d1_control.hpp>
#include <view_ferry/main_windows.hpp>

#include "../src/control_backend.hpp"

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Canvas final : D2D1Control {
        ErrorCode on_create() noexcept override {
            ui_thread = GetCurrentThreadId();
            return OK;
        }

        ErrorCode on_draw_d2d1(const D2D1DrawEvent& event) noexcept override {
            ++draws;
            if (ui_thread != GetCurrentThreadId()) {
                return ErrorCode::INVALID_STATE;
            }
            last_size = event.size;
            last_background = event.theme.background;
            if (change_theme) {
                auto* window = change_theme;
                change_theme = nullptr;
                if (window->set_theme(dark_theme()) != OK ||
                    event.theme.background != light_theme().background) {
                    return ErrorCode::INVALID_STATE;
                }
            }
            auto& target = event.target;
            D2D1_MATRIX_3X2_F transform = {};
            D2D1_TAG tag1 = 0;
            D2D1_TAG tag2 = 0;
            float dpi_x = 0;
            float dpi_y = 0;
            target.GetTransform(&transform);
            target.GetTags(&tag1, &tag2);
            target.GetDpi(&dpi_x, &dpi_y);
            const auto pixels = target.GetPixelSize();
            if (transform._11 != 1 || transform._22 != 1 ||
                transform._12 != 0 || transform._21 != 0 ||
                transform._31 != 0 || transform._32 != 0 || tag1 != 0 ||
                tag2 != 0 || dpi_x != 96 || dpi_y != 96 ||
                target.GetAntialiasMode() !=
                    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE ||
                target.GetTextAntialiasMode() !=
                    D2D1_TEXT_ANTIALIAS_MODE_DEFAULT ||
                pixels.width != static_cast<UINT32>(event.size.width) ||
                pixels.height != static_cast<UINT32>(event.size.height)) {
                return ErrorCode::INVALID_STATE;
            }

            if (generation != event.target_generation) {
                brush.Reset();
                generation = event.target_generation;
                if (FAILED(target.CreateSolidColorBrush(
                        D2D1::ColorF(0x2060e0), brush.GetAddressOf()))) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                ++brush_creations;
            }
            target.FillRectangle(
                D2D1::RectF(0, 0, static_cast<float>(event.size.width),
                            static_cast<float>(event.size.height)),
                brush.Get());

            if (reset_in_draw) {
                reset_in_draw = false;
                const auto& backend = *Backend::get(*this);
                RECT proposed = {};
                GetWindowRect(backend.window, &proposed);
                SendMessageW(backend.window, WM_DPICHANGED,
                             MAKELPARAM(144, 144),
                             reinterpret_cast<LPARAM>(&proposed));
                const auto current = target.GetPixelSize();
                reset_deferred = backend.d2d_reset_pending &&
                                 backend.d2d_generation == generation &&
                                 current.width == pixels.width &&
                                 current.height == pixels.height;
            }

            // Leave state changes behind to exercise framework restoration,
            // including when an application callback reports failure.
            target.SetTransform(D2D1::Matrix3x2F::Translation(20, 5));
            target.SetTags(5, 6);
            target.SetDpi(144, 144);
            target.SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
            target.SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            if (fail_next) {
                fail_next = false;
                return ErrorCode::INVALID_ARGUMENT;
            }
            return OK;
        }

        void on_draw(const ControlDrawEvent&) noexcept override {
            ++portable_draws;
        }

        void on_draw_error(ErrorCode code) noexcept override {
            error = code;
            ++errors;
        }

        void on_destroy() noexcept override {
            brush.Reset();
            destroyed = true;
        }

        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        std::uint64_t generation = 0;
        ControlSize last_size = {};
        std::uint32_t last_background = 0;
        MainWindows* change_theme = nullptr;
        DWORD ui_thread = 0;
        int draws = 0;
        int portable_draws = 0;
        int brush_creations = 0;
        bool fail_next = false;
        bool reset_in_draw = false;
        bool reset_deferred = false;
        bool destroyed = false;
        int errors = 0;
        ErrorCode error = OK;
    };

    struct Exercise final : control_detail::ExtensionRequest {
        Exercise(Canvas& canvas, MainWindows& window) noexcept
            : canvas(canvas), window(window), backend(*Backend::get(canvas)) {}

        ErrorCode apply() noexcept override {
            redraw();
            if (!backend.d2d_initialized || canvas.draws == 0 ||
                canvas.portable_draws || canvas.errors ||
                canvas.last_size.width != 80 || canvas.last_size.height != 40) {
                return failure(__LINE__);
            }
            auto draws = canvas.draws;
            auto brushes = canvas.brush_creations;
            const auto generation = canvas.generation;
            const RECT patch = {1, 1, 8, 8};
            redraw(&patch);
            if (!backend.d2d_initialized || canvas.draws <= draws ||
                canvas.errors || canvas.brush_creations != brushes ||
                canvas.generation != generation) {
                return failure(__LINE__);
            }

            canvas.fail_next = true;
            redraw();
            if (backend.d2d_initialized || canvas.errors != 1 ||
                canvas.error != ErrorCode::INVALID_ARGUMENT) {
                return failure(__LINE__);
            }
            redraw();
            if (!backend.d2d_initialized || canvas.errors != 1 ||
                canvas.generation != generation) {
                return failure(__LINE__);
            }

            canvas.reset_in_draw = true;
            draws = canvas.draws;
            redraw();
            UpdateWindow(backend.window);
            if (!canvas.reset_deferred || !backend.d2d_initialized ||
                backend.d2d_reset_pending || canvas.generation == generation ||
                canvas.draws < draws + 2 || canvas.brush_creations <= brushes ||
                canvas.errors != 1 || canvas.portable_draws) {
                return failure(__LINE__);
            }
            canvas.change_theme = &window;
            redraw();
            UpdateWindow(backend.window);
            if (!backend.d2d_initialized || canvas.change_theme ||
                canvas.last_background != dark_theme().background ||
                canvas.errors != 1 || canvas.portable_draws) {
                return failure(__LINE__);
            }
            return OK;
        }

        void redraw(const RECT* region = nullptr) noexcept {
            InvalidateRect(backend.window, region, FALSE);
            UpdateWindow(backend.window);
        }

        ErrorCode failure(int line) const noexcept {
            std::fprintf(stderr,
                         "D2D1 canvas check failed at line %d. Draws %d, "
                         "errors %d, last error %u\n",
                         line, canvas.draws, canvas.errors,
                         static_cast<unsigned>(canvas.error));
            return ErrorCode::INVALID_STATE;
        }

        Canvas& canvas;
        MainWindows& window;
        Backend& backend;
    };
}  // namespace

int main() {
    Canvas canvas;
    MainWindows window;
    if (canvas.set_size({80, 40}) != OK || window.construct() != OK ||
        window.set_size(240, 120) != OK || window.attach(canvas) != OK ||
        window.show() != OK) {
        return 1;
    }
    Exercise exercise(canvas, window);
    const auto result = Backend::run(Backend::get(canvas), exercise);
    return result == OK && window.detach(canvas) == OK && canvas.destroyed &&
                   !canvas.brush && window.close() == OK &&
                   window.destruct() == OK
               ? 0
               : 1;
}

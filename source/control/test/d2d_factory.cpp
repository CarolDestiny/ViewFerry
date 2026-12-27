// SPDX-License-Identifier: Apache-2.0

#include <cstdint>
#include <cstdio>
#include <view_ferry/d2d1_control.hpp>
#include <view_ferry/main_windows.hpp>

#include "../src/control_backend.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using control_detail::Backend;
    constexpr auto OK = ErrorCode::SUCCESS;

    struct Canvas final : D2D1Control {
        unsigned draws = 0;
        unsigned errors = 0;

        ErrorCode on_draw_d2d1(const D2D1DrawEvent&) noexcept override {
            ++draws;
            return OK;
        }

        void on_draw_error(ErrorCode) noexcept override { ++errors; }
    };

    enum class Action { INSPECT, DPI_RESET, RECREATE_TARGET };

    struct PaintSample {
        std::uintptr_t factory = 0;
        std::uintptr_t target = 0;
        std::uint64_t generation = 0;
        DWORD thread = 0;
    };

    using FactoryPtr = Microsoft::WRL::ComPtr<ID2D1Factory>;

    struct Request final : control_detail::ExtensionRequest {
        Request(Canvas& canvas, Action action, PaintSample& sample) noexcept
            : canvas(canvas), action(action), sample(sample) {}

        ErrorCode apply() noexcept override {
            auto& backend = *Backend::get(canvas);
            if (action == Action::DPI_RESET) {
                RECT proposed{};
                if (!GetWindowRect(backend.window, &proposed)) {
                    return ErrorCode::WINDOW_OPERATION_FAILED;
                }
                SendMessageW(backend.window, WM_DPICHANGED,
                             MAKELPARAM(144, 144),
                             reinterpret_cast<LPARAM>(&proposed));
            } else if (action == Action::RECREATE_TARGET) {
                // Exercise the framework's recovery without an adapter reset.
                if (backend.finish_draw(D2DERR_RECREATE_TARGET, OK) !=
                        ErrorCode::WINDOW_OPERATION_FAILED ||
                    backend.d2d_target) {
                    return ErrorCode::INVALID_STATE;
                }
            }
            const auto draws = canvas.draws;
            if (!RedrawWindow(backend.window, nullptr, nullptr,
                              RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE) ||
                canvas.draws <= draws || canvas.errors || !backend.d2d_target ||
                !backend.d2d_custom_state || !backend.d2d_initialized ||
                !backend.owner->d2d_factory) {
                return ErrorCode::WINDOW_OPERATION_FAILED;
            }
            FactoryPtr from_target, from_state;
            backend.d2d_target->GetFactory(from_target.GetAddressOf());
            backend.d2d_custom_state->GetFactory(from_state.GetAddressOf());
            if (from_target.Get() != backend.owner->d2d_factory.Get() ||
                from_state.Get() != from_target.Get()) {
                return ErrorCode::INVALID_STATE;
            }
            sample.factory =
                reinterpret_cast<std::uintptr_t>(from_target.Get());
            sample.target =
                reinterpret_cast<std::uintptr_t>(backend.d2d_target.Get());
            sample.generation = backend.d2d_generation;
            sample.thread = GetCurrentThreadId();
            return OK;
        }

        Canvas& canvas;
        Action action;
        PaintSample& sample;
    };

    ErrorCode inspect(Canvas& canvas, PaintSample& sample,
                      Action action = Action::INSPECT) noexcept {
        Request request(canvas, action, sample);
        return Backend::run(Backend::get(canvas), request);
    }
}  // namespace

int main() {
    Canvas first, sibling, separate;
    MainWindows left, right;
    VF_CHECK(first.set_size({80, 40}) == OK &&
             sibling.set_size({80, 40}) == OK &&
             separate.set_size({80, 40}) == OK);
    VF_CHECK(sibling.set_position({90, 0}) == OK);
    VF_CHECK(left.construct() == OK && left.set_size(240, 120) == OK &&
             right.construct() == OK && right.set_size(240, 120) == OK);
    VF_CHECK(left.attach(first) == OK && left.attach(sibling) == OK &&
             right.attach(separate) == OK);
    VF_CHECK(left.show_inactive() == OK && right.show_inactive() == OK);

    PaintSample a{}, b{}, c{};
    VF_CHECK(inspect(first, a) == OK && inspect(sibling, b) == OK &&
             inspect(separate, c) == OK);
    VF_CHECK(a.thread == b.thread && a.thread != c.thread &&
             a.factory == b.factory && a.factory != c.factory &&
             a.target != b.target);

    PaintSample dpi{}, loss{}, unchanged{};
    VF_CHECK(inspect(first, dpi, Action::DPI_RESET) == OK);
    VF_CHECK(dpi.factory == a.factory && dpi.generation > a.generation);
    VF_CHECK(inspect(first, loss, Action::RECREATE_TARGET) == OK);
    VF_CHECK(loss.factory == a.factory && loss.generation > dpi.generation);
    VF_CHECK(inspect(sibling, unchanged) == OK &&
             unchanged.factory == b.factory && unchanged.target == b.target &&
             unchanged.generation == b.generation);

    VF_CHECK(left.detach(first) == OK);
    const auto* detached = Backend::get(first);
    VF_CHECK(!detached->owner && !detached->d2d_target &&
             !detached->d2d_custom_state && detached->d2d_brushes.empty());

    VF_CHECK(first.set_position({90, 0}) == OK && right.attach(first) == OK);
    PaintSample reattached{};
    VF_CHECK(inspect(first, reattached) == OK &&
             reattached.thread == c.thread && reattached.factory == c.factory &&
             reattached.target != c.target &&
             reattached.generation > loss.generation);
    VF_CHECK(right.close() == OK && right.wait_closed() == OK);
    VF_CHECK(!Backend::get(first)->d2d_target &&
             !Backend::get(separate)->d2d_target);
    VF_CHECK(inspect(sibling, unchanged) == OK &&
             unchanged.factory == b.factory && unchanged.target == b.target &&
             unchanged.generation == b.generation);
    VF_CHECK(right.destruct() == OK && left.destruct() == OK);
    return 0;
}

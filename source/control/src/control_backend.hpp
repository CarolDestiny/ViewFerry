// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CONTROL_BACKEND_HPP_
#define VIEW_FERRY_CONTROL_BACKEND_HPP_

#include <mutex>
#include <string>
#include <unordered_map>
#include <view_ferry/control.hpp>
#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <wrl/client.h>
#elif defined(VIEW_FERRY_X11)
#include <X11/keysym.h>

#include <vector>

typedef struct _cairo cairo_t;
#endif

namespace view_ferry {
    namespace control_detail {
#ifdef VIEW_FERRY_X11
        struct PopupItem {
            std::string text;
            bool enabled = true;
            bool separator = false;
            bool checked = false;
        };
#endif

        struct Request {
            using Handler = ErrorCode (Backend::*)(Request&);
            explicit Request(Handler handler) noexcept : handler(handler) {}
            Handler handler;
            std::uint64_t generation = 0;
            ControlPosition position = {};
            ControlSize size = {};
            bool flag = false;
            Backend* backend = nullptr;
            std::size_t count = 0;
        };

#if defined(_WIN32) || defined(VIEW_FERRY_X11)
        struct Host {
            virtual ErrorCode submit(
                Backend& backend, Request& request,
                std::unique_lock<std::mutex>& lock) noexcept = 0;
            virtual ErrorCode publish_property(
                Backend& backend, const char* name,
                const std::string& value) noexcept = 0;
            virtual ErrorCode publish_action(Backend& backend,
                                             const char* action) noexcept = 0;
            Theme theme;
            unsigned layout_depth = 0;
            struct LayoutScope {
                explicit LayoutScope(Host& host) noexcept : host(host) {
                    ++host.layout_depth;
                }
                ~LayoutScope() noexcept { --host.layout_depth; }
                Host& host;
            };
            virtual void request_layout() noexcept {}
            virtual void on_control_resized(Backend& backend) noexcept = 0;
            virtual ErrorCode attach_child(Backend& parent,
                                           Backend& child) noexcept = 0;
            virtual ErrorCode detach_child(Backend& parent,
                                           Backend& child) noexcept = 0;
            virtual ErrorCode child_count(
                Backend& parent, std::size_t& result) const noexcept = 0;
            // UI thread only. Nested pumping must not invalidate a callback.
            unsigned active = 0;
#ifdef _WIN32
            // UI thread only. Hwnd render targets use immediate presentation
            // during the native move/size loop to avoid serial present waits.
            bool interactive_move = false;
            // A UI thread creates its own factory on demand unless the
            // caller supplied a multithreaded one before thread startup.
            Microsoft::WRL::ComPtr<ID2D1Factory> d2d_factory;
            // DefWindowProc forwards unconsumed wheel input to each parent.
            bool routing_wheel = false;
#else
            virtual void repaint() noexcept = 0;
            virtual std::uint64_t model_refresh_identity(
                Backend& backend) noexcept = 0;
            // Called by model writers. Never wait for UI dispatch.
            virtual bool post_control_refresh(
                std::uint64_t identity) noexcept = 0;
            virtual ErrorCode focus(Backend* backend,
                                    bool if_unset = false) noexcept = 0;
            virtual bool focused(const Backend& backend) const noexcept = 0;
            virtual bool focused_subtree(const Backend& target) const noexcept {
                return focused(target);
            }
            virtual bool inside_clip(const Backend& backend,
                                     ControlPosition point) const noexcept = 0;
            virtual Backend* adjacent_sibling(const Backend& target,
                                              bool reverse) const noexcept = 0;
            virtual ErrorCode set_clipboard(const std::string&) noexcept {
                return ErrorCode::INVALID_STATE;
            }
            virtual ErrorCode get_clipboard(std::string&) noexcept {
                return ErrorCode::INVALID_STATE;
            }
            // The owner supplies a stable snapshot for the modal call.
            virtual ErrorCode show_popup(Backend&, ControlPosition,
                                         const std::vector<PopupItem>&,
                                         std::size_t, std::size_t&) noexcept {
                return ErrorCode::INVALID_STATE;
            }
            virtual void dismiss_popup(Backend&) noexcept {}
            // A hidden or disabled ancestor also interrupts descendant input.
            virtual void cancel_subtree_input(Backend& backend) noexcept = 0;
#endif
            struct Activity {
                explicit Activity(Host& host) noexcept : host(host) {
                    ++host.active;
                }
                ~Activity() noexcept { --host.active; }
                Host& host;
            };
        };
#endif

        struct Backend {
            explicit Backend(Control& control) noexcept : control(control) {}
            static Backend* get(const Control& control) noexcept {
                return control.backend_;
            }
            // A built-in needs a platform painter. Observation names are
            // application data and must never select the rendering path.
            static Backend* for_builtin(Control& control) noexcept {
                auto* backend = get(control);
#ifdef VIEW_FERRY_X11
                if (backend) {
                    backend->builtin = true;
                }
#endif
                return backend;
            }
            static ErrorCode run(Backend* backend, Request& request) noexcept;
            ErrorCode run_extension(Request& request) noexcept;
            ErrorCode set_position(Request& request) noexcept;
            ErrorCode measure(Request& request) noexcept;
            ErrorCode query_theme(Request& request) noexcept;
            ErrorCode query_error(Request& request) noexcept;
            ErrorCode set_error(Request& request) noexcept;
            ErrorCode layout() noexcept;
            void request_layout() noexcept;
            ErrorCode measure_text(const std::string& text, int available_width,
                                   int horizontal_padding, int vertical_padding,
                                   ControlSize& result,
                                   float font_size = 0) const noexcept;
            std::uint32_t hover_color(std::uint32_t from,
                                      std::uint32_t to) const noexcept;
            ErrorCode query_position(Request& request) noexcept;
            ErrorCode set_size(Request& request) noexcept;
            ErrorCode query_size(Request& request) noexcept;
            ErrorCode set_visibility(Request& request) noexcept;
            ErrorCode query_visibility(Request& request) noexcept;
            ErrorCode set_enabled(Request& request) noexcept;
            ErrorCode query_enabled(Request& request) noexcept;
            ErrorCode query_attachment(Request& request) noexcept;
            ErrorCode query_parent(Request& request) noexcept;
            ErrorCode query_child_count(Request& request) noexcept;
            ErrorCode invalidate(Request& request) noexcept;
            ErrorCode set_focus(Request& request) noexcept;
            ErrorCode query_focus(Request& request) noexcept;
            ErrorCode publish_property(const char* name,
                                       const std::string& value) noexcept;
            ErrorCode publish_action(const char* action) noexcept;
            ErrorCode notify_observation_attached() noexcept;

            Control& control;
            // Protect routing and detached properties. While attached, only
            // the owner UI thread accesses the properties and native state.
            std::mutex mutex;
            ControlPosition position = {0, 0};
            ControlSize size = {1, 1};
            bool visible = true;
            bool enabled = true;
            bool background_only = false;
            bool animate_on_hover = false;
            bool has_error = false;
            Theme theme;
            std::uint64_t theme_revision = 1;
            float hover_progress = 0.0f;
#if defined(_WIN32) || defined(VIEW_FERRY_X11)
            Host* owner = nullptr;
            Backend* parent = nullptr;
            std::uint64_t generation = 0;
            bool ready = false;
            bool destroying = false;
            bool tracking_mouse = false;
            bool laying_out = false;
            void apply_theme(const Theme& value) noexcept;
            bool accepts_input() const noexcept;
            bool contains(ControlPosition point) const noexcept;
            void track_pointer(ControlPosition point) noexcept;
            void cancel_interaction() noexcept;
            bool begin_press() noexcept;
            bool release_pointer() noexcept;
            static bool is_escape_shortcut(const KeyEvent& event) noexcept {
                if (event.repeat || event.shift || event.control) {
                    return false;
                }
#ifdef _WIN32
                return event.key == VK_ESCAPE &&
                       !(GetKeyState(VK_MENU) & 0x8000) &&
                       !(GetKeyState(VK_LWIN) & 0x8000) &&
                       !(GetKeyState(VK_RWIN) & 0x8000);
#else
                return event.key == XK_Escape;
#endif
            }

            // Escape ends the press while retaining the current hover state.
            template <typename Press, typename Refresh>
            void cancel_press(Press& press, Refresh refresh) noexcept {
                if (press == Press::NONE) {
                    return;
                }
                const bool mouse = press == Press::MOUSE;
                press = Press::NONE;
                if (mouse) {
                    (void)release_pointer();
                }
                refresh();
            }

            // Only an actual button registers the semantic click hook.
            // The host records its action before entering this callback.
            enum class ClickOrigin { CONTROLLER, AGENT };
            void (*invoke_click)(Control&, ClickOrigin) = nullptr;
            ErrorCode detach(Host& host, std::uint64_t expected) noexcept;
            ErrorCode dispatch(Host& host, Request& request) noexcept;
            void unbind() noexcept;
#endif
#ifdef _WIN32
            HWND window = nullptr;
            bool painting = false;
            DWORD hover_tick = 0;
            bool animating = false;
            static void release_subtree_focus(HWND subtree) noexcept;
            bool offer_context_menu(const ContextMenuEvent& event) noexcept;
            void animate_hover() noexcept;
            void advance_hover() noexcept;
            static constexpr UINT_PTR HOVER_TIMER = 0x5646;
            mutable Microsoft::WRL::ComPtr<IDWriteFactory> measure_factory;
            mutable Microsoft::WRL::ComPtr<IDWriteTextFormat> measure_format;
            mutable std::string measured_text;
            mutable int measured_width = 0;
            mutable float measured_font = 0;
            mutable ControlSize measured_size = {};
            std::uint64_t composition_generation = 0;
            void deliver_composition(const std::string* committed,
                                     const std::string* preview) noexcept;
            bool shift_down = false;
            bool control_down = false;
            wchar_t pending_high_surrogate = 0;
            bool repaint = false;
            bool d2d_immediate = false;
            bool d2d_initialized = false;
            bool d2d_reset_pending = false;
            std::uint64_t d2d_generation = 0;
            std::unordered_map<std::uint32_t,
                               Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>>
                d2d_brushes;
            using NativePaint = ErrorCode (*)(Control&, ID2D1HwndRenderTarget&,
                                              const RECT&);
            NativePaint native_paint = nullptr;
            Microsoft::WRL::ComPtr<ID2D1DrawingStateBlock> d2d_custom_state;
            Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> d2d_target;
            void paint(HWND hwnd) noexcept;
            ErrorCode render(HWND hwnd, const RECT& dirty) noexcept;
            ErrorCode finish_draw(HRESULT status, ErrorCode result) noexcept;
            ErrorCode create_d2d_target(HWND hwnd, int width,
                                        int height) noexcept;
            ErrorCode solid_brush(
                D2D1_COLOR_F color,
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>& result) noexcept;
            ErrorCode fill_background(const RECT& client,
                                      D2D1_COLOR_F color) noexcept;
            void release_d2d() noexcept;
            ErrorCode attach(Host& host, HWND parent_window,
                             Backend* logical_parent = nullptr) noexcept;
            static LRESULT CALLBACK window_proc(HWND hwnd, UINT message,
                                                WPARAM w, LPARAM l) noexcept;
            static LRESULT route_wheel(Host& host, HWND hwnd, WPARAM w,
                                       LPARAM l, Backend* receiver) noexcept;
            LRESULT handle_message(HWND hwnd, UINT message, WPARAM w,
                                   LPARAM l) noexcept;
#elif defined(VIEW_FERRY_X11)
            // Exclude the parent's own scrollbar from descendant painting
            // and hit testing. The parent itself still owns the full bounds.
            int child_clip_right_inset = 0;
            bool builtin = false;
            void (*refresh_from_model)(Control&) noexcept = nullptr;
            using NativePaint = ErrorCode (*)(Control&, cairo_t*);
            NativePaint native_paint = nullptr;
            ErrorCode attach(Host& host, Backend* logical_parent) noexcept;
            ErrorCode paint(cairo_t* target) noexcept;
            void repaint() noexcept;
            void mouse_down(const MouseEvent& event) noexcept;
            void mouse_up(const MouseEvent& event) noexcept;
            void mouse_wheel(int delta) noexcept;
            bool offer_context_menu(const ContextMenuEvent& event) noexcept;
            void mouse_move(ControlPosition point) noexcept;
            void key_down(const KeyEvent& event) noexcept;
            void text_input(std::uint32_t code_point) noexcept;
            void key_up(const KeyEvent& event) noexcept;
            void focus_changed(bool focused) noexcept;
            bool tab_stop() const noexcept;
            bool pointer_pressed = false;
#endif
        };

        // Stack-owned until the synchronous request completes. Uses the same
        // attachment checks and detached lock as built-in properties.
        struct ExtensionRequest : Request {
            ExtensionRequest() noexcept : Request(&Backend::run_extension) {}
            virtual ErrorCode apply() noexcept = 0;
        };
    }  // namespace control_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_CONTROL_BACKEND_HPP_

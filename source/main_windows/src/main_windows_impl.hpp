// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MAIN_WINDOWS_IMPL_HPP_
#define VIEW_FERRY_MAIN_WINDOWS_IMPL_HPP_

#include <condition_variable>
#include <map>
#include <mutex>
#include <vector>
#include <view_ferry/main_windows.hpp>

#include "control_backend.hpp"
#ifdef _WIN32
#include "win32_d2d1/win32_message_ids.hpp"
#else
#include <cairo-xcb.h>
#include <xcb/xcb_keysyms.h>

#include <bitset>
#include <cstdlib>
#include <memory>
#include <thread>
#endif

namespace view_ferry {
    namespace main_windows_detail {
        enum class CommandType {
            SET_THEME,
            QUERY_THEME,
            NEED_DESTROY_RUNTIME,
            NEED_CLOSE_WINDOW,
            SET_VISIBILITY,
            QUERY_VISIBILITY,
            SET_TITLE,
            QUERY_TITLE,
            SET_POSITION,
            QUERY_POSITION,
            SET_SIZE,
            QUERY_SIZE,
            QUERY_STATE,
            QUERY_OBSERVATION_SNAPSHOT,
            QUERY_OBSERVATION_SUBSCRIBE,
            QUERY_OBSERVATION_CHANGES,
            QUERY_OBSERVATION_PAGE,
            QUERY_OBSERVATION_PREPARE,
            INTERACT,
            ATTACH_CONTROL,
            DETACH_CONTROL,
            SET_CONTROL_LAYOUT,
            CLEAR_CONTROL_LAYOUT,
            RELAYOUT,
            CONTROL_REQUEST,
        };
    }  // namespace main_windows_detail
}  // namespace view_ferry

struct view_ferry::MainWindows::Impl : control_detail::Host {
    using CommandType = main_windows_detail::CommandType;

    struct ObservationPreparation {
        const ObservationSessionHello& hello;
        const ObservationSessionAccessPolicy& policy;
        ObservationTransportBatch* batch;
        ObservationSessionDecisionResult* decision;
        ObservationTransportPage* page;
        ObservationRevision through;
    };

    struct Command {
        explicit Command(CommandType type) noexcept : type(type) {}

        const CommandType type;
        ErrorCode result = ErrorCode::INVALID_STATE;
        MainWindowsState state_result = MainWindowsState::FAILED;
        bool visible = false;
        bool activate = true;
        int x = 0;
        int y = 0;
        unsigned int width = 0;
        unsigned int height = 0;
        const Theme* input_theme = nullptr;
        Theme* output_theme = nullptr;
        const std::string* input_text = nullptr;
        std::string* output_text = nullptr;
        control_detail::Backend* control = nullptr;
        control_detail::Backend* parent = nullptr;
        LayoutConstraints layout_constraints;
        control_detail::Request* request = nullptr;
        std::uint64_t generation = 0;
        ObservationSnapshot* output_observation = nullptr;
        ObservationRevision* output_observation_cursor = nullptr;
        std::vector<ObservationChange>* output_changes = nullptr;
        ObservationRevision observation_after = 0;
        ObservationCursor observation_cursor = {};
        ObservationRevision observation_through = 0;
        std::size_t observation_limit = 0;
        ObservationPage* output_page = nullptr;
        const ObservationPreparation* observation_preparation = nullptr;
        const InteractionAccess* access = nullptr;
        const InteractionRequest* interaction = nullptr;
        InteractionResult* interaction_result = nullptr;
        std::condition_variable condition;
        std::mutex mutex;
        bool complete = false;
        bool internal_tree_operation = false;
        Command* next = nullptr;
        void finish(ErrorCode status) noexcept;
    };

    ~Impl() noexcept;
    ErrorCode start_thread() noexcept;
    bool local_thread() const noexcept;
    bool native_enabled(const control_detail::Backend& target) const noexcept;
    bool dispatch_ready() const noexcept;
    struct ObservationBinding;
    ErrorCode parent_bounds(const ObservationBinding& binding,
                            LayoutRect& bounds) const noexcept;
    ErrorCode bind_control(Command& command) noexcept;
    void invalidate_window() noexcept;
#ifdef _WIN32
    static ErrorCode construct(MainWindows& owner,
                               ID2D1Factory* factory) noexcept;
    void dispatch(MSG& message) noexcept;
    void dispatch_next() noexcept;
    void stop_dispatch() noexcept;
    static LRESULT CALLBACK dispatch_proc(HWND hwnd, UINT message,
                                          WPARAM w_param,
                                          LPARAM l_param) noexcept;
    void move_tab_focus(HWND focus) noexcept;
    void reset_render_targets() noexcept;
    static DWORD WINAPI thread_main(void* parameter) noexcept;
    static LRESULT CALLBACK window_proc(HWND window, UINT message,
                                        WPARAM w_param,
                                        LPARAM l_param) noexcept;
#else
    using Backend = control_detail::Backend;
    void thread_main() noexcept;
    void run_loop() noexcept;
    bool finish_modal() noexcept;
    void request_native_close(bool destroyed) noexcept;
    struct Popup;
    ErrorCode show_popup(Backend& owner, ControlPosition point,
                         const std::vector<control_detail::PopupItem>& items,
                         std::size_t initial,
                         std::size_t& selection) noexcept override;
    void dismiss_popup(Backend& owner) noexcept override;
    void paint_popup(cairo_t* canvas) noexcept;
    bool popup_event(const xcb_generic_event_t& event, bool repeat) noexcept;
    bool dispatch_native_event(bool queued_only) noexcept;
    void handle_event(const xcb_generic_event_t& event, bool repeat) noexcept;
    bool prepare_clipboard() noexcept;
    bool clipboard_event(const xcb_generic_event_t& event) noexcept;
    ErrorCode set_clipboard(const std::string& text) noexcept override;
    ErrorCode get_clipboard(std::string& text) noexcept override;
    void release_native() noexcept;
    ErrorCode write_title(const std::string& title) noexcept;
    ErrorCode native_visibility(bool& mapped) const noexcept;
    void apply_visibility(bool mapped) noexcept;
    void resize(int width, int height) noexcept;
    void repaint() noexcept override;
    std::uint64_t model_refresh_identity(Backend& backend) noexcept override;
    bool post_control_refresh(std::uint64_t identity) noexcept override;
    void process_control_refresh(std::uint64_t identity) noexcept;
    void paint() noexcept;
    void reset_input() noexcept;
    void cancel_popup_input(Backend& owner) noexcept;
    void cancel_subtree_input(Backend& target) noexcept override;
    ErrorCode focus(Backend* target, bool if_unset = false) noexcept override;
    bool focused(const Backend& target) const noexcept override;
    void move_tab_focus(bool reverse) noexcept;
    bool focused_subtree(const Backend& target) const noexcept override;
    bool inside_clip(const Backend& target,
                     ControlPosition point) const noexcept override;
    Backend* adjacent_sibling(const Backend& target,
                              bool reverse) const noexcept override;
    Backend* hit_test(int x, int y) noexcept;
    void pointer(int x, int y, int type,
                 MouseButton button = MouseButton::NONE) noexcept;
    void keyboard(const xcb_key_press_event_t& event, bool down,
                  bool repeat) noexcept;
#endif
    ErrorCode post_and_wait(
        Command& command,
        std::unique_lock<std::mutex>* route = nullptr) noexcept;
    ErrorCode submit(control_detail::Backend& backend,
                     control_detail::Request& request,
                     std::unique_lock<std::mutex>& lock) noexcept override;
    ErrorCode publish_property(control_detail::Backend& backend,
                               const char* name,
                               const std::string& value) noexcept override;
    ErrorCode publish_action(control_detail::Backend& backend,
                             const char* action) noexcept override;
    void on_control_resized(control_detail::Backend& backend) noexcept override;
    ErrorCode attach_child(control_detail::Backend& parent,
                           control_detail::Backend& child) noexcept override;
    ErrorCode detach_child(control_detail::Backend& parent,
                           control_detail::Backend& child) noexcept override;
    ErrorCode child_count(control_detail::Backend& parent,
                          std::size_t& result) const noexcept override;
    ErrorCode publish_initial_properties(
        control_detail::Backend& backend) noexcept;
    ErrorCode handle_control(Command& command) noexcept;
    ErrorCode attach_control(Command& command) noexcept;
    ErrorCode detach_control(Command& command) noexcept;
    bool stopping = false;
#ifdef _WIN32
    // Set by the sole owner before posting the final teardown command.
    bool finalizing = false;
#endif
    void dispatch_command(Command& command) noexcept;
    ErrorCode handle_command(Command& command) noexcept;

    ErrorCode handle_create_window() noexcept;
    ErrorCode handle_destroy_runtime() noexcept;
    ErrorCode handle_close_window() noexcept;
    void on_window_destroyed() noexcept;
    ErrorCode set_visibility(bool visible, bool activate = true) noexcept;
    ErrorCode handle_set_visibility(bool visible, bool activate) noexcept;
    ErrorCode handle_query_visibility(bool& visible) const noexcept;
    ErrorCode handle_title(Command& command) noexcept;
    ErrorCode handle_geometry(Command& command) noexcept;
    ErrorCode handle_query_state(MainWindowsState& result) const noexcept;
    ErrorCode handle_observation(Command& command) const noexcept;
    ErrorCode prepare_observation(
        const ObservationPreparation& request) const noexcept;
    ErrorCode handle_interaction(const InteractionAccess& access,
                                 const InteractionRequest& request,
                                 InteractionResult& result) noexcept;
    ErrorCode query_interaction(const InteractionAccess& access,
                                InteractionResult& result) const noexcept;
    bool resolve_receipt(const InteractionAccess& access,
                         const InteractionRequest& request,
                         InteractionResult& result) const noexcept;
    ErrorCode invoke_click(control_detail::Backend& target,
                           const InteractionAccess& access,
                           const InteractionRequest& request,
                           InteractionResult& result) noexcept;
    control_detail::Backend* click_target(
        ObservationIdentity identity) const noexcept;
    struct ObservationBinding {
        control_detail::Backend* control = nullptr;
        ObservationIdentity identity = OBSERVATION_ROOT;
        ObservationIdentity parent = OBSERVATION_ROOT;
        LayoutConstraints layout_constraints;
        bool has_layout = false;
    };
    ObservationBinding* find_observation_binding(
        control_detail::Backend* control) noexcept;
    ErrorCode apply_layout(ObservationBinding& binding,
                           const LayoutConstraints& constraints) noexcept;
    ErrorCode reflow_children(control_detail::Backend* parent) noexcept;
    ErrorCode reflow_all() noexcept;
    ErrorCode layout_error = ErrorCode::SUCCESS;
    bool reflowing_all = false;
    bool layout_pending = false;
    void request_layout() noexcept override;
    ErrorCode change_theme(const Theme& value) noexcept;

    std::condition_variable startup_condition;
    std::condition_variable closed_condition;
    std::mutex mutex;
    bool window_closed = false;
    bool thread_exited = false;
    ErrorCode startup = ErrorCode::THREAD_START_FAILED;
    bool started = false;
    // The queue links caller-owned commands until dispatch acknowledges them.
    Command* head = nullptr;
    Command* tail = nullptr;
#ifdef _WIN32
    HANDLE thread = nullptr;
    DWORD thread_id = 0;

    // The message-only dispatcher outlives the visible window. Only the
    // UI thread reads native state. Other threads post under mutex.
    HWND dispatch_window = nullptr;
    HWND window = nullptr;
#else
    std::thread thread;
    int wake = -1;
    std::vector<std::uint64_t> model_refreshes;

    // XCB, Cairo and input state are confined to this window's thread.
    xcb_connection_t* connection = nullptr;
    xcb_window_t window = XCB_NONE;
    xcb_key_symbols_t* keys = nullptr;
    xcb_atom_t protocols = XCB_NONE;
    xcb_atom_t delete_window = XCB_NONE;
    xcb_atom_t net_name = XCB_NONE;
    xcb_atom_t utf8 = XCB_NONE;
    xcb_atom_t inactive_time_hint = XCB_NONE;
    xcb_atom_t clipboard = XCB_NONE;
    xcb_atom_t clipboard_targets = XCB_NONE;
    xcb_atom_t clipboard_mime = XCB_NONE;
    std::string display_name;
    std::string clipboard_text;
    Popup* popup = nullptr;
    bool close_pending = false;
    bool native_destroyed = false;
    cairo_surface_t* surface = nullptr;
    int width = 640;
    int height = 480;
    bool visible = false;
    std::uint32_t visibility_sequence = 0;
    bool dirty = false;
    struct FreeEvent {
        void operator()(xcb_generic_event_t* event) const noexcept {
            std::free(event);
        }
    };
    std::unique_ptr<xcb_generic_event_t, FreeEvent> next_event;
    std::bitset<256> pressed_keys;
    Backend* focus_target = nullptr;
    Backend* hovered = nullptr;
    Backend* pressed = nullptr;
#endif
    MainWindowsState state = MainWindowsState::CONSTRUCTING;
    // One high-water mark and fixed-size receipt per acting principal.
    struct ClickReceipt {
        std::uint64_t sequence = 0;
        InteractionRole role = InteractionRole::VIEWER;
        ObservationIdentity identity = OBSERVATION_ROOT;
        ObservationRevision expected_revision = 0;
        ObservationRevision action_revision = 0;
        ObservationRevision result_revision = 0;
    };
    std::map<std::uint64_t, ClickReceipt> receipts;
    ObservationHost observation;
    std::vector<ObservationBinding> observation_bindings;
};

#endif  // VIEW_FERRY_MAIN_WINDOWS_IMPL_HPP_

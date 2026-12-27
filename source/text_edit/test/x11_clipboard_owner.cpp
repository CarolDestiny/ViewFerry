// SPDX-License-Identifier: Apache-2.0

#include <poll.h>
#include <xcb/xcb.h>

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/text_edit.hpp>

#include "x11_test_window.hpp"

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using view_ferry_test::Reply;
    using Clock = std::chrono::steady_clock;
    using Milliseconds = std::chrono::milliseconds;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto FAILED = ErrorCode::WINDOW_OPERATION_FAILED;
    constexpr char UNICODE[] = "\xe4\xbd\xa0\xf0\x9f\xa6\x84";
    constexpr char ISO_TEXT[] = "caf\xe9";
    constexpr char UTF8_CAFE[] = "caf\xc3\xa9";

    enum class Response {
        UTF8,
        LATIN1,
        INVALID_UTF8,
        EMBEDDED_NUL,
        WRONG_TYPE,
        WRONG_FORMAT,
        REFUSE,
        IGNORE,
    };

    struct Requests {
        unsigned utf8;
        unsigned mime;
        unsigned latin1;
    };

    // An independent X11 client that owns CLIPBOARD on the private display.
    // Its worker is the only writer or event reader after startup.
    class Owner {
    public:
        Owner() noexcept : connection_(nullptr, xcb_disconnect) {}
        ~Owner() noexcept {
            stopping_ = true;
            if (worker_.joinable()) {
                worker_.join();
            }
        }

        Owner(const Owner&) = delete;
        Owner& operator=(const Owner&) = delete;

        void start() {
            int index = 0;
            connection_.reset(xcb_connect(nullptr, &index));
            VF_CHECK(connection_ &&
                     !xcb_connection_has_error(connection_.get()));
            const auto setup = xcb_get_setup(connection_.get());
            auto screens = xcb_setup_roots_iterator(setup);
            for (int i = 0; screens.rem && i < index; ++i) {
                xcb_screen_next(&screens);
            }
            VF_CHECK(screens.rem);
            clipboard_ = atom("CLIPBOARD");
            utf8_ = atom("UTF8_STRING");
            mime_ = atom("text/plain;charset=utf-8");
            window_ = xcb_generate_id(connection_.get());
            VF_CHECK(checked(xcb_create_window_checked(
                connection_.get(), XCB_COPY_FROM_PARENT, window_,
                screens.data->root, 0, 0, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_ONLY,
                XCB_COPY_FROM_PARENT, 0, nullptr)));
            VF_CHECK(checked(xcb_set_selection_owner_checked(
                connection_.get(), window_, clipboard_, XCB_CURRENT_TIME)));
            const Reply<xcb_get_selection_owner_reply_t> selection(
                xcb_get_selection_owner_reply(
                    connection_.get(),
                    xcb_get_selection_owner(connection_.get(), clipboard_),
                    nullptr));
            VF_CHECK(selection && selection->owner == window_);
            worker_ = std::thread(&Owner::pump, this);
        }

        void respond_with(Response response) noexcept { response_ = response; }

        Requests requests() const noexcept {
            return {utf8_count_.load(), mime_count_.load(),
                    latin1_count_.load()};
        }

    private:
        xcb_atom_t atom(const char* name) const noexcept {
            const Reply<xcb_intern_atom_reply_t> value(xcb_intern_atom_reply(
                connection_.get(),
                xcb_intern_atom(connection_.get(), 0,
                                static_cast<std::uint16_t>(std::strlen(name)),
                                name),
                nullptr));
            VF_CHECK(value && value->atom);
            return value->atom;
        }

        bool checked(xcb_void_cookie_t cookie) const noexcept {
            return !Reply<xcb_generic_error_t>(
                xcb_request_check(connection_.get(), cookie));
        }

        void pump() noexcept {
            while (!stopping_.load()) {
                const Reply<xcb_generic_event_t> event(
                    xcb_poll_for_event(connection_.get()));
                if (event) {
                    if ((event->response_type & 0x7f) ==
                        XCB_SELECTION_REQUEST) {
                        send_reply(*reinterpret_cast<
                                   const xcb_selection_request_event_t*>(
                            event.get()));
                    }
                    continue;
                }
                VF_CHECK(!xcb_connection_has_error(connection_.get()));
                pollfd ready{xcb_get_file_descriptor(connection_.get()), POLLIN,
                             0};
                const int status = poll(&ready, 1, 20);
                VF_CHECK(status >= 0 || errno == EINTR);
            }
        }

        void send_reply(const xcb_selection_request_event_t& request) noexcept {
            VF_CHECK(request.owner == window_ &&
                     request.selection == clipboard_ &&
                     request.property != XCB_NONE);
            if (request.target == utf8_) {
                ++utf8_count_;
            } else if (request.target == mime_) {
                ++mime_count_;
            } else {
                VF_CHECK(request.target == XCB_ATOM_STRING);
                ++latin1_count_;
            }

            const auto mode = response_.load();
            if (mode == Response::IGNORE) {
                return;
            }

            xcb_selection_notify_event_t result{};
            result.response_type = XCB_SELECTION_NOTIFY;
            result.time = request.time;
            result.requestor = request.requestor;
            result.selection = request.selection;
            result.target = request.target;
            result.property = XCB_NONE;
            auto type = request.target;
            std::uint8_t format = 8;
            const void* bytes = nullptr;
            std::uint32_t count = 0;
            constexpr char invalid[] = "\xc0\xaf";
            constexpr char nul[] = "a\0b";
            constexpr std::uint32_t wrong_format = 0x6261;
            if (mode == Response::LATIN1 && request.target == XCB_ATOM_STRING) {
                bytes = ISO_TEXT;
                count = sizeof(ISO_TEXT) - 1;
            }
            if (request.target == utf8_) {
                switch (mode) {
                    case Response::UTF8:
                    case Response::WRONG_TYPE:
                        if (mode == Response::WRONG_TYPE) {
                            type = XCB_ATOM_STRING;
                        }
                        bytes = UNICODE;
                        count = sizeof(UNICODE) - 1;
                        break;
                    case Response::INVALID_UTF8:
                        bytes = invalid;
                        count = sizeof(invalid) - 1;
                        break;
                    case Response::EMBEDDED_NUL:
                        bytes = nul;
                        count = sizeof(nul) - 1;
                        break;
                    case Response::WRONG_FORMAT:
                        format = 32;
                        bytes = &wrong_format;
                        count = 1;
                        break;
                    default:
                        break;
                }
            }

            if (bytes) {
                VF_CHECK(checked(xcb_change_property_checked(
                    connection_.get(), XCB_PROP_MODE_REPLACE, request.requestor,
                    request.property, type, format, count, bytes)));
                result.property = request.property;
            }
            char wire[32] = {};
            static_assert(sizeof(result) <= sizeof(wire),
                          "selection event size");
            std::memcpy(wire, &result, sizeof(result));
            VF_CHECK(checked(
                xcb_send_event_checked(connection_.get(), 0, request.requestor,
                                       XCB_EVENT_MASK_NO_EVENT, wire)));
        }

        std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)>
            connection_;
        xcb_window_t window_ = XCB_NONE;
        xcb_atom_t clipboard_ = XCB_ATOM_NONE;
        xcb_atom_t utf8_ = XCB_ATOM_NONE;
        xcb_atom_t mime_ = XCB_ATOM_NONE;
        std::atomic<Response> response_{Response::UTF8};
        std::atomic<bool> stopping_{false};
        std::atomic<unsigned> utf8_count_{0};
        std::atomic<unsigned> mime_count_{0};
        std::atomic<unsigned> latin1_count_{0};
        std::thread worker_;
    };

    class Edit final : public TextEdit {
    private:
        void on_text_edited(const std::string&) noexcept override {
            VF_CHECK(
                false);  // The public paste and history methods are silent.
        }
    };

    bool state_is(const Edit& edit, const std::string& expected,
                  std::size_t start, std::size_t end) {
        std::size_t a = 0;
        std::size_t b = 0;
        std::string text;
        return edit.text(text) == OK && text == expected &&
               edit.selection(a, b) == OK && a == start && b == end;
    }

    void prepare(Edit& edit) {
        VF_CHECK(
            edit.reset_text("old") == OK && edit.set_selection(0, 2) == OK &&
            edit.set_text("[old]") == OK && edit.set_selection(1, 4) == OK &&
            edit.set_text("future") == OK && edit.undo() == OK &&
            state_is(edit, "[old]", 1, 4));
    }

    void verify_history(Edit& edit) {
        VF_CHECK(edit.redo() == OK && state_is(edit, "future", 6, 6) &&
                 edit.undo() == OK && state_is(edit, "[old]", 1, 4) &&
                 edit.undo() == OK && state_is(edit, "old", 0, 2) &&
                 edit.undo() == ErrorCode::INVALID_STATE && edit.redo() == OK &&
                 state_is(edit, "[old]", 1, 4));
    }

    void paste(Owner& owner, Edit& edit, const char* label, Response mode,
               ErrorCode result, bool expect_fallback = false) {
        std::fprintf(stderr, "%s\n", label);
        owner.respond_with(mode);
        const auto before = owner.requests();
        const auto start = Clock::now();
        VF_CHECK(edit.paste() == result);
        const auto elapsed = Clock::now() - start;
        if (mode == Response::IGNORE) {
            VF_CHECK(elapsed >= Milliseconds(300) &&
                     elapsed < Milliseconds(3000));
        }
        const auto after = owner.requests();
        VF_CHECK(after.utf8 == before.utf8 + 1);
        VF_CHECK(after.mime == before.mime + (expect_fallback ? 1 : 0));
        VF_CHECK(after.latin1 == before.latin1 + (expect_fallback ? 1 : 0));
        if (result != OK) {
            VF_CHECK(state_is(edit, "[old]", 1, 4));
            verify_history(edit);
        }
    }
}  // namespace

int main() {
    Owner owner;
    owner.start();
    Edit edit;
    MainWindows window;
    VF_CHECK(window.construct() == OK && window.set_size(320, 120) == OK &&
             edit.set_position({16, 15}) == OK &&
             edit.set_size({285, 42}) == OK && window.attach(edit) == OK);

    prepare(edit);
    paste(owner, edit, "UTF8_STRING", Response::UTF8, OK);
    VF_CHECK(state_is(edit, std::string("[") + UNICODE + "]", 3, 3) &&
             edit.redo() == ErrorCode::INVALID_STATE && edit.undo() == OK &&
             state_is(edit, "[old]", 1, 4));

    prepare(edit);
    paste(owner, edit, "ISO-8859-1 STRING fallback", Response::LATIN1, OK,
          true);
    VF_CHECK(state_is(edit, std::string("[") + UTF8_CAFE + "]", 5, 5) &&
             edit.undo() == OK && state_is(edit, "[old]", 1, 4));

    const struct {
        const char* label;
        Response response;
    } malformed[] = {
        {"invalid UTF-8", Response::INVALID_UTF8},
        {"embedded NUL", Response::EMBEDDED_NUL},
        {"wrong property type", Response::WRONG_TYPE},
        {"wrong property format", Response::WRONG_FORMAT},
    };
    for (const auto& sample : malformed) {
        prepare(edit);
        paste(owner, edit, sample.label, sample.response, FAILED);
    }

    prepare(edit);
    paste(owner, edit, "selection refused", Response::REFUSE, FAILED, true);

    prepare(edit);
    paste(owner, edit, "owner does not respond", Response::IGNORE, FAILED);
    paste(owner, edit, "retry after timeout", Response::UTF8, OK);
    VF_CHECK(state_is(edit, std::string("[") + UNICODE + "]", 3, 3) &&
             edit.undo() == OK && state_is(edit, "[old]", 1, 4));
    VF_CHECK(window.close() == OK && window.wait_closed() == OK &&
             window.destruct() == OK);
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

#include <algorithm>
#include <climits>
#include <cstring>

// The IMM header depends on Win32 declarations in MinGW.
#include <imm.h>

#include "../combo_box_impl.hpp"

namespace view_ferry {
    namespace {
        class InputContext {
        public:
            explicit InputContext(HWND window) noexcept
                : window_(window), context_(ImmGetContext(window)) {}
            ~InputContext() noexcept {
                if (context_) {
                    ImmReleaseContext(window_, context_);
                }
            }

            InputContext(const InputContext&) = delete;
            InputContext& operator=(const InputContext&) = delete;

            bool has_preedit() const noexcept {
                return context_ &&
                       (ImmGetCompositionStringW(context_, GCS_COMPSTR, nullptr,
                                                 0) > 0 ||
                        ImmGetCompositionStringW(context_, GCS_COMPREADSTR,
                                                 nullptr, 0) > 0);
            }

        private:
            const HWND window_;
            const HIMC context_;
        };

        bool system_modifier_down() noexcept {
            return (GetKeyState(VK_MENU) & 0x8000) != 0 ||
                   (GetKeyState(VK_LWIN) & 0x8000) != 0 ||
                   (GetKeyState(VK_RWIN) & 0x8000) != 0;
        }

        bool continuation(char byte) noexcept {
            return (static_cast<unsigned char>(byte) & 0xc0u) == 0x80u;
        }

        std::size_t preceding(const std::string& value,
                              std::size_t offset) noexcept {
            if (offset != 0) {
                do {
                    --offset;
                } while (offset != 0 && continuation(value[offset]));
            }
            return offset;
        }

        std::size_t following(const std::string& value,
                              std::size_t offset) noexcept {
            if (offset < value.size()) {
                do {
                    ++offset;
                } while (offset < value.size() && continuation(value[offset]));
            }
            return offset;
        }

        struct Clipboard {
            explicit Clipboard(HWND owner) noexcept
                : opened(OpenClipboard(owner) != FALSE) {}
            ~Clipboard() noexcept {
                if (opened) {
                    CloseClipboard();
                }
            }
            bool opened;
        };

        bool copy_text(const std::wstring& value) noexcept {
            HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE,
                                         (value.size() + 1) * sizeof(wchar_t));
            if (!memory) {
                return false;
            }
            auto* buffer = GlobalLock(memory);
            if (buffer) {
                std::memcpy(buffer, value.c_str(),
                            (value.size() + 1) * sizeof(wchar_t));
                GlobalUnlock(memory);
                if (EmptyClipboard() &&
                    SetClipboardData(CF_UNICODETEXT, memory)) {
                    return true;  // The clipboard owns the allocation.
                }
            }
            GlobalFree(memory);
            return false;
        }

        bool pasted_text(std::string& text) noexcept {
            const auto memory = GetClipboardData(CF_UNICODETEXT);
            if (!memory) {
                return false;
            }
            const auto* buffer =
                static_cast<const wchar_t*>(GlobalLock(memory));
            if (!buffer) {
                return false;
            }
            const auto available = GlobalSize(memory) / sizeof(wchar_t);
            const auto maximum = (std::min)(available, std::size_t{INT_MAX});
            std::size_t length = 0;
            while (length < maximum && buffer[length] >= L' ' &&
                   buffer[length] != L'\x7f') {
                ++length;
            }
            const int needed = WideCharToMultiByte(
                CP_UTF8, WC_ERR_INVALID_CHARS, buffer, static_cast<int>(length),
                nullptr, 0, nullptr, nullptr);
            bool success = false;
            if (needed > 0) {
                try {
                    text.resize(static_cast<std::size_t>(needed));
                    success = WideCharToMultiByte(
                                  CP_UTF8, WC_ERR_INVALID_CHARS, buffer,
                                  static_cast<int>(length), &text[0], needed,
                                  nullptr, nullptr) == needed;
                } catch (...) {
                }
            }
            GlobalUnlock(memory);
            return success;
        }
    }  // namespace

    void ComboBox::on_mouse_down(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        if (event.button != MouseButton::LEFT ||
            !state.host.contains(event.position)) {
            return;
        }
        const auto generation = state.options_generation;
        if (!state.host.begin_press()) {
            return;
        }
        if (generation != state.options_generation) {
            (void)state.host.release_pointer();
            return;
        }
        state.selecting =
            state.editable &&
            event.position.x < state.host.size.width - state.dropdown_width();
        state.pressed = !state.selecting;
        if (state.selecting) {
            state.set_caret(event.position,
                            (GetKeyState(VK_SHIFT) & 0x8000) != 0);
        }
        state.refresh();
    }

    void ComboBox::on_mouse_move(const MouseEvent& event) noexcept {
        if (impl_->selecting) {
            impl_->set_caret(event.position, true);
        }
    }

    void ComboBox::on_mouse_up(const MouseEvent& event) noexcept {
        auto& state = *impl_;
        if (event.button != MouseButton::LEFT ||
            (!state.pressed && !state.selecting)) {
            return;
        }
        const bool activate =
            state.pressed && state.host.contains(event.position);
        const bool over_arrow =
            event.position.x >= state.host.size.width - state.dropdown_width();
        if (state.selecting) {
            state.set_caret(event.position, true);
        }
        const auto generation = state.options_generation;
        state.pressed = state.selecting = false;
        (void)state.host.release_pointer();
        state.refresh();
        if (activate && generation == state.options_generation &&
            (!state.editable || over_arrow)) {
            (void)state.open_popup();
        }
    }

    void ComboBox::on_mouse_capture_lost() noexcept {
        impl_->pressed = impl_->selecting = false;
        impl_->refresh();
    }

    void ComboBox::on_cancel_interaction() noexcept {
        auto& state = *impl_;
        state.pressed = state.selecting = false;
        state.cancel_popup();
        if (state.clear_composition()) {
            state.refresh();
        }
    }

    void ComboBox::on_key_down(const KeyEvent& event) noexcept {
        auto& state = *impl_;
        if (!state.host.accepts_input() || GetFocus() != state.host.window ||
            state.popup_open) {
            return;
        }
        const bool submit = state.editable && event.key == VK_RETURN;
        if (submit || event.key == VK_ESCAPE) {
            // The IME may hold preedit text before an update reaches us.
            if (event.repeat || event.shift || event.control ||
                system_modifier_down() || state.composition_active ||
                (state.editable &&
                 InputContext(state.host.window).has_preedit())) {
                return;
            }
            if (submit) {
                on_submit();
            } else {
                on_cancel();
            }
        } else if (event.key == VK_F4 ||
                   (!state.editable &&
                    (event.key == VK_SPACE || event.key == VK_RETURN))) {
            if (!event.repeat) {
                (void)state.open_popup();
            }
        } else if (!state.composition_active) {
            if (event.key == VK_DOWN ||
                (!state.editable && event.key == VK_RIGHT)) {
                state.select_relative(true);
            } else if (event.key == VK_UP ||
                       (!state.editable && event.key == VK_LEFT)) {
                state.select_relative(false);
            } else if (state.editable) {
                state.edit_key(event);
            }
        }
    }

    void ComboBox::on_text_input(const TextInputEvent& event) noexcept {
        auto& state = *impl_;
        const auto point = event.code_point;
        if (!state.editable || state.popup_open ||
            !state.host.accepts_input() || GetFocus() != state.host.window ||
            point < 0x20 || point == 0x7f || point > 0x10ffff ||
            (point >= 0xd800 && point <= 0xdfff)) {
            return;
        }
        wchar_t units[2] = {static_cast<wchar_t>(point), 0};
        int count = 1;
        if (point > 0xffff) {
            units[0] = static_cast<wchar_t>(0xd800 + ((point - 0x10000) >> 10));
            units[1] =
                static_cast<wchar_t>(0xdc00 + ((point - 0x10000) & 0x3ff));
            count = 2;
        }
        char encoded[4] = {};
        const int written =
            WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, units, count,
                                encoded, sizeof(encoded), nullptr, nullptr);
        if (written > 0) {
            state.replace_selection(encoded, static_cast<std::size_t>(written));
        }
    }

    void ComboBox::on_text_composition(
        const TextCompositionEvent& event) noexcept {
        auto& state = *impl_;
        if (event.phase == TextCompositionPhase::CANCEL) {
            if (state.clear_composition()) {
                state.refresh();
            }
            return;
        }
        if (!state.editable || state.popup_open ||
            !state.host.accepts_input() || GetFocus() != state.host.window) {
            return;
        }
        if (event.phase == TextCompositionPhase::COMMIT) {
            state.clear_composition();
            state.refresh();
            state.replace_selection(event.text.data(), event.text.size());
        } else {
            state.composition_active = true;
            try {
                state.composition = event.text;
                state.refresh();
            } catch (...) {
            }
        }
    }

    void ComboBox::Impl::edit_key(const KeyEvent& event) noexcept {
        if (event.control) {
            if (event.key == 'A') {
                anchor = 0;
                caret = edit_text.size();
                refresh();
            } else if (event.key == 'C' || event.key == 'X' ||
                       event.key == 'V') {
                edit_clipboard(event.key);
            }
            return;
        }
        auto next = caret;
        switch (event.key) {
            case VK_HOME:
                next = 0;
                break;
            case VK_END:
                next = edit_text.size();
                break;
            case VK_LEFT:
                next = anchor != caret && !event.shift
                           ? (std::min)(anchor, caret)
                           : preceding(edit_text, caret);
                break;
            case VK_RIGHT:
                next = anchor != caret && !event.shift
                           ? (std::max)(anchor, caret)
                           : following(edit_text, caret);
                break;
            case VK_BACK:
            case VK_DELETE:
                if (anchor == caret) {
                    anchor = event.key == VK_BACK ? preceding(edit_text, caret)
                                                  : following(edit_text, caret);
                }
                replace_selection("", 0);
                return;
            default:
                return;
        }
        caret = next;
        if (!event.shift) {
            anchor = caret;
        }
        refresh();
    }

    void ComboBox::Impl::replace_selection(const char* data,
                                           std::size_t length) noexcept {
        const auto first = (std::min)(anchor, caret);
        const auto last = (std::max)(anchor, caret);
        if (first == last && length == 0) {
            return;
        }
        std::string updated;
        std::string committed;
        try {
            updated = edit_text;
            updated.replace(first, last - first, data, length);
            // A callback can replace the text synchronously. Keep a stable
            // copy and finish all allocations before committing the edit.
            if (updated != edit_text) {
                committed = updated;
            }
        } catch (...) {
            return;
        }
        const bool changed = updated != edit_text;
        if (set_edit_text(updated, first + length) == ErrorCode::SUCCESS &&
            changed) {
            owner.on_text_edited(committed);
        }
    }

    void ComboBox::Impl::edit_clipboard(unsigned key) noexcept {
        if (key == 'V') {
            std::string value;
            {
                const Clipboard clipboard(host.window);
                if (!clipboard.opened || !pasted_text(value)) {
                    return;
                }
            }
            replace_selection(value.data(), value.size());
            return;
        }

        const auto first = (std::min)(anchor, caret);
        const auto last = (std::max)(anchor, caret);
        if (first == last) {
            return;
        }
        std::wstring text;
        try {
            if (to_wide(edit_text.substr(first, last - first), text) !=
                ErrorCode::SUCCESS) {
                return;
            }
        } catch (...) {
            return;
        }
        {
            const Clipboard clipboard(host.window);
            if (!clipboard.opened || !copy_text(text)) {
                return;
            }
        }
        if (key == 'X') {
            replace_selection("", 0);
        }
    }

    void ComboBox::Impl::set_caret(ControlPosition point,
                                   bool extend) noexcept {
        if (host.size.height <= 2) {
            return;
        }
        if (edit_text.empty()) {
            if (clear_composition()) {
                refresh();
            }
            return;
        }

        std::wstring text;
        Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
        if (to_wide(edit_text, text) != ErrorCode::SUCCESS ||
            text_layout(text, static_cast<float>(host.size.height - 2),
                        layout) != ErrorCode::SUCCESS) {
            return;
        }
        DWRITE_HIT_TEST_METRICS hit = {};
        BOOL trailing = FALSE;
        BOOL inside = FALSE;
        if (FAILED(layout->HitTestPoint(
                static_cast<float>(point.x - text_inset()) + horizontal_offset,
                static_cast<float>(point.y - 1), &trailing, &inside, &hit))) {
            return;
        }
        const auto target = hit.textPosition + (trailing ? hit.length : 0);
        std::size_t next = 0;
        UINT32 units = 0;
        while (next < edit_text.size() && units < target) {
            const auto byte = static_cast<unsigned char>(edit_text[next]);
            units += byte >= 0xf0 ? 2u : 1u;
            next = following(edit_text, next);
        }
        caret = next;
        if (!extend) {
            anchor = caret;
        }
        clear_composition();
        refresh();
    }
}  // namespace view_ferry

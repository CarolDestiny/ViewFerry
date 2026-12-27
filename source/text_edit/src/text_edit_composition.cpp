// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>

// The IMM header depends on Win32 declarations in MinGW.
#include <imm.h>
#endif

#include "text_edit_impl.hpp"

namespace view_ferry {
    namespace {
#ifdef _WIN32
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

            bool cancel() const noexcept {
                return ImmNotifyIME(context_, NI_COMPOSITIONSTR, CPS_CANCEL,
                                    0) != FALSE;
            }

        private:
            const HWND window_;
            const HIMC context_;
        };

        struct CancelScope {
            explicit CancelScope(bool& flag) noexcept : flag(flag) {
                flag = true;
            }
            ~CancelScope() noexcept { flag = false; }
            bool& flag;
        };
#endif

        bool valid_utf8(const std::string& text) noexcept {
            unsigned remaining = 0;
            unsigned low = 0x80;
            unsigned high = 0xbf;
            for (unsigned char c : text) {
                if (remaining) {
                    if (c < low || c > high) {
                        return false;
                    }
                    --remaining;
                    low = 0x80;
                    high = 0xbf;
                } else if (c < 0x80) {
                    continue;
                } else if (c < 0xc2 || c > 0xf4) {
                    return false;
                } else {
                    remaining = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
                    low = c == 0xe0 ? 0xa0 : c == 0xf0 ? 0x90 : 0x80;
                    high = c == 0xed ? 0x9f : c == 0xf4 ? 0x8f : 0xbf;
                }
            }
            return remaining == 0;
        }

        std::size_t code_point_count(const std::string& text) noexcept {
            std::size_t count = 0;
            for (unsigned char byte : text) {
                if ((byte & 0xc0u) != 0x80u) {
                    ++count;
                }
            }
            return count;
        }
    }  // namespace

#ifdef _WIN32
    bool TextEdit::Impl::has_native_preedit() const noexcept {
        // IMM can have composition text before its update reaches the editor.
        return host.window && InputContext(host.window).has_preedit();
    }

    ErrorCode TextEdit::Impl::cancel_native_preedit() noexcept {
        // An unfocused editor may share the input context of another field.
        if (!host.window || GetFocus() != host.window ||
            cancelling_native_preedit) {
            return ErrorCode::SUCCESS;
        }
        CancelScope scope(cancelling_native_preedit);
        const InputContext context(host.window);
        if (!context.has_preedit()) {
            return ErrorCode::SUCCESS;
        }
        return context.cancel() ? ErrorCode::SUCCESS
                                : ErrorCode::WINDOW_OPERATION_FAILED;
    }
#endif

    void TextEdit::Impl::discard_composition() noexcept {
#ifdef _WIN32
        // When a commit callback reenters to change the editor, any preview
        // queued with that commit belongs to the preceding input state.
        ++host.composition_generation;
#elif defined(VIEW_FERRY_X11)
        ++edit_generation;
#endif
        composition.clear();
        composition_active = false;
    }

    void TextEdit::on_text_composition(
        const TextCompositionEvent& event) noexcept {
#ifdef _WIN32
        if (impl_->cancelling_native_preedit) {
            return;
        }
#endif
        if (event.phase == TextCompositionPhase::CANCEL) {
            if (impl_->composition_active || !impl_->composition.empty()) {
                impl_->composition.clear();
                impl_->composition_active = false;
                impl_->refresh();
            }
            return;
        }
        if (!valid_utf8(event.text)) {
            return;
        }
        if (event.phase == TextCompositionPhase::UPDATE) {
            try {
                impl_->composition = event.text;
                impl_->composition_active = true;
            } catch (...) {
                return;
            }
            impl_->refresh();
            return;
        }

        Impl::EditNotification notification;
        const auto start = impl_->value_byte_offset(impl_->selection_start);
        const auto end = impl_->value_byte_offset(impl_->selection_end);
        const auto caret =
            impl_->selection_start + code_point_count(event.text);
        impl_->replace_local_text(start, end, event.text, caret, notification);
        impl_->notify_text_edited(notification);
    }

    void TextEdit::on_cancel_interaction() noexcept {
#ifdef VIEW_FERRY_X11
        ++impl_->edit_generation;
#endif
        if (impl_->composition_active || !impl_->composition.empty()) {
            impl_->composition.clear();
            impl_->composition_active = false;
            impl_->refresh();
        }
    }
}  // namespace view_ferry

// SPDX-License-Identifier: Apache-2.0

#include <condition_variable>
#include <mutex>
#include <new>
#include <thread>
#include <view_ferry/dialog.hpp>
#include <view_ferry/main_windows.hpp>

namespace view_ferry {
    struct Dialog::Impl {
        mutable std::mutex mutex;
        std::condition_variable closed;
        MainWindows* owner = nullptr;
        DialogMode mode = DialogMode::MODELESS;
        DialogState state = DialogState::EMPTY;
        DialogResult value;
        std::thread::id callback_thread;
        bool close_pending = false;
        bool has_result = false;
        unsigned waiters = 0;
    };

    Dialog::Dialog() noexcept : impl_(new (std::nothrow) Impl()) {}

    Dialog::~Dialog() noexcept {
        if (impl_) {
            DialogResult value;
            bool should_close = false;
            {
                std::lock_guard<std::mutex> lock(impl_->mutex);
                should_close = impl_->state == DialogState::OPEN ||
                               impl_->state == DialogState::OPENING;
            }
            if (should_close) {
                close(value);
            }
            delete impl_;
        }
    }

    ErrorCode Dialog::construct(MainWindows& owner, DialogMode mode) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        if (mode != DialogMode::MODAL && mode != DialogMode::MODELESS) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        if (owner.state() != MainWindowsState::READY) {
            return ErrorCode::INVALID_STATE;
        }
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->waiters != 0 || (impl_->state != DialogState::EMPTY &&
                                    impl_->state != DialogState::CLOSED &&
                                    impl_->state != DialogState::FAILED)) {
            return ErrorCode::INVALID_STATE;
        }
        impl_->owner = &owner;
        impl_->mode = mode;
        impl_->state = DialogState::EMPTY;
        impl_->value = {};
        impl_->close_pending = false;
        impl_->has_result = false;
        return ErrorCode::SUCCESS;
    }

    ErrorCode Dialog::open() noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        DialogMode mode;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (impl_->state == DialogState::OPEN) return ErrorCode::SUCCESS;
            if (!impl_->owner || impl_->state != DialogState::EMPTY) {
                return ErrorCode::INVALID_STATE;
            }
            mode = impl_->mode;
            if (mode == DialogMode::MODAL && impl_->owner->is_on_ui_thread()) {
                return ErrorCode::SELF_JOIN;
            }
            impl_->callback_thread = std::this_thread::get_id();
            impl_->state = DialogState::OPENING;
            if (mode == DialogMode::MODAL) {
                // Reserve the current lifetime until the blocking open returns.
                ++impl_->waiters;
            }
        }
        const auto opened = on_open();
        bool close_pending = false;
        DialogResult result;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (opened != ErrorCode::SUCCESS) {
                if (mode == DialogMode::MODAL) {
                    --impl_->waiters;
                }
                impl_->state = DialogState::FAILED;
                impl_->callback_thread = {};
                impl_->closed.notify_all();
                return opened;
            }
            close_pending = impl_->close_pending;
            if (close_pending) {
                result = impl_->value;
                impl_->has_result = true;
                impl_->state = DialogState::CLOSING;
            } else {
                impl_->callback_thread = {};
                impl_->state = DialogState::OPEN;
            }
        }
        if (close_pending) {
            finish_close(result);
        }
        if (mode == DialogMode::MODELESS) {
            return ErrorCode::SUCCESS;
        }
        const auto joined = join();
        std::lock_guard<std::mutex> lock(impl_->mutex);
        --impl_->waiters;
        return joined;
    }

    ErrorCode Dialog::close(const DialogResult& result) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (impl_->state == DialogState::OPENING && !impl_->close_pending) {
                impl_->close_pending = true;
                impl_->value = result;
                return ErrorCode::SUCCESS;
            }
            if (impl_->state != DialogState::OPEN) {
                return ErrorCode::INVALID_STATE;
            }
            impl_->state = DialogState::CLOSING;
            impl_->value = result;
            impl_->has_result = true;
            impl_->callback_thread = std::this_thread::get_id();
        }
        finish_close(result);
        return ErrorCode::SUCCESS;
    }

    void Dialog::finish_close(const DialogResult& result) noexcept {
        on_close(result);
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->callback_thread = {};
            impl_->state = DialogState::CLOSED;
        }
        impl_->closed.notify_all();
    }

    ErrorCode Dialog::join() noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        std::unique_lock<std::mutex> lock(impl_->mutex);
        if (impl_->state == DialogState::EMPTY ||
            impl_->state == DialogState::FAILED) return ErrorCode::INVALID_STATE;
        if (impl_->state == DialogState::CLOSED) {
            return ErrorCode::SUCCESS;
        }
        if (impl_->callback_thread == std::this_thread::get_id() ||
            (impl_->owner && impl_->owner->is_on_ui_thread())) {
            return ErrorCode::SELF_JOIN;
        }
        ++impl_->waiters;
        impl_->closed.wait(lock, [this] {
            return impl_->state == DialogState::CLOSED ||
                   impl_->state == DialogState::FAILED;
        });
        --impl_->waiters;
        return impl_->state == DialogState::CLOSED ? ErrorCode::SUCCESS
                                                   : ErrorCode::INVALID_STATE;
    }

    ErrorCode Dialog::result(DialogResult& result) const noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (!impl_->has_result) return ErrorCode::INVALID_STATE;
        result = impl_->value;
        return ErrorCode::SUCCESS;
    }

    DialogState Dialog::state() const noexcept {
        if (!impl_) return DialogState::FAILED;
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->state;
    }

    ErrorCode Dialog::on_open() noexcept { return ErrorCode::SUCCESS; }
    void Dialog::on_close(const DialogResult&) noexcept {}
}  // namespace view_ferry

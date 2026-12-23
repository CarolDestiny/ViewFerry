// SPDX-License-Identifier: Apache-2.0

#include <condition_variable>
#include <mutex>
#include <new>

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
        bool has_result = false;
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
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->state != DialogState::EMPTY &&
            impl_->state != DialogState::CLOSED &&
            impl_->state != DialogState::FAILED) {
            return ErrorCode::INVALID_STATE;
        }
        if (owner.state() != MainWindowsState::READY) {
            return ErrorCode::INVALID_STATE;
        }
        impl_->owner = &owner;
        impl_->mode = mode;
        impl_->state = DialogState::EMPTY;
        impl_->value = {};
        impl_->has_result = false;
        return ErrorCode::SUCCESS;
    }

    ErrorCode Dialog::open() noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        DialogMode mode;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (!impl_->owner || impl_->state == DialogState::CLOSED ||
                impl_->state == DialogState::FAILED) {
                return ErrorCode::INVALID_STATE;
            }
            if (impl_->state == DialogState::OPEN) return ErrorCode::SUCCESS;
            impl_->state = DialogState::OPENING;
            mode = impl_->mode;
        }
        const auto opened = on_open();
        if (opened != ErrorCode::SUCCESS) {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->state = DialogState::FAILED;
            impl_->closed.notify_all();
            return opened;
        }
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->state = DialogState::OPEN;
        }
        return mode == DialogMode::MODAL ? join() : ErrorCode::SUCCESS;
    }

    ErrorCode Dialog::close(const DialogResult& result) noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            if (impl_->state != DialogState::OPEN &&
                impl_->state != DialogState::OPENING) {
                return ErrorCode::INVALID_STATE;
            }
            impl_->state = DialogState::CLOSING;
            impl_->value = result;
            impl_->has_result = true;
        }
        on_close(result);
        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->state = DialogState::CLOSED;
        }
        impl_->closed.notify_all();
        return ErrorCode::SUCCESS;
    }

    ErrorCode Dialog::join() noexcept {
        if (!impl_) return ErrorCode::OUT_OF_MEMORY;
        std::unique_lock<std::mutex> lock(impl_->mutex);
        if (impl_->state == DialogState::EMPTY ||
            impl_->state == DialogState::FAILED) return ErrorCode::INVALID_STATE;
        if (impl_->state == DialogState::OPENING ||
            impl_->state == DialogState::OPEN) {
            impl_->closed.wait(lock, [this] {
                return impl_->state == DialogState::CLOSED ||
                       impl_->state == DialogState::FAILED;
            });
        }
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

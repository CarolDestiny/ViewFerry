// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_DIALOG_HPP_
#define VIEW_FERRY_DIALOG_HPP_

#include <view_ferry/error.hpp>

namespace view_ferry {
    class MainWindows;
    enum class DialogMode;
    enum class DialogState;
    struct DialogResult;
    class Dialog;
}  // namespace view_ferry

enum class view_ferry::DialogMode {
    MODELESS,
    MODAL,
};

enum class view_ferry::DialogState {
    EMPTY,
    OPENING,
    OPEN,
    CLOSING,
    CLOSED,
    FAILED,
};

struct view_ferry::DialogResult {
    int code = 0;
    bool accepted = false;
};

class view_ferry::Dialog {
public:
    Dialog() noexcept;
    virtual ~Dialog() noexcept;

    Dialog(const Dialog&) = delete;
    Dialog& operator=(const Dialog&) = delete;
    Dialog(Dialog&&) = delete;
    Dialog& operator=(Dialog&&) = delete;

    ErrorCode construct(MainWindows& owner, DialogMode mode) noexcept;
    ErrorCode open() noexcept;
    ErrorCode close(const DialogResult& result) noexcept;
    ErrorCode join() noexcept;
    ErrorCode result(DialogResult& result) const noexcept;
    DialogState state() const noexcept;

protected:
    virtual ErrorCode on_open() noexcept;
    virtual void on_close(const DialogResult& result) noexcept;

private:
    struct Impl;
    void finish_close(const DialogResult& result) noexcept;
    Impl* impl_;
};

#endif  // VIEW_FERRY_DIALOG_HPP_

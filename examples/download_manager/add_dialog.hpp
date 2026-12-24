// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_ADD_DIALOG_HPP_
#define VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_ADD_DIALOG_HPP_

#include <memory>
#include <view_ferry/dialog.hpp>
#include <view_ferry/theme.hpp>

namespace downloads {
    struct Options;
    class Queue;

    // The application thread owns the dialog and polls finished().
    // The queue must outlive this dialog and its UI thread.
    class AddDialog final : public view_ferry::Dialog {
    public:
        explicit AddDialog(Queue& queue) noexcept;
        ~AddDialog() noexcept override;

        bool show_form(view_ferry::MainWindows& owner,
                       const view_ferry::Theme& theme, const Options& defaults,
                       bool hidden = false) noexcept;
        // True after the form window has closed and its UI thread has joined.
        bool finished() noexcept;
        unsigned added_id() const noexcept;
        bool smoke() noexcept;

    protected:
        void on_close(const view_ferry::DialogResult&) noexcept override;

    private:
        friend bool smoke_popup_close();
        bool focus_mirror_for_smoke() noexcept;

        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
}  // namespace downloads

#endif  // VIEW_FERRY_EXAMPLES_DOWNLOAD_MANAGER_ADD_DIALOG_HPP_

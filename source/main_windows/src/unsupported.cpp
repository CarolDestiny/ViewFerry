// SPDX-License-Identifier: Apache-2.0

#include <view_ferry/main_windows.hpp>

namespace view_ferry {
    MainWindows::MainWindows() noexcept : impl_(nullptr) {}
    MainWindows::~MainWindows() noexcept = default;
    ErrorCode MainWindows::construct() noexcept {
        return ErrorCode::WINDOW_CREATION_FAILED;
    }
    ErrorCode MainWindows::destruct() noexcept { return ErrorCode::SUCCESS; }
    ErrorCode MainWindows::attach(Control&) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::attach(Control&, Control&) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::detach(Control&) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::set_layout(Control&,
                                      const LayoutConstraints&) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::clear_layout(Control&) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::relayout() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::set_theme(const Theme&) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::theme(Theme&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::show() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::show_inactive() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::hide() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::is_visible(bool&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::set_title(const std::string&) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::title(std::string&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::set_position(int, int) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::position(int&, int&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::set_size(unsigned int, unsigned int) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }

    ErrorCode MainWindows::size(unsigned int&, unsigned int&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::close() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::wait_closed() const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::join() noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::observation_snapshot(
        ObservationSnapshot&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::observation_subscribe(
        ObservationSnapshot&, ObservationRevision&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::observation_changes(
        ObservationRevision, std::vector<ObservationChange>&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::observation_page(
        ObservationCursor, std::size_t, ObservationPage&,
        ObservationRevision) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::observation_prepare(
        const ObservationSessionHello&, const ObservationSessionAccessPolicy&,
        ObservationTransportBatch&,
        ObservationSessionDecisionResult&) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::observation_prepare_page(
        const ObservationSessionHello&, const ObservationSessionAccessPolicy&,
        ObservationTransportPage&, ObservationRevision) const noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    ErrorCode MainWindows::interact(const InteractionAccess&,
                                    const InteractionRequest&,
                                    InteractionResult&) noexcept {
        return ErrorCode::NOT_CONSTRUCTED;
    }
    MainWindowsState MainWindows::state() const noexcept {
        return MainWindowsState::EMPTY;
    }
    bool MainWindows::is_on_ui_thread() const noexcept { return false; }
}  // namespace view_ferry

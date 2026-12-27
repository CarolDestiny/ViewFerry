// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_MAIN_WINDOWS_HPP_
#define VIEW_FERRY_MAIN_WINDOWS_HPP_

#include <cstddef>
#include <string>
#include <vector>
#include <view_ferry/control.hpp>
#include <view_ferry/error.hpp>
#include <view_ferry/layout.hpp>
#include <view_ferry/observation.hpp>
#include <view_ferry/observation_interaction.hpp>

#ifdef _WIN32
struct ID2D1Factory;
#endif

namespace view_ferry {
    enum class MainWindowsState : unsigned int;

    class MainWindows;
    class Dialog;
    struct ObservationTransportBatch;
    struct ObservationTransportPage;
}  // namespace view_ferry

enum class view_ferry::MainWindowsState : unsigned int {
    EMPTY,
    CONSTRUCTING,
    READY,
    CLOSING,
    STOPPED,
    DESTRUCTING,
    FAILED,
};

class view_ferry::MainWindows {
public:
    MainWindows() noexcept;
    ~MainWindows() noexcept;

    MainWindows(const MainWindows&) = delete;
    MainWindows& operator=(const MainWindows&) = delete;
    MainWindows(MainWindows&&) = delete;
    MainWindows& operator=(MainWindows&&) = delete;

    ErrorCode construct() noexcept;
    ErrorCode destruct() noexcept;

    ErrorCode attach(Control& control) noexcept;
    ErrorCode attach(Control& control, Control& parent) noexcept;
    ErrorCode detach(Control& control) noexcept;
    ErrorCode set_layout(Control& control,
                         const LayoutConstraints& constraints) noexcept;
    ErrorCode clear_layout(Control& control) noexcept;
    ErrorCode relayout() noexcept;

    ErrorCode set_theme(const Theme& theme) noexcept;
    ErrorCode theme(Theme& result) const noexcept;

    ErrorCode show() noexcept;
    // Request visibility without asking the system to activate this window.
    ErrorCode show_inactive() noexcept;
    ErrorCode hide() noexcept;
    ErrorCode is_visible(bool& visible) const noexcept;

    ErrorCode set_title(const std::string& title) noexcept;
    ErrorCode title(std::string& result) const noexcept;

    ErrorCode set_position(int x, int y) noexcept;
    ErrorCode position(int& x, int& y) const noexcept;
    ErrorCode set_size(unsigned int width, unsigned int height) noexcept;
    ErrorCode size(unsigned int& width, unsigned int& height) const noexcept;

    ErrorCode close() noexcept;
    ErrorCode wait_closed() const noexcept;
    ErrorCode join() noexcept;

    ErrorCode observation_snapshot(ObservationSnapshot& result) const noexcept;
    ErrorCode observation_subscribe(ObservationSnapshot& result,
                                    ObservationRevision& cursor) const noexcept;
    ErrorCode observation_changes(
        ObservationRevision after,
        std::vector<ObservationChange>& result) const noexcept;
    ErrorCode observation_page(ObservationCursor after, std::size_t limit,
                               ObservationPage& result,
                               ObservationRevision through = 0) const noexcept;
    ErrorCode observation_prepare(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept;
    ErrorCode observation_prepare_page(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportPage& result,
        ObservationRevision through = 0) const noexcept;

    // Access is supplied by the host, independently of the peer request.
    ErrorCode interact(const InteractionAccess& access,
                       const InteractionRequest& request,
                       InteractionResult& result) noexcept;

    MainWindowsState state() const noexcept;

private:
    friend class Dialog;
#ifdef _WIN32
    friend class D2D1WindowResources;
    ErrorCode construct_with_factory(ID2D1Factory* factory) noexcept;
#endif
    struct Impl;

    bool is_on_ui_thread() const noexcept;
    Impl* impl_;
};

#endif  // VIEW_FERRY_MAIN_WINDOWS_HPP_

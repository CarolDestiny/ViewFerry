// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_VIEW_HPP_
#define VIEW_FERRY_OBSERVATION_VIEW_HPP_

#include <cstddef>
#include <string>
#include <vector>
#include <view_ferry/error.hpp>
#include <view_ferry/observation.hpp>
#include <view_ferry/observation_painter.hpp>

namespace view_ferry {
    struct ObservationClick;
    class ObservationClickHandler;
    class ObservationView;
}  // namespace view_ferry

struct view_ferry::ObservationClick {
    ObservationIdentity window;
    ObservationRevision revision;
    ObservationIdentity identity;
};

// Called on the local viewer UI thread. Queue a request and return without
// doing I/O. The host must authorize the request against its current state.
class view_ferry::ObservationClickHandler {
public:
    virtual ~ObservationClickHandler() noexcept = default;
    virtual void on_click(const ObservationClick& click) noexcept = 0;
};

// A viewer and its snapshots are managed by a single caller.
class view_ferry::ObservationView {
public:
    ObservationView() noexcept;
    ~ObservationView() noexcept;

    ObservationView(const ObservationView&) = delete;
    ObservationView& operator=(const ObservationView&) = delete;
    ObservationView(ObservationView&&) = delete;
    ObservationView& operator=(ObservationView&&) = delete;

    ErrorCode construct() noexcept;
    // The handler is borrowed until the viewer has been destroyed.
    ErrorCode construct_interactive(ObservationClickHandler& handler) noexcept;
    // Register local painters after construction, before mounting controls.
    // Each painter is borrowed through destruction of this viewer.
    ErrorCode register_painter(const std::string& type,
                               ObservationPainter& painter) noexcept;
    ErrorCode available_types(std::vector<std::string>& types) const noexcept;
    ErrorCode show() noexcept;
    ErrorCode set_position(int x, int y) noexcept;
    ErrorCode set_size(unsigned int width, unsigned int height) noexcept;
    ErrorCode size(unsigned int& width, unsigned int& height) const noexcept;
    bool is_open() const noexcept;

    ErrorCode apply(const ObservationSnapshot& snapshot) noexcept;
    // Only the listed source buttons may request a click for this snapshot.
    // A subsequent apply() always restores the read-only policy.
    ErrorCode apply_interactive(
        const ObservationSnapshot& snapshot,
        const std::vector<ObservationIdentity>& click_targets) noexcept;
    static ErrorCode capabilities(std::vector<std::string>& types) noexcept;
    std::size_t placeholder_count() const noexcept;
    // These identities refer to the viewer's native control tree.
    ErrorCode rendered_snapshot(ObservationSnapshot& result) const noexcept;

private:
    ErrorCode create(ObservationClickHandler* handler) noexcept;
    ErrorCode update(const ObservationSnapshot& snapshot,
                     const std::vector<ObservationIdentity>* targets) noexcept;
    struct Impl;
    Impl* impl_;
};

#endif  // VIEW_FERRY_OBSERVATION_VIEW_HPP_

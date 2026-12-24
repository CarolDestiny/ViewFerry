// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_VIEW_HPP_
#define VIEW_FERRY_OBSERVATION_VIEW_HPP_

#include <cstddef>
#include <string>
#include <vector>
#include <view_ferry/error.hpp>
#include <view_ferry/observation.hpp>

namespace view_ferry {
    class ObservationView;
}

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
    ErrorCode show() noexcept;
    ErrorCode set_position(int x, int y) noexcept;
    ErrorCode set_size(unsigned int width, unsigned int height) noexcept;
    ErrorCode size(unsigned int& width, unsigned int& height) const noexcept;
    bool is_open() const noexcept;

    ErrorCode apply(const ObservationSnapshot& snapshot) noexcept;
    static ErrorCode capabilities(std::vector<std::string>& types) noexcept;
    std::size_t placeholder_count() const noexcept;
    // These identities refer to the viewer's native control tree.
    ErrorCode rendered_snapshot(ObservationSnapshot& result) const noexcept;

private:
    struct Impl;
    Impl* impl_;
};

#endif  // VIEW_FERRY_OBSERVATION_VIEW_HPP_

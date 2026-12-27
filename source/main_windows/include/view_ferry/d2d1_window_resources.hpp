// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_D2D1_WINDOW_RESOURCES_HPP_
#define VIEW_FERRY_D2D1_WINDOW_RESOURCES_HPP_

#ifdef _WIN32
#include <mutex>
#include <view_ferry/main_windows.hpp>

struct ID2D1Factory;

namespace view_ferry {
    class D2D1WindowResources;
}  // namespace view_ferry

// Opt in to a reusable, multithreaded factory across window lifetimes.
// Each window still owns its UI thread. Every control owns its own target.
class view_ferry::D2D1WindowResources {
public:
    D2D1WindowResources() noexcept = default;
    ~D2D1WindowResources() noexcept;

    D2D1WindowResources(const D2D1WindowResources&) = delete;
    D2D1WindowResources& operator=(const D2D1WindowResources&) = delete;
    D2D1WindowResources(D2D1WindowResources&&) = delete;
    D2D1WindowResources& operator=(D2D1WindowResources&&) = delete;

    // Use instead of MainWindows::construct(). Concurrent callers must
    // operate on distinct windows. A window can outlive this group.
    ErrorCode construct_window(MainWindows& window) noexcept;

    // Drop the group's reference. Existing windows keep their own.
    void reset() noexcept;

private:
    std::mutex mutex_;
    ID2D1Factory* factory_ = nullptr;
};
#endif  // _WIN32

#endif  // VIEW_FERRY_D2D1_WINDOW_RESOURCES_HPP_

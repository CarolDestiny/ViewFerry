// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_EXAMPLES_READ_ONLY_PROCESS_HPP_
#define VIEW_FERRY_EXAMPLES_READ_ONLY_PROCESS_HPP_

#include <cstdint>
#include <string>

namespace demo {
    class ViewerProcess {
    public:
        ViewerProcess() noexcept = default;
        ~ViewerProcess() noexcept;
        ViewerProcess(const ViewerProcess&) = delete;
        ViewerProcess& operator=(const ViewerProcess&) = delete;

        static std::uint32_t host_id() noexcept;
        bool launch(const std::string& name, bool smoke);
        bool exited(unsigned int timeout_ms = 0) const noexcept;
        bool finished() const noexcept;
        std::uint32_t id() const noexcept { return id_; }

    private:
        void* handle_ = nullptr;
        std::uint32_t id_ = 0;
    };
}  // namespace demo

#endif  // VIEW_FERRY_EXAMPLES_READ_ONLY_PROCESS_HPP_

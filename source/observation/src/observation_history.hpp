// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_HISTORY_HPP_
#define VIEW_FERRY_OBSERVATION_HISTORY_HPP_

#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <view_ferry/observation.hpp>

namespace view_ferry {
    namespace observation_detail {
        // Host-only storage. Never expose its addresses outside the host lock.
        // A revision is the entry's one-based index and the window is shared.
        class History {
        public:
            struct Entry {
                ObservationIdentity identity;
                ObservationIdentity parent;
                ObservationChangeKind kind;
                // ADD stores the type, ACTION the action, and PROPERTY the
                // exact name followed by its value. No delimiters or escaping.
                std::string text;
                std::size_t name_size;

                bool names(const std::string& name) const noexcept {
                    return name.size() == name_size &&
                           text.compare(0, name_size, name) == 0;
                }
            };

            explicit History(ObservationIdentity window) noexcept
                : window_(window) {}

            std::size_t size() const noexcept { return size_; }
            const Entry& operator[](std::size_t index) const noexcept {
                return (*blocks_[index / BLOCK_SIZE])[index % BLOCK_SIZE];
            }

            ErrorCode append(const ObservationChange& change) noexcept;
            void rollback() noexcept;
            // Expand directly into a freshly constructed local record.
            // Discard the record on error. No field aliases retained storage.
            ErrorCode expand(std::size_t index,
                             ObservationChange& result) const noexcept;
            ErrorCode copy(
                std::size_t start, std::size_t count,
                std::vector<ObservationChange>& result) const noexcept;

        private:
            static constexpr std::size_t BLOCK_SIZE = 256;
            using Block = std::vector<Entry>;

            ObservationIdentity window_;
            std::size_t size_ = 0;
            std::vector<std::unique_ptr<Block>> blocks_;
        };
    }  // namespace observation_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_HISTORY_HPP_

// SPDX-License-Identifier: Apache-2.0

#include "observation_history.hpp"

#include <limits>
#include <utility>

namespace view_ferry {
    namespace observation_detail {
        using Kind = ObservationChangeKind;

        ErrorCode History::append(const ObservationChange& change) noexcept {
            if (size_ == (std::numeric_limits<std::size_t>::max)() ||
                change.window != window_ || change.revision != size_ + 1) {
                return ErrorCode::INVALID_STATE;
            }
            try {
                Entry entry = {
                    change.identity, change.parent, change.kind, {}, 0};
                switch (entry.kind) {
                    case Kind::ADD:
                        entry.text = change.type;
                        break;
                    case Kind::REMOVE:
                        break;
                    case Kind::PROPERTY:
                        entry.name_size = change.property_name.size();
                        if (entry.name_size >
                            entry.text.max_size() -
                                change.property_value.size()) {
                            return ErrorCode::OUT_OF_MEMORY;
                        }
                        entry.text.reserve(entry.name_size +
                                           change.property_value.size());
                        entry.text.append(change.property_name);
                        entry.text.append(change.property_value);
                        break;
                    case Kind::ACTION:
                        entry.text = change.action;
                        break;
                    default:
                        return ErrorCode::INVALID_ARGUMENT;
                }
                if (size_ % BLOCK_SIZE == 0) {
                    // Small windows only pay for their actual first records.
                    // Later growth never moves a retained block's strings.
                    std::unique_ptr<Block> block(new Block);
                    if (size_) {
                        block->reserve(BLOCK_SIZE);
                    }
                    block->push_back(std::move(entry));
                    blocks_.push_back(std::move(block));
                } else {
                    blocks_.back()->push_back(std::move(entry));
                }
                ++size_;
                return ErrorCode::SUCCESS;
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
        }

        void History::rollback() noexcept {
            blocks_.back()->pop_back();
            if (blocks_.back()->empty()) {
                blocks_.pop_back();
            }
            --size_;
        }

        ErrorCode History::expand(std::size_t index,
                                  ObservationChange& result) const noexcept {
            if (index >= size_) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            const auto& entry = (*this)[index];
            result.window = window_;
            result.revision = index + 1;
            result.kind = entry.kind;
            result.identity = entry.identity;
            result.parent = entry.parent;
            try {
                switch (entry.kind) {
                    case Kind::ADD:
                        result.type = entry.text;
                        break;
                    case Kind::REMOVE:
                        break;
                    case Kind::PROPERTY:
                        result.property_name.assign(entry.text, 0,
                                                    entry.name_size);
                        result.property_value.assign(
                            entry.text, entry.name_size, std::string::npos);
                        break;
                    case Kind::ACTION:
                        result.action = entry.text;
                        break;
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            return ErrorCode::SUCCESS;
        }

        ErrorCode History::copy(
            std::size_t start, std::size_t count,
            std::vector<ObservationChange>& result) const noexcept {
            if (start > size_ || count > size_ - start) {
                return ErrorCode::INVALID_ARGUMENT;
            }
            std::vector<ObservationChange> records;
            try {
                records.reserve(count);
                for (std::size_t i = 0; i < count; ++i) {
                    records.emplace_back();
                    const auto status = expand(start + i, records.back());
                    if (status != ErrorCode::SUCCESS) {
                        return status;
                    }
                }
            } catch (...) {
                return ErrorCode::OUT_OF_MEMORY;
            }
            records.swap(result);
            return ErrorCode::SUCCESS;
        }
    }  // namespace observation_detail
}  // namespace view_ferry

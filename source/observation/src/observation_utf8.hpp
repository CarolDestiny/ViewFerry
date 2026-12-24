// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_UTF8_HPP_
#define VIEW_FERRY_OBSERVATION_UTF8_HPP_

#include <cstddef>
#include <string>

namespace view_ferry {
    namespace observation_detail {
        inline bool valid_utf8(const char* bytes, std::size_t size) noexcept {
            unsigned remaining = 0;
            unsigned low = 0x80;
            unsigned high = 0xbf;
            for (std::size_t index = 0; index != size; ++index) {
                const unsigned char byte = bytes[index];
                if (remaining) {
                    if (byte < low || byte > high) {
                        return false;
                    }
                    --remaining;
                    low = 0x80;
                    high = 0xbf;
                } else if (byte < 0x80) {
                    continue;
                } else if (byte < 0xc2 || byte > 0xf4) {
                    return false;
                } else {
                    remaining = byte < 0xe0 ? 1 : byte < 0xf0 ? 2 : 3;
                    low = byte == 0xe0 ? 0xa0 : byte == 0xf0 ? 0x90 : 0x80;
                    high = byte == 0xed ? 0x9f : byte == 0xf4 ? 0x8f : 0xbf;
                }
            }
            return remaining == 0;
        }

        inline bool valid_utf8(const std::string& text) noexcept {
            return valid_utf8(text.data(), text.size());
        }
    }  // namespace observation_detail
}  // namespace view_ferry

#endif  // VIEW_FERRY_OBSERVATION_UTF8_HPP_

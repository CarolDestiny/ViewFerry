// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TEXT_EDIT_IMPL_HPP_
#define VIEW_FERRY_TEXT_EDIT_IMPL_HPP_

#include <view_ferry/text_edit.hpp>

#include "control_backend.hpp"

struct view_ferry::TextEdit::Impl {
    struct TextRequest;
    explicit Impl(control_detail::Backend& backend) noexcept : host(backend) {}

    control_detail::Backend& host;
    std::string value;
};

#endif  // VIEW_FERRY_TEXT_EDIT_IMPL_HPP_

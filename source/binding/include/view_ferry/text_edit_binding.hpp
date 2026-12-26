// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_TEXT_EDIT_BINDING_HPP_
#define VIEW_FERRY_TEXT_EDIT_BINDING_HPP_

#include <view_ferry/binding.hpp>
#include <view_ferry/text_edit.hpp>

namespace view_ferry {
    class TextEditBindingTarget;
}  // namespace view_ferry

// An unchanged model echo must not move the caret or discard IME input.
class view_ferry::TextEditBindingTarget final
    : public view_ferry::ValueBindingTarget {
public:
    explicit TextEditBindingTarget(TextEdit& edit) noexcept : edit_(edit) {}

    ErrorCode apply_value(const ModelValue& value,
                          ModelRevision) noexcept override {
        return value.kind == ModelValueKind::TEXT
                   ? edit_.set_text_if_changed(value.text_value)
                   : ErrorCode::INVALID_ARGUMENT;
    }

private:
    TextEdit& edit_;
};

#endif  // VIEW_FERRY_TEXT_EDIT_BINDING_HPP_

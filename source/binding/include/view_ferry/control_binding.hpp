// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_CONTROL_BINDING_HPP_
#define VIEW_FERRY_CONTROL_BINDING_HPP_

#include <limits>
#include <view_ferry/binding.hpp>

namespace view_ferry {
    template <class T>
    class TextBindingTarget;
    template <class T>
    class CheckedBindingTarget;
    template <class T>
    class IntegerBindingTarget;
}  // namespace view_ferry

template <class T>
class view_ferry::TextBindingTarget final
    : public view_ferry::ValueBindingTarget {
public:
    explicit TextBindingTarget(T& control) noexcept : control_(control) {}

    ErrorCode apply_value(const ModelValue& value,
                          ModelRevision) noexcept override {
        return value.kind == ModelValueKind::TEXT
                   ? control_.set_text(value.text_value)
                   : ErrorCode::INVALID_ARGUMENT;
    }

private:
    T& control_;
};

template <class T>
class view_ferry::CheckedBindingTarget final
    : public view_ferry::ValueBindingTarget {
public:
    explicit CheckedBindingTarget(T& control) noexcept : control_(control) {}

    ErrorCode apply_value(const ModelValue& value,
                          ModelRevision) noexcept override {
        return value.kind == ModelValueKind::BOOLEAN
                   ? control_.set_checked(value.boolean_value)
                   : ErrorCode::INVALID_ARGUMENT;
    }

private:
    T& control_;
};

template <class T>
class view_ferry::IntegerBindingTarget final
    : public view_ferry::ValueBindingTarget {
public:
    explicit IntegerBindingTarget(T& control) noexcept : control_(control) {}

    ErrorCode apply_value(const ModelValue& value,
                          ModelRevision) noexcept override {
        if (value.kind != ModelValueKind::INTEGER) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        return set(value.integer_value, &T::set_value);
    }

private:
    template <class Integer>
    ErrorCode set(std::int64_t value,
                  ErrorCode (T::*setter)(Integer)) noexcept {
        using Limits = std::numeric_limits<Integer>;
        static_assert(Limits::is_integer && Limits::digits <= 63,
                      "Expected an integer setter with at most 63 value bits");
        if (value < static_cast<std::int64_t>((Limits::min)()) ||
            value > static_cast<std::int64_t>((Limits::max)())) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        return (control_.*setter)(static_cast<Integer>(value));
    }

    T& control_;
};

#endif  // VIEW_FERRY_CONTROL_BINDING_HPP_

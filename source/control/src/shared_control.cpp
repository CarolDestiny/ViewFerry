// SPDX-License-Identifier: Apache-2.0

#include <cstring>
#include <memory>
#include <utility>
#include <view_ferry/shared_control.hpp>

#include "control_backend.hpp"

namespace view_ferry {
    namespace {
        using control_detail::Backend;
        using control_detail::ExtensionRequest;
        using FieldSnapshot = std::shared_ptr<const SharedFields>;

        constexpr std::size_t MAX_NAME_BYTES = 63;
        constexpr std::size_t MAX_VALUE_BYTES = 64u * 1024u;

        bool field_name_byte(unsigned char byte) noexcept {
            return (byte >= 'a' && byte <= 'z') ||
                   (byte >= 'A' && byte <= 'Z') ||
                   (byte >= '0' && byte <= '9') || byte == '_' || byte == '.' ||
                   byte == '-';
        }

        bool field_value_utf8(const std::string& value) noexcept {
            unsigned remaining = 0;
            unsigned low = 0x80;
            unsigned high = 0xbf;
            for (const unsigned char byte : value) {
                if (remaining) {
                    if (byte < low || byte > high) {
                        return false;
                    }
                    --remaining;
                    low = 0x80;
                    high = 0xbf;
                } else if (byte >= 0xc2 && byte <= 0xf4) {
                    remaining = byte < 0xe0 ? 1 : byte < 0xf0 ? 2 : 3;
                    low = byte == 0xe0 ? 0xa0 : byte == 0xf0 ? 0x90 : 0x80;
                    high = byte == 0xed ? 0x9f : byte == 0xf4 ? 0x8f : 0xbf;
                } else if (!byte || byte >= 0x80) {
                    return false;
                }
            }
            return remaining == 0;
        }

        ErrorCode publish_field(Backend& backend, const std::string& name,
                                const std::string& value) noexcept {
            char key[sizeof(SHARED_FIELD_PREFIX) + MAX_NAME_BYTES] = {};
            constexpr auto prefix_size = sizeof(SHARED_FIELD_PREFIX) - 1;
            std::memcpy(key, SHARED_FIELD_PREFIX, prefix_size);
            std::memcpy(key + prefix_size, name.data(), name.size());
            return backend.publish_property(key, value);
        }

        struct CopyFields final : ExtensionRequest {
            CopyFields(const FieldSnapshot& current,
                       SharedFields& output) noexcept
                : current(current), output(output) {}

            ErrorCode apply() noexcept override {
                try {
                    SharedFields copy(*current);
                    output.swap(copy);
                    return ErrorCode::SUCCESS;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
            }

            const FieldSnapshot& current;
            SharedFields& output;
        };

        struct SetField final : ExtensionRequest {
            SetField(Backend& owner, FieldSnapshot& current,
                     const std::string& name, const std::string& value) noexcept
                : owner(owner), current(current), name(name), value(value) {}

            ErrorCode apply() noexcept override {
                const auto existing = current->find(name);
                if (existing != current->end() && existing->second == value) {
                    return ErrorCode::SUCCESS;
                }
                if (existing == current->end() &&
                    current->size() >= MAX_SHARED_FIELDS) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                std::shared_ptr<SharedFields> next;
                try {
                    next = std::make_shared<SharedFields>(*current);
                    (*next)[name] = value;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
                const auto result = publish_field(owner, name, value);
                if (result == ErrorCode::SUCCESS) {
                    current = std::move(next);
                    // Invalidation is best effort after the field commits.
                    (void)owner.invalidate(*this);
                }
                return result;
            }

            Backend& owner;
            FieldSnapshot& current;
            const std::string& name;
            const std::string& value;
        };
    }  // namespace

    bool valid_shared_field(const std::string& name,
                            const std::string& value) noexcept {
        if (name.empty() || name.size() > MAX_NAME_BYTES ||
            value.size() > MAX_VALUE_BYTES) {
            return false;
        }
        for (const unsigned char byte : name) {
            if (!field_name_byte(byte)) {
                return false;
            }
        }
        return field_value_utf8(value);
    }

    struct SharedControl::Impl {
        explicit Impl(FieldSnapshot initial) noexcept
            : fields(std::move(initial)) {}

        // Accessible under the detached backend lock or on the owner thread.
        FieldSnapshot fields;
    };

    SharedControl::SharedControl() noexcept : impl_(nullptr) {
        try {
            impl_ = new Impl(std::make_shared<SharedFields>());
        } catch (...) {
            // Synchronous operations report a failed state allocation.
        }
    }

    SharedControl::~SharedControl() noexcept { delete impl_; }

    ErrorCode SharedControl::fields(SharedFields& result) const noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        CopyFields request(impl_->fields, result);
        return Backend::run(Backend::get(*this), request);
    }

    ErrorCode SharedControl::set_field(const std::string& name,
                                       const std::string& value) noexcept {
        if (!valid_shared_field(name, value)) {
            return ErrorCode::INVALID_ARGUMENT;
        }
        auto* backend = Backend::get(*this);
        if (!impl_ || !backend) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        SetField request(*backend, impl_->fields, name, value);
        return Backend::run(backend, request);
    }

    ErrorCode SharedControl::on_observation_attached() noexcept {
        if (!impl_) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        auto& backend = *Backend::get(*this);
        for (const auto& field : *impl_->fields) {
            const auto result =
                publish_field(backend, field.first, field.second);
            if (result != ErrorCode::SUCCESS) {
                return result;
            }
        }
        return ErrorCode::SUCCESS;
    }

    void SharedControl::on_draw(const ControlDrawEvent& event) noexcept {
        if (!impl_) {
            on_draw_error(ErrorCode::OUT_OF_MEMORY);
            return;
        }
        // A synchronous callback request can publish a newer snapshot.
        const auto snapshot = impl_->fields;
        on_draw_shared(event, *snapshot);
    }
}  // namespace view_ferry

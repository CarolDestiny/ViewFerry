// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <cstdlib>
#include <new>
#include <thread>
#include <type_traits>
#include <view_ferry/shared_control.hpp>

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            return 1;                                                     \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INVALID = ErrorCode::INVALID_ARGUMENT;
    constexpr auto OOM = ErrorCode::OUT_OF_MEMORY;
    thread_local bool fail_allocation = false;

    struct Probe final : SharedControl {
        using SharedControl::set_field;

        void on_draw_shared(const ControlDrawEvent&,
                            const SharedFields&) noexcept override {}
    };

    static_assert(std::is_nothrow_default_constructible<Probe>::value,
                  "no exceptions during construction");
    static_assert(!std::is_copy_constructible<Probe>::value, "no copy");
    static_assert(!std::is_move_constructible<Probe>::value, "no move");
}  // namespace

// Fail one allocation on the test caller's thread.
void* operator new(std::size_t size) {
    if (fail_allocation) {
        fail_allocation = false;
        throw std::bad_alloc();
    }
    if (auto* result = std::malloc(size ? size : 1)) {
        return result;
    }
    throw std::bad_alloc();
}

void operator delete(void* pointer) noexcept { std::free(pointer); }

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size);
    } catch (...) {
        return nullptr;
    }
}

void operator delete(void* pointer, const std::nothrow_t&) noexcept {
    ::operator delete(pointer);
}

#if defined(__cpp_sized_deallocation)
void operator delete(void* pointer, std::size_t) noexcept {
    std::free(pointer);
}
#endif

int main() {
    using namespace view_ferry;
    Probe probe;
    SharedFields fields{{"previous", "output"}};
    VF_CHECK(probe.fields(fields) == OK && fields.empty());

    const std::string max_name(63, 'n');
    const std::string max_value(64u * 1024u, 'v');
    const std::string utf8 = "\xf0\x9f\x91\x8b";
    VF_CHECK(valid_shared_field(max_name, max_value));
    VF_CHECK(!valid_shared_field(std::string(64, 'n'), utf8));
    VF_CHECK(!valid_shared_field(max_name, max_value + 'v'));
    VF_CHECK(!valid_shared_field("slash/name", utf8));
    VF_CHECK(!valid_shared_field(std::string("a\0b", 3), utf8));
    VF_CHECK(!valid_shared_field("utf8", std::string("a\0b", 3)));
    VF_CHECK(!valid_shared_field("utf8", "\xc0\xaf"));
    VF_CHECK(!valid_shared_field("utf8", "\xed\xa0\x80"));
    VF_CHECK(!valid_shared_field("utf8", "\xf4\x90\x80\x80"));
    VF_CHECK(!valid_shared_field("utf8", "\xe2\x82"));
    VF_CHECK(probe.set_field("", "") == INVALID);
    VF_CHECK(probe.set_field("empty", "") == OK);
    VF_CHECK(probe.set_field("local.key-1_A", utf8) == OK);
    VF_CHECK(probe.set_field(max_name, max_value) == OK);
    VF_CHECK(probe.fields(fields) == OK && fields.size() == 3 &&
             fields.at("empty").empty() && fields.at("local.key-1_A") == utf8 &&
             fields.at(max_name) == max_value);

    const std::string next(96, 'z');
    fail_allocation = true;
    Probe unavailable;
    fail_allocation = false;
    VF_CHECK(unavailable.fields(fields) == OOM &&
             unavailable.set_field(max_name, next) == OOM &&
             fields.at(max_name) == max_value);
    fail_allocation = true;
    const auto failed = probe.set_field(max_name, next);
    fail_allocation = false;
    VF_CHECK(failed == OOM && probe.fields(fields) == OK &&
             fields.at(max_name) == max_value);
    fail_allocation = true;
    const auto unchanged = probe.set_field(max_name, max_value);
    const bool allocated = !fail_allocation;
    fail_allocation = false;
    VF_CHECK(unchanged == OK && !allocated);
    SharedFields output{{"keep", "me"}};
    fail_allocation = true;
    const auto copy_failed = probe.fields(output);
    fail_allocation = false;
    VF_CHECK(copy_failed == OOM && output.size() == 1 &&
             output.at("keep") == "me");

    Probe threaded;
    ErrorCode first = OOM;
    ErrorCode second = OOM;
    std::thread one([&] { first = threaded.set_field("one", "1"); });
    std::thread two([&] { second = threaded.set_field("two", "2"); });
    one.join();
    two.join();
    VF_CHECK(first == OK && second == OK && threaded.fields(fields) == OK &&
             fields.size() == 2 && fields.at("one") == "1" &&
             fields.at("two") == "2");

    Probe full;
    for (std::size_t index = 0; index < MAX_SHARED_FIELDS; ++index) {
        VF_CHECK(full.set_field(std::to_string(index), "") == OK);
    }
    VF_CHECK(full.set_field("overflow", "") == INVALID &&
             full.set_field("0", "updated") == OK &&
             full.fields(fields) == OK && fields.size() == MAX_SHARED_FIELDS &&
             fields.at("0") == "updated");
    return 0;
}

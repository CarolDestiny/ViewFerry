// SPDX-License-Identifier: Apache-2.0

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <new>
#include <string>
#include <view_ferry/main_windows.hpp>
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
    constexpr auto OOM = ErrorCode::OUT_OF_MEMORY;

    thread_local std::size_t fail_size = 0;
    thread_local std::size_t largest_allocation = 0;
    thread_local bool measure_allocation = false;
    std::atomic<unsigned> faults{0};

    std::size_t conversion_allocation(const char* chars) {
        // Discover the allocation used by this standard library's conversion.
        // Some implementations round the string capacity up.
        largest_allocation = 0;
        measure_allocation = true;
        const std::string copy(chars);
        measure_allocation = false;
        return copy.empty() ? 0 : largest_allocation;
    }

    struct Probe final : SharedControl {
        using SharedControl::set_field;

        const std::string type = std::string(137, 't');
        const std::string key = std::string(63, 'p');
        const std::string property = SHARED_FIELD_PREFIX + key;
        const std::string updated = "new";
        const std::size_t type_allocation = conversion_allocation(type.c_str());
        const std::size_t property_allocation =
            conversion_allocation(property.c_str());
        mutable std::atomic<bool> fail_type{false};
        std::atomic<bool> fail_property{false};

        bool wait_for_failed_update() {
            std::unique_lock<std::mutex> lock(mutex_);
            return completed_.wait_for(lock, std::chrono::seconds(5), [this] {
                return done_;
            }) && outcome_ == OOM;
        }

    private:
        const char* on_observation_type() const noexcept override {
            if (fail_type.exchange(false)) {
                fail_size = type_allocation;
            }
            return type.c_str();
        }

        void on_draw_shared(const ControlDrawEvent&,
                            const SharedFields&) noexcept override {
            if (!fail_property.exchange(false)) {
                return;
            }
            fail_size = property_allocation;
            const auto outcome = set_field(key, updated);
            fail_size = 0;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                outcome_ = outcome;
                done_ = true;
            }
            completed_.notify_one();
        }

        std::mutex mutex_;
        std::condition_variable completed_;
        ErrorCode outcome_ = ErrorCode::INVALID_STATE;
        bool done_ = false;
    };
}  // namespace

void* operator new(std::size_t size) {
    if (measure_allocation && size > largest_allocation) {
        largest_allocation = size;
    }
    if (fail_size && size == fail_size) {
        fail_size = 0;
        ++faults;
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
    Probe probe;
    MainWindows window;
    VF_CHECK(probe.type_allocation && probe.property_allocation &&
             probe.property_allocation !=
                 conversion_allocation(probe.key.c_str()));
    VF_CHECK(probe.set_size({128, 48}) == OK &&
             probe.set_field(probe.key, "old") == OK &&
             window.construct() == OK);

    probe.fail_type = true;
    VF_CHECK(window.attach(probe) == OOM && faults == 1);
    bool attached = true;
    ObservationSnapshot snapshot;
    VF_CHECK(probe.is_attached(attached) == OK && !attached &&
             window.observation_snapshot(snapshot) == OK &&
             snapshot.controls.empty() && snapshot.revision == 0);
    VF_CHECK(window.attach(probe) == OK &&
             window.observation_snapshot(snapshot) == OK &&
             snapshot.controls.size() == 1 &&
             snapshot.controls.front().type == probe.type);
    const auto revision = snapshot.revision;

    probe.fail_property = true;
    VF_CHECK(window.show() == OK && probe.invalidate() == OK &&
             probe.wait_for_failed_update() && faults == 2);
    SharedFields fields;
    VF_CHECK(probe.fields(fields) == OK && fields.size() == 1 &&
             fields.at(probe.key) == "old" &&
             window.observation_snapshot(snapshot) == OK &&
             snapshot.revision == revision &&
             snapshot.controls.front().properties.back().name ==
                 probe.property &&
             snapshot.controls.front().properties.back().value == "old");

    VF_CHECK(probe.set_field(probe.key, probe.updated) == OK &&
             window.observation_snapshot(snapshot) == OK &&
             snapshot.revision == revision + 1 &&
             snapshot.controls.front().properties.back().value == "new" &&
             window.destruct() == OK);
    return 0;
}

// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

// Windows types used by psapi.h come from windows.h.
#include <psapi.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <thread>
#include <vector>
#include <view_ferry/main_windows.hpp>
#include <view_ferry/progress_bar.hpp>

namespace {
    using view_ferry::ErrorCode;
    using view_ferry::MainWindows;
    using view_ferry::ObservationChange;
    using view_ferry::ObservationChangeKind;
    using view_ferry::ObservationIdentity;
    using view_ferry::ObservationRevision;
    using view_ferry::ObservationSnapshot;
    using view_ferry::ProgressBar;

    constexpr unsigned int LIFETIMES = 2;
    constexpr unsigned int WRITES = 200000;
    constexpr unsigned int POLL_INTERVAL = 1000;
    constexpr unsigned int SAMPLE_INTERVAL = 25000;
    constexpr unsigned int BATCH_PERIOD_MS = 100;
    constexpr unsigned int IDLE_PERIOD_MS = 5000;
    constexpr SIZE_T PRIVATE_BUDGET = 256 * 1024 * 1024;
    constexpr unsigned int VALUES = 101;

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::exit(EXIT_FAILURE);                                      \
        }                                                                 \
    } while (false)

    class InputDesktop {
    public:
        InputDesktop() noexcept
            : handle_(OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS)) {}

        ~InputDesktop() noexcept {
            if (handle_) {
                CloseDesktop(handle_);
            }
        }

        InputDesktop(const InputDesktop&) = delete;
        InputDesktop& operator=(const InputDesktop&) = delete;

        HDESK get() const noexcept { return handle_; }

    private:
        HDESK handle_;
    };

    void require_isolated_desktop() noexcept {
        const InputDesktop input;
        wchar_t current_name[256] = {};
        wchar_t input_name[256] = {};
        DWORD needed = 0;
        VF_CHECK(input.get());
        VF_CHECK(GetUserObjectInformationW(
            GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, current_name,
            sizeof(current_name), &needed));
        VF_CHECK(GetUserObjectInformationW(input.get(), UOI_NAME, input_name,
                                           sizeof(input_name), &needed));
        VF_CHECK(current_name[0] && input_name[0] &&
                 _wcsicmp(current_name, input_name) != 0);
    }

    PROCESS_MEMORY_COUNTERS_EX memory_counters() noexcept {
        PROCESS_MEMORY_COUNTERS_EX counters{};
        counters.cb = sizeof(counters);
        VF_CHECK(GetProcessMemoryInfo(
            GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
            counters.cb));
        VF_CHECK(counters.PrivateUsage <= PRIVATE_BUDGET);
        return counters;
    }

    struct Series {
        unsigned int lifetime;
        ULONGLONG start;

        void sample(const char* stage, unsigned int writes,
                    ObservationRevision revision) const noexcept {
            const auto counters = memory_counters();
            std::printf(
                "%u,%s,%llu,%u,%llu,%llu,%llu\n", lifetime, stage,
                GetTickCount64() - start, writes, revision,
                static_cast<unsigned long long>(counters.PrivateUsage),
                static_cast<unsigned long long>(counters.WorkingSetSize));
        }
    };

    void verify(const ObservationSnapshot& baseline,
                unsigned int previous_writes, unsigned int writes,
                const std::vector<ObservationChange>& changes) noexcept {
        const auto after = baseline.revision + previous_writes;
        VF_CHECK(changes.size() == writes - previous_writes);
        for (std::size_t index = 0; index < changes.size(); ++index) {
            const auto& change = changes[index];
            char expected[4] = {};
            std::snprintf(expected, sizeof(expected), "%u",
                          static_cast<unsigned int>(
                              (previous_writes + index + 1) % VALUES));
            VF_CHECK(change.window == baseline.window);
            VF_CHECK(change.revision == after + index + 1);
            VF_CHECK(change.kind == ObservationChangeKind::PROPERTY);
            VF_CHECK(change.identity == baseline.controls.front().identity);
            VF_CHECK(change.property_name == "value");
            VF_CHECK(change.property_value == expected);
        }
    }

    void read_and_verify(const MainWindows& window,
                         const ObservationSnapshot& baseline,
                         unsigned int previous_writes, unsigned int writes,
                         std::vector<ObservationChange>& changes) noexcept {
        VF_CHECK(window.observation_changes(baseline.revision + previous_writes,
                                            changes) == ErrorCode::SUCCESS);
        verify(baseline, previous_writes, writes, changes);
    }

    void run_lifetime(MainWindows& window, const Series& series, bool poll,
                      ObservationIdentity& previous_window,
                      ObservationRevision& initial_revision) noexcept {
        ProgressBar progress;
        series.sample("before_construct", 0, 0);
        VF_CHECK(window.construct() == ErrorCode::SUCCESS);
        VF_CHECK(window.attach(progress) == ErrorCode::SUCCESS);

        ObservationSnapshot baseline;
        if (poll) {
            ObservationRevision cursor = 0;
            VF_CHECK(window.observation_subscribe(baseline, cursor) ==
                     ErrorCode::SUCCESS);
            VF_CHECK(cursor == baseline.revision);
        } else {
            VF_CHECK(window.observation_snapshot(baseline) ==
                     ErrorCode::SUCCESS);
        }
        VF_CHECK(baseline.controls.size() == 1);
        VF_CHECK(baseline.window != previous_window && baseline.window != 0);
        VF_CHECK(baseline.revision != 0);
        if (previous_window != 0) {
            VF_CHECK(baseline.revision == initial_revision);
        }
        previous_window = baseline.window;
        initial_revision = baseline.revision;
        series.sample("attached", 0, baseline.revision);

        const auto write_start = std::chrono::steady_clock::now();
        unsigned int verified = 0;
        for (unsigned int writes = 1; writes <= WRITES; ++writes) {
            VF_CHECK(progress.set_value(writes % VALUES) == ErrorCode::SUCCESS);
            if (writes % POLL_INTERVAL == 0) {
                std::this_thread::sleep_until(
                    write_start +
                    std::chrono::milliseconds(BATCH_PERIOD_MS *
                                              (writes / POLL_INTERVAL)));
            }
            if (poll && writes % POLL_INTERVAL == 0) {
                std::vector<ObservationChange> changes;
                read_and_verify(window, baseline, verified, writes, changes);
                verified = writes;
            }
            if (writes % SAMPLE_INTERVAL == 0) {
                // In unread mode the revision is inferred until verified below.
                series.sample("writing", writes, baseline.revision + writes);
            }
        }
        VF_CHECK(!poll || verified == WRITES);
        std::this_thread::sleep_for(std::chrono::milliseconds(IDLE_PERIOD_MS));
        series.sample("idle", WRITES, baseline.revision + WRITES);

        // Read from the original baseline even after all of the polling reads.
        // The memory sample covers the full client-side copy while it is alive.
        {
            std::vector<ObservationChange> changes;
            read_and_verify(window, baseline, 0, WRITES, changes);
            series.sample("full_copy", WRITES, changes.back().revision);
        }
        ObservationSnapshot current;
        VF_CHECK(window.observation_snapshot(current) == ErrorCode::SUCCESS);
        VF_CHECK(current.window == baseline.window);
        VF_CHECK(current.revision == baseline.revision + WRITES);
        series.sample("released_copy", WRITES, current.revision);

        VF_CHECK(window.close() == ErrorCode::SUCCESS);
        VF_CHECK(window.wait_closed() == ErrorCode::SUCCESS);
        series.sample("closed", WRITES, current.revision);
        VF_CHECK(window.destruct() == ErrorCode::SUCCESS);
        series.sample("destructed", WRITES, current.revision);
    }

#if defined(VIEW_FERRY_HISTORY_PAGE_PROBE)
    using Clock = std::chrono::steady_clock;
    using view_ferry::ObservationCursor;
    using view_ferry::ObservationPage;

    constexpr unsigned int PAGE_LIMIT = 1000;
    static_assert(WRITES % PAGE_LIMIT == 0, "The workload uses complete pages");

    long long microseconds(Clock::duration elapsed) noexcept {
        return std::chrono::duration_cast<std::chrono::microseconds>(elapsed)
            .count();
    }

    struct ReadMetrics {
        unsigned int calls = 0;
        std::size_t max_records = 0;
        std::size_t max_record_capacity = 0;
        SIZE_T max_private_bytes = 0;
        SIZE_T max_working_set_bytes = 0;
        Clock::duration api_time{};
        Clock::duration max_api_time{};

        void sample(Clock::duration elapsed,
                    const std::vector<ObservationChange>& changes) noexcept {
            const auto counters = memory_counters();
            ++calls;
            api_time += elapsed;
            max_api_time = (std::max)(max_api_time, elapsed);
            max_records = (std::max)(max_records, changes.size());
            max_record_capacity =
                (std::max)(max_record_capacity, changes.capacity());
            max_private_bytes =
                (std::max)(max_private_bytes, counters.PrivateUsage);
            max_working_set_bytes =
                (std::max)(max_working_set_bytes, counters.WorkingSetSize);
        }
    };

    void read_full(const MainWindows& window,
                   const ObservationSnapshot& baseline,
                   ReadMetrics& metrics) noexcept {
        std::vector<ObservationChange> changes;
        const auto start = Clock::now();
        const auto error =
            window.observation_changes(baseline.revision, changes);
        const auto elapsed = Clock::now() - start;
        VF_CHECK(error == ErrorCode::SUCCESS);
        metrics.sample(elapsed, changes);
        verify(baseline, 0, WRITES, changes);
    }

    void read_pages(const MainWindows& window,
                    const ObservationSnapshot& baseline,
                    ReadMetrics& metrics) noexcept {
        ObservationCursor cursor{};
        cursor.window = baseline.window;
        cursor.revision = baseline.revision;
        ObservationRevision through = 0;
        for (unsigned int verified = 0; verified < WRITES;
             verified += PAGE_LIMIT) {
            ObservationPage page;
            const auto start = Clock::now();
            const auto error =
                window.observation_page(cursor, PAGE_LIMIT, page, through);
            const auto elapsed = Clock::now() - start;
            VF_CHECK(error == ErrorCode::SUCCESS);
            metrics.sample(elapsed, page.changes);
            if (through == 0) {
                through = page.through;
            }
            const auto total = verified + PAGE_LIMIT;
            VF_CHECK(through == baseline.revision + WRITES &&
                     page.through == through);
            VF_CHECK(page.next.window == baseline.window);
            VF_CHECK(page.next.revision == baseline.revision + total);
            VF_CHECK(page.has_more() == (total < WRITES));
            verify(baseline, verified, total, page.changes);
            cursor = page.next;
        }
    }

    int run_read_comparison(const std::string& mode) noexcept {
        ProgressBar progress;
        MainWindows window;
        VF_CHECK(window.construct() == ErrorCode::SUCCESS);
        VF_CHECK(window.attach(progress) == ErrorCode::SUCCESS);
        ObservationSnapshot baseline;
        VF_CHECK(window.observation_snapshot(baseline) == ErrorCode::SUCCESS);
        VF_CHECK(baseline.window != 0 && baseline.controls.size() == 1);

        const auto write_start = Clock::now();
        for (unsigned int write = 1; write <= WRITES; ++write) {
            VF_CHECK(progress.set_value(write % VALUES) == ErrorCode::SUCCESS);
        }
        const auto write_time = Clock::now() - write_start;
        const auto before = memory_counters();
        ReadMetrics metrics;
        const auto read_start = Clock::now();
        if (mode == "paged") {
            read_pages(window, baseline, metrics);
        } else {
            read_full(window, baseline, metrics);
        }
        const auto read_time = Clock::now() - read_start;
        const auto after = memory_counters();
        ObservationSnapshot current;
        VF_CHECK(window.observation_snapshot(current) == ErrorCode::SUCCESS);
        VF_CHECK(current.window == baseline.window);
        VF_CHECK(current.revision == baseline.revision + WRITES);
        VF_CHECK(window.close() == ErrorCode::SUCCESS);
        VF_CHECK(window.wait_closed() == ErrorCode::SUCCESS);
        VF_CHECK(window.destruct() == ErrorCode::SUCCESS);

        std::printf(
            "mode=%s writes=%u baseline_revision=%llu end_revision=%llu "
            "change_size=%zu calls=%u largest_result=%zu "
            "largest_capacity=%zu\n",
            mode.c_str(), WRITES, baseline.revision, current.revision,
            sizeof(ObservationChange), metrics.calls, metrics.max_records,
            metrics.max_record_capacity);
        std::printf(
            "write_us=%lld api_total_us=%lld api_max_us=%lld "
            "read_with_verify_and_sampling_us=%lld\n",
            microseconds(write_time), microseconds(metrics.api_time),
            microseconds(metrics.max_api_time), microseconds(read_time));
        std::printf(
            "private_before_bytes=%llu private_result_max_bytes=%llu "
            "private_growth_bytes=%lld private_released_bytes=%llu\n",
            static_cast<unsigned long long>(before.PrivateUsage),
            static_cast<unsigned long long>(metrics.max_private_bytes),
            static_cast<long long>(metrics.max_private_bytes) -
                static_cast<long long>(before.PrivateUsage),
            static_cast<unsigned long long>(after.PrivateUsage));
        std::printf(
            "working_set_before_bytes=%llu working_set_result_max_bytes=%llu "
            "working_set_released_bytes=%llu\n",
            static_cast<unsigned long long>(before.WorkingSetSize),
            static_cast<unsigned long long>(metrics.max_working_set_bytes),
            static_cast<unsigned long long>(after.WorkingSetSize));
        std::puts("verified");
        return EXIT_SUCCESS;
    }
#endif
}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    require_isolated_desktop();
    VF_CHECK(argc == 2);
    const std::string mode = argv[1];
#if defined(VIEW_FERRY_HISTORY_PAGE_PROBE)
    if (mode == "full" || mode == "paged") {
        return run_read_comparison(mode);
    }
#endif
    VF_CHECK(mode == "unread" || mode == "polling");
    const bool poll = mode == "polling";
    std::printf("mode=%s writes_per_lifetime=%u change_size=%zu\n",
                mode.c_str(), WRITES, sizeof(ObservationChange));
    std::puts(
        "lifetime,stage,elapsed_ms,writes,revision,private_bytes,working_set_"
        "bytes");
    MainWindows window;
    ObservationIdentity previous_window = 0;
    ObservationRevision initial_revision = 0;
    for (unsigned int lifetime = 1; lifetime <= LIFETIMES; ++lifetime) {
        run_lifetime(window, {lifetime, GetTickCount64()}, poll,
                     previous_window, initial_revision);
    }
    std::puts("verified");
    return EXIT_SUCCESS;
}

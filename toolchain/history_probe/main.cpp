// SPDX-License-Identifier: Apache-2.0

#include <windows.h>

// Windows types used by psapi.h come from windows.h.
#include <psapi.h>

#include <chrono>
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

    struct Series {
        unsigned int lifetime;
        ULONGLONG start;

        void sample(const char* stage, unsigned int writes,
                    ObservationRevision revision) const noexcept {
            PROCESS_MEMORY_COUNTERS_EX counters{};
            counters.cb = sizeof(counters);
            VF_CHECK(GetProcessMemoryInfo(
                GetCurrentProcess(),
                reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                counters.cb));
            std::printf(
                "%u,%s,%llu,%u,%llu,%llu,%llu\n", lifetime, stage,
                GetTickCount64() - start, writes, revision,
                static_cast<unsigned long long>(counters.PrivateUsage),
                static_cast<unsigned long long>(counters.WorkingSetSize));
            VF_CHECK(counters.PrivateUsage <= PRIVATE_BUDGET);
        }
    };

    void read_and_verify(const MainWindows& window,
                         const ObservationSnapshot& baseline,
                         unsigned int previous_writes, unsigned int writes,
                         std::vector<ObservationChange>& changes) noexcept {
        const auto after = baseline.revision + previous_writes;
        VF_CHECK(window.observation_changes(after, changes) ==
                 ErrorCode::SUCCESS);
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
}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    require_isolated_desktop();
    VF_CHECK(argc == 2);
    const std::string mode = argv[1];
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

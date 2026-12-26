// SPDX-License-Identifier: Apache-2.0

#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <view_ferry/binding.hpp>
#include <view_ferry/item_binding.hpp>
#include <view_ferry/value_model.hpp>
#ifdef _WIN32
#include <view_ferry/main_windows.hpp>
#endif

#define VF_CHECK(expression)                                              \
    do {                                                                  \
        if (!(expression)) {                                              \
            std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); \
            std::fflush(stderr);                                          \
            std::_Exit(1);                                                \
        }                                                                 \
    } while (false)

namespace {
    using namespace view_ferry;
    using Milliseconds = std::chrono::milliseconds;
    constexpr auto OK = ErrorCode::SUCCESS;
    constexpr auto INVALID = ErrorCode::INVALID_STATE;
    constexpr int BASE_WIDTH = 80;

    class Event {
    public:
        void signal() noexcept {
            std::lock_guard<std::mutex> lock(mutex_);
            ready_ = true;
            changed_.notify_all();
        }

        bool wait_for(Milliseconds timeout) noexcept {
            std::unique_lock<std::mutex> lock(mutex_);
            return changed_.wait_for(lock, timeout, [&] { return ready_; });
        }

        void wait() noexcept { VF_CHECK(wait_for(Milliseconds(4000))); }

    private:
        std::mutex mutex_;
        std::condition_variable changed_;
        bool ready_ = false;
    };

    using Delivery = std::function<void(unsigned, ModelRevision)>;

    class ValueTarget final : public ValueBindingTarget {
    public:
        explicit ValueTarget(Delivery delivery)
            : delivery_(std::move(delivery)) {}

        ErrorCode apply_value(const ModelValue& value,
                              ModelRevision revision) noexcept override {
            VF_CHECK(value.kind == ModelValueKind::INTEGER &&
                     value.integer_value >= 1 && value.integer_value <= 9);
            delivery_(static_cast<unsigned>(value.integer_value), revision);
            return OK;
        }

    private:
        Delivery delivery_;
    };

    class ItemTarget final : public ItemBindingTarget {
    public:
        explicit ItemTarget(Delivery delivery)
            : delivery_(std::move(delivery)) {}

        ErrorCode apply_items(const std::vector<ModelItem>& values,
                              ModelRevision revision) noexcept override {
            VF_CHECK(values.size() == 1);
            const auto& item = values.front();
            VF_CHECK(item.key == "row" && item.enabled &&
                     item.text.size() == 1 && item.text[0] >= '1' &&
                     item.text[0] <= '9');
            delivery_(static_cast<unsigned>(item.text[0] - '0'), revision);
            return OK;
        }

    private:
        Delivery delivery_;
    };

    struct ValueCase {
        using Model = MutableValueModel;
        using Target = ValueTarget;
        using Binding = ValueBinding;

        static void write(Model& model, unsigned value) {
            ModelValue data;
            data.kind = ModelValueKind::INTEGER;
            data.integer_value = value;
            ModelChange change;
            VF_CHECK(model.write(data, change) == OK &&
                     change.revision == value);
        }
    };

    struct ItemCase {
        using Model = MutableItemModel;
        using Target = ItemTarget;
        using Binding = ItemBinding;

        static void write(Model& model, unsigned value) {
            ModelItem item;
            item.key = "row";
            item.text = std::to_string(value);
            ModelChange change;
            const auto status = value == 1 ? model.insert(0, item, change)
                                           : model.update(0, item, change);
            VF_CHECK(status == OK && change.revision == value);
        }
    };

    template <typename Case>
    void stop_during_initial_apply() {
        typename Case::Model model;
        typename Case::Binding binding;
        Case::write(model, 1);
        VF_CHECK(binding.request_unbind() == OK && !binding.active());
        VF_CHECK(binding.request_unbind() == OK);
        unsigned cancelled_calls = 0;
        typename Case::Target cancelling(
            [&](unsigned value, ModelRevision rev) {
                ++cancelled_calls;
                VF_CHECK(value == 1 && rev == 1 && binding.active());
                // Request a second delivery before cancelling, then publish
                // again.
                Case::write(model, 2);
                VF_CHECK(binding.request_unbind() == OK && !binding.active());
                VF_CHECK(binding.request_unbind() == OK);
                Case::write(model, 3);
            });
        VF_CHECK(binding.bind(model, cancelling) == INVALID);
        VF_CHECK(!binding.active() && binding.applied_revision() == 0 &&
                 cancelled_calls == 1);
        Case::write(model, 4);
        VF_CHECK(cancelled_calls == 1);

        unsigned healthy_calls = 0;
        typename Case::Target healthy([&](unsigned value, ModelRevision rev) {
            ++healthy_calls;
            VF_CHECK(value == 4 && rev == 4);
        });
        // A cancelled initial bind cleans up without an explicit unbind().
        VF_CHECK(binding.bind(model, healthy) == OK && binding.active() &&
                 binding.applied_revision() == 4 && healthy_calls == 1);
        VF_CHECK(binding.unbind() == OK && !binding.active());
    }

    enum class Finish { LATER_UNBIND, WAIT_UNBIND, WAIT_DESTRUCTION };

    template <typename Case>
    void stop_with_delivery_in_flight(Finish finish) {
        using Binding = typename Case::Binding;
        typename Case::Model model;
        Case::write(model, 1);
        Event applying, release, requested, beginning_cleanup, cleaned;
        std::atomic<unsigned> calls{0};
        std::atomic<bool> returning_from_apply{false};
        typename Case::Target target([&](unsigned value, ModelRevision rev) {
            VF_CHECK(++calls <= 2 && value == rev && rev <= 2);
            if (rev == 2) {
                applying.signal();
                release.wait();
                returning_from_apply = true;
            }
        });
        std::unique_ptr<Binding> binding(new Binding);
        VF_CHECK(binding->bind(model, target) == OK && binding->active() &&
                 binding->applied_revision() == 1 && calls == 1);
        std::thread writer([&] { Case::write(model, 2); });
        applying.wait();

        // The in-flight callback is parked. This write only makes a delivery
        // pending, so stopping must suppress it along with all later writes.
        Case::write(model, 3);
        VF_CHECK(calls == 2);
        std::thread requester([&] {
            VF_CHECK(binding->request_unbind() == OK && !binding->active());
            VF_CHECK(binding->request_unbind() == OK &&
                     binding->applied_revision() == 1);
            requested.signal();
        });
        requested.wait();
        requester.join();
        Case::write(model, 4);
        VF_CHECK(calls == 2 && !returning_from_apply &&
                 binding->bind(model, target) == INVALID);

        if (finish == Finish::LATER_UNBIND) {
            release.signal();
            writer.join();
            VF_CHECK(calls == 2 && returning_from_apply && !binding->active() &&
                     binding->applied_revision() == 1);
            // No callback remains, but the application still owns the
            // subscription until it explicitly drains the binding.
            VF_CHECK(binding->bind(model, target) == INVALID);
            VF_CHECK(binding->unbind() == OK && binding->unbind() == OK);
        } else {
            std::thread cleanup([&] {
                beginning_cleanup.signal();
                if (finish == Finish::WAIT_DESTRUCTION) {
                    binding.reset();
                } else {
                    VF_CHECK(binding->unbind() == OK);
                }
                VF_CHECK(returning_from_apply);
                cleaned.signal();
            });
            beginning_cleanup.wait();
            // The callback cannot complete until its gate opens.
            VF_CHECK(!cleaned.wait_for(Milliseconds(80)));
            release.signal();
            cleaned.wait();
            cleanup.join();
            writer.join();
        }
        VF_CHECK(calls == 2);
        Case::write(model, 5);
        VF_CHECK(calls == 2);

        if (binding) {
            unsigned rebound = 0;
            typename Case::Target fresh([&](unsigned value, ModelRevision rev) {
                ++rebound;
                VF_CHECK(value == 5 && rev == 5);
            });
            VF_CHECK(!binding->active() && binding->applied_revision() == 1);
            VF_CHECK(binding->bind(model, fresh) == OK && binding->active() &&
                     binding->applied_revision() == 5 && rebound == 1);
            VF_CHECK(binding->unbind() == OK && !binding->active());
        }
    }

    template <typename Case>
    void portable() {
        stop_during_initial_apply<Case>();
        stop_with_delivery_in_flight<Case>(Finish::LATER_UNBIND);
        stop_with_delivery_in_flight<Case>(Finish::WAIT_UNBIND);
        stop_with_delivery_in_flight<Case>(Finish::WAIT_DESTRUCTION);
    }

#ifdef _WIN32
    template <class Binding>
    class StopDuringResize final : public Control {
    public:
        explicit StopDuringResize(Binding& binding) noexcept
            : binding_(binding) {}

        Event resizing, allow_stop, stopped, allow_finish;
        std::atomic<bool> arm{false};
        std::atomic<DWORD> writer_thread{0};
        DWORD ui_thread = 0;

    protected:
        ErrorCode on_create() noexcept override {
            ui_thread = GetCurrentThreadId();
            return OK;
        }

        ErrorCode on_layout() noexcept override {
            if (!arm.load()) {
                return OK;
            }
            ControlSize current = {};
            VF_CHECK(size(current) == OK);
            if (current.width != BASE_WIDTH + 2 || !arm.exchange(false)) {
                return OK;
            }
            VF_CHECK(GetCurrentThreadId() == ui_thread &&
                     writer_thread != ui_thread && writer_thread != 0);
            // This runs inside the worker's synchronous set_size() request
            // while the worker is still in the binding target's callback.
            resizing.signal();
            allow_stop.wait();
            VF_CHECK(binding_.active() && binding_.applied_revision() == 1);
            VF_CHECK(binding_.request_unbind() == OK && !binding_.active() &&
                     binding_.applied_revision() == 1);
            stopped.signal();
            allow_finish.wait();
            return OK;
        }

    private:
        Binding& binding_;
    };

    template <typename Case>
    void window_case() {
        typename Case::Model model;
        typename Case::Binding binding;
        StopDuringResize<typename Case::Binding> control(binding);
        MainWindows window;
        Case::write(model, 1);
        VF_CHECK(window.construct() == OK && window.attach(control) == OK &&
                 window.show() == OK);

        std::atomic<unsigned> calls{0};
        std::atomic<bool> setter_returned{false};
        typename Case::Target target([&](unsigned value, ModelRevision rev) {
            VF_CHECK(++calls <= 2 && value == rev && rev <= 2);
            if (rev == 2) {
                VF_CHECK(GetCurrentThreadId() == control.writer_thread &&
                         GetCurrentThreadId() != control.ui_thread);
            }
            VF_CHECK(control.set_size(
                         {BASE_WIDTH + static_cast<int>(value), 30}) == OK);
            if (rev == 2) {
                setter_returned = true;
            }
        });
        VF_CHECK(binding.bind(model, target) == OK &&
                 binding.applied_revision() == 1);
        control.arm = true;
        Event write_done;
        std::thread writer([&] {
            control.writer_thread = GetCurrentThreadId();
            Case::write(model, 2);
            write_done.signal();
        });
        control.resizing.wait();
        Case::write(model, 3);
        VF_CHECK(!setter_returned && calls == 2);
        control.allow_stop.signal();
        control.stopped.wait();
        VF_CHECK(!setter_returned && !binding.active() &&
                 binding.applied_revision() == 1);
        Case::write(model, 4);
        control.allow_finish.signal();
        write_done.wait();
        writer.join();

        VF_CHECK(setter_returned && calls == 2 &&
                 binding.applied_revision() == 1);
        ControlSize size = {};
        VF_CHECK(control.size(size) == OK && size.width == BASE_WIDTH + 2 &&
                 size.height == 30);
        VF_CHECK(window.close() == OK && window.wait_closed() == OK);
        Case::write(model, 5);
        VF_CHECK(calls == 2);
        VF_CHECK(binding.unbind() == OK && window.destruct() == OK);
    }
#endif
}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    if (argc == 2 && std::strcmp(argv[1], "--window") == 0) {
        window_case<ValueCase>();
        window_case<ItemCase>();
        return 0;
    }
#else
    (void)argv;
#endif
    VF_CHECK(argc == 1);
    portable<ValueCase>();
    portable<ItemCase>();
    return 0;
}

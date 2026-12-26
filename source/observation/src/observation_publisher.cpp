// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <mutex>
#include <utility>
#include <view_ferry/observation_transport.hpp>

#include "observation_host_impl.hpp"
#include "observation_visibility.hpp"
#include "observation_wire_size.hpp"

namespace view_ferry {
    namespace {
        using Decision = ObservationSessionDecision;
        using Kind = ObservationChangeKind;
        constexpr auto OK = ErrorCode::SUCCESS;

        struct Capture {
            ObservationTransportPage page;
            ObservationSnapshot snapshot;
            std::vector<ObservationChange> changes;

            ErrorCode resync(
                const ObservationSnapshot& current,
                const ObservationSessionAccessPolicy& policy) noexcept {
                page.decision.decision = Decision::SNAPSHOT;
                page.through = current.revision;
                page.decision.revision = current.revision;
                return observation_session_filter_snapshot(current, policy,
                                                           snapshot);
            }

            // Called with the host locked. Select a complete prefix before
            // copying strings. The page boundary always falls between frames.
            ErrorCode select(const ObservationSnapshot& current,
                             const observation_detail::History& log,
                             const ObservationSessionHello& hello,
                             const ObservationSessionAccessPolicy& policy,
                             ObservationRevision through,
                             bool allow_partial) noexcept {
                ObservationSessionHostState state;
                state.window = current.window;
                state.current_revision = current.revision;
                auto& decision = page.decision;
                const auto status =
                    observation_session_decide(hello, state, decision);
                if (status != OK || decision.decision == Decision::REJECTED) {
                    return status;
                }
                if (through > current.revision ||
                    (through && through < hello.last_revision)) {
                    return ErrorCode::INVALID_ARGUMENT;
                }
                if (decision.decision == Decision::SNAPSHOT ||
                    !policy.sharing_enabled) {
                    return resync(current, policy);
                }

                observation_detail::Visibility visibility;
                const auto resolved = visibility.resolve(current, policy);
                if (resolved != OK) {
                    return resolved;
                }
                page.through = through ? through : current.revision;
                const auto start =
                    static_cast<std::size_t>(hello.last_revision);
                const auto available = static_cast<std::size_t>(
                    page.through - hello.last_revision);
                const auto limit =
                    (std::min)(available,
                               OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES);
                const auto needs_snapshot =
                    [&](const observation_detail::History::Entry& change) {
                        // The selected tree may have changed shape. Send a
                        // filtered snapshot instead of replaying the whole log.
                        return (!policy.visible_controls.empty() &&
                                (change.kind == Kind::ADD ||
                                 change.kind == Kind::REMOVE)) ||
                               !visibility.includes(change.identity) ||
                               (change.kind == Kind::PROPERTY &&
                                std::any_of(policy.hidden_properties.begin(),
                                            policy.hidden_properties.end(),
                                            [&](const std::string& name) {
                                                return change.names(name);
                                            }));
                    };
                const bool filtered = !policy.visible_controls.empty() ||
                                      !policy.hidden_properties.empty();
                if (!allow_partial) {
                    // Preserve the single-batch API's snapshot fallback even
                    // when a hidden change occurs beyond the first page.
                    if (filtered) {
                        for (std::size_t i = 0; i < available; ++i) {
                            if (needs_snapshot(log[start + i])) {
                                return resync(current, policy);
                            }
                        }
                    }
                    if (available > limit) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                }
                std::size_t bytes = 0;
                std::size_t count = 0;
                for (; count < limit; ++count) {
                    const auto& change = log[start + count];
                    if (allow_partial && needs_snapshot(change)) {
                        return resync(current, policy);
                    }
                    std::size_t size = 0;
                    if (!observation_detail::change_frame_size(
                            change.kind, change.text.size(), size)) {
                        return ErrorCode::INVALID_ARGUMENT;
                    }
                    if (size > OBSERVATION_TRANSPORT_MAX_BATCH_BYTES - bytes) {
                        if (!allow_partial || count == 0) {
                            return ErrorCode::INVALID_ARGUMENT;
                        }
                        break;
                    }
                    bytes += size;
                }
                const auto copied = log.copy(start, count, changes);
                if (copied != OK) {
                    return copied;
                }
                decision.revision = hello.last_revision + count;
                return OK;
            }

            ErrorCode encode() noexcept {
                auto& batch = page.batch;
                batch.window = page.decision.window;
                batch.decision = page.decision.decision;
                batch.rejection = page.decision.rejection;
                try {
                    if (batch.decision == Decision::SNAPSHOT) {
                        batch.frames.resize(1);
                        return observation_wire_encode_snapshot(
                            snapshot, batch.frames.front());
                    }
                    batch.frames.resize(changes.size());
                    std::size_t remaining =
                        OBSERVATION_TRANSPORT_MAX_BATCH_BYTES;
                    for (std::size_t i = 0; i < changes.size(); ++i) {
                        auto& frame = batch.frames[i];
                        const auto status = observation_wire_encode_change(
                            batch.window, changes[i], frame);
                        if (status != OK) {
                            return status;
                        }
                        if (frame.size() > remaining) {
                            return ErrorCode::INVALID_ARGUMENT;
                        }
                        remaining -= frame.size();
                    }
                    return OK;
                } catch (...) {
                    return ErrorCode::OUT_OF_MEMORY;
                }
            }
        };
    }  // namespace

    ErrorCode ObservationTransportPublisher::prepare(
        const ObservationSessionHello& hello, ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept {
        ObservationSessionAccessPolicy full_policy;
        full_policy.sharing_enabled = true;
        return prepare(hello, full_policy, batch, decision);
    }

    ErrorCode ObservationTransportPublisher::prepare(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportBatch& batch,
        ObservationSessionDecisionResult& decision) const noexcept {
        ObservationTransportPage page;
        const auto status = prepare_impl(hello, policy, page, 0, false);
        if (status == ErrorCode::SUCCESS) {
            batch = std::move(page.batch);
            decision = page.decision;
        }
        return status;
    }

    ErrorCode ObservationTransportPublisher::prepare_page(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportPage& result,
        ObservationRevision through) const noexcept {
        return prepare_impl(hello, policy, result, through, true);
    }

    ErrorCode ObservationTransportPublisher::prepare_impl(
        const ObservationSessionHello& hello,
        const ObservationSessionAccessPolicy& policy,
        ObservationTransportPage& result, ObservationRevision through,
        bool allow_partial) const noexcept {
        if (!host_) {
            return ErrorCode::INVALID_STATE;
        }
        auto* impl = host_->impl_;
        if (!impl) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        Capture capture;
        {
            std::lock_guard<std::mutex> lock(impl->mutex);
            const auto status =
                capture.select(impl->state, impl->changes, hello, policy,
                               through, allow_partial);
            if (status != OK) {
                return status;
            }
        }
        // Encoding and replacing a potentially large previous page never
        // hold the writer mutex.
        const auto status = capture.encode();
        if (status == OK) {
            result = std::move(capture.page);
        }
        return status;
    }
}  // namespace view_ferry

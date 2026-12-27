// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <utility>

#include "main_windows_impl.hpp"

namespace view_ferry {
    namespace {
        bool includes(const std::vector<ObservationIdentity>& ids,
                      ObservationIdentity identity) noexcept {
            return std::find(ids.begin(), ids.end(), identity) != ids.end();
        }

        bool clicks_enabled(const InteractionAccess& access) noexcept {
            return !access.clicks_enabled || access.clicks_enabled->load();
        }

        bool permits_click(const InteractionAccess& access,
                           ObservationIdentity identity) noexcept {
            const auto& policy = access.policy;
            // Ancestors included solely to reconstruct the tree are not grants.
            return (access.role == InteractionRole::CONTROLLER ||
                    access.role == InteractionRole::AGENT) &&
                   includes(access.click_targets, identity) &&
                   (policy.visible_controls.empty() ||
                    includes(policy.visible_controls, identity)) &&
                   std::find(policy.forbidden_actions.begin(),
                             policy.forbidden_actions.end(),
                             "click") == policy.forbidden_actions.end();
        }

        bool valid_query(const InteractionRequest& request) noexcept {
            return !request.sequence && !request.window &&
                   !request.expected_revision && !request.identity &&
                   request.action.empty() && request.argument.empty();
        }
    }  // namespace

    ErrorCode MainWindows::interact(const InteractionAccess& access,
                                    const InteractionRequest& request,
                                    InteractionResult& result) noexcept {
        if (!impl_) {
            return ErrorCode::NOT_CONSTRUCTED;
        }
        InteractionResult next;
        Impl::Command command(Impl::CommandType::INTERACT);
        command.access = &access;
        command.interaction = &request;
        command.interaction_result = &next;
        const auto error = impl_->post_and_wait(command);
        if (error == ErrorCode::SUCCESS) {
            result = std::move(next);
        }
        return error;
    }

    control_detail::Backend* MainWindows::Impl::click_target(
        ObservationIdentity identity) const noexcept {
        for (const auto& binding : observation_bindings) {
            if (binding.identity != identity) {
                continue;
            }
            auto* target = binding.control;
            if (!target || !target->invoke_click) {
                return nullptr;
            }
            // The host may publish without presenting the top-level window.
            // Respect the effective state of every child on the path.
            for (auto* node = target; node; node = node->parent) {
                if (node->owner != this || !node->ready || node->destroying ||
                    !node->visible || !node->enabled ||
                    !native_enabled(*node)) {
                    return nullptr;
                }
            }
            return target;
        }
        return nullptr;
    }

    ErrorCode MainWindows::Impl::handle_interaction(
        const InteractionAccess& access, const InteractionRequest& request,
        InteractionResult& result) noexcept {
        if (state != MainWindowsState::READY || !window || !dispatch_ready()) {
            return ErrorCode::WINDOW_CLOSING;
        }
        result.sequence = request.sequence;
        result.status = InteractionStatus::DENIED;
        if (!access.client || !access.policy.sharing_enabled ||
            access.connection != ObservationSessionConnectionState::OPEN ||
            (access.role != InteractionRole::VIEWER &&
             access.role != InteractionRole::CONTROLLER &&
             access.role != InteractionRole::AGENT)) {
            return ErrorCode::SUCCESS;
        }
        if (request.kind == InteractionKind::QUERY) {
            if (!valid_query(request)) {
                result.status = InteractionStatus::INVALID_REQUEST;
                return ErrorCode::SUCCESS;
            }
            return query_interaction(access, result);
        }

        if ((request.kind != InteractionKind::INVOKE &&
             request.kind != InteractionKind::RECEIPT) ||
            !request.sequence || !request.window || !request.identity ||
            request.action.empty()) {
            result.status = InteractionStatus::INVALID_REQUEST;
            return ErrorCode::SUCCESS;
        }
        if (!clicks_enabled(access) ||
            !permits_click(access, request.identity)) {
            return ErrorCode::SUCCESS;
        }
        ObservationSnapshot current;
        const auto snapshot_error = observation.snapshot(current);
        if (snapshot_error != ErrorCode::SUCCESS) {
            return snapshot_error;
        }
        if (request.window != current.window) {
            result.status = InteractionStatus::UNAVAILABLE;
            return ErrorCode::SUCCESS;
        }

        if (resolve_receipt(access, request, result)) {
            return ErrorCode::SUCCESS;
        }
        if (request.action != "click") {
            return ErrorCode::SUCCESS;
        }
        if (!request.argument.empty()) {
            result.status = InteractionStatus::INVALID_REQUEST;
            return ErrorCode::SUCCESS;
        }

        ObservationSessionActionRequest action;
        action.role = ObservationSessionClientRole::CONTROLLER;
        action.window = request.window;
        action.identity = request.identity;
        action.expected_revision = request.expected_revision;
        try {
            action.action = request.action;
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        ObservationSessionActionDecision decision;
        const auto checked = observation_session_decide_action(
            action, current, access.policy, decision);
        if (checked != ErrorCode::SUCCESS) {
            return checked;
        }
        if (!decision.accepted) {
            if (decision.rejection ==
                ObservationSessionActionRejection::STALE_STATE) {
                result.status = InteractionStatus::STALE;
            } else if (decision.rejection ==
                       ObservationSessionActionRejection::TARGET_UNAVAILABLE) {
                result.status = InteractionStatus::UNAVAILABLE;
            }
            return ErrorCode::SUCCESS;
        }
        auto* target = click_target(request.identity);
        const auto node =
            std::find_if(current.controls.begin(), current.controls.end(),
                         [&request](const ObservationControl& control) {
                             return control.identity == request.identity;
                         });
        if (active || !target || node == current.controls.end() ||
            node->type != "button") {
            result.status = InteractionStatus::UNAVAILABLE;
            return ErrorCode::SUCCESS;
        }

        return invoke_click(*target, access, request, result);
    }

    ErrorCode MainWindows::Impl::query_interaction(
        const InteractionAccess& access,
        InteractionResult& result) const noexcept {
        ObservationRevision cursor = 0;
        const auto error = observation_session_subscribe(
            observation, access.policy, result.snapshot, cursor);
        if (error != ErrorCode::SUCCESS) {
            return error;
        }
        if (!clicks_enabled(access)) {
            result.status = InteractionStatus::SNAPSHOT;
            return ErrorCode::SUCCESS;
        }
        try {
            for (const auto& node : result.snapshot.controls) {
                if (node.type == "button" &&
                    permits_click(access, node.identity) &&
                    click_target(node.identity)) {
                    result.click_targets.push_back(node.identity);
                }
            }
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        result.status = InteractionStatus::SNAPSHOT;
        return ErrorCode::SUCCESS;
    }

    bool MainWindows::Impl::resolve_receipt(
        const InteractionAccess& access, const InteractionRequest& request,
        InteractionResult& result) const noexcept {
        // Recheck grants first. Check the receipt BEFORE comparing revisions:
        // a successful click necessarily changed the revision it was based on.
        const auto prior = receipts.find(access.client);
        if (prior != receipts.end() &&
            request.sequence == prior->second.sequence) {
            const auto& saved = prior->second;
            if (saved.role != access.role ||
                saved.identity != request.identity ||
                saved.expected_revision != request.expected_revision ||
                request.action != "click" || !request.argument.empty()) {
                result.status = InteractionStatus::CONFLICT;
            } else if (!saved.result_revision) {
                result.status = InteractionStatus::PENDING;
            } else {
                result.status = InteractionStatus::APPLIED;
                result.action_revision = saved.action_revision;
                result.result_revision = saved.result_revision;
            }
            return true;
        }
        if (request.kind == InteractionKind::RECEIPT ||
            (prior != receipts.end() &&
             request.sequence < prior->second.sequence)) {
            result.status = InteractionStatus::UNKNOWN;
            return true;
        }
        return false;
    }

    ErrorCode MainWindows::Impl::invoke_click(
        control_detail::Backend& target, const InteractionAccess& access,
        const InteractionRequest& request, InteractionResult& result) noexcept {
        // Reserve storage before recording anything. No locks or allocations
        // are required to commit the receipt once application code has run.
        ClickReceipt* saved;
        try {
            saved = &receipts[access.client];
        } catch (...) {
            return ErrorCode::OUT_OF_MEMORY;
        }
        ObservationChange click;
        const auto recorded = observation.record_action_if_revision(
            request.identity, request.action, request.expected_revision, click);
        if (recorded != ErrorCode::SUCCESS) {
            return recorded;
        }
        saved->sequence = request.sequence;
        saved->identity = request.identity;
        saved->role = access.role;
        saved->expected_revision = request.expected_revision;
        saved->action_revision = click.revision;
        saved->result_revision = 0;

        // A synchronous setter in on_click may pump queued messages. Pin the
        // control and expose PENDING to nested retries until on_click returns.
        Activity guard(*this);
        using Origin = control_detail::Backend::ClickOrigin;
        target.invoke_click(target.control,
                            access.role == InteractionRole::AGENT
                                ? Origin::AGENT
                                : Origin::CONTROLLER);
        saved->result_revision = observation.revision();
        result.status = InteractionStatus::APPLIED;
        result.action_revision = click.revision;
        result.result_revision = saved->result_revision;
        return ErrorCode::SUCCESS;
    }
}  // namespace view_ferry

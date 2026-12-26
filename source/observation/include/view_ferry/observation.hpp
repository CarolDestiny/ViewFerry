// SPDX-License-Identifier: Apache-2.0

#ifndef VIEW_FERRY_OBSERVATION_HPP_
#define VIEW_FERRY_OBSERVATION_HPP_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <view_ferry/error.hpp>

namespace view_ferry {
    using ObservationIdentity = std::uint64_t;
    using ObservationRevision = std::uint64_t;

    constexpr ObservationIdentity OBSERVATION_ROOT = 0;

    enum class ObservationChangeKind;
    struct ObservationProperty;
    struct ObservationControl;
    struct ObservationSnapshot;
    struct ObservationChange;
    struct ObservationCursor;
    struct ObservationPage;
    class ObservationHost;
    class ObservationReplica;
    class ObservationTransportPublisher;
}  // namespace view_ferry

enum class view_ferry::ObservationChangeKind {
    ADD,
    REMOVE,
    PROPERTY,
    ACTION,
};

struct view_ferry::ObservationProperty {
    std::string name;
    std::string value;
};

struct view_ferry::ObservationControl {
    ObservationIdentity identity = 0;
    ObservationIdentity parent = OBSERVATION_ROOT;
    std::string type;
    std::vector<ObservationProperty> properties;
};

struct view_ferry::ObservationSnapshot {
    ObservationIdentity window = 1;
    ObservationRevision revision = 0;
    std::vector<ObservationControl> controls;
};

struct view_ferry::ObservationChange {
    ObservationRevision revision = 0;
    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationChangeKind kind = ObservationChangeKind::PROPERTY;
    ObservationIdentity identity = 0;
    ObservationIdentity parent = OBSERVATION_ROOT;
    std::string type;
    std::string property_name;
    std::string property_value;
    std::string action;
};

struct view_ferry::ObservationCursor {
    ObservationCursor() noexcept = default;
    ObservationCursor(ObservationIdentity source,
                      ObservationRevision after) noexcept
        : window(source), revision(after) {}

    ObservationIdentity window = OBSERVATION_ROOT;
    ObservationRevision revision = 0;
};

struct view_ferry::ObservationPage {
    ObservationCursor next;
    ObservationRevision through = 0;
    std::vector<ObservationChange> changes;

    bool has_more() const noexcept { return next.revision < through; }
};

class view_ferry::ObservationHost {
public:
    ObservationHost() noexcept;
    ~ObservationHost() noexcept;

    ObservationHost(const ObservationHost&) = delete;
    ObservationHost& operator=(const ObservationHost&) = delete;
    ObservationHost(ObservationHost&&) = delete;
    ObservationHost& operator=(ObservationHost&&) = delete;

    ErrorCode attach(ObservationIdentity parent, const std::string& type,
                     ObservationIdentity& identity,
                     ObservationChange& change) noexcept;
    ErrorCode detach(ObservationIdentity identity,
                     ObservationChange& change) noexcept;
    ErrorCode set_property(ObservationIdentity identity,
                           const std::string& name, const std::string& value,
                           ObservationChange& change) noexcept;
    ErrorCode record_action(ObservationIdentity identity,
                            const std::string& action,
                            ObservationChange& change) noexcept;
    ErrorCode record_action_if_revision(ObservationIdentity identity,
                                        const std::string& action,
                                        ObservationRevision expected_revision,
                                        ObservationChange& change) noexcept;
    ErrorCode subscribe(ObservationSnapshot& result,
                        ObservationRevision& cursor) const noexcept;
    ErrorCode snapshot(ObservationSnapshot& result) const noexcept;
    ErrorCode changes_since(
        ObservationRevision after,
        std::vector<ObservationChange>& result) const noexcept;
    // Zero captures the current end. Reuse the first page's through value
    // to finish that range while new changes continue to arrive.
    ErrorCode read_page(ObservationCursor after, std::size_t limit,
                        ObservationPage& result,
                        ObservationRevision through = 0) const noexcept;
    ErrorCode snapshot_and_changes_since(
        ObservationRevision after, ObservationSnapshot& snapshot,
        std::vector<ObservationChange>& changes) const noexcept;
    ErrorCode snapshot_at(ObservationRevision revision,
                          ObservationSnapshot& result) const noexcept;
    ObservationRevision revision() const noexcept;

private:
    friend class ObservationTransportPublisher;
    struct Impl;
    Impl* impl_;
};

class view_ferry::ObservationReplica {
public:
    ObservationReplica() noexcept;
    ~ObservationReplica() noexcept;

    ObservationReplica(const ObservationReplica&) = delete;
    ObservationReplica& operator=(const ObservationReplica&) = delete;
    ObservationReplica(ObservationReplica&&) = delete;
    ObservationReplica& operator=(ObservationReplica&&) = delete;

    ErrorCode apply_snapshot(const ObservationSnapshot& snapshot) noexcept;
    ErrorCode apply_change(const ObservationChange& change) noexcept;
    ErrorCode snapshot(ObservationSnapshot& result) const noexcept;
    ObservationRevision revision() const noexcept;

private:
    struct Impl;
    Impl* impl_;
};

#endif  // VIEW_FERRY_OBSERVATION_HPP_

// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cstdlib>
#include <view_ferry/observation_view.hpp>

#include "link.hpp"

namespace {
    using namespace demo;

    // Smoke checks read the reconstructed native controls, independently
    // of the state kept by the receiver.
    bool verify_view(const ObservationView& view,
                     const ObservationSnapshot& state,
                     const std::vector<std::string>& types) {
        ObservationSnapshot native;
        std::vector<ObservationSessionControlSupport> support;
        if (view.rendered_snapshot(native) != OK ||
            native.controls.size() != state.controls.size() ||
            observation_session_evaluate_controls(state, types, support) !=
                OK) {
            return false;
        }
        std::size_t placeholders = 0;
        for (std::size_t i = 0; i < support.size(); ++i) {
            const auto& expected = state.controls[i];
            const auto& actual = native.controls[i];
            if (!support[i].supported) {
                ++placeholders;
                if (actual.type != "label") {
                    return false;
                }
                continue;
            }
            if (expected.type != actual.type) {
                return false;
            }
            for (const auto& field : expected.properties) {
                if (field.name == "enabled") {
                    continue;
                }
                const auto matches = [&field](const ObservationProperty& p) {
                    return field.name == p.name && field.value == p.value;
                };
                if (std::none_of(actual.properties.begin(),
                                 actual.properties.end(), matches)) {
                    return false;
                }
            }
        }
        return placeholders == view.placeholder_count();
    }

    enum class Outcome { NEXT, RECONNECT, FINISHED, FAILED };

    class Viewer {
    public:
        int run(const std::string& name, std::uint32_t host, bool smoke) {
            state_.window = OBSERVATION_ROOT;
            if (view_.construct() != OK || view_.set_position(600, 100) != OK ||
                ObservationView::capabilities(types_) != OK) {
                return 2;
            }
            bool retried = false;
            while (view_.is_open()) {
                Message hello;
                hello.supported_types = types_;
                if (session_) {
                    hello.session = session_;
                    hello.window = state_.window;
                    hello.revision = state_.revision;
                }
                if (link_.pipe.connect(name, TIMEOUT) != OK ||
                    link_.pipe.peer_process_id() != host ||
                    !link_.send(hello)) {
                    return 3;
                }
                std::uint64_t active = 0;
                while (view_.is_open()) {
                    const auto outcome = receive(active, smoke);
                    if (outcome == Outcome::FAILED) {
                        return !smoke && !view_.is_open() ? 0 : 4;
                    }
                    if (outcome == Outcome::FINISHED) {
                        return 0;
                    }
                    if (outcome == Outcome::RECONNECT) {
                        if (retried) {
                            return 4;
                        }
                        retried = true;
                        link_.pipe.close();
                        break;
                    }
                    retried = false;
                }
            }
            return smoke ? 5 : 0;
        }

    private:
        Outcome receive(std::uint64_t& active, bool smoke) {
            Message offer;
            if (!link_.receive(offer)) {
                return link_.pipe.peer_process_id() == 0 ? Outcome::RECONNECT
                                                         : Outcome::FAILED;
            }
            if (active == 0) {
                if (offer.session == session_) {
                    return Outcome::FAILED;
                }
                active = offer.session;
            }
            if (offer.session != active ||
                (session_ == active && (offer.window != state_.window ||
                                        offer.revision < state_.revision))) {
                return Outcome::FAILED;
            }
            if (offer.kind == Kind::FINISH) {
                if (session_ != active || offer.revision != state_.revision) {
                    return Outcome::FAILED;
                }
                offer.kind = Kind::APPLIED;
                return link_.send(offer) ? Outcome::FINISHED : Outcome::FAILED;
            }
            ObservationTransportBatch batch;
            batch.window = offer.window;
            std::size_t count = 1;
            if (offer.kind == Kind::SNAPSHOT) {
                batch.decision = ObservationSessionDecision::SNAPSHOT;
            } else if (offer.kind == Kind::CHANGES && session_ &&
                       offer.window == state_.window &&
                       offer.revision >= state_.revision &&
                       offer.revision - state_.revision <=
                           OBSERVATION_TRANSPORT_MAX_BATCH_FRAMES) {
                batch.decision = ObservationSessionDecision::CHANGES;
                count =
                    static_cast<std::size_t>(offer.revision - state_.revision);
            } else {
                return Outcome::FAILED;
            }

            std::size_t remaining = OBSERVATION_TRANSPORT_MAX_BATCH_BYTES;
            for (std::size_t i = 0; i < count; ++i) {
                Bytes frame;
                if (!link_.receive(frame)) {
                    return Outcome::RECONNECT;
                }
                if (frame.size() > remaining) {
                    return Outcome::FAILED;
                }
                remaining -= frame.size();
                ObservationWireFrameHeader header;
                if (observation_wire_validate_frame(frame.data(), frame.size(),
                                                    header) != OK) {
                    return Outcome::FAILED;
                }
                batch.frames.push_back(std::move(frame));
                // The advertised final revision arrived early. Validate what
                // actually arrived instead of waiting for an absent frame.
                if (header.revision == offer.revision) {
                    break;
                }
            }
            const auto status =
                observation_read_only_apply(offer, batch, state_);
            if (status == ErrorCode::INVALID_STATE) {
                if (smoke && !verify_view(view_, state_, types_)) {
                    return Outcome::FAILED;
                }
                session_ = 0;
                offer.width = offer.height = 0;
                offer.kind = Kind::RESYNC;
                return link_.send(offer) ? Outcome::RECONNECT : Outcome::FAILED;
            }
            if (status == OK && offer.width) {
                unsigned int width = 0, height = 0;
                if (view_.set_size(offer.width, offer.height) != OK ||
                    (smoke &&
                     (view_.size(width, height) != OK || width != offer.width ||
                      height != offer.height))) {
                    return Outcome::FAILED;
                }
                offer.width = offer.height = 0;
            }
            if (status != OK ||
                (!batch.frames.empty() && view_.apply(state_) != OK) ||
                (smoke && !verify_view(view_, state_, types_))) {
                return Outcome::FAILED;
            }
            if (!shown_ && !smoke) {
                if (view_.show() != OK) {
                    return Outcome::FAILED;
                }
                shown_ = true;
            }
            session_ = active;
            offer.kind = Kind::APPLIED;
            return link_.send(offer) ? Outcome::NEXT : Outcome::RECONNECT;
        }

        Link link_;
        ObservationView view_;
        ObservationSnapshot state_;
        std::vector<std::string> types_;
        std::uint64_t session_ = 0;
        bool shown_ = false;
    };
}  // namespace

int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr,
                     "Start view_ferry_read_only_demo to open the viewer.\n");
        return 1;
    }
    try {
        Viewer viewer;
        return viewer.run(argv[1], std::strtoul(argv[2], nullptr, 10),
                          argc == 4 && std::string(argv[3]) == "--smoke");
    } catch (...) {
        return 6;
    }
}

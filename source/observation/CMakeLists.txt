# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_observation
    include/view_ferry/observation.hpp
    include/view_ferry/observation_wire.hpp
    include/view_ferry/observation_session.hpp
    include/view_ferry/observation_transport.hpp
    docs/README.md
    docs/zh/README.md
    include/view_ferry/observation_read_only.hpp
    include/view_ferry/observation_interaction.hpp
    include/view_ferry/observation_interaction_wire.hpp
    src/observation_read_only.cpp
    src/observation_interaction.cpp
    src/observation_interaction_wire.cpp
    src/observation_history.cpp
    src/observation_history.hpp
    src/observation_host_impl.hpp
    src/observation_publisher.cpp
    src/observation_wire_size.hpp
    src/observation_visibility.hpp
    src/observation_tree.hpp
    src/observation_utf8.hpp
    src/observation.cpp
    src/observation_wire.cpp
    src/observation_session.cpp
    src/observation_transport.cpp
    src/observation_transport_queue.cpp)
add_library(ViewFerry::observation ALIAS view_ferry_observation)
target_include_directories(view_ferry_observation PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_observation PUBLIC cxx_std_11)
target_link_libraries(view_ferry_observation PUBLIC ViewFerry::error Threads::Threads)

if(WIN32)
    target_sources(view_ferry_observation PRIVATE
        include/view_ferry/observation_pipe.hpp src/observation_pipe.cpp)
endif()

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_executable(vf_observation_interaction_wire_test test/interaction_wire.cpp)
    target_link_libraries(vf_observation_interaction_wire_test
        PRIVATE ViewFerry::observation)
    add_test(NAME observation.interaction_wire
        COMMAND vf_observation_interaction_wire_test)

    add_executable(vf_observation_read_only_test test/read_only.cpp)
    target_link_libraries(vf_observation_read_only_test PRIVATE ViewFerry::observation)
    add_test(NAME observation.read_only COMMAND vf_observation_read_only_test)
    if(WIN32)
        add_executable(vf_observation_pipe_test test/pipe.cpp)
        target_link_libraries(vf_observation_pipe_test PRIVATE ViewFerry::observation)
        add_test(NAME observation.pipe COMMAND vf_observation_pipe_test)
        set_tests_properties(observation.pipe PROPERTIES TIMEOUT 15)
    endif()

    add_library(vf_observation_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_observation_header_test PRIVATE ViewFerry::observation)

    add_executable(vf_observation_transport_header_client_test
        test/transport_header_client.cpp)
    target_link_libraries(vf_observation_transport_header_client_test
        PRIVATE ViewFerry::observation)
    add_test(NAME observation.transport_header_client
        COMMAND vf_observation_transport_header_client_test)

    add_executable(vf_observation_transport_measurements_test
        test/transport_measurements.cpp)
    target_link_libraries(vf_observation_transport_measurements_test
        PRIVATE ViewFerry::observation)
    add_test(NAME observation.transport_measurements
        COMMAND vf_observation_transport_measurements_test)

    add_executable(vf_observation_model_test test/model.cpp)
    target_link_libraries(vf_observation_model_test PRIVATE ViewFerry::observation)
    add_test(NAME observation.model COMMAND vf_observation_model_test)

    add_executable(vf_observation_history_equivalence_test test/history_equivalence.cpp)
    target_link_libraries(vf_observation_history_equivalence_test PRIVATE ViewFerry::observation)
    add_test(NAME observation.history_equivalence COMMAND vf_observation_history_equivalence_test)
    set_tests_properties(observation.history_equivalence PROPERTIES TIMEOUT 20)

    add_executable(vf_observation_pages_test test/pages.cpp)
    target_link_libraries(vf_observation_pages_test PRIVATE
        ViewFerry::observation Threads::Threads)
    add_test(NAME observation.pages COMMAND vf_observation_pages_test)
    set_tests_properties(observation.pages PROPERTIES TIMEOUT 15)

    add_executable(vf_observation_payload_sizes_test test/payload_sizes.cpp)
    target_link_libraries(vf_observation_payload_sizes_test
        PRIVATE ViewFerry::observation)
    add_test(NAME observation.payload_sizes COMMAND vf_observation_payload_sizes_test)

    add_executable(vf_observation_bandwidth_fixture_test
        test/bandwidth_fixture.cpp)
    target_link_libraries(vf_observation_bandwidth_fixture_test
        PRIVATE ViewFerry::observation)
    add_test(NAME observation.bandwidth_fixture
        COMMAND vf_observation_bandwidth_fixture_test)

    add_executable(vf_observation_wire_test test/wire.cpp)
    target_link_libraries(vf_observation_wire_test PRIVATE ViewFerry::observation)
    add_test(NAME observation.wire COMMAND vf_observation_wire_test)

    add_executable(vf_observation_session_test test/session.cpp)
    target_link_libraries(vf_observation_session_test PRIVATE ViewFerry::observation)
    add_test(NAME observation.session COMMAND vf_observation_session_test)

    add_executable(vf_observation_transport_test test/transport.cpp)
    target_link_libraries(vf_observation_transport_test
        PRIVATE ViewFerry::observation Threads::Threads)
    add_test(NAME observation.transport COMMAND vf_observation_transport_test)

    add_executable(vf_observation_transport_pages_test test/transport_pages.cpp)
    target_link_libraries(vf_observation_transport_pages_test PRIVATE
        ViewFerry::observation Threads::Threads)
    add_test(NAME observation.transport_pages COMMAND vf_observation_transport_pages_test)
    set_tests_properties(observation.transport_pages PROPERTIES TIMEOUT 30)

    add_executable(vf_observation_session_replay_test test/session_replay.cpp)
    target_link_libraries(vf_observation_session_replay_test
        PRIVATE ViewFerry::observation)
    add_test(NAME observation.session_replay
        COMMAND vf_observation_session_replay_test)

    add_executable(vf_observation_session_access_test test/session_access.cpp)
    target_link_libraries(vf_observation_session_access_test
        PRIVATE ViewFerry::observation)
    add_test(NAME observation.session_access
        COMMAND vf_observation_session_access_test)

    # These fixtures use aggregate initialization with default member values.
    target_compile_features(vf_observation_bandwidth_fixture_test PRIVATE cxx_std_14)
    target_compile_features(vf_observation_session_test PRIVATE cxx_std_14)
    target_compile_features(vf_observation_session_access_test PRIVATE cxx_std_14)

    add_executable(vf_observation_thread_safety_test test/thread_safety.cpp)
    target_link_libraries(vf_observation_thread_safety_test
        PRIVATE ViewFerry::observation Threads::Threads)
    add_test(NAME observation.thread_safety
        COMMAND vf_observation_thread_safety_test)

    add_executable(vf_observation_session_concurrency_test
        test/session_concurrency.cpp)
    target_link_libraries(vf_observation_session_concurrency_test
        PRIVATE ViewFerry::observation Threads::Threads)
    add_test(NAME observation.session_concurrency
        COMMAND vf_observation_session_concurrency_test)

    add_executable(vf_observation_replica_thread_safety_test
        test/replica_thread_safety.cpp)
    target_link_libraries(vf_observation_replica_thread_safety_test
        PRIVATE ViewFerry::observation Threads::Threads)
    add_test(NAME observation.replica_thread_safety
        COMMAND vf_observation_replica_thread_safety_test)

    add_executable(vf_observation_subscription_concurrency_test
        test/subscription_concurrency.cpp)
    target_link_libraries(vf_observation_subscription_concurrency_test
        PRIVATE ViewFerry::observation Threads::Threads)
    add_test(NAME observation.subscription_concurrency
        COMMAND vf_observation_subscription_concurrency_test)
endif()

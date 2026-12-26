# SPDX-License-Identifier: Apache-2.0

add_library(view_ferry_model
    include/view_ferry/model.hpp
    include/view_ferry/value_model.hpp
    include/view_ferry/item_model.hpp
    docs/README.md
    docs/zh/README.md
    src/model.cpp
    src/change_source.cpp
    src/model_impl.hpp
    src/value_model.cpp
    src/item_model.cpp)
add_library(ViewFerry::model ALIAS view_ferry_model)
target_include_directories(view_ferry_model PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(view_ferry_model PUBLIC cxx_std_11)
target_link_libraries(view_ferry_model PUBLIC ViewFerry::error Threads::Threads)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    add_library(vf_model_header_test OBJECT test/public_header.cpp)
    target_link_libraries(vf_model_header_test PRIVATE ViewFerry::model)

    add_executable(vf_model_test test/model.cpp)
    target_link_libraries(vf_model_test PRIVATE ViewFerry::model Threads::Threads)
    add_test(NAME model.basic COMMAND vf_model_test)

    add_executable(vf_model_change_source_test test/change_source.cpp)
    target_link_libraries(vf_model_change_source_test PRIVATE ViewFerry::model)
    add_test(NAME model.change_source COMMAND vf_model_change_source_test)
    set_tests_properties(model.change_source PROPERTIES TIMEOUT 15)

    add_executable(vf_model_subscription_concurrency_test
        test/subscription_concurrency.cpp)
    target_link_libraries(vf_model_subscription_concurrency_test
        PRIVATE ViewFerry::model Threads::Threads)
    add_test(NAME model.subscription_concurrency
        COMMAND vf_model_subscription_concurrency_test)

    add_executable(vf_model_builtin_subscription_test
        test/builtin_subscription.cpp)
    target_link_libraries(vf_model_builtin_subscription_test PRIVATE ViewFerry::model)
    add_test(NAME model.builtin_subscription COMMAND vf_model_builtin_subscription_test)
    set_tests_properties(model.builtin_subscription PROPERTIES TIMEOUT 15)

    add_executable(vf_model_item_revision_update_test test/item_revision_update.cpp)
    target_link_libraries(vf_model_item_revision_update_test PRIVATE ViewFerry::model)
    add_test(NAME model.item_revision_update COMMAND vf_model_item_revision_update_test)
    set_tests_properties(model.item_revision_update PROPERTIES TIMEOUT 15)

    add_executable(vf_model_item_revision_remove_test test/item_revision_remove.cpp)
    target_link_libraries(vf_model_item_revision_remove_test PRIVATE ViewFerry::model)
    add_test(NAME model.item_revision_remove COMMAND vf_model_item_revision_remove_test)
    set_tests_properties(model.item_revision_remove PROPERTIES TIMEOUT 15)
endif()

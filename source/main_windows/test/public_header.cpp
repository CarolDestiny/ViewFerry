// SPDX-License-Identifier: Apache-2.0

#include <type_traits>
#include <view_ferry/main_windows.hpp>

static_assert(std::is_class<view_ferry::MainWindows>::value,
              "The public header must declare the window class");
static_assert(std::is_enum<view_ferry::MainWindowsState>::value,
              "The public header must declare the state type");

using view_ferry::MainWindows;
using LifecycleOperation = view_ferry::ErrorCode (MainWindows::*)();
using ControlOperation =
    view_ferry::ErrorCode (MainWindows::*)(view_ferry::Control&);

static_assert(std::is_convertible<decltype(&MainWindows::construct),
                                  LifecycleOperation>::value,
              "construct must return ErrorCode");
static_assert(std::is_convertible<decltype(&MainWindows::destruct),
                                  LifecycleOperation>::value,
              "destruct must return ErrorCode");
static_assert(std::is_convertible<decltype(&MainWindows::show),
                                  LifecycleOperation>::value,
              "show must return ErrorCode");
static_assert(std::is_convertible<decltype(&MainWindows::hide),
                                  LifecycleOperation>::value,
              "hide must return ErrorCode");
static_assert(std::is_convertible<
                  decltype(static_cast<ControlOperation>(
                      &MainWindows::attach)),
                  ControlOperation>::value,
              "attach must accept a Control reference and return ErrorCode");
static_assert(std::is_convertible<decltype(&MainWindows::detach),
                                  ControlOperation>::value,
              "detach must accept a Control reference and return ErrorCode");
static_assert(std::is_convertible<decltype(&MainWindows::clear_layout),
                                  ControlOperation>::value,
              "clear_layout must accept a Control reference and return ErrorCode");
using VisibilityQuery = view_ferry::ErrorCode (MainWindows::*)(bool&) const;
static_assert(std::is_convertible<decltype(&MainWindows::is_visible),
                                  VisibilityQuery>::value,
              "is_visible must query a const window and return ErrorCode");
static_assert(std::is_convertible<decltype(&MainWindows::close),
                                  LifecycleOperation>::value,
              "close must return ErrorCode");
static_assert(std::is_convertible<decltype(&MainWindows::join),
                                  LifecycleOperation>::value,
              "join must return ErrorCode");
static_assert(std::is_convertible<decltype(&MainWindows::relayout),
                                  LifecycleOperation>::value,
              "relayout must return ErrorCode");

static_assert(std::is_default_constructible<view_ferry::MainWindows>::value,
              "MainWindows must be default constructible");
static_assert(!std::is_copy_constructible<view_ferry::MainWindows>::value,
              "MainWindows must not be copy constructible");
static_assert(!std::is_move_constructible<view_ferry::MainWindows>::value,
              "MainWindows must not be move constructible");

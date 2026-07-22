# SPDX-FileCopyrightText: 2026 SrPumpkin
# SPDX-License-Identifier: GPL-2.0-or-later

cmake_minimum_required(VERSION 3.20)
project(ocba-state-machine-tests LANGUAGES CXX)

enable_testing()

add_executable(
  connection-state-machine-tests
  ConnectionStateMachineTests.cpp
  ../src/ConnectionStateMachine.cpp
)
target_include_directories(connection-state-machine-tests PRIVATE ../src)
target_compile_features(connection-state-machine-tests PRIVATE cxx_std_20)
if(MSVC)
  target_compile_options(connection-state-machine-tests PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
  target_compile_options(connection-state-machine-tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME connection-state-machine COMMAND connection-state-machine-tests)

# SPDX-FileCopyrightText: 2026 SrPumpkin
# SPDX-License-Identifier: GPL-2.0-or-later

cmake_minimum_required(VERSION 3.28)

project(
  obs-connection-background-alert
  VERSION 1.1.3
  DESCRIPTION "OBS Studio connection-quality interface indicator"
  LANGUAGES C CXX
)

if(NOT WIN32 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Supported platforms: Windows x64 and Linux x86_64.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Only 64-bit builds are supported.")
endif()

if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64)$")
  message(FATAL_ERROR "Only x86_64/AMD64 builds are supported.")
endif()

if(WIN32)
  if(NOT MSVC)
    message(FATAL_ERROR "Windows builds require the MSVC toolchain.")
  endif()

  set(CMAKE_CONFIGURATION_TYPES "Release" CACHE STRING "" FORCE)
  set(CMAKE_SUPPRESS_REGENERATION ON)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
  set(CMAKE_MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release)
  set(CMAKE_MAP_IMPORTED_CONFIG_MINSIZEREL Release)

  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/prepare_obs_sdk.cmake")
  ocba_prepare_windows_obs_sdk()
else()
  if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
  endif()
endif()

find_package(libobs REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

set(
  _plugin_sources
  src/plugin-main.cpp
  src/ConnectionStateMachine.cpp
  src/ConnectionStateMachine.hpp
  src/PluginController.cpp
  src/PluginController.hpp
  src/ConnectionMonitor.cpp
  src/ConnectionMonitor.hpp
  src/BackgroundColorController.cpp
  src/BackgroundColorController.hpp
  src/Settings.cpp
  src/Settings.hpp
  src/SettingsDialog.cpp
  src/SettingsDialog.hpp
  src/ObsOutputRef.hpp
  src/ObsVersion.cpp
  src/ObsVersion.hpp
  src/Logging.hpp
)

if(WIN32)
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/plugin.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/plugin.rc"
    @ONLY
  )
  list(APPEND _plugin_sources "${CMAKE_CURRENT_BINARY_DIR}/generated/plugin.rc")

  # Building the single user-facing target creates both the plugin DLL and the
  # graphical installer. The module target stays internal to avoid exposing a
  # second selectable product target in CLion.
  set(_plugin_target ocba-plugin-module)
  add_library(${_plugin_target} MODULE ${_plugin_sources})
else()
  set(_plugin_target obs-connection-background-alert)
  add_library(${_plugin_target} MODULE ${_plugin_sources})
endif()

target_link_libraries(
  ${_plugin_target}
  PRIVATE
    OBS::libobs
    OBS::obs-frontend-api
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

target_compile_features(${_plugin_target} PRIVATE cxx_std_20)

if(MSVC)
  target_compile_options(
    ${_plugin_target}
    PRIVATE
      /W4
      /permissive-
      /EHsc
      /utf-8
      /Zc:preprocessor
  )
else()
  target_compile_options(${_plugin_target} PRIVATE -Wall -Wextra -Wpedantic)
endif()

target_compile_definitions(
  ${_plugin_target}
  PRIVATE
    PLUGIN_VERSION="${PROJECT_VERSION}"
    PLUGIN_NAME="obs-connection-background-alert"
    PLUGIN_AUTHOR="SrPumpkin"
    OBS_MINIMUM_VERSION_MAJOR=32
    OBS_MINIMUM_VERSION_MINOR=0
    OBS_MINIMUM_VERSION_PATCH=0
)

set_target_properties(
  ${_plugin_target}
  PROPERTIES
    AUTOMOC ON
    AUTOUIC ON
    AUTORCC ON
    PREFIX ""
    OUTPUT_NAME "obs-connection-background-alert"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Release"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Release"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/Release"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/Release"
)

set(_output_dir "${CMAKE_BINARY_DIR}/dist/files")

if(WIN32)
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/installer/Installer.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/Installer.rc"
    @ONLY
  )

  add_executable(
    obs-connection-background-alert
    WIN32
    installer/Installer.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/Installer.rc"
  )
  add_dependencies(obs-connection-background-alert ${_plugin_target})
  target_compile_features(obs-connection-background-alert PRIVATE cxx_std_20)
  target_compile_definitions(obs-connection-background-alert PRIVATE UNICODE _UNICODE)
  target_compile_options(
    obs-connection-background-alert
    PRIVATE
      /W4
      /permissive-
      /EHsc
      /utf-8
      /Zc:preprocessor
  )
  target_link_libraries(
    obs-connection-background-alert
    PRIVATE
      Advapi32
      Ole32
      Shell32
      User32
  )
  set_target_properties(
    ${_plugin_target}
    PROPERTIES
      FOLDER "_internal"
  )

  set_target_properties(
    obs-connection-background-alert
    PROPERTIES
      OUTPUT_NAME "Install-OBS-Connection-Quality-Indicator"
      MSVC_RUNTIME_LIBRARY "MultiThreaded"
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Release"
      RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/Release"
  )

  set_property(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    PROPERTY VS_STARTUP_PROJECT obs-connection-background-alert
  )

  add_custom_command(
    TARGET obs-connection-background-alert
    POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${_output_dir}"
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:${_plugin_target}>"
      "${_output_dir}/obs-connection-background-alert.dll"
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/data/locale/en-US.ini" "${_output_dir}/en-US.ini"
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/data/locale/ru-RU.ini" "${_output_dir}/ru-RU.ini"
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different
      "$<TARGET_FILE:obs-connection-background-alert>"
      "${_output_dir}/Install-OBS-Connection-Quality-Indicator.exe"
    COMMENT "Writing plugin payload and graphical installer to ${_output_dir}"
    VERBATIM
  )
else()
  add_custom_command(
    TARGET obs-connection-background-alert
    POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${_output_dir}"
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different
      "$<TARGET_FILE:obs-connection-background-alert>"
      "${_output_dir}/obs-connection-background-alert.so"
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/data/locale/en-US.ini" "${_output_dir}/en-US.ini"
    COMMAND
      "${CMAKE_COMMAND}" -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/data/locale/ru-RU.ini" "${_output_dir}/ru-RU.ini"
    COMMENT "Writing the finished Linux plugin files to ${_output_dir}"
    VERBATIM
  )
endif()

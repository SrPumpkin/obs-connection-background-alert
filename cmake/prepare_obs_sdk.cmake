# SPDX-FileCopyrightText: 2026 SrPumpkin
# SPDX-License-Identifier: GPL-2.0-or-later

# Automatic preparation of the OBS/Qt SDK required by this plugin.
# This project intentionally uses one dependency build job and exposes no alternate build modes.
include_guard(GLOBAL)

function(_ocba_json_get output json)
  string(JSON _value ERROR_VARIABLE _error GET "${json}" ${ARGN})
  if(_error)
    string(JOIN "." _path ${ARGN})
    message(FATAL_ERROR "Invalid buildspec.json: cannot read ${_path}: ${_error}")
  endif()
  set(${output} "${_value}" PARENT_SCOPE)
endfunction()

function(_ocba_download_file label url sha256 output)
  get_filename_component(_parent "${output}" DIRECTORY)
  file(MAKE_DIRECTORY "${_parent}")

  if(EXISTS "${output}")
    file(SHA256 "${output}" _existing_hash)
    if("${_existing_hash}" STREQUAL "${sha256}")
      message(STATUS "${label}: cached archive verified")
      return()
    endif()
    message(STATUS "${label}: cached archive has the wrong hash and will be replaced")
    file(REMOVE "${output}")
  endif()

  message(STATUS "${label}: downloading from official OBS Project release storage")
  file(
    DOWNLOAD "${url}" "${output}"
    STATUS _download_status
    SHOW_PROGRESS
    TLS_VERIFY ON
  )
  list(GET _download_status 0 _download_code)
  list(GET _download_status 1 _download_message)
  if(NOT _download_code EQUAL 0)
    file(REMOVE "${output}")
    message(FATAL_ERROR "${label}: download failed (${_download_code}): ${_download_message}")
  endif()

  file(SHA256 "${output}" _downloaded_hash)
  if(NOT "${_downloaded_hash}" STREQUAL "${sha256}")
    file(REMOVE "${output}")
    message(FATAL_ERROR "${label}: SHA-256 mismatch after download")
  endif()
endfunction()

function(_ocba_extract_archive label archive sha256 destination)
  set(_stamp "${destination}/.ocba-archive-sha256")
  set(_current_hash "")
  if(EXISTS "${_stamp}")
    file(READ "${_stamp}" _current_hash)
    string(STRIP "${_current_hash}" _current_hash)
  endif()

  if(EXISTS "${destination}" AND "${_current_hash}" STREQUAL "${sha256}")
    message(STATUS "${label}: extracted files are already ready")
    return()
  endif()

  message(STATUS "${label}: extracting")
  file(REMOVE_RECURSE "${destination}")
  file(MAKE_DIRECTORY "${destination}")
  file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${destination}")
  file(WRITE "${_stamp}" "${sha256}\n")
endfunction()

function(_ocba_find_obs_source_root extraction_root output)
  if(EXISTS "${extraction_root}/CMakeLists.txt" AND EXISTS "${extraction_root}/buildspec.json")
    set(${output} "${extraction_root}" PARENT_SCOPE)
    return()
  endif()

  file(GLOB _children LIST_DIRECTORIES TRUE "${extraction_root}/*")
  foreach(_child IN LISTS _children)
    if(IS_DIRECTORY "${_child}" AND EXISTS "${_child}/CMakeLists.txt" AND EXISTS "${_child}/buildspec.json")
      set(${output} "${_child}" PARENT_SCOPE)
      return()
    endif()
  endforeach()

  message(FATAL_ERROR "The OBS source archive was extracted, but its project root was not found in ${extraction_root}")
endfunction()

function(_ocba_locate_package_config root filename output)
  file(GLOB_RECURSE _configs LIST_DIRECTORIES FALSE "${root}/${filename}")
  list(LENGTH _configs _count)
  if(_count EQUAL 0)
    set(${output} "" PARENT_SCOPE)
    return()
  endif()
  list(GET _configs 0 _config)
  get_filename_component(_config_dir "${_config}" DIRECTORY)
  set(${output} "${_config_dir}" PARENT_SCOPE)
endfunction()


function(_ocba_find_latest_windows_sdk output)
  set(_sdk_roots "")

  if(DEFINED ENV{WindowsSdkDir} AND NOT "$ENV{WindowsSdkDir}" STREQUAL "")
    list(APPEND _sdk_roots "$ENV{WindowsSdkDir}")
  endif()
  if(DEFINED ENV{ProgramFiles\(x86\)} AND NOT "$ENV{ProgramFiles\(x86\)}" STREQUAL "")
    list(APPEND _sdk_roots "$ENV{ProgramFiles\(x86\)}/Windows Kits/10")
  endif()
  list(REMOVE_DUPLICATES _sdk_roots)

  set(_best_version "")
  foreach(_sdk_root IN LISTS _sdk_roots)
    file(TO_CMAKE_PATH "${_sdk_root}" _sdk_root)
    file(GLOB _sdk_candidates RELATIVE "${_sdk_root}/Include" "${_sdk_root}/Include/10.*")
    foreach(_candidate IN LISTS _sdk_candidates)
      if(
        _candidate VERSION_GREATER_EQUAL "10.0.20348.0"
        AND IS_DIRECTORY "${_sdk_root}/Include/${_candidate}/shared"
        AND IS_DIRECTORY "${_sdk_root}/Include/${_candidate}/ucrt"
        AND IS_DIRECTORY "${_sdk_root}/Include/${_candidate}/um"
        AND IS_DIRECTORY "${_sdk_root}/Lib/${_candidate}/ucrt/x64"
        AND IS_DIRECTORY "${_sdk_root}/Lib/${_candidate}/um/x64"
        AND (
          EXISTS "${_sdk_root}/bin/${_candidate}/x64/rc.exe"
          OR EXISTS "${_sdk_root}/bin/x64/rc.exe"
        )
      )
        if(_best_version STREQUAL "" OR _candidate VERSION_GREATER _best_version)
          set(_best_version "${_candidate}")
        endif()
      endif()
    endforeach()
  endforeach()

  if(_best_version STREQUAL "")
    message(
      FATAL_ERROR
        "No complete Windows SDK 10.0.20348.0 or newer was found. "
        "The SDK must contain Include/shared, Include/ucrt, Include/um, Lib/ucrt/x64, "
        "Lib/um/x64, and the x64 resource compiler rc.exe."
    )
  endif()

  set(${output} "${_best_version}" PARENT_SCOPE)
endfunction()

function(ocba_prepare_windows_obs_sdk)
  if(NOT WIN32)
    return()
  endif()
  # If the caller already supplied both packages, respect that SDK and do not
  # download or build another copy.
  if(libobs_DIR AND obs-frontend-api_DIR)
    message(STATUS "Using caller-provided OBS SDK")
    return()
  endif()

  if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The automatic Windows dependency setup supports x64 builds only")
  endif()

  set(_dependency_build_jobs 1)

  set(_buildspec_path "${CMAKE_CURRENT_SOURCE_DIR}/buildspec.json")
  if(NOT EXISTS "${_buildspec_path}")
    message(FATAL_ERROR "Required dependency manifest is missing: ${_buildspec_path}")
  endif()
  file(READ "${_buildspec_path}" _buildspec)
  set(_platform "windows-x64")

  _ocba_json_get(_obs_version "${_buildspec}" dependencies obs-studio version)
  _ocba_json_get(_obs_base_url "${_buildspec}" dependencies obs-studio baseUrl)
  _ocba_json_get(_obs_filename "${_buildspec}" dependencies obs-studio filename)
  _ocba_json_get(_obs_hash "${_buildspec}" dependencies obs-studio hashes ${_platform})

  _ocba_json_get(_prebuilt_version "${_buildspec}" dependencies prebuilt version)
  _ocba_json_get(_prebuilt_base_url "${_buildspec}" dependencies prebuilt baseUrl)
  _ocba_json_get(_prebuilt_hash "${_buildspec}" dependencies prebuilt hashes ${_platform})

  _ocba_json_get(_qt_version "${_buildspec}" dependencies qt6 version)
  _ocba_json_get(_qt_base_url "${_buildspec}" dependencies qt6 baseUrl)
  _ocba_json_get(_qt_hash "${_buildspec}" dependencies qt6 hashes ${_platform})

  set(_deps_root "${CMAKE_CURRENT_SOURCE_DIR}/.deps")
  set(_cache_root "${_deps_root}/cache")
  set(_obs_extract_root "${_deps_root}/obs-studio-${_obs_version}-source")
  set(_obs_build_root "${_deps_root}/obs-studio-${_obs_version}-build-x64")
  set(_obs_sdk_root "${_deps_root}/obs-sdk-${_obs_version}-x64")
  set(_prebuilt_root "${_deps_root}/obs-deps-${_prebuilt_version}-x64")
  set(_qt_root "${_deps_root}/obs-deps-qt6-${_qt_version}-x64")

  set(_obs_archive "${_cache_root}/${_obs_filename}")
  set(_prebuilt_filename "windows-deps-${_prebuilt_version}-x64.zip")
  set(_qt_filename "windows-deps-qt6-${_qt_version}-x64.zip")
  set(_prebuilt_archive "${_cache_root}/${_prebuilt_filename}")
  set(_qt_archive "${_cache_root}/${_qt_filename}")

  set(_obs_url "${_obs_base_url}/${_obs_version}/${_obs_filename}")
  set(_prebuilt_url "${_prebuilt_base_url}/${_prebuilt_version}/${_prebuilt_filename}")
  set(_qt_url "${_qt_base_url}/${_qt_version}/${_qt_filename}")

  _ocba_download_file("OBS Studio ${_obs_version} sources" "${_obs_url}" "${_obs_hash}" "${_obs_archive}")
  _ocba_download_file("OBS prebuilt dependencies ${_prebuilt_version}" "${_prebuilt_url}" "${_prebuilt_hash}" "${_prebuilt_archive}")
  _ocba_download_file("OBS Qt 6 dependencies ${_qt_version}" "${_qt_url}" "${_qt_hash}" "${_qt_archive}")

  _ocba_extract_archive("OBS Studio ${_obs_version} sources" "${_obs_archive}" "${_obs_hash}" "${_obs_extract_root}")
  _ocba_extract_archive("OBS prebuilt dependencies ${_prebuilt_version}" "${_prebuilt_archive}" "${_prebuilt_hash}" "${_prebuilt_root}")
  _ocba_extract_archive("OBS Qt 6 dependencies ${_qt_version}" "${_qt_archive}" "${_qt_hash}" "${_qt_root}")
  _ocba_find_obs_source_root("${_obs_extract_root}" _obs_source_root)

  _ocba_find_latest_windows_sdk(_windows_sdk_version)
  message(STATUS "Using Windows SDK ${_windows_sdk_version} for the nested OBS SDK build")

  set(_sdk_key "${_obs_hash}|${_prebuilt_hash}|${_qt_hash}|${CMAKE_GENERATOR}|${CMAKE_CXX_COMPILER_ID}|${CMAKE_CXX_COMPILER_VERSION}|${_windows_sdk_version}")
  set(_sdk_stamp "${_obs_sdk_root}/.ocba-sdk-key")
  set(_installed_sdk_key "")
  if(EXISTS "${_sdk_stamp}")
    file(READ "${_sdk_stamp}" _installed_sdk_key)
    string(STRIP "${_installed_sdk_key}" _installed_sdk_key)
  endif()

  _ocba_locate_package_config("${_obs_sdk_root}" "libobsConfig.cmake" _libobs_config_dir)
  _ocba_locate_package_config("${_obs_sdk_root}" "obs-frontend-apiConfig.cmake" _frontend_config_dir)

  if(NOT _libobs_config_dir OR NOT _frontend_config_dir OR NOT "${_installed_sdk_key}" STREQUAL "${_sdk_key}")
    message(STATUS "Preparing the minimal OBS ${_obs_version} Development SDK")
    message(STATUS "Dependency compilation is limited to ${_dependency_build_jobs} job(s)")

    file(REMOVE_RECURSE "${_obs_build_root}" "${_obs_sdk_root}")
    file(MAKE_DIRECTORY "${_obs_build_root}" "${_obs_sdk_root}")

    set(_dependency_prefix "${_prebuilt_root};${_qt_root}")
    # CMake list expansion would otherwise split a semicolon-separated prefix
    # into multiple process arguments. Escape it before storing the command.
    string(REPLACE ";" "\\;" _dependency_prefix_argument "${_dependency_prefix}")
    set(
      _configure_command
      "${CMAKE_COMMAND}"
      -S "${_obs_source_root}"
      -B "${_obs_build_root}"
      -G "${CMAKE_GENERATOR}"
      "-DOBS_CMAKE_VERSION:STRING=3.0.0"
      "-DOBS_VERSION_OVERRIDE:STRING=${_obs_version}"
      # OBS 32 validates CMAKE_SYSTEM_VERSION as the Windows SDK version.
      # Without this explicit value, nested CMake may inherit the Windows 10
      # host build number (for example 10.0.19045.0) and incorrectly report
      # that the installed SDK is too old even when 10.0.22621.0+ is present.
      "-DCMAKE_SYSTEM_VERSION:STRING=${_windows_sdk_version}"
      "-DENABLE_PLUGINS:BOOL=OFF"
      "-DENABLE_FRONTEND:BOOL=OFF"
      "-DCMAKE_ENABLE_SCRIPTING:BOOL=OFF"
      "-DENABLE_BROWSER:BOOL=OFF"
      "-DENABLE_AJA:BOOL=OFF"
      "-DENABLE_DECKLINK:BOOL=OFF"
      "-DENABLE_VLC:BOOL=OFF"
      "-DENABLE_WEBRTC:BOOL=OFF"
      "-DCMAKE_PREFIX_PATH:STRING=${_dependency_prefix_argument}"
    )

    get_property(_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(_multi_config)
      list(APPEND _configure_command "-DCMAKE_CONFIGURATION_TYPES:STRING=Release")
    else()
      list(APPEND _configure_command "-DCMAKE_BUILD_TYPE:STRING=Release")
    endif()

    if(CMAKE_GENERATOR MATCHES "^Visual Studio")
      list(APPEND _configure_command -A "x64,version=${_windows_sdk_version}")
    else()
      if(CMAKE_C_COMPILER)
        list(APPEND _configure_command "-DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}")
      endif()
      if(CMAKE_CXX_COMPILER)
        list(APPEND _configure_command "-DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}")
      endif()
      if(CMAKE_RC_COMPILER)
        list(APPEND _configure_command "-DCMAKE_RC_COMPILER:FILEPATH=${CMAKE_RC_COMPILER}")
      endif()
      if(CMAKE_MAKE_PROGRAM)
        list(APPEND _configure_command "-DCMAKE_MAKE_PROGRAM:FILEPATH=${CMAKE_MAKE_PROGRAM}")
      endif()
    endif()

    execute_process(
      COMMAND "${CMAKE_COMMAND}" -E env
              "WindowsSDKVersion=${_windows_sdk_version}\\"
              ${_configure_command}
      RESULT_VARIABLE _configure_result
      COMMAND_ECHO STDOUT
    )
    if(NOT _configure_result EQUAL 0)
      message(FATAL_ERROR "Configuring the minimal OBS SDK failed with exit code ${_configure_result}")
    endif()

    set(
      _build_command
      "${CMAKE_COMMAND}" --build "${_obs_build_root}"
      --config Release
      --target obs-frontend-api
      --parallel "${_dependency_build_jobs}"
    )
    if(CMAKE_GENERATOR MATCHES "^Visual Studio")
      list(
        APPEND _build_command --
        "/m:${_dependency_build_jobs}"
        "/p:CL_MPCount=${_dependency_build_jobs}"
        "/p:UseMultiToolTask=false"
        "/p:EnforceProcessCountAcrossBuilds=true"
      )
    endif()

    execute_process(
      COMMAND "${CMAKE_COMMAND}" -E env
              "CMAKE_BUILD_PARALLEL_LEVEL=${_dependency_build_jobs}"
              ${_build_command}
      RESULT_VARIABLE _build_result
      COMMAND_ECHO STDOUT
    )
    if(NOT _build_result EQUAL 0)
      message(FATAL_ERROR "Building libobs/obs-frontend-api failed with exit code ${_build_result}")
    endif()

    execute_process(
      COMMAND "${CMAKE_COMMAND}" --install "${_obs_build_root}"
              --component Development
              --config Release
              --prefix "${_obs_sdk_root}"
      RESULT_VARIABLE _install_result
      COMMAND_ECHO STDOUT
    )
    if(NOT _install_result EQUAL 0)
      message(FATAL_ERROR "Installing the minimal OBS SDK failed with exit code ${_install_result}")
    endif()

    _ocba_locate_package_config("${_obs_sdk_root}" "libobsConfig.cmake" _libobs_config_dir)
    _ocba_locate_package_config("${_obs_sdk_root}" "obs-frontend-apiConfig.cmake" _frontend_config_dir)
    if(NOT _libobs_config_dir OR NOT _frontend_config_dir)
      message(FATAL_ERROR "The OBS Development install completed, but its CMake package files were not found")
    endif()
    file(WRITE "${_sdk_stamp}" "${_sdk_key}\n")
  else()
    message(STATUS "Minimal OBS ${_obs_version} Development SDK is already ready")
  endif()

  set(_qt_config_dir "${_qt_root}/lib/cmake/Qt6")
  if(NOT EXISTS "${_qt_config_dir}/Qt6Config.cmake")
    message(FATAL_ERROR "Qt6Config.cmake was not found after extracting ${_qt_filename}")
  endif()

  list(PREPEND CMAKE_PREFIX_PATH "${_obs_sdk_root}" "${_prebuilt_root}" "${_qt_root}")
  list(REMOVE_DUPLICATES CMAKE_PREFIX_PATH)
  set(CMAKE_PREFIX_PATH "${CMAKE_PREFIX_PATH}" CACHE STRING "CMake package search prefixes" FORCE)
  set(libobs_DIR "${_libobs_config_dir}" CACHE PATH "libobs package directory" FORCE)
  set(obs-frontend-api_DIR "${_frontend_config_dir}" CACHE PATH "OBS frontend API package directory" FORCE)
  set(Qt6_DIR "${_qt_config_dir}" CACHE PATH "Qt 6 package directory" FORCE)

  message(STATUS "OBS SDK ready: ${_obs_sdk_root}")
endfunction()

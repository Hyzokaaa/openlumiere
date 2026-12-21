# SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.28)

project(OpenLumiere
    VERSION 0.1.0
    DESCRIPTION "Desktop video player built on libmpv"
    LANGUAGES CXX)
# The Dock's recent documents (src/platform) are an AppKit API.
if(APPLE)
    enable_language(OBJCXX)
endif()

# Pre-release label shown with the version ("-beta.1"); empty for a final
# release. The release command keeps it and the tag in step.
set(OL_VERSION_SUFFIX "-beta.6")
set(OL_VERSION "${PROJECT_VERSION}${OL_VERSION_SUFFIX}")
# Experimental builds (CI, every push to main) write the number of commits
# on main to build-number: "0.1.0-beta.3+dev.40", newer than 0.1.0-beta.3.
if(EXISTS "${CMAKE_SOURCE_DIR}/build-number")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/build-number")
    file(STRINGS "${CMAKE_SOURCE_DIR}/build-number" OL_BUILD_NUMBER LIMIT_COUNT 1 REGEX "^[1-9][0-9]*$")
    if(NOT OL_BUILD_NUMBER)
        message(FATAL_ERROR "build-number must hold a positive number")
    endif()
    string(APPEND OL_VERSION "+dev.${OL_BUILD_NUMBER}")
endif()
# The experimental Linux build is an app of its own ("….Devel"), installed
# next to the regular one: Flatpak cannot switch an installed app's channel.
set(OL_APP_ID "io.github.hyzokaaa.OpenLumiere" CACHE STRING "Application id (Linux desktop file, Flatpak)")
if(OL_APP_ID MATCHES "\\.Devel$")
    set(OL_APP_NAME "OpenLumière Experimental")
else()
    set(OL_APP_NAME "OpenLumière")
endif()
message(STATUS "${OL_APP_NAME} ${OL_VERSION} (${OL_APP_ID})")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

# Executables (app and tests) in one place. Also avoids a clash between the
# "openlumiere" binary and QML module "OpenLumiere/" directories on
# case-insensitive file systems (macOS).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

option(OL_BUILD_TESTS "Build the test suite" ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick OpenGL Sql Test QuickTest LinguistTools)
qt_standard_project_setup(REQUIRES 6.8)

# libmpv: pkg-config on Linux/macOS; on Windows point MPV_DIR at an
# unpacked dev package (include/mpv/*.h plus an import library).
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(MPV IMPORTED_TARGET mpv>=2.3)
endif()
if(TARGET PkgConfig::MPV)
    add_library(ol_mpv ALIAS PkgConfig::MPV)
else()
    find_path(MPV_INCLUDE_DIR mpv/client.h HINTS "${MPV_DIR}/include" REQUIRED)
    find_library(MPV_LIBRARY NAMES mpv libmpv HINTS "${MPV_DIR}/lib" "${MPV_DIR}" REQUIRED)
    add_library(ol_mpv UNKNOWN IMPORTED)
    set_target_properties(ol_mpv PROPERTIES
        IMPORTED_LOCATION "${MPV_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${MPV_INCLUDE_DIR}")
endif()

add_subdirectory(src/core)
add_subdirectory(src/rpc)
add_subdirectory(src/backend-mpv)
add_subdirectory(src/platform)
add_subdirectory(src/ui/vm)
add_subdirectory(src/ui/qml)
add_subdirectory(src/app)

if(OL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

cmake_minimum_required(VERSION 3.20)

project(nixja LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# https://discourse.cmake.org/t/cmake-4-1-2-not-propagating-include-directories-to-target-when-linking-with-public-compile-commands-json/15432/2
set(CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES "")

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" NIXJA_VERSION)
string(STRIP "${NIXJA_VERSION}" NIXJA_VERSION)

find_package(LLVM CONFIG REQUIRED)
find_package(Clang CONFIG REQUIRED)

find_package(argparse CONFIG REQUIRED)

find_package(Boost REQUIRED)

find_package(PkgConfig REQUIRED)
pkg_check_modules(TREE_SITTER REQUIRED IMPORTED_TARGET tree-sitter)
pkg_check_modules(TREE_SITTER_BASH REQUIRED IMPORTED_TARGET tree-sitter-bash)

find_package(nlohmann_json CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
pkg_check_modules(NIX_STORE REQUIRED IMPORTED_TARGET nix-store)

find_path(NINJA_INCLUDE_DIR NAMES ninja/state.h REQUIRED)
find_library(NINJA_LIBRARY NAMES ninja REQUIRED)
find_path(PATCHELF_INCLUDE_DIR NAMES libpatchelf.h REQUIRED)
find_library(PATCHELF_LIBRARY NAMES patchelf REQUIRED)

add_library(libninja STATIC IMPORTED)
set_target_properties(libninja PROPERTIES
    IMPORTED_LOCATION "${NINJA_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${NINJA_INCLUDE_DIR}/ninja")
add_library(libpatchelf STATIC IMPORTED)
set_target_properties(libpatchelf PROPERTIES
    IMPORTED_LOCATION "${PATCHELF_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${PATCHELF_INCLUDE_DIR}")
add_library(expected_fs INTERFACE)
add_library(expected_fs::expected_fs ALIAS expected_fs)
target_include_directories(expected_fs INTERFACE "${CMAKE_SOURCE_DIR}/external")

set(nixjaScanDeps "./nixja-scan-deps" CACHE STRING "Path to nixja-scan-deps")
set(nixjaTask "./nixja-task" CACHE STRING "Path to nixja-task")

set(NIXJA_BUILD_COMPONENT "all" CACHE STRING "Component to build (all, nixja, nixja-scan-deps, or nixja-task)")
set_property(CACHE NIXJA_BUILD_COMPONENT PROPERTY STRINGS all nixja nixja-scan-deps nixja-task)
if(NOT NIXJA_BUILD_COMPONENT MATCHES "^(all|nixja|nixja-scan-deps|nixja-task)$")
    message(FATAL_ERROR "Unknown NIXJA_BUILD_COMPONENT: ${NIXJA_BUILD_COMPONENT}")
endif()

add_subdirectory(src/common)

if(NIXJA_BUILD_COMPONENT STREQUAL "all" OR NIXJA_BUILD_COMPONENT STREQUAL "nixja")
    add_subdirectory(src/nixja)
endif()
if(NIXJA_BUILD_COMPONENT STREQUAL "all" OR NIXJA_BUILD_COMPONENT STREQUAL "nixja-scan-deps")
    add_subdirectory(external/clang-scan-deps)
    add_subdirectory(src/nixja-scan-deps)
endif()
if(NIXJA_BUILD_COMPONENT STREQUAL "all" OR NIXJA_BUILD_COMPONENT STREQUAL "nixja-task")
    add_subdirectory(src/nixja-task)
endif()

option(NIXJA_BUILD_TESTS "Build nixja tests" ON)
if(NIXJA_BUILD_TESTS)
    if(NOT NIXJA_BUILD_COMPONENT STREQUAL "all")
        message(FATAL_ERROR "NIXJA_BUILD_TESTS requires NIXJA_BUILD_COMPONENT=all")
    endif()
    enable_testing()
    add_subdirectory(tests)
endif()

set(EXAMPLE_BINARIES)
foreach(target IN ITEMS nixja nixja-scan-deps nixja-task)
    if(NOT TARGET ${target})
        continue()
    endif()
    set(example_binary "${CMAKE_SOURCE_DIR}/tests/data/${target}")
    add_custom_command(
        OUTPUT "${example_binary}"
        COMMAND ${CMAKE_COMMAND} -E rm -f "${example_binary}"
        COMMAND ${CMAKE_COMMAND} -E create_hardlink
            "$<TARGET_FILE:${target}>" "${example_binary}"
        DEPENDS ${target}
        VERBATIM
    )
    list(APPEND EXAMPLE_BINARIES "${example_binary}")
endforeach()

add_custom_target(refresh-example-binaries ALL
    DEPENDS ${EXAMPLE_BINARIES}
)

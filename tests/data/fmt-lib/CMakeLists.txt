cmake_minimum_required(VERSION 3.20)

project(hello LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# https://discourse.cmake.org/t/cmake-4-1-2-not-propagating-include-directories-to-target-when-linking-with-public-compile-commands-json/15432/2
set(CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES "")

find_package(fmt CONFIG REQUIRED)

add_executable(hello main.cpp)

target_link_libraries(hello PRIVATE fmt::fmt)

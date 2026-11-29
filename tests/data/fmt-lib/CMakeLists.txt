cmake_minimum_required(VERSION 3.20)

project(hello LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(fmt CONFIG REQUIRED)

add_executable(hello main.cpp)

target_link_libraries(hello PRIVATE fmt::fmt)

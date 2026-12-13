cmake_minimum_required(VERSION 3.28)
project(example_cpp_modules LANGUAGES CXX)

add_executable(hello main.cpp)
target_compile_features(hello PRIVATE cxx_std_20)
target_sources(hello PRIVATE FILE_SET CXX_MODULES FILES greeting.cppm)

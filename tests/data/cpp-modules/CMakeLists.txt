cmake_minimum_required(VERSION 3.28)
project(example_cpp_modules LANGUAGES CXX)

add_executable(main main.cpp)
target_compile_features(main PRIVATE cxx_std_20)
target_sources(main PRIVATE FILE_SET CXX_MODULES FILES greeting.cppm)

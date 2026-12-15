cmake_minimum_required(VERSION 3.20)
project(example_hello LANGUAGES CXX)

add_executable(main main.cpp)
target_compile_features(main PRIVATE cxx_std_14)

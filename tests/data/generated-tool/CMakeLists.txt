cmake_minimum_required(VERSION 3.20)
project(generated_tool LANGUAGES CXX)

add_executable(generator generator.cpp)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated.cpp"
    COMMAND "$<TARGET_FILE:generator>" "${CMAKE_CURRENT_BINARY_DIR}/generated.cpp"
    DEPENDS generator
    VERBATIM)
add_executable(main "${CMAKE_CURRENT_BINARY_DIR}/generated.cpp")

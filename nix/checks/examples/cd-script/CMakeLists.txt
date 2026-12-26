cmake_minimum_required(VERSION 3.20)
project(cd_script LANGUAGES C)

add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated.c"
    COMMAND src/inline.sh "${CMAKE_CURRENT_BINARY_DIR}/generated.c"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS src/inline.sh src/message.txt
    VERBATIM)
add_executable(main "${CMAKE_CURRENT_BINARY_DIR}/generated.c")

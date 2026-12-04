add_library(clang-scan-deps-lib STATIC ClangScanDeps.cpp)

target_include_directories(clang-scan-deps-lib
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}
        ${LLVM_INCLUDE_DIRS}
        ${CLANG_INCLUDE_DIRS})

target_link_libraries(clang-scan-deps-lib PUBLIC clang-cpp LLVM)

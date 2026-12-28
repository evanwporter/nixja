cmake_minimum_required(VERSION 3.20)
project(cmake_install CXX)

add_executable(example main.cpp)
install(TARGETS example RUNTIME DESTINATION bin)

cmake_minimum_required(VERSION 3.16)
project(obj_viewer LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)

add_executable(obj_viewer main.cpp)

target_link_libraries(obj_viewer PRIVATE engine)

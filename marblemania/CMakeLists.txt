cmake_minimum_required(VERSION 3.16)
project(marblemania LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)

add_executable(marblemania main.cpp)

target_link_libraries(marblemania PRIVATE engine)

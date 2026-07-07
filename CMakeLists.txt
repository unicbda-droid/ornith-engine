cmake_minimum_required(VERSION 3.20)
project(ornith-engine VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── Engine Library ───────────────────────────────────────
add_subdirectory(engine)

# ── Demo Projects ────────────────────────────────────────
option(BUILD_CHARACTER7 "Build character7 viewer" ON)
option(BUILD_ENGINE_TESTS "Build engine unit tests" ON)
option(BUILD_MARBLEMANIA "Build MarbleMania example" ON)
option(BUILD_OBJ_VIEWER "Build OBJ viewer" OFF)
option(BUILD_LEGACY "Build legacy projects (char1-6)" OFF)

if(BUILD_CHARACTER7)
    add_subdirectory(character7)
endif()

if(BUILD_ENGINE_TESTS)
    add_executable(engine_test engine/test_animtree.cpp)
    target_link_libraries(engine_test PRIVATE engine)
endif()

if(BUILD_MARBLEMANIA)
    add_subdirectory(marblemania)
endif()

if(BUILD_OBJ_VIEWER)
    add_subdirectory(obj_viewer)
endif()

if(BUILD_LEGACY)
    foreach(n 1 2 3 4 5 6)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/character${n}/CMakeLists.txt")
            add_subdirectory(character${n})
        endif()
    endforeach()
endif()

# ── Install ──────────────────────────────────────────────
install(TARGETS engine DESTINATION lib)
install(DIRECTORY engine/include/engine DESTINATION include)

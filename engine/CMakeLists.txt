cmake_minimum_required(VERSION 3.16)
project(engine LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── Compiler-Erkennung ───────────────────────────────────
if(CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
    set(VCPKG_DIR "C:/Users/ionco/vcpkg/installed/x64-windows")
    set(glfw3_DIR "${VCPKG_DIR}/share/glfw3")
    find_package(glfw3 REQUIRED)
    set(GLEW_INCLUDE_DIR "${VCPKG_DIR}/include")
    set(GLEW_LIBRARY "${VCPKG_DIR}/lib/glew32.lib")
    set(ENGINE_LIBS glfw ${GLEW_LIBRARY} opengl32 winmm)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    find_package(glfw3 REQUIRED)
    find_package(GLEW REQUIRED)
    find_package(OpenGL REQUIRED)
    set(ENGINE_LIBS glfw GLEW::GLEW OpenGL::GL)
endif()

# ── Engine Library ───────────────────────────────────────
add_library(engine STATIC
    src/Math.cpp
    src/Shader.cpp
    src/Texture.cpp
    src/stb_image_impl.cpp
    src/App.cpp
    src/Input.cpp
    src/Scene.cpp
    src/Animation.cpp
    src/Skeleton.cpp
    src/AnimTree.cpp
    src/ECS.cpp
    src/Profiler.cpp
    src/Physics.cpp
)

target_include_directories(engine
    PUBLIC include
    PRIVATE ${GLEW_INCLUDE_DIR}
)

target_link_libraries(engine PUBLIC ${ENGINE_LIBS})

# ── Compiler-Flags ───────────────────────────────────────
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(engine PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

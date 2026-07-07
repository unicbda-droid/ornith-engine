#include "engine/App.h"
#include <cstdio>

bool App::init(const char* title, int width, int height) {
    fbW = width; fbH = height;
    if (!glfwInit()) { fprintf(stderr, "glfwInit failed\n"); return false; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    window = glfwCreateWindow(fbW, fbH, title, nullptr, nullptr);
    if (!window) { glfwTerminate(); return false; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (glewInit() != GLEW_OK) { fprintf(stderr, "glewInit failed\n"); return false; }
    return true;
}

void App::run() {
    setup();
    double last = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        dt = (float)(now - last);
        last = now;
        update(dt);
        render();
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    shutdown();
    glfwTerminate();
}

double App::time() const { return glfwGetTime(); }

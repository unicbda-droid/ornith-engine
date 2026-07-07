#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <string>

struct App {
    GLFWwindow* window = nullptr;
    int fbW = 1024, fbH = 768;
    float dt = 0;

    bool init(const char* title = "Engine", int width = 1024, int height = 768);
    void run();
    virtual void setup() {}
    virtual void update(float dt) { (void)dt; }
    virtual void render() {}
    virtual void shutdown() {}
    virtual ~App() {}

    double time() const;
};

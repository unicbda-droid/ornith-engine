#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <array>

struct Input {
    static std::array<bool, 512> keys;
    static std::array<bool, 8> mouse_buttons;
    static double mouse_x, mouse_y;
    static double scroll_y;
    static bool mouse_captured;

    static void init(GLFWwindow* window);
    static void poll();
    static bool key(int k) { return k >= 0 && k < 512 && keys[k]; }
    static bool key_pressed(int k);
    static bool mouse(int b) { return b >= 0 && b < 8 && mouse_buttons[b]; }
    static void capture_mouse(GLFWwindow* w, bool capture);
};

#include "engine/Input.h"
#include <array>

std::array<bool, 512> Input::keys = {};
std::array<bool, 8> Input::mouse_buttons = {};
double Input::mouse_x = 0, Input::mouse_y = 0;
double Input::scroll_y = 0;
bool Input::mouse_captured = false;

static void key_callback(GLFWwindow*, int key, int, int action, int) {
    if (key >= 0 && key < 512) {
        if (action == GLFW_PRESS) Input::keys[key] = true;
        else if (action == GLFW_RELEASE) Input::keys[key] = false;
    }
}

static void cursor_callback(GLFWwindow*, double x, double y) {
    Input::mouse_x = x; Input::mouse_y = y;
}

static void mouse_button_callback(GLFWwindow*, int button, int action, int) {
    if (button >= 0 && button < 8) {
        if (action == GLFW_PRESS) Input::mouse_buttons[button] = true;
        else if (action == GLFW_RELEASE) Input::mouse_buttons[button] = false;
    }
}

static void scroll_callback(GLFWwindow*, double, double yoffset) {
    Input::scroll_y += yoffset;
}

void Input::init(GLFWwindow* window) {
    glfwSetKeyCallback(window, key_callback);
    glfwSetCursorPosCallback(window, cursor_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);
}

void Input::poll() { scroll_y = 0; }

bool Input::key_pressed(int k) {
    if (k < 0 || k >= 512) return false;
    bool v = keys[k];
    if (v) keys[k] = false;
    return v;
}

void Input::capture_mouse(GLFWwindow* w, bool capture) {
    mouse_captured = capture;
    glfwSetInputMode(w, GLFW_CURSOR, capture ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
}

#pragma once
#include <vector>
#include <string>
#include "Math.h"

struct SceneNode {
    std::string name;
    int parent = -1;
    vec3 pos{ 0,0,0 };
    vec3 rot{ 0,0,0 };
    vec3 scl{ 1,1,1 };
    mat4 local;
    mat4 world;
};

struct Scene {
    std::vector<SceneNode> nodes;

    int add_node(const std::string& name, int parent = -1);
    void update();
    void debug_print() const;
};

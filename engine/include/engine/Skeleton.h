#pragma once
#include <vector>
#include <string>
#include "Math.h"

struct Bone {
    std::string name;
    int parent = -1;
    mat4 inv_bind;
    mat4 world;
    mat4 skin;
};

struct Skeleton {
    std::vector<Bone> bones;
    std::vector<int> joint_parents;

    int add(const std::string& name, int parent = -1);
    void compute_world(Skeleton& out);
    void compute_skin();
    void debug_print() const;
};

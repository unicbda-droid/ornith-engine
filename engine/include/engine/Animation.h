#pragma once
#include <vector>
#include "Math.h"
#include "Scene.h"

struct KeyVec3 {
    float time;
    vec3 value;
};

struct KeyQuat {
    float time;
    quat value;
};

struct AnimChannel {
    int node = -1;
    std::vector<KeyVec3> trans_keys;
    std::vector<KeyQuat> rot_keys;
    std::vector<KeyVec3> scale_keys;
};

struct Animation {
    std::vector<AnimChannel> channels;
    float duration = 1;
    bool loop = true;

    void eval(float t, Scene& scene) const;
};

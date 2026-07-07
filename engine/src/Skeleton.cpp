#include "engine/Skeleton.h"
#include <cstdio>

int Skeleton::add(const std::string& name, int parent) {
    Bone b;
    b.name = name;
    b.parent = parent;
    bones.push_back(b);
    return (int)bones.size() - 1;
}

void Skeleton::compute_world(Skeleton& out) {
    out.bones.resize(bones.size());
    for (size_t i = 0; i < bones.size(); i++) {
        out.bones[i].name = bones[i].name;
        out.bones[i].parent = bones[i].parent;
        out.bones[i].inv_bind = bones[i].inv_bind;
        out.bones[i].world = bones[i].world;
        if (bones[i].parent >= 0) {
            out.bones[i].world = out.bones[bones[i].parent].world * bones[i].world;
        }
    }
}

void Skeleton::compute_skin() {
    for (auto& b : bones) {
        b.skin = b.world * b.inv_bind;
    }
}

void Skeleton::debug_print() const {
    for (size_t i = 0; i < bones.size(); i++) {
        fprintf(stderr, "  [%zu] '%s' parent=%d\n", i, bones[i].name.c_str(), bones[i].parent);
    }
}

#include "engine/Scene.h"
#include <cstdio>

int Scene::add_node(const std::string& name, int parent) {
    SceneNode n;
    n.name = name;
    n.parent = parent;
    nodes.push_back(n);
    return (int)nodes.size() - 1;
}

void Scene::update() {
    for (size_t i = 0; i < nodes.size(); i++) {
        SceneNode& n = nodes[i];
        n.local = mat4::trans(n.pos) * mat4::rot_x(n.rot.x) * mat4::rot_y(n.rot.y) * mat4::rot_z(n.rot.z) * mat4::scale(n.scl);
        if (n.parent >= 0) n.world = nodes[n.parent].world * n.local;
        else n.world = n.local;
    }
}

void Scene::debug_print() const {
    for (size_t i = 0; i < nodes.size(); i++) {
        fprintf(stderr, "  [%zu] '%s' parent=%d pos=(%.2f,%.2f,%.2f)\n",
            i, nodes[i].name.c_str(), nodes[i].parent,
            nodes[i].pos.x, nodes[i].pos.y, nodes[i].pos.z);
    }
}

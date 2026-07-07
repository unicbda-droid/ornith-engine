#pragma once
#include <vector>
#include "engine/Entity.h"
#include "engine/Math.h"

struct AABB {
    vec3 min{0,0,0}, max{0,0,0};
    vec3 center() const { return (min + max) * 0.5f; }
    vec3 size() const { return max - min; }
};

struct Ray {
    vec3 origin{0,0,0};
    vec3 dir{0,0,-1};
};

struct HitResult {
    bool hit = false;
    float t = 0;
    vec3 point{0,0,0};
    vec3 normal{0,1,0};
    uint64_t entity_id = 0;
};

class PhysicsComponent : public Component {
public:
    PhysicsComponent(uint64_t eid, const AABB& box)
        : Component(eid), aabb(box) {}

    AABB aabb;
    vec3 velocity{0,0,0};
    bool use_gravity = true;
    bool is_static = false;
};

bool ray_aabb(const Ray& ray, const AABB& aabb, float& t);
bool aabb_aabb(const AABB& a, const AABB& b);
AABB aabb_combined(const AABB& a, const AABB& b);
void aabb_push_apart(AABB& a, AABB& b, vec3& push_a, vec3& push_b);

class PhysicsSystem {
public:
    void update(std::vector<Entity*>& entities, float dt);
    HitResult raycast(const Ray& ray, const std::vector<Entity*>& entities);

    vec3 gravity{0, -9.81f, 0};
};

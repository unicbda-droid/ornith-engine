#include "engine/Physics.h"
#include <algorithm>
#include <limits>

bool ray_aabb(const Ray& ray, const AABB& aabb, float& t) {
    float tmin = -std::numeric_limits<float>::max();
    float tmax = std::numeric_limits<float>::max();

    for (int i = 0; i < 3; ++i) {
        float inv_d = 1.0f / (&ray.dir.x)[i];
        float t1 = ((&aabb.min.x)[i] - (&ray.origin.x)[i]) * inv_d;
        float t2 = ((&aabb.max.x)[i] - (&ray.origin.x)[i]) * inv_d;
        if (inv_d < 0) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmax < tmin) return false;
    }
    t = tmin;
    return t >= 0;
}

bool aabb_aabb(const AABB& a, const AABB& b) {
    return (a.min.x < b.max.x && a.max.x > b.min.x &&
            a.min.y < b.max.y && a.max.y > b.min.y &&
            a.min.z < b.max.z && a.max.z > b.min.z);
}

AABB aabb_combined(const AABB& a, const AABB& b) {
    return {
        {std::min(a.min.x, b.min.x), std::min(a.min.y, b.min.y), std::min(a.min.z, b.min.z)},
        {std::max(a.max.x, b.max.x), std::max(a.max.y, b.max.y), std::max(a.max.z, b.max.z)}
    };
}

void aabb_push_apart(AABB& a, AABB& b, vec3& push_a, vec3& push_b) {
    vec3 overlap = {
        std::min(a.max.x, b.max.x) - std::max(a.min.x, b.min.x),
        std::min(a.max.y, b.max.y) - std::max(a.min.y, b.min.y),
        std::min(a.max.z, b.max.z) - std::max(a.min.z, b.min.z)
    };
    float min_overlap = std::min({overlap.x, overlap.y, overlap.z});
    push_a = push_b = {0,0,0};
    if (min_overlap == overlap.x) {
        float sign = (a.center().x < b.center().x) ? -1.0f : 1.0f;
        push_a.x = sign * overlap.x * 0.5f;
        push_b.x = -sign * overlap.x * 0.5f;
    } else if (min_overlap == overlap.y) {
        float sign = (a.center().y < b.center().y) ? -1.0f : 1.0f;
        push_a.y = sign * overlap.y * 0.5f;
        push_b.y = -sign * overlap.y * 0.5f;
    } else {
        float sign = (a.center().z < b.center().z) ? -1.0f : 1.0f;
        push_a.z = sign * overlap.z * 0.5f;
        push_b.z = -sign * overlap.z * 0.5f;
    }
    a.min = a.min + push_a; a.max = a.max + push_a;
    b.min = b.min + push_b; b.max = b.max + push_b;
}

void PhysicsSystem::update(std::vector<Entity*>& entities, float dt) {
    for (auto* e : entities) {
        auto* pc = e->get_component<PhysicsComponent>();
        if (!pc || pc->is_static) continue;

        if (pc->use_gravity)
            pc->velocity = pc->velocity + gravity * dt;

        vec3 delta = pc->velocity * dt;
        pc->aabb.min = pc->aabb.min + delta;
        pc->aabb.max = pc->aabb.max + delta;
    }

    for (size_t i = 0; i < entities.size(); ++i) {
        auto* a = entities[i]->get_component<PhysicsComponent>();
        if (!a) continue;
        for (size_t j = i + 1; j < entities.size(); ++j) {
            auto* b = entities[j]->get_component<PhysicsComponent>();
            if (!b) continue;
            if (a->is_static && b->is_static) continue;
            if (aabb_aabb(a->aabb, b->aabb)) {
                vec3 pa, pb;
                aabb_push_apart(a->aabb, b->aabb, pa, pb);
                if (!a->is_static) a->velocity = {0,0,0};
                if (!b->is_static) b->velocity = {0,0,0};
            }
        }
    }
}

HitResult PhysicsSystem::raycast(const Ray& ray, const std::vector<Entity*>& entities) {
    HitResult best;
    float best_t = std::numeric_limits<float>::max();
    for (auto* e : entities) {
        auto* pc = e->get_component<PhysicsComponent>();
        if (!pc) continue;
        float t;
        if (ray_aabb(ray, pc->aabb, t) && t < best_t) {
            best_t = t;
            best.hit = true;
            best.t = t;
            best.point = ray.origin + ray.dir * t;
            best.normal = {0,1,0};
            best.entity_id = e->get_id();
        }
    }
    return best;
}

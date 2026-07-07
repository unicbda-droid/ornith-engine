#pragma once
#include <vector>
#include <unordered_map>
#include <memory>
#include <cstdint>
#include "engine/Entity.h"
#include "engine/Component.h"
#include "engine/System.h"

class EntityManager {
public:
    static EntityManager& instance() {
        static EntityManager em;
        return em;
    }

    Entity* create();
    void destroy(Entity* entity);
    std::vector<Entity*>& all() { return entities_; }

private:
    EntityManager() = default;
    uint64_t next_id_ = 1;
    std::vector<Entity*> entities_;
};

class SystemManager {
public:
    static SystemManager& instance() {
        static SystemManager sm;
        return sm;
    }

    template<typename T, typename... Args>
    T* add(Args&&... args) {
        auto sys = std::make_unique<T>(std::forward<Args>(args)...);
        T* ptr = sys.get();
        systems_.push_back(std::move(sys));
        return ptr;
    }

    void update_all(float dt);

private:
    SystemManager() = default;
    std::vector<std::unique_ptr<System>> systems_;
};

#include "engine/ECS.h"

// --- Entity ---
template<typename T, typename... Args>
T* Entity::add_component(Args&&... args) {
    int tid = Component::type_id<T>();
    auto comp = std::make_unique<T>(id_, std::forward<Args>(args)...);
    T* ptr = comp.get();
    components_[tid] = std::move(comp);
    return ptr;
}

template<typename T>
T* Entity::get_component() {
    int tid = Component::type_id<T>();
    auto it = components_.find(tid);
    return it != components_.end() ? static_cast<T*>(it->second.get()) : nullptr;
}

template<typename T>
bool Entity::has_component() const {
    int tid = Component::type_id<T>();
    return components_.count(tid) > 0;
}

// --- EntityManager ---
Entity* EntityManager::create() {
    auto entity = std::make_unique<Entity>(next_id_++);
    Entity* ptr = entity.get();
    entities_.push_back(ptr);
    entity.release();
    return ptr;
}

void EntityManager::destroy(Entity* entity) {
    for (size_t i = 0; i < entities_.size(); ++i) {
        if (entities_[i] == entity) {
            delete entity;
            entities_.erase(entities_.begin() + i);
            return;
        }
    }
}

// --- SystemManager ---
void SystemManager::update_all(float dt) {
    auto& entities = EntityManager::instance().all();
    for (auto& sys : systems_) {
        if (sys->enabled()) {
            sys->update(entities, dt);
        }
    }
}

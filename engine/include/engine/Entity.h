#pragma once
#include <unordered_map>
#include <memory>
#include <cstdint>
#include "engine/Component.h"

class Entity {
public:
    explicit Entity(uint64_t id = 0) : id_(id) {}

    uint64_t get_id() const { return id_; }

    template<typename T, typename... Args>
    T* add_component(Args&&... args);

    template<typename T>
    T* get_component();

    template<typename T>
    bool has_component() const;

private:
    uint64_t id_;
    std::unordered_map<int, std::unique_ptr<Component>> components_;
};

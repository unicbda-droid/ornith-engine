#pragma once
#include <string>
#include <vector>
#include "engine/Entity.h"

class System {
public:
    explicit System(std::string name) : name_(std::move(name)) {}
    virtual ~System() = default;
    const std::string& name() const { return name_; }
    virtual void update(std::vector<Entity*>& entities, float dt) = 0;
    bool enabled() const { return enabled_; }
    void set_enabled(bool e) { enabled_ = e; }

private:
    std::string name_;
    bool enabled_ = true;
};

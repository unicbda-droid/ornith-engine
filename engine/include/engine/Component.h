#pragma once
#include <cstdint>

class Entity;

class Component {
public:
    explicit Component(uint64_t entity_id) : entity_id_(entity_id) {}
    virtual ~Component() = default;
    uint64_t get_entity_id() const { return entity_id_; }

    template<typename T>
    static int type_id() {
        static int id = next_id++;
        return id;
    }

protected:
    uint64_t entity_id_;

private:
    inline static int next_id = 0;
};

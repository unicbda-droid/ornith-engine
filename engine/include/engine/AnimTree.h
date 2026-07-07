#pragma once
#include <vector>
#include <string>
#include <functional>
#include "Math.h"
#include "Animation.h"

struct Pose {
    std::vector<vec3> positions;
    std::vector<quat> rotations;
    std::vector<vec3> scales;
    int size() const { return (int)positions.size(); }
    void resize(int n) { positions.resize(n); rotations.resize(n); scales.resize(n); }
    void blend(const Pose& other, float t);
    void copy_from(const Pose& src);
};

struct AnimClip {
    const Animation* anim = nullptr;
    float time = 0;
    float speed = 1;
    bool playing = true;

    void play(float dt, Pose& out) const;
};

struct AnimNode {
    virtual ~AnimNode() {}
    virtual void eval(float dt, Pose& out, Scene& scene) = 0;
    virtual void set_clip(int idx, const Animation* a) { (void)idx; (void)a; }
    virtual void trigger(const std::string& name) { (void)name; }
};

struct AnimNodeClip : AnimNode {
    AnimClip clip;
    void eval(float dt, Pose& out, Scene& scene) override;
    void set_clip(int idx, const Animation* a) override { (void)idx; clip.anim = a; }
};

struct BlendInput {
    AnimNode* node = nullptr;
    float weight = 0;
};

struct AnimNodeBlend : AnimNode {
    std::vector<BlendInput> inputs;
    void eval(float dt, Pose& out, Scene& scene) override;
};

struct AnimTransition {
    int from = -1, to = -1;
    std::string trigger_name;
    float blend_time = 0.2f;
    float timer = 0;
    bool active = false;
};

struct AnimState {
    std::string name;
    AnimNode* node = nullptr;
};

struct AnimNodeStateMachine : AnimNode {
    std::vector<AnimState> states;
    std::vector<AnimTransition> transitions;
    int current_state = 0;

    void eval(float dt, Pose& out, Scene& scene) override;
    void trigger(const std::string& name) override;
    int add_state(const std::string& name, AnimNode* node);
    void add_transition(int from, int to, const std::string& trigger, float blend = 0.2f);
};

struct AnimTree {
    std::vector<AnimNode*> nodes;
    AnimNode* root = nullptr;
    Pose pose;
    Scene* scene = nullptr;

    void eval(float dt);
    void set_scene(Scene* s) { scene = s; }
    ~AnimTree();
};

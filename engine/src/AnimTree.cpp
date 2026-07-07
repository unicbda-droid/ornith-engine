#include "engine/AnimTree.h"
#include <algorithm>
#include <cstdio>

// ======================== POSE ========================

void Pose::blend(const Pose& other, float t) {
    int n = std::min(size(), other.size());
    for (int i = 0; i < n; i++) {
        positions[i] = positions[i] * (1 - t) + other.positions[i] * t;
        rotations[i] = quat::slerp(rotations[i], other.rotations[i], t);
        scales[i] = scales[i] * (1 - t) + other.scales[i] * t;
    }
}

void Pose::copy_from(const Pose& src) {
    int n = src.size();
    resize(n);
    for (int i = 0; i < n; i++) {
        positions[i] = src.positions[i];
        rotations[i] = src.rotations[i];
        scales[i] = src.scales[i];
    }
}

// ======================== ANIM CLIP ========================

void AnimClip::play(float dt, Pose& out) const {
    if (!anim) return;
    float t = time;
    if (anim->loop && anim->duration > 0) {
        t = fmodf(t, anim->duration);
        if (t < 0) t += anim->duration;
    }
    if (t < 0) t = 0;
    if (t > anim->duration) t = anim->duration;

    out.resize((int)anim->channels.size());
    for (size_t i = 0; i < anim->channels.size(); i++) {
        auto& ch = anim->channels[i];
        out.positions[i] = { 0,0,0 };
        out.rotations[i] = quat();
        out.scales[i] = { 1,1,1 };

        if (!ch.trans_keys.empty()) {
            if (t <= ch.trans_keys[0].time) out.positions[i] = ch.trans_keys[0].value;
            else if (t >= ch.trans_keys.back().time) out.positions[i] = ch.trans_keys.back().value;
            else {
                for (size_t k = 0; k + 1 < ch.trans_keys.size(); k++) {
                    if (t >= ch.trans_keys[k].time && t <= ch.trans_keys[k + 1].time) {
                        float f = (t - ch.trans_keys[k].time) / (ch.trans_keys[k + 1].time - ch.trans_keys[k].time);
                        out.positions[i] = ch.trans_keys[k].value * (1 - f) + ch.trans_keys[k + 1].value * f;
                        break;
                    }
                }
            }
        }
        if (!ch.rot_keys.empty()) {
            if (t <= ch.rot_keys[0].time) out.rotations[i] = ch.rot_keys[0].value;
            else if (t >= ch.rot_keys.back().time) out.rotations[i] = ch.rot_keys.back().value;
            else {
                for (size_t k = 0; k + 1 < ch.rot_keys.size(); k++) {
                    if (t >= ch.rot_keys[k].time && t <= ch.rot_keys[k + 1].time) {
                        float f = (t - ch.rot_keys[k].time) / (ch.rot_keys[k + 1].time - ch.rot_keys[k].time);
                        out.rotations[i] = quat::slerp(ch.rot_keys[k].value, ch.rot_keys[k + 1].value, f);
                        break;
                    }
                }
            }
        }
        if (!ch.scale_keys.empty()) {
            if (t <= ch.scale_keys[0].time) out.scales[i] = ch.scale_keys[0].value;
            else if (t >= ch.scale_keys.back().time) out.scales[i] = ch.scale_keys.back().value;
            else {
                for (size_t k = 0; k + 1 < ch.scale_keys.size(); k++) {
                    if (t >= ch.scale_keys[k].time && t <= ch.scale_keys[k + 1].time) {
                        float f = (t - ch.scale_keys[k].time) / (ch.scale_keys[k + 1].time - ch.scale_keys[k].time);
                        out.scales[i] = ch.scale_keys[k].value * (1 - f) + ch.scale_keys[k + 1].value * f;
                        break;
                    }
                }
            }
        }
    }
}

// ======================== NODE: CLIP ========================

void AnimNodeClip::eval(float dt, Pose& out, Scene& scene) {
    (void)scene;
    if (clip.playing) clip.time += dt * clip.speed;
    clip.play(0, out);
}

// ======================== NODE: BLEND ========================

void AnimNodeBlend::eval(float dt, Pose& out, Scene& scene) {
    if (inputs.empty()) return;
    if (inputs.size() == 1) { inputs[0].node->eval(dt, out, scene); return; }

    float total = 0;
    for (auto& in : inputs) total += in.weight;
    if (total < 0.0001f) { inputs[0].node->eval(dt, out, scene); return; }

    Pose temp;
    bool first = true;
    for (auto& in : inputs) {
        if (in.weight < 0.0001f) continue;
        Pose p;
        in.node->eval(dt, p, scene);
        float w = in.weight / total;
        if (first) { out.copy_from(p); if (w < 1) for (int i = 0; i < out.size(); i++) out.positions[i] = out.positions[i] * w; first = false; }
        else {
            for (int i = 0; i < std::min(out.size(), p.size()); i++) {
                out.positions[i] = out.positions[i] + p.positions[i] * w;
                out.rotations[i] = quat::slerp(out.rotations[i], p.rotations[i], w);
                out.scales[i] = out.scales[i] + p.scales[i] * w;
            }
        }
    }
}

// ======================== NODE: STATE MACHINE ========================

int AnimNodeStateMachine::add_state(const std::string& name, AnimNode* node) {
    AnimState s;
    s.name = name;
    s.node = node;
    states.push_back(s);
    return (int)states.size() - 1;
}

void AnimNodeStateMachine::add_transition(int from, int to, const std::string& trigger, float blend) {
    AnimTransition t;
    t.from = from;
    t.to = to;
    t.trigger_name = trigger;
    t.blend_time = blend;
    transitions.push_back(t);
}

void AnimNodeStateMachine::trigger(const std::string& name) {
    for (auto& t : transitions) {
        if (t.from == current_state && t.trigger_name == name) {
            if (!t.active) {
                t.active = true;
                t.timer = 0;
            }
        }
    }
}

void AnimNodeStateMachine::eval(float dt, Pose& out, Scene& scene) {
    Pose current_pose;

    // Update active transitions
    for (auto& t : transitions) {
        if (t.active) {
            t.timer += dt;
            if (t.timer >= t.blend_time) {
                current_state = t.to;
                t.active = false;
                t.timer = 0;
            }
        }
    }

    // Check for any active transition
    AnimTransition* active = nullptr;
    for (auto& t : transitions) {
        if (t.active) { active = &t; break; }
    }

    if (active && active->to >= 0 && active->to < (int)states.size() && active->from >= 0 && active->from < (int)states.size()) {
        Pose from_pose, to_pose;
        states[active->from].node->eval(dt, from_pose, scene);
        states[active->to].node->eval(dt, to_pose, scene);
        float t = active->blend_time > 0 ? active->timer / active->blend_time : 1;
        if (t > 1) t = 1;
        out.copy_from(from_pose);
        out.blend(to_pose, t);
    } else {
        if (current_state >= 0 && current_state < (int)states.size()) {
            states[current_state].node->eval(dt, out, scene);
        }
    }
}

// ======================== TREE ========================

void AnimTree::eval(float dt) {
    if (!root || !scene) return;
    root->eval(dt, pose, *scene);
}

AnimTree::~AnimTree() {
    for (auto* n : nodes) delete n;
}

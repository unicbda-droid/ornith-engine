#include "engine/Animation.h"
#include <algorithm>
#include <cstdio>

static float lerp(float a, float b, float t) { return a + (b - a) * t; }
static vec3 lerp(vec3 a, vec3 b, float t) { return { lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t) }; }

void Animation::eval(float t, Scene& scene) const {
    if (loop && duration > 0) {
        t = fmodf(t, duration);
        if (t < 0) t += duration;
    }
    if (t < 0) t = 0;
    if (t > duration) t = duration;

    for (auto& ch : channels) {
        if (ch.node < 0 || ch.node >= (int)scene.nodes.size()) continue;
        SceneNode& n = scene.nodes[ch.node];

        if (!ch.trans_keys.empty()) {
            if (t <= ch.trans_keys[0].time) n.pos = ch.trans_keys[0].value;
            else if (t >= ch.trans_keys.back().time) n.pos = ch.trans_keys.back().value;
            else {
                for (size_t i = 0; i + 1 < ch.trans_keys.size(); i++) {
                    if (t >= ch.trans_keys[i].time && t <= ch.trans_keys[i + 1].time) {
                        float f = (t - ch.trans_keys[i].time) / (ch.trans_keys[i + 1].time - ch.trans_keys[i].time);
                        n.pos = lerp(ch.trans_keys[i].value, ch.trans_keys[i + 1].value, f);
                        break;
                    }
                }
            }
        }

        if (!ch.rot_keys.empty()) {
            if (t <= ch.rot_keys[0].time) n.rot = vec3(0, 0, 0);
            else if (t >= ch.rot_keys.back().time) n.rot = vec3(0, 0, 0);
            else {
                for (size_t i = 0; i + 1 < ch.rot_keys.size(); i++) {
                    if (t >= ch.rot_keys[i].time && t <= ch.rot_keys[i + 1].time) {
                        float f = (t - ch.rot_keys[i].time) / (ch.rot_keys[i + 1].time - ch.rot_keys[i].time);
                        quat q = quat::slerp(ch.rot_keys[i].value, ch.rot_keys[i + 1].value, f);
                        float a, x, y, z;
                        if (q.w < 0.99999f) {
                            a = 2 * acosf(q.w);
                            float s = sinf(a / 2);
                            if (s > 0.0001f) { x = q.x / s; y = q.y / s; z = q.z / s; }
                            else { x = 0; y = 0; z = 1; }
                        } else { a = 0; x = 0; y = 0; z = 1; }
                        n.rot = { x * a, y * a, z * a };
                        break;
                    }
                }
            }
        }

        if (!ch.scale_keys.empty()) {
            if (t <= ch.scale_keys[0].time) n.scl = ch.scale_keys[0].value;
            else if (t >= ch.scale_keys.back().time) n.scl = ch.scale_keys.back().value;
            else {
                for (size_t i = 0; i + 1 < ch.scale_keys.size(); i++) {
                    if (t >= ch.scale_keys[i].time && t <= ch.scale_keys[i + 1].time) {
                        float f = (t - ch.scale_keys[i].time) / (ch.scale_keys[i + 1].time - ch.scale_keys[i].time);
                        n.scl = lerp(ch.scale_keys[i].value, ch.scale_keys[i + 1].value, f);
                        break;
                    }
                }
            }
        }
    }
}

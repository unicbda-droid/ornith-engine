#include "engine/AnimTree.h"
#include "engine/Animation.h"
#include "engine/Scene.h"
#include <cstdio>
#include <cmath>

static bool approx(float a, float b, float eps = 0.001f) { return fabsf(a - b) < eps; }

int main() {
    int passed = 0, failed = 0;
    auto check = [&](bool ok, const char* msg) {
        if (ok) { fprintf(stderr, "  OK: %s\n", msg); passed++; }
        else { fprintf(stderr, "  FAIL: %s\n", msg); failed++; }
    };

    fprintf(stderr, "\n=== ANIMATION TREE TEST ===\n");

    // Setup: create a scene with 2 nodes
    Scene scene;
    int root = scene.add_node("root");
    int child = scene.add_node("child", root);

    // Setup: create 2 animations
    Animation idle_anim, walk_anim;
    idle_anim.duration = 1;
    walk_anim.duration = 1;

    // idle: child at (0,0,0), identity rotation
    AnimChannel idle_ch;
    idle_ch.node = child;
    idle_ch.trans_keys = { {0,{0,0,0}} };
    idle_ch.rot_keys = { {0, quat()} };
    idle_ch.scale_keys = { {0,{1,1,1}} };
    idle_anim.channels.push_back(idle_ch);

    // walk: child moves to (1,0,0) over 1 second
    AnimChannel walk_ch;
    walk_ch.node = child;
    walk_ch.trans_keys = { {0,{0,0,0}}, {1,{1,0,0}} };
    walk_ch.rot_keys = { {0, quat()} };
    walk_ch.scale_keys = { {0,{1,1,1}} };
    walk_anim.channels.push_back(walk_ch);

    // === Test 1: AnimNodeClip ===
    {
        AnimNodeClip clip;
        clip.clip.anim = &idle_anim;
        clip.clip.playing = true;
        clip.clip.time = 0.5f;

        Pose p;
        clip.eval(0, p, scene);
        check(p.size() == 1, "clip eval: pose has 1 channel");
        check(approx(p.positions[0].x, 0), "clip eval: idle position x=0");
        check(approx(p.positions[0].y, 0), "clip eval: idle position y=0");
        check(approx(p.rotations[0].w, 1), "clip eval: idle rotation identity");

        clip.clip.anim = &walk_anim;
        clip.clip.time = 0.5f;
        clip.eval(0, p, scene);
        check(approx(p.positions[0].x, 0.5f), "clip eval: walk at t=0.5 -> x=0.5");
    }

    // === Test 2: AnimNodeBlend ===
    {
        AnimNodeClip clip_a, clip_b;
        clip_a.clip.anim = &idle_anim;
        clip_a.clip.time = 0.5f;
        clip_b.clip.anim = &walk_anim;
        clip_b.clip.time = 0.5f;

        AnimNodeBlend blend;
        blend.inputs.push_back({ &clip_a, 0.5f });
        blend.inputs.push_back({ &clip_b, 0.5f });

        Pose p;
        blend.eval(0, p, scene);
        check(approx(p.positions[0].x, 0.25f), "blend 50/50 idle/walk: x should be 0.25");
    }

    // === Test 3: AnimNodeStateMachine ===
    {
        AnimNodeClip clip_idle, clip_walk;
        clip_idle.clip.anim = &idle_anim;
        clip_idle.clip.time = 0.3f;
        clip_idle.clip.playing = false; // manual time control
        clip_walk.clip.anim = &walk_anim;
        clip_walk.clip.time = 0.5f;
        clip_walk.clip.playing = false;

        AnimNodeStateMachine sm;
        int s_idle = sm.add_state("idle", &clip_idle);
        int s_walk = sm.add_state("walk", &clip_walk);
        sm.add_transition(s_idle, s_walk, "start_walk", 0.2f);
        sm.add_transition(s_walk, s_idle, "stop_walk", 0.2f);

        // Start in idle
        Pose p;
        sm.eval(0, p, scene);
        check(approx(p.positions[0].x, 0), "state machine idle: x=0");

        // Trigger transition
        sm.trigger("start_walk");
        sm.eval(0.1f, p, scene); // halfway through 0.2s blend
        // idle.x=0, walk.x=0.5, blend t=0.5 → 0*0.5 + 0.5*0.5 = 0.25
        check(approx(p.positions[0].x, 0.25f), "state machine blend at 50%: x=0.25");

        // Complete transition
        sm.eval(0.15f, p, scene); // total 0.25s > blend_time 0.2s, now in walk state
        check(approx(p.positions[0].x, 0.5f), "state machine walk after blend: x=0.5");
    }

    // === Test 4: AnimTree ===
    {
        AnimNodeClip* clip_root = new AnimNodeClip();
        clip_root->clip.anim = &idle_anim;
        clip_root->clip.time = 0;
        clip_root->clip.playing = true;
        AnimNodeClip* clip_child = new AnimNodeClip();
        clip_child->clip.anim = &walk_anim;
        clip_child->clip.time = 0.5f;
        clip_child->clip.playing = true;

        AnimTree tree;
        tree.nodes.push_back(clip_root);
        tree.nodes.push_back(clip_child);
        tree.root = clip_root;
        tree.scene = &scene;

        tree.eval(0.016f);
        check(tree.pose.size() == 1, "anim tree eval produces pose");
    }

    fprintf(stderr, "=== %d/%d passed ===\n\n", passed, passed + failed);
    return failed > 0 ? 1 : 0;
}

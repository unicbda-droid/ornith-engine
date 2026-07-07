#pragma once
#include <cmath>

struct vec2 { float x, y; vec2() {} vec2(float x, float y) : x(x), y(y) {} };
struct vec3 {
    float x, y, z;
    vec3() : x(0), y(0), z(0) {}
    vec3(float x, float y, float z) : x(x), y(y), z(z) {}
    vec3 operator+(vec3 v) const { return { x + v.x, y + v.y, z + v.z }; }
    vec3 operator-(vec3 v) const { return { x - v.x, y - v.y, z - v.z }; }
    vec3 operator*(float s) const { return { x * s, y * s, z * s }; }
    vec3 operator/(float s) const { float i = 1.0f / s; return { x * i, y * i, z * i }; }
    vec3 operator-() const { return { -x, -y, -z }; }
    vec3& operator+=(vec3 v) { x += v.x; y += v.y; z += v.z; return *this; }
    float dot(vec3 v) const { return x * v.x + y * v.y + z * v.z; }
    vec3 cross(vec3 v) const { return { y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x }; }
    float len() const { return sqrtf(x * x + y * y + z * z); }
    vec3 norm() const { float l = len(); return l > 0.0001f ? *this * (1.0f / l) : vec3(0, 0, 0); }
};

struct vec4 {
    float x, y, z, w;
    vec4() : x(0), y(0), z(0), w(1) {}
    vec4(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
};

struct mat4 {
    float m[16] = {};
    mat4() {}
    static mat4 id() { mat4 r; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1; return r; }
    static mat4 trans(vec3 v);
    static mat4 scale(vec3 v);
    static mat4 rot_x(float a);
    static mat4 rot_y(float a);
    static mat4 rot_z(float a);
    static mat4 rot(float a, vec3 ax);
    static mat4 persp(float fov, float ar, float n, float f);
    static mat4 ortho(float l, float r, float b, float t, float n, float f);
    static mat4 lookat(vec3 eye, vec3 center, vec3 up);
    mat4 operator*(mat4 r) const;
    vec3 xform(vec3 p) const;
};

struct quat {
    float x, y, z, w;
    quat() : x(0), y(0), z(0), w(1) {}
    quat(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
    static quat from_axis(float angle, vec3 axis);
    quat operator*(quat r) const;
    quat conj() const;
    float len() const;
    quat norm() const;
    vec3 rotate(vec3 v) const;
    static quat slerp(quat a, quat b, float t);
};

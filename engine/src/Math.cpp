#include "engine/Math.h"

mat4 mat4::trans(vec3 v) { mat4 r = id(); r.m[12] = v.x; r.m[13] = v.y; r.m[14] = v.z; return r; }
mat4 mat4::scale(vec3 v) { mat4 r = id(); r.m[0] = v.x; r.m[5] = v.y; r.m[10] = v.z; return r; }
mat4 mat4::rot_x(float a) { float c = cosf(a), s = sinf(a); mat4 r = id(); r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c; return r; }
mat4 mat4::rot_y(float a) { float c = cosf(a), s = sinf(a); mat4 r = id(); r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c; return r; }
mat4 mat4::rot_z(float a) { float c = cosf(a), s = sinf(a); mat4 r = id(); r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c; return r; }

mat4 mat4::rot(float a, vec3 ax) {
    float c = cosf(a), s = sinf(a), t = 1 - c;
    float x = ax.x, y = ax.y, z = ax.z;
    mat4 r;
    r.m[0] = t * x * x + c;   r.m[4] = t * x * y - s * z; r.m[8] = t * x * z + s * y;
    r.m[1] = t * x * y + s * z; r.m[5] = t * y * y + c;   r.m[9] = t * y * z - s * x;
    r.m[2] = t * x * z - s * y; r.m[6] = t * y * z + s * x; r.m[10] = t * z * z + c;
    r.m[15] = 1;
    return r;
}

mat4 mat4::persp(float fov, float ar, float n, float f) {
    mat4 r; float t = 1.0f / tanf(fov / 2);
    r.m[0] = t / ar; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f);
    return r;
}

mat4 mat4::ortho(float l, float r, float b, float t, float n, float f) {
    mat4 o;
    o.m[0] = 2 / (r - l); o.m[5] = 2 / (t - b); o.m[10] = -2 / (f - n);
    o.m[12] = -(r + l) / (r - l); o.m[13] = -(t + b) / (t - b); o.m[14] = -(f + n) / (f - n);
    o.m[15] = 1;
    return o;
}

mat4 mat4::lookat(vec3 eye, vec3 center, vec3 up) {
    vec3 f = (center - eye).norm(), s = f.cross(up).norm(), t2 = s.cross(f);
    mat4 r = id();
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = t2.x; r.m[5] = t2.y; r.m[9] = t2.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -s.dot(eye); r.m[13] = -t2.dot(eye); r.m[14] = f.dot(eye);
    return r;
}

mat4 mat4::operator*(mat4 r) const {
    mat4 res;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++)
        res.m[i * 4 + j] = m[j] * r.m[i * 4] + m[4 + j] * r.m[i * 4 + 1] + m[8 + j] * r.m[i * 4 + 2] + m[12 + j] * r.m[i * 4 + 3];
    return res;
}

vec3 mat4::xform(vec3 p) const {
    float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
    float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
    float z = m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14];
    return { x, y, z };
}

quat quat::from_axis(float a, vec3 ax) {
    float s = sinf(a / 2), c = cosf(a / 2); vec3 n = ax.norm();
    return { n.x * s, n.y * s, n.z * s, c };
}

quat quat::operator*(quat r) const {
    return {
        w * r.x + x * r.w + y * r.z - z * r.y,
        w * r.y + y * r.w + z * r.x - x * r.z,
        w * r.z + z * r.w + x * r.y - y * r.x,
        w * r.w - x * r.x - y * r.y - z * r.z
    };
}

quat quat::conj() const { return { -x, -y, -z, w }; }
float quat::len() const { return sqrtf(x * x + y * y + z * z + w * w); }

quat quat::norm() const {
    float l = len(); return l > 0 ? quat(x / l, y / l, z / l, w / l) : quat(0, 0, 0, 1);
}

vec3 quat::rotate(vec3 v) const {
    quat p(v.x, v.y, v.z, 0);
    quat q = *this * p * conj();
    return { q.x, q.y, q.z };
}

quat quat::slerp(quat a, quat b, float t) {
    float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (dot < 0) { b = { -b.x, -b.y, -b.z, -b.w }; dot = -dot; }
    if (dot > 0.9995f) {
        quat r = { a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z), a.w + t * (b.w - a.w) };
        return r.norm();
    }
    float theta = acosf(dot), st = sinf(theta);
    float sa = sinf((1 - t) * theta) / st, sb = sinf(t * theta) / st;
    return { a.x * sa + b.x * sb, a.y * sa + b.y * sb, a.z * sa + b.z * sb, a.w * sa + b.w * sb };
}

#ifndef TKGPU_MATH3D_H
#define TKGPU_MATH3D_H
#include <math.h>

typedef struct { float x, y, z; } tg_vec3;
typedef struct { float x, y, z, w; } tg_vec4;
typedef struct { float m[16]; } tg_mat4; /* Column-major 4x4 matrix. */

static inline tg_vec3 tg_v3(float x, float y, float z) { return (tg_vec3){x, y, z}; }
static inline tg_vec3 tg_v3_add(tg_vec3 a, tg_vec3 b) { return (tg_vec3){a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline tg_vec3 tg_v3_sub(tg_vec3 a, tg_vec3 b) { return (tg_vec3){a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline tg_vec3 tg_v3_scale(tg_vec3 a, float s) { return (tg_vec3){a.x * s, a.y * s, a.z * s}; }
static inline float tg_v3_dot(tg_vec3 a, tg_vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline tg_vec3 tg_v3_cross(tg_vec3 a, tg_vec3 b) {
    return (tg_vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static inline tg_vec3 tg_v3_norm(tg_vec3 a) {
    float len = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
    if(len < 1e-6f) return (tg_vec3){0.0f, 1.0f, 0.0f};
    float inv = 1.0f / len;
    return (tg_vec3){a.x * inv, a.y * inv, a.z * inv};
}

static inline tg_mat4 tg_m4_identity(void) {
    tg_mat4 r = {{
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    }};
    return r;
}

static inline tg_mat4 tg_m4_mul(tg_mat4 a, tg_mat4 b) {
    tg_mat4 r;
    for(int c = 0; c < 4; c++) {
        for(int row = 0; row < 4; row++) {
            r.m[c * 4 + row] =
                a.m[0 * 4 + row] * b.m[c * 4 + 0] +
                a.m[1 * 4 + row] * b.m[c * 4 + 1] +
                a.m[2 * 4 + row] * b.m[c * 4 + 2] +
                a.m[3 * 4 + row] * b.m[c * 4 + 3];
        }
    }
    return r;
}

static inline tg_vec4 tg_m4_mul_v4(tg_mat4 m, tg_vec4 v) {
    return (tg_vec4){
        m.m[0] * v.x + m.m[4] * v.y + m.m[8]  * v.z + m.m[12] * v.w,
        m.m[1] * v.x + m.m[5] * v.y + m.m[9]  * v.z + m.m[13] * v.w,
        m.m[2] * v.x + m.m[6] * v.y + m.m[10] * v.z + m.m[14] * v.w,
        m.m[3] * v.x + m.m[7] * v.y + m.m[11] * v.z + m.m[15] * v.w
    };
}

static inline tg_vec3 tg_m4_mul_point(tg_mat4 m, tg_vec3 p) {
    tg_vec4 v = tg_m4_mul_v4(m, (tg_vec4){p.x, p.y, p.z, 1.0f});
    return (tg_vec3){v.x, v.y, v.z};
}

static inline tg_vec3 tg_m4_mul_dir(tg_mat4 m, tg_vec3 d) {
    tg_vec4 v = tg_m4_mul_v4(m, (tg_vec4){d.x, d.y, d.z, 0.0f});
    return tg_v3_norm((tg_vec3){v.x, v.y, v.z});
}

static inline tg_mat4 tg_m4_translate(float tx, float ty, float tz) {
    tg_mat4 r = tg_m4_identity();
    r.m[12] = tx; r.m[13] = ty; r.m[14] = tz;
    return r;
}

static inline tg_mat4 tg_m4_scale(float sx, float sy, float sz) {
    tg_mat4 r = {{0}};
    r.m[0] = sx; r.m[5] = sy; r.m[10] = sz; r.m[15] = 1.0f;
    return r;
}

static inline tg_mat4 tg_m4_rotate_x(float rad) {
    float c = cosf(rad), s = sinf(rad);
    tg_mat4 r = tg_m4_identity();
    r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
    return r;
}

static inline tg_mat4 tg_m4_rotate_y(float rad) {
    float c = cosf(rad), s = sinf(rad);
    tg_mat4 r = tg_m4_identity();
    r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
    return r;
}

static inline tg_mat4 tg_m4_rotate_z(float rad) {
    float c = cosf(rad), s = sinf(rad);
    tg_mat4 r = tg_m4_identity();
    r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c;
    return r;
}

static inline tg_mat4 tg_m4_perspective(float fov_deg, float aspect, float znear, float zfar) {
    float rad = fov_deg * 3.14159265358979323846f / 180.0f;
    float f = 1.0f / tanf(rad * 0.5f);
    tg_mat4 r = {{0}};
    r.m[0] = f / (aspect > 1e-4f ? aspect : 1.0f);
    r.m[5] = f;
    r.m[10] = (zfar + znear) / (znear - zfar);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * zfar * znear) / (znear - zfar);
    return r;
}

static inline tg_mat4 tg_m4_look_at(tg_vec3 eye, tg_vec3 target, tg_vec3 up) {
    tg_vec3 f = tg_v3_norm(tg_v3_sub(target, eye));
    tg_vec3 s = tg_v3_norm(tg_v3_cross(f, up));
    tg_vec3 u = tg_v3_cross(s, f);
    tg_mat4 r = tg_m4_identity();
    r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;  r.m[12] = -tg_v3_dot(s, eye);
    r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;  r.m[13] = -tg_v3_dot(u, eye);
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] =  tg_v3_dot(f, eye);
    return r;
}

#endif

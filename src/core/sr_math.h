/*
 * Program:     Software Renderer
 * File:        sr_math.h
 * Description: Small vector / matrix helpers used by the renderer core.
 */
#ifndef SR_MATH_H
#define SR_MATH_H

#include <math.h>

#define SR_PI 3.14159265358979323846f

typedef struct { float x, y, z; } vec3f;

/* Row-major 3x3 matrix. */
typedef struct { float m[3][3]; } mat3f;

static inline vec3f v3(float x, float y, float z) { vec3f r; r.x = x; r.y = y; r.z = z; return r; }
static inline vec3f v3_add(vec3f a, vec3f b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline vec3f v3_sub(vec3f a, vec3f b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline vec3f v3_scale(vec3f a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float v3_dot(vec3f a, vec3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline vec3f v3_cross(vec3f a, vec3f b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float v3_length(vec3f a) { return sqrtf(v3_dot(a, a)); }
static inline vec3f v3_normalize(vec3f a)
{
    float len = v3_length(a);
    return len > 0.0f ? v3_scale(a, 1.0f / len) : a;
}

static inline mat3f m3_identity(void)
{
    mat3f r = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    return r;
}

static inline mat3f m3_mul(mat3f a, mat3f b)
{
    mat3f r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    return r;
}

static inline vec3f m3_apply(mat3f a, vec3f v)
{
    return v3(a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z,
              a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
              a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z);
}

/* Rotation about the Y axis (yaw) then the X axis (pitch), angles in radians. */
static inline mat3f m3_yaw_pitch(float yaw, float pitch)
{
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    mat3f ry = {{{cy, 0, sy}, {0, 1, 0}, {-sy, 0, cy}}};
    mat3f rx = {{{1, 0, 0}, {0, cp, -sp}, {0, sp, cp}}};
    return m3_mul(rx, ry);
}

#endif

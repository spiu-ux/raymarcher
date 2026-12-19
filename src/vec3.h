#ifndef VEC3_H
#define VEC3_H

#include <math.h>

/*
 * Трёхмерный вектор: точка в пространстве, направление или цвет (r, g, b).
 * Все функции маленькие и объявлены static inline — компилятор
 * вставляет их прямо в место вызова, поэтому они не замедляют код.
 */
typedef struct {
    float x, y, z;
} vec3;

static inline vec3  v3(float x, float y, float z) { vec3 r = {x, y, z}; return r; }
static inline vec3  v_add(vec3 a, vec3 b)   { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline vec3  v_sub(vec3 a, vec3 b)   { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline vec3  v_mul(vec3 a, vec3 b)   { return v3(a.x * b.x, a.y * b.y, a.z * b.z); }
static inline vec3  v_scale(vec3 a, float k){ return v3(a.x * k, a.y * k, a.z * k); }
static inline float v_dot(vec3 a, vec3 b)   { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float v_len(vec3 a)           { return sqrtf(v_dot(a, a)); }

static inline vec3 v_norm(vec3 a)
{
    float l = v_len(a);
    return l > 0.0f ? v_scale(a, 1.0f / l) : a;
}

static inline vec3 v_cross(vec3 a, vec3 b)
{
    return v3(a.y * b.z - a.z * b.y,
              a.z * b.x - a.x * b.z,
              a.x * b.y - a.y * b.x);
}

/* Отражение направления d от поверхности с нормалью n */
static inline vec3 v_reflect(vec3 d, vec3 n)
{
    return v_sub(d, v_scale(n, 2.0f * v_dot(d, n)));
}

/* Плавный переход от a к b: t = 0 -> a, t = 1 -> b */
static inline vec3 v_mix(vec3 a, vec3 b, float t)
{
    return v_add(a, v_scale(v_sub(b, a), t));
}

static inline float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }

#endif

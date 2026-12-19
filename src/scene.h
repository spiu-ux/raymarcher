#ifndef SCENE_H
#define SCENE_H

#include "vec3.h"

#define MAX_OBJECTS 8

/*
 * Фигура сцены, заданная функцией расстояния (SDF).
 * Пока это просто шар: центр и радиус.
 */
typedef struct {
    float cx, cy, cz;   /* центр */
    float radius;       /* радиус шара */
} SdfObject;

typedef struct {
    SdfObject objects[MAX_OBJECTS];
    int       count;
} Scene;

void scene_init(Scene *s);

/*
 * Расстояние от точки p до ближайшей поверхности сцены.
 * В *id записывается, что это за поверхность: 0 — пол, 1..count — фигуры.
 */
float scene_sdf(const Scene *s, vec3 p, int *id);

#endif

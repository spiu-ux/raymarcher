#ifndef SCENE_H
#define SCENE_H

#include "atmosphere.h"
#include "vec3.h"

#define MAX_OBJECTS 8

/*
 * Фигура сцены, заданная функцией расстояния (SDF).
 *
 * Каждая фигура умеет быть и шаром, и скруглённым кубом:
 *   morph = 0 — шар радиуса radius,
 *   morph = 1 — куб с половиной стороны half и скруглением round,
 *   между 0 и 1 — плавная смесь (так и делается «перетекание» формы).
 *
 * Ровно 8 чисел float = 32 байта. Такой же порядок полей потом
 * будет читать ассемблерный код, поэтому менять его нельзя.
 */
typedef struct {
    float cx, cy, cz;   /* центр */
    float radius;       /* радиус в виде шара */
    float half;         /* половина стороны в виде куба */
    float round;        /* скругление углов куба */
    float morph;        /* 0 = шар, 1 = куб */
    float pad;          /* не используется, нужно для размера 32 байта */
} SdfObject;

/* Материал: как поверхность отвечает на свет */
typedef struct {
    vec3  color;        /* собственный цвет */
    float reflect;      /* 0 — матовый, 1 — идеальное зеркало */
    float shine;        /* резкость блика: больше — блик меньше и ярче */
} Material;

/* Отделка поверхности, которую переключает клик мышью */
enum { FINISH_MATTE, FINISH_GLOSSY, FINISH_MIRROR, FINISH_COUNT };

/* Интерактивное состояние фигуры */
typedef struct {
    float base_morph;   /* форма в покое: 0 = шар, 1 = куб */
    float hover;        /* 0..1, плавно растёт, пока на фигуру навели мышь */
    int   finish;       /* текущая отделка (FINISH_*) */
} ObjectState;

typedef struct {
    SdfObject   objects[MAX_OBJECTS];
    Material    materials[MAX_OBJECTS];  /* материал фигуры i */
    ObjectState state[MAX_OBJECTS];
    Material    floor;                   /* материал пола */
    Atmosphere  atm;                     /* небо, солнце, туман */
    int         count;
} Scene;

void scene_init(Scene *s);

/*
 * Анимация за время dt секунд. hovered — номер фигуры под мышью
 * (-1 — ни одной). Фигура под мышью подсвечивается и перетекает
 * в другую форму: шар -> куб, куб -> шар.
 * Возвращает 1, если что-то на сцене за этот шаг изменилось.
 */
int  scene_update(Scene *s, int hovered, float dt);

/* Клик по фигуре: переключить отделку матовая -> глянец -> зеркало */
void scene_click(Scene *s, int object);

/*
 * Расстояние от точки p до ближайшей поверхности сцены.
 * В *id записывается, что это за поверхность: 0 — пол, 1..count — фигуры.
 */
float scene_sdf(const Scene *s, vec3 p, int *id);

/* То же самое, но для любого массива фигур (используется ядром рендера) */
float objects_sdf(const SdfObject *objs, int count, vec3 p, int *id);

/* Материал поверхности по её id (0 — пол) */
const Material *scene_material(const Scene *s, int id);

#endif

#include "scene.h"

/* Добавить фигуру в сцену */
static void add(Scene *s, float x, float y, float z, float radius,
                float half, float round, float morph, Material m)
{
    s->objects[s->count]   = (SdfObject){ x, y, z, radius, half, round, morph, 0.0f };
    s->materials[s->count] = m;
    s->count++;
}

void scene_init(Scene *s)
{
    s->count = 0;
    s->floor = (Material){ v3(0.80f, 0.80f, 0.80f), 0.10f, 16.0f };

    /*      центр                  радиус куб   скругл. форма  материал */
    add(s, -1.50f, 0.70f,  0.00f,  0.70f, 0.52f, 0.14f, 0.0f,
        (Material){ v3(0.50f, 0.47f, 0.87f), 0.00f, 24.0f });   /* фиолетовый матовый шар */
    add(s,  0.05f, 0.56f, -0.70f,  0.56f, 0.42f, 0.12f, 1.0f,
        (Material){ v3(0.90f, 0.90f, 0.92f), 0.85f, 96.0f });   /* зеркальный куб */
    add(s,  1.45f, 0.60f,  0.25f,  0.60f, 0.45f, 0.12f, 0.0f,
        (Material){ v3(0.85f, 0.35f, 0.19f), 0.25f, 64.0f });   /* оранжевый глянцевый шар */
    add(s,  0.35f, 0.32f,  1.10f,  0.32f, 0.24f, 0.07f, 0.0f,
        (Material){ v3(0.11f, 0.62f, 0.46f), 0.05f, 32.0f });   /* маленький зелёный шар */
}

/* Расстояние до скруглённого куба с центром в начале координат */
static float sdf_round_box(vec3 p, float half, float round)
{
    float qx = fabsf(p.x) - half;
    float qy = fabsf(p.y) - half;
    float qz = fabsf(p.z) - half;
    /* снаружи куба: длина «вылезающей» части вектора */
    float outside = sqrtf(fmaxf(qx, 0.0f) * fmaxf(qx, 0.0f) +
                          fmaxf(qy, 0.0f) * fmaxf(qy, 0.0f) +
                          fmaxf(qz, 0.0f) * fmaxf(qz, 0.0f));
    /* внутри куба: насколько глубоко (отрицательное число) */
    float inside = fminf(fmaxf(qx, fmaxf(qy, qz)), 0.0f);
    return outside + inside - round;
}

float objects_sdf(const SdfObject *objs, int count, vec3 p, int *id)
{
    /* Пол — плоскость y = 0: расстояние до неё равно высоте точки */
    float best = p.y;
    *id = 0;

    for (int i = 0; i < count; i++) {
        const SdfObject *o = &objs[i];
        vec3 q = v_sub(p, v3(o->cx, o->cy, o->cz));   /* точка относительно центра */

        float d_sphere = v_len(q) - o->radius;
        float d_box    = sdf_round_box(q, o->half, o->round);
        float d        = d_sphere + (d_box - d_sphere) * o->morph;

        if (d < best) {
            best = d;
            *id = i + 1;
        }
    }
    return best;
}

float scene_sdf(const Scene *s, vec3 p, int *id)
{
    return objects_sdf(s->objects, s->count, p, id);
}

const Material *scene_material(const Scene *s, int id)
{
    return id == 0 ? &s->floor : &s->materials[id - 1];
}

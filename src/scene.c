#include "scene.h"

void scene_init(Scene *s)
{
    s->count = 1;
    s->objects[0] = (SdfObject){ 0.0f, 0.7f, 0.0f, 0.7f };
}

float scene_sdf(const Scene *s, vec3 p, int *id)
{
    /* Пол — плоскость y = 0: расстояние до неё равно высоте точки */
    float best = p.y;
    *id = 0;

    for (int i = 0; i < s->count; i++) {
        const SdfObject *o = &s->objects[i];
        /* Расстояние до шара = расстояние до центра минус радиус */
        float d = v_len(v_sub(p, v3(o->cx, o->cy, o->cz))) - o->radius;
        if (d < best) {
            best = d;
            *id = i + 1;
        }
    }
    return best;
}

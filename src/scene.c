#include "scene.h"

/* Как отражает и бликует каждая отделка */
static const float FINISH_REFLECT[FINISH_COUNT] = { 0.00f, 0.25f, 0.85f };
static const float FINISH_SHINE[FINISH_COUNT]   = { 24.0f, 64.0f, 96.0f };

static void apply_finish(Scene *s, int i, int finish)
{
    s->state[i].finish     = finish;
    s->materials[i].reflect = FINISH_REFLECT[finish];
    s->materials[i].shine   = FINISH_SHINE[finish];
}

/* Добавить фигуру в сцену */
static void add(Scene *s, float x, float y, float z, float radius,
                float half, float round, float morph, vec3 color, int finish)
{
    int i = s->count++;
    s->objects[i]   = (SdfObject){ x, y, z, radius, half, round, morph, 0.0f };
    s->materials[i] = (Material){ color, 0.0f, 0.0f };
    s->state[i]     = (ObjectState){ morph, 0.0f, finish };
    apply_finish(s, i, finish);
}

void scene_init(Scene *s)
{
    s->count = 0;
    s->atm   = atmosphere_mix(&PRESETS[PRESET_STUDIO], &PRESETS[PRESET_STUDIO], 0.0f);
    s->floor = (Material){ v3(0.80f, 0.80f, 0.80f), 0.10f, 16.0f };

    /*      центр                  радиус куб   скругл. форма  цвет                       отделка */
    add(s, -1.50f, 0.70f,  0.00f,  0.70f, 0.52f, 0.14f, 0.0f, v3(0.50f, 0.47f, 0.87f), FINISH_MATTE);
    add(s,  0.05f, 0.56f, -0.70f,  0.56f, 0.42f, 0.12f, 1.0f, v3(0.90f, 0.90f, 0.92f), FINISH_MIRROR);
    add(s,  1.45f, 0.60f,  0.25f,  0.60f, 0.45f, 0.12f, 0.0f, v3(0.85f, 0.35f, 0.19f), FINISH_GLOSSY);
    add(s,  0.35f, 0.32f,  1.10f,  0.32f, 0.24f, 0.07f, 0.0f, v3(0.11f, 0.62f, 0.46f), FINISH_MATTE);
}

/* Сглаживание: медленно в начале, быстро в середине, медленно в конце */
static float smoothstep01(float x)
{
    x = clampf(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

int scene_update(Scene *s, int hovered, float dt)
{
    const float speed = 2.5f;   /* полный переход примерно за 0.4 секунды */
    int changed = 0;
    for (int i = 0; i < s->count; i++) {
        ObjectState *st = &s->state[i];
        float target = (i == hovered) ? 1.0f : 0.0f;
        if (st->hover != target)
            changed = 1;        /* фигура ещё в движении */
        /* hover равномерно движется к цели */
        if (st->hover < target) st->hover = fminf(target, st->hover + speed * dt);
        if (st->hover > target) st->hover = fmaxf(target, st->hover - speed * dt);
        /* форма: от base_morph к противоположной, со сглаживанием */
        float k = smoothstep01(st->hover);
        s->objects[i].morph = mixf(st->base_morph, 1.0f - st->base_morph, k);
    }
    return changed;
}

void scene_click(Scene *s, int object)
{
    if (object < 0 || object >= s->count)
        return;
    apply_finish(s, object, (s->state[object].finish + 1) % FINISH_COUNT);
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

#include "render.h"

#define MAX_STEPS 96      /* сколько шагов луч делает максимум */
#define MAX_DIST  40.0f   /* дальше этого считаем, что луч ушёл в небо */
#define HIT_EPS   0.001f  /* насколько близко надо подойти, чтобы считать попаданием */

/*
 * Ray marching («шагание по лучу»).
 * Из точки ro в направлении rd идём шагами. Длина каждого шага —
 * расстояние до ближайшей поверхности (его даёт scene_sdf), поэтому
 * мы никогда не «перепрыгнем» через объект.
 * Возвращает пройденное расстояние t или -1, если ничего не встретили.
 */
static float march(const Scene *s, vec3 ro, vec3 rd, int *id)
{
    float t = 0.0f;
    for (int i = 0; i < MAX_STEPS; i++) {
        float d = scene_sdf(s, v_add(ro, v_scale(rd, t)), id);
        if (d < HIT_EPS * t)
            return t;
        t += d;
        if (t > MAX_DIST)
            break;
    }
    return -1.0f;
}

/*
 * Нормаль — направление «наружу» от поверхности, градиент SDF.
 * Берём 4 точки вокруг p по вершинам тетраэдра: это дешевле, чем
 * 6 точек по осям, и даёт тот же результат.
 */
static vec3 normal_at(const Scene *s, vec3 p)
{
    const float h = 0.0015f;
    const vec3 k[4] = { {1, -1, -1}, {-1, -1, 1}, {-1, 1, -1}, {1, 1, 1} };
    vec3 n = v3(0, 0, 0);
    int id;
    for (int i = 0; i < 4; i++)
        n = v_add(n, v_scale(k[i], scene_sdf(s, v_add(p, v_scale(k[i], h)), &id)));
    return v_norm(n);
}

/*
 * Мягкая тень. Идём от точки к солнцу и следим, насколько близко
 * луч проходит мимо препятствий. Прошёл совсем рядом — полутень,
 * упёрся — полная тень. Возвращает 0 (тень) .. 1 (свет).
 */
static float soft_shadow(const Scene *s, vec3 p, vec3 dir)
{
    float res = 1.0f, t = 0.02f;
    int id;
    for (int i = 0; i < 40 && t < 10.0f; i++) {
        float h = scene_sdf(s, v_add(p, v_scale(dir, t)), &id);
        res = fminf(res, 8.0f * h / t);
        if (res < 0.001f)
            break;
        t += clampf(h, 0.02f, 0.4f);
    }
    return clampf(res, 0.0f, 1.0f);
}

static vec3 sky(vec3 rd)
{
    float k = clampf(rd.y, 0.0f, 1.0f);
    return v_mix(v3(0.85f, 0.88f, 0.93f), v3(0.35f, 0.55f, 0.85f), k);
}

/* Цвет поверхности в точке: у пола — шахматная клетка */
static vec3 surface_color(const Scene *s, int id, vec3 p)
{
    if (id == 0) {
        int check = ((int)floorf(p.x) + (int)floorf(p.z)) & 1;
        return check ? v3(0.88f, 0.88f, 0.88f) : v3(0.70f, 0.70f, 0.72f);
    }
    return scene_material(s, id)->color;
}

/* Цвет, который видно вдоль луча. depth — сколько ещё раз можно отражаться */
static vec3 trace(const Scene *s, vec3 ro, vec3 rd, int depth)
{
    int id;
    float t = march(s, ro, rd, &id);
    if (t < 0.0f)
        return sky(rd);

    vec3 p   = v_add(ro, v_scale(rd, t));
    vec3 n   = normal_at(s, p);
    vec3 sun = v_norm(v3(-0.5f, 0.8f, 0.4f));
    const Material *m = scene_material(s, id);

    /* Свет от солнца с учётом тени */
    float diffuse = fmaxf(v_dot(n, sun), 0.0f);
    if (diffuse > 0.0f)
        diffuse *= soft_shadow(s, v_add(p, v_scale(n, 0.01f)), sun);

    /* Блик (модель Блинна): яркое пятно там, где отражение смотрит в камеру */
    vec3  half = v_norm(v_sub(sun, rd));
    float spec = powf(fmaxf(v_dot(n, half), 0.0f), m->shine) * diffuse;

    vec3 base  = surface_color(s, id, p);
    vec3 color = v_scale(base, 0.18f + 0.9f * diffuse);
    color = v_add(color, v3(spec * 0.6f, spec * 0.6f, spec * 0.6f));

    /* Отражение: выпускаем новый луч в отражённом направлении */
    if (m->reflect > 0.0f && depth > 0) {
        vec3 r  = v_reflect(rd, n);
        vec3 rc = trace(s, v_add(p, v_scale(n, 0.01f)), r, depth - 1);
        color = v_mix(color, v_mul(rc, v_mix(v3(1, 1, 1), base, 0.3f)), m->reflect);
    }
    return color;
}

/* Перевести цвет 0..1 в байт 0..255 с гамма-коррекцией */
static int to_byte(float c)
{
    c = powf(clampf(c, 0.0f, 1.0f), 1.0f / 2.2f);
    return (int)(c * 255.0f + 0.5f);
}

void render_frame(Framebuffer *fb, const Scene *scene, const Camera *cam)
{
    /* Базис камеры: forward — вперёд, right — вправо, up — вверх */
    vec3 forward = v_norm(v_sub(cam->target, cam->pos));
    vec3 right   = v_norm(v_cross(forward, v3(0, 1, 0)));
    vec3 up      = v_cross(right, forward);

    for (int y = 0; y < fb->height; y++) {
        for (int x = 0; x < fb->width; x++) {
            /* Координаты пикселя на «экране» перед камерой, центр = (0, 0) */
            float u = (x + 0.5f - fb->width * 0.5f) / fb->height;
            float v = (fb->height * 0.5f - y - 0.5f) / fb->height;

            vec3 rd = v_norm(v_add(v_add(v_scale(right, u), v_scale(up, v)),
                                   v_scale(forward, cam->fov)));
            vec3 c = trace(scene, cam->pos, rd, 1);
            fb_set(fb, x, y, to_byte(c.x), to_byte(c.y), to_byte(c.z));
        }
    }
}

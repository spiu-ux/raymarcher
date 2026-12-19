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
 * Нормаль — направление «наружу» от поверхности.
 * Считаем её как градиент SDF: смотрим, как меняется расстояние,
 * если чуть сдвинуться по x, по y и по z.
 */
static vec3 normal_at(const Scene *s, vec3 p)
{
    const float h = 0.001f;
    int id;
    float dx = scene_sdf(s, v3(p.x + h, p.y, p.z), &id) - scene_sdf(s, v3(p.x - h, p.y, p.z), &id);
    float dy = scene_sdf(s, v3(p.x, p.y + h, p.z), &id) - scene_sdf(s, v3(p.x, p.y - h, p.z), &id);
    float dz = scene_sdf(s, v3(p.x, p.y, p.z + h), &id) - scene_sdf(s, v3(p.x, p.y, p.z - h), &id);
    return v_norm(v3(dx, dy, dz));
}

static vec3 sky(vec3 rd)
{
    float k = clampf(rd.y, 0.0f, 1.0f);
    return v_mix(v3(0.85f, 0.88f, 0.93f), v3(0.35f, 0.55f, 0.85f), k);
}

/* Цвет, который видно вдоль одного луча */
static vec3 trace(const Scene *s, vec3 ro, vec3 rd)
{
    int id;
    float t = march(s, ro, rd, &id);
    if (t < 0.0f)
        return sky(rd);

    vec3 p   = v_add(ro, v_scale(rd, t));
    vec3 n   = normal_at(s, p);
    vec3 sun = v_norm(v3(-0.5f, 0.8f, 0.4f));

    vec3 albedo = id == 0 ? v3(0.8f, 0.8f, 0.8f) : v3(0.5f, 0.47f, 0.87f);

    /* Закон Ламберта: чем прямее свет падает на поверхность, тем она ярче */
    float diffuse = fmaxf(v_dot(n, sun), 0.0f);
    return v_scale(albedo, 0.2f + 0.8f * diffuse);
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
            vec3 c = trace(scene, cam->pos, rd);
            fb_set(fb, x, y, to_byte(c.x), to_byte(c.y), to_byte(c.z));
        }
    }
}

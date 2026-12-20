#include "render.h"

#include <pthread.h>
#include <stdatomic.h>
#include <unistd.h>

#include "kernel.h"

/*
 * Рендер работает ПАКЕТАМИ: 4 соседних пикселя в строке считаются вместе.
 * Все тяжёлые вычисления (шагание лучей, нормали, тени) идут через ядро
 * kernel->march4 / kernel->sdf4, а ядро бывает на C или на ассемблере.
 * Поэтому режимы «C» и «SIMD» отличаются только ядром — сравнение честное.
 */

/* Луч-«пустышка» для лишних мест в пакете: сразу улетает в небо */
#define DUMMY_Y 1000.0f

/* ----- Пакет лучей: 4 начала и 4 направления ----- */

typedef struct {
    float data[24];   /* ox[4] oy[4] oz[4] dx[4] dy[4] dz[4] */
} RayPacket;

static void packet_set(RayPacket *r, int lane, vec3 o, vec3 d)
{
    r->data[lane]      = o.x;
    r->data[4 + lane]  = o.y;
    r->data[8 + lane]  = o.z;
    r->data[12 + lane] = d.x;
    r->data[16 + lane] = d.y;
    r->data[20 + lane] = d.z;
}

static void packet_set_dummy(RayPacket *r, int lane)
{
    packet_set(r, lane, v3(0.0f, DUMMY_Y, 0.0f), v3(0.0f, 1.0f, 0.0f));
}

/* ----- Освещение ----- */

/*
 * Нормаль — направление «наружу» от поверхности, градиент SDF.
 * Берём 4 точки вокруг p по вершинам тетраэдра. 4 точки — ровно
 * один вызов sdf4, то есть одна «порция» для SIMD.
 */
static vec3 normal_at(const Kernel *k, const Scene *s, vec3 p)
{
    const float h = 0.0015f;
    const vec3 dir[4] = { {1, -1, -1}, {-1, -1, 1}, {-1, 1, -1}, {1, 1, 1} };
    float px[4], py[4], pz[4], d[4], id[4];
    for (int i = 0; i < 4; i++) {
        px[i] = p.x + dir[i].x * h;
        py[i] = p.y + dir[i].y * h;
        pz[i] = p.z + dir[i].z * h;
    }
    k->sdf4(px, py, pz, s->objects, s->count, d, id);

    vec3 n = v3(0, 0, 0);
    for (int i = 0; i < 4; i++)
        n = v_add(n, v_scale(dir[i], d[i]));
    return v_norm(n);
}

/*
 * Мягкие тени сразу для 4 точек. Из каждой точки идём к солнцу и следим,
 * насколько близко луч проходит мимо препятствий: прошёл рядом — полутень,
 * упёрся — полная тень. res[i]: 0 = тень, 1 = свет.
 */
static void soft_shadow4(const Kernel *k, const Scene *s, const vec3 p[4],
                         vec3 dir, const int need[4], float res[4])
{
    float t[4] = { 0.02f, 0.02f, 0.02f, 0.02f };
    int active[4];
    for (int i = 0; i < 4; i++) {
        res[i]    = 1.0f;
        active[i] = need[i];
    }

    for (int step = 0; step < 40; step++) {
        float px[4], py[4], pz[4], h[4], id[4];
        int any = 0;
        for (int i = 0; i < 4; i++) {
            if (active[i] && t[i] >= 10.0f)
                active[i] = 0;
            if (active[i]) {
                px[i] = p[i].x + dir.x * t[i];
                py[i] = p[i].y + dir.y * t[i];
                pz[i] = p[i].z + dir.z * t[i];
                any = 1;
            } else {
                px[i] = 0.0f; py[i] = DUMMY_Y; pz[i] = 0.0f;
            }
        }
        if (!any)
            break;

        k->sdf4(px, py, pz, s->objects, s->count, h, id);

        for (int i = 0; i < 4; i++) {
            if (!active[i])
                continue;
            res[i] = fminf(res[i], 8.0f * h[i] / t[i]);
            if (res[i] < 0.001f)
                active[i] = 0;
            t[i] += clampf(h[i], 0.02f, 0.4f);
        }
    }
    for (int i = 0; i < 4; i++)
        res[i] = clampf(res[i], 0.0f, 1.0f);
}

/* Небо: градиент от горизонта к зениту, диск солнца и ореол вокруг него */
static vec3 sky(const Atmosphere *a, vec3 rd)
{
    float k   = clampf(rd.y * 1.6f, 0.0f, 1.0f);
    vec3  col = v_mix(a->sky_horizon, a->sky_top, k);
    float s   = fmaxf(v_dot(rd, a->sun_dir), 0.0f);
    col = v_add(col, v_scale(a->sun_color, powf(s, 400.0f) * 3.0f));  /* диск */
    col = v_add(col, v_scale(a->sun_color, powf(s, 8.0f) * 0.15f));   /* ореол */
    return col;
}

/* Цвет поверхности в точке: у пола — шахматная клетка */
static vec3 surface_color(const Scene *s, int id, vec3 p)
{
    if (id == 0) {
        int check = ((int)floorf(p.x) + (int)floorf(p.z)) & 1;
        return check ? s->atm.floor_a : s->atm.floor_b;
    }
    return scene_material(s, id)->color;
}

/*
 * Цвет вдоль 4 лучей пакета. live[i] = 0 — место пустое, считать не нужно.
 * depth — сколько ещё раз можно отражаться.
 */
static void trace4(const Kernel *k, const Scene *s, const RayPacket *rays,
                   const int live[4], int depth, vec3 out[4])
{
    float t[4], idf[4];
    k->march4(rays->data, s->objects, s->count, t, idf);

    const Atmosphere *atm = &s->atm;
    vec3 sun = atm->sun_dir;
    vec3 p[4], n[4], rd[4], base[4];
    int  id[4], hit[4], lit[4];
    float diffuse[4];

    /* 1. Где попали: точка, нормаль, свет без учёта тени */
    for (int i = 0; i < 4; i++) {
        rd[i]  = v3(rays->data[12 + i], rays->data[16 + i], rays->data[20 + i]);
        id[i]  = (int)idf[i];
        hit[i] = live[i] && id[i] >= 0;
        lit[i] = 0;
        if (!hit[i])
            continue;
        vec3 o = v3(rays->data[i], rays->data[4 + i], rays->data[8 + i]);
        p[i]       = v_add(o, v_scale(rd[i], t[i]));
        n[i]       = normal_at(k, s, p[i]);
        base[i]    = surface_color(s, id[i], p[i]);
        diffuse[i] = fmaxf(v_dot(n[i], sun), 0.0f);
        lit[i]     = diffuse[i] > 0.0f;
        p[i]       = v_add(p[i], v_scale(n[i], 0.01f));  /* чуть над поверхностью */
    }

    /* 2. Тени — сразу для всех четырёх */
    float shadow[4];
    soft_shadow4(k, s, p, sun, lit, shadow);

    /* 3. Цвет поверхности: рассеянный свет + блик (модель Блинна) */
    RayPacket refl;
    int need_refl[4], any_refl = 0;
    for (int i = 0; i < 4; i++) {
        need_refl[i] = 0;
        packet_set_dummy(&refl, i);
        if (!live[i])
            continue;
        if (!hit[i]) {
            out[i] = sky(atm, rd[i]);
            continue;
        }
        const Material *m = scene_material(s, id[i]);
        float dif  = lit[i] ? diffuse[i] * shadow[i] : 0.0f;
        vec3  half = v_norm(v_sub(sun, rd[i]));
        float spec = powf(fmaxf(v_dot(n[i], half), 0.0f), m->shine) * dif;

        /* свет = рассеянный (ambient) + солнце с тенью; блик цвета солнца */
        vec3 light = v_add(atm->ambient, v_scale(atm->sun_color, dif));
        out[i] = v_mul(base[i], light);
        out[i] = v_add(out[i], v_scale(atm->sun_color, spec * 0.6f));

        /* Подсветка фигуры под мышью: светящийся контур (rim light).
           Контур ярче там, где поверхность повёрнута к нам боком. */
        if (id[i] > 0) {
            float hover = s->state[id[i] - 1].hover;
            if (hover > 0.0f) {
                float rim  = powf(1.0f - fmaxf(v_dot(n[i], v_scale(rd[i], -1.0f)), 0.0f), 3.0f);
                vec3  glow = v_mix(base[i], v3(1, 1, 1), 0.5f);
                out[i] = v_add(out[i], v_scale(glow, (0.08f + 0.9f * rim) * hover));
            }
        }

        if (m->reflect > 0.0f && depth > 0) {
            packet_set(&refl, i, p[i], v_reflect(rd[i], n[i]));
            need_refl[i] = 1;
            any_refl = 1;
        }
    }

    /* 4. Отражения: новый пакет из отражённых лучей */
    if (any_refl) {
        vec3 rc[4];
        trace4(k, s, &refl, need_refl, depth - 1, rc);
        for (int i = 0; i < 4; i++) {
            if (!need_refl[i])
                continue;
            const Material *m = scene_material(s, id[i]);
            vec3 tint = v_mix(v3(1, 1, 1), base[i], 0.3f);
            out[i] = v_mix(out[i], v_mul(rc[i], tint), m->reflect);
        }
    }

    /* 5. Туман: чем дальше точка, тем сильнее она растворяется в цвете горизонта */
    for (int i = 0; i < 4; i++)
        if (hit[i]) {
            float f = 1.0f - expf(-atm->fog * t[i] * t[i]);
            out[i] = v_mix(out[i], atm->sky_horizon, f);
        }
}

/* ----- Постобработка: из «физического» цвета в пиксель экрана ----- */

/* Тональная компрессия ACES (приближение Нарковица): мягко сжимает
   яркие места, чтобы они не превращались в сплошное белое пятно */
static float aces(float x)
{
    return clampf((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f), 0.0f, 1.0f);
}

/* Гамма-коррекция и перевод 0..1 -> 0..255 */
static int to_byte(float c)
{
    return (int)(powf(c, 1.0f / 2.2f) * 255.0f + 0.5f);
}

static void put_pixel(Framebuffer *fb, const Atmosphere *atm, int x, int y, vec3 c)
{
    /* выдержка и виньетка (углы кадра темнее центра) */
    float dx = (x + 0.5f) / fb->width - 0.5f;
    float dy = (y + 0.5f) / fb->height - 0.5f;
    float v  = 1.0f - atm->vignette * (dx * dx + dy * dy) * 2.0f;
    c = v_scale(c, atm->exposure * v);
    fb_set(fb, x, y, to_byte(aces(c.x)), to_byte(aces(c.y)), to_byte(aces(c.z)));
}

/* ----- Деление кадра между потоками ----- */

#define TILE 32   /* кадр режется на квадраты 32x32 пикселя */

/* Всё, что нужно потоку, чтобы считать свою часть кадра */
typedef struct {
    Framebuffer  *fb;
    const Scene  *scene;
    const Kernel *kernel;
    vec3 pos, forward, right, up;
    float fov;
    int aa;                 /* 1 — сглаживание: 4 луча на пиксель */
    int tiles_x, tiles_total;
    atomic_int next_tile;   /* номер следующего свободного тайла */
} FrameJob;

/*
 * Направление луча через точку (px, py) кадра. Координаты дробные:
 * центр пикселя (x, y) — это (x + 0.5, y + 0.5).
 */
static vec3 point_dir(const FrameJob *job, float px, float py)
{
    /* Координаты точки на «экране» перед камерой, центр = (0, 0) */
    const Framebuffer *fb = job->fb;
    float u = (px - fb->width * 0.5f) / fb->height;
    float v = (fb->height * 0.5f - py) / fb->height;
    return v_norm(v_add(v_add(v_scale(job->right, u), v_scale(job->up, v)),
                        v_scale(job->forward, job->fov)));
}

/* Луч через центр пикселя */
static vec3 pixel_dir(const FrameJob *job, int x, int y)
{
    return point_dir(job, x + 0.5f, y + 0.5f);
}

/*
 * Смещения 4 лучей внутри пикселя для сглаживания (в долях пикселя от центра).
 * Это «повёрнутая решётка» (rotated grid): точки не стоят квадратом, поэтому
 * и горизонтальные, и вертикальные края получают по 4 разных положения.
 */
static const float AA_OFFSET[4][2] = {
    { -0.125f, -0.375f }, { 0.375f, -0.125f }, { 0.125f, 0.375f }, { -0.375f, 0.125f }
};

/* Сглаженный пиксель: 4 луча = ровно один пакет, цвет — их среднее */
static void render_pixel_aa(FrameJob *job, int x, int y)
{
    RayPacket rays;
    const int live[4] = { 1, 1, 1, 1 };
    vec3 color[4];
    for (int i = 0; i < 4; i++)
        packet_set(&rays, i, job->pos,
                   point_dir(job, x + 0.5f + AA_OFFSET[i][0], y + 0.5f + AA_OFFSET[i][1]));

    trace4(job->kernel, job->scene, &rays, live, 1, color);

    vec3 sum = v_add(v_add(color[0], color[1]), v_add(color[2], color[3]));
    put_pixel(job->fb, &job->scene->atm, x, y, v_scale(sum, 0.25f));
}

static void render_tile(FrameJob *job, int tile)
{
    Framebuffer *fb = job->fb;
    int x0 = (tile % job->tiles_x) * TILE;
    int y0 = (tile / job->tiles_x) * TILE;
    int x1 = x0 + TILE < fb->width  ? x0 + TILE : fb->width;
    int y1 = y0 + TILE < fb->height ? y0 + TILE : fb->height;

    if (job->aa) {
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++)
                render_pixel_aa(job, x, y);
        return;
    }

    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x += 4) {
            /* Пакет из 4 соседних пикселей строки */
            RayPacket rays;
            int  live[4];
            vec3 color[4];
            for (int i = 0; i < 4; i++) {
                live[i] = x + i < x1;
                if (live[i])
                    packet_set(&rays, i, job->pos, pixel_dir(job, x + i, y));
                else
                    packet_set_dummy(&rays, i);
            }

            trace4(job->kernel, job->scene, &rays, live, 1, color);

            for (int i = 0; i < 4; i++)
                if (live[i])
                    put_pixel(fb, &job->scene->atm, x + i, y, color[i]);
        }
    }
}

/*
 * Функция потока. Поток берёт следующий свободный тайл, считает его,
 * берёт следующий — и так пока тайлы не кончатся. atomic_fetch_add
 * гарантирует, что два потока никогда не возьмут один и тот же тайл,
 * поэтому мьютекс не нужен: каждый пиксель пишет ровно один поток.
 */
static void *worker(void *arg)
{
    FrameJob *job = arg;
    for (;;) {
        int tile = atomic_fetch_add(&job->next_tile, 1);
        if (tile >= job->tiles_total)
            break;
        render_tile(job, tile);
    }
    return NULL;
}

void render_frame(Framebuffer *fb, const Scene *scene, const Camera *cam,
                  int threads, int simd, int aa)
{
    FrameJob job;
    job.aa     = aa;
    job.fb     = fb;
    job.scene  = scene;
    job.kernel = simd ? &KERNEL_SSE : &KERNEL_C;
    job.pos    = cam->pos;
    job.fov    = cam->fov;
    /* Базис камеры: forward — вперёд, right — вправо, up — вверх */
    job.forward = v_norm(v_sub(cam->target, cam->pos));
    job.right   = v_norm(v_cross(job.forward, v3(0, 1, 0)));
    job.up      = v_cross(job.right, job.forward);
    job.tiles_x     = (fb->width + TILE - 1) / TILE;
    job.tiles_total = job.tiles_x * ((fb->height + TILE - 1) / TILE);
    atomic_init(&job.next_tile, 0);

    if (threads > MAX_THREADS) threads = MAX_THREADS;
    if (threads <= 1) {
        worker(&job);   /* один поток — считаем прямо здесь */
        return;
    }

    /* Запускаем потоки (главный поток тоже работает) и ждём, пока все закончат */
    pthread_t ids[MAX_THREADS];
    for (int i = 0; i < threads - 1; i++)
        pthread_create(&ids[i], NULL, worker, &job);
    worker(&job);
    for (int i = 0; i < threads - 1; i++)
        pthread_join(ids[i], NULL);
}

int render_pick(const Scene *scene, const Camera *cam, int fb_w, int fb_h,
                int x, int y)
{
    /* Тот же луч, что для пикселя (x, y), но только один */
    FrameJob job;
    Framebuffer fake = { fb_w, fb_h, NULL };
    job.fb      = &fake;
    job.fov     = cam->fov;
    job.forward = v_norm(v_sub(cam->target, cam->pos));
    job.right   = v_norm(v_cross(job.forward, v3(0, 1, 0)));
    job.up      = v_cross(job.right, job.forward);

    RayPacket rays;
    packet_set(&rays, 0, cam->pos, pixel_dir(&job, x, y));
    for (int i = 1; i < 4; i++)
        packet_set_dummy(&rays, i);

    float t[4], id[4];
    KERNEL_SSE.march4(rays.data, scene->objects, scene->count, t, id);
    /* id 0 — пол, -1 — небо: это «не фигура» */
    return id[0] >= 1.0f ? (int)id[0] - 1 : -1;
}

int render_cpu_count(void)
{
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (int)n : 1;
}

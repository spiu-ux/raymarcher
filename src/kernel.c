#include "kernel.h"

const Kernel KERNEL_C   = { scene_sdf4_c,   march4_c   };
const Kernel KERNEL_SSE = { scene_sdf4_sse, march4_sse };

void scene_sdf4_c(const float *px, const float *py, const float *pz,
                  const SdfObject *objs, int count, float *dist, float *id)
{
    /* Скалярная версия: просто 4 раза вызываем обычную функцию */
    for (int i = 0; i < 4; i++) {
        int obj_id;
        dist[i] = objects_sdf(objs, count, v3(px[i], py[i], pz[i]), &obj_id);
        id[i]   = (float)obj_id;
    }
}

/*
 * Тот же алгоритм, что в march4_sse, но по одному лучу.
 * Каждый луч «активен», пока не попал в объект и не ушёл дальше MAX_DIST.
 */
void march4_c(const float *ray, const SdfObject *objs, int count,
              float *t_out, float *id_out)
{
    float t[4]      = { 0.0f, 0.0f, 0.0f, 0.0f };
    float hit_id[4] = { -1.0f, -1.0f, -1.0f, -1.0f };
    int   active[4] = { 1, 1, 1, 1 };

    for (int step = 0; step < MAX_STEPS; step++) {
        float px[4], py[4], pz[4], d[4], id[4];

        /* Текущая точка каждого луча: начало + направление * t */
        for (int i = 0; i < 4; i++) {
            px[i] = ray[i]     + ray[12 + i] * t[i];
            py[i] = ray[4 + i] + ray[16 + i] * t[i];
            pz[i] = ray[8 + i] + ray[20 + i] * t[i];
        }
        scene_sdf4_c(px, py, pz, objs, count, d, id);

        int any_active = 0;
        for (int i = 0; i < 4; i++) {
            if (!active[i])
                continue;
            if (d[i] < HIT_EPS * t[i]) {   /* попали */
                hit_id[i] = id[i];
                active[i] = 0;
                continue;
            }
            t[i] += d[i];                   /* шаг вперёд */
            if (!(t[i] <= MAX_DIST))        /* ушли в небо */
                active[i] = 0;
            any_active |= active[i];
        }
        if (!any_active)
            break;
    }

    for (int i = 0; i < 4; i++) {
        t_out[i]  = t[i];
        id_out[i] = hit_id[i];
    }
}

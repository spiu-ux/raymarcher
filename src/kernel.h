#ifndef KERNEL_H
#define KERNEL_H

#include "scene.h"

/*
 * «Ядро» рендера — две самые горячие функции, на которые уходит
 * почти всё время кадра. Каждая работает сразу с ПАКЕТОМ из 4 лучей.
 *
 * Есть две одинаковые по смыслу реализации:
 *   *_c   — на обычном C, лучи обрабатываются по одному (kernel.c);
 *   *_sse — на ассемблере NASM, 4 луча за одну инструкцию SSE (sdf_sse.asm).
 * Результаты у них совпадают бит в бит — это проверяет ./raymarcher --test.
 *
 * Эти константы продублированы в sdf_sse.asm — менять вместе!
 */
#define MAX_STEPS 96      /* сколько шагов луч делает максимум */
#define MAX_DIST  40.0f   /* дальше этого считаем, что луч ушёл в небо */
#define HIT_EPS   0.001f  /* попадание: расстояние < HIT_EPS * пройденный путь */

/*
 * Расстояние до сцены для 4 точек (px[i], py[i], pz[i]).
 * dist[i] — расстояние, id[i] — что ближе всего: 0 = пол, 1..count = фигура.
 * id хранится как float, потому что в SSE так удобнее.
 */
typedef void (*Sdf4Fn)(const float *px, const float *py, const float *pz,
                       const SdfObject *objs, int count,
                       float *dist, float *id);

/*
 * Ray marching для 4 лучей сразу.
 * ray — 24 числа: ox[4], oy[4], oz[4], dx[4], dy[4], dz[4]
 *       (сначала 4 координаты x начал лучей, потом 4 y и т.д.).
 * t[i]  — пройденное расстояние, id[i] — в кого попали, -1 = промах.
 */
typedef void (*March4Fn)(const float *ray, const SdfObject *objs, int count,
                         float *t, float *id);

/* Набор функций ядра: какое ядро используется — C или ассемблер */
typedef struct {
    Sdf4Fn   sdf4;
    March4Fn march4;
} Kernel;

void scene_sdf4_c(const float *px, const float *py, const float *pz,
                  const SdfObject *objs, int count, float *dist, float *id);
void march4_c(const float *ray, const SdfObject *objs, int count,
              float *t, float *id);

/* Реализованы в sdf_sse.asm */
void scene_sdf4_sse(const float *px, const float *py, const float *pz,
                    const SdfObject *objs, int count, float *dist, float *id);
void march4_sse(const float *ray, const SdfObject *objs, int count,
                float *t, float *id);

extern const Kernel KERNEL_C;
extern const Kernel KERNEL_SSE;

#endif

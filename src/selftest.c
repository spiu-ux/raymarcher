#include "selftest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel.h"
#include "scene.h"

/* Случайное число в диапазоне [lo, hi) */
static float rnd(float lo, float hi)
{
    return lo + (hi - lo) * ((float)rand() / ((float)RAND_MAX + 1.0f));
}

/* Совпадают ли два массива из 4 float бит в бит */
static int same4(const float *a, const float *b)
{
    return memcmp(a, b, 4 * sizeof(float)) == 0;
}

/*
 * Сравниваем ассемблерное ядро с ядром на C на случайных данных.
 * Так как формулы и порядок операций одинаковые, а SSE считает
 * sqrt, +, -, * по тем же правилам IEEE 754, что и обычный C,
 * результат должен совпадать полностью, до последнего бита.
 */
int run_selftest(void)
{
    Scene s;
    scene_init(&s);
    srand(12345);

    int errors = 0;
    const int N = 200000;

    /* 1. Расстояние до сцены для случайных точек и случайных форм */
    for (int k = 0; k < N; k++) {
        if (k % 1000 == 0)
            for (int i = 0; i < s.count; i++)
                s.objects[i].morph = rnd(0.0f, 1.0f);

        float px[4], py[4], pz[4];
        for (int i = 0; i < 4; i++) {
            px[i] = rnd(-4, 4); py[i] = rnd(-1, 3); pz[i] = rnd(-4, 4);
        }
        float dc[4], ic[4], ds[4], is[4];
        scene_sdf4_c(px, py, pz, s.objects, s.count, dc, ic);
        scene_sdf4_sse(px, py, pz, s.objects, s.count, ds, is);
        if (!same4(dc, ds) || !same4(ic, is)) {
            if (errors < 5)
                printf("  sdf4 расходится: C %f (id %g) / SSE %f (id %g)\n",
                       dc[0], ic[0], ds[0], is[0]);
            errors++;
        }
    }
    printf("sdf4:   %d точек x 4, расхождений: %d\n", N, errors);

    /* 2. Шагание по лучам для случайных лучей из разных мест */
    int march_errors = 0;
    for (int k = 0; k < N / 10; k++) {
        float ray[24];
        for (int i = 0; i < 4; i++) {
            vec3 o = v3(rnd(-5, 5), rnd(0.2f, 4), rnd(-5, 5));
            vec3 d = v_norm(v3(rnd(-1, 1), rnd(-1, 0.5f), rnd(-1, 1)));
            ray[i] = o.x; ray[4 + i] = o.y; ray[8 + i] = o.z;
            ray[12 + i] = d.x; ray[16 + i] = d.y; ray[20 + i] = d.z;
        }
        float tc[4], ic[4], ts[4], is[4];
        march4_c(ray, s.objects, s.count, tc, ic);
        march4_sse(ray, s.objects, s.count, ts, is);
        if (!same4(tc, ts) || !same4(ic, is)) {
            if (march_errors < 5)
                printf("  march4 расходится: C t=%f id=%g / SSE t=%f id=%g\n",
                       tc[0], ic[0], ts[0], is[0]);
            march_errors++;
        }
    }
    printf("march4: %d пакетов лучей, расхождений: %d\n", N / 10, march_errors);

    errors += march_errors;
    printf(errors == 0 ? "OK: ассемблерное ядро совпадает с C бит в бит\n"
                       : "ОШИБКА: ядра расходятся\n");
    return errors == 0 ? 0 : 1;
}

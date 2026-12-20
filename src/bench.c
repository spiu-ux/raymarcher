#include "bench.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "camera.h"
#include "framebuffer.h"
#include "render.h"
#include "scene.h"

/* Текущее время в секундах (монотонные часы: не прыгают при смене времени) */
static double now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

/* Название процессора из /proc/cpuinfo (Linux) */
static void cpu_name(char *out, size_t size)
{
    snprintf(out, size, "неизвестный процессор");
    FILE *f = fopen("/proc/cpuinfo", "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "model name", 10) == 0) {
            char *colon = strchr(line, ':');
            if (colon) {
                snprintf(out, size, "%s", colon + 2);
                out[strcspn(out, "\n")] = '\0';
            }
            break;
        }
    }
    fclose(f);
}

int run_bench(int width, int height, int frames)
{
    Framebuffer fb;
    if (fb_create(&fb, width, height) != 0)
        return 1;

    Scene scene;
    Orbit orbit;
    scene_init(&scene);
    orbit_init(&orbit);
    Camera cam = orbit_camera(&orbit);

    int cpus = render_cpu_count();
    struct { int threads, simd; const char *name; } modes[] = {
        { 1,    0, "1 поток, ядро C"      },
        { cpus, 0, "все ядра, ядро C"     },
        { 1,    1, "1 поток, ядро SSE"    },
        { cpus, 1, "все ядра, ядро SSE"   },
    };
    const int mode_count = (int)(sizeof modes / sizeof modes[0]);

    char cpu[128];
    cpu_name(cpu, sizeof cpu);
    printf("Процессор: %s, потоков: %d\n", cpu, cpus);
    printf("Кадр %dx%d, усреднение по %d кадрам\n\n", width, height, frames);
    printf("| Режим | Потоков | мс на кадр | FPS | Ускорение |\n");
    printf("| --- | ---: | ---: | ---: | ---: |\n");

    double base_ms = 0.0;
    for (int m = 0; m < mode_count; m++) {
        /* Один кадр «на разогрев»: прогреть кэш и запустить ядра процессора */
        render_frame(&fb, &scene, &cam, modes[m].threads, modes[m].simd, 0);

        double start = now_sec();
        for (int i = 0; i < frames; i++)
            render_frame(&fb, &scene, &cam, modes[m].threads, modes[m].simd, 0);
        double ms = (now_sec() - start) * 1000.0 / frames;

        if (m == 0)
            base_ms = ms;
        printf("| %s | %d | %.1f | %.1f | %.1fx |\n",
               modes[m].name, modes[m].threads, ms, 1000.0 / ms, base_ms / ms);
    }

    fb_save_ppm(&fb, "bench.ppm");
    printf("\nКадр сохранён в bench.ppm\n");
    fb_destroy(&fb);
    return 0;
}

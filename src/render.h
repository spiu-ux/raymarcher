#ifndef RENDER_H
#define RENDER_H

#include "camera.h"
#include "framebuffer.h"
#include "scene.h"

#define MAX_THREADS 64

/*
 * Посчитать весь кадр лучами и записать его в буфер.
 * threads — сколько потоков процессора использовать (1 = без потоков);
 * simd    — 0: ядро на C, 1: ядро на ассемблере SSE;
 * aa      — 1: сглаживание краёв (4 луча на пиксель, в 4 раза медленнее).
 */
void render_frame(Framebuffer *fb, const Scene *scene, const Camera *cam,
                  int threads, int simd, int aa);

/*
 * Какая фигура видна в пикселе (x, y) кадра размером fb_w x fb_h.
 * Возвращает номер фигуры или -1 (пол, небо). Это один луч из камеры.
 */
int  render_pick(const Scene *scene, const Camera *cam, int fb_w, int fb_h,
                 int x, int y);

/* Сколько ядер (логических процессоров) у компьютера */
int  render_cpu_count(void);

#endif

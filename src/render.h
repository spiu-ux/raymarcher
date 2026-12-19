#ifndef RENDER_H
#define RENDER_H

#include "camera.h"
#include "framebuffer.h"
#include "scene.h"

#define MAX_THREADS 64

/*
 * Посчитать весь кадр лучами и записать его в буфер.
 * threads — сколько потоков процессора использовать (1 = без потоков).
 */
void render_frame(Framebuffer *fb, const Scene *scene, const Camera *cam, int threads);

/* Сколько ядер (логических процессоров) у компьютера */
int  render_cpu_count(void);

#endif

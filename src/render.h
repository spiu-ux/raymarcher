#ifndef RENDER_H
#define RENDER_H

#include "framebuffer.h"
#include "scene.h"

/* Камера: где стоит, куда смотрит и насколько широкий угол обзора. */
typedef struct {
    vec3  pos;
    vec3  target;
    float fov;      /* «фокусное расстояние»: больше — уже угол */
} Camera;

/* Посчитать весь кадр лучами и записать его в буфер. */
void render_frame(Framebuffer *fb, const Scene *scene, const Camera *cam);

#endif

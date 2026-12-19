#ifndef RENDER_H
#define RENDER_H

#include "camera.h"
#include "framebuffer.h"
#include "scene.h"

/* Посчитать весь кадр лучами и записать его в буфер. */
void render_frame(Framebuffer *fb, const Scene *scene, const Camera *cam);

#endif

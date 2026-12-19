#ifndef CAMERA_H
#define CAMERA_H

#include "vec3.h"

/* Камера: где стоит, куда смотрит и насколько широкий угол обзора. */
typedef struct {
    vec3  pos;
    vec3  target;
    float fov;      /* «фокусное расстояние»: больше — уже угол */
} Camera;

/*
 * Орбитальное управление: камера летает по сфере вокруг точки target.
 * yaw — поворот вокруг вертикали, pitch — наклон вверх-вниз,
 * dist — расстояние до target.
 */
typedef struct {
    float yaw, pitch, dist;
    vec3  target;
} Orbit;

void   orbit_init(Orbit *o);
void   orbit_rotate(Orbit *o, float dx, float dy);       /* сдвиг мыши в пикселях */
void   orbit_zoom(Orbit *o, float steps);                /* колёсико */
void   orbit_move(Orbit *o, float forward, float right); /* WASD, уже умножено на время */
Camera orbit_camera(const Orbit *o);

#endif

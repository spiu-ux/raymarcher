#include "camera.h"

void orbit_init(Orbit *o)
{
    o->yaw    = 0.0f;
    o->pitch  = 0.28f;
    o->dist   = 5.4f;
    o->target = v3(0.0f, 0.5f, 0.0f);
}

void orbit_rotate(Orbit *o, float dx, float dy)
{
    o->yaw   -= dx * 0.005f;
    o->pitch += dy * 0.005f;
    /* не даём перевернуться через верх и уйти под пол */
    o->pitch = clampf(o->pitch, 0.05f, 1.45f);
}

void orbit_zoom(Orbit *o, float steps)
{
    o->dist = clampf(o->dist * powf(0.9f, steps), 1.5f, 20.0f);
}

void orbit_move(Orbit *o, float forward, float right)
{
    /* Двигаемся в горизонтальной плоскости относительно взгляда камеры */
    vec3 f = v3(-sinf(o->yaw), 0.0f, -cosf(o->yaw));
    vec3 r = v3(cosf(o->yaw), 0.0f, -sinf(o->yaw));
    o->target = v_add(o->target, v_add(v_scale(f, forward), v_scale(r, right)));
}

Camera orbit_camera(const Orbit *o)
{
    /* Сферические координаты -> точка в пространстве */
    vec3 offset = v3(sinf(o->yaw) * cosf(o->pitch),
                     sinf(o->pitch),
                     cosf(o->yaw) * cosf(o->pitch));
    Camera c;
    c.pos    = v_add(o->target, v_scale(offset, o->dist));
    c.target = o->target;
    c.fov    = 1.6f;
    return c;
}

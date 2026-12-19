#include <stdio.h>

#include "framebuffer.h"
#include "render.h"
#include "scene.h"
#include "window.h"

#define FB_W 320
#define FB_H 180

int main(void)
{
    Framebuffer fb;
    Window win = {0};
    Scene  scene;
    Camera cam = { v3(0.0f, 1.6f, 4.2f), v3(0.0f, 0.6f, 0.0f), 1.6f };

    scene_init(&scene);
    if (fb_create(&fb, FB_W, FB_H) != 0)
        return 1;
    if (window_open(&win, "raymarcher", 1280, 720, FB_W, FB_H) != 0)
        return 1;

    int running = 1;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT)
                running = 0;
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)
                running = 0;
            /* F12 — сохранить текущий кадр */
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F12)
                fb_save_ppm(&fb, "frame.ppm");
        }

        render_frame(&fb, &scene, &cam);
        window_present(&win, &fb);
    }

    window_close(&win);
    fb_destroy(&fb);
    return 0;
}

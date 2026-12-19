#include <stdio.h>
#include <string.h>

#include "camera.h"
#include "framebuffer.h"
#include "render.h"
#include "scene.h"
#include "selftest.h"
#include "window.h"

#define FB_W 320
#define FB_H 180

int main(int argc, char **argv)
{
    /* ./raymarcher --test — проверить ассемблерное ядро и выйти */
    if (argc > 1 && strcmp(argv[1], "--test") == 0)
        return run_selftest();

    Framebuffer fb;
    Window win = {0};
    Scene  scene;
    Orbit  orbit;

    scene_init(&scene);
    orbit_init(&orbit);
    if (fb_create(&fb, FB_W, FB_H) != 0)
        return 1;
    if (window_open(&win, "raymarcher", 1280, 720, FB_W, FB_H) != 0)
        return 1;

    int cpus    = render_cpu_count();
    int threads = cpus;   /* по умолчанию — все ядра */
    int simd    = 1;      /* по умолчанию — ассемблерное ядро */

    int mouse_x = -1, mouse_y = -1;   /* позиция мыши в пикселях окна */

    Uint64 last = SDL_GetPerformanceCounter();
    float  fps_time = 0.0f;
    int    fps_frames = 0;

    int running = 1;
    while (running) {
        /* Сколько секунд прошло с прошлого кадра */
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT:
                running = 0;
                break;
            case SDL_KEYDOWN:
                if (e.key.keysym.sym == SDLK_ESCAPE) running = 0;
                if (e.key.keysym.sym == SDLK_F12)    fb_save_ppm(&fb, "frame.ppm");
                /* T — переключить: один поток / все ядра */
                if (e.key.keysym.sym == SDLK_t)      threads = threads == 1 ? cpus : 1;
                /* M — переключить ядро: C / ассемблер SSE */
                if (e.key.keysym.sym == SDLK_m)      simd = !simd;
                break;
            case SDL_MOUSEMOTION:
                mouse_x = e.motion.x;
                mouse_y = e.motion.y;
                /* Вращение камеры — с зажатой правой кнопкой мыши */
                if (e.motion.state & SDL_BUTTON_RMASK)
                    orbit_rotate(&orbit, (float)e.motion.xrel, (float)e.motion.yrel);
                break;
            case SDL_MOUSEBUTTONDOWN:
                /* Левый клик по фигуре — сменить её отделку */
                if (e.button.button == SDL_BUTTON_LEFT) {
                    Camera cam = orbit_camera(&orbit);
                    int fx, fy;
                    window_to_buffer(&win, &fb, e.button.x, e.button.y, &fx, &fy);
                    scene_click(&scene, render_pick(&scene, &cam, fb.width, fb.height, fx, fy));
                }
                break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_LEAVE)
                    mouse_x = mouse_y = -1;
                break;
            case SDL_MOUSEWHEEL:
                orbit_zoom(&orbit, (float)e.wheel.y);
                break;
            }
        }

        /* WASD — перемещение точки, вокруг которой летает камера */
        const Uint8 *keys = SDL_GetKeyboardState(NULL);
        float speed = 2.5f * dt;
        orbit_move(&orbit,
                   speed * (keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S]),
                   speed * (keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A]));

        Camera cam = orbit_camera(&orbit);

        /* Какая фигура под мышью — она подсвечивается и меняет форму */
        int hovered = -1;
        if (mouse_x >= 0) {
            int fx, fy;
            window_to_buffer(&win, &fb, mouse_x, mouse_y, &fx, &fy);
            hovered = render_pick(&scene, &cam, fb.width, fb.height, fx, fy);
        }
        scene_update(&scene, hovered, dt);

        render_frame(&fb, &scene, &cam, threads, simd);
        window_present(&win, &fb);

        /* Раз в полсекунды пишем FPS в заголовок окна */
        fps_time += dt;
        fps_frames++;
        if (fps_time >= 0.5f) {
            char title[128];
            snprintf(title, sizeof title, "raymarcher | %.1f FPS | потоков: %d | ядро: %s",
                     fps_frames / fps_time, threads, simd ? "SSE" : "C");
            SDL_SetWindowTitle(win.window, title);
            fps_time = 0.0f;
            fps_frames = 0;
        }
    }

    window_close(&win);
    fb_destroy(&fb);
    return 0;
}

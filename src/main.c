#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "camera.h"
#include "framebuffer.h"
#include "render.h"
#include "scene.h"
#include "selftest.h"
#include "window.h"

/* Разрешения кадрового буфера, переключаются клавишами + и - */
static const int SIZES[][2] = { {160, 90}, {256, 144}, {320, 180}, {480, 270}, {640, 360} };
#define SIZE_COUNT   (int)(sizeof SIZES / sizeof SIZES[0])
#define SIZE_DEFAULT 2

static void print_help(void)
{
    printf("Управление:\n"
           "  правая кнопка мыши + движение — вращать камеру\n"
           "  колёсико — приблизить / отдалить, WASD — двигать камеру\n"
           "  навести мышь на фигуру — подсветка и смена формы\n"
           "  левый клик по фигуре — отделка: матовая / глянец / зеркало\n"
           "  1 / 2 / 3 — атмосфера: студия / закат / неон\n"
           "  + / - — разрешение кадра, T — 1 поток / все ядра, M — ядро C / SSE\n"
           "  S — сохранить кадр, Esc — выход\n");
}

/* Сохранить кадр в свободный файл screenshot_001.ppm, screenshot_002.ppm, ... */
static void save_screenshot(const Framebuffer *fb)
{
    char name[64];
    for (int i = 1; i < 1000; i++) {
        snprintf(name, sizeof name, "screenshot_%03d.ppm", i);
        FILE *f = fopen(name, "rb");
        if (f) {            /* такой файл уже есть — пробуем следующий номер */
            fclose(f);
            continue;
        }
        if (fb_save_ppm(fb, name) == 0)
            printf("сохранено: %s\n", name);
        return;
    }
}

int main(int argc, char **argv)
{
    /* ./raymarcher --test — проверить ассемблерное ядро и выйти */
    if (argc > 1 && strcmp(argv[1], "--test") == 0)
        return run_selftest();

    /* ./raymarcher --bench [ширина высота кадров] — замер скорости без окна */
    if (argc > 1 && strcmp(argv[1], "--bench") == 0) {
        int w = argc > 2 ? atoi(argv[2]) : 320;
        int h = argc > 3 ? atoi(argv[3]) : 180;
        int n = argc > 4 ? atoi(argv[4]) : 10;
        if (w < 4 || h < 4 || n < 1) {
            fprintf(stderr, "использование: ./raymarcher --bench [ширина высота кадров]\n");
            return 1;
        }
        return run_bench(w, h, n);
    }

    Framebuffer fb;
    Window win = {0};
    Scene  scene;
    Orbit  orbit;
    int    size = SIZE_DEFAULT;

    scene_init(&scene);
    orbit_init(&orbit);
    if (fb_create(&fb, SIZES[size][0], SIZES[size][1]) != 0)
        return 1;
    if (window_open(&win, "raymarcher", 1280, 720, fb.width, fb.height) != 0)
        return 1;
    print_help();

    int cpus    = render_cpu_count();
    int threads = cpus;   /* по умолчанию — все ядра */
    int simd    = 1;      /* по умолчанию — ассемблерное ядро */

    int mouse_x = -1, mouse_y = -1;   /* позиция мыши в пикселях окна */

    /* Смена атмосферы идёт плавно: от preset_from к preset_to за ~0.8 с */
    Atmosphere preset_from = scene.atm;
    int   preset_to   = PRESET_STUDIO;
    float preset_t    = 1.0f;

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
            case SDL_KEYDOWN: {
                SDL_Keycode key = e.key.keysym.sym;
                if (key == SDLK_ESCAPE) running = 0;
                if (key == SDLK_s)      save_screenshot(&fb);
                /* T — переключить: один поток / все ядра */
                if (key == SDLK_t)      threads = threads == 1 ? cpus : 1;
                /* M — переключить ядро: C / ассемблер SSE */
                if (key == SDLK_m)      simd = !simd;
                /* 1, 2, 3 — пресеты атмосферы */
                if (key >= SDLK_1 && key < SDLK_1 + PRESET_COUNT) {
                    preset_from = scene.atm;   /* начинаем с того, что видно сейчас */
                    preset_to   = (int)(key - SDLK_1);
                    preset_t    = 0.0f;
                }
                /* + и - — разрешение кадра */
                int new_size = size;
                if (key == SDLK_EQUALS || key == SDLK_PLUS || key == SDLK_KP_PLUS)
                    new_size = size + 1 < SIZE_COUNT ? size + 1 : size;
                if (key == SDLK_MINUS || key == SDLK_KP_MINUS)
                    new_size = size > 0 ? size - 1 : size;
                if (new_size != size) {
                    size = new_size;
                    fb_destroy(&fb);
                    if (fb_create(&fb, SIZES[size][0], SIZES[size][1]) != 0 ||
                        window_resize_buffer(&win, fb.width, fb.height) != 0)
                        running = 0;
                }
                break;
            }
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
        if (!running)
            break;

        /* WASD — перемещение точки, вокруг которой летает камера */
        const Uint8 *keys = SDL_GetKeyboardState(NULL);
        float speed = 2.5f * dt;
        orbit_move(&orbit,
                   speed * (keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S]),
                   speed * (keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A]));

        /* Плавный переход атмосферы */
        if (preset_t < 1.0f) {
            preset_t = fminf(1.0f, preset_t + dt * 1.25f);
            float k = preset_t * preset_t * (3.0f - 2.0f * preset_t);
            scene.atm = atmosphere_mix(&preset_from, &PRESETS[preset_to], k);
        }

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

        /* Раз в полсекунды пишем FPS и режим в заголовок окна */
        fps_time += dt;
        fps_frames++;
        if (fps_time >= 0.5f) {
            char title[160];
            snprintf(title, sizeof title,
                     "raymarcher | %.1f FPS | %dx%d | потоков: %d | ядро: %s | %s",
                     fps_frames / fps_time, fb.width, fb.height, threads,
                     simd ? "SSE" : "C", PRESET_NAMES[preset_to]);
            SDL_SetWindowTitle(win.window, title);
            fps_time = 0.0f;
            fps_frames = 0;
        }
    }

    window_close(&win);
    fb_destroy(&fb);
    return 0;
}

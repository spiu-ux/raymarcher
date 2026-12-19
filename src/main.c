#include <stdio.h>
#include <math.h>

#include "framebuffer.h"
#include "window.h"

#define FB_W 320
#define FB_H 180

/*
 * Второй шаг: показываем свой кадровый буфер в окне.
 * Градиент «дышит» со временем, чтобы было видно, что кадр
 * пересчитывается каждый раз заново.
 */
int main(void)
{
    Framebuffer fb;
    Window win = {0};

    if (fb_create(&fb, FB_W, FB_H) != 0)
        return 1;
    if (window_open(&win, "raymarcher", 1280, 720, FB_W, FB_H) != 0)
        return 1;

    int running = 1;
    while (running) {
        /* 1. Обработать события: закрытие окна, клавиша Esc */
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT)
                running = 0;
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)
                running = 0;
        }

        /* 2. Посчитать кадр */
        float t = SDL_GetTicks() / 1000.0f;
        int   b = (int)(128 + 127 * sinf(t));
        for (int y = 0; y < fb.height; y++)
            for (int x = 0; x < fb.width; x++)
                fb_set(&fb, x, y, x * 255 / (FB_W - 1), y * 255 / (FB_H - 1), b);

        /* 3. Показать кадр */
        window_present(&win, &fb);
    }

    window_close(&win);
    fb_destroy(&fb);
    return 0;
}

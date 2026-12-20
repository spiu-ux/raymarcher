#include "window.h"

#include <stdio.h>

static int create_texture(Window *w, int fb_w, int fb_h)
{
    /* STREAMING — значит будем обновлять пиксели каждый кадр */
    w->texture = SDL_CreateTexture(w->renderer, SDL_PIXELFORMAT_ARGB8888,
                                   SDL_TEXTUREACCESS_STREAMING, fb_w, fb_h);
    w->tex_w = fb_w;
    w->tex_h = fb_h;
    return w->texture ? 0 : -1;
}

int window_open(Window *w, const char *title, int win_w, int win_h,
                int fb_w, int fb_h)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return -1;
    }

    w->window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED,
                                 SDL_WINDOWPOS_CENTERED, win_w, win_h,
                                 SDL_WINDOW_RESIZABLE);
    if (!w->window) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return -1;
    }

    w->renderer = SDL_CreateRenderer(w->window, -1, 0);
    if (!w->renderer) {
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        return -1;
    }

    /* Растягивать маленький кадр плавно (линейная интерполяция),
       чтобы на большом окне не были видны квадратики пикселей */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    return create_texture(w, fb_w, fb_h);
}

int window_resize_buffer(Window *w, int fb_w, int fb_h)
{
    SDL_DestroyTexture(w->texture);
    return create_texture(w, fb_w, fb_h);
}

void window_present(Window *w, const Framebuffer *fb)
{
    window_draw_frame(w, fb);
    window_show(w);
}

void window_show(Window *w)
{
    SDL_RenderPresent(w->renderer);
}

void window_draw_frame(Window *w, const Framebuffer *fb)
{
    /* Кадр другого размера (например, чёткий кадр в покое) — новый холст */
    if (fb->width != w->tex_w || fb->height != w->tex_h)
        if (window_resize_buffer(w, fb->width, fb->height) != 0)
            return;

    /* Копируем наш массив пикселей в холст и растягиваем на всё окно */
    SDL_UpdateTexture(w->texture, NULL, fb->pixels,
                      fb->width * (int)sizeof(uint32_t));
    SDL_RenderClear(w->renderer);
    SDL_RenderCopy(w->renderer, w->texture, NULL, NULL);
}

void window_close(Window *w)
{
    if (w->texture)  SDL_DestroyTexture(w->texture);
    if (w->renderer) SDL_DestroyRenderer(w->renderer);
    if (w->window)   SDL_DestroyWindow(w->window);
    SDL_Quit();
}

void window_to_buffer(Window *w, const Framebuffer *fb, int wx, int wy,
                      int *fx, int *fy)
{
    /* Кадр растянут на всё окно, поэтому просто пропорция */
    int ww, wh;
    SDL_GetWindowSize(w->window, &ww, &wh);
    *fx = wx * fb->width / (ww > 0 ? ww : 1);
    *fy = wy * fb->height / (wh > 0 ? wh : 1);
}

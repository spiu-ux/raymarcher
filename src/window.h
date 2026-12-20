#ifndef WINDOW_H
#define WINDOW_H

#include <SDL2/SDL.h>

#include "framebuffer.h"

/*
 * Окно нужно только для одного: показать готовый кадровый буфер.
 * Сами пиксели считает наша программа, SDL их не рисует.
 * Буфер маленький (например 320x180), а окно большое —
 * видеокарта просто растягивает готовую картинку при выводе.
 */
typedef struct {
    SDL_Window   *window;
    SDL_Renderer *renderer;
    SDL_Texture  *texture;   /* «холст», в который копируем кадр */
    int           tex_w, tex_h;   /* размер холста */
} Window;

int  window_open(Window *w, const char *title, int win_w, int win_h,
                 int fb_w, int fb_h);
void window_close(Window *w);

/* Показать кадр на экране. Кадры могут быть разного размера:
   если размер изменился, холст пересоздаётся автоматически. */
void window_present(Window *w, const Framebuffer *fb);

/* То же в два шага: положить кадр в окно, (нарисовать поверх панель), показать */
void window_draw_frame(Window *w, const Framebuffer *fb);
void window_show(Window *w);

/* Перевести координаты мыши в окне в координаты пикселя буфера */
void window_to_buffer(Window *w, const Framebuffer *fb, int wx, int wy,
                      int *fx, int *fy);

/* Пересоздать холст под новый размер буфера (смена разрешения). */
int  window_resize_buffer(Window *w, int fb_w, int fb_h);

#endif

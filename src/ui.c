#include "ui.h"

#include "atmosphere.h"

/* Размеры кнопки и отступы в пикселях окна */
#define BTN_W   64
#define BTN_H   40
#define BTN_GAP 10
#define MARGIN  16
#define PAD     8     /* поле подложки вокруг кнопок */

/* Левый верхний угол кнопки i */
static void button_pos(int win_h, int i, int *x, int *y)
{
    (void)win_h;
    *x = MARGIN + PAD + i * (BTN_W + BTN_GAP);
    *y = win_h - MARGIN - PAD - BTN_H;
}

/* Цвет 0..1 (линейный) -> байт 0..255 с гаммой, как в рендере */
static Uint8 to_byte(float c)
{
    c = c < 0.0f ? 0.0f : (c > 1.0f ? 1.0f : c);
    return (Uint8)(powf(c, 1.0f / 2.2f) * 255.0f + 0.5f);
}

static void set_color(SDL_Renderer *r, vec3 c, Uint8 alpha)
{
    SDL_SetRenderDrawColor(r, to_byte(c.x), to_byte(c.y), to_byte(c.z), alpha);
}

/* Одна кнопка: сверху градиент неба, снизу полоска пола в две клетки */
static void draw_button(SDL_Renderer *r, int x, int y, const Atmosphere *a)
{
    int sky_h = BTN_H * 2 / 3;
    for (int row = 0; row < sky_h; row++) {
        float t = (float)row / (float)(sky_h - 1);     /* 0 — верх, 1 — горизонт */
        set_color(r, v_mix(a->sky_top, a->sky_horizon, t), 255);
        SDL_RenderDrawLine(r, x, y + row, x + BTN_W - 1, y + row);
    }
    /* «солнце» — маленький квадрат цвета солнечного света */
    SDL_Rect sun = { x + BTN_W - 18, y + 6, 8, 8 };
    set_color(r, v_scale(a->sun_color, 0.8f), 255);
    SDL_RenderFillRect(r, &sun);

    /* пол: клетки двух цветов */
    SDL_Rect floor_a = { x, y + sky_h, BTN_W / 2, BTN_H - sky_h };
    SDL_Rect floor_b = { x + BTN_W / 2, y + sky_h, BTN_W - BTN_W / 2, BTN_H - sky_h };
    set_color(r, a->floor_a, 255);
    SDL_RenderFillRect(r, &floor_a);
    set_color(r, a->floor_b, 255);
    SDL_RenderFillRect(r, &floor_b);
}

/* Рамка толщиной th пикселей вокруг прямоугольника */
static void draw_frame(SDL_Renderer *r, SDL_Rect box, int th)
{
    for (int i = 1; i <= th; i++) {
        SDL_Rect f = { box.x - i, box.y - i, box.w + 2 * i, box.h + 2 * i };
        SDL_RenderDrawRect(r, &f);
    }
}

void ui_draw(SDL_Renderer *r, int win_w, int win_h, int active, int hover)
{
    (void)win_w;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    /* Полупрозрачная тёмная подложка под всеми кнопками */
    SDL_Rect panel = {
        MARGIN, win_h - MARGIN - BTN_H - 2 * PAD,
        PRESET_COUNT * BTN_W + (PRESET_COUNT - 1) * BTN_GAP + 2 * PAD, BTN_H + 2 * PAD
    };
    SDL_SetRenderDrawColor(r, 20, 20, 28, 140);
    SDL_RenderFillRect(r, &panel);

    for (int i = 0; i < PRESET_COUNT; i++) {
        int x, y;
        button_pos(win_h, i, &x, &y);
        if (i == hover && i != active)
            y -= 3;                       /* кнопка под мышью приподнимается */
        draw_button(r, x, y, &PRESETS[i]);

        SDL_Rect box = { x, y, BTN_W, BTN_H };
        if (i == active) {
            SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
            draw_frame(r, box, 3);
        } else {
            SDL_SetRenderDrawColor(r, 255, 255, 255, i == hover ? 200 : 70);
            draw_frame(r, box, 1);
        }
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

int ui_hit(int win_w, int win_h, int x, int y)
{
    (void)win_w;
    for (int i = 0; i < PRESET_COUNT; i++) {
        int bx, by;
        button_pos(win_h, i, &bx, &by);
        if (x >= bx && x < bx + BTN_W && y >= by - 3 && y < by + BTN_H)
            return i;
    }
    return -1;
}

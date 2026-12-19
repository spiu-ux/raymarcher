#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdint.h>

/*
 * Кадровый буфер — обычный массив пикселей в памяти.
 * Каждый пиксель хранится как одно 32-битное число 0xAARRGGBB
 * (альфа, красный, зелёный, синий по 8 бит).
 * Пиксель (x, y) лежит в pixels[y * width + x].
 */
typedef struct {
    int       width;
    int       height;
    uint32_t *pixels;
} Framebuffer;

/* Выделить память под буфер. Возвращает 0 при успехе, -1 при ошибке. */
int  fb_create(Framebuffer *fb, int width, int height);
void fb_destroy(Framebuffer *fb);

/* Записать пиксель по трём компонентам 0..255. */
void fb_set(Framebuffer *fb, int x, int y, int r, int g, int b);

/* Сохранить буфер в файл формата PPM (простейший формат картинки). */
int  fb_save_ppm(const Framebuffer *fb, const char *path);

#endif

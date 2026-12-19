#include "framebuffer.h"

#include <stdio.h>
#include <stdlib.h>

int fb_create(Framebuffer *fb, int width, int height)
{
    fb->width  = width;
    fb->height = height;
    /* calloc сразу заполняет память нулями — получаем чёрную картинку */
    fb->pixels = calloc((size_t)width * height, sizeof(uint32_t));
    return fb->pixels ? 0 : -1;
}

void fb_destroy(Framebuffer *fb)
{
    free(fb->pixels);
    fb->pixels = NULL;
}

void fb_set(Framebuffer *fb, int x, int y, int r, int g, int b)
{
    /* Собираем три байта цвета в одно число 0xFFRRGGBB */
    fb->pixels[y * fb->width + x] =
        0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

int fb_save_ppm(const Framebuffer *fb, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;

    /* Заголовок PPM: "P6", ширина, высота, максимальное значение цвета */
    fprintf(f, "P6\n%d %d\n255\n", fb->width, fb->height);

    /* Дальше идут байты R, G, B каждого пикселя подряд */
    for (int i = 0; i < fb->width * fb->height; i++) {
        uint32_t p = fb->pixels[i];
        unsigned char rgb[3] = {
            (unsigned char)(p >> 16), (unsigned char)(p >> 8), (unsigned char)p
        };
        fwrite(rgb, 1, 3, f);
    }

    fclose(f);
    return 0;
}

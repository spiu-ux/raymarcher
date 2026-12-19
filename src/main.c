#include <stdio.h>

#include "framebuffer.h"

/*
 * Первый шаг: заполняем собственный кадровый буфер градиентом
 * и сохраняем его в файл gradient.ppm.
 */
int main(void)
{
    Framebuffer fb;
    if (fb_create(&fb, 320, 180) != 0) {
        fprintf(stderr, "не хватило памяти под кадр\n");
        return 1;
    }

    for (int y = 0; y < fb.height; y++) {
        for (int x = 0; x < fb.width; x++) {
            int r = x * 255 / (fb.width - 1);   /* слева направо краснеет */
            int g = y * 255 / (fb.height - 1);  /* сверху вниз зеленеет */
            fb_set(&fb, x, y, r, g, 128);
        }
    }

    fb_save_ppm(&fb, "gradient.ppm");
    printf("сохранено: gradient.ppm\n");

    fb_destroy(&fb);
    return 0;
}

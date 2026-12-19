#ifndef BENCH_H
#define BENCH_H

/*
 * Замер скорости без окна: один и тот же кадр считается в четырёх
 * режимах (1 поток / все ядра, ядро C / ассемблер SSE), печатается
 * таблица в формате Markdown — её можно вставить прямо в README.
 * Запуск: ./raymarcher --bench [ширина высота кадров]
 */
int run_bench(int width, int height, int frames);

#endif

#ifndef SELFTEST_H
#define SELFTEST_H

/* Проверка: ассемблерное ядро даёт те же числа, что и ядро на C.
   Возвращает 0, если всё совпало. Запуск: ./raymarcher --test */
int run_selftest(void);

#endif

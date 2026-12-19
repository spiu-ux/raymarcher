#ifndef ATMOSPHERE_H
#define ATMOSPHERE_H

#include "vec3.h"

/*
 * Атмосфера сцены — всё, что задаёт настроение картинки:
 * небо, солнце, заполняющий свет, туман и цвет пола.
 * Цвета здесь «линейные»: они могут быть больше 1 (яркий свет),
 * в обычный диапазон 0..1 их переводит постобработка.
 */
typedef struct {
    vec3  sky_top;      /* цвет неба в зените */
    vec3  sky_horizon;  /* цвет неба у горизонта, им же окрашен туман */
    vec3  sun_dir;      /* направление НА солнце (единичный вектор) */
    vec3  sun_color;    /* цвет и яркость солнечного света */
    vec3  ambient;      /* рассеянный свет, который освещает тени */
    vec3  floor_a;      /* две клетки шахматного пола */
    vec3  floor_b;
    float fog;          /* плотность тумана: 0 — нет тумана */
    float exposure;     /* «выдержка»: больше — светлее */
    float vignette;     /* затемнение углов кадра: 0 — нет */
} Atmosphere;

enum { PRESET_STUDIO, PRESET_SUNSET, PRESET_NEON, PRESET_COUNT };

extern const Atmosphere PRESETS[PRESET_COUNT];
extern const char      *PRESET_NAMES[PRESET_COUNT];

/* Плавный переход между двумя атмосферами: t = 0 -> a, t = 1 -> b */
Atmosphere atmosphere_mix(const Atmosphere *a, const Atmosphere *b, float t);

#endif

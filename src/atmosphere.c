#include "atmosphere.h"

/* Направление на солнце задаём «примерно» и нормируем при старте */
#define SUN(x, y, z) { (x), (y), (z) }

const Atmosphere PRESETS[PRESET_COUNT] = {
    [PRESET_STUDIO] = {
        .sky_top     = { 0.30f, 0.50f, 0.85f },
        .sky_horizon = { 0.80f, 0.84f, 0.90f },
        .sun_dir     = SUN(-0.50f, 0.80f, 0.40f),
        .sun_color   = { 1.10f, 1.05f, 1.00f },
        .ambient     = { 0.15f, 0.17f, 0.21f },
        .floor_a     = { 0.85f, 0.85f, 0.85f },
        .floor_b     = { 0.62f, 0.62f, 0.65f },
        .fog         = 0.0012f,
        .exposure    = 0.95f,
        .vignette    = 0.30f,
    },
    [PRESET_SUNSET] = {
        .sky_top     = { 0.15f, 0.18f, 0.42f },
        .sky_horizon = { 0.95f, 0.50f, 0.30f },
        .sun_dir     = SUN(-0.90f, 0.25f, 0.35f),
        .sun_color   = { 1.70f, 0.90f, 0.50f },
        .ambient     = { 0.13f, 0.10f, 0.16f },
        .floor_a     = { 0.80f, 0.72f, 0.64f },
        .floor_b     = { 0.55f, 0.48f, 0.44f },
        .fog         = 0.0030f,
        .exposure    = 1.00f,
        .vignette    = 0.45f,
    },
    [PRESET_NEON] = {
        .sky_top     = { 0.01f, 0.01f, 0.04f },
        .sky_horizon = { 0.14f, 0.03f, 0.22f },
        .sun_dir     = SUN(0.70f, 0.45f, 0.30f),
        .sun_color   = { 0.30f, 0.95f, 1.30f },
        .ambient     = { 0.12f, 0.03f, 0.16f },
        .floor_a     = { 0.12f, 0.12f, 0.16f },
        .floor_b     = { 0.03f, 0.03f, 0.05f },
        .fog         = 0.0040f,
        .exposure    = 1.30f,
        .vignette    = 0.55f,
    },
};

const char *PRESET_NAMES[PRESET_COUNT] = { "студия", "закат", "неон" };

Atmosphere atmosphere_mix(const Atmosphere *a, const Atmosphere *b, float t)
{
    Atmosphere r;
    r.sky_top     = v_mix(a->sky_top, b->sky_top, t);
    r.sky_horizon = v_mix(a->sky_horizon, b->sky_horizon, t);
    r.sun_dir     = v_norm(v_mix(v_norm(a->sun_dir), v_norm(b->sun_dir), t));
    r.sun_color   = v_mix(a->sun_color, b->sun_color, t);
    r.ambient     = v_mix(a->ambient, b->ambient, t);
    r.floor_a     = v_mix(a->floor_a, b->floor_a, t);
    r.floor_b     = v_mix(a->floor_b, b->floor_b, t);
    r.fog         = mixf(a->fog, b->fog, t);
    r.exposure    = mixf(a->exposure, b->exposure, t);
    r.vignette    = mixf(a->vignette, b->vignette, t);
    return r;
}

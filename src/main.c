#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "camera.h"
#include "framebuffer.h"
#include "render.h"
#include "scene.h"
#include "selftest.h"
#include "ui.h"
#include "window.h"

/* Разрешения кадрового буфера: их подбирает автоматика или клавиши + и - */
static const int SIZES[][2] = { {160, 90}, {256, 144}, {320, 180}, {480, 270},
                                {640, 360}, {800, 450}, {960, 540} };
#define SIZE_COUNT   (int)(sizeof SIZES / sizeof SIZES[0])
#define SIZE_DEFAULT 2

/* Разрешение чёткого кадра, который считается, когда картинка замерла */
#define HQ_W 960
#define HQ_H 540

static void print_help(void)
{
    printf("Управление:\n"
           "  вращать камеру: стрелки, или зажать левую/правую кнопку мыши и вести\n"
           "  колёсико — приблизить / отдалить, WASD — двигать камеру\n"
           "  навести мышь на фигуру — подсветка и смена формы\n"
           "  короткий левый клик по фигуре — отделка: матовая / глянец / зеркало\n"
           "  1 / 2 / 3 или кнопки в левом нижнем углу — атмосфера: студия / закат / неон\n"
           "  + / - — разрешение кадра вручную, 0 — снова подбирать автоматически\n"
           "  F — сглаживание краёв: авто / всегда / выкл\n"
           "      (авто — когда всё замерло на полсекунды, кадр пересчитывается\n"
           "       чётким: 960x540 и 4 луча на пиксель)\n"
           "  T — 1 поток / все ядра, M — ядро C / SSE\n"
           "  P — сохранить кадр, Esc — выход\n");
}

/* Показать кадр и поверх него панель выбора атмосферы */
static void present(Window *w, const Framebuffer *fb, int active, int hover)
{
    int ww, wh;
    SDL_GetWindowSize(w->window, &ww, &wh);
    window_draw_frame(w, fb);
    ui_draw(w->renderer, ww, wh, active, hover);
    window_show(w);
}

/* Пересоздать кадровый буфер под разрешение SIZES[new_size] */
static int set_size(Framebuffer *fb, int *size, int new_size)
{
    if (new_size < 0 || new_size >= SIZE_COUNT || new_size == *size)
        return 0;
    *size = new_size;
    fb_destroy(fb);
    return fb_create(fb, SIZES[new_size][0], SIZES[new_size][1]);
}

/* Сохранить кадр в свободный файл screenshot_001.ppm, screenshot_002.ppm, ... */
static void save_screenshot(const Framebuffer *fb)
{
    char name[64];
    for (int i = 1; i < 1000; i++) {
        snprintf(name, sizeof name, "screenshot_%03d.ppm", i);
        FILE *f = fopen(name, "rb");
        if (f) {            /* такой файл уже есть — пробуем следующий номер */
            fclose(f);
            continue;
        }
        if (fb_save_ppm(fb, name) == 0)
            printf("сохранено: %s\n", name);
        return;
    }
}

int main(int argc, char **argv)
{
    /* ./raymarcher --test — проверить ассемблерное ядро и выйти */
    if (argc > 1 && strcmp(argv[1], "--test") == 0)
        return run_selftest();

    /* ./raymarcher --bench [ширина высота кадров] — замер скорости без окна */
    if (argc > 1 && strcmp(argv[1], "--bench") == 0) {
        int w = argc > 2 ? atoi(argv[2]) : 320;
        int h = argc > 3 ? atoi(argv[3]) : 180;
        int n = argc > 4 ? atoi(argv[4]) : 10;
        if (w < 4 || h < 4 || n < 1) {
            fprintf(stderr, "использование: ./raymarcher --bench [ширина высота кадров]\n");
            return 1;
        }
        return run_bench(w, h, n);
    }

    Framebuffer fb;
    Framebuffer hq;          /* чёткий кадр для режима «авто» */
    Window win = {0};
    Scene  scene;
    Orbit  orbit;
    int    size = SIZE_DEFAULT;

    scene_init(&scene);
    orbit_init(&orbit);
    if (fb_create(&fb, SIZES[size][0], SIZES[size][1]) != 0 ||
        fb_create(&hq, HQ_W, HQ_H) != 0)
        return 1;
    if (window_open(&win, "raymarcher", 1280, 720, fb.width, fb.height) != 0)
        return 1;
    print_help();

    int cpus    = render_cpu_count();
    int threads = cpus;   /* по умолчанию — все ядра */
    int simd    = 1;      /* по умолчанию — ассемблерное ядро */
    /*
     * Режим сглаживания. АВТО: пока что-то движется, кадр считается быстро,
     * в низком разрешении и без сглаживания; когда всё замерло на STILL_DELAY
     * секунд, один раз считаем чёткий кадр — в разрешении HQ_W x HQ_H и с
     * 4 лучами на пиксель — и показываем его, пока ничего не изменится.
     * Так делают 3D-редакторы, например Blender.
     */
    enum { AA_AUTO, AA_ON, AA_OFF, AA_MODES };
    static const char *AA_NAMES[AA_MODES] = { "авто", "всегда", "выкл" };
    const float STILL_DELAY = 0.5f;
    int   aa_mode    = AA_AUTO;
    float still_time = 0.0f;   /* сколько секунд ничего не менялось */
    float cam_still  = 1.0f;   /* сколько секунд не двигалась камера */
    const float CAM_SETTLE = 0.15f;  /* камера считается остановившейся */
    Framebuffer *shown = &fb;  /* какой кадр сейчас на экране */
    int   aa_ready   = 0;      /* чёткий кадр уже посчитан и показан */

    /*
     * Адаптивное разрешение: замеряем, сколько миллисекунд считается быстрый
     * кадр, и раз в полсекунды подбираем самое большое разрешение, при котором
     * кадр укладывается в TARGET_MS (около 30 FPS). Быстрый процессор получит
     * чёткую картинку и в движении, медленный — плавное движение.
     */
    const float TARGET_MS = 30.0f;
    int   auto_res   = 1;      /* 0 — пользователь выбрал разрешение сам */
    float frame_ms   = 0.0f;   /* сглаженное время быстрого кадра */
    float res_timer  = 0.0f;

    int mouse_x = -1, mouse_y = -1;   /* позиция мыши в пикселях окна */
    int ui_hover = -1;                /* кнопка атмосферы под мышью */

    /* Левая кнопка: короткий клик — действие с фигурой, перетаскивание —
       вращение камеры (удобно на тачпаде, где правую кнопку не зажать) */
    int left_down = 0;     /* левая кнопка зажата над сценой */
    int left_drag = 0;     /* мышь сдвинулась — это уже перетаскивание */
    int drag_dx = 0, drag_dy = 0;   /* сколько мышь прошла с нажатия */

    /* Смена атмосферы идёт плавно: от preset_from к preset_to за ~0.8 с */
    Atmosphere preset_from = scene.atm;
    int   preset_to   = PRESET_STUDIO;
    float preset_t    = 1.0f;

    Uint64 last = SDL_GetPerformanceCounter();
    float  fps_time = 0.0f;
    int    fps_frames = 0;

    int running = 1;
    while (running) {
        /* Сколько секунд прошло с прошлого кадра */
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;

        static int first_frame = 1;   /* первый кадр нужно посчитать в любом случае */
        int changed     = first_frame; /* изменилось ли что-то, что видно на картинке */
        first_frame = 0;
        int cam_changed = 0;   /* сдвинулась ли камера (это отдельный случай) */

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT:
                running = 0;
                break;
            case SDL_KEYDOWN: {
                /* scancode — физическая клавиша, а не буква: так горячие клавиши
                   работают и при русской раскладке (F, а не «А») */
                SDL_Scancode key = e.key.keysym.scancode;
                if (key == SDL_SCANCODE_ESCAPE) running = 0;
                /* P — сохранить кадр; если на экране чёткий кадр, сохраняем его */
                if (key == SDL_SCANCODE_P)      save_screenshot(shown);
                /* T — переключить: один поток / все ядра */
                if (key == SDL_SCANCODE_T)      threads = threads == 1 ? cpus : 1;
                /* M — переключить ядро: C / ассемблер SSE */
                if (key == SDL_SCANCODE_M)      simd = !simd;
                /* F — режим сглаживания: авто -> всегда -> выкл */
                if (key == SDL_SCANCODE_F) {
                    aa_mode = (aa_mode + 1) % AA_MODES;
                    changed = 1;
                }
                /* 1, 2, 3 — пресеты атмосферы */
                if (key >= SDL_SCANCODE_1 && key < SDL_SCANCODE_1 + PRESET_COUNT) {
                    preset_from = scene.atm;   /* начинаем с того, что видно сейчас */
                    preset_to   = (int)(key - SDL_SCANCODE_1);
                    preset_t    = 0.0f;
                    changed     = 1;
                }
                /* + и - — разрешение вручную (автоподбор выключается) */
                int new_size = size;
                if (key == SDL_SCANCODE_EQUALS || key == SDL_SCANCODE_KP_PLUS)
                    new_size = size + 1;
                if (key == SDL_SCANCODE_MINUS || key == SDL_SCANCODE_KP_MINUS)
                    new_size = size - 1;
                if (new_size != size) {
                    auto_res = 0;
                    if (set_size(&fb, &size, new_size) != 0)
                        running = 0;
                    changed = cam_changed = 1;
                }
                /* 0 — снова подбирать разрешение автоматически */
                if (key == SDL_SCANCODE_0 || key == SDL_SCANCODE_KP_0) {
                    auto_res  = 1;
                    res_timer = 0.0f;
                }
                break;
            }
            case SDL_MOUSEMOTION:
                mouse_x = e.motion.x;
                mouse_y = e.motion.y;
                {
                    int ww, wh;
                    SDL_GetWindowSize(win.window, &ww, &wh);
                    int h = ui_hit(ww, wh, mouse_x, mouse_y);
                    if (h != ui_hover) {
                        ui_hover = h;
                        changed  = 1;   /* перерисовать подсветку кнопки */
                    }
                }
                /* Левая кнопка зажата: после сдвига больше чем на 4 пикселя
                   считаем это перетаскиванием, а не кликом */
                if (left_down && !left_drag) {
                    drag_dx += e.motion.xrel;
                    drag_dy += e.motion.yrel;
                    if (abs(drag_dx) + abs(drag_dy) > 4)
                        left_drag = 1;
                }
                /* Вращение камеры — правой кнопкой или перетаскиванием левой */
                if ((e.motion.state & SDL_BUTTON_RMASK) || left_drag) {
                    orbit_rotate(&orbit, (float)e.motion.xrel, (float)e.motion.yrel);
                    changed = cam_changed = 1;
                }
                break;
            case SDL_MOUSEBUTTONDOWN:
                /* Левый клик по кнопке атмосферы — сменить пресет */
                if (e.button.button == SDL_BUTTON_LEFT) {
                    int ww, wh;
                    SDL_GetWindowSize(win.window, &ww, &wh);
                    int b = ui_hit(ww, wh, e.button.x, e.button.y);
                    if (b >= 0) {
                        if (b != preset_to) {
                            preset_from = scene.atm;
                            preset_to   = b;
                            preset_t    = 0.0f;
                        }
                        changed = 1;
                        break;
                    }
                }
                /* Над сценой: ждём, клик это или перетаскивание */
                if (e.button.button == SDL_BUTTON_LEFT) {
                    left_down = 1;
                    left_drag = 0;
                    drag_dx = drag_dy = 0;
                }
                break;
            case SDL_MOUSEBUTTONUP:
                if (e.button.button == SDL_BUTTON_LEFT && left_down) {
                    /* Мышь не двигалась — это клик: сменить отделку фигуры */
                    if (!left_drag) {
                        Camera cam = orbit_camera(&orbit);
                        int fx, fy;
                        window_to_buffer(&win, &fb, e.button.x, e.button.y, &fx, &fy);
                        scene_click(&scene, render_pick(&scene, &cam, fb.width, fb.height, fx, fy));
                        changed = 1;
                    }
                    left_down = left_drag = 0;
                }
                break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_LEAVE) {
                    mouse_x = mouse_y = -1;
                    ui_hover = -1;
                }
                break;
            case SDL_MOUSEWHEEL:
                orbit_zoom(&orbit, (float)e.wheel.y);
                changed = cam_changed = 1;
                break;
            }
        }
        if (!running)
            break;

        /* WASD — перемещение точки, вокруг которой летает камера */
        const Uint8 *keys = SDL_GetKeyboardState(NULL);
        float speed = 2.5f * dt;
        /* Стрелки — вращение камеры: влево/вправо облёт, вверх/вниз наклон */
        int turn_x = keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT];
        int turn_y = keys[SDL_SCANCODE_UP] - keys[SDL_SCANCODE_DOWN];
        if (turn_x || turn_y) {
            /* orbit_rotate принимает сдвиг мыши в пикселях: 300 «пикселей»
               в секунду — примерно 85 градусов в секунду */
            orbit_rotate(&orbit, -300.0f * dt * turn_x, 300.0f * dt * turn_y);
            changed = cam_changed = 1;
        }
        int move_f = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
        int move_r = keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
        if (move_f || move_r) {
            orbit_move(&orbit, speed * move_f, speed * move_r);
            changed = cam_changed = 1;
        }

        /* Плавный переход атмосферы */
        if (preset_t < 1.0f) {
            preset_t = fminf(1.0f, preset_t + dt * 1.25f);
            float k = preset_t * preset_t * (3.0f - 2.0f * preset_t);
            scene.atm = atmosphere_mix(&preset_from, &PRESETS[preset_to], k);
            changed = 1;
        }

        Camera cam = orbit_camera(&orbit);

        /* Какая фигура под мышью — она подсвечивается и меняет форму */
        int hovered = -1;
        if (mouse_x >= 0 && ui_hover < 0) {
            int fx, fy;
            window_to_buffer(&win, &fb, mouse_x, mouse_y, &fx, &fy);
            hovered = render_pick(&scene, &cam, fb.width, fb.height, fx, fy);
        }
        if (scene_update(&scene, hovered, dt))
            changed = 1;

        /* Сколько времени картинка стоит на месте */
        if (changed) {
            still_time = 0.0f;
            aa_ready   = 0;
        } else {
            still_time += dt;
        }
        cam_still = cam_changed ? 0.0f : cam_still + dt;

        if (aa_mode == AA_AUTO && aa_ready) {
            /* Чёткий кадр уже на экране и ничего не меняется —
               пересчитывать незачем, даём процессору отдохнуть */
            present(&win, &hq, preset_to, ui_hover);
            SDL_Delay(10);
        } else if (aa_mode == AA_AUTO && still_time >= STILL_DELAY) {
            /* Картинка замерла — один раз считаем чёткий кадр */
            render_frame(&hq, &scene, &cam, threads, simd, 1);
            present(&win, &hq, preset_to, ui_hover);
            shown    = &hq;
            aa_ready = 1;
        } else if (aa_mode == AA_AUTO && cam_still >= CAM_SETTLE && changed) {
            /* Камера стоит, меняется только сцена (наведение, клик, пресет):
               плавность движения камеры не нужна, поэтому сразу высокое
               разрешение, но без сглаживания — так анимация остаётся чёткой */
            render_frame(&hq, &scene, &cam, threads, simd, 0);
            present(&win, &hq, preset_to, ui_hover);
            shown = &hq;
            fps_time += dt;
            fps_frames++;
        } else if (aa_mode == AA_AUTO && cam_still >= CAM_SETTLE) {
            /* Ничего не меняется, ждём STILL_DELAY — показываем последний кадр */
            present(&win, shown, preset_to, ui_hover);
            SDL_Delay(5);
        } else {
            /* Обычный быстрый кадр (в режиме «всегда» — со сглаживанием) */
            Uint64 t0 = SDL_GetPerformanceCounter();
            render_frame(&fb, &scene, &cam, threads, simd, aa_mode == AA_ON);
            float ms = 1000.0f * (float)(SDL_GetPerformanceCounter() - t0) /
                       (float)SDL_GetPerformanceFrequency();
            present(&win, &fb, preset_to, ui_hover);
            shown = &fb;
            fps_time += dt;
            fps_frames++;

            /* Сглаженное время кадра: не реагируем на одиночные выбросы */
            frame_ms = frame_ms == 0.0f ? ms : frame_ms * 0.8f + ms * 0.2f;
            res_timer += dt;

            if (auto_res && res_timer >= 0.3f) {
                res_timer = 0.0f;
                /* Время кадра растёт пропорционально числу пикселей. Ищем самое
                   большое разрешение, при котором оценка укладывается в TARGET_MS */
                float px_now = (float)(SIZES[size][0] * SIZES[size][1]);
                int best = 0;
                for (int i = 0; i < SIZE_COUNT; i++) {
                    float est = frame_ms * (float)(SIZES[i][0] * SIZES[i][1]) / px_now;
                    if (est < TARGET_MS)
                        best = i;
                }
                /* Вниз идём сразу, вверх — не больше чем на 2 ступени за раз,
                   чтобы оценка не «перелетела» из-за неточного замера */
                if (best > size + 2)
                    best = size + 2;
                /* Запас: уменьшаем, только если кадр явно дольше цели,
                   иначе разрешение «дёргалось» бы туда-обратно на границе */
                if (best < size && frame_ms < TARGET_MS * 1.3f)
                    best = size;
                if (best != size) {
                    frame_ms *= (float)(SIZES[best][0] * SIZES[best][1]) / px_now;
                    if (set_size(&fb, &size, best) != 0)
                        running = 0;
                }
            }
        }

        /* Раз в полсекунды пишем FPS и режим в заголовок окна */
        static float title_time = 0.0f;
        title_time += dt;
        if (title_time >= 0.5f) {
            char title[320];   /* русские буквы занимают по 2 байта */
            char aa_text[48];
            if (aa_mode == AA_AUTO)
                snprintf(aa_text, sizeof aa_text, "авто%s", aa_ready ? " (готово)" : "");
            else
                snprintf(aa_text, sizeof aa_text, "%s", AA_NAMES[aa_mode]);
            float fps = fps_time > 0.0f ? fps_frames / fps_time : 0.0f;
            snprintf(title, sizeof title,
                     "raymarcher | %.1f FPS | %dx%d%s | потоков: %d | ядро: %s | сглаживание: %s | %s",
                     fps, fb.width, fb.height, auto_res ? " (авто)" : "", threads,
                     simd ? "SSE" : "C", aa_text, PRESET_NAMES[preset_to]);
            SDL_SetWindowTitle(win.window, title);
            title_time = 0.0f;
            if (fps_frames > 0) {
                fps_time = 0.0f;
                fps_frames = 0;
            }
        }
    }

    window_close(&win);
    fb_destroy(&fb);
    fb_destroy(&hq);
    return 0;
}

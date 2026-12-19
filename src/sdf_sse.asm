; =============================================================================
;  sdf_sse.asm — ядро рендера на SSE: 4 луча за одну инструкцию.
;
;  Регистр XMM вмещает 4 числа float. Если в xmm0 лежат x-координаты
;  четырёх точек, то одна инструкция subps вычитает центр фигуры сразу
;  из всех четырёх. Это и есть SIMD (Single Instruction, Multiple Data).
;
;  Соглашение о вызовах System V AMD64 (Linux):
;    целые аргументы и указатели: rdi, rsi, rdx, rcx, r8, r9, дальше стек;
;    регистры xmm0-xmm15, rax, rcx, rdx, rsi, rdi, r8-r11 можно портить.
;
;  Используется только SSE/SSE2 — есть на любом процессоре x86-64.
; =============================================================================

default rel                       ; адреса констант считаем относительно rip

; --- константы, должны совпадать с kernel.h --------------------------------
MAX_STEPS   equ 96

; --- смещения полей в структуре SdfObject (8 float = 32 байта) -------------
OBJ_CX      equ 0
OBJ_CY      equ 4
OBJ_CZ      equ 8
OBJ_RADIUS  equ 12
OBJ_HALF    equ 16
OBJ_ROUND   equ 20
OBJ_MORPH   equ 24
OBJ_SIZE    equ 32

section .rodata
align 16
abs_mask:   times 4 dd 0x7FFFFFFF ; and с этой маской обнуляет знак = модуль числа
minus_one:  times 4 dd -1.0       ; id «промах»
hit_eps:    times 4 dd 0.001      ; HIT_EPS
max_dist:   times 4 dd 40.0       ; MAX_DIST

; Загрузить одно поле фигуры и «размножить» его на все 4 места регистра:
;   movss  кладёт число в нижнее место, shufps ..., 0 копирует его в остальные.
%macro BROADCAST 2                ; %1 = xmm-регистр, %2 = смещение поля
    movss   %1, [rdx + %2]
    shufps  %1, %1, 0
%endmacro

section .text
global scene_sdf4_sse
global march4_sse

; -----------------------------------------------------------------------------
;  sdf4_core — внутренняя функция: расстояние до сцены для 4 точек.
;  Вход:   xmm0 = 4 x, xmm1 = 4 y, xmm2 = 4 z
;          r10  = указатель на массив SdfObject, r11d = их количество
;  Выход:  xmm3 = 4 расстояния, xmm4 = 4 id (float)
;  Портит: xmm5-xmm13, rax, rdx, rsi
;  Формула та же, что в objects_sdf (scene.c), в том же порядке операций.
; -----------------------------------------------------------------------------
sdf4_core:
    movaps  xmm3, xmm1            ; лучшее расстояние = до пола = y
    xorps   xmm4, xmm4            ; лучший id = 0 (пол)
    mov     rdx, r10              ; rdx — указатель на текущую фигуру
    xor     eax, eax              ; eax — номер фигуры

.next_object:
    cmp     eax, r11d
    jge     .done

    ; --- точка относительно центра фигуры: d = p - c ---
    BROADCAST xmm5, OBJ_CX
    movaps  xmm6, xmm0
    subps   xmm6, xmm5            ; xmm6 = dx
    BROADCAST xmm5, OBJ_CY
    movaps  xmm7, xmm1
    subps   xmm7, xmm5            ; xmm7 = dy
    BROADCAST xmm5, OBJ_CZ
    movaps  xmm8, xmm2
    subps   xmm8, xmm5            ; xmm8 = dz

    ; --- расстояние до шара: sqrt(dx*dx + dy*dy + dz*dz) - radius ---
    movaps  xmm9, xmm6
    mulps   xmm9, xmm6
    movaps  xmm10, xmm7
    mulps   xmm10, xmm7
    addps   xmm9, xmm10
    movaps  xmm10, xmm8
    mulps   xmm10, xmm8
    addps   xmm9, xmm10
    sqrtps  xmm9, xmm9
    BROADCAST xmm5, OBJ_RADIUS
    subps   xmm9, xmm5            ; xmm9 = d_sphere

    ; --- расстояние до скруглённого куба ---
    ; q = |d| - half
    BROADCAST xmm5, OBJ_HALF
    movaps  xmm13, [abs_mask]
    andps   xmm6, xmm13
    subps   xmm6, xmm5            ; xmm6 = qx
    andps   xmm7, xmm13
    subps   xmm7, xmm5            ; xmm7 = qy
    andps   xmm8, xmm13
    subps   xmm8, xmm5            ; xmm8 = qz

    ; inside = min(max(qx, max(qy, qz)), 0)
    movaps  xmm10, xmm7
    maxps   xmm10, xmm8
    movaps  xmm11, xmm6
    maxps   xmm11, xmm10
    xorps   xmm12, xmm12          ; xmm12 = 0
    minps   xmm11, xmm12          ; xmm11 = inside

    ; outside = sqrt(max(qx,0)^2 + max(qy,0)^2 + max(qz,0)^2)
    maxps   xmm6, xmm12
    mulps   xmm6, xmm6
    maxps   xmm7, xmm12
    mulps   xmm7, xmm7
    addps   xmm6, xmm7
    maxps   xmm8, xmm12
    mulps   xmm8, xmm8
    addps   xmm6, xmm8
    sqrtps  xmm6, xmm6

    addps   xmm6, xmm11           ; outside + inside
    BROADCAST xmm5, OBJ_ROUND
    subps   xmm6, xmm5            ; xmm6 = d_box

    ; --- смесь форм: d = d_sphere + (d_box - d_sphere) * morph ---
    subps   xmm6, xmm9
    BROADCAST xmm5, OBJ_MORPH
    mulps   xmm6, xmm5
    addps   xmm6, xmm9            ; xmm6 = d

    ; --- выбрать ближайшее: где d < best, взять d и id этой фигуры ---
    movaps  xmm10, xmm6
    cmpltps xmm10, xmm3           ; маска: все биты 1 там, где d < best
    minps   xmm3, xmm6            ; best = min(best, d)

    lea     esi, [rax + 1]        ; id фигуры = номер + 1
    cvtsi2ss xmm11, esi
    shufps  xmm11, xmm11, 0       ; 4 копии id
    andps   xmm11, xmm10          ; новый id там, где маска = 1
    andnps  xmm10, xmm4           ; старый id там, где маска = 0
    orps    xmm10, xmm11
    movaps  xmm4, xmm10           ; это «выбор по маске» без ветвлений

    add     rdx, OBJ_SIZE
    inc     eax
    jmp     .next_object

.done:
    ret

; -----------------------------------------------------------------------------
;  void scene_sdf4_sse(const float *px, const float *py, const float *pz,
;                      const SdfObject *objs, int count,
;                      float *dist, float *id);
;  rdi = px, rsi = py, rdx = pz, rcx = objs, r8d = count, r9 = dist,
;  [rsp + 8] = id (седьмой аргумент лежит на стеке)
; -----------------------------------------------------------------------------
scene_sdf4_sse:
    movups  xmm0, [rdi]           ; movups — загрузка без требования выравнивания
    movups  xmm1, [rsi]
    movups  xmm2, [rdx]
    mov     r10, rcx
    mov     r11d, r8d
    call    sdf4_core
    movups  [r9], xmm3
    mov     rax, [rsp + 8]
    movups  [rax], xmm4
    ret

; -----------------------------------------------------------------------------
;  void march4_sse(const float *ray, const SdfObject *objs, int count,
;                  float *t, float *id);
;  rdi = ray (ox[4] oy[4] oz[4] dx[4] dy[4] dz[4]), rsi = objs, edx = count,
;  rcx = t, r8 = id
;
;  Состояние четырёх лучей храним в стеке (выровнено на 16 байт):
;    [rsp]      — t      (пройденный путь)
;    [rsp + 16] — active (маска: луч ещё идёт)
;    [rsp + 32] — hit_id (в кого попали, -1 = никуда)
; -----------------------------------------------------------------------------
march4_sse:
    sub     rsp, 56               ; 48 байт под данные + выравнивание стека на 16
    mov     r10, rsi
    mov     r11d, edx

    xorps   xmm0, xmm0
    movaps  [rsp], xmm0           ; t = 0
    pcmpeqd xmm0, xmm0
    movaps  [rsp + 16], xmm0      ; active = все биты 1 (все лучи идут)
    movaps  xmm0, [minus_one]
    movaps  [rsp + 32], xmm0      ; hit_id = -1

    mov     r9d, MAX_STEPS

.step:
    ; --- текущие точки лучей: p = o + d * t ---
    movups  xmm0, [rdi + 48]
    mulps   xmm0, [rsp]
    movups  xmm5, [rdi]
    addps   xmm0, xmm5            ; xmm0 = 4 x
    movups  xmm1, [rdi + 64]
    mulps   xmm1, [rsp]
    movups  xmm5, [rdi + 16]
    addps   xmm1, xmm5            ; xmm1 = 4 y
    movups  xmm2, [rdi + 80]
    mulps   xmm2, [rsp]
    movups  xmm5, [rdi + 32]
    addps   xmm2, xmm5            ; xmm2 = 4 z

    call    sdf4_core             ; xmm3 = расстояния, xmm4 = id

    ; --- попадание: d < HIT_EPS * t ---
    movaps  xmm5, [rsp]
    mulps   xmm5, [hit_eps]
    movaps  xmm6, xmm3
    cmpltps xmm6, xmm5            ; xmm6 = маска попадания

    ; запомнить id для лучей, которые попали прямо сейчас
    movaps  xmm7, [rsp + 16]
    andps   xmm7, xmm6            ; xmm7 = active И попал
    movaps  xmm8, xmm4
    andps   xmm8, xmm7
    movaps  xmm9, xmm7
    andnps  xmm9, [rsp + 32]
    orps    xmm8, xmm9
    movaps  [rsp + 32], xmm8

    ; попавшие лучи больше не активны
    movaps  xmm7, xmm6
    andnps  xmm7, [rsp + 16]      ; xmm7 = active И НЕ попал

    ; шаг вперёд только для активных: t += d
    movaps  xmm8, xmm3
    andps   xmm8, xmm7            ; у неактивных шаг = 0
    addps   xmm8, [rsp]
    movaps  [rsp], xmm8

    ; ушедшие дальше MAX_DIST тоже выключаем: active &= (t <= MAX_DIST)
    cmpleps xmm8, [max_dist]
    andps   xmm7, xmm8
    movaps  [rsp + 16], xmm7

    ; если активных лучей не осталось — выходим раньше
    movmskps eax, xmm7            ; 4 знаковых бита маски -> число 0..15
    test    eax, eax
    jz      .finish

    dec     r9d
    jnz     .step

.finish:
    movaps  xmm0, [rsp]
    movups  [rcx], xmm0
    movaps  xmm0, [rsp + 32]
    movups  [r8], xmm0
    add     rsp, 56
    ret

; стек программы не должен быть исполняемым
section .note.GNU-stack noalloc noexec nowrite progbits

// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_layer_anims.h"
#include "led_matrix_draw.h"

/* Little 3x5 maths glyphs: + - x / = pi sqrt % ? ^ ( ) < > +-. No digits. */
static const char bklm_math_art[15][5][4] = {
    {"   ", " # ", "###", " # ", "   "}, /* + */
    {"   ", "   ", "###", "   ", "   "}, /* - */
    {"   ", "# #", " # ", "# #", "   "}, /* x */
    {"  #", "  #", " # ", "#  ", "#  "}, /* / */
    {"   ", "###", "   ", "###", "   "}, /* = */
    {"   ", "###", "# #", "# #", "# #"}, /* pi */
    {"  #", "  #", "  #", "# #", " # "}, /* sqrt */
    {"# #", "  #", " # ", "#  ", "# #"}, /* % */
    {"## ", "  #", " # ", "   ", " # "}, /* ? */
    {" # ", "# #", "   ", "   ", "   "}, /* ^ */
    {" # ", "#  ", "#  ", "#  ", " # "}, /* ( */
    {" # ", "  #", "  #", "  #", " # "}, /* ) */
    {"  #", " # ", "#  ", " # ", "  #"}, /* < */
    {"#  ", " # ", "  #", " # ", "#  "}, /* > */
    {" # ", "###", " # ", "   ", "###"}, /* +- */
};

#define BKLM_MATH_N 4

typedef struct {
    int32_t  x, y;   /* Q8, top-left of the glyph, rows from the top */
    int16_t  vx, vy; /* Q8 cells per second */
    uint16_t age, life;
    uint8_t  glyph;
} bklm_math_t;

/* Glyphs drift and fade in and out, one per quarter of the panel and bouncing
 * within it, so they never overlap and stay readable. */
void bklm_layer_anim_math(RGB *pixels, RGB c, uint32_t now, uint32_t dt) {
    static bklm_math_t g[BKLM_MATH_N];
    for (uint8_t i = 0; i < BKLM_MATH_N; i++) {
        bklm_math_t  *m  = &g[i];
        const int32_t x0 = (i & 1) * 6 * 256, y0 = (i >> 1) * 8 * 256; /* this glyph's quarter */
        const int32_t x1 = x0 + 3 * 256, y1 = y0 + 3 * 256;           /* furthest top-left in it */
        if (m->age >= m->life) { /* come back elsewhere in the quarter, as something else */
            const uint8_t a = (uint8_t)bklm_rand();
            const int32_t v = 90 + (int32_t)(bklm_rand() % 150); /* 0.35-0.9 cells/s */
            *m = (bklm_math_t){
                .x = x0 + (int32_t)(bklm_rand() % (3 * 256)), .y = y0 + (int32_t)(bklm_rand() % (3 * 256)),
                .vx = (int16_t)(bklm_cos8(a) * v / 127), .vy = (int16_t)(bklm_sin8(a) * v / 127),
                .life = (uint16_t)(1600 + bklm_rand() % 1200), .age = (uint16_t)(bklm_rand() % 500), /* staggered */
                .glyph = (uint8_t)(bklm_rand() % ARRAY_SIZE(bklm_math_art)),
            };
        }
        m->age += (uint16_t)dt;
        m->x += m->vx * (int32_t)dt / 1000;
        m->y += m->vy * (int32_t)dt / 1000;
        if (m->x < x0 || m->x > x1) m->vx = (int16_t)-m->vx; /* bounce inside the quarter */
        if (m->y < y0 || m->y > y1) m->vy = (int16_t)-m->vy;
        m->x = BKLM_CONSTRAIN(m->x, x0, x1);
        m->y = BKLM_CONSTRAIN(m->y, y0, y1);

        /* Fade in over the first quarter of its life, out over the last. */
        const uint32_t q   = m->life / 4;
        const uint32_t age = MIN(m->age, m->life);
        const uint32_t lv  = age < q ? age * 255 / q : (age > m->life - q ? (m->life - age) * 255 / q : 255);
        const RGB      w  = bklm_whitish(c);
        for (int16_t r = 0; r < 5; r++)
            for (int16_t k = 0; k < 3; k++)
                if (bklm_math_art[m->glyph][r][k] == '#') {
                    RGB *p = bklm_top(pixels, (int16_t)((m->x >> 8) + k), (int16_t)((m->y >> 8) + r));
                    if (p) bklm_add(p, w, (uint8_t)lv);
                }
    }
}

// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_layer_anims.h"
#include "led_matrix_draw.h"
#include "led_matrix_layers.h"

#define BKLM_FLOAT_N 6

typedef struct {
    int32_t x, y;   /* Q8, top-left of the digit, rows from the top */
    int16_t vx, vy; /* Q8 cells per second */
    uint8_t digit;
    bool    near, entered, alive;
} bklm_float_t;

static bool bklm_float_off(const bklm_float_t *f) {
    return f->x <= -BKLM_GLYPH_W * 256 || f->x >= BKLM_COLS * 256 || f->y <= -BKLM_GLYPH_H * 256 || f->y >= BKLM_ROWS * 256;
}

/* A digit heading in a random direction through a random spot on the panel;
 * unless on_panel, moved back along its path to just outside the edge. */
static void bklm_float_spawn(bklm_float_t *f, bool on_panel) {
    const uint8_t a = (uint8_t)bklm_rand();
    f->near         = bklm_rand() & 1;
    const int32_t v = (f->near ? 4 * 256 : 2 * 256) + (int32_t)(bklm_rand() % (2 * 256)); /* near 4-6, far 2-4 cells/s */
    f->vx           = (int16_t)(bklm_cos8(a) * v / 127);
    f->vy           = (int16_t)(bklm_sin8(a) * v / 127);
    f->x            = (int32_t)(bklm_rand() % ((BKLM_COLS - BKLM_GLYPH_W) * 256));
    f->y            = (int32_t)(bklm_rand() % ((BKLM_ROWS - BKLM_GLYPH_H) * 256));
    f->digit        = (uint8_t)(bklm_rand() % 10);
    f->entered      = on_panel;
    f->alive        = true;
    while (!on_panel && !bklm_float_off(f)) {
        f->x -= f->vx / 4;
        f->y -= f->vy / 4;
    }
}

/* Digits drift across the panel in every direction at two depths, near ones
 * bright and fast over far ones dim and slow, like the "calculating" meme. */
void bklm_layer_anim_digits(RGB *pixels, RGB c, uint32_t now, uint32_t dt) {
    static bklm_float_t f[BKLM_FLOAT_N];
    static uint32_t     spawn_in, last;

    /* Shown again after a while: start with digits already on the panel. */
    if (timer_elapsed32(last) > 200) {
        for (uint8_t i = 0; i < BKLM_FLOAT_N; i++) {
            if (i < 4) {
                bklm_float_spawn(&f[i], true);
            } else {
                f[i].alive = false;
            }
        }
        spawn_in = 0;
    }
    last = timer_read32();

    for (uint8_t i = 0; i < BKLM_FLOAT_N; i++) {
        if (!f[i].alive) continue;
        f[i].x += f[i].vx * (int32_t)dt / 1000;
        f[i].y += f[i].vy * (int32_t)dt / 1000;
        const bool off = bklm_float_off(&f[i]);
        f[i].entered |= !off;
        f[i].alive = !(off && f[i].entered);
    }

    if (spawn_in > dt) {
        spawn_in -= dt;
    } else {
        spawn_in = 300 + bklm_rand() % 500;
        for (uint8_t i = 0; i < BKLM_FLOAT_N; i++) {
            if (!f[i].alive) {
                bklm_float_spawn(&f[i], false);
                break;
            }
        }
    }

    const RGB w = bklm_whitish(c);
    for (uint8_t near = 0; near < 2; near++) { /* far ones first, so near ones cover them */
        for (uint8_t i = 0; i < BKLM_FLOAT_N; i++) {
            if (!f[i].alive || f[i].near != near) continue;
            const bklm_glyph_t g = bklm_font_glyph((char)('0' + f[i].digit));
            for (int16_t r = 0; r < BKLM_GLYPH_H; r++)
                for (int16_t k = 0; k < BKLM_GLYPH_W; k++)
                    if (g[r][k] == '#') bklm_put(pixels, (int16_t)((f[i].x >> 8) + k), (int16_t)((f[i].y >> 8) + r), near ? w : bklm_scale(w, 70));
        }
    }
}

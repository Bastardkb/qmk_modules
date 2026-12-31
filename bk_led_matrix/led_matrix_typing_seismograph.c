// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"
#include "led_matrix_layers.h"

/*
 * Seismograph: a drum recorder. Each press kicks the pen sideways; it rings on
 * a spring and settles back to the middle, and its trace scrolls down from the
 * pen near the top, so the last ~2.7 s of rhythm stay readable.
 */

#define BKLM_SEISMO_SAMPLES 56 /* 2.7 s of trace at the 50 ms frame pacing, plus slack */
#define BKLM_SEISMO_SCROLL 6   /* rows per second */
#define BKLM_SEISMO_MID (BKLM_COLS * 128)
#define BKLM_SEISMO_PEN (BKLM_ROWS * 256 - 384) /* y 14.5, Q8 */
#define BKLM_SEISMO_SWING (11 * 32768)          /* 5.5 cells, Q16: the pen stays on the panel */

typedef struct {
    int16_t  x;   /* Q8 cells from the middle */
    uint16_t age; /* ms */
} bklm_seismo_sample_t;

void bklm_typing_seismograph(RGB *pixels, const bklm_typing_t *t) {
    static bklm_seismo_sample_t trace[BKLM_SEISMO_SAMPLES]; /* oldest first */
    static uint8_t              count;
    static int32_t              x, v; /* Q16 cells and cells per second: the spring rings down to tiny values */
    static uint32_t             step_acc;

    if (t->fresh) {
        count    = 0;
        x        = 0;
        v        = 0;
        step_acc = 0;
    }

    /* Kick: 90 to 150 cells per second either way, 1.6 times harder for Enter. */
    for (uint8_t i = 0; i < t->keys; i++) {
        int32_t kick = 90 * 65536 + (int32_t)(bklm_rand() % (60 * 65536));
        if (t->presses[i].kind == BKLM_KEY_ENTER) kick = kick * 8 / 5;
        v += (bklm_rand() & 1) ? kick : -kick;
    }

    /* Spring k = 1000/s², damping 10/s, in 5 ms steps: about 5 Hz needs small steps. */
    for (uint8_t n = bklm_steps(&step_acc, t->dt, 5); n; n--) {
        v += -5 * x - v / 20;
        x = MAX(MIN(x + v / 200, BKLM_SEISMO_SWING), -BKLM_SEISMO_SWING);
    }

    /* Age the trace, drop what scrolled off the bottom (and the oldest if full),
     * then record the pen. */
    uint8_t drop = 0;
    for (uint8_t i = 0; i < count; i++) {
        trace[i].age += (uint16_t)t->dt;
        if ((uint32_t)trace[i].age * BKLM_SEISMO_SCROLL > BKLM_ROWS * 1000) drop = i + 1;
    }
    if (count - drop == BKLM_SEISMO_SAMPLES) drop++;
    count -= drop;
    memmove(trace, trace + drop, count * sizeof(trace[0]));
    trace[count++] = (bklm_seismo_sample_t){.x = (int16_t)(x / 256), .age = 0};

    const RGB c = bklm_get_active_layer_color();
    bklm_line(pixels, BKLM_SEISMO_MID, 0, BKLM_SEISMO_MID, BKLM_ROWS * 256, c, 31); /* centre line at 0.12 */
    for (uint8_t i = 1; i < count; i++) {
        const bklm_seismo_sample_t *a = &trace[i - 1], *b = &trace[i];
        const int32_t               ya = BKLM_SEISMO_PEN - (int32_t)a->age * BKLM_SEISMO_SCROLL * 256 / 1000;
        const int32_t               yb = BKLM_SEISMO_PEN - (int32_t)b->age * BKLM_SEISMO_SCROLL * 256 / 1000;
        bklm_line(pixels, BKLM_SEISMO_MID + a->x, ya, BKLM_SEISMO_MID + b->x, yb, c, 255);
    }
    bklm_splat(pixels, BKLM_SEISMO_MID + x / 256, BKLM_SEISMO_PEN, bklm_whitish(c), 255, false);
}

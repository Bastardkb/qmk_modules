// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"

/*
 * Cell colony: each key makes a living cell divide into an empty neighbour.
 * Every cell dies of old age 3 to 6 s after it's born, so typing speed sets the
 * colony's size; when the last one dies, the next key seeds a new one.
 */

#define BKLM_COLONY_DIE_MS 600  /* fade-out once old */
#define BKLM_COLONY_BORN_MS 150 /* newborn flash */

/* Per cell, indexed y * BKLM_COLS + x like bklm_px. Two arrays rather than a
 * struct: a {uint16_t, uint8_t} struct pads to 4 B a cell. */
static uint16_t age[BKLM_COLS * BKLM_ROWS];  /* ms, grown by dt so a timer wrap can't touch it */
static uint8_t  life[BKLM_COLS * BKLM_ROWS]; /* 1/32 s, 0 = empty */

static uint16_t life_ms(uint8_t i) {
    return life[i] * 125 / 4;
}

/* Alive and not yet dying. */
static bool living(uint8_t i) {
    return life[i] && age[i] <= life_ms(i);
}

static void born(uint8_t i) {
    age[i]  = 0;
    life[i] = 96 + bklm_rand() % 97; /* 3..6 s: ~80 WPM keeps about 30 alive */
}

/* Up to 10 tries: a random living cell divides into a random empty 4-neighbour. */
static void divide(uint8_t alive) {
    for (uint8_t tries = 0; tries < 10; tries++) {
        uint8_t i = 0;
        for (uint8_t k = bklm_rand() % alive;; i++) {
            if (living(i) && k-- == 0) break;
        }
        const uint8_t x = i % BKLM_COLS, y = i / BKLM_COLS;
        uint8_t       room[4], n = 0;
        if (x > 0 && !life[i - 1]) room[n++] = i - 1;
        if (x < BKLM_COLS - 1 && !life[i + 1]) room[n++] = i + 1;
        if (y > 0 && !life[i - BKLM_COLS]) room[n++] = i - BKLM_COLS;
        if (y < BKLM_ROWS - 1 && !life[i + BKLM_COLS]) room[n++] = i + BKLM_COLS;
        if (n) {
            born(room[bklm_rand() % n]);
            return;
        }
    }
}

void bklm_typing_colony(RGB *pixels, const bklm_typing_t *t) {
    if (t->fresh) memset(life, 0, sizeof(life));

    for (uint8_t p = 0; p < t->keys; p++) {
        uint8_t alive = 0;
        for (uint8_t i = 0; i < BKLM_COLS * BKLM_ROWS; i++) alive += living(i);
        if (alive) {
            divide(alive);
        } else {
            born(BKLM_ROWS / 2 * BKLM_COLS + BKLM_COLS / 2);
        }
    }

    /* Breathing at sin(2t + index), t in s: 2 rad/s is a turn every 3142 ms. */
    const uint8_t breath = (uint8_t)(t->now % 3142 * 256 / 3142);
    for (uint8_t i = 0; i < BKLM_COLS * BKLM_ROWS; i++) {
        if (!life[i]) continue;
        age[i] += (uint16_t)t->dt;
        const uint16_t end = life_ms(i) + BKLM_COLONY_DIE_MS;
        if (age[i] > end) {
            life[i] = 0;
            continue;
        }
        const RGB hue = hsv_to_rgb((HSV){.h = bklm_centre_hue(i % BKLM_COLS, i / BKLM_COLS), .s = 255, .v = 255});
        if (age[i] > life_ms(i)) {
            pixels[i] = bklm_scale(hue, 153 * (uint32_t)(end - age[i]) / BKLM_COLONY_DIE_MS); /* 0.6, fading out */
        } else if (age[i] < BKLM_COLONY_BORN_MS) {
            pixels[i] = bklm_whitish(hue);
        } else {
            /* 0.75 +- 0.25; the index counts as radians, 40.7/256 of a turn each. */
            pixels[i] = bklm_scale(hue, (uint32_t)(191 + bklm_sin8((uint8_t)(breath + i * 2607 / 64)) * 64 / 127));
        }
    }
}

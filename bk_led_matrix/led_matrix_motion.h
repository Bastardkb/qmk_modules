// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"
#include "led_matrix_draw.h"

/* Trackball animations. The core (led_matrix_motion.c) turns pointer
 * reports into one bklm_motion_t per frame for the selected style, each in its
 * own led_matrix_motion_*.c.
 *
 * Panel coordinates throughout: x right, y UP (y = 0 is the bottom row).
 * Pointer reports are x right, y DOWN; the core flips y once, here. */

typedef enum {
    BKLM_MOTION_SPARKS,    /* particles sprayed from the centre in the direction of motion */
    BKLM_MOTION_FIREWORKS, /* rockets fly the way you roll and burst into falling sparks */
    BKLM_MOTION_OCEAN,     /* the sea from above: blue swells rolling the way you move */
    BKLM_MOTION_ASTEROIDS, /* the arcade game: a fixed ship you rotate */
    BKLM_MOTION_MATRIX,    /* Matrix rain (not reactive) */
    BKLM_MOTION_BLOCKBOARD, /* a falling-block game playing itself (not reactive) */
    BKLM_MOTION_MARBLES,   /* marbles rolling round a tray the ball tilts */
    BKLM_MOTION_WATER,     /* a water level that sloshes as the ball tilts it */
    BKLM_MOTION_LAVA,      /* lava lamp blobs drifting the way the ball tilts */
    BKLM_MOTION_COMET,     /* a comet steered by the ball, with a tail */
    BKLM_MOTION_PAINT,     /* a brush the ball moves, leaving a fading trail */
    BKLM_MOTION_OFF,       /* no trackball animation: the panel ignores the ball */
    /* New styles go at the end: the saved choice is this enum's value. */
    BKLM_MOTION_STYLE_COUNT,
    /* The keymap's own styles, LED_MATRIX_MODULE_MOTION_USER_COUNT of them,
     * drawn by bklm_motion_user(). */
    BKLM_MOTION_USER = 128
} bklm_motion_style_t;

/* Selected style; starts at LED_MATRIX_MODULE_MOTION_STYLE, or the saved one. */
extern uint8_t bklm_motion_style;
const char    *bklm_motion_style_name(uint8_t style);

/* The styles LED_MATRIX_ANIMATION_NEXT steps through, in order
 * (LED_MATRIX_MODULE_MOTION_CYCLE; by default the built-in styles, then the
 * keymap's). Styles left out still work if selected. */
uint8_t bklm_motion_cycle_next(uint8_t style, bool backwards);

/* Called by a style that still has something to show after the ball stops
 * (bursts, drifting, settling): keeps it drawn for at least ms more, fading out
 * over the last LED_MATRIX_MODULE_MOTION_FADE_MS. */
void bklm_motion_linger(uint32_t ms);

/* Loads the saved style from Argos storage (stored +1 so a cleared EEPROM
 * reads as "not set"). */
void bklm_motion_style_load(void);

/* Switches style, saves it to EEPROM if it changed, and with preview plays it
 * for LED_MATRIX_MODULE_MOTION_PREVIEW_MS so it shows without touching the ball. */
void bklm_motion_style_set(uint8_t style, bool preview);

typedef struct {
    int32_t  vx, vy;       /* smoothed velocity, counts per second, panel coords (y up) */
    int16_t  mx, my;       /* raw counts since the previous frame, REPORT coords (y down) */
    int16_t  dir_x, dir_y; /* last good direction, unit vector * 127, panel coords */
    uint32_t speed;        /* |velocity|, counts per second */
    uint8_t  norm;         /* speed as 0..255 of LED_MATRIX_MODULE_MOTION_FULL_SPEED */
    uint8_t  fade;         /* 255 while moving (or lingering), down to 0 as it fades out */
    uint32_t still_ms;     /* time since the last motion report */
    uint32_t dt;           /* ms since the previous frame, 1..200 */
    uint32_t now;          /* timer_read32() for this frame */
    bool     fresh;        /* first frame after the animation was idle: reset state */
    bool     idle;         /* ball still, animation kept running (LED_MATRIX_MODULE_MOTION_IDLE):
                            * vx, vy are a slow drift; styles should be calm */
} bklm_motion_t;

/* Adds pointer motion (report units: x right, y down) on the panel half. */
void bklm_motion_feed(int16_t dx, int16_t dy);

/* True while an animation is showing or fading, so frames can be paced faster.
 * Always true with LED_MATRIX_MODULE_MOTION_IDLE. */
bool bklm_motion_active(void);

/* True while the ball moves, or a style is still playing out its motion
 * (lingering, previewing): the animation then takes the panel over the layer
 * stack. When false, an idle animation only fills in behind it. */
bool bklm_motion_moving(void);

/* True for LED_MATRIX_MODULE_MOTION_PREVIEW_MS after a style is picked: the
 * preview then takes the panel over everything else, even held modifiers. */
bool bklm_motion_previewing(void);

/* Time since the ball last moved (a style preview counts); UINT32_MAX before
 * it ever has. */
uint32_t bklm_motion_still_ms(void);

/* Paints one frame of the selected style. False once the motion has faded out. */
bool bklm_draw_motion(RGB *pixels);

/* Motion over dt in Q8 cells (256 = one cell), at counts_per_cell. */
int32_t bklm_motion_step(int32_t velocity, uint32_t dt, uint32_t counts_per_cell);

/* Style painters, one per led_matrix_motion_*.c. Each paints one frame onto
 * a cleared panel and returns false once it has nothing left to show. */
bool bklm_motion_sparks(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_fireworks(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_ocean(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_asteroids(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_matrix(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_blockboard(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_marbles(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_water(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_lava(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_comet(RGB *pixels, const bklm_motion_t *m);
bool bklm_motion_paint(RGB *pixels, const bklm_motion_t *m);

/* The keymap's styles: paints user style index (0..USER_COUNT-1), like the
 * painters above. */
bool bklm_motion_user(uint8_t index, RGB *pixels, const bklm_motion_t *m);

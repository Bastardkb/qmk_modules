// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"
#include "led_matrix_draw.h"

/* Typing animations: the resting slot of the panel, drawn when no indicator
 * and no trackball animation wants it. The core (led_matrix_typing.c) turns
 * key presses into one bklm_typing_t per frame for the selected style, each in
 * its own led_matrix_typing_*.c. The duck is style 0. */

typedef enum { BKLM_KEY_ALPHA, BKLM_KEY_NUM, BKLM_KEY_SYM, BKLM_KEY_SPACE, BKLM_KEY_ENTER, BKLM_KEY_BS, BKLM_KEY_MOD } bklm_key_kind_t;

/* One key press. Also sent to the panel half in bklm_sync_t. */
typedef struct {
    uint8_t kind; /* bklm_key_kind_t */
    uint8_t col;  /* physical column across both halves, 0..BKLM_COLS-1 */
} bklm_press_t;

typedef struct {
    const bklm_press_t *presses;  /* key presses since the last frame */
    uint8_t             keys;     /* how many */
    uint16_t            wpm;      /* smoothed over ~1.5 s */
    uint8_t             heat;     /* 0..255, 255 at 120 WPM */
    uint32_t            since_ms; /* since the last press */
    uint32_t            dt;       /* ms since the previous frame, 1..200 */
    uint32_t            now;      /* timer_read32() for this frame */
    bool                fresh;    /* first frame of this style: reset state */
} bklm_typing_t;

typedef enum {
    BKLM_TYPING_DUCK,
    BKLM_TYPING_BLOCKS,
    BKLM_TYPING_CAMPFIRE,
    BKLM_TYPING_SEISMOGRAPH,
    BKLM_TYPING_RAINDROPS,
    BKLM_TYPING_PIANOROLL,
    BKLM_TYPING_PULSE,
    BKLM_TYPING_SCATTER,
    BKLM_TYPING_WAVE,
    BKLM_TYPING_COLONY,
    BKLM_TYPING_SANDPILE,
    /* New styles go at the end: the saved choice is this enum's value. */
    BKLM_TYPING_STYLE_COUNT
} bklm_typing_style_t;

/* Selected style; the cell colony until one is picked and saved. */
extern uint8_t bklm_typing_style;

/* Loads the saved style (datablock byte 6, stored +1 so a cleared EEPROM reads
 * as "not set"). */
void bklm_typing_style_load(void);

/* Switches style, saves it if it changed, and with preview shows it over
 * everything for LED_MATRIX_MODULE_MOTION_PREVIEW_MS. Invalid: ignored. */
void bklm_typing_style_set(uint8_t style, bool preview);
bool bklm_typing_previewing(void);

/* True when a key was pressed (or a style picked) after the ball last moved,
 * so the typing style goes in front of an idle trackball animation. */
bool bklm_typing_after_motion(void);

/* Queues a key press on the USB half (process_record). */
void bklm_typing_capture(uint16_t keycode, keyrecord_t *record);

/* Queues a press, from capture or from the sync; dropped when the queue is full. */
void bklm_typing_press(bklm_press_t press);

/* Moves up to max queued presses to out, oldest first; returns how many. */
uint8_t bklm_typing_take(bklm_press_t *out, uint8_t max);

/* Paints one frame of the selected style. */
void bklm_draw_typing(RGB *pixels);

/* Style painters, one per file. Each paints one frame onto a cleared panel. */
void bklm_typing_duck(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_blocks(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_campfire(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_seismograph(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_raindrops(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_pianoroll(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_pulse(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_scatter(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_wave(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_colony(RGB *pixels, const bklm_typing_t *t);
void bklm_typing_sandpile(RGB *pixels, const bklm_typing_t *t);

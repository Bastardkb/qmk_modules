// Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

#include "led_matrix_typing.h"
#include "led_matrix_motion.h"

uint8_t bklm_typing_style = BKLM_TYPING_COLONY;

static uint32_t bklm_last_press_ms; /* last press, or last style pick */

/* Every style: a new one is one line here, its enum value, its painter's
 * prototype and its SRC line. */
static void (*const bklm_typing_styles[BKLM_TYPING_STYLE_COUNT])(RGB *pixels, const bklm_typing_t *t) = {
    [BKLM_TYPING_DUCK]        = bklm_typing_duck,
    [BKLM_TYPING_BLOCKS]      = bklm_typing_blocks,
    [BKLM_TYPING_CAMPFIRE]    = bklm_typing_campfire,
    [BKLM_TYPING_SEISMOGRAPH] = bklm_typing_seismograph,
    [BKLM_TYPING_RAINDROPS]   = bklm_typing_raindrops,
    [BKLM_TYPING_PIANOROLL]   = bklm_typing_pianoroll,
    [BKLM_TYPING_PULSE]       = bklm_typing_pulse,
    [BKLM_TYPING_SCATTER]     = bklm_typing_scatter,
    [BKLM_TYPING_WAVE]        = bklm_typing_wave,
    [BKLM_TYPING_COLONY]      = bklm_typing_colony,
    [BKLM_TYPING_SANDPILE]    = bklm_typing_sandpile,
};

/* Presses waiting for the next frame, or, on a USB half without the panel,
 * for the next sync message. ~2 s of typing at 200 WPM. */
#define BKLM_PRESS_QUEUE 32
static bklm_press_t bklm_queue[BKLM_PRESS_QUEUE];
static uint8_t      bklm_queue_head, bklm_queue_len;

void bklm_typing_press(bklm_press_t press) {
    bklm_last_press_ms = timer_read32();
    if (bklm_queue_len < BKLM_PRESS_QUEUE) {
        bklm_queue[(bklm_queue_head + bklm_queue_len++) % BKLM_PRESS_QUEUE] = press;
    }
}

uint8_t bklm_typing_take(bklm_press_t *out, uint8_t max) {
    const uint8_t n = MIN(max, bklm_queue_len);
    for (uint8_t i = 0; i < n; i++) {
        out[i]          = bklm_queue[bklm_queue_head];
        bklm_queue_head = (bklm_queue_head + 1) % BKLM_PRESS_QUEUE;
    }
    bklm_queue_len -= n;
    return n;
}

/* The kind of the key sent: a tap-hold key by its tap keycode when tapped, a
 * modifier or layer when held. */
static uint8_t bklm_key_kind(uint16_t keycode, keyrecord_t *record) {
    if (IS_QK_MOD_TAP(keycode) || IS_QK_LAYER_TAP(keycode)) {
        if (!record->tap.count) return BKLM_KEY_MOD;
        keycode = IS_QK_MOD_TAP(keycode) ? QK_MOD_TAP_GET_TAP_KEYCODE(keycode) : QK_LAYER_TAP_GET_TAP_KEYCODE(keycode);
    } else if (IS_QK_MODS(keycode)) {
        keycode = QK_MODS_GET_BASIC_KEYCODE(keycode);
    }
    switch (keycode) {
        case KC_A ... KC_Z:
            return BKLM_KEY_ALPHA;
        case KC_1 ... KC_0:
            return BKLM_KEY_NUM;
        case KC_SPACE:
            return BKLM_KEY_SPACE;
        case KC_ENTER:
        case KC_KP_ENTER:
            return BKLM_KEY_ENTER;
        case KC_BACKSPACE:
        case KC_DELETE:
            return BKLM_KEY_BS;
        case KC_MINUS ... KC_SLASH:
        case KC_NONUS_BACKSLASH:
            return BKLM_KEY_SYM;
        default:
            return BKLM_KEY_MOD;
    }
}

void bklm_typing_capture(uint16_t keycode, keyrecord_t *record) {
    /* The key's column across both halves, spread over the panel's width. The
     * right half's matrix columns count from its outer edge, so they are
     * mirrored. Clamped: combos and encoders carry made-up positions. */
    const keypos_t key = record->event.key;
    const uint8_t  p   = key.row < MATRIX_ROWS / 2 ? key.col : 2 * MATRIX_COLS - 1 - key.col;
    const uint8_t  col = MIN(p * (BKLM_COLS - 1) / (2 * MATRIX_COLS - 1), BKLM_COLS - 1);
    bklm_typing_press((bklm_press_t){.kind = bklm_key_kind(keycode, record), .col = col});
}

static bool     bklm_fresh = true;
static uint32_t bklm_preview_start, bklm_preview_ms;

void bklm_typing_style_load(void) {
    uint8_t saved = 0;
    eeconfig_read_bk_led_matrix_datablock(&saved, 6, sizeof(saved));
    if (saved >= 1 && saved - 1 < BKLM_TYPING_STYLE_COUNT) {
        bklm_typing_style = saved - 1;
    }
}

void bklm_typing_style_set(uint8_t style, bool preview) {
    if (style >= BKLM_TYPING_STYLE_COUNT) {
        return;
    }
    if (style != bklm_typing_style) {
        const uint8_t saved = style + 1;
        eeconfig_update_bk_led_matrix_datablock(&saved, 6, sizeof(saved));
    }
    bklm_typing_style = style;
    bklm_fresh        = true;
    if (preview) {
        bklm_preview_start = timer_read32();
        bklm_preview_ms    = LED_MATRIX_MODULE_MOTION_PREVIEW_MS;
        bklm_last_press_ms = bklm_preview_start;
    }
}

bool bklm_typing_previewing(void) {
    return bklm_time_left(bklm_preview_start, &bklm_preview_ms) > 0;
}

bool bklm_typing_after_motion(void) {
    return timer_elapsed32(bklm_last_press_ms) < bklm_motion_still_ms();
}

void bklm_draw_typing(RGB *pixels) {
    static uint32_t last_frame, last_press;
    static int32_t  kps; /* keys per second, Q8 */
    bklm_press_t    presses[BKLM_PRESS_QUEUE];

    const uint32_t now = timer_read32();
    uint32_t       dt  = MAX(now - last_frame, 1);
    last_frame         = now;
    if (dt > 200) {
        /* The panel showed something else: the presses queued meanwhile are
         * stale, and drawn at once they would only spike the rate. */
        dt             = 200;
        bklm_queue_len = 0;
    }
    const uint8_t keys = bklm_typing_take(presses, BKLM_PRESS_QUEUE);
    if (keys) {
        last_press = now;
    }
    /* Eases towards this frame's rate; dt / (1500 + dt) stands in for
     * 1 - exp(-dt / 1500 ms). */
    const int32_t rate = keys * 256000 / (int32_t)dt;
    kps += (rate - kps) * (int32_t)dt / (1500 + (int32_t)dt);

    const bklm_typing_t t = {
        .presses  = presses,
        .keys     = keys,
        .wpm      = (uint16_t)(kps * 12 / 256),
        .heat     = (uint8_t)MIN(kps * 255 / (10 * 256), 255),
        .since_ms = now - last_press,
        .dt       = dt,
        .now      = now,
        .fresh    = bklm_fresh,
    };
    bklm_fresh = false;
    bklm_typing_styles[bklm_typing_style](pixels, &t);
}

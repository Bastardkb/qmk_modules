/*
 * Copyright 2026 Quentin LEBASTARD <bstkbd@gmail.com>
*  Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
*  Copyright 2026 Henrik Pejer <mrpejer@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Publicw License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include QMK_KEYBOARD_H

#include "led_matrix.h"
#include "led_matrix_motion.h"
#include "led_matrix_config.h"

/*
 * Motion core. Velocity is measured per frame from the motion fed in since the
 * previous frame and smoothed, so the direction does not jitter between frames.
 * The last good direction is kept while the animation fades, so it does not
 * swing around as the velocity decays to zero.
 */

uint8_t bklm_motion_style = LED_MATRIX_MODULE_MOTION_STYLE;

/* Every built-in style: a new one is one line here, its enum value, its
 * painter's prototype and its SRC line. */
static const struct {
    const char *name;
    bool (*paint)(RGB *pixels, const bklm_motion_t *m);
} bklm_motion_styles[BKLM_MOTION_STYLE_COUNT] = {
    [BKLM_MOTION_SPARKS]    = {"sparks", bklm_motion_sparks},
    [BKLM_MOTION_FIREWORKS] = {"fireworks", bklm_motion_fireworks},
    [BKLM_MOTION_OCEAN]     = {"ocean", bklm_motion_ocean},
    [BKLM_MOTION_ASTEROIDS] = {"asteroids", bklm_motion_asteroids},
    [BKLM_MOTION_MATRIX]    = {"matrix", bklm_motion_matrix},
    [BKLM_MOTION_BLOCKBOARD] = {"block board", bklm_motion_blockboard},
    [BKLM_MOTION_MARBLES]   = {"marbles", bklm_motion_marbles},
    [BKLM_MOTION_WATER]     = {"water", bklm_motion_water},
    [BKLM_MOTION_LAVA]      = {"lava", bklm_motion_lava},
    [BKLM_MOTION_COMET]     = {"comet", bklm_motion_comet},
    [BKLM_MOTION_PAINT]     = {"paint", bklm_motion_paint},
    [BKLM_MOTION_OFF]       = {"off", NULL}, /* never active, so never painted */
};

__attribute__((weak)) bool bklm_motion_user(uint8_t index, RGB *pixels, const bklm_motion_t *m) {
    return false;
}

static bool bklm_motion_style_valid(uint8_t style) {
    return style < BKLM_MOTION_STYLE_COUNT || (style >= BKLM_MOTION_USER && style - BKLM_MOTION_USER < LED_MATRIX_MODULE_MOTION_USER_COUNT);
}

#ifdef LED_MATRIX_MODULE_MOTION_CYCLE
static const uint8_t bklm_motion_cycle[] = {LED_MATRIX_MODULE_MOTION_CYCLE};
#    define BKLM_MOTION_CYCLE_LEN sizeof(bklm_motion_cycle)
#    define BKLM_MOTION_CYCLE_AT(i) bklm_motion_cycle[i]
#else
#    define BKLM_MOTION_CYCLE_LEN (BKLM_MOTION_STYLE_COUNT + LED_MATRIX_MODULE_MOTION_USER_COUNT)
#    define BKLM_MOTION_CYCLE_AT(i) ((i) < BKLM_MOTION_STYLE_COUNT ? (i) : BKLM_MOTION_USER + (i) - BKLM_MOTION_STYLE_COUNT)
#endif

uint8_t bklm_motion_cycle_next(uint8_t style, bool backwards) {
    const uint8_t n = BKLM_MOTION_CYCLE_LEN;
    uint8_t       i = 0;
    while (i < n && BKLM_MOTION_CYCLE_AT(i) != style) i++;
    if (i == n) {
        return BKLM_MOTION_CYCLE_AT(0); /* not in the cycle: start it */
    }
    return BKLM_MOTION_CYCLE_AT((i + (backwards ? n - 1 : 1)) % n);
}

const char *bklm_motion_style_name(uint8_t style) {
    return style < BKLM_MOTION_STYLE_COUNT ? bklm_motion_styles[style].name : "?";
}

void bklm_motion_style_load(void) {
    uint8_t saved = 0;
    eeconfig_read_bk_led_matrix_datablock(&saved, 0, sizeof(saved));
    if (saved >= 1 && bklm_motion_style_valid(saved - 1)) {
        bklm_motion_style = saved - 1;
    }
}

static uint32_t bklm_preview_start, bklm_preview_ms;
static uint32_t bklm_linger_start, bklm_linger_ms;

void bklm_motion_linger(uint32_t ms) {
    if (ms > bklm_time_left(bklm_linger_start, &bklm_linger_ms)) {
        bklm_linger_start = timer_read32();
        bklm_linger_ms    = ms;
    }
}

static int32_t  bklm_pending_x, bklm_pending_y; /* report coords, since the last frame */
static int32_t  bklm_vel_x, bklm_vel_y;         /* report coords, counts per second */
static int16_t  bklm_dir_x = 127, bklm_dir_y;   /* panel coords */
static uint32_t bklm_last_motion_ms, bklm_last_frame_ms;
static bool     bklm_seen, bklm_was_active;

static bool bklm_moving_window(void) {
    return bklm_seen && timer_elapsed32(bklm_last_motion_ms) < LED_MATRIX_MODULE_MOTION_HOLD_MS + LED_MATRIX_MODULE_MOTION_FADE_MS;
}

void bklm_motion_feed(int16_t dx, int16_t dy) {
    static uint32_t wake_counts, wake_last_ms;
    if (bklm_motion_style == BKLM_MOTION_OFF || (dx == 0 && dy == 0)) {
        return;
    }
    /* A still ball only wakes the animation once it really rolls; smaller
     * jostles are dropped. */
    if (!bklm_moving_window()) {
        if (timer_elapsed32(wake_last_ms) > LED_MATRIX_MODULE_MOTION_WAKE_MS) {
            wake_counts = 0;
        }
        wake_last_ms = timer_read32();
        wake_counts += (uint32_t)(abs(dx) + abs(dy));
        if (wake_counts < LED_MATRIX_MODULE_MOTION_WAKE_COUNTS) {
            return;
        }
        wake_counts = 0;
    }
    bklm_pending_x += dx;
    bklm_pending_y += dy;
    bklm_last_motion_ms = timer_read32();
    bklm_seen           = true;
}

void bklm_motion_style_set(uint8_t style, bool preview) {
    if (!bklm_motion_style_valid(style)) {
        return;
    }
    if (style != bklm_motion_style) {
        const uint8_t saved = style + 1;
        eeconfig_update_bk_led_matrix_datablock(&saved, 0, sizeof(saved));
    }
    bklm_motion_style = style;
    if (style == BKLM_MOTION_OFF) {
        /* Drop what the previous style was still playing. */
        bklm_seen       = false;
        bklm_preview_ms = 0;
        return;
    }
    if (!preview) {
        return;
    }
    /* The style restarts from scratch, as it would after a pause, and is
     * drawn as if the ball were held still. */
    bklm_preview_start  = timer_read32();
    bklm_preview_ms     = LED_MATRIX_MODULE_MOTION_PREVIEW_MS;
    bklm_last_motion_ms = timer_read32();
    bklm_seen           = true;
    bklm_was_active     = false;
}

static bool bklm_lingering(void) {
    return bklm_seen && bklm_time_left(bklm_linger_start, &bklm_linger_ms) > 0;
}

bool bklm_motion_previewing(void) {
    return bklm_time_left(bklm_preview_start, &bklm_preview_ms) > 0;
}

bool bklm_motion_moving(void) {
    return bklm_moving_window() || bklm_lingering();
}

uint32_t bklm_motion_still_ms(void) {
    return bklm_seen ? timer_elapsed32(bklm_last_motion_ms) : UINT32_MAX;
}

/* When the idle animation stops, counted from the last motion. */
static uint32_t bklm_idle_end_ms(void) {
    return LED_MATRIX_MODULE_MOTION_HOLD_MS + LED_MATRIX_MODULE_MOTION_FADE_MS + bklm_idle_ms();
}

static bool bklm_idling(void) {
    return bklm_motion_style != BKLM_MOTION_OFF && bklm_idle_enabled() && (bklm_idle_ms() == 0 || bklm_motion_still_ms() < bklm_idle_end_ms());
}

bool bklm_motion_active(void) {
    return bklm_idling() || bklm_motion_moving();
}

int32_t bklm_motion_step(int32_t velocity, uint32_t dt, uint32_t counts_per_cell) {
    return (int32_t)((int64_t)velocity * dt * 256 / (1000 * (int64_t)counts_per_cell));
}

bool bklm_draw_motion(RGB *pixels) {
    const uint32_t now = timer_read32();
    const uint32_t gap = MAX(now - bklm_last_frame_ms, 1); /* motion was gathered over this */
    uint32_t       dt  = now - bklm_last_frame_ms;
    bklm_last_frame_ms = now;
    if (dt == 0) {
        dt = 1;
    } else if (dt > 200) {
        dt = 200; /* first frame after a pause: don't let anything jump */
    }

    /* While previewing a newly picked style, count as moving so it is drawn,
     * but feed no motion: a virtual roll would tilt everything one way. */
    if (bklm_motion_previewing()) {
        bklm_last_motion_ms = now;
    }

    /* Idle: the ball has been still past the fade and nothing lingers. Instead
     * of stopping, ease towards a slow drift along the last direction. */
    const bool idle = bklm_idling() && !bklm_motion_moving();
    if (idle) {
        const int32_t drift_x = bklm_dir_x * LED_MATRIX_MODULE_MOTION_IDLE_SPEED / 127;
        const int32_t drift_y = -bklm_dir_y * LED_MATRIX_MODULE_MOTION_IDLE_SPEED / 127; /* report coords: y down */
        bklm_vel_x += (drift_x - bklm_vel_x) / 8;
        bklm_vel_y += (drift_y - bklm_vel_y) / 8;
    } else {
        /* Motion since the last frame as a rate, then halfway towards it. */
        bklm_vel_x += (int32_t)((int64_t)bklm_pending_x * 1000 / gap - bklm_vel_x) / 2;
        bklm_vel_y += (int32_t)((int64_t)bklm_pending_y * 1000 / gap - bklm_vel_y) / 2;
    }
    const int16_t mx = (int16_t)BKLM_CONSTRAIN(bklm_pending_x, INT16_MIN, INT16_MAX);
    const int16_t my = (int16_t)BKLM_CONSTRAIN(bklm_pending_y, INT16_MIN, INT16_MAX);
    bklm_pending_x   = 0;
    bklm_pending_y = 0;

    if (!bklm_motion_active()) {
        bklm_vel_x      = 0;
        bklm_vel_y      = 0;
        bklm_was_active = false;
        return false;
    }

    /* Clamp before squaring so the sum fits in 32 bits. */
    const int32_t  vx    = BKLM_CONSTRAIN(bklm_vel_x, -30000, 30000);
    const int32_t  vy    = BKLM_CONSTRAIN(-bklm_vel_y, -30000, 30000); /* panel y is up */
    const uint32_t speed = bklm_isqrt((uint32_t)(vx * vx) + (uint32_t)(vy * vy));
    if (speed >= LED_MATRIX_MODULE_MOTION_MIN_SPEED) {
        bklm_dir_x = (int16_t)(vx * 127 / (int32_t)speed);
        bklm_dir_y = (int16_t)(vy * 127 / (int32_t)speed);
    }

    const uint32_t still = bklm_motion_still_ms();
    uint32_t       fade  = 255;
    if (!bklm_idle_enabled() && still > LED_MATRIX_MODULE_MOTION_HOLD_MS && bklm_moving_window()) {
        fade = 255 * (LED_MATRIX_MODULE_MOTION_HOLD_MS + LED_MATRIX_MODULE_MOTION_FADE_MS - still) / LED_MATRIX_MODULE_MOTION_FADE_MS;
    }
    /* An idle animation with an end fades out over its last FADE_MS. */
    if (idle && bklm_idle_ms() && still > bklm_idle_end_ms() - LED_MATRIX_MODULE_MOTION_FADE_MS) {
        fade = 255 * (bklm_idle_end_ms() - still) / LED_MATRIX_MODULE_MOTION_FADE_MS;
    }
    /* A lingering style fades over the end of its linger instead. */
    if (!bklm_idle_enabled() && bklm_lingering()) {
        const uint32_t left       = bklm_time_left(bklm_linger_start, &bklm_linger_ms);
        const uint32_t fade_after = left >= LED_MATRIX_MODULE_MOTION_FADE_MS ? 255 : 255 * left / LED_MATRIX_MODULE_MOTION_FADE_MS;
        fade                      = MAX(bklm_moving_window() ? fade : 0, fade_after);
    }

    const bklm_motion_t m = {
        .vx       = vx,
        .vy       = vy,
        .mx       = mx,
        .my       = my,
        .dir_x    = bklm_dir_x,
        .dir_y    = bklm_dir_y,
        .speed    = speed,
        .norm     = (uint8_t)(255 * MIN(speed, LED_MATRIX_MODULE_MOTION_FULL_SPEED) / LED_MATRIX_MODULE_MOTION_FULL_SPEED),
        .fade     = (uint8_t)fade,
        .still_ms = still,
        .dt       = dt,
        .now      = now,
        .fresh    = !bklm_was_active,
        .idle     = idle,
    };
    bklm_was_active = true;

    if (bklm_motion_style < BKLM_MOTION_STYLE_COUNT) {
        return bklm_motion_styles[bklm_motion_style].paint(pixels, &m);
    }
    return bklm_motion_user(bklm_motion_style - BKLM_MOTION_USER, pixels, &m);
}

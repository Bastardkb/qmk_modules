// Copyright 2026 Ying Kun Zhan <ying@zhan.co.nl>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Held-modifier names are drawn on the panel half, which needn't be the USB half.
#ifndef SPLIT_MODS_ENABLE
#    define SPLIT_MODS_ENABLE
#endif

// Required: QMK only generates eeconfig_read/update_bk_led_matrix_datablock
// when this size is set, and led_matrix_config.c / led_matrix_motion.c call them.
// Motion style at offset 0, timeouts/idle/brightness at 1..4, typing style at 6.
#define EECONFIG_MODULE_BK_LED_MATRIX_DATA_SIZE 8

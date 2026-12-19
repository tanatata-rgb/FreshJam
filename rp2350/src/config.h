// FreshJam RP2350B target configuration.
// Based on IchigoJam BASIC (MIT). See LICENSE-ichigojam-firm.
#ifndef __CONFIG_H__
#define __CONFIG_H__

#include <stdint.h>
#include <stdbool.h>
#define NO_MEMCPY
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "hardware/i2c.h"
#include "hardware/adc.h"
#include "hardware/pwm.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "hardware/clocks.h"
#include "hardware/structs/sio.h"
#include "tusb.h"

#include "ichigojam-stddef.h"
#include "fresh_pins.h"

#define PSG_TICK_FREQ 60
#define PSG_TICK_PER_SEC 60

#define IJB_VER_STR 1.4.3
// Title specified by Tanaka (2026-12-19).  Keep spelling and spacing
// exactly, including the two spaces before (+17).  The final OK is
// printed by the prompt logic after the title.
#define IJB_TITLE \
  "FreshJam BASIC " STRING2(IJB_VER_STR) " RP2350b\n" \
  "forked by TANAENG\n" \
  "OUT16 IN16 DAC8 ANA8  (+17)\n" \
  "PROG16KB / ARRAY5120 / FILES64\n"

// VER(1) = 17 identifies FreshJam / RP2350B (spec Rev.0.3).
#define PLATFORM_FRESHJAM 17
#define VER_PLATFORM PLATFORM_FRESHJAM

#define ENABLE_I2C_BPS
#define N_FLASH_STORAGE 64

// DAC is added through extension_parse()/extension_command() so the
// 1.4.3 token table (and saved LIST compatibility) is unchanged.
#define USE_EXTENSION

#endif // __CONFIG_H__

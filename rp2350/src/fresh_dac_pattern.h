// Pure first-order sigma-delta pattern generation for DAC9-16.
// Kept free of Pico SDK dependencies so host tests can include it.
#ifndef __FRESH_DAC_PATTERN_H__
#define __FRESH_DAC_PATTERN_H__

#include <stdint.h>

#define FRESH_DAC_BITS 4096
#define FRESH_DAC_WORDS (FRESH_DAC_BITS / 32)
#define FRESH_DAC_PATTERN_BYTES (FRESH_DAC_WORDS * 4)

// Fill pattern[] with a 4096-bit error-diffusion bitstream whose mean
// duty is round(value * 4096 / 1023) / 4096, i.e. within 0.5/4096
// (0.125 of a 10-bit LSB) of value/1023.  Bit i is stored at
// pattern[i / 32] bit (i % 32), matching PIO OUT with right shift
// (OSR LSB first).  value is clamped to 0..1023.
static inline void fresh_dac_make_pattern(uint32_t* pattern, int value) {
  if (value < 0) value = 0;
  if (value > 1023) value = 1023;
  // Numerator over FRESH_DAC_BITS, rounded to nearest.
  int numerator = (value * FRESH_DAC_BITS + 511) / 1023;
  int acc = 0;
  for (int i = 0; i < FRESH_DAC_WORDS; i++) {
    pattern[i] = 0;
  }
  for (int i = 0; i < FRESH_DAC_BITS; i++) {
    acc += numerator;
    if (acc >= FRESH_DAC_BITS) {
      acc -= FRESH_DAC_BITS;
      pattern[i >> 5] |= 1u << (i & 31);
    }
  }
}

#endif

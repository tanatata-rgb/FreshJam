// Host simulation tests for DAC9-16 pattern generation and parsing.
// Build/run via tests/run_dac_tests.py.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "fresh_dac_parse.h"
#include "fresh_pins.h"
#include "fresh_dac_pattern.h"

static int failures;

static void check(int condition, const char* name) {
  if (!condition) {
    printf("FAIL %s\n", name);
    failures++;
  }
}

static int pattern_ones(const uint32_t* pattern) {
  int ones = 0;
  for (int i = 0; i < FRESH_DAC_BITS; i++) {
    ones += (int)((pattern[i >> 5] >> (i & 31)) & 1u);
  }
  return ones;
}

// Simulate a first-order RC low-pass driven by the 12MHz bitstream and
// return steady-state peak-to-peak ripple in volts (estimate).
static double ripple_volts(int value, double r_ohms, double c_farads) {
  uint32_t pattern[FRESH_DAC_WORDS];
  fresh_dac_make_pattern(pattern, value);
  const double dt = 1.0 / 12000000.0;
  const double alpha = 1.0 - exp(-dt / (r_ohms * c_farads));
  double v = 3.3 * value / 1023.0;
  double lo = 1e9, hi = -1e9;
  for (int rep = 0; rep < 400; rep++) {
    for (int i = 0; i < FRESH_DAC_BITS; i++) {
      double in = ((pattern[i >> 5] >> (i & 31)) & 1u) ? 3.3 : 0.0;
      v += (in - v) * alpha;
      if (rep >= 390) {
        if (v < lo) lo = v;
        if (v > hi) hi = v;
      }
    }
  }
  return hi - lo;
}

int main(void) {
  uint32_t pattern[FRESH_DAC_WORDS];
  double max_err_lsb = 0.0;
  for (int value = 0; value <= 1023; value++) {
    fresh_dac_make_pattern(pattern, value);
    double duty = (double)pattern_ones(pattern) / FRESH_DAC_BITS;
    double err_lsb = fabs(duty - value / 1023.0) * 1023.0;
    if (err_lsb > max_err_lsb) max_err_lsb = err_lsb;
  }
  printf("duty max error: %.4f LSB (10-bit) over value 0..1023\n", max_err_lsb);
  check(max_err_lsb <= 0.1251, "duty error within 0.125 LSB");

  fresh_dac_make_pattern(pattern, 0);
  check(pattern_ones(pattern) == 0, "value 0 is all zero");
  fresh_dac_make_pattern(pattern, 1023);
  check(pattern_ones(pattern) == FRESH_DAC_BITS, "value 1023 is all one");
  fresh_dac_make_pattern(pattern, -100);
  check(pattern_ones(pattern) == 0, "value clamps low");
  fresh_dac_make_pattern(pattern, 5000);
  check(pattern_ones(pattern) == FRESH_DAC_BITS, "value clamps high");

  // Pulse distribution: at mid-scale the bitstream must alternate
  // closely (sigma-delta), not cluster into one long pulse (PWM-like).
  fresh_dac_make_pattern(pattern, 512);
  int max_run = 0, run = 0, prev = -1;
  for (int i = 0; i < FRESH_DAC_BITS * 2; i++) {
    int bit = (int)((pattern[(i % FRESH_DAC_BITS) >> 5] >> (i & 31)) & 1u);
    run = (bit == prev) ? run + 1 : 1;
    prev = bit;
    if (run > max_run) max_run = run;
  }
  printf("value 512 max same-bit run: %d bits\n", max_run);
  check(max_run <= 3, "mid-scale pulses are distributed");

  const struct { double r, c; const char* name; } rcs[] = {
    {1000, 0.1e-6, "1kohm/0.1uF"},
    {4700, 0.1e-6, "4.7kohm/0.1uF"},
    {10000, 0.1e-6, "10kohm/0.1uF"},
    {1000, 1.0e-6, "1kohm/1uF"},
  };
  const int values[] = {1, 128, 512, 896, 1022};
  for (unsigned i = 0; i < sizeof(rcs) / sizeof(rcs[0]); i++) {
    double fc = 1.0 / (2.0 * 3.141592653589793 * rcs[i].r * rcs[i].c);
    printf("RC %s fc=%.0fHz ripple(mVpp):", rcs[i].name, fc);
    for (unsigned j = 0; j < sizeof(values) / sizeof(values[0]); j++) {
      printf(" v%d=%.2f", values[j],
             ripple_volts(values[j], rcs[i].r, rcs[i].c) * 1000.0);
    }
    printf("\n");
  }

  // Parallel DAC merge: 8 channels with distinct values merged
  // into 4096 sample bytes via the fresh_dac_bit table must each
  // keep their own mean duty, and clearing one channel's bit must
  // not disturb the others.
  {
    static uint8_t samples[4096];
    const int values[8] = {0, 128, 256, 384, 512, 640, 768, 1023};
    for (int ch = 0; ch < 8; ch++) {
      int port = 9 + ch;
      uint32_t words[FRESH_DAC_WORDS];
      fresh_dac_make_pattern(words, values[ch]);
      uint8_t bit = (uint8_t)(1u << fresh_dac_bit[port]);
      for (int i = 0; i < 4096; i++) {
        if ((words[i >> 5] >> (i & 31)) & 1u) samples[i] |= bit;
      }
    }
    double max_merge_err = 0.0;
    for (int ch = 0; ch < 8; ch++) {
      uint8_t bit = (uint8_t)(1u << fresh_dac_bit[9 + ch]);
      int ones = 0;
      for (int i = 0; i < 4096; i++) ones += (samples[i] & bit) != 0;
      double err = fabs(ones / 4096.0 - values[ch] / 1023.0) * 1023.0;
      if (err > max_merge_err) max_merge_err = err;
    }
    printf("parallel merge duty max error: %.4f LSB\n", max_merge_err);
    check(max_merge_err <= 0.1251, "parallel merge duty error");
    // Clear DAC12 (port 12) and confirm the others are unchanged.
    uint8_t clear_bit = (uint8_t)(1u << fresh_dac_bit[12]);
    static uint8_t before[4096];
    memcpy(before, samples, sizeof(samples));
    for (int i = 0; i < 4096; i++) samples[i] &= (uint8_t)~clear_bit;
    int others_ok = 1;
    for (int i = 0; i < 4096; i++) {
      if ((samples[i] & (uint8_t)~clear_bit) !=
          (before[i] & (uint8_t)~clear_bit)) others_ok = 0;
      if (samples[i] & clear_bit) others_ok = 0;
    }
    check(others_ok, "clearing one DAC channel leaves others intact");
  }

  int consumed = 0;
  check(fresh_dac_match("DAC9,512", &consumed) && consumed == 3, "DAC9");
  check(fresh_dac_match("DAC 9,512", &consumed) && consumed == 3, "DAC 9");
  check(fresh_dac_match("dac 16,1023", &consumed) && consumed == 3, "dac lower");
  check(fresh_dac_match("D A C9,512", &consumed) && consumed == 5, "D A C9");
  check(!fresh_dac_match("D=1", &consumed), "D variable");
  check(!fresh_dac_match("DA=1", &consumed), "DA sequence");
  check(!fresh_dac_match("D+A+C", &consumed), "D+A+C expression");
  check(!fresh_dac_match("DACX", &consumed), "DACX rejected");
  check(!fresh_dac_match("A=2", &consumed), "A variable");
  check(!fresh_dac_match("C=3", &consumed), "C variable");

  if (failures) {
    printf("DAC TESTS FAILED (%d)\n", failures);
    return 1;
  }
  printf("DAC TESTS ALL PASS\n");
  return 0;
}

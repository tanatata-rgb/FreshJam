// Host tests for the FreshJam D-plan block pin map (fresh_pins.h).
// Verifies the mapping table itself: every OUT/IN/ANA/DAC number to
// its GP, no duplicates, PWM slice pairing, DAC sample bits, and
// the independence of the 17 pin.
#include <stdio.h>
#include "fresh_pins.h"

static int failures;
static void check(int cond, const char* msg) {
  if (!cond) {
    printf("FAIL: %s\n", msg);
    failures++;
  }
}

// RP2350 PWM slice formula from the Pico SDK
// (PWM_GPIO_SLICE_NUM in hardware/pwm.h), used here as the
// independent reference: GP<32 -> ((GP>>1)&7),
// GP>=32 -> 8+((GP>>1)&3).  Channel = GP & 1.
static int pwm_slice(int gp) {
  return gp < 32 ? ((gp >> 1) & 7) : 8 + ((gp >> 1) & 3);
}
static int pwm_channel(int gp) { return gp & 1; }

int main() {
  static const int expect_out[17] = {
    0,
    6, 8, 10, 12,                   // OUT1-4 (right inner, lower block)
    7, 9, 11, 13,                   // OUT5-8 (right outer, lower block)
    14, 16, 18, 20,                 // OUT9-12 / DAC9-12 (inner, upper)
    15, 17, 19, 21,                 // OUT13-16 / DAC13-16 (outer, upper)
  };
  static const int expect_in[17] = {
    0,
    40, 42, 44, 46,                 // IN1-4 / ANA1-4 (left outer)
    41, 43, 45, 47,                 // IN5-8 / ANA5-8 (left inner)
    26, 28, 30, 32,                 // IN9-12 (left outer)
    27, 29, 31, 33,                 // IN13-16 (left inner)
  };
  static const int expect_adc[9] = {0, 0, 2, 4, 6, 1, 3, 5, 7};

  char msg[64];
  for (int port = 1; port <= 16; port++) {
    snprintf(msg, sizeof(msg), "OUT%d pin", port);
    check(fresh_out_pin(port) == expect_out[port], msg);
    snprintf(msg, sizeof(msg), "IN%d pin", port);
    check(fresh_in_pin(port) == expect_in[port], msg);
  }
  // DAC9-16 share the OUT9-16 pins.
  for (int port = 9; port <= 16; port++) {
    snprintf(msg, sizeof(msg), "DAC%d pin", port);
    check(fresh_out_pin(port) == expect_out[port], msg);
  }
  // ANA1-8 share the IN1-8 pins; ADC channel order 0,2,4,6,1,3,5,7.
  for (int port = 1; port <= 8; port++) {
    snprintf(msg, sizeof(msg), "ANA%d pin/ADC channel", port);
    check(fresh_in_pin(port) == expect_in[port] &&
          fresh_ana_adc_channel(port) == expect_adc[port] &&
          fresh_ana_adc_channel(port) == fresh_in_pin(port) - 40, msg);
  }
  check(fresh_out_pin(17) == 34 && fresh_in_pin(17) == 34, "17 pin GP34");
  check(FRESH_PIN_UART0_TX == 0 && FRESH_PIN_UART0_RX == 1, "UART0 GP0/1");
  check(FRESH_PIN_I2C_SDA == 2 && FRESH_PIN_I2C_SCL == 3, "I2C GP2/3");
  check(FRESH_PIN_UART1_TX == 4 && FRESH_PIN_UART1_RX == 5, "UART1 GP4/5");
  check(FRESH_PIN_SP == 22 && FRESH_PIN_I2S_DATA == 22, "SP/I2S DATA GP22");
  check(FRESH_PIN_BTN == 23, "BTN GP23");
  check(FRESH_PIN_WSLED == 24, "WSLED GP24");
  check(FRESH_PIN_LED == 25, "LED GP25");
  check(FRESH_PIN_I2S_BCK == 35 && FRESH_PIN_I2S_LRCK == 36, "I2S GP35/36");

  // No duplicates across OUT1-16, IN1-16, 17 and the dedicated pins;
  // I2S BCK/LRCK (GP35/36) and SPI reserve (GP37-39) stay free.
  int used[48] = {0};
  for (int port = 1; port <= 16; port++) {
    used[fresh_out_pin(port)]++;
    used[fresh_in_pin(port)]++;
  }
  used[FRESH_PIN_17]++;
  used[FRESH_PIN_UART0_TX]++; used[FRESH_PIN_UART0_RX]++;
  used[FRESH_PIN_I2C_SDA]++;  used[FRESH_PIN_I2C_SCL]++;
  used[FRESH_PIN_UART1_TX]++; used[FRESH_PIN_UART1_RX]++;
  used[FRESH_PIN_SP]++; used[FRESH_PIN_BTN]++;
  used[FRESH_PIN_WSLED]++; used[FRESH_PIN_LED]++;
  for (int gp = 0; gp < 48; gp++) {
    snprintf(msg, sizeof(msg), "GP%d used at most once", gp);
    check(used[gp] <= 1, msg);
  }
  for (int gp = 35; gp <= 39; gp++) {
    snprintf(msg, sizeof(msg), "GP%d reserved/free", gp);
    check(used[gp] == 0, msg);
  }

  // Hardware PWM slice pairs are (1,5) (2,6) (3,7) (4,8) (9,13)
  // (10,14) (11,15) (12,16): same slice, opposite channels.  No
  // other OUT pair shares a slice.
  static const int pairs[8][2] = {
    {1, 5}, {2, 6}, {3, 7}, {4, 8},
    {9, 13}, {10, 14}, {11, 15}, {12, 16},
  };
  for (int i = 0; i < 8; i++) {
    int a = pairs[i][0], b = pairs[i][1];
    snprintf(msg, sizeof(msg), "PWM pair OUT%d/OUT%d", a, b);
    check(pwm_slice(fresh_out_pin(a)) == pwm_slice(fresh_out_pin(b)) &&
          pwm_channel(fresh_out_pin(a)) != pwm_channel(fresh_out_pin(b)),
          msg);
  }
  for (int a = 1; a <= 16; a++) {
    for (int b = a + 1; b <= 16; b++) {
      int paired = 0;
      for (int i = 0; i < 8; i++) {
        if (pairs[i][0] == a && pairs[i][1] == b) paired = 1;
      }
      if (paired) continue;
      snprintf(msg, sizeof(msg), "OUT%d/OUT%d distinct PWM slices", a, b);
      check(pwm_slice(fresh_out_pin(a)) != pwm_slice(fresh_out_pin(b)), msg);
    }
  }
  // The 17 pin GP34 is slice 9 channel A, independent of all OUT.
  check(pwm_slice(FRESH_PIN_17) == 9 && pwm_channel(FRESH_PIN_17) == 0,
        "17 pin is PWM slice 9A");
  for (int port = 1; port <= 16; port++) {
    snprintf(msg, sizeof(msg), "17 pin vs OUT%d PWM slice", port);
    check(pwm_slice(FRESH_PIN_17) != pwm_slice(fresh_out_pin(port)), msg);
  }
  // SP GP22 shares slice 3A with OUT1 GP6 on paper; it is driven
  // by PIO instead of the PWM slice, so there is no conflict.
  check(pwm_slice(FRESH_PIN_SP) == pwm_slice(fresh_out_pin(1)) &&
        pwm_channel(FRESH_PIN_SP) == pwm_channel(fresh_out_pin(1)),
        "SP/OUT1 same HW slice (SP is PIO-driven)");
  // Parallel DAC sample bits: bit b drives GP(14+b).
  for (int port = 9; port <= 16; port++) {
    snprintf(msg, sizeof(msg), "DAC%d sample bit", port);
    check(fresh_dac_bit[port] == fresh_out_pin(port) - 14, msg);
  }

  if (failures) {
    printf("PIN TESTS FAILED (%d)\n", failures);
    return 1;
  }
  printf("PIN TESTS ALL PASS\n");
  return 0;
}

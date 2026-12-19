// Copyright 2014-2024 the IchigoJam authors. All rights reserved. MIT license.
// FreshJam Phase 1: virtual I/O HAL for the PC console build.
// This intentionally does not decide real pin assignments.  ANA(1)-ANA(8)
// correspond to IN1-IN8 and return 0-1023; ANA(0) and ANA(9) are not
// button aliases in FreshJam.

/*S_INLINE*/ void IJB_pwm(int port, int plen, int len);
S_INLINE void pwm_off(int port);
void io_init();
S_INLINE void io_set(int n);
S_INLINE int analog_get(int ch);
S_INLINE int io_get();
S_INLINE void IJB_led(int st);
/*S_INLINE*/ int IJB_in();
S_INLINE int IJB_in_port(int port);
S_INLINE void IJB_clo();
S_INLINE int IJB_ana(int n);
/*S_INLINE*/ int IJB_btn(int n);
/*S_INLINE*/ void IJB_out(int port, int st);
S_INLINE int IJB_i2c(uint8 writemode, uint16* param);

int i2c0_init() {
  return 0;
}

enum {
  FRESH_IO_MODE_INPUT_FLOAT = 0,
  FRESH_IO_MODE_INPUT_PULLUP = 1,
  FRESH_IO_MODE_OUTPUT = 2,
  FRESH_IO_MODE_PWM = 3
};

struct fresh_virtual_io {
  int out_mode[18];       // 1-16 independent outputs, 17 bidirectional
  int out_value[18];
  int pwm_plen[18];
  int pwm_len[18];
  int in_value[18];       // external levels for IN1-IN16; port 17 is derived
  int ana_value[9];       // provisional ANA1-ANA8, 0-1023
  int led;
  int btn;
  int ws_nled;
  int ws_repeat;
};

static struct fresh_virtual_io fresh_io;

void io_init() {
  int i;
  for (i = 0; i < 18; i++) {
    fresh_io.out_mode[i] = FRESH_IO_MODE_INPUT_PULLUP;
    fresh_io.out_value[i] = 0;
    fresh_io.pwm_plen[i] = 0;
    fresh_io.pwm_len[i] = 2000;
    fresh_io.in_value[i] = 1; // pulled-up inputs read high when unconnected
  }
  for (i = 1; i <= 16; i++) {
    fresh_io.out_mode[i] = FRESH_IO_MODE_OUTPUT;
    fresh_io.out_value[i] = 0;
  }
  fresh_io.out_mode[17] = FRESH_IO_MODE_INPUT_PULLUP;
  for (i = 0; i < 9; i++) {
    fresh_io.ana_value[i] = 0;
  }
  fresh_io.led = 0;
  fresh_io.btn = 0;
  fresh_io.ws_nled = 0;
  fresh_io.ws_repeat = 0;
}

/*S_INLINE*/ void IJB_pwm(int port, int plen, int len) {
  if (port < 1 || port > 17) {
    return;
  }
  // Pulse width and period are both in 10us units.  The third argument
  // was ignored by IchigoJam P; FreshJam revives it as the period.
  if (len <= 0) len = 2000;
  if (plen < 0) plen = 0;
  if (plen > len) plen = len;
  fresh_io.out_mode[port] = FRESH_IO_MODE_PWM;
  fresh_io.pwm_plen[port] = plen;
  fresh_io.pwm_len[port] = len;
  fresh_io.out_value[port] = plen > 0;
}
S_INLINE void pwm_off(int port) {
  if (port < 1 || port > 17) {
    return;
  }
  if (fresh_io.out_mode[port] == FRESH_IO_MODE_PWM) {
    fresh_io.out_mode[port] = port == 17 ? FRESH_IO_MODE_INPUT_PULLUP : FRESH_IO_MODE_OUTPUT;
    fresh_io.out_value[port] = 0;
    fresh_io.pwm_plen[port] = 0;
  }
}

S_INLINE int analog_get(int ch) {
  if (ch < 1 || ch > 8) {
    return 0;
  }
  return fresh_io.ana_value[ch];
}

#define ANA_THRESHOLD (1024 / 4)
S_INLINE int io_get() {
  return IJB_in();
}
S_INLINE void io_set(int n) {
  IJB_out(0, n);
}

S_INLINE void IJB_led(int st) {
  fresh_io.led = st != 0;
}
/*S_INLINE*/ int IJB_in() {
  int res = 0;
  int i;
  for (i = 1; i <= 16; i++) {
    if (fresh_io.in_value[i]) {
      res |= 1 << (i - 1);
    }
  }
  // Return the same 16-bit pattern as a signed IchigoJam integer.
  return (int16)res;
}
S_INLINE int IJB_in_port(int port) {
  if (port >= 1 && port <= 16) {
    return fresh_io.in_value[port] != 0;
  }
  if (port == 17) {
    if (fresh_io.out_mode[17] == FRESH_IO_MODE_OUTPUT ||
        fresh_io.out_mode[17] == FRESH_IO_MODE_PWM) {
      return fresh_io.out_value[17] != 0;
    }
    if (fresh_io.out_mode[17] == FRESH_IO_MODE_INPUT_PULLUP) {
      return 1;
    }
    return fresh_io.in_value[17] != 0;
  }
  return 0;
}
/*S_INLINE*/ void IJB_out(int port, int st) {
  int i;
  if (port == 0) {
    for (i = 1; i <= 16; i++) {
      fresh_io.out_mode[i] = FRESH_IO_MODE_OUTPUT;
      fresh_io.out_value[i] = (st >> (i - 1)) & 1;
      fresh_io.pwm_plen[i] = 0;
    }
    return;
  }
  if (port < 1 || port > 17) {
    return;
  }
  if (st >= 0) {
    fresh_io.out_mode[port] = FRESH_IO_MODE_OUTPUT;
    fresh_io.out_value[port] = st != 0;
    fresh_io.pwm_plen[port] = 0;
  } else if (st == -1) {
    fresh_io.out_mode[port] = FRESH_IO_MODE_INPUT_FLOAT;
  } else if (st == -2) {
    fresh_io.out_mode[port] = FRESH_IO_MODE_INPUT_PULLUP;
  }
}
/*S_INLINE*/ int IJB_btn(int n) {
  if (n == 0) {
    return fresh_io.btn != 0;
  }
  // Key-state polling (BTN(-1) / BTN(code)) remains undecided for FreshJam.
  return 0;
}
S_INLINE int IJB_ana(int n) {
  return analog_get(n);
}
S_INLINE void IJB_clo() {
  io_init();
}

S_INLINE int IJB_i2c(uint8 writemode, uint16* param) {
  (void)writemode;
  (void)param;
  return 1; // no virtual I2C device in Phase 1
}

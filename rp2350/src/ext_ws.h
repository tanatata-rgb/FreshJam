// WS.LED on the dedicated WSLED pin (GP24).
// Data comes from array bank 0 elements [0], [1], ... (low byte each,
// GRB order as stored), three elements per LED, as in IchigoJam.
#ifndef __EXT_WS_H__
#define __EXT_WS_H__

// Bit-banged WS2812 timing at 150MHz sysclk (1 cycle = 6.67ns).
// T0H=0.40us, T0L=0.85us, T1H=0.80us, T1L=0.45us (approx).
static inline void fresh_ws_delay(int cycles) {
  // A nop loop costs several cycles per iteration and stretched every
  // bit into a "1" (matrix flashed white, 2026-12-19 hardware test).
  busy_wait_at_least_cycles((uint32_t)cycles);
}

static void __not_in_flash_func(fresh_ws_send)(int nled, int repeat) {
  uint32_t mask = 1u << FRESH_PIN_WSLED;
  int16_t* var = (int16_t*)RAM_ARRAY;
  gpio_put(FRESH_PIN_WSLED, 0);
  busy_wait_us(300); // reset
  uint32_t save = save_and_disable_interrupts();
  for (int r = 0; r < repeat; r++) {
    for (int j = 0; j < nled * 3; j++) {
      uint8_t v = (uint8_t)var[j];
      for (int k = 7; k >= 0; k--) {
        sio_hw->gpio_set = mask;
        if (v & (1 << k)) {
          fresh_ws_delay(110);
          sio_hw->gpio_clr = mask;
          fresh_ws_delay(55);
        } else {
          fresh_ws_delay(50);
          sio_hw->gpio_clr = mask;
          fresh_ws_delay(115);
        }
      }
    }
  }
  restore_interrupts(save);
  gpio_put(FRESH_PIN_WSLED, 0);
}

S_INLINE void ws_out(int port, int nled, int repeat) {
  (void)port; // dedicated pin; no port selection
  if (nled < 0) nled = 0;
  if (nled > 1024 / 3) nled = 1024 / 3;
  if (repeat < 1) repeat = 1;
  gpio_init(FRESH_PIN_WSLED);
  gpio_set_dir(FRESH_PIN_WSLED, GPIO_OUT);
  fresh_ws_send(nled, repeat);
}

#endif

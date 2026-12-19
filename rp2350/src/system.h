// FreshJam system HAL: clocks, console UARTs, USB CDC, 60Hz tick,
// @ARUN auto-run with ESC/BTN suppression, WAIT/SLEEP, and software
// RESET (interpreter restart; USB CDC/UART0 stay connected).
#ifndef __SYSTEM_H__
#define __SYSTEM_H__

void system_init();
void enterDeepSleep(int waitsec);
INLINE void deepPowerDown();
static void IJB_sleep();
S_INLINE void IJB_reset();
static int fresh_arun_check();   // flashstorage.h
static void sound_set_tone();    // sound.h
static void fresh_poll_input();  // keyboard.h

static repeating_timer_t fresh_tick_timer;

static bool fresh_tick(repeating_timer_t* rt) {
  (void)rt;
  frames++;
  _g.linecnt += 261; // virtual scanlines per frame for TICK(1)/WAIT<0
  psg_tick();
  sound_set_tone();
  return true;
}

void system_init() {
  // Safe pin states first: OUT1-16 output 0, inputs pull-up, LED/SP/WS low.
  for (int i = 1; i <= 16; i++) {
    gpio_init(fresh_out_pin(i));
    gpio_put(fresh_out_pin(i), 0);
    gpio_set_dir(fresh_out_pin(i), GPIO_OUT);
    gpio_init(fresh_in_pin(i));
    gpio_set_dir(fresh_in_pin(i), GPIO_IN);
    gpio_pull_up(fresh_in_pin(i));
  }
  gpio_init(FRESH_PIN_17);
  gpio_set_dir(FRESH_PIN_17, GPIO_IN);
  gpio_pull_up(FRESH_PIN_17);
  gpio_init(FRESH_PIN_LED);
  gpio_put(FRESH_PIN_LED, 0);
  gpio_set_dir(FRESH_PIN_LED, GPIO_OUT);
  gpio_init(FRESH_PIN_SP);
  gpio_put(FRESH_PIN_SP, 0);
  gpio_set_dir(FRESH_PIN_SP, GPIO_OUT);
  gpio_init(FRESH_PIN_WSLED);
  gpio_put(FRESH_PIN_WSLED, 0);
  gpio_set_dir(FRESH_PIN_WSLED, GPIO_OUT);
  gpio_init(FRESH_PIN_BTN);
  gpio_set_dir(FRESH_PIN_BTN, GPIO_IN);
  gpio_pull_up(FRESH_PIN_BTN);

  // Console UART0 and external UART1, both 115200 at startup.
  uart_init(uart0, 115200);
  gpio_set_function(FRESH_PIN_UART0_TX, GPIO_FUNC_UART);
  gpio_set_function(FRESH_PIN_UART0_RX, GPIO_FUNC_UART);
  gpio_pull_up(FRESH_PIN_UART0_RX);
  uart_init(uart1, 115200);
  gpio_set_function(FRESH_PIN_UART1_TX, GPIO_FUNC_UART);
  gpio_set_function(FRESH_PIN_UART1_RX, GPIO_FUNC_UART);
  gpio_pull_up(FRESH_PIN_UART1_RX);

  i2c0_init();

  tusb_init();
  // Give USB CDC a brief chance to enumerate so the title is not missed
  // when powered from USB.  BTN press skips the wait.
  uint32_t start = time_us_32();
  while (!tud_cdc_connected() && time_us_32() - start < 800000) {
    tud_task();
    if (!gpio_get(FRESH_PIN_BTN)) {
      break;
    }
  }

  add_repeating_timer_us(-16667, fresh_tick, NULL, &fresh_tick_timer);
}

// @ARUN: if slot 0 starts with @ARUN, wait 2s; ESC or BTN suppresses.
int getSleepFlag() {
  if (!fresh_arun_check()) {
    return 0;
  }
  _g.key_flg_esc = 0;
  uint32_t start = time_us_32();
  while (time_us_32() - start < 2000000) {
    fresh_poll_input();
    if (_g.key_flg_esc || !gpio_get(FRESH_PIN_BTN)) {
      _g.key_flg_esc = 0;
      key_clearKey();
      return 0; // suppressed: go to prompt
    }
  }
  return 1;
}

void enterDeepSleep(int waitsec) {
  // Simplified: busy-wait (no dormant mode in this version).
  uint32_t start = time_us_32();
  while (time_us_32() - start < (uint32_t)waitsec * 1000000) {
    fresh_poll_input();
  }
}
INLINE void deepPowerDown() {}

static void IJB_sleep() {
  // Wait for BTN release, then BTN press, then reboot (runs @ARUN if set).
  while (!gpio_get(FRESH_PIN_BTN)) {
    fresh_poll_input();
  }
  gpio_put(FRESH_PIN_LED, 0);
  while (gpio_get(FRESH_PIN_BTN)) {
    fresh_poll_input();
    if (_g.key_flg_esc) {
      _g.key_flg_esc = 0;
      return;
    }
  }
  watchdog_reboot(0, 0, 0);
  for (;;) {
    tight_loop_contents();
  }
}

// Software RESET: unwind to the boot sequence in ichigojam_main(),
// which re-initialises the interpreter (I/O, program, variables, VRAM,
// UART1/BPS defaults) and redisplays the title, without touching USB
// or the console UARTs, so the CDC connection stays alive.  @ARUN is
// re-checked exactly as at power-on.  SLEEP still reboots the board.
#include <setjmp.h>
static jmp_buf fresh_reset_jmp;

S_INLINE void IJB_reset() {
  longjmp(fresh_reset_jmp, 1);
}

static int IJB_wait(int n, int active) { // if stop ret 1
  if (active) {
    if (n < 0) {
      _g.linecnt = 0;
      n = -n;
      while (_g.linecnt < n) {
        if (stopExecute()) return 1;
      }
    } else {
      uint32_t start = time_us_32();
      uint32_t wait_us = (uint32_t)n * 16667;
      while (time_us_32() - start < wait_us) {
        if (stopExecute()) return 1;
      }
    }
    return 0;
  }
  if (n > 0) {
    enterDeepSleep(n / 60);
    uint32_t start = time_us_32();
    uint32_t wait_us = (uint32_t)(n % 60) * 16667;
    while (time_us_32() - start < wait_us) {
      fresh_poll_input();
    }
  }
  return 0;
}

void ichigojam_main(void);

int main() {
  ichigojam_main();
  return 0;
}

#endif

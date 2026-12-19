// FreshJam independent-pin I/O HAL (D-plan block layout, 2026-12-19).
// OUT1-8 = GP6-13 block, OUT9-16/DAC9-16 = GP14-21 block,
// IN1-4/ANA1-4 = GP40,42,44,46, IN5-8/ANA5-8 = GP41,43,45,47,
// IN9-12 = GP26,28,30,32, IN13-16 = GP27,29,31,33,
// IN17/OUT17 (GP34 bidirectional),
// LED GP25, BTN GP23, SP GP22, WSLED GP24.
//
// PIO allocation (fixed reservation):
//   PIO0 (GPIO base 0):  SM0 parallel DAC, SM1 SP tone,
//                        SM2 PWM escape pair (1,5), SM3 pair (2,6)
//   PIO1 (GPIO base 0):  SM0 pair (3,7), SM1 pair (4,8),
//                        SM2 pair (9,13), SM3 spare
//   PIO2 (GPIO base 16): SM0 pair (10,14), SM1 pair (11,15),
//                        SM2 pair (12,16), SM3 reserved for future I2S
#ifndef __ICHIGOJAM_IO_H__
#define __ICHIGOJAM_IO_H__

#include "fresh_dac_pattern.h"

void io_init();
S_INLINE void IJB_led(int st);
int IJB_in();
S_INLINE int IJB_in_port(int port);
S_INLINE int IJB_ana(int n);
void IJB_out(int port, int st);
void IJB_pwm(int port, int plen, int len);
void IJB_dac(int port, int value);
static void fresh_dac_stop_all();
static void fresh_sp_stop();
static void fresh_pio_pwm_stop(int port);
S_INLINE void pwm_off(int port);
int IJB_btn(int n);
S_INLINE void IJB_clo();
S_INLINE int IJB_i2c(uint8 writemode, uint16* param);
int i2c0_init();
void i2c0_bps(int n);

static void fresh_pin_input_pullup(int pin) {
  gpio_init(pin);
  gpio_set_dir(pin, GPIO_IN);
  gpio_pull_up(pin);
}
static void fresh_pin_output(int pin, int st) {
  gpio_init(pin);
  gpio_put(pin, st != 0);
  gpio_set_dir(pin, GPIO_OUT);
}

// --- PIO programs ---------------------------------------------------------
// Encodings generated with pioasm and embedded as constants, in the
// same style as the previous single-instruction DAC program.

// DAC: "out pins, 8" wrapping onto itself (OUT_BASE=GP14).
static const uint16_t fresh_dac_program_instructions[] = {0x6008};
static const pio_program_t fresh_dac_program = {
  .instructions = fresh_dac_program_instructions,
  .length = 1,
  .origin = -1,
};

// PWM counter (side-set 1 opt), SM clock 5MHz so one 10us tick is
// 50 cycles.  The TX FIFO word packs (plen-1) in the low half and
// (len-plen-1) in the high half (10us units).  "pull noblock" keeps
// the previous packed value in X when no update is queued, so
// parameter updates take effect at the next period boundary.
//   pull noblock side 0 / mov x,osr side 0 / out y,16 side 0 /
//   mov isr,osr side 0 / high: 5x nop side 1 [7], nop side 1 [1],
//   jmp y--,high side 1 [7] / mov y,isr side 1 /
//   low: 5x nop side 0 [7], nop side 0 [1], jmp y--,low side 0 [7]
// High time is plen ticks plus 1 cycle, period is len ticks plus
// 5 cycles (1us at 5MHz); the pulse width error is 0.2us.
static const uint16_t fresh_pwm_program_instructions[] = {
  0x9080, 0xb027, 0x7050, 0xb0c7,                    // pull/mov/out/mov
  0xbf42, 0xbf42, 0xbf42, 0xbf42, 0xbf42, 0xb942,    // high nops
  0x1f84,                                            // jmp y--, high
  0xb846,                                            // mov y, isr
  0xb742, 0xb742, 0xb742, 0xb742, 0xb742, 0xb142,    // low nops
  0x178c,                                            // jmp y--, low
};
static const pio_program_t fresh_pwm_program = {
  .instructions = fresh_pwm_program_instructions,
  .length = 19,
  .origin = -1,
};

// SP tone (side-set 1 opt), SM clock 1MHz so one count is 1us.
// The TX FIFO word packs the high-loop count in the low half and
// the low-loop count in the high half; the caller compensates the
// fixed instruction overhead (see fresh_sp_set_freq).
static const uint16_t fresh_sp_program_instructions[] = {
  0x9080, 0xb027, 0x7050, 0xb0c7,  // pull/mov/out/mov
  0x1884,                          // high: jmp y--, high side 1
  0xb846,                          // mov y, isr side 1
  0x1086,                          // low: jmp y--, low side 0
};
static const pio_program_t fresh_sp_program = {
  .instructions = fresh_sp_program_instructions,
  .length = 7,
  .origin = -1,
};

static bool fresh_pio_ready;
static uint fresh_dac_offset;        // PIO0
static uint fresh_sp_offset;         // PIO0
static uint fresh_pwm_offset[3];     // per PIO block

static void fresh_pio_init() {
  if (fresh_pio_ready) {
    return;
  }
  // GPIO base must be set before any program is added to the block
  // (the SDK rejects it once instruction space is used).  PIO2
  // covers GP16-47 so its PWM escape SMs reach GP16-21 and the
  // future I2S pins GP22/35/36.
  pio_set_gpio_base(pio2, 16);
  pio_claim_sm_mask(pio0, 0x0f);
  pio_claim_sm_mask(pio1, 0x07);
  pio_claim_sm_mask(pio2, 0x07);
  fresh_dac_offset = (uint)pio_add_program(pio0, &fresh_dac_program);
  fresh_sp_offset = (uint)pio_add_program(pio0, &fresh_sp_program);
  fresh_pwm_offset[0] = (uint)pio_add_program(pio0, &fresh_pwm_program);
  fresh_pwm_offset[1] = (uint)pio_add_program(pio1, &fresh_pwm_program);
  fresh_pwm_offset[2] = (uint)pio_add_program(pio2, &fresh_pwm_program);
  fresh_pio_ready = true;
}

// --- Port state -----------------------------------------------------------
enum fresh_port_mode {
  FRESH_MODE_NONE = 0,  // static output / input (OUT, CLO, initial)
  FRESH_MODE_HW_PWM,    // hardware PWM slice
  FRESH_MODE_PIO_PWM,   // escaped to the pair's reserved PIO SM
  FRESH_MODE_STATIC_PWM,// PWM with plen 0 or plen == len (static level)
  FRESH_MODE_DAC,       // parallel DAC channel
};
static uint8_t fresh_port_mode[18];
static int fresh_port_plen[18];
static int fresh_port_len[18];

// PWM slice pairs and their reserved escape state machines.
static const int fresh_pwm_pairs[8][2] = {
  {1, 5}, {2, 6}, {3, 7}, {4, 8},
  {9, 13}, {10, 14}, {11, 15}, {12, 16},
};
// Escape SM per pair: {PIO index, SM}.  PIO0 escapes avoid the DAC
// window GP14-21; PIO2 (base 16) covers GP16-21.
static const int fresh_pwm_escape[8][2] = {
  {0, 2}, {0, 3}, {1, 0}, {1, 1},
  {1, 2}, {2, 0}, {2, 1}, {2, 2},
};
static PIO fresh_pio_of(int idx) {
  return idx == 0 ? pio0 : (idx == 1 ? pio1 : pio2);
}
static int fresh_pwm_pair_of(int port) { // pair index or -1 (port 17)
  for (int i = 0; i < 8; i++) {
    if (fresh_pwm_pairs[i][0] == port || fresh_pwm_pairs[i][1] == port) {
      return i;
    }
  }
  return -1;
}
static int fresh_pwm_partner(int port) {
  int pair = fresh_pwm_pair_of(port);
  if (pair < 0) return -1;
  return fresh_pwm_pairs[pair][0] == port ? fresh_pwm_pairs[pair][1]
                                          : fresh_pwm_pairs[pair][0];
}

// --- Parallel DAC9-16 -----------------------------------------------------
// One PIO0 SM0 outputs 8-bit samples on GP14-21 at 12MHz; bit b of
// each sample is the 1-bit sigma-delta stream of one DAC channel
// (see fresh_dac_bit in fresh_pins.h).  An endless DMA channel
// feeds a 4096-sample pattern ring.  Value updates build the next
// pattern in the inactive half of a double buffer by copying the
// active pattern and mask-updating only the changed channel's bit,
// then switch the DMA read address; the other channels keep
// running.  The digital pattern update takes effect within about
// one pattern period (4096/12MHz = 341us); the analogue settling
// time is set by the external RC filter, not by this number.
// Steady-state waveform generation needs no CPU work; pattern
// updates and the DMA bus traffic still exist.
#define FRESH_DAC_FIRST_PORT 9
#define FRESH_DAC_CHANNELS 8
#define FRESH_DAC_BIT_HZ 12000000u
#define FRESH_DAC_SAMPLES 4096

static uint8_t fresh_dac_pattern[2][FRESH_DAC_SAMPLES]
    __attribute__((aligned(FRESH_DAC_SAMPLES)));
static int fresh_dac_active_buf;
static int fresh_dac_dma = -1;
static bool fresh_dac_running;
static uint8_t fresh_dac_mask;  // active channels, bit = port - 9
static int fresh_dac_value[FRESH_DAC_CHANNELS];

static void fresh_dac_dma_start(int buf) {
  dma_channel_config dcfg = dma_channel_get_default_config((uint)fresh_dac_dma);
  channel_config_set_transfer_data_size(&dcfg, DMA_SIZE_32);
  channel_config_set_read_increment(&dcfg, true);
  channel_config_set_write_increment(&dcfg, false);
  channel_config_set_ring(&dcfg, false, 12); // 4096-byte pattern ring
  channel_config_set_dreq(&dcfg, pio_get_dreq(pio0, 0, true));
  dma_channel_configure((uint)fresh_dac_dma, &dcfg, &pio0->txf[0],
                        fresh_dac_pattern[buf],
                        dma_encode_endless_transfer_count(), true);
}

static void fresh_dac_dma_stop() {
  if (fresh_dac_dma < 0) {
    return;
  }
  // RP2350-E5: clear the enable bit before aborting.
  dma_channel_config cfg = dma_get_channel_config((uint)fresh_dac_dma);
  channel_config_set_enable(&cfg, false);
  dma_channel_set_config((uint)fresh_dac_dma, &cfg, false);
  dma_channel_abort((uint)fresh_dac_dma);
  dma_channel_cleanup((uint)fresh_dac_dma);
}

// Switch the DMA ring to the inactive buffer (already built).
static void fresh_dac_switch_buffer() {
  int next = fresh_dac_active_buf ^ 1;
  fresh_dac_dma_stop();
  fresh_dac_active_buf = next;
  fresh_dac_dma_start(next);
}

// Build the inactive buffer from the active one, replacing one
// channel's bit with the sigma-delta stream for value (or clearing
// it when value < 0), then switch buffers.
static void fresh_dac_update_channel(int port, int value) {
  int next = fresh_dac_active_buf ^ 1;
  memcpy(fresh_dac_pattern[next], fresh_dac_pattern[fresh_dac_active_buf],
         FRESH_DAC_SAMPLES);
  uint8_t bit = (uint8_t)(1u << fresh_dac_bit[port]);
  if (value < 0) {
    for (int i = 0; i < FRESH_DAC_SAMPLES; i++) {
      fresh_dac_pattern[next][i] &= (uint8_t)~bit;
    }
  } else {
    uint32_t words[FRESH_DAC_WORDS];
    fresh_dac_make_pattern(words, value);
    for (int i = 0; i < FRESH_DAC_SAMPLES; i++) {
      if ((words[i >> 5] >> (i & 31)) & 1u) {
        fresh_dac_pattern[next][i] |= bit;
      } else {
        fresh_dac_pattern[next][i] &= (uint8_t)~bit;
      }
    }
  }
  fresh_dac_switch_buffer();
}

static void fresh_dac_start_sm() {
  pio_sm_config cfg = pio_get_default_sm_config();
  sm_config_set_out_pins(&cfg, 14, 8);
  sm_config_set_out_shift(&cfg, true, true, 32); // right, autopull
  sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
  sm_config_set_wrap(&cfg, fresh_dac_offset, fresh_dac_offset);
  sm_config_set_clkdiv(&cfg,
                       (float)clock_get_hz(clk_sys) / (float)FRESH_DAC_BIT_HZ);
  pio_sm_init(pio0, 0, fresh_dac_offset, &cfg);
  pio_sm_set_consecutive_pindirs(pio0, 0, 14, 8, true);
  pio_sm_set_enabled(pio0, 0, true);
}

static void fresh_dac_stop_all() {
  if (fresh_dac_running) {
    pio_sm_set_enabled(pio0, 0, false);
    fresh_dac_dma_stop();
    if (fresh_dac_dma >= 0) {
      dma_channel_unclaim((uint)fresh_dac_dma);
      fresh_dac_dma = -1;
    }
    pio_sm_clear_fifos(pio0, 0);
    fresh_dac_running = false;
  }
  fresh_dac_mask = 0;
  memset(fresh_dac_pattern, 0, sizeof(fresh_dac_pattern));
  fresh_dac_active_buf = 0;
  for (int port = FRESH_DAC_FIRST_PORT; port < FRESH_DAC_FIRST_PORT + 8; port++) {
    if (fresh_port_mode[port] == FRESH_MODE_DAC) {
      fresh_port_mode[port] = FRESH_MODE_NONE;
    }
  }
}

// Stop one DAC channel; other channels keep running.  The caller
// reconfigures the pin function afterwards (OUT/PWM last-wins).
static void fresh_dac_stop_port(int port) {
  if (port < FRESH_DAC_FIRST_PORT ||
      port >= FRESH_DAC_FIRST_PORT + FRESH_DAC_CHANNELS) {
    return;
  }
  if (!(fresh_dac_mask & (1u << (port - FRESH_DAC_FIRST_PORT)))) {
    return;
  }
  fresh_dac_mask &= (uint8_t)~(1u << (port - FRESH_DAC_FIRST_PORT));
  if (fresh_port_mode[port] == FRESH_MODE_DAC) {
    fresh_port_mode[port] = FRESH_MODE_NONE;
  }
  if (fresh_dac_mask == 0) {
    fresh_dac_stop_all();
  } else {
    fresh_dac_update_channel(port, -1);
  }
}

void IJB_dac(int port, int value) {
  if (port < FRESH_DAC_FIRST_PORT ||
      port >= FRESH_DAC_FIRST_PORT + FRESH_DAC_CHANNELS) {
    return; // invalid port: no-op, as with OUT/PWM
  }
  fresh_pio_init();
  if (fresh_port_mode[port] == FRESH_MODE_PIO_PWM) {
    fresh_pio_pwm_stop(port);
  }
  if (value < 0) value = 0;
  if (value > 1023) value = 1023;
  int ch = port - FRESH_DAC_FIRST_PORT;
  fresh_dac_value[ch] = value;
  if (!fresh_dac_running) {
    int dma = dma_claim_unused_channel(false);
    if (dma < 0) {
      return;
    }
    fresh_dac_dma = dma;
    memset(fresh_dac_pattern, 0, sizeof(fresh_dac_pattern));
    fresh_dac_active_buf = 0;
    fresh_dac_mask = 0;
    fresh_dac_start_sm();
    fresh_dac_dma_start(0);
    fresh_dac_running = true;
  }
  // Update the pattern first, then connect the pin to PIO0, so the
  // pin never shows a stale bit from a previous channel state.
  fresh_dac_update_channel(port, value);
  fresh_dac_mask |= (uint8_t)(1u << ch);
  fresh_port_mode[port] = FRESH_MODE_DAC;
  gpio_set_function((uint)fresh_out_pin(port), PIO_FUNCSEL_NUM(pio0, 14));
}

// --- SP tone (PIO0 SM1) ---------------------------------------------------
static bool fresh_sp_running;

static void fresh_sp_stop() {
  if (fresh_sp_running) {
    pio_sm_set_enabled(pio0, 1, false);
    pio_sm_clear_fifos(pio0, 1);
    fresh_sp_running = false;
  }
  fresh_pin_output(FRESH_PIN_SP, 0);
}

// Square wave at freq Hz on SP.  Called from the 60Hz tick via
// sound.h; parameter updates apply at the next period boundary.
static void fresh_sp_set_freq(uint32_t freq) {
  fresh_pio_init();
  if (freq < 20) freq = 20;
  // Half period in 1us counts.  Loop overhead: high phase gains
  // 1 count (mov y,isr), low phase gains 4 (pull/mov/out/mov);
  // the packed loop counts compensate both.
  uint32_t half = 500000u / freq;
  if (half < 8) half = 8;
  if (half > 32767) half = 32767;
  uint32_t packed = (half - 2) | ((half - 5) << 16);
  if (!fresh_sp_running) {
    pio_sm_config cfg = pio_get_default_sm_config();
    sm_config_set_sideset(&cfg, 2, true, false);
    sm_config_set_sideset_pins(&cfg, FRESH_PIN_SP);
    sm_config_set_out_shift(&cfg, true, false, 32);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
    sm_config_set_wrap(&cfg, fresh_sp_offset, fresh_sp_offset + 6);
    sm_config_set_clkdiv(&cfg,
                         (float)clock_get_hz(clk_sys) / 1000000.0f);
    fresh_pin_output(FRESH_PIN_SP, 0);
    pio_sm_init(pio0, 1, fresh_sp_offset, &cfg);
    pio_sm_set_consecutive_pindirs(pio0, 1, FRESH_PIN_SP, 1, true);
    gpio_set_function(FRESH_PIN_SP, PIO_FUNCSEL_NUM(pio0, FRESH_PIN_SP));
    pio_sm_clear_fifos(pio0, 1);
    pio_sm_put(pio0, 1, packed);
    pio_sm_set_enabled(pio0, 1, true);
    fresh_sp_running = true;
  } else {
    if (pio_sm_is_tx_fifo_full(pio0, 1)) {
      pio_sm_clear_fifos(pio0, 1);
    }
    pio_sm_put(pio0, 1, packed);
  }
}

// --- PIO PWM escape -------------------------------------------------------
static void fresh_pio_pwm_stop(int port) {
  int pair = fresh_pwm_pair_of(port);
  if (pair < 0) return;
  PIO pio = fresh_pio_of(fresh_pwm_escape[pair][0]);
  uint sm = (uint)fresh_pwm_escape[pair][1];
  pio_sm_set_enabled(pio, sm, false);
  pio_sm_clear_fifos(pio, sm);
}

static void fresh_pio_pwm_start(int port, int plen, int len) {
  int pair = fresh_pwm_pair_of(port);
  int pio_idx = fresh_pwm_escape[pair][0];
  PIO pio = fresh_pio_of(pio_idx);
  uint sm = (uint)fresh_pwm_escape[pair][1];
  int pin = fresh_out_pin(port);
  uint32_t packed = (uint32_t)(plen - 1) | ((uint32_t)(len - plen - 1) << 16);
  if (fresh_port_mode[port] == FRESH_MODE_PIO_PWM) {
    // Already escaped: queue the new parameters for the next
    // period boundary without disturbing the current waveform.
    if (pio_sm_is_tx_fifo_full(pio, sm)) {
      pio_sm_clear_fifos(pio, sm);
    }
    pio_sm_put(pio, sm, packed);
    return;
  }
  pio_sm_config cfg = pio_get_default_sm_config();
  sm_config_set_sideset(&cfg, 2, true, false);
  sm_config_set_sideset_pins(&cfg, (uint)pin);
  sm_config_set_out_shift(&cfg, true, false, 32);
  sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_TX);
  uint offset = fresh_pwm_offset[pio_idx];
  sm_config_set_wrap(&cfg, offset, offset + 18);
  sm_config_set_clkdiv(&cfg, (float)clock_get_hz(clk_sys) / 5000000.0f);
  fresh_pin_output(pin, 0);
  pio_sm_init(pio, sm, offset, &cfg);
  pio_sm_set_consecutive_pindirs(pio, sm, (uint)pin, 1, true);
  gpio_set_function((uint)pin, PIO_FUNCSEL_NUM(pio, (uint)pin));
  pio_sm_clear_fifos(pio, sm);
  pio_sm_put(pio, sm, packed);
  pio_sm_set_enabled(pio, sm, true);
}

// Release whatever PWM/DAC resource a port holds (OUT/DAC/CLO path).
static void fresh_port_release(int port) {
  if (fresh_port_mode[port] == FRESH_MODE_PIO_PWM) {
    fresh_pio_pwm_stop(port);
  }
  fresh_dac_stop_port(port);
  fresh_port_mode[port] = FRESH_MODE_NONE;
}

void io_init() {
  fresh_pio_init();
  // Stop every hardware PWM slice before resetting pin functions.
  for (uint slice = 0; slice < 12; slice++) {
    pwm_set_enabled(slice, false);
  }
  for (int port = 1; port <= 17; port++) {
    if (fresh_port_mode[port] == FRESH_MODE_PIO_PWM) {
      fresh_pio_pwm_stop(port);
    }
    fresh_port_mode[port] = FRESH_MODE_NONE;
    fresh_port_plen[port] = 0;
    fresh_port_len[port] = 0;
  }
  fresh_dac_stop_all(); // CLO/initialisation: DAC off, pins reset below
  fresh_sp_stop();
  adc_init();
  for (int i = 1; i <= 16; i++) {
    fresh_pin_output(fresh_out_pin(i), 0); // OUT1-16: output 0
    fresh_pin_input_pullup(fresh_in_pin(i)); // IN1-16: input pull-up
  }
  fresh_pin_input_pullup(FRESH_PIN_17);
  fresh_pin_output(FRESH_PIN_LED, 0);
  fresh_pin_input_pullup(FRESH_PIN_BTN);
  fresh_pin_output(FRESH_PIN_WSLED, 0);
  // SP stays low until sound_init()/BEEP drives it via PIO.
  fresh_pin_output(FRESH_PIN_SP, 0);
}

S_INLINE void IJB_led(int st) {
  gpio_put(FRESH_PIN_LED, st != 0);
}

static int fresh_read_in(int port) {
  int pin = fresh_in_pin(port);
  // ANA() may have switched IN1-8 to analog; restore digital pull-up.
  gpio_set_function(pin, GPIO_FUNC_SIO);
  gpio_set_dir(pin, GPIO_IN);
  gpio_pull_up(pin);
  return gpio_get(pin) ? 1 : 0;
}

int IJB_in() {
  int res = 0;
  for (int i = 1; i <= 16; i++) {
    if (fresh_read_in(i)) {
      res |= 1 << (i - 1);
    }
  }
  return (int16)res;
}

S_INLINE int IJB_in_port(int port) {
  if (port >= 1 && port <= 16) {
    return fresh_read_in(port);
  }
  if (port == 17) {
    return gpio_get(FRESH_PIN_17) ? 1 : 0; // actual pad level
  }
  return 0;
}

S_INLINE int analog_get(int ch) {
  if (ch < 1 || ch > 8) {
    return 0;
  }
  int pin = fresh_in_pin(ch); // ADC channel is GP-40 (ANA order
  adc_gpio_init(pin);         // 0,2,4,6,1,3,5,7; column order)
  adc_select_input(fresh_ana_adc_channel(ch));
  return adc_read() >> 2; // 12bit -> 0-1023
}
S_INLINE int IJB_ana(int n) {
  return analog_get(n); // ANA(0)/ANA(9) are not button aliases
}

void IJB_out(int port, int st) {
  if (port == 0) { // bulk OUT1-16; 17 is individual only
    for (int i = 1; i <= 16; i++) {
      fresh_port_release(i);
    }
    for (int i = 1; i <= 16; i++) {
      fresh_pin_output(fresh_out_pin(i), (st >> (i - 1)) & 1);
    }
    return;
  }
  if (port < 1 || port > 17) {
    return;
  }
  fresh_port_release(port);
  int pin = fresh_out_pin(port);
  if (st >= 0) {
    fresh_pin_output(pin, st);
  } else if (st == -1) { // input float (release)
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_disable_pulls(pin);
  } else if (st == -2) { // input pull-up
    fresh_pin_input_pullup(pin);
  }
}

static void fresh_hw_pwm(int port, int plen, int len) {
  int pin = fresh_out_pin(port);
  uint slice = pwm_gpio_to_slice_num(pin);
  uint32_t sysclk = clock_get_hz(clk_sys);
  // Period/plen are in 10us units.  Choose a divider so wrap fits 16bit.
  uint64_t period_cycles = (uint64_t)sysclk * (uint32_t)len / 100000;
  uint64_t plen_cycles = (uint64_t)sysclk * (uint32_t)plen / 100000;
  uint32_t div = (uint32_t)((period_cycles + 65535) / 65536);
  if (div < 1) div = 1;
  if (div > 255) div = 255; // period then saturates at ~111ms at 150MHz
  uint32_t wrap = (uint32_t)(period_cycles / div);
  if (wrap < 1) wrap = 1;
  if (wrap > 65536) wrap = 65536;
  uint32_t level = (uint32_t)(plen_cycles / div);
  if (level > wrap) level = wrap;
  gpio_set_function(pin, GPIO_FUNC_PWM);
  pwm_set_clkdiv(slice, (float)div);
  pwm_set_wrap(slice, wrap - 1);
  pwm_set_gpio_level(pin, level);
  pwm_set_enabled(slice, true);
}

void IJB_pwm(int port, int plen, int len) {
  if (port < 1 || port > 17) {
    return;
  }
  fresh_pio_init();
  if (len <= 0) len = 2000; // default period 20ms
  if (plen < 0) plen = 0;
  if (plen > len) plen = len;
  fresh_dac_stop_port(port);
  if (plen == 0 || plen == len) {
    // Static level: no slice or PIO resource is occupied, so the
    // pair partner keeps full freedom.  A partner that already
    // escaped to PIO stays there (no forced move back).
    if (fresh_port_mode[port] == FRESH_MODE_PIO_PWM) {
      fresh_pio_pwm_stop(port);
    }
    fresh_pin_output(fresh_out_pin(port), plen != 0);
    fresh_port_mode[port] = FRESH_MODE_STATIC_PWM;
    fresh_port_plen[port] = plen;
    fresh_port_len[port] = len;
    return;
  }
  if (fresh_port_mode[port] == FRESH_MODE_PIO_PWM) {
    // Already escaped: stay on PIO and update at the period
    // boundary, even if the conflict has since disappeared.
    fresh_pio_pwm_start(port, plen, len);
  } else {
    int partner = fresh_pwm_partner(port);
    if (partner > 0 && fresh_port_mode[partner] == FRESH_MODE_HW_PWM &&
        fresh_port_len[partner] != len) {
      // Period conflict with the pair partner on the hardware
      // slice: the newly configured side escapes to the pair's
      // reserved PIO SM; the existing waveform is untouched.
      fresh_pio_pwm_start(port, plen, len);
      fresh_port_mode[port] = FRESH_MODE_PIO_PWM;
    } else {
      fresh_hw_pwm(port, plen, len);
      fresh_port_mode[port] = FRESH_MODE_HW_PWM;
    }
  }
  fresh_port_plen[port] = plen;
  fresh_port_len[port] = len;
}

S_INLINE void pwm_off(int port) {
  if (port >= 1 && port <= 17) {
    IJB_out(port, port == 17 ? -2 : 0);
  }
}

int IJB_btn(int n) {
  if (n == 0) {
    return gpio_get(FRESH_PIN_BTN) ? 0 : 1; // active low
  }
  return 0; // key-state polling is not reproduced (spec Rev.0.3)
}

S_INLINE void IJB_clo() {
  _g.psgtone = 0;
  _g.psgmml = NULL;
  _g.psglen = 0;
  io_init();
}

// --- I2C (GP2/GP3 = I2C1) -------------------------------------------------
// param: [addr, buf1, len1, buf2, len2]; writemode=1 means read (I2CR).
// Buffers are virtual addresses and are transferred byte-wise through
// PEEK/POKE so alias windows work.
int i2c0_init() {
  i2c_init(i2c1, 400 * 1000);
  gpio_set_function(FRESH_PIN_I2C_SDA, GPIO_FUNC_I2C);
  gpio_set_function(FRESH_PIN_I2C_SCL, GPIO_FUNC_I2C);
  gpio_pull_up(FRESH_PIN_I2C_SDA);
  gpio_pull_up(FRESH_PIN_I2C_SCL);
  return 0;
}

void i2c0_bps(int n) { // n in kbps; 0 = default 400kHz
  i2c_set_baudrate(i2c1, n > 0 ? (uint)n * 1000 : 400 * 1000);
}

S_INLINE int IJB_i2c(uint8 writemode, uint16* param) {
  int addr = param[0] & 0x7f;
  uint8_t buf[64];
  // write phase (buf1), chunked, repeated-start if a second phase follows
  int len1 = param[2];
  int done = 0;
  while (done < len1) {
    int chunk = len1 - done;
    if (chunk > (int)sizeof(buf)) chunk = sizeof(buf);
    for (int i = 0; i < chunk; i++) {
      buf[i] = (uint8_t)IJB_peek(param[1] + done + i);
    }
    int last = done + chunk >= len1;
    int res = i2c_write_timeout_us(i2c1, addr, buf, chunk,
                                   !(last && param[4] == 0), 1000000);
    if (res != chunk) return 1;
    done += chunk;
  }
  int len2 = param[4];
  if (len2 <= 0) {
    return 0;
  }
  if (!writemode) { // I2CW second write phase
    done = 0;
    while (done < len2) {
      int chunk = len2 - done;
      if (chunk > (int)sizeof(buf)) chunk = sizeof(buf);
      for (int i = 0; i < chunk; i++) {
        buf[i] = (uint8_t)IJB_peek(param[3] + done + i);
      }
      int res = i2c_write_timeout_us(i2c1, addr, buf, chunk, false, 1000000);
      if (res != chunk) return 1;
      done += chunk;
    }
    return 0;
  }
  // I2CR read phase
  done = 0;
  while (done < len2) {
    int chunk = len2 - done;
    if (chunk > (int)sizeof(buf)) chunk = sizeof(buf);
    int res = i2c_read_timeout_us(i2c1, addr, buf, chunk, false, 1000000);
    if (res != chunk) return 1;
    for (int i = 0; i < chunk; i++) {
      IJB_poke(param[3] + done + i, buf[i]);
    }
    done += chunk;
  }
  return 0;
}

#endif

// FreshJam pin assignment (D-plan block layout, decided 2026-12-19).
// OUT ports form two blocks of eight on the right header columns
// (OUT1-8 = GP6-13, OUT9-16/DAC9-16 = GP14-21); IN/ANA ports are
// on the left columns.  Within each block the inner column is
// numbered first, then the outer column.
#ifndef __FRESH_PINS_H__
#define __FRESH_PINS_H__

#define FRESH_PIN_UART0_TX 0   // console (IchigoTTY)
#define FRESH_PIN_UART0_RX 1
#define FRESH_PIN_I2C_SDA 2    // I2C1
#define FRESH_PIN_I2C_SCL 3
#define FRESH_PIN_UART1_TX 4   // external devices
#define FRESH_PIN_UART1_RX 5

// OUT1-4   = GP6,8,10,12    (right inner column, lower block)
// OUT5-8   = GP7,9,11,13    (right outer column, lower block)
// OUT9-12  = GP14,16,18,20  (right inner column, upper block)
// OUT13-16 = GP15,17,19,21  (right outer column, upper block)
// OUT9-16 also serve as DAC9-16 (PIO sigma-delta, RC filter).
// Hardware PWM slices pair up (OUT1,OUT5) (OUT2,OUT6) (OUT3,OUT7)
// (OUT4,OUT8) (OUT9,OUT13) (OUT10,OUT14) (OUT11,OUT15)
// (OUT12,OUT16): each pair is the two channels of one PWM slice.
// The transparent PIO PWM allocator escapes one side of a pair to
// a reserved PIO state machine when the two periods differ, so all
// 17 ports can run independent PWM periods.  The 17 pin GP34 is
// PWM slice 9 channel A, independent of every OUT port.  SP GP22
// is driven by PIO, so BEEP/PLAY do not conflict with PWM 1.
static const int fresh_out_pins[18] = {
  -1,                       // (unused)
  6, 8, 10, 12,             // OUT1-4
  7, 9, 11, 13,             // OUT5-8
  14, 16, 18, 20,           // OUT9-12 / DAC9-12
  15, 17, 19, 21,           // OUT13-16 / DAC13-16
  34,                       // OUT17
};

// Parallel DAC sample bit for each DAC port: the 8-bit sample is
// output on GP14-21, so bit b drives GP(14+b).  This table is the
// single definition of the port-to-bit conversion:
//   b0=GP14/DAC9  b1=GP15/DAC13 b2=GP16/DAC10 b3=GP17/DAC14
//   b4=GP18/DAC11 b5=GP19/DAC15 b6=GP20/DAC12 b7=GP21/DAC16
static const int fresh_dac_bit[17] = {
  -1, -1, -1, -1, -1, -1, -1, -1, -1,  // ports 0-8 (no DAC)
  0, 2, 4, 6,                          // DAC9-12
  1, 3, 5, 7,                          // DAC13-16
};

#define FRESH_PIN_SP 22        // future I2S DATA (shared, BEEP exclusive)
#define FRESH_PIN_BTN 23       // onboard KEY, active low
#define FRESH_PIN_WSLED 24     // WS.LED only; not shared with I2S
#define FRESH_PIN_LED 25       // onboard LED (outside OUT numbering)

// IN1-4 / ANA1-4   = GP40,42,44,46  (left outer column, top to bottom)
// IN5-8 / ANA5-8   = GP41,43,45,47  (left inner column, top to bottom)
// IN9-12           = GP26,28,30,32  (left outer column, top to bottom)
// IN13-16          = GP27,29,31,33  (left inner column, top to bottom)
// IN1-8 are ADC pins (not 5V tolerant).  The ADC channel is GP-40,
// so ANA1-8 map to ADC channels 0,2,4,6,1,3,5,7.
static const int fresh_in_pins[18] = {
  -1,                       // (unused)
  40, 42, 44, 46,           // IN1-4 / ANA1-4
  41, 43, 45, 47,           // IN5-8 / ANA5-8
  26, 28, 30, 32,           // IN9-12
  27, 29, 31, 33,           // IN13-16
  34,                       // IN17
};

#define FRESH_PIN_17 34        // IN17/OUT17 bidirectional (17 x 2)
// Future I2S (not implemented yet): DATA = GP22 (shared with SP, BEEP
// exclusive), BCK = GP35, LRCK = GP36.  WSLED (GP24) stays dedicated.
// Future SPI reserve: GP37-39 (3 pins; RX/SCK/TX).  CS is expected to
// borrow a GPIO such as an OUT pin or the 17 pin.
#define FRESH_PIN_I2S_DATA FRESH_PIN_SP
#define FRESH_PIN_I2S_BCK 35
#define FRESH_PIN_I2S_LRCK 36

static inline int fresh_out_pin(int port) { // 1-17
  return fresh_out_pins[port];
}
static inline int fresh_in_pin(int port) { // 1-17
  return fresh_in_pins[port];
}
// ADC channel for ANA1-8 (0,2,4,6,1,3,5,7 in ANA order).
static inline int fresh_ana_adc_channel(int port) { // 1-8
  return fresh_in_pins[port] - 40;
}

#endif

// FreshJam console / UART HAL.
//
// Console = USB CDC + UART0 (115200 fixed), output mirrored to both,
// input merged from both (spec Rev.0.3).  The console always receives the
// IchigoJam "UART mode 2" stream (text + screen control codes) so that
// IJUtilMon / IJMonitor / IchigoTTY can reproduce the 32x24 screen.
// UART1 is the external-device port controlled by the UART/BPS commands
// and is off at startup.
#ifndef __KEYBOARD_H__
#define __KEYBOARD_H__

#define KEY_BUF_LEN (SIZE_RAM_KEYBUF - 2)

struct keyflg_def key_flg;
uint8 displaymode;
char* keybuf = (char*)RAM_KEYBUF + 1; // [len][chars...]

int fresh_ctrl_suppress = 0;
static int fresh_skip_lf = 0;

S_INLINE uint key_getKeyboardID() { return 0; }
S_INLINE void key_init() {}
S_INLINE void key_send_reset() {}
S_INLINE void key_enable(uint8 b) { (void)b; }
INLINE int key_btn(int n) { (void)n; return 0; }

void key_pushc(char c) {
  if ((uint8)*keybuf < KEY_BUF_LEN) {
    (*keybuf)++;
    keybuf[(uint8)*keybuf] = c;
  }
}
void key_clearKey() { *keybuf = 0; }

// --- output -------------------------------------------------------------

static void fresh_cdc_putc(char c) {
  if (!tud_cdc_connected()) {
    return;
  }
  uint32_t start = time_us_32();
  while (tud_cdc_write_available() == 0) {
    tud_task();
    if (!tud_cdc_connected() || time_us_32() - start > 50000) {
      return; // drop rather than hang on a dead terminal
    }
  }
  tud_cdc_write_char(c);
  if (c == '\n') {
    tud_cdc_write_flush();
  }
}

static void console_putc(char c) {
  uart_putc_raw(uart0, c);
  fresh_cdc_putc(c);
}

// UART1 output (external device), honoring UART command tx mode:
// mode&3: 1=text, 2=text+control codes, 3=text with CRLF; +4 echo, +8 no screen.
S_INLINE void fresh_uart1_putc(char c) {
  if ((_g.uartmode_txd & 3) == 3 && c == '\n') {
    uart_putc_raw(uart1, '\r');
  }
  uart_putc_raw(uart1, c);
}

// Screen control codes (CLS / LOCATE / SCROLL): always to the console,
// and to UART1 only in tx mode 2.
S_INLINE void fresh_ctrl_putc(char c) {
  if (fresh_ctrl_suppress) {
    return;
  }
  console_putc(c);
  if ((_g.uartmode_txd & 3) == 2) {
    uart_putc_raw(uart1, c);
  }
}

void put_chr(char c) {
  if (_g.uartmode_txd & 3) {
    fresh_uart1_putc(c);
  }
  if (!(_g.uartmode_txd & 8)) {
    console_putc(c);
    screen_putc(c);
  }
}

// --- input --------------------------------------------------------------

static void fresh_rx_char(int c, int from_uart1) {
  if (c == '\r') {
    fresh_skip_lf = 1;
    c = '\n';
  } else if (c == '\n' && fresh_skip_lf) {
    fresh_skip_lf = 0;
    return;
  } else {
    fresh_skip_lf = 0;
  }
  if (c == 27 || c == 3) { // ESC / Ctrl-C stops execution
    if (!(from_uart1 && (_g.uartmode_rxd & 2))) {
      _g.key_flg_esc = 1;
    }
    c = 27;
  }
  key_pushc((char)c);
}

static void fresh_poll_input() {
  tud_task();
  while (tud_cdc_available()) {
    int c = tud_cdc_read_char();
    if (c < 0) break;
    fresh_rx_char(c, 0);
  }
  while (uart_is_readable(uart0)) {
    fresh_rx_char(uart_getc(uart0), 0);
  }
  while (uart_is_readable(uart1)) {
    int c = uart_getc(uart1);
    if (_g.uartmode_rxd & 1) {
      fresh_rx_char(c, 1);
    } // else discard so stale bytes do not inject later
  }
}

int key_getKey() {
  fresh_poll_input();
  if (!*keybuf) {
    return -1;
  }
  int res = (uint8)keybuf[1];
  (*keybuf)--;
  for (uint8 i = 0; i < (uint8)*keybuf; i++) {
    keybuf[i + 1] = keybuf[i + 2];
  }
  return res;
}

INLINE int stopExecute() {
  // Called per statement during RUN; throttle USB polling.
  static uint32_t last_poll = 0;
  uint32_t now = time_us_32();
  if (now - last_poll >= 200) {
    last_poll = now;
    fresh_poll_input();
  }
  return _g.key_flg_esc;
}

// --- UART command / BPS ---------------------------------------------------

S_INLINE void fresh_uart_mode_init() {
  _g.uartmode_txd = 0; // UART1 off at startup (spec Rev.0.3)
  _g.uartmode_rxd = 0;
}

INLINE void IJB_uart(int16 txd, int16 rxd) {
  _g.uartmode_txd = (uint8)txd;
  _g.uartmode_rxd = (uint8)rxd;
}

void uart_bps(int n) { // UART1 only; console stays 115200
  if (n == 0) {
    n = 115200;
  } else if (n == -1) {
    n = 57600;
  } else if (n == -2) {
    n = 38400;
  } else if (n <= -100) {
    n *= -100;
  }
  if (n > 0) {
    uart_set_baudrate(uart1, (uint)n);
  }
}

#endif // __KEYBOARD_H__

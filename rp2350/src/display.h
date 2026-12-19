// Headless display: virtual VRAM 32x24 only, no video output.
#ifndef __DISPLAY_H__
#define __DISPLAY_H__
static void fresh_poll_input(); // keyboard.h

void video_on() {
  SCREEN_W = 32;
  SCREEN_H = 24;
}
INLINE void video_off(int clkdiv) { (void)clkdiv; }
INLINE int video_active() { return 0; }
INLINE void IJB_lcd(uint mode) { (void)mode; }

// Wait n frames (60fps).  Also keeps USB/input serviced while waiting.
INLINE void video_waitSync(uint n) {
  uint32_t start = time_us_32();
  uint32_t wait_us = n * 16667;
  while (time_us_32() - start < wait_us) {
    fresh_poll_input();
  }
}

#endif

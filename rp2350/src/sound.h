// BEEP/PLAY output on SP (GP22) as a PIO square wave (PIO0 SM1,
// see ichigojam-io.h), so sound no longer conflicts with PWM 1.
// Tone values follow the IchigoJam PSG model: psg_tick() runs at
// 60Hz with psgratio=1, and frequency = 60*261/2/psgtone (as in
// IchigoJam P).  SP shares GP22 with the future I2S DATA pin, so
// BEEP/PLAY and I2S are mutually exclusive.
#ifndef __SOUND_H__
#define __SOUND_H__

static uint16_t fresh_prev_tone = 0;

static void sound_init() {
  _g.psgratio = 1;
  fresh_prev_tone = 0;
  fresh_sp_stop(); // SP low until the first tone
}

static void sound_switch(int on) {
  if (!on) {
    fresh_sp_stop();
    fresh_prev_tone = 0;
  }
}

// Called from the 60Hz timer after psg_tick().
static void sound_set_tone() {
  if (fresh_prev_tone == _g.psgtone) {
    return;
  }
  fresh_prev_tone = _g.psgtone;
  if (_g.psgtone) {
    uint32_t freq = 60 * 261 / 2 / _g.psgtone;
    fresh_sp_set_freq(freq);
  } else {
    fresh_sp_stop();
  }
}

S_INLINE void sound_tick() {}
void sound_on() {}
void sound_off() { sound_switch(0); }

#endif

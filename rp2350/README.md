# FreshJam RP2350B

Headless IchigoJam BASIC for the WeAct RP2350B Core Board.
Specification: `../docs/specification.md`.
Based on IchigoJam BASIC (MIT, see `../LICENSE`) and the
Phase 1 PC console prototype.

## Build

Requires Pico SDK 2.x (RP2350 support), Arm GCC (`arm-none-eabi-gcc`),
CMake and Make.

```sh
cmake -S . -B build \
  -DPICO_SDK_PATH=/path/to/pico-sdk \
  -DPICO_TOOLCHAIN_PATH=/path/to/arm-none-eabi-toolchain
cmake --build build
```

Output: `build/FreshJam-rp2350.uf2`. Write it in BOOTSEL mode.

Verified build environment (2026-12-19): Pico SDK 2.2.1 and Arm GCC
14.3.0 bundled with Arduino-Pico 5.5.0, CMake 3.28.3, board
`weact_studio_rp2350b_core`, platform `rp2350-arm-s`.
Note: if picotool is not installed, the first cmake configure
downloads it automatically, so a network connection is required.

## Console

- USB CDC and UART0 (GP0/GP1, 115200) are both consoles: output is
  mirrored, input is merged.  `RESET` is a software reset: it restarts
  only the interpreter (title redisplay, I/O and whole virtual RAM
  including the #7800-#7FFF machine-code area reinitialised, @ARUN
  re-checked) while the CDC connection stays alive.  `SLEEP` still
  reboots the whole board via watchdog.
- The console stream includes IchigoJam screen control codes, so
  IJUtilMon / IJMonitor / IchigoTTY can reproduce the 32x24 screen.
  Typed input is not echoed back to the console (as in IchigoJam P
  UART mode 2); the monitor renders the typed line locally.  With a
  plain terminal, enable local echo in the terminal instead.
- UART1 (GP4/GP5) is the external-device port for the `UART`/`BPS`
  commands and is off at startup.

## Pins

Pin numbering uses blocks of eight: OUT1-4 = GP6,8,10,12 and
OUT5-8 = GP7,9,11,13 (right lower block GP6-13), OUT9-12 =
GP14,16,18,20 and OUT13-16 = GP15,17,19,21 (right upper block
GP14-21), IN1-4/ANA1-4 = GP40,42,44,46, IN5-8/ANA5-8 =
GP41,43,45,47, IN9-12 = GP26,28,30,32, IN13-16 = GP27,29,31,33
(left columns), IN17/OUT17 = GP34, SP = GP22, BTN = GP23,
WSLED = GP24, LED = GP25, I2C = GP2/GP3, UART0 = GP0/GP1,
UART1 = GP4/GP5.  Hardware PWM slices pair (OUT1,OUT5) (OUT2,OUT6)
(OUT3,OUT7) (OUT4,OUT8) (OUT9,OUT13) (OUT10,OUT14) (OUT11,OUT15)
(OUT12,OUT16); when a pair is given different periods, the later
side escapes transparently to a reserved PIO state machine, so all
17 ports run independent PWM periods.  SP is PIO-driven and does
not conflict with PWM 1.  ANA1-8 use ADC channels 0,2,4,6,1,3,5,7
(channel = GP-40).
Future I2S (not implemented): DATA = GP22 (shared with SP, BEEP
exclusive), BCK = GP35, LRCK = GP36; WSLED (GP24) stays dedicated.
Future SPI reserve: GP37-39 (CS borrows a GPIO such as OUT/17).

## DAC9-16

`DAC port,value` for ports 9-16 (GP14-21 block), value 0-1023 (clamped),
mirroring ANA1-8 and including R-compatible DAC 9/10.  All eight
channels are 1-bit sigma-delta streams packed into 8-bit samples
and output in parallel by one PIO0 state machine at 12MHz, fed by
an endless DMA ring; steady-state waveform generation needs no CPU
work.  An external RC low-pass filter is
required; 4.7kohm + 0.1uF (fc about 339Hz) is a good default.
OUT/PWM on the same pin stops that DAC channel (last command wins);
bulk OUT and CLO stop all DAC channels.  Invalid ports are a no-op.

## Storage

SAVE/LOAD 0-63 in QSPI flash (internal LIST format, CRC32 checked).
The top 4MiB of flash is reserved; each slot is 20KiB
(4KiB header sector + 16KiB data).

## Tests

```sh
python3 tests/check_uf2.py   # UF2 structure, slot layout, pin collisions
python3 tests/run_pin_tests.py  # block pin map table
python3 tests/run_dac_tests.py  # DAC sigma-delta/parse host simulation
```

Phase 1 host tests live in `../pc/` (`cd ../pc/console && make test`, 21 checks).

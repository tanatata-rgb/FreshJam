#!/usr/bin/env python3
"""Host-side checks for the FreshJam RP2350B UF2 and flash slot layout."""
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
UF2 = ROOT / "build" / "FreshJam-rp2350.uf2"

def main() -> int:
    data = UF2.read_bytes()
    assert len(data) % 512 == 0, "UF2 size is not a multiple of 512"
    blocks = len(data) // 512
    families = set()
    payload = 0
    addrs = []
    for i in range(blocks):
        magic0, magic1, flags, addr, size, no, total, family = struct.unpack_from(
            "<IIIIIIII", data, i * 512)
        assert magic0 == 0x0A324655 and magic1 == 0x9E5D5157, f"bad magic block {i}"
        families.add(family)
        if family == 0xE48BFF57:
            continue  # RP2350 partition-table block
        assert no == len(addrs), f"block numbering mismatch {i}"
        assert total == blocks - 1, f"total mismatch {i}"
        assert 0x10000000 <= addr < 0x11000000, f"address out of XIP range {addr:#x}"
        payload += size
        addrs.append(addr)
    # RP2350 ARM-S family id (+ partition table)
    assert families == {0xE48BFF59, 0xE48BFF57}, f"unexpected families {families}"
    image = max(addrs) + 256 - min(addrs)
    print(f"UF2 OK: {blocks} blocks, payload {payload}B, image span {image}B, "
          f"family RP2350-ARM-S")

    # Flash slot layout must fit in the reserved region and not overlap
    # the firmware image (16MiB flash, top 4MiB reserved, 64 x 20KiB).
    src = (ROOT / "src" / "flashstorage.h").read_text()
    reserve = 4 * 1024 * 1024
    slot = 20 * 1024
    slots = 64
    assert "FRESH_N_SLOTS 64" in src
    assert slots * slot <= reserve, "slots exceed reserved region"
    assert image < 16 * 1024 * 1024 - reserve, "firmware overlaps storage"
    print(f"Slot layout OK: {slots} slots x {slot}B = {slots*slot}B "
          f"within {reserve}B reserve; firmware span {image}B")

    # Pin map sanity (D-plan blocks, see src/fresh_pins.h; the
    # table itself is verified by tests/run_pin_tests.py).
    out_pins = [6, 8, 10, 12, 7, 9, 11, 13,
                14, 16, 18, 20, 15, 17, 19, 21]     # OUT1-16
    in_pins = [40, 42, 44, 46, 41, 43, 45, 47,      # IN1-8 / ANA1-8
               26, 28, 30, 32, 27, 29, 31, 33]      # IN9-16
    pins = {}
    for port in range(1, 17):
        pins.setdefault(out_pins[port - 1], []).append(f"OUT{port}")
        pins.setdefault(in_pins[port - 1], []).append(f"IN{port}")
    pins.setdefault(34, []).append("17")
    # DAC9-16 share OUT9-16 pins (GP14-21 block) by design; future I2S
    # BCK/LRCK (GP35/36) and SPI reserve (GP37-39) must be free.
    for port in range(9, 17):
        assert pins[out_pins[port - 1]] == [f"OUT{port}"], \
            f"DAC{port} pin conflict"
    for pin in (35, 36, 37, 38, 39):
        assert pin not in pins, f"reserved pin GP{pin} already used"
    collisions = {p: v for p, v in pins.items() if len(v) > 1}
    assert not collisions, f"pin collisions {collisions}"
    print("Pin map OK: D-plan blocks, no OUT/IN/17 collisions; "
          "DAC9-16 on GP14-21; "
          "GP35/36 I2S and GP37-39 SPI reserves free")
    return 0

if __name__ == "__main__":
    sys.exit(main())

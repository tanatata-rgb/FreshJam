#!/usr/bin/env python3
"""Compile and run the DAC host simulation tests; also verify the
exact boot title strings in src/config.h."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent

TITLE_LINES = [
    "FreshJam BASIC ",
    " RP2350b",
    "forked by TANAENG",
    "OUT16 IN16 DAC8 ANA8  (+17)",
    "PROG16KB / ARRAY5120 / FILES64",
]


def main() -> int:
    config = (ROOT / "src" / "config.h").read_text()
    for line in TITLE_LINES:
        assert line in config, f"title fragment missing: {line!r}"
    print("Title strings OK (exact spelling/spacing)")

    with tempfile.TemporaryDirectory() as td:
        exe = pathlib.Path(td) / "test_dac"
        subprocess.run(
            ["cc", "-O2", "-Wall", "-Wextra", "-I", str(ROOT / "src"),
             str(ROOT / "tests" / "test_dac.c"), "-lm", "-o", str(exe)],
            check=True,
        )
        subprocess.run([str(exe)], check=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())

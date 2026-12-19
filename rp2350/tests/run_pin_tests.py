#!/usr/bin/env python3
"""Compile and run the column-order pin map host tests."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent


def main() -> int:
    with tempfile.TemporaryDirectory() as td:
        exe = pathlib.Path(td) / "test_pins"
        subprocess.run(
            ["cc", "-O2", "-Wall", "-Wextra", "-I", str(ROOT / "src"),
             str(ROOT / "tests" / "test_pins.c"), "-o", str(exe)],
            check=True,
        )
        subprocess.run([str(exe)], check=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())

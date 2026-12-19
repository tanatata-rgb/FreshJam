#!/usr/bin/env python3
"""FreshJam Phase 1 PC-console regression tests."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / "console" / "FreshJam"
passed = 0

def run(script, cwd=None):
    proc = subprocess.run(
        [str(EXE)], input=script, text=True, capture_output=True,
        timeout=10, cwd=cwd,
    )
    if proc.returncode != 0:
        raise AssertionError(f"exit={proc.returncode}\nstdout={proc.stdout}\nstderr={proc.stderr}")
    if proc.stderr:
        raise AssertionError(f"stderr={proc.stderr}\nstdout={proc.stdout}")
    return proc.stdout

def check(name, script, expected_lines=(), forbidden=(), cwd=None):
    global passed
    out = run(script, cwd=cwd)
    lines = out.splitlines()
    for expected in expected_lines:
        if expected not in lines:
            raise AssertionError(f"{name}: missing line {expected!r}\n{out}")
    for bad in forbidden:
        if bad in out:
            raise AssertionError(f"{name}: forbidden {bad!r}\n{out}")
    passed += 1
    print(f"PASS {name}")
    return out

def main():
    if not EXE.exists():
        print(f"executable not found: {EXE}", file=sys.stderr)
        return 2

    check("legacy array, A-Z, VRAM", """
[0]=111:[101]=222:A=33:Z=44
?[0],[101],A,Z
POKE #900,65
?PEEK(#900),SCR(0,0)
""", ["111 222 33 44", "65 65"])

    check("17 banks and expression indices", """
[0,1023]=1234:[16,255]=-5678:[1,0]=77
?[0,1023],[16,255],[1,0]
B=16:I=250:?[B,I+5]
[2,[1,0]]=88:?[2,77]
LET [3,0],10,20,30:?[3,0],[3,1],[3,2]
""", ["1234 -5678 77", "-5678", "88", "10 20 30"])

    for expr in ("[0,1024]", "[1,256]", "[17,0]", "[-1,0]", "[0,-1]", "[1024]"):
        check(f"range error {expr}", f"?{expr}\n", ["Index out of range"])
    check("LET bank boundary error", "LET [1,255],1,2\n", ["Index out of range"])

    check("VAR/VAR2 aliases both directions", """
[0]=4660:[101]=222:[102]=333:[357]=444:A=55:Z=66
?PEEK(#800),PEEK(#801),PEEK(#8CA),PEEK(#8CB)
?PEEK(#8CC),PEEK(#8FE)
?PEEK(#C00),PEEK(#C01),PEEK(#DFE),PEEK(#DFF)
POKE #800,90,0:POKE #8CC,91,0:POKE #C02,92,0:POKE #DFF,0
?[0],A,[103],[357]
""", ["52 18 222 0", "55 66", "77 1 188 1", "90 91 92 188"])

    check("array body physical addresses", """
[0,1023]=4660:[1,0]=77:[16,255]=-5678
?PEEK(#57FE),PEEK(#57FF),PEEK(#5800)
?PEEK(#77FE),PEEK(#77FF)
POKE #57FE,90,0:POKE #77FE,91,0
?[0,1023],[16,255]
""", ["52 18 77", "210 233", "90 91"])

    check("COPY across alias and bank boundaries", """
[101]=4660:A=22:B=33
COPY #C00,#8CA,8
?[102],[103],[104]
[0,1023]=111:[0,1022]=222
COPY #5800,#57FC,8
?[1,0],[1,1]
POKE #57F0,1,2,3,4,5,6,7,8
POKE #57F8,9,10,11,12,13,14,15,16
COPY #D00,#57F0,32
?PEEK(#D00),PEEK(#D0F),PEEK(#DFF),PEEK(#E00)
""", ["4660 22 33", "222 111", "1 16 0 0"])

    # Existing COPY semantics are intentionally preserved in Phase 1:
    # positive length copies forward byte-by-byte; negative length starts
    # at the given endpoints and moves backward byte-by-byte.
    check("COPY existing overlap semantics", """
POKE #7800,1,2,3,4
COPY #7801,#7800,3
?PEEK(#7800),PEEK(#7801),PEEK(#7802),PEEK(#7803)
POKE #7800,1,2,3,4
COPY #7803,#7802,-3
?PEEK(#7800),PEEK(#7801),PEEK(#7802),PEEK(#7803)
""", ["1 1 1 1", "1 1 2 3"])

    check("string reads across alias boundary", """
POKE #8CB,65,66,67,0
?LEN(#8CB)
?STR$(#8CB,3)
POKE #8CB,67,0
PLAY #8CB
""", ["3", "ABC"], forbidden=["error", "Error"])

    check("CLV clears every bank and A-Z", """
[0]=1:[0,1023]=2:[16,255]=3:A=4:Z=5
CLV
?[0],[0,1023],[16,255],A,Z
""", ["0 0 0 0 0"])

    check("normal program, FOR array, GOSUB, INPUT", """
10 FOR I=0 TO 3
20 [3,I]=I*I
30 NEXT
40 GOSUB 100
50 ?[3,0],[3,1],[3,2],[3,3],A
60 INPUT [1,2]
70 ?[1,2]
80 END
100 A=99:RETURN
RUN
123
""", ["0 1 4 9 99", "123"])

    check("virtual I/O and port 17 transitions", """
?IN(),IN(1),IN(17),ANA(1),BTN()
OUT 17,1:?IN(17)
OUT 17,0:?IN(17)
OUT 17,-1:?IN(17)
OUT 17,-2:?IN(17)
PWM 17,1000:?IN(17)
OUT 17,0:?IN(17)
CLO:?IN(),IN(17)
OUT 65535:OUT 1,0:PWM 2,500,1000:PWM 3,5,10:PWM 4,150
LED 1:LED 0:WS.LED 1
?ANA(0),ANA(8),ANA(9),ANA(-1)
""", ["-1 1 1 0 0", "1", "0", "-1 1", "0 0 0 0"],
      forbidden=["error", "Error"])

    out = check("HELP memory map", "HELP\n", [], forbidden=["#C00 LIST"])
    for text in ("#800 VAR", "#900 VRAM", "#C00 VAR2", "#E00 LIST", "#5000 ARRAY"):
        if text not in out:
            raise AssertionError(f"HELP missing {text!r}\n{out}")

    check("FREE initial value", "?FREE()\n", ["16384"])

    # Direct line entry beyond the old 1KiB LIST size.
    script = "".join(f"{10+i*10} REM 0123456789\n" for i in range(100))
    script += "?FREE()\nRUN\n"
    out = check("direct entry over 1KiB", script, [], forbidden=["error", "Error"])
    free_values = [int(x) for x in out.splitlines() if x.isdigit()]
    if not free_values or not (14000 < free_values[-1] < 15384):
        raise AssertionError(f"unexpected FREE values {free_values}\n{out}")

    # Existing console SAVE/LOAD file layout, used only as a test vehicle;
    # the final FreshJam SAVE/LOAD format remains undecided.
    def record(number, text):
        body = text.encode()
        stored = len(body) + (len(body) & 1)
        payload = body + b"\0"
        payload += b"\0" * ((stored + 1) - len(payload))
        return struct.pack("<hB", number, stored) + payload

    records = []
    number = 10
    for length in [254] * 13 + [246] + [224] * 56:
        records.append(record(number, "REM " + "X" * (length - 4)))
        number += 10
    records.append(record(number, "?FREE()"))
    data = b"".join(records)
    if len(data) != 16384:
        raise AssertionError(f"generated LIST is {len(data)} bytes")
    with tempfile.TemporaryDirectory() as td:
        Path(td, "0.bin").write_bytes(data)
        check("exact 16KiB LIST LOAD/RUN/FREE/SAVE",
              "LOAD 0\n?FREE()\nRUN\nSAVE 1\n",
              ["Loaded 16384byte", "0", "Saved 16384byte"], cwd=td)
        if Path(td, "1.bin").read_bytes() != data:
            raise AssertionError("SAVE of exact 16KiB LIST differs from LOAD data")

    print(f"ALL PASS ({passed} checks)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

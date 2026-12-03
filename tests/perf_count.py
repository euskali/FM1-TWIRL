#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 euskali
"""What Twirl's sound costs, counted where the computer's own counter is not to be had (a virtual machine):

    sh tests/run_host.sh && python3 tests/perf_count.py tests/scripts/perf-pipes.txt [more scripts]

Runs the host build (build/host/twirl) under valgrind's callgrind, once on the script and once on the same script
with no key pressed, and prints the instructions a sample of each and of the difference: what the held voices cost.
Dinghy's yardstick, in the same instructions (this computer's, not the FM-1's): engines of about 1000 to 1500 a
sample fit the FM-1's audio interrupt (tests/host.c). Needs valgrind."""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HOST = ROOT / "build" / "host"


def count(script):              # -> (instructions in all, frames of sound)
    out = HOST / "perf"
    r = subprocess.run(["valgrind", "--tool=callgrind", "--callgrind-out-file=%s" % (HOST / "perf.callgrind"),
                        str(HOST / "twirl"), str(out), str(script)], capture_output=True, text=True)
    ir = re.search(r"Collected\s*:\s*(\d+)", r.stderr)
    fr = re.search(r"\((\d+) frames\)", r.stdout)
    if not ir or not fr:
        raise SystemExit("valgrind did not count %s:\n%s" % (script, r.stderr[-600:]))
    return int(ir.group(1)), int(fr.group(1))


def main():
    for name in sys.argv[1:]:
        lines = Path(name).read_text().splitlines()
        quiet = HOST / "perf-quiet.txt"
        quiet.write_text("\n".join(l for l in lines if " keys " not in l) + "\n")
        a, fa = count(Path(name))
        b, fb = count(quiet)
        print("perf   %s: %d instructions / sample with the keys held, %d with none (the whole program, screen and all): "
              "the voices cost %d (valgrind; Dinghy's yardstick: ~1000-1500 fit)" % (Path(name).stem, a // fa, b // fb, a // fa - b // fb))


main()

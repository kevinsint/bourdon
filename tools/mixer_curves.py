#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kevin Sint
"""Print app/mixer.h's two tables of the SQUARE curve (T-032 part 1; Kevin, 2026-12-22, his D6 "SQUARE", D7 "Sends and LEVEL"):
    python3 tools/mixer_curves.py            (from the repo's root; it reads drone_fader_q8 in app/drone.h)
mixer_level_q8: for each knob place p (0 .. 127) the engine's fader place, in 1/256 of a place, whose gain (drone_between on drone_fader_q8, the
engine's own) is nearest to (p / 127)^2 of 0 dB: p * p * 256 / 127 of the 127 * 256 that is 0 dB. Below place 1 the engine's gain goes in a
straight line to 0, so a knob place there has a gain too, never a silence. mixer_square_db: 40 * log10(127 / p), rounded, the dB that the screen
says (0 at p = 0, which says OFF). tests/panel_test.c checks both against these laws."""
import math, re, sys


def fader_table(source):
    found = re.search(r"drone_fader_q8\[128\] = \{([^}]*)\}", source)
    if not found:
        sys.exit("drone_fader_q8 not found in app/drone.h")
    table = [int(n) for n in found.group(1).replace("\n", " ").split(",") if n.strip()]
    if len(table) != 128:
        sys.exit(f"drone_fader_q8 has {len(table)} values, not 128")
    return table


def between(table, q8):
    """drone_between: the table at a place in 1/256, in a straight line between two places (C's >> 8 of a value that is never negative here)."""
    at = q8 >> 8
    low, high = table[at], table[at + 1 if at < 127 else 127]
    return low + (((high - low) * (q8 & 255)) >> 8)


def level_q8(table, p):
    """the nearest fader place in 1/256 to the gain p * p * 256 / 127 (all of it in 127ths, so the test is exact); a tie: the lower one."""
    best, best_off = 0, None
    for q8 in range(127 * 256 + 1):
        off = abs(between(table, q8) * 127 - p * p * 256)
        if best_off is None or off < best_off:
            best, best_off = q8, off
    return best


def rows(values, per_row):
    return ",\n".join("    " + ", ".join(str(v) for v in values[n:n + per_row]) for n in range(0, len(values), per_row))


def main():
    with open("app/drone.h") as source:
        table = fader_table(source.read())
    levels = [level_q8(table, p) for p in range(128)]
    dbs = [0] + [int(math.floor(40 * math.log10(127 / p) + 0.5)) for p in range(1, 128)]
    print("static const uint16_t mixer_level_q8[128] = {\n" + rows(levels, 16) + ",\n};")
    print("static const uint8_t mixer_square_db[128] = {\n" + rows(dbs, 32) + ",\n};")


if __name__ == "__main__":
    main()

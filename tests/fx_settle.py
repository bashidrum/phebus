#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The effect buses' tails-settle rounding (firmware/src/fx.c fx_buses_run, 29 Nov 2026) applied to an older tree's fx.c, so
the reference renders of tests/mx11_ref.sh and tests/dfx_ref.sh (an older firmware's own audio of old projects) keep checking
what they are for, the projects loading as they did, with today's buses.  python3 tests/fx_settle.py path/to/fx.c"""
import sys

HELPERS = """static inline int32_t mulq15z(int32_t a, int32_t b)
{
    int32_t p = a * b;
    return p >= 0 ? p >> 15 : -((-p) >> 15);
}
static inline int32_t lp_step(int32_t d, int32_t k)
{
    int32_t p = d * k;
    return p >= 0 ? (p + 32767) >> 15 : -((-p + 32767) >> 15);
}
"""
REPS = [
    ("fx.dly_lp += mulq15(x - fx.dly_lp, col);", "fx.dly_lp += lp_step(x - fx.dly_lp, col);"),
    ("+ mulq15(fx.dly_lp, fb), -32768, 32767);", "+ mulq15z(fx.dly_lp, fb), -32768, 32767);"),
    ("v = a + (b >> 1);", "v = a + HALF0(b);"),
    ("a = b - (v >> 1);", "a = b - HALF0(v);"),
]
for k, (a, b) in enumerate((("s0 + s1", "0"), ("d0 + d1", "1"), ("s0 - s1", "2"), ("d0 - d1", "3"))):
    REPS.append((f"fx.line_lp[{b}] += mulq15((({a}) >> 1) - fx.line_lp[{b}], lpk);",
                 f"fx.line_lp[{b}] += lp_step(HALF0({a}) - fx.line_lp[{b}], lpk);"))
    REPS.append((f"clamp(mulq15(fx.line_lp[{b}], g)", f"clamp(mulq15z(fx.line_lp[{b}], g)"))

p = sys.argv[1]
s = open(p).read()
if "lp_step(" not in s:
    for a, b in REPS:
        if s.count(a) != 1:
            sys.exit(f"fx_settle: '{a}' found {s.count(a)} times in {p}")
        s = s.replace(a, b)
    anchor = "static void fx_buses("
    s = s.replace(anchor, HELPERS + anchor, 1)
    open(p, "w").write(s)

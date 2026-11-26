#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Build Felucca: the app, the update loader and an installable .fwsc package.

  tools/build.py [--release X.Y[-suffix]]

Outputs in build/: felucca.bin (app), loader/ota.bin (update loader),
felucca.fwsc (package). See BUILDING.md for the toolchain and the SDK.

The JieLi toolchain is Linux x86-64 only. JIELI_TOOLCHAIN points at it; on
macOS (or with JIELI_DOCKER=1) each tool runs in a linux/amd64 container.
"""
import argparse
import hashlib
import os
import platform
import re
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
FW = SRC / "firmware"
OUT = SRC / "build"
GEN = OUT / "gen"
LDR = OUT / "loader"
sys.path.insert(0, str(SRC / "tools"))
import fm1pkg_make  # noqa: E402
import lz4blk  # noqa: E402

APP_XIP = 0x02000120                # app.bin offset 0 in the XIP map; the SPL jumps here
APP_SLOT = fm1pkg_make.APP_SLOT
LOADER_LOAD = 0x01C0A800
LOADER_NAME = b"usb_hid_ota.bin"    # the file name the SPL looks for
DOCKER_IMAGE = os.environ.get("JIELI_DOCKER_IMAGE", "debian:bookworm-slim")
CFLAGS = ["-Os", "-ffunction-sections", "-fno-builtin", "-Wall", "-Wno-unused-function"]
# (PHEBUS wave 4) the device's one limit on "every Type on every track": tracks 1 and 2's engine arenas (firmware/src/
# engines.c PHEBUS_ARENA_T12), so the pool keeps its 8 KiB spare. At 9152 B every engine fits whole there, but four of
# Plaits' models (6-OP A / B / C, STRING, SPEECH, PARTICLE: 11 to 16.6 KB, one voice) only on track 3, whose arena is
# full size (the OSC page says NOT ON THIS TRACK). The host tests and the simulator have no limit. PHEBUS_ARENA_T12=0:
# full size here too (the pool then lacks 14.8 KB: tools/build.py refuses it). Ben's choice, see DECISIONS.md, wave 4
_arena_t12 = os.environ.get("PHEBUS_ARENA_T12", "9152")
ARENA_FLAGS = ["-DPHEBUS_ARENA_T12=%s" % _arena_t12] if _arena_t12 != "0" else []   # (the app's build only: build_app)
for _k in ("KARMA_CPU1_HEX", "KARMA_CPU1_FX", "KARMA_T5_RAM", "KARMA_FX_WAIT", "KARMA_BAL_MEAS"):              # (3.1.3 test builds: 0 = that work on CPU0, as 3.1.2)
    if os.environ.get(_k):
        CFLAGS.append("-D%s=%s" % (_k, os.environ[_k]))
# the AC79's single-precision FPU (the SDK's own flags, as X0X builds): ACID (eng_acid.c) and ACID GEN compute in
# float. It works on the general registers, so the audio interrupt saves nothing more; doubles stay in software
FPU = ["-mcpu=r3", "-mfprev1", "-ffp-contract=off"]
LINE = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")

# SDK files of AC79NN_SDK_V1.2.1_2023-12-13 (the tested version)
SDK_SHA256 = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}

PRODUCT = "FM-1_926"                # package identity: KARMA's own on the Firmware Hub (2026-10-30; was Felucca's 900)
VERSION = None                      # FELUCCA_VERSION for release builds (default: firmware/src/ui.c)


def toolchain():
    tc = os.environ.get("JIELI_TOOLCHAIN")
    if not tc or not (Path(tc) / "pi32v2" / "bin" / "clang").exists():
        raise SystemExit("JIELI_TOOLCHAIN must point at the JieLi Linux toolchain "
                         "(the directory with pi32v2/ and common/; see tools/get_toolchain.sh)")
    return Path(tc).resolve()


def use_docker():
    native = platform.system() == "Linux" and platform.machine() in ("x86_64", "AMD64")
    return os.environ.get("JIELI_DOCKER", "0" if native else "1") == "1"


def tc(tool, *args):
    """run a toolchain binary (pi32v2/bin/..., common/bin/...) with cwd SRC; paths relative to SRC"""
    rel = [str(Path(a).resolve().relative_to(SRC)) if isinstance(a, Path) else a for a in args]
    if tool == "cc":                # the toolchain's cc wrapper needs python3; call clang directly
        tool, rel = "pi32v2/bin/clang", ["-target", "pi32v2", *rel]
    if use_docker():
        cmd = ["docker", "run", "--rm", "--platform", "linux/amd64", "-v", f"{SRC}:/work",
               "-v", f"{toolchain()}:/opt/jieli:ro", "-w", "/work", DOCKER_IMAGE, f"/opt/jieli/{tool}", *rel]
    else:
        cmd = [str(toolchain() / tool), *rel]
    r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f"build: {tool} failed")
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def tc_all(*cmds):
    with ThreadPoolExecutor(len(cmds)) as ex:
        return list(ex.map(lambda c: tc(*c), cmds))


def generate():
    """generated headers (fonts, icons, tables, drum kits, logo)"""
    GEN.mkdir(parents=True, exist_ok=True)
    tools = SRC / "tools"
    cmds = [[tools / "gen_font.py", GEN / "felucca_font.h"],
            [tools / "gen_icons.py", GEN / "felucca_icons.h"],
            [tools / "gen_tables.py", GEN / "felucca_tables.h"],
            [tools / "gen_drumkits.py", GEN / "felucca_drumkits.h"],
            [tools / "gen_logo.py", GEN / "sloop_logo.h"]]
    procs = [subprocess.Popen([sys.executable, *map(str, c)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True) for c in cmds]
    failed = []
    for c, p in zip(cmds, procs):
        sys.stdout.write(p.communicate()[0])
        if p.returncode:
            failed.append(c[0].name)
    if failed:
        raise SystemExit(f"build: {', '.join(failed)} failed")


# ---- update loader

def crc16(d, c=0):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else c << 1
        c &= 0xFFFF
    return c


def ldr_head(dcrc, a, b, attr, name):
    body = struct.pack("<HIIBBH16s", dcrc, a, b, attr, 0, 0, name)
    return struct.pack("<H", crc16(body)) + body


def ldr_wrap(image):
    """ota.bin = outer JLFS head (32 B) + inner head (32 B, load address) +
    blocks [clen u32][dlen u32][LZ4 block], dlen 4096 except the last"""
    blocks = bytearray()
    for i in range(0, len(image), 4096):
        raw = image[i:i + 4096]
        c = lz4blk.compress(raw)
        if len(c) > 4096 or lz4blk.decompress(c) != raw:
            raise SystemExit(f"loader: block {i // 4096} does not compress below 4096 B")
        blocks += struct.pack("<II", len(c), len(raw)) + c
    inner = ldr_head(crc16(image), len(image), LOADER_LOAD, 0, LOADER_NAME)
    body = inner + bytes(blocks)
    return ldr_head(crc16(body), 0x20, len(body), 0x41, LOADER_NAME) + body


def build_loader():
    LDR.mkdir(parents=True, exist_ok=True)
    src = FW / "loader"
    flags = [*CFLAGS, "-Ifirmware/hal", "-Ifirmware/src", f'-DFELUCCA_ID="ota-{PRODUCT}"']   # (the loader: its package's identity)
    tc_all(("cc", "-c", src / "crt0_ldr.S", "-o", LDR / "crt0_ldr.o"),
           ("cc", *flags, "-c", src / "loader.c", "-o", LDR / "loader.o"))
    elf = LDR / "loader.elf"
    tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", src / "loader.ld",
       LDR / "crt0_ldr.o", LDR / "loader.o", "-o", elf)
    _, dis, hdr, syms = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, LDR / "loader.bin"),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-h", elf),
                               ("common/bin/objdump", "-t", elf))
    (LDR / "loader.dis").write_text(dis)
    for ln in hdr.splitlines():     # the loader rewrites the flash: nothing may run from XIP
        p = ln.split()
        if len(p) > 4 and p[1].startswith(".") and int(p[3], 16) >= 0x02000000 and int(p[2], 16):
            raise SystemExit(f"loader: section {p[1]} at {p[3]} is outside RAM")
    image = (LDR / "loader.bin").read_bytes()
    if not image or len(image) > 0x14000:
        raise SystemExit("loader: image empty or too big")
    ota = ldr_wrap(image)
    (LDR / "ota.bin").write_bytes(ota)
    bss = [int(ln.split()[0], 16) for ln in syms.splitlines() if ln.rstrip().endswith("_bss_end")]
    print(f"loader: image {len(image)} B at {LOADER_LOAD:#x}" + (f", bss end {bss[0]:#x}" if bss else ""))
    print(f"loader: ota.bin {len(ota)} B")
    return ota


# ---- Plaits' models (firmware/mi: C++, MIT; firmware/mi/plx.cc the C side's way in)

CXXFLAGS = ["-Os", "-ffunction-sections", "-fdata-sections", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics",
            "-fno-use-cxa-atexit", "-std=c++11", "-DTEST", "-DPLX_TARGET", "-w", "-Ifirmware/mi", "-Ifirmware/cxx"]
if os.environ.get("KARMA_OMIN_OS"):                  # (3.1.3: an A/B build, ELEMENTS' OMIN oversampled 8x as Elements)
    CXXFLAGS.append("-DKARMA_OMIN_OS=" + os.environ["KARMA_OMIN_OS"])

# (3.0.5) the hot voices, built for speed (-O2 after -Os: the last wins), the rest stays small
# (measured on the FM-1, one core: these gain at -O2; 6OP, PHDIS, GRAIN, VCF, FM, NOISE, SPEECH, PARTICLES lose: small)
CXX_FAST = ("elements/dsp/ominous_voice.cc", "plaits/dsp/engine/modal_engine.cc", "plaits/dsp/physical_modelling/modal_voice.cc",
            "plaits/dsp/physical_modelling/resonator.cc", "plaits/dsp/engine2/wave_terrain_engine.cc",
            "plaits/dsp/engine/virtual_analog_engine.cc", "plaits/dsp/engine/bass_drum_engine.cc", "plaits/dsp/engine/hi_hat_engine.cc",
            "plaits/dsp/engine2/string_machine_engine.cc")
if os.environ.get("KARMA_CXX_FAST") is not None:     # (measuring: another set, comma-separated; touch the .cc files)
    CXX_FAST = tuple(h for h in os.environ["KARMA_CXX_FAST"].split(",") if h)


def build_plx():
    """compile firmware/mi/**.cc with the toolchain's clang++ (no C++ library: firmware/cxx holds the few <algorithm>
    templates the sources use), only what changed; one container for all (the JieLi clang may crash at random:
    each file is tried three times). Returns the objects."""
    pcost = os.environ.get("KARMA_PCOST", "0") not in ("", "0")   # (3.0.5: the measuring build's own objects)
    PO = OUT / ("plx-pcost" if pcost else "plx")
    PO.mkdir(parents=True, exist_ok=True)
    inc = "/opt/jieli/pi32v2/include" if use_docker() else str(toolchain() / "pi32v2" / "include")
    cxx = "/opt/jieli/pi32v2/bin/clang++" if use_docker() else str(toolchain() / "pi32v2" / "bin" / "clang++")
    hdr = max(p.stat().st_mtime for p in [*(FW / "mi").rglob("*.h"), *(FW / "cxx").iterdir()])
    objs, todo = [], []
    for src_ in sorted((FW / "mi").rglob("*.cc")):
        rel = src_.relative_to(SRC)
        obj = PO / (str(rel).replace("/", "_")[:-3] + ".o")
        objs.append(obj)
        if not obj.exists() or obj.stat().st_mtime < max(src_.stat().st_mtime, hdr):
            todo.append((rel, obj.relative_to(SRC)))
    if todo:
        flags = " ".join(["-target pi32v2", *FPU, *CXXFLAGS, *(["-DKARMA_PCOST_CXX=1"] if pcost else []), f"-isystem {inc}"])
        fast = lambda s_: " -O2" if any(h in str(s_) for h in CXX_FAST) else ""
        lines = ["set -e"] + [f"for t in 1 2 3; do {cxx} {flags}{fast(s_)} -c {s_} -o {o} 2>/tmp/plx_err && break; "
                              f"grep -q Segmentation /tmp/plx_err || {{ cat /tmp/plx_err; exit 1; }}; done"
                              for s_, o in todo]
        script = OUT / "plx_build.sh"
        script.write_text("\n".join(lines) + "\n")
        if use_docker():
            cmd = ["docker", "run", "--rm", "--platform", "linux/amd64", "-v", f"{SRC}:/work",
                   "-v", f"{toolchain()}:/opt/jieli:ro", "-w", "/work", DOCKER_IMAGE, "sh", str(script.relative_to(SRC))]
        else:
            cmd = ["sh", str(script)]
        r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
        if r.returncode:
            sys.stderr.write(r.stdout + r.stderr)
            raise SystemExit("build: plx (clang++) failed")
        print(f"plx: {len(todo)} of {len(objs)} C++ files compiled")
    return objs


# ---- app

def build_app():
    flags = [*CFLAGS, *FPU, *ARENA_FLAGS, "-Ifirmware/hal", "-Ifirmware/src", "-Ibuild/gen"]
    for flag in ("FELUCCA_FLASH", "FELUCCA_OTA", "FELUCCA_OTA_DRYRUN", "FELUCCA_CDC", "FELUCCA_UART",
                 "FELUCCA_ICONS", "FELUCCA_SLICE", "FM1_AUDIO_RX_CLOCK", "KARMA_DUAL_CORE", "KARMA_PCOST"):
        v = os.environ.get(flag)    # unset: the default in firmware/src/felucca.c
        if v in ("0", "1"):
            flags.append(f"-D{flag}={v}")
    flags.append(f'-DFELUCCA_ID="{PRODUCT}"')
    if VERSION:
        flags.append(f'-DFELUCCA_VERSION="{VERSION}"')
    tc_all(("cc", *[f for f in flags if f.startswith("-DKARMA_DUAL_CORE=")], "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
           ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
           ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
           ("cc", *flags, "-c", FW / "src" / "felucca.c", "-o", OUT / "felucca.o"))
    plx = build_plx()
    elf = OUT / "felucca.elf"
    tc("pi32v2/bin/ld", "-T", FW / "app.ld", OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o",
       OUT / "felucca.o", *plx, "-o", elf)
    for sect in ("text.bin", "data.bin", "ramtext.bin"):
        (OUT / sect).unlink(missing_ok=True)
    *_, syms, dis, rt = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, OUT / "text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".data", elf, OUT / "data.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".ram_text", elf, OUT / "ramtext.bin"),
                               ("common/bin/objdump", "-t", elf),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-d", "-j", ".ram_text", elf))
    (OUT / "felucca.dis").write_text(dis)

    def symv(name):
        return int(re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M).group(1), 16)
    img = bytearray((OUT / "text.bin").read_bytes())
    # .ram_text and .data follow .text at their load addresses; crt0 copies them by words
    for sect, lname in (("ramtext.bin", "_rt_load"), ("data.bin", "_data_load")):
        load = symv(lname)
        if load % 4:
            raise SystemExit(f"{lname} {load:#x} is not word aligned")
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
        if blob:
            if load - APP_XIP < len(img):
                raise SystemExit(f"{lname} overlaps the image")
            img += b"\xff" * (load - APP_XIP - len(img))
            img += blob
    img += b"\xff" * (-len(img) % 4)
    (OUT / "felucca.bin").write_bytes(img)
    return bytes(img), syms, dis, rt


def check(img, syms, dis, rt):
    errors, notes = [], []
    m = re.search(r"^([0-9a-f]+) .*\s_start$", syms, re.M)
    if not m or int(m.group(1), 16) != APP_XIP:
        errors.append(f"_start is not at {APP_XIP:#x}")
    if img[:4] != bytes.fromhex("04818000"):
        errors.append(f"image starts with {img[:4].hex()}, not the entry stub")
    rt_calls, fn = [], ""
    for ln in rt.splitlines():      # (KARMA_DUAL_CORE: CPU1's worker calls its jobs in XIP; no job runs while the
        mf = re.match(r"^([A-Za-z_][A-Za-z0-9_.]*):$", ln)   # flash is written: audio_worker.h)
        if mf:
            fn = mf.group(1)
        elif re.search(r"\bcall\b", ln) and fn not in ("audio_worker_loop", "fm1_core1_main"):
            mt = re.search(r"call -?\d+ <([A-Za-z_][\w.]*)[^:>]*: ([0-9a-f]+) >", ln)
            if fn == "fm1_timer5_irq" and re.search(r"\bcall r\d+\s*$", ln):
                continue            # (its two 2 kHz polls in XIP, through pointers: main.c t5_usb_poll)
            if mt and int(mt.group(2), 16) < 0x02000000:
                continue            # (3.1.5) RAM code calling RAM code (TIMER5's hot path, FM1_HOT)
            if mt and (fn, mt.group(1)) in (("fm1_timer5_irq", "usb_poll"), ("fm1_timer5_irq", "uart_midi_poll"),
                                           ("isr_timer5", "fm1_timer5_irq")):
                continue            # (TIMER5 never runs while the flash is written: fm1_flash.h turns the interrupts off)
            rt_calls.append(ln)
    if rt_calls:                    # RAM code runs with the flash off: no calls into XIP
        errors.append(f".ram_text contains calls: {rt_calls[:3]}")
    else:
        notes.append(f".ram_text: {len([ln for ln in rt.splitlines() if LINE.match(ln)])} insns, no calls")
    for ln in dis.splitlines():     # nothing may call or load an address in the chip ROM
        mm = LINE.match(ln)
        if not mm:
            continue
        for v in re.findall(r"= (-?\d+) <|call -?\d+ <[^:>]*: ([0-9a-f]+) >", mm.group(3)):
            val = (int(v[0]) & 0xFFFFFFFF) if v[0] else int(v[1], 16) & 0xFFFFFFFF
            if 0xFFC00000 <= val < 0xFFD00000:
                errors.append(f"reference to ROM address {val:#010x}")
    if len(img) > APP_SLOT:
        errors.append(f"image {len(img)} B exceeds the app slot")

    def sym(name):
        mm = re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M)
        return int(mm.group(1), 16) if mm else 0
    bss = sym("_bss_end") - 0x01C08000
    pool = sym("_pool_end") - sym("_pool_start")
    notes.append(f"image {len(img)} B; RAM .data+.bss {bss} B of 98304; pool {pool} B of {0x54000}")
    if bss > 96 * 1024:
        errors.append("RAM region overflow")
    if 0x54000 - pool < 8192:                     # keep >= 8 KiB of the pool spare
        errors.append(f"pool headroom {0x54000 - pool} B < 8192 B")
    depth, path = stack_worst(dis)
    notes.append(f"stack: deepest voice {depth} B + CPU1's job {CPU1_JOB_STACK} B of {CPU1_STACK} ({' > '.join(path[:4])})")
    if depth + CPU1_JOB_STACK > CPU1_STACK - 512:  # (keep 512 B spare)
        errors.append(f"a voice's stack {depth} B + {CPU1_JOB_STACK} B is within 512 B of CPU1's {CPU1_STACK} B: {' > '.join(path)}")
    return errors, notes


# (3.0.5) CPU1 runs tracks on a 3968-byte stack (app.ld: _cpu1_ustack_top); 3.0.5's first ELEMENTS loop passed it and
# crashed the FM-1. The deepest render path, from the disassembly: each function's pushes and sp adjustment, its
# direct calls (the engines' render, called through pointers, are each a root here). CPU1_JOB_STACK: the job above
# them (worker loop, core1_parts, mix_part_to, mix_part_run), measured 2026-11-07 with some room
CPU1_STACK = 0xF80
CPU1_JOB_STACK = 400


def stack_worst(dis):
    fn, frame, calls = None, {}, {}
    for ln in dis.splitlines():
        mm = re.match(r"^([A-Za-z_][\w.$]*):\s*$", ln)
        if mm:
            fn = mm.group(1)
            frame.setdefault(fn, 0)
            calls.setdefault(fn, set())
            continue
        if not fn:
            continue
        mm = re.search(r"\[--sp\] = \{([^}]*)\}", ln)
        if mm:
            for part in mm.group(1).split(","):
                r = re.match(r"r(\d+)-r(\d+)", part.strip())
                frame[fn] += 4 * ((int(r.group(1)) - int(r.group(2)) + 1) if r else 1)
        mm = re.search(r"sp \+= -(\d+)", ln)
        if mm:
            frame[fn] += int(mm.group(1))
        mm = re.search(r"call [-\d]+ <([\w.$]+)", ln)
        if mm:
            calls[fn].add(mm.group(1))
    memo = {}

    def depth(f, seen=()):
        if f in seen:
            return 0, []
        if f not in memo:
            best = max((depth(c, seen + (f,)) for c in calls.get(f, ())), default=(0, []), key=lambda x: x[0])
            memo[f] = (frame.get(f, 0) + best[0], [f] + best[1])
        return memo[f]
    roots = [f for f in frame if re.search(r"_render$|Engine\d*6Render", f)]
    return max((depth(f) for f in roots), default=(0, []), key=lambda x: x[0])


# Every hardware register access lives in hal/. In src/ and loader/ (comments stripped):
#  - no volatile pointer cast, except of a C object's address (`*(volatile T *)&x`: a read-once
#    of a RAM flag shared with an ISR, e.g. usb.c ota_wire_send);
#  - no literal in a register or reserved window (core SFRs 0x10000-0x13FFF, SFC 0x40000-0x43FFF,
#    GPIO/IOMAP 0x50000-0x51FFF, CPU 0x1EE0000-0x1EEFFFF, RAM top 0x01C7F000- (boot info,
#    mailbox, vectors), XIP 0x02000000-0x020FFFFF);
#  - no inline asm, except the empty compiler barrier RING_PUBLISH() (emits no instruction);
#  - no HAL register macro (a hal/ #define that is, or expands to, a volatile access).
# Linker symbols (_bss_start[], _rt_load[], ...) are plain C objects and pass.
MMIO_LIT = re.compile(r"\b0x0*(1[0-3][0-9a-f]{3}|4[0-3][0-9a-f]{3}|5[01][0-9a-f]{3}|1ee[0-9a-f]{4}|"
                      r"1c7f[0-9a-f]{3}|20[0-9a-f]{5})u?l?\b", re.I)
MMIO_CAST = re.compile(r"\(\s*(?:const\s+)?volatile\b[^()]*\*\s*\)(?!\s*&)")
MMIO_ASM = re.compile(r"\b(?:__asm__|asm)\b(?!\s+volatile\s*\(\s*\"\"\s*:::\s*\"memory\"\s*\))")


def mmio_check():
    def strip(s):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.S)
        return re.sub(r"//[^\n]*", "", s)
    defs = {}
    for h in sorted((FW / "hal").glob("*.h")):
        for m in re.finditer(r"^#define\s+(\w+)(?:\([^)]*\))?\s+(.*)$", strip(h.read_text()), re.M):
            defs[m.group(1)] = m.group(2)
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b)}
    while True:                                   # macros built on register macros (FM1_WR_LIMIT_H -> FM1_X2)
        more = {n for n, b in defs.items() if n not in regs and set(re.findall(r"\w+", b)) & regs}
        if not more:
            break
        regs |= more
    errors = []
    for f in sorted([*(FW / "src").glob("*.[ch]"), *(FW / "loader").glob("*.c")]):
        for no, ln in enumerate(strip(f.read_text()).splitlines(), 1):
            where = f"{f.relative_to(FW)}:{no}"
            for rx, what in ((MMIO_LIT, "register/window address"), (MMIO_CAST, "volatile pointer cast"),
                             (MMIO_ASM, "inline asm")):
                m = rx.search(ln)
                if m:
                    errors.append(f"{where}: {what} outside hal/ ({m.group(0).strip()}); add a hal/ helper")
            used = set(re.findall(r"\b[A-Z_][A-Z0-9_]*\b", ln)) & regs
            if used:
                errors.append(f"{where}: HAL register macro {sorted(used)[0]} outside hal/; use a hal/ helper")
    return errors


def main():
    global PRODUCT, VERSION
    ap = argparse.ArgumentParser()
    ap.add_argument("--release", metavar="X.Y", help="release build: version string X.Y (the identity stays FM-1_926)")
    ap.add_argument("--sdk", type=Path, help="JieLi AC79 SDK checkout (default: $AC79_SDK)")
    a = ap.parse_args()
    name = "felucca.fwsc"
    if a.release:                   # one digit each: the identity has room for two
        m = re.fullmatch(r"(\d)\.(\d)(-[A-Za-z0-9]+)?", a.release)
        if not m:
            raise SystemExit(f"--release {a.release}: use X.Y or X.Y-suffix, one digit each")
        # (KARMA keeps its own identity, FM-1_926, in every build: the version is in VERSION, not the identity;
        #  Felucca's FM-1_9XY scheme would make 3.0 FM-1_930, another firmware's on the Firmware Hub)
        VERSION = a.release.upper() if "BETA" in a.release.upper() else a.release.upper() + " BETA"
        name = f"felucca-{a.release}.fwsc"
    fm1pkg_make.SDK = a.sdk
    for rel, sha in SDK_SHA256.items():          # fail early without the SDK
        if hashlib.sha256(fm1pkg_make.sdk_file(rel)).hexdigest() != sha:
            print(f"warning: SDK {rel} differs from AC79NN_SDK_V1.2.1; the package will not match the reference")
    OUT.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(2) as ex:
        gen, ldr = ex.submit(generate), ex.submit(build_loader)
        gen.result()
        ota = ldr.result()
    img, syms, dis, rt = build_app()
    errors, notes = check(img, syms, dis, rt)
    hal_err = mmio_check()
    errors += hal_err
    if not hal_err:
        notes.append("register access: hal/ only (src/, loader/ clean)")
    for n in notes:
        print("  ok   ", n)
    for e in errors:
        print("  FAIL ", e)
    if errors:
        raise SystemExit("build: checks failed")
    pkg = fm1pkg_make.ufw(fm1pkg_make.flash_image(img, fm1pkg_make.KEY), ota, PRODUCT)
    (OUT / name).write_bytes(pkg)
    if not a.release:               # the same package by the firmware's name (felucca.fwsc stays for the tests/tools)
        karma = "phebus-rxclock.fwsc" if os.environ.get("FM1_AUDIO_RX_CLOCK", "0") not in ("", "0") else "phebus.fwsc"
        if os.environ.get("KARMA_DUAL_CORE", "") == "0":
            karma = karma.replace(".fwsc", "-single.fwsc")   # (one core: its own name; dual core is the default)
        if os.environ.get("KARMA_PCOST", "0") not in ("", "0"):
            karma = karma.replace(".fwsc", "-pcost.fwsc")    # (3.0.5: the measuring build, never a release)
        (OUT / karma).write_bytes(pkg)
        print(f"package  {OUT / karma}  (the same: flash this one)")
    print(f"app      {OUT / 'felucca.bin'}  {len(img)} B")
    print(f"loader   {LDR / 'ota.bin'}  {len(ota)} B")
    print(f"package  {OUT / name}  {len(pkg)} B, identity {PRODUCT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

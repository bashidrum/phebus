#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Host tests (no hardware). Run from the repo root after ./build.sh:
#   tests/run_tests.sh
#
# Regression suite (tests/regress.c, tests/target_budget.py; details at the top of regress.c):
#   golden renders  every engine x preset, the drum kit, voice modes, FX sends, a 4-track mix: one hash
#                   each in tests/golden.txt. A change of the sound fails with the list of renders.
#   health          clipping, DC, peak level, voices free after the release, silence at the end.
#   CPU             cost / sample per preset and mix, relative to the idle + drums mix (tests/cpu_baseline.txt,
#                   +25 %; counted by the kernel or under callgrind, else timed at +35 %), ns printed;
#                   target: loop instructions of the render functions in build/felucca.dis
#                   (tests/target_budget.txt, +10 %; exact, static).
#   voices          the budget of 8, steal fades, MONO / LEGATO / UNISON keep their note, the VOICE cap,
#                   no hanging notes on any MIDI / key routing.
# After an intended change of the sound: GOLDEN_UPDATE=1 sh tests/run_tests.sh, review the diff
# of tests/golden.txt, commit it with the change. After an intended change of the cost (or a new
# compiler): BUDGET_UPDATE=1 (rewrites cpu_baseline.txt and target_budget.txt). VERBOSE=1: every render.
set -e
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
run() { echo "== $1"; shift; "$@" || fail=1; }

[ -f build/felucca.fwsc ] || { echo "run ./build.sh first"; exit 1; }
sh tools/plx_host.sh >/dev/null                      # Plaits' models (firmware/mi, C++) for every test that links the engines
PLX="build/host/libplx.a -lc++"
# the generated headers the FM6 engine needs (tools/build.py generate() makes them too; no Pillow needed)
mkdir -p build/gen
[ build/gen/felucca_tables.h -nt tools/gen_tables.py ] || python3 tools/gen_tables.py build/gen/felucca_tables.h

$CC -o "$OUT/storage_test" tests/storage_test.c
run "flash storage (A/B, torn writes)" "$OUT/storage_test"
# the RAM flash driver itself (hal/fm1_flash.h) on a model of the chip: the slower chip's waits, the restart if still
# busy, never XIP while busy; and the update loader's build, unchanged (Linux x86-64; elsewhere it skips)
$CC -o "$OUT/flash_hal_test" tests/flash_hal_test.c
run "flash driver: the slower chip (2 s / 50 ms), late counted, a restart if still busy" "$OUT/flash_hal_test"
$CC -DFELUCCA_LOADER -o "$OUT/flash_hal_test_ldr" tests/flash_hal_test.c
run "flash driver, the update loader's build: its old 500 ms / 10 ms kept" "$OUT/flash_hal_test_ldr"

$CC -o "$OUT/recovery_test" tests/recovery_test.c
run "application USB recovery and boot-loop guard" "$OUT/recovery_test"


$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/studio_drums_test" tests/studio_drums_test.c $PLX -lm
run "drum lanes, kit audio, metronome, record arm (an empty project at the tempo set)" "$OUT/studio_drums_test" "$OUT/drum-styles.wav"
$CC -O1 -w -DARENA_STATS -Ibuild/gen -Ifirmware/src -o "$OUT/arena_test" tests/arena_test.c $PLX -lm
run "engine arenas: every engine after every other one as on a fresh FM-1; 30 s of random switches" "$OUT/arena_test" 30
$CC -O2 -w -Ifirmware/mi -o "$OUT/plx_test" tests/plx_test.c $PLX -lm
run "PLAITS: each of Plaits' own models (firmware/mi) in its memory, sounding, bounded" "$OUT/plx_test"
FM106=${FM106:-$HOME/fm1-firmware/ref/fm-106}         # JUNO against FM-106's own code, when its checkout is there
if [ -d "$FM106/firmware/src" ]; then
    $CC -O1 -w -Ifirmware/src -I"$FM106/firmware/src" -o "$OUT/juno_test" tests/juno_test.c $PLX -lm
    run "JUNO: DCO, VCF, chorus as FM-106's, sample for sample" "$OUT/juno_test"
fi
LXR=${LXR:-$HOME/fm1-firmware/ref/lxr}               # the HEX drum voices against the LXR firmware's own, when its checkout is there
if [ -f "$LXR/Core/Src/Soundengine/DSPAudio/DrumVoice.c" ]; then
    run "HEX: the LXR-02's drum voices as its firmware plays them (tests/lxr_ref)" env LXR="$LXR" sh tests/lxr_ref/build.sh
fi
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/drum_send_test" tests/drum_send_test.c $PLX -lm
run "drums: each sound's sends and the kit through a project (load, power-on, section)" "$OUT/drum_send_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/seq2_test" tests/seq2_test.c $PLX -lm
run "sequencer 2.0: no drift, ratchets, roll, erase / undo, ghost / hard, chords, mute / solo, nudge, locks, sections" "$OUT/seq2_test"

$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/drumtrig_test" tests/drumtrig_test.c $PLX -lm
run "drum trigs (PHEBUS wave 2): a sound's lock is its own, velocity, chance per trig, conditions, retrig, nudge per trig" "$OUT/drumtrig_test"

$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/drumrytm_test" tests/drumrytm_test.c $PLX -lm
run "the Rytm drums (PHEBUS wave 3): every kit editable (copy-on-write), a 606 lock, LFO, mute, fill, live retrig, chromatic" "$OUT/drumrytm_test"

$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/drumkit_test" tests/drumkit_test.c $PLX -lm
run "synthesised drum kits: every kit x sound bounded, audible, finite, levels, cost" "$OUT/drumkit_test" "$OUT/drum-kits.wav" "$OUT/drum-kits.txt"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/font_test" tests/font_test.c
run "the screen font at 1 bit a pixel: every glyph, the same pixels as 2.5" "$OUT/font_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/punch_test" tests/punch_test.c $PLX -lm
run "PERFORM's pads on the punch ring (wave 13: the PERFORM set): each does what it says (the isolator's bands by spectrum, motion, the sweeps, crush, vowel, phaser, jet), its knobs too, bounded, dry after release, FX-held keys, the 16-bit ring" "$OUT/punch_test" "$OUT/punch-fx.wav"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/perf_test" tests/perf_test.c $PLX -lm
run "PERFORM (PHEBUS waves 6, 13): every pad on the whole mix and back, the seven mutes sample-exact, latch, knobs, recorded into the STUTTER lane, saved, old lanes converted, the lane's black keys, no stuck state, the lane as before" "$OUT/perf_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/stutter_test" tests/stutter_test.c $PLX -lm
run "STUTTER lane (PHEBUS): lit steps repeat the span before at their length, the dry mix after, live punch first" "$OUT/stutter_test" "$OUT/stutter.wav"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/fx251_test" tests/fx251_test.c $PLX -lm
run "after Felucca 1.4 / 1.5: INSERT, filter TYPE, ENV SYNC, LFO 2, drum mutes, MIDI LEARN" "$OUT/fx251_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/voice4_test" tests/voice4_test.c $PLX -lm
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/fx5_test" tests/fx5_test.c $PLX -lm
run "PHEBUS wave 5: FX slots (each type, bypass, no FX by default), every matrix source to every destination, the fixed cells, SPICE, projects" "$OUT/fx5_test"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/spice_test" tests/spice_test.c $PLX -lm
run "SPICE: 0 % exactly as written and back, the same each loop, more at every step, its layers, in scale and register, the kick, no stuck notes, projects old and new (WAV previews: give a folder)" "$OUT/spice_test"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/voices_together_test" tests/voices_together_test.c $PLX -lm
run "voices together: drums, bass, chords and lead each play every note (budget, drum voices, FOLLOW); the effect buses at rest give the same output" "$OUT/voices_together_test"
$CC -O1 -w -DKARMA_DUAL_CORE=1 -DKARMA_CPU1_HEX=1 -DKARMA_CPU1_FX=0 -DKARMA_FX_WAIT=1 -include tests/dualcore_host.h -Ibuild/gen -Ifirmware/src -o "$OUT/voices_together_dual" tests/voices_together_test.c $PLX -lm
run "voices together, two cores: the same, PERFORM's colour effects with their right side on CPU1 the same as on CPU0, every split of the three voices between the cores (all three on CPU1 too) the same as CPU0 alone, CPU1 stopping with any split, the balance's pick" sh -c '"$0" && [ "$("$0" | grep "colour effects render")" = "$("$1" | grep "colour effects render")" ]' "$OUT/voices_together_dual" "$OUT/voices_together_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/fx8_test" tests/fx8_test.c $PLX -lm
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/mx11_test" tests/mx11_test.c $PLX -lm
run "PHEBUS wave 11: the matrix's layout 2 (19 columns), old matrices read and sounding as wave 10 (tests/mx11_ref.txt)" "$OUT/mx11_test" tests/mx11_ref.txt
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/kit12_test" tests/kit12_test.c $PLX -lm
run "PHEBUS wave 12: projects of waves 3 to 11 sound as wave 11 played them, converted to the 16 slots (tests/kit12_ref.txt)" "$OUT/kit12_test" tests/kit12_ref tests/kit12_ref.txt
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/kitmix_test" tests/kitmix_test.c $PLX -lm
run "PHEBUS wave 12: a slot of the other machine, a mixed kit, chokes, the sound and kit lists, INIT, locks across machines, user kits" "$OUT/kitmix_test"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/ukit_test" tests/ukit_test.c $PLX -lm
run "PHEBUS wave 12: the user drum kits in flash (stored, read, a power cut, erased)" "$OUT/ukit_test"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/bank_test" tests/bank_test.c $PLX -lm
run "the bank (Ben 22:45): what survives power off and on; KEEP, NEW, SWAP bit for bit; a power cut at every write of KEEP and SWAP" "$OUT/bank_test" "$OUT"
run "PHEBUS wave 8: the sends a voice's own (no slot), inserts independent, wave 5 to 7 projects converted, CC 74 the voice filter" "$OUT/fx8_test"
run "PHEBUS wave 4: every Type on every track, the voice filter moves (CUTOFF RESO ENV LFO TYPE) on every engine family, LINK / OWN, OCT / TUNE" "$OUT/voice4_test"

$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w13_test" tests/w13_test.c $PLX -lm
run "PHEBUS wave 13: the mixer's solo and mute heard through the keys (the snare alone, sample for sample), its screen, the lane's black keys" "$OUT/w13_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/grid_test" tests/grid_test.c $PLX -lm
run "the drum grid, Rytm style: the 16 places, the mixer's keys in the Rytm's order, bottom row first (heard, sample for sample), the drum map, SELECT's order, the keys elsewhere" "$OUT/grid_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/dfx_test" tests/dfx_test.c $PLX -lm
run "the drum effects under FX: wave 14 projects with kit-wide drum sends sound the same (tests/dfx_ref, by tests/dfx_ref.sh), KIT FX saved" "$OUT/dfx_test" tests/dfx_ref
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/dfxui_test" tests/dfxui_test.c $PLX -lm
run "the drum effects under FX: EDIT and ENV dry, FX as a synth voice's, the kit's pages say KIT, per-sound sends, KIT FX bypass (heard)" "$OUT/dfxui_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w15_test" tests/w15_test.c $PLX -lm
run "28 Nov: the arp one note a step, RANGE, ORD as pressed; the dry start (JUNO, ACID bass, JUNO), 4 bars, 1.0.2 projects unchanged; INIT dry; RESET VOICE and its undo; NEW keeps the old one (power cuts); the page tiles; CHAIN" "$OUT/w15_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w16_test" tests/w16_test.c $PLX -lm
run "the screen's big words: a lit step held 0.4 s stays; what changes your work full screen for 1.2 s, hints small; the choosers' big list" "$OUT/w16_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w17_test" tests/w17_test.c $PLX -lm
run "the keys keep the page's behaviour under a screensaver, the overlays, the REC screen, holds and changes (each key mode x each); nothing stuck when settings change with keys held" "$OUT/w17_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w18_test" tests/w18_test.c $PLX -lm
run "the chord tools: SMOOTH voicing, BORROW, FOLLOW (each CLASH, BASS, the PEDAL rules, nothing stuck), KEYS PROG, the library in every key, B-SIDE, projects, the screens and the lists' headings" "$OUT/w18_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w19_test" tests/w19_test.c $PLX -lm
run "HOME's knobs: 1, 2, 3, DR then FX on ALGORITHM; CUTOFF, DECAY (heard: every voice, every drum sound), ENV LENGTH on the drums (heard, all 16), SLICER, SPICE; FX's LANE, FILTER and SPACE (heard), FOLLOW, FX tapped; colours; projects; SPICE on the chord's tones under FOLLOW" "$OUT/w19_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w20_test" tests/w20_test.c $PLX -lm
run "30 Nov: the arp over KEYS PROG (no stray note 0, nothing stuck on ARP off or STOP), recorded chords arpeggiating over their steps, FOLLOW reading the chord" "$OUT/w20_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w21_test" tests/w21_test.c $PLX -lm
run "4 Dec: the fills: FILL MODE AUTO by default (old projects too), the last 1 or 2 beats of the bar on all four parts from the library, in the key and on the chords, the pattern back on the one, a fill every bar latched, STEPS as before, a voice's own FILL steps win, no SPICE in a fill, mute, ARP, nothing stuck" "$OUT/w21_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/w22_test" tests/w22_test.c $PLX -lm
run "5 Dec: recording as played: a held low note under a line on a LEGATO voice played back as played (note-ons and offs within 1/64 of a step, the voice's note block by block), QUANT 100 % and 50 %, POLY overlaps, old patterns as 1.0.16 played them (tests/w22_ref.txt), projects, SPICE, ARP, undo, nothing stuck" "$OUT/w22_test" "$OUT"
$CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/hz_test" tests/hz_test.c $PLX -lm
run "5 Dec: every filter cutoff on screen in Hz, within 5 % of what its own engine makes (each engine and TYPE, HOME, locks, the drums, the DJ filters, FX TONE, PERFORM)" "$OUT/hz_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/ui_pages_test" tests/ui_pages_test.c $PLX -lm
run "live UI: pages, layers (punch, steps, erase, roll, key, mix), holds, drums, REC, fuzz" "$OUT/ui_pages_test" "$OUT"
# no divide by 0 (the FM-1 runs with the div0 trap off, hal/fm1_irq.h: a real one would give a wrong value
# silently): the UI fuzz, the sequencer, the projects and a minute of random live use, with UBSan
UBSAN="${CC_UB:-cc} -O1 -w -fsanitize=integer-divide-by-zero -fno-sanitize-recover=integer-divide-by-zero -Ibuild/gen -Ifirmware/src -Ifirmware/hal"
$UBSAN -o "$OUT/ui_pages_ub" tests/ui_pages_test.c $PLX -lm && $UBSAN -o "$OUT/seq2_ub" tests/seq2_test.c $PLX -lm &&
    $UBSAN -o "$OUT/project_ub" tests/project_test.c $PLX -lm && $UBSAN -o "$OUT/soak_ub" tests/soak_test.c $PLX -lm || fail=1
mkdir -p "$OUT/ub"
run "no divide by zero (UBSan): UI fuzz, sequencer, projects, a minute of live use" \
    sh -c "'$OUT/ui_pages_ub' '$OUT/ub' >/dev/null && '$OUT/seq2_ub' >/dev/null && '$OUT/project_ub' >/dev/null && '$OUT/soak_ub' 1 >/dev/null && echo 'no divide by zero'"

$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/soak_test" tests/soak_test.c $PLX -lm
run "soak: ${SOAK_MIN:-10} minutes of random live use (bounded, no hanging voices, idle after stop)" "$OUT/soak_test" "${SOAK_MIN:-10}"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/stress_test" tests/stress_test.c $PLX -lm
run "stress (2.4): FONT_L = FONT_S at 2x, hard random use of every 2.4 addition, clean stop" "$OUT/stress_test" "${STRESS_FRAMES:-40000}"
# the same under AddressSanitizer + UBSan: any read or write out of bounds stops it (left shifts of negative values
# and the FM6 phase's wrap-around are left out: the DSP's two's complement idioms, as every compiler builds them)
ASAN="${CC_UB:-cc} -O1 -g -w -fsanitize=address,undefined -fno-sanitize=shift-base,signed-integer-overflow -fno-sanitize-recover=all -Ibuild/gen -Ifirmware/src -Ifirmware/hal"
if $ASAN -o "$OUT/stress_asan" tests/stress_test.c $PLX -lm 2>/dev/null; then
    run "stress under ASan + UBSan (no access out of bounds)" "$OUT/stress_asan" "${STRESS_ASAN_FRAMES:-15000}" 7
else
    echo "(stress under ASan: this compiler has no AddressSanitizer, skipped)"
fi

$CC -o "$OUT/upreset_test" tests/upreset_test.c
run "user presets (bank round trip, versions)" "$OUT/upreset_test"

$CC -o "$OUT/midi_uart_test" tests/midi_uart_test.c
run "TRS MIDI parser" "$OUT/midi_uart_test"
$CC -Ifirmware/hal -o "$OUT/encoder_test" tests/encoder_test.c
run "knobs: one click = one step (slow, fast, pauses, bounce)" "$OUT/encoder_test"
HALF=$(sed -n 's/^#define HALF_FRAMES \([0-9]*\).*/\1/p' firmware/src/core.h)
$CC -DT_CDC=1 -DHALF_FRAMES=$HALF -o "$OUT/uac_test" tests/uac_test.c $PLX -lm
run "USB audio input: descriptors (with CDC), ring and packets" "$OUT/uac_test"
$CC -DT_CDC=0 -DHALF_FRAMES=$HALF -o "$OUT/uac_test_nocdc" tests/uac_test.c $PLX -lm
run "USB audio input: descriptors (without CDC), ring and packets" "$OUT/uac_test_nocdc"
$CC -DT_CDC=2 -DHALF_FRAMES=$HALF -o "$OUT/uac_test_seroff" tests/uac_test.c $PLX -lm
run "USB audio input: descriptors (CDC built in, menu USB SERIAL OFF), ring and packets" "$OUT/uac_test_seroff"
$CC -DHALF_FRAMES=$HALF -o "$OUT/uac_stems_test" tests/uac_stems_test.c $PLX -lm
run "USB STEMS: 6 channels, descriptors, ring and packets (KARMA 3.0)" "$OUT/uac_stems_test"
run "USB SERIAL OFF: the descriptors of a build without CDC, byte for byte" \
    sh -c "[ \"\$(UAC_DUMP=1 '$OUT/uac_test_seroff' | tail -n 2)\" = \"\$(UAC_DUMP=1 '$OUT/uac_test_nocdc' | tail -n 2)\" ] && echo same"
uac_in_app() { ${CC%% *} -E -Ibuild/gen -Ifirmware/hal -Ifirmware/src firmware/src/felucca.c 2>/dev/null | grep -q uac_service; }
run "USB audio input: built into the firmware (FELUCCA_UAC set before usb.c)" uac_in_app

$CC -o "$OUT/ota_test" tests/ota_test.c
run "M-UPGRADE entry" "$OUT/ota_test" build/felucca.fwsc

head -c 200000 build/felucca.bin > "$OUT/old_app.bin"
python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
$CC -o "$OUT/ldr_test" tests/ldr_test.c
run "update loader: other app -> this build" "$OUT/ldr_test" "$OUT/old.fwsc" build/felucca.fwsc

$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/hostsim" tests/hostsim.c $PLX -lm
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/hex_fix_test" tests/hex_fix_test.c $PLX -lm
run "HEX drums (3.1.2), overload guards, muted tracks, ALL NOTES OFF (3.1.3)" "$OUT/hex_fix_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/scale_test" tests/scale_test.c $PLX -lm
run "scales: white-key mapping and note lifecycle" "$OUT/scale_test"
run "DSP render (JUNO, the host default)" "$OUT/hostsim" 0 0 1 "$OUT/render.wav"
mkdir -p build/tracks_demo
run "TRACKS: 4-track pattern, live recording (lengths, swing), voice budget, engine switch, cost" env TRACKS=build/tracks_demo "$OUT/hostsim" 0 0 1 "$OUT/tracks.wav"
$CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/project_test" tests/project_test.c $PLX -lm
run "project formats (FUN8: the drum trigs; FUN7 .. FUN1 converted), capture / apply, autosave" "$OUT/project_test"
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/slicer_test" tests/slicer_test.c $PLX -lm
mkdir -p build/slicer_demo
run "SLICER: no clicks, timing, sync with the sequencer, STUT, cost, demos" "$OUT/slicer_test" build/slicer_demo
$CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/regress" tests/regress.c $PLX -lm
# the CPU budget: counted by the kernel on macOS; elsewhere under callgrind when valgrind is there (exact, ~45 s;
# SKIP_CPU_VALGRIND=1 to time instead, which is only a rough check)
if [ -z "$SKIP_CPU_VALGRIND" ] && command -v valgrind >/dev/null 2>&1; then export CPU_VALGRIND=1; fi
run "regression: golden renders, health, voices, CPU budget" "$OUT/regress" tests/golden.txt tests/cpu_baseline.txt
# (3.1.3) two cores (CPU1's job run at the join, tests/dualcore_host.h): every golden render the same, and the HEX voices
# on CPU1 give the one-core output bit for bit
$CC -O2 -w -DKARMA_DUAL_CORE=1 -DKARMA_FX_WAIT=0 -include tests/dualcore_host.h -Ibuild/gen -Ifirmware/src -o "$OUT/regress_dual" tests/regress.c $PLX -lm
run "regression in two-core mode: the same golden renders" "$OUT/regress_dual" tests/golden.txt tests/cpu_baseline.txt
$CC -O2 -w -DKARMA_DUAL_CORE=1 -DKARMA_CPU1_HEX=1 -DKARMA_CPU1_FX=1 -include tests/dualcore_host.h -Ibuild/gen -Ifirmware/src -o "$OUT/dualcore_test" tests/dualcore_test.c $PLX -lm
run "two cores (the 3.1.3 path, off in 3.1.4: KARMA_CPU1_HEX / FX=1): the HEX voices on CPU1, the same output as one core" sh -c '"$0" 2 | grep -q "blocks with the HEX voices on CPU1 [1-9]" && [ "$("$0" 1 | cut -c1-16)" = "$("$0" 2 | cut -c1-16)" ]' "$OUT/dualcore_test"
# (3.1.5) the effects in CPU0's wait for CPU1 (KARMA_FX_WAIT, a block behind): the same output with one core
$CC -O2 -w -DKARMA_DUAL_CORE=1 -DKARMA_CPU1_HEX=1 -DKARMA_CPU1_FX=0 -DKARMA_FX_WAIT=1 -include tests/dualcore_host.h -Ibuild/gen -Ifirmware/src -o "$OUT/dualcore_wait" tests/dualcore_test.c $PLX -lm
run "two cores, the effects in CPU0's wait (KARMA_FX_WAIT): the same output as one core" sh -c '"$0" 2 | grep -q "blocks with the HEX voices on CPU1 [1-9]" && [ "$("$0" 1 | cut -c1-16)" = "$("$0" 2 | cut -c1-16)" ]' "$OUT/dualcore_wait"

run "regression: target cost of the render loops" python3 tests/target_budget.py \
    build/felucca.dis tests/target_budget.txt

run "installer CLI (fm1_install.py) against a simulated FM-1" python3 tests/install_test.py
run "the offline backup page (one file, nothing next to it)" python3 tests/site_test.py

if command -v node >/dev/null 2>&1; then
    run "web pages: backup page, packages, update protocol" node web/test_web.mjs
else
    echo "== skip web tests (no node)"
fi

[ $fail -eq 0 ] && echo "ALL HOST TESTS PASSED" || { echo "HOST TESTS FAILED"; exit 1; }

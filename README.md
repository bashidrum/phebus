<h1 align="center">PHEBUS</h1>

<p align="center"><b>Custom firmware for the M-VAVE FM-1 groovebox.</b><br>
Three things and nothing else: melodic voices that work like the Arturia MiniFreak, drums that work like the Elektron Analog Rytm MKII, and effect pads that work like the Akai MPC.</p>

<p align="center">
<a href="https://bashidrum.github.io/phebus/emu/"><b>Try it in the browser</b></a> ·
<a href="https://bashidrum.github.io/phebus/webapp/installer/"><b>Install</b></a> ·
<a href="https://bashidrum.github.io/phebus/webapp/editor/">Backup</a> ·
<a href="GUIDE.md">Guide</a> ·
<a href="https://bashidrum.github.io/phebus/emu/cheatsheet.html">Cheat sheet</a> ·
<a href="../../issues">Report a bug</a>
</p>

---

> **Status: PHEBUS 1.0, a personal firmware.** It has not been measured on a real FM-1 yet: back up before you install.
> Newer FM-1 units have a slower flash chip (UC25HQ80); PHEBUS and its update loader wait for it.

## What PHEBUS is

- **SYNTH: three melodic voices, the MiniFreak's way.** The same pages on every voice: an oscillator Type (31 on every
  voice: ACID, JUNO, the Plaits and Elements models) with three macros, one resonant filter with its own envelope or linked
  to the amp's, the amp envelope, three FX slots, and a mod matrix grid. Step entry on the keys, locks the Rytm's way,
  step record, SPICE (one knob that makes a part wilder, back to exactly what you wrote at 0 %).
- **DRUM: 16 sounds, the Rytm's way.** Pick a sound, the 16 keys are its steps, hold a step and turn to lock. Every sound
  has SRC, FLTR, AMP and LFO pages; every kit can be edited (your copy is saved with the project). Per-hit velocity,
  conditions, chance, nudge and retrig; MUTE, CHROMATIC and FILL.
- **PERFORM: the MPC's pad effects.** Hold FX and the keys are 27 effect pads on the whole mix: beat repeats
  1/1 to 1/16, half time, echo and reverb throws, an isolator (lows, mids, highs), a motion filter, crush, phaser, jet,
  vowel, reverse, tape stop, two sweeps, and mutes for each voice and the drums, with latch. Played while
  recording, they land in the **STUTTER lane**, a fifth sequencer part that also plays its own stutters.
- **Patterns A to D**, autosave, MIDI and USB audio (the whole mix or six stems) to sit next to an MPC Sample, which does
  the sampling and arranging.
- **HOME** shows the three pillars as three zones. One colour rule throughout: a voice's colour only on that voice's things.

The manual for playing it is [GUIDE.md](GUIDE.md); the one-page [cheat sheet](https://bashidrum.github.io/phebus/emu/cheatsheet.html)
shows where everything is.

## Try it

The [simulator](https://bashidrum.github.io/phebus/emu/) runs the PHEBUS firmware itself in the browser, on a drawn FM-1:
play it from the computer keyboard or a MIDI controller, record the screen with its sound, and save patterns to open later.

## Install

1. **Back up** what is on your FM-1 with the [backup page](https://bashidrum.github.io/phebus/webapp/editor/) (Chrome or
   Edge, the FM-1 on USB): one file with your projects, patterns, presets, kits and settings. Backups made by older
   firmware restore too.
2. Open the [installer](https://bashidrum.github.io/phebus/webapp/installer/) in Chrome or Edge, connect the FM-1 by USB
   (a data cable, straight into the computer), press **Install** and allow MIDI. Updating PHEBUS keeps your projects and
   settings.

- **Android**: Chrome and a USB-C data cable work too. **iPhone and iPad**: no browser can install firmware; use a computer.
- **Back to the official firmware**: with M-VAVE's updater, M-UPGRADE; the installer page lists the steps. The official
  firmware cannot open PHEBUS's projects, so back up first.
- **An FM-1 with M-VAVE's FM1 Open** (its USB name is "FM1 Community"): put the official V15 back first with M-VAVE's
  [FM1 Workbench](https://open.m-vave.com/fm1-workbench) (**Update firmware → Restore original V15**), then install
  PHEBUS. The installer recognises FM1 Open and shows these steps.
- **If an install is interrupted**: hold **OCT−** alone while switching on for the USB rescue, then install again.

The package identity is **FM-1_926**. Every button, page and setting: [GUIDE.md](GUIDE.md).

## Build

See [BUILDING.md](BUILDING.md): the firmware (`sh build.sh`, JieLi clang; the package is `build/phebus.fwsc`), the host
tests (`sh tests/run_tests.sh`), the browser simulator (`sh web/emu/build.sh`) and the website (`sh tools/make_pages.sh`).
Every push to `ben` builds the firmware and the simulator and publishes the site, with the package as
`phebus-1.0.<build>.fwsc`.

## Credits

PHEBUS is Ben's firmware, built on the work of others. It is a fork of **[KARMA](https://github.com/eatyourgreensstudio-dotcom/karma-fm1)** by Ariel
Muchnik. KARMA is a fork of **[SLOOP](https://github.com/isod89/sloop-fm1)** by isod89, which is based on **[Felucca](https://github.com/hugelton/Felucca)** by Leo Kuroshita
(Hügelton Instruments). It uses code from:

- **[X0X](https://github.com/charlesvestal/fm1-x0x)** by Charles Vestal: the TB-303 voice (a port of Open303 by Robin Schmidt);
- **[FM-106](https://github.com/PatttF/fm-106)** by PatttF: the Juno-106 voice (after ultramaster KR-106);
- **Mutable Instruments' [Plaits and Elements](https://github.com/pichenettes/eurorack)** by Émilie Gillet: the Plaits and
  Elements models, and DaisySP for the modal resonator;
- the **LXR-02 firmware** by Erica Synths: the drum voices;
- **[Melodee](https://github.com/keremimo/melodee)** by Kerem Kilic: the second core's audio;
- **[JIANT FM](https://github.com/juanjiant-bit/JIANT)** by Juan Jiant: the USB STEMS mode;
- **[FM1 Open](https://github.com/m-vave/fm1_open)** by M-VAVE: the display panel's settings;
- msfa (Google, Pascal Gauthier) and CrispyZebra (Leo Kuroshita), as listed in [LICENSING.md](LICENSING.md).

The slower-flash-chip fix follows the finding of **ChoralRoot** 0.32 (Quixotic7) and the design of felucca-bsp #12
(Julius Vitkauskas, merged by Charles Vestal). PHEBUS's code for it is its own.

The screen font is **Terminus** (Dimitar Toshkov Zhekov, SIL OFL 1.1). The PHEBUS wordmark is drawn from TeX Gyre
Adventor Bold (GUST Font License).

## Licence

PHEBUS is free software under the GNU General Public License, version 3 only ([LICENSE](LICENSE)), with the additional
permission and the other licences listed in [LICENSING.md](LICENSING.md) and `LICENSES/`. If you share PHEBUS or
firmware made from it, share its complete source under the same licence. PHEBUS comes with no warranty.

M-VAVE and FM-1 are trademarks of their owners. PHEBUS is not affiliated with or endorsed by M-VAVE, Arturia, Elektron,
Akai, Mutable Instruments, Erica Synths, Hügelton Instruments or any of the projects above; MiniFreak, Analog Rytm and
MPC are named only to say how PHEBUS plays.

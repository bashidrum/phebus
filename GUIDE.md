# PHEBUS: the manual

PHEBUS is firmware for the M-VAVE FM-1 groovebox. It turns the FM-1 into three instruments in one box: melodic voices that work like the Arturia MiniFreak, drums that work like the Elektron Analog Rytm MKII, and effect pads that work like the Akai MPC. It is built to sit next to an MPC Sample, which does the sampling, arranging and recording.

> **Read this first.** PHEBUS is unreleased, personal firmware. Nothing in it has been measured on a real FM-1 yet: sound, timing, processor headroom and screen speed are unknown. Everything in this manual was written from the firmware's source code and checked against it and its host tests. FM-1s sold from late 2026 (the M-VAVE logo under the screen) have a slower flash chip, the UC25HQ80. PHEBUS and the installer's loader both wait for it (see [Known limits](#13-known-limits)). Save a backup before you install ([section 11](#11-backup-and-install)), then follow [The first install](#14-the-first-install).

PHEBUS is free software under GPL-3.0-only. Credits: see the [README](README.md#credits).

---

## Contents

1. [What PHEBUS is](#1-what-phebus-is)
2. [The controls and the screen](#2-the-controls-and-the-screen)
3. [A first session, ten minutes](#3-a-first-session-ten-minutes)
4. [SYNTH: the melodic voices](#4-synth-the-melodic-voices)
5. [DRUM: the drums](#5-drum-the-drums)
6. [PERFORM: the pads](#6-perform-the-pads)
7. [The STUTTER lane](#7-the-stutter-lane)
8. [Patterns A to D, recording and saving](#8-patterns-a-to-d-recording-and-saving)
9. [FX, GLO and the mixer](#9-fx-glo-and-the-mixer)
10. [Settings, MIDI and USB](#10-settings-midi-and-usb)
11. [Backup and install](#11-backup-and-install)
12. [Every gesture](#12-every-gesture)
13. [Known limits](#13-known-limits)
14. [The first install](#14-the-first-install)
15. [Credits and licences](#15-credits-and-licences)
16. [Glossary](#16-glossary)

---

## 1. What PHEBUS is

PHEBUS has four **voices**: three melodic voices and one drum voice. Each voice has its own sequencer part of up to 64 steps. On top of the four voices sit the **PERFORM** pads, effects you play on the keys like an MPC's pads, and the **STUTTER lane**, a sequencer part of the whole mix that plays stutters and the pads you recorded (FX's last category, STUT; it is not a voice).

| Voice | Head in the strip | Colour | Starts as |
| --- | --- | --- | --- |
| **1** | robot | purple | INIT JUNO: a plain saw, polyphonic. Chords |
| **2** | alien | blue | INIT ACID as a plain bass: the 303's saw, mono, an octave down, its filter opened up (CUTOFF 100), no resonance, no filter envelope. A bass |
| **3** | snake | coral | INIT JUNO: a plain saw, polyphonic. A lead |
| **DR** | crocodile | teal | the 606's 16 sounds in the kit's 16 slots |

Every voice starts dry: no FX slot, no send, no arp, no chord, no swing, an empty mod matrix. Every pattern starts 64 steps long (4 bars), the drums and the STUTTER lane too. **SAVE > PROJECT > NEW** (START NEW) puts this project back to this start; with the spare empty, the project you leave is saved as your spare first ([section 8](#8-patterns-a-to-d-recording-and-saving)). **Hold EDIT, press OCT- twice** to put one voice back to its start (RESET VOICE).

### The colour rule

Colour always means something:

- A voice's colour means "this acts on that voice": voice 1 purple, voice 2 blue, voice 3 coral, the drums teal (Ben's own colour code: teal is drums). On a voice's own pages everything is in its colour.
- White and grey mean shared: the screen acts on everything (the FX button's pages, PERFORM, the STUTTER lane, the GLO pages, the patterns).
- A yellow **M** means muted. An ice-blue **S** means soloed.
- Red is only for recording and erasing.

### Three things and nothing else

| Pillar | Works like | What you do |
| --- | --- | --- |
| **SYNTH** | MiniFreak | pick an oscillator Type, turn three macros, shape it with the filter and envelopes, add three inserts and set its sends, route the mod matrix. The same pages on every voice |
| **DRUM** | Analog Rytm MKII | pick a sound, the 16 keys are its steps, hold a step and turn a knob to lock a value on it. Every sound has the pages SRC, FLTR, AMP, LFO; the kit's effects and each sound's sends are under FX |
| **PERFORM** | MPC pad effects | hold FX and the keys are pads: stutters, half time, throws, the isolator, motion, crush, phaser, jet, vowel on the white keys; mutes, reverse, tape stop and two sweeps on the black keys; with latch |

---

## 2. The controls and the screen

### One idea per control

Ben's rule (23 Nov 2026): every control has one idea, and nothing sits on a button that has no business with it.

| Control | Its one idea | So it also does |
| --- | --- | --- |
| **EDIT** | the sound (oscillator, filter) | held: OCT- clears the voice's steps at once, OCT- again resets its sound too (SAVE + OCT- undoes either); PRESETS the voice's level |
| **ENV** | the envelopes | held: PRESETS the envelope's length |
| **LFO** | the modulation | held: PRESETS the modulation depth |
| **FX** | the effects | held: PERFORM, the effect pads; PRESETS the whole mix's effect amount (FX MIX) |
| **SEQ** | rhythm: the steps and the patterns A to D | held: rolls and retrigs, play a pattern, FILL with PLAY, clear the voice's steps and double; KNOB 4 the length in bars; PRESETS the swing |
| **ARP** | notes: the arpeggiator, the key, scale and chords | held: OCT- / OCT+ transpose the pattern; PRESETS the transpose. Held 0.4 s and let go untouched (synth voices): KEY's last page (PROG on voice 1, FOLLOW on 2 and 3) |
| **GLO** | everything global with no more obvious home | held: the mixer; PRESETS the tempo |
| **SAVE** | keep and confirm | held: store a pattern, undo, redo; the confirm everywhere |
| **REC** | record, only | nothing is ever taken away with REC |
| **SEL** | PAGE: the next page | held: nothing |
| **OCT- / OCT+** | minus and plus of whatever the screen shows | twice quickly: the octave. With something held, minus removes it |
| **MASTER** | the volume | the volume, a button held or not (the held button's broad parameter is on PRESETS) |
| **SELECT** | knob 5: the type (drums: the sound) | |
| **black keys** | only what the screen draws for them | otherwise a note, or nothing |

### How to move around: four ways, in this order

Ben's rule for the whole instrument (23 Nov 2026). Everything you reach, you reach the first way; the others are extras.

1. **Press a labelled button.** Its features show, and KNOB 1 to 4 set them. Pressing the **same button again** goes to its **next category** (EDIT: OSC, then FILT, then OSC again). A button never walks pages and never jumps to another button's things.
2. **SEL is the PAGE button.** A tap of **SEL** goes to the **next page** inside the category shown (OSC: OSC 2, OSC 3, OSC 4, then OSC again). A category with one page: SEL does nothing. **SEL's light shows it**: SEL glows whenever a tap of it would turn a page (the tab row's "2/4", the drum screen's halves, GRID's TRIG 1/2, the screensaver's scenes) and is dark where it would do nothing (a category of one page, HOME's tab, the screensaver that came by itself).
3. **The SELECT knob is knob 5: the TYPE.** On a synth page it turns that page's type (the oscillator Type, the filter's TYPE, an insert's TYPE, the LFO's WAVE, the SLICER's mode). On the drum screen it picks the sound (one of the 16); on the STUTTER lane, the PERFORM pad. It never walks pages and never sets the tempo. What it turns is written in the header, in a dark chip with a little dial: no chip, SELECT does nothing there.
4. **Long presses are shortcuts or performance layers**, never the only way to something: hold FX for PERFORM, SEQ for the rhythm (rolls, playing a pattern, the fill), ARP to transpose the pattern, GLO for the mixer, SAVE to store, undo and redo. **Button combos are the last resort**, kept only where one button is always the same and the link is obvious: a held button with OCT- / OCT+ (its minus and plus), a held button with PRESETS (its broad parameter).

The tab row above the dials always shows **the categories of the button you pressed** (the one shown filled), at the right **the page inside it** ("2/4") and, at the far right, **what OCT- and OCT+ do here** (the -/+ legend). So the next press is never a surprise.

**The steps show only on SEQ** (Ben, 23 Nov, 10:33). From the steps, with nothing held, EDIT, ENV, LFO, FX (and every other page button) open that button's real page, with its picture, and the keys play notes again. Only **while a step is held** do EDIT, ENV, LFO, FX and SEL bring that page's knobs under the steps, so a turn makes a lock: the tab row then says **LOCK:** and the page. Let go of the step and the plain steps (TRIG) are back.

### The button map

| Button | Idea | Tap (again: its next category, round) | SEL (the next page inside) | Hold | -/+ while held | PRESETS while held | SELECT turns |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **EDIT** | sound | synth: **OSC**, FILT. Drums: **SRC**, FLTR, then the kit's **KIT FLT** | OSC: OSC 2, 3, 4. FILT: FILT 2. SRC: 2/3, 3/3. FLTR: 2/2 | the PRESETS pair | - CLEAR the voice (at once; SAVE + OCT- undoes it) | LEVEL | synth: OSC the Type, FILT the filter TYPE. Drums: the sound (on KIT FLT: nothing) |
| **ENV** | envelopes | synth: **AMP**, FILT envelope. Drums: **AMP** | drums: AMP is one page | on a synth sound page: **MAP** the envelope last shown (SEL: the other); elsewhere the PRESETS pair | - REMOVE its mappings on this page | ENV LENGTH (drums: the sound's decay) | nothing (synth); the sound (drums) |
| **LFO** | modulation | synth: **LFO 1**, LFO 2, MATRIX. Drums: **LFO** | LFO 1: its sync page. Drums: LFO 2/2 | on a synth sound page: **MAP** the LFO last shown (SEL: the other); elsewhere the PRESETS pair | - REMOVE its mappings on this page | MOD DEPTH (drums: the sound's LFO DEPTH) | synth: the WAVE. Drums: the sound |
| **FX** | effects | synth: **INS**, SENDS, SLICER, then the whole mix: **MIX**, **STUT** (the STUTTER lane). Drums, the same order: **INS** (the kit's), **SENDS** (the selected sound's), **SLICER** (the kit's), **MIX**, **STUT** | INS: FX 1, 2, 3. Drums INS: one page (its MIX on KNOB 4). MIX: DELAY, REV/CHO, MASTER. STUT: one page (SEL nothing; OCT- / OCT+ its steps' pages) | PERFORM (the pads) | - every latch off, + LATCH | FX MIX | the insert TYPE on INS, the SLICER's mode (the same on the drums' kit INS and SLICER); drums, on SENDS: the sound; on STUT: the pad |
| **SEQ** | rhythm | the steps on **TRIG**, PATTERN, **A-D** (the patterns) | TRIG: 2/2. PATTERN: 2/2 (SHIFT, FILL) | white keys ROLL (drums RETRIG); F#3 G#3 A#3 C#4 play A B C D; D#4 fill bar; PLAY: FILL; K1 RATE, K2 SHIFT, K3 GATE (synth voices), K4 STEPS in whole bars | - CLEAR the voice's steps (at once), + DOUBLE; with PLAY held: + latch the fill, - let it go | SWING | nothing (synth); the sound (drums) |
| **ARP** | notes | synth: **ARP**, KEY (key, scale, chord). Drums: **CHROMATIC** (again: off) | ARP: ARP 2. KEY: KEY 2 | -/+ and PRESETS only | - / + the pattern a semitone (twice quickly: two) | TRANSP | nothing |
| **SEL** | page | **PAGE**: the next page of the category shown | | nothing | | | |
| **GLO** | global | **GLOBAL**, SYSTEM, MIDI, DEVICE | MIDI: MIDI 2, MIDI 3. DEVICE: SCREEN, LIGHTS, AUDIO, TOOLS. With the mixer held: the pans | the mixer: white keys the 16 drum sounds, F#3 to C#4 the voices; a key mutes | - CLEAR every mute and solo, + with a key: SOLO | TEMPO | nothing |
| **SAVE** | keep, confirm | **PROJECT** (this project and the spare: COPY, SWITCH, NEW), PRESETS, USER, KITS (your drum kits), PATTERNS (store A to D), TOOLS. Drums: PROJECT, KITS, PATTERNS, TOOLS (no PRESETS or USER) | | keys 1 to 4 store A to D; with a question showing: the ring | - UNDO, + REDO | | nothing |
| **HOME** | home | **HOME**, the screensaver | screensaver: the next one | nothing | | | nothing |
| **REC** | record | record / arm (synth steps, stopped: STEP REC); again: stop | | nothing more | | | |
| **PLAY** | play | start / stop (with SEQ held: the FILL) | | | | | |
| **OCT- / OCT+** | minus, plus | the screen's minus / plus (the legend says what); twice within 0.3 s: the octave | | nothing more (ghost and hard hits are the TRIG page's velocity) | | | |

### The FM-1's controls

| Control | Name in this manual | Main job |
| --- | --- | --- |
| Buttons | **PLAY**, **REC** | transport and recording (REC only records) |
| Buttons | **HOME**, **SAVE** | the HOME screen (again: the screensaver); the SAVE pages (this project and the spare, presets, user presets, kits, patterns, tools); hold SAVE: the one confirm, store, undo, redo |
| Buttons | **ENV**, **LFO**, **FX**, **EDIT**, **ARP**, **SEQ**, **GLO** | tap: the button's categories, one a press. Hold: a layer (below) |
| Button | **SEL (PAGE)** | the next page of the category shown. Held: nothing |
| Buttons | **OCT-**, **OCT+** | minus and plus of the screen; twice quickly: the octave; OCT+ is the latch, OCT- removes |
| Knob | **ALGORITHM** | choose the voice: 1, 2, 3, DRUM, on every screen; on HOME one more place past DRUM, **FX** (the whole mix's knobs: HOME, below) |
| Knob | **PRESETS** | the voice's sounds. The drums: on the drum screen the selected slot's **sound**; on HOME the whole **kit**. With a button held: that button's broad parameter (its pair, below) |
| Knob | **SELECT** | knob 5: the TYPE of a synth page; the SOUND on the drum screen. Never a page, never the tempo |
| Knobs | **KNOB 1** to **KNOB 4** | the four values on the screen, under the four dials |
| Knob | **MASTER** | the output volume, always (a button held too) |
| Keys | **key 1** to **key 16** | the 16 white keys, F3 to G5 |
| Keys | the **black keys** | F#3, G#3, A#3, C#4, D#4, F#4, G#4, A#4, C#5, D#5, F#5. A job only where the screen draws it |

SEL is the button between FX and ENV (printed SEL; in this manual **SEL (PAGE)**). SELECT is the knob.

| Key | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Note | F3 | G3 | A3 | B3 | C4 | D4 | E4 | F4 | G4 | A4 | B4 | C5 | D5 | E5 | F5 | G5 |

**Tap** means press and let go in under about 0.4 seconds without touching anything else (no knob, key, SEL or other button). A press at your normal speed is always a tap. **Hold** means keep it pressed. **FX + key 3** means hold FX and press key 3.

### One rule everywhere

| Gesture | The one way | Where |
| --- | --- | --- |
| **Undo, not questions** | (Ben: "It should only check if I want to do something, if it can't be undone with undo") whatever **SAVE + OCT-** can take back happens **at once**, with no question, and the white bar says what was done and the way back, always the same way: **VOICE 1 CLEARED. UNDO: SAVE -** (hold SAVE, press OCT-). The same for VOICE 1 RESET, DRUMS CLEARED, PADS CLEARED, INIT LOADED, U07 LOADED, 808 LOADED. SAVE + OCT- then says what came back (**VOICE 1 BACK**, DRUMS BACK, KIT BACK, PADS BACK), SAVE + OCT+ does it again (VOICE 1 REDONE); with nothing to take back: NOTHING TO UNDO. There is **one** undo: the next thing done replaces it, whichever kind it is (a kit, a voice's steps and sound, the lane's pads) | clearing a voice (EDIT + OCT-, SEQ + OCT-, SAVE > TOOLS CLEAR), resetting it (EDIT + OCT- twice), SAVE > TOOLS INIT, SAVE > USER LOAD, a turn of PRESETS (one turn, one undo: back to the sound before it, edits and all), a whole kit loaded (HOME PRESETS, SAVE > KITS LOAD, MIDI program change), clearing the lane's pads |
| **Big words** | (Ben: "would be great if when you did clear a pattern or a voice that it came up in large text that filled the whole screen") whatever **changes or erases your work** says so over the **whole screen** for **1.2 seconds**: black, the words in big letters (**VOICE 1 / CLEARED**: one size per message, 3x on one or two lines, 2x on up to three for the longer ones, clear of the edges), in the colour of what it belongs to (a voice's colour, teal for the drums and kits, white for the whole mix: patterns, the project, the PERFORM pads; red only for what is gone for good: an erased user preset or kit, CLEAR MIDI LEARN, a NEW over a kept spare), and the way back under them, large in light grey at the bottom (**HOLD SAVE + / OCT- TO UNDO**, after an undo **OCT+ TO REDO**). **Any button, key, knob or pad** takes it away at once and still does its own job. Hints stay small in the white bar (NOTHING TO CLEAR, LANE FULL, NOT ON THIS VOICE). It never covers the screensaver (the white bar shows there, as before) or a hold's ring, and a chooser's big list (below) wins over it | cleared, reset, loaded (INIT, a preset by MIDI, a kit, a user preset, a pattern), undone (VOICE 1 BACK), redone, saved, stored (PATTERN B STORED), copied or switched to the spare, a new project, a step, a lock or a lane move erased, a pattern doubled, transposed or lengthened |
| **Choosing from a list** | (Ben: "We either need a big list on screen that stays for long enough to see what you're doing and auto times out quickly enough to get out of the way") every knob that steps through **named** things shows the **big list** from its first click: the whole screen, the chosen name **large in the middle** between two thin rules, in the colour of what it belongs to (a voice's, teal for the drums, white for GLO's settings and the PERFORM effects), **two names above and two below** in grey, and its place at the bottom (**12 / 94**; a drum sound: its group, **SNARE 9 / 41**). Where the list has groups, the chosen one's **group is the heading at the top**, in the same colour, and it changes as the list crosses into the next group (a sound's or Type's engine: ACID, JUNO, PLAITS, ELEMENTS, MY SOUNDS; a drum sound's kind: KICK, SNARE ..; FACTORY or MY KITS; an FX slot type's family: MOD, SPACE, DRIVE, TONE; a progression's group). It stays while you turn and **1.5 seconds** after the last click, then the page comes back. Any other knob, a button, a key or a pad takes it away at once and does its own job. The names are as large as the list's longest one fits, never cut; a name too long for that size is one size smaller. Knobs that step through numbers (tempo, levels, MIDI channels) and settings of two (ON / OFF) show no list. Over a changed kit the first kit loaded says LOADED and the way back in the white bar, not over the list | PRESETS (a synth voice's sound on every screen of the voice, and SAVE > PRESETS' KNOB 1 and KNOB 2; the drum screen's sound; the kits elsewhere on the drums), SELECT (OSC Type, FILT TYPE, LFO WAVE, an FX slot's TYPE, the SLICER's mode, the kit's INSERT and SLICER, the drum screen's sound, the lane's pad), SAVE > USER's KNOB 1, GLO's named settings (CLICK, SYNC, MIDI IN, KNOBS, DISCO, LIGHTS, KEYS, USB AUDIO), KEY > PROG's PROG and B-SIDE |
| **Confirm** | only what undo cannot bring back (it is written to flash, or replaces something for good) asks first in a white bar, **HOLD SAVE TO ...** and what it does (HOLD SAVE TO START NEW, HOLD SAVE TO COPY TO SPARE, HOLD SAVE TO ERASE PRESET U07, HOLD SAVE TO STORE PATTERN B, HOLD SAVE TO CLEAR MIDI LEARN). **Hold SAVE** and the screen says it the same way every time: a title (what you are doing, START A NEW PROJECT), then what happens to your work (THIS ONE IS SAVED AS YOUR SPARE, or in red THIS ONE AND ITS PATTERNS WILL BE ERASED FOR GOOD); then a ring fills (about 1.3 seconds); full, it is done. The words and the ring are **red** when something is erased or replaced for good, **white** when nothing is lost (SAVE into an empty user preset; SWITCH TO SPARE; START NEW with the spare empty; a kit saved into an empty place while playing). Let go early: nothing, the question stays. Tap SAVE, press another button or leave the screen: the question goes. If SAVE is already held when the question comes (storing a pattern), the ring starts at once | SAVE > PROJECT (COPY over a used spare, SWITCH, NEW), SAVE > USER (ERASE, SAVE), storing over a used pattern, SAVE > KITS (ERASE, SAVE over a kit), GLO > MIDI 3 (CLEAR). A kit saved or erased **while playing** asks **HOLD SAVE TO STOP AND SAVE** (or STOP AND ERASE), and the hold screen says **THIS WILL STOP THE AUDIO** under its title: the kit is written with the interrupts off, so the sound, the sequencer, MIDI clock and USB are held for as long as the flash takes (up to about 2.75 seconds on the slower chip). Held to the end, the transport stops and then the kit is written; let go and nothing happens. The question stays when the button that asked is let go, so SAVE can be held after it |
| **Minus and plus** | a **tap** of OCT- or OCT+ is the screen's minus or plus, at once; the legend at the right of the tab row says what (**[-] STEPS [+]**, **[-] RESO [+]**). No legend: a tap does nothing there | every screen (table in [section 12](#12-every-gesture)) |
| **Octave** | **OCT- or OCT+ twice within 0.3 seconds**: the octave down or up (both at once: 0). The second tap takes back what the first did. The one double press, Ben's choice | everywhere nothing is held; on the drums' CHROMATIC its keys' octave. On pages where a tap loads something (SAVE > PRESETS, SEQ > A-D while stopped) a single tap waits out the 0.3 seconds before it loads |
| **Remove** | **OCT- with the thing held**: a step (its note or hit), a lock, a key's note or drum sound from the whole pattern, a pad's latch; with EDIT held the whole voice (at once; SAVE + OCT- undoes it). Where presses go further each time, the legend names what the next one does: EDIT held **CLEAR**, then **RESET** (a synth voice), then no minus; a step held **LOCK** (the knob last turned), **LOCKS** (every lock of the step), **STEP** (the step itself) | the steps, the sound pages, PERFORM, EDIT |
| **Keep a layer open** | hold its button until its screen shows (about 0.4 seconds) without touching anything, then let go: it stays and **LOCK** shows. Touch a knob, a key, PRESETS, SEL or another button while holding and it closes when you let go instead. The same button again or HOME only lets it go; any other button lets it go **and does its own job** (a page button opens its page). PLAY, REC, OCT- and OCT+ keep it open; in the kept mixer SEL shows the pans, as with GLO held; with SEQ kept open PLAY starts and stops (the fill is PLAY with SEQ held) | every layer |
| **Latch** | **OCT+** with the thing held (or the thing pressed with OCT+ held). Press it again to let it go; STOP ends every latch | PERFORM pads, the FILL (SEQ + PLAY) |
| **PRESETS pair** | hold a button and turn PRESETS: its broad parameter, from where it is (PRESETS is an encoder: nothing jumps), named in the header's chip, its value large where the held button has only its PRESETS pair and in the white bar elsewhere ("SWING 24") | FX, SEQ, ARP, EDIT, ENV, LFO, GLO |

Nothing is deeper than a hold. Pressing a button again goes to its next category: there is no timing in it, so it is not a double press. The octave's double tap is the one exception.

### The times, all of them

| Time | Means |
| --- | --- |
| under 0.4 s | a tap (a button's categories), nothing else touched, always |
| 0.4 s | the one hold time. A held button's layer shows, and from that moment it stays open when you let go, if nothing else was touched. Turn a knob, play a key, turn PRESETS or press SEL or another button while holding and it shows at once and closes when you let go. A held step's other steps light. The one exception: ARP on a synth voice, which goes to KEY's last page instead of staying open |
| 0.3 s | OCT- or OCT+ again within this of its first press: the octave (the first tap acts at once; the second takes it back). On a load page the first tap waits this long and acts only if no second tap comes |
| 1.3 s | the confirm ring (SAVE held with a question showing, from its press): the action happens as the ring closes |

There is one hold time, 0.4 seconds (Android's long press), and every cue on the screen or the lights appears only once what it promises is already true: when a hold screen shows, letting go keeps it.

On most screens a single tap acts at once, and a second tap within 0.3 seconds takes it back and changes the octave. Where a tap loads something (SAVE > PRESETS on a synth voice, SEQ > A-D while stopped), taking it back could not bring an edited sound back, so there the tap waits out the 0.3 seconds and acts only if no second tap comes. A double tap there loads nothing. Pressing another button first makes the waiting tap act at once.

### Tap and hold: the layers

Tap a button for its categories. Hold it and the keys, knobs, OCT- / OCT+ and PRESETS do something else for as long as you hold it. That is a **layer**: a performance layer or a shortcut to something that also has a page. Every layer shows, in the same frame: the button in the header's tag, **the PRESETS pair** in the header's chip, a line under it saying what it does with the **-/+ legend** at its right, the keys' jobs (tiles, and the **black-key strip** where black keys have jobs), and the knobs' dials.

| Hold | Layer | Keys | Knobs | -/+ | PRESETS | Its normal home too |
| --- | --- | --- | --- | --- | --- | --- |
| **FX** | PERFORM | pads | the last pad's | - latches off, + latch | FX MIX | performance |
| **SEQ** | RHYTHM | white: ROLL (drums RETRIG); F#3 to C#4: play A to D; D#4: fill bar; PLAY: FILL | RATE, SHIFT, GATE (synths), STEPS (in bars) | - clear, + double | SWING | SEQ's PATTERN and A-D pages |
| **ARP** | NOTES | nothing | nothing | the pattern a semitone | TRANSP | KEY 2's TRANS |
| **GLO** | MIX | white keys: the 16 drum sounds; F#3 G#3 A#3 C#4: voices 1, 2, 3, the drums. Tap: mute; OCT+ held + key: solo | levels (SEL: pans) | - clear every mute and solo; + held with a key: solo | TEMPO | performance |
| **SAVE** | SAVE | keys 1 to 4: store A to D | | undo, redo | | SAVE > PATTERNS; the confirm |
| **EDIT** | VOICE | nothing | nothing | - clear the voice (at once), again: reset it | LEVEL | the mixer's levels |
| **ENV** | MAP (on a synth sound page; elsewhere ENVELOPE, PRESETS only) | nothing | the envelope's amounts onto them | - remove; SEL the other envelope | ENV LENGTH | the MATRIX |
| **LFO** | MAP (on a synth sound page; elsewhere MODULATION, PRESETS only) | nothing | the LFO's amounts onto them | - remove; SEL the other LFO | MOD DEPTH | the MATRIX |
| **SEL**, **HOME**, **REC** | none | | | | | |

While you hold a button (a layer, OCT- or OCT+), a step, a key or a pad, **every button and key that does something with it lights, and every other one goes dark** (the backlight too): the lights show the hidden controls. A layer button's lights change with its hold screen, from about 0.4 seconds (at once if you touch a knob or a key), so a tap flashes nothing. Step keys work the same way: a tap that adds or removes a step changes that key's light only; hold it about 0.4 seconds (or turn a knob while holding it) and the other steps light. A button that is dark does nothing with what you hold. A question waiting for the confirm lights SAVE alone (it pulses). See "The lights" below.

A layer shows after about 0.4 seconds, so a tap never flashes it; touch a knob or a key while holding and it shows at once. **When it shows by itself, it is kept**: let go without having touched anything and it stays open, and the line under the header says **LOCK**. If you used anything while holding (a knob, a key, a pad, PRESETS, SEL or another button), it closes when you let go. (Exception: ARP on a synth voice, held and let go untouched, opens KEY's last page instead, and while you hold it the line under the header says so: **LET GO: PROG** on voice 1, **LET GO: FOLLOW** on voices 2 and 3. On the drums ARP held does nothing: no layer shows, nothing is kept, the keys play.) A kept layer goes with any other button, and that button does its own job; the same button again or HOME only closes it. PLAY, REC, OCT- and OCT+ keep it.

### PRESETS with a button held

Hold a button and turn **PRESETS**: that button's broad parameter (its pair) moves from where it is, a click at a time (quicker when turned fast). PRESETS is an encoder, so nothing jumps. While a button is held PRESETS browses no sounds. **MASTER is only ever the volume**, a button held or not (Ben: "the master pot makes the level jump"): it is a pot with end stops, so it stays with the volume alone.

| Hold | PRESETS turns | Exactly |
| --- | --- | --- |
| **FX** | **FX MIX** | the whole mix's effect return, 0 to 100 %: how much of the shared delay, reverb and chorus comes back into the mix. The sends into them (and PERFORM's throws) are untouched, so tails run on. at 100 % the returns are as set; at 0 % the mix is dry exactly |
| **SEQ** | **SWING** | the selected voice's pattern swing (as PATTERN's KNOB 3) |
| **ARP** | **TRANSP** | the selected synth voice's transpose (KEY 2's TRANS, -24 to +24) |
| **EDIT** | **LEVEL** | the selected voice's level (the drums: the drum voice's) |
| **ENV** | **ENV LENGTH** | every stage of the selected synth voice's amp envelope (attack, decay, release; sustain is a level) longer or shorter together, from a quarter to about four times; a scale, the stored values never change. The drums: the selected sound's decay; on a CLASSIC sound its tone's DECAY and its noise's NS DEC together (so hats, claps, cymbals and the shaker follow), as HOME's DECAY does |
| **LFO** | **MOD DEPTH** | the selected synth voice's modulation: every matrix amount from the LFOs and the envelopes (the six fixed cells and the free ones) scaled from none to about twice; the stored amounts never change. The drums: the selected sound's LFO DEPTH |
| **GLO** | **TEMPO** | the tempo (as GLOBAL's KNOB 1) |

FX MIX, ENV LENGTH and MOD DEPTH are performance settings: not saved with the project (power-on and NEW: as stored). On the simulator: **Shift + Left / Right** turn PRESETS, so a button can be held on the keyboard at the same time; **Page Up / Page Down** (or **\\** and **`**) turn MASTER.

### The black keys

A black key does something **only where the screen draws it**, in the two-row strip under the header (F#3 to F#4 above, G#4 to F#5 below; PERFORM puts all eleven on one row, short names). Elsewhere it is a note on a synth voice, or nothing. The strip shows on: PERFORM (its mutes and four extras), hold SEQ (A B C D BAR), the mixer (the four voices on F#3 to C#4), ARP's KEY pages with a chord mode or KEYS PROG on (3RD 7TH SUS4 9TH INV, and BORROW on F#5; held: lit). On the steps (a synth voice's GRID, the drum screen and the STUTTER lane) F#3, G#3, A#3 and C#4 are the **page tiles**, drawn under the steps (BAR 1 to BAR 4; on the drum screen and the lane 1 to 4 at the right, under the title): see [the GRID](#the-grid-steps-on-the-keys).

### The screen

Every screen has the same frame, top to bottom:

1. **The header.** A boxed **tag** says what the screen acts on: **1**, **2**, **3** (a synth voice), **DRUM**, **HOME**, **MIX** (the whole mix: FX's MIX pages and its STUTTER lane, white, with the page or STUTTER as the title), **GLO** (settings), **REC**, or on a layer the button you hold (**FX**, **EDIT**, **ENV**, **LFO**, **ARP**, **SEQ**, **GLO**, **SAVE**). Then the title (the sound's name, the kit, the page or the layer; hold SAVE says PATTERNS) or, where SELECT turns something, **the SELECT chip** in its place (on a layer: **the PRESETS chip**, its pair: FX MIX, SWING, TRANSP, LEVEL, LENGTH, DEPTH, TEMPO, filled for a moment as PRESETS turns): a little dial and the value SELECT turns (LP 24, ACID, DIST, SINE, SNARE, 1/4), on the dark shade of the voice's colour, filled for a moment as you turn it. Then the tempo, a play or stop symbol, four beat lights (beat 1 red only while recording), a red disc while recording or a small white **unsaved dot**, and the battery. While a fill is on, **FILL** shows inverted in white in the beat lights' place; while PERFORM pads are latched, **PF** and how many (both: F+P and how many). The title or the chip stays.
2. **The body.** What the screen is about: the steps, a graph, the pads. Where black keys have jobs, the **black-key strip** is its top two rows.
3. **The tabs** (on every page screen, the steps, the drum screen and the lane): the categories of the button you pressed, the one shown filled, "2/4": the page inside it (SEL's), and at the far right the **-/+ legend**: a boxed minus, the word, a boxed plus (**[-] STEPS [+]**), what a tap of OCT- and OCT+ does here; no legend, a tap does nothing. On FX the voice's categories come first in the voice's colour, then a divider and **MIX STUT** in white: the whole mix (on the whole-mix screens the voice's names are grey too). Each category has one fixed short label, the same on every screen and never cut (the list is in the Dictionary, section 16). When the row does not fit beside the page count and the legend, the legend drops its word first (its boxed minus and plus stay), then the page count goes; on SAVE's six categories the legend goes last. With a step held on a synth voice's steps: **LOCK:** and the page. On a layer, the line under the header says what it does now, with the legend at its right; a message shows there as a white bar.
4. **The dials.** Four dials, one over each knob: the name above, a thin bar under it the column's width showing where the value is (from the middle for a mapped amount; a choice with no position: the bar's dark track alone), and the value under that, across the whole column: up to three characters in large letters, longer ones (up to seven) in a tall face, so a value is never cut and never runs into the next one. The knob you are turning has its name inverted and its value underlined. A grey value does nothing in the current setting. A value **locked** on the step you hold is drawn **inverted**. A short message replaces the dials as a white bar.
5. **The strip.** The four voices' heads, numbered 1 2 3 DR. The selected voice is underlined and its number is in its colour. A yellow **M** means muted, an ice-blue **S** soloed, a red dot recording. On HOME the strip has a fifth place after DR, **FX** (ALGORITHM fully right), underlined in white-grey when picked.

### HOME: three zones

Tap **HOME**. The header says **PATTERN A** (to D) while a pattern plays, otherwise PHEBUS. The body has a deck and three zones, one per pillar:

| Part | Shows |
| --- | --- |
| **deck** | BAR and the bar of the selected voice's loop; a strip of the **FLOW** backdrop, a band per voice in its colour that swells as that voice gets louder (it flows while something plays and stands still otherwise), with a **>** after it: HOME again opens it full screen; the patterns **A B C D**: the one playing filled white, the one asked for next outlined white, the stored ones outlined grey |
| **SYNTH** | the three melodic voices side by side: each sound's name in its voice's colour, with **M**, **S** or a red dot, and under it a 4 px bar of the 16 steps in view (a note in the voice's colour, a tie dim, an empty step grey, the step playing white). **The selected voice's name is inverted.** A muted voice's name is grey |
| **DRUM** | DRUM (inverted when the drums are selected), M or S for the drum voice, the kit's name while the 16 slots are the kit you loaded, **CUSTOM** once one differs, how many sounds the mixer has muted (yellow M and a number) or soloed (ice-blue S), the selected sound's name, and the 16 steps in view: a step with the selected sound's hit in teal, with other sounds' hits dim teal, with only muted sounds grey, the step playing underlined white |
| **PERFORM** | **PERFORM** (inverted on HOME's FX place), **LANE ON** or **LANE OFF** for the STUTTER lane, at the right **FX>STUT** in grey (where the lane lives: FX, its STUT category) or, while pads are latched, their names in white (or "3 LATCHED" when the names do not fit), and the lane's 16 steps in view: a step any move plays over grey, a move drawn as one bar, the step playing underlined |

**ALGORITHM on HOME** has five places: **1**, **2**, **3**, **DR** and, turned on past DR (fully right), **FX**. The strip at the bottom of HOME shows all five, the four voices spaced as on every page and FX as a small mark of three sliders at the right; FX is underlined in white-grey while it is picked (the drums stay selected under it: the keys and PRESETS are the drums'). Off HOME, ALGORITHM stops at DR.

On a voice (1, 2, 3 or DR) the HOME knobs play that voice while it plays, in its colour:

| Knob | Does |
| --- | --- |
| **KNOB 1 CUTOFF** | the voice filter's cutoff (on the drums: the kit's FILTER, EDIT's KIT FLT) |
| **KNOB 2 DECAY** | how long a note lasts. A synth voice: the amp envelope's DECAY. All the way right the dial reads **SUSTAIN**: the note holds while the key or step does (the envelope's SUSTAIN is on). Turn left from there and SUSTAIN goes to 0: the note dies away over the DECAY time shown, shorter as you turn left. Turn back to the top and it holds again (SUSTAIN full). On the drums: the selected sound's decay, on every kit; on a CLASSIC sound its tone's DECAY and its noise's NS DEC move together (hats, claps, cymbals and the shaker are noise), and the dial shows the tone's (the noise's on a sound with no tone) |
| **KNOB 3 SLICER** | the voice's own SLICER (on the drums: the kit's). Fully left **OFF**. One click right switches it on at DEPTH **0**, the type it had (STUT the first time); further right the DEPTH up to **100** |
| **KNOB 4 SPICE** | the voice's SPICE (on the drums: theirs), 0 to 100, the same as its TRIG 2/2 page |

LEVEL is not on HOME: it is on the mixer (hold GLO) and hold EDIT + PRESETS.

On **FX** the knobs act on the whole mix, in white and grey:

| Knob | Does |
| --- | --- |
| **KNOB 1 LANE** | the FX sequence (the STUTTER lane) **ON** (turn right) or **OFF** (turn left), its moves kept |
| **KNOB 2 FILTER** | a DJ filter on the whole mix: the centre **OFF** (clean), left a low-pass closing (**LP**), right a high-pass opening (**HP**) |
| **KNOB 3 SPACE** | throws the whole mix into the delay and the reverb, 0 to 100 (as PERFORM's ECHO and VERB pads do; a pad held higher wins) |
| **KNOB 4 FOLLOW** | FOLLOW for voices 2 and 3 together, **ON** or **OFF** (their CLASH, BASS and PEDAL stay as set on ARP > KEY > FOLLOW). If only one of them has it on, the dial says **V2** or **V3** |

**Tap FX** on the FX place: the FX step sequencer (FX's STUT). HOME brings you back to the FX place.

All four values are in the same tall face as on every page. FILTER, SPACE and FOLLOW are kept with the project (FILTER and SPACE are the project's, not a pattern's); LANE as the lane's ON always was. On HOME, **PRESETS** browses the selected voice's sounds (the drums: whole kits) and **HOME** again opens the screensaver, HOME's second category ([section 10](#10-settings-midi-and-usb)). SELECT does nothing on HOME. The tempo is set in one place: **GLO > GLOBAL, KNOB 1 BPM**; every header shows it.

---

## 3. A first session, ten minutes

This takes you from a new project to a saved groove. Start with **SAVE > PROJECT > NEW** (tap SAVE once, turn KNOB 4 one click: HOLD SAVE TO START NEW shows; hold SAVE until the ring fills) if the FM-1 has something on it already. With the spare empty, what was there is saved as your spare first, and SWITCH brings it back later.

**1. A drum pattern (two minutes).**

1. Turn **ALGORITHM** to **DRUM** and tap **SEQ**. The drum screen opens: the 16 white keys are the steps of the selected sound.
2. Turn **SELECT** until the header's chip says **KICK** (you hear each sound as you pass it). Tap keys **1, 5, 9 and 13**: four kicks.
3. Turn **SELECT** to **SNARE**. Tap keys **5 and 13**.
4. Turn **SELECT** to **HAT**. Tap keys 3, 7, 11 and 15.
5. Press **PLAY**.

**2. Lock a hit (one minute).** Turn **SELECT** back to the snare. **Hold key 13** (the second snare), tap **ENV** to show the AMP page, and turn **KNOB 2** (DECAY) right. Let go. Only that snare is longer: its value was drawn inverted while you held it, and its step now has a small black square. To take the lock off, hold the step and press **OCT-** (minus removes: again, every lock; again, the hit itself). Let go of the step: the plain steps are back.

**3. A bass line (two minutes).** Turn **ALGORITHM** to **2** (the ACID bass). You stay on the GRID, now voice 1's. Press **PLAY** to stop. Tap **REC**: the title reads STEP REC and a red frame marks the step the next note goes on. Play a note on the keys: it lands on that step and the frame moves on. Press **SEQ** for a rest (rhythm), **ARP** to tie the note before (a note matter). OCT- / OCT+ move the red frame a step; twice quickly, the octave. Tap **REC** to finish. Press **PLAY**.

**4. Open the filter (one minute).** Tap **HOME**. While it plays, turn **KNOB 1 CUTOFF** and **KNOB 2 DECAY** (left from SUSTAIN: shorter notes). For the full filter page tap **EDIT** twice (OSC, then FILT): KNOB 2 is RESO, and **SELECT** turns the filter's TYPE. After a turn of RESO, **OCT- / OCT+** step it one fine step at a time (the legend says [-] RESO [+]).

**5. A chord track (two minutes).** Turn **ALGORITHM** to **1** (JUNO, polyphonic). Tap **SEQ** for its GRID, stop the song and tap **REC**. Hold three keys together and let go: the chord goes onto the step when the last key comes up. Write four chords, using **SEQ** for rests. Tap **REC** to finish and press **PLAY**.

**6. PERFORM pads, played and recorded (one minute).** While it plays, tap **REC** (recording starts at once). **Hold FX**: the keys are now pads. Press **key 3** (the **1/4** pad) for a beat, then **key 9** (**ISO LO**: only the lows) and **C#4** (**KICKS**: the kicks out) together. Let go of FX and tap **REC** to stop. The pads you played are now in the STUTTER lane and play back every loop: tap **FX** until **STUT** is lit to see them (on voice 1: five taps). On HOME, turn **ALGORITHM** fully right to **FX**: **KNOB 1 LANE** switches them off and on, and a tap of **FX** there opens the lane.

**7. Save (one minute).** Stop the song. The working project saves itself a moment later: the white unsaved dot in the header goes out. To keep this groove as pattern A, **hold SAVE** and press **key 1**. To play pattern A again later, **hold SEQ** and press **F#3** (the first black key, drawn as A), or tap SEQ until **A-D** shows and turn KNOB 1.

**8. Two live moves.** While it plays, **hold SEQ and PLAY** for a fill (OCT+ with them keeps it on). **Hold FX and turn PRESETS** to pull the whole mix's effects back to dry and in again.

---

## 4. SYNTH: the melodic voices

### The sound chain

Every synth sound is one chain of five stages, in signal order, the same on every voice whatever its Type:

**OSC** > **FILT** > **ENV** > **FX** > **MOD**

The oscillator makes the sound, the filter shapes it (before the amp, so a ringing filter dies with the note), the amp envelope shapes its level, three insert slots colour it and its sends feed the whole mix's delay, reverb and chorus, and the mod matrix moves it.

| Button | Its categories (again: the next, round) | SEL: the pages inside |
| --- | --- | --- |
| **EDIT** | **OSC**, **FILT** | OSC 1 to 4; FILT 1, 2 |
| **ENV** | **AMP**, **FILT** (the filter's own envelope) | one page each |
| **LFO** | **LFO 1**, **LFO 2**, **MATRIX** | LFO 1: LFO, its sync page |
| **FX** | **INS**, **SENDS**, **SLICER** (this voice, its colour), then **MIX** (the whole mix, white) | INS: FX 1, 2, 3. MIX: DELAY, REV/CHO, MASTER |
| **SEQ** | the steps: **TRIG**, **PATTERN**, **A-D** | TRIG 1/2, 2/2; PATTERN 1/2, 2/2 (SHIFT) |
| **ARP** | **ARP**, **KEY** | ARP, ARP 2; KEY, KEY 2 |
| **SELECT** | the page's TYPE: OSC the Type, FILT the filter TYPE, FX 1 to 3 the insert TYPE, SLICER its mode, LFO 1 and LFO 2 their WAVE. ENV, SENDS, MATRIX, ARP, KEY have none: SELECT does nothing there | |

On a sound page the keys play notes. Each page shows its subject large in the voice's colour and draws what the knobs do: the wave, the filter's response and its envelope's sweep, the envelopes, the FX slots, the LFOs, the matrix grid.

### Pages

| Page | SELECT | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- | --- |
| **OSC 1/4** | **TYPE** (26) | macro 1 | macro 2 | macro 3 | the Type's 4th control |
| **OSC 2/4** | TYPE | **OCT** (-3 to +3) | **TUNE** (-99 to +99 cents) | **GLIDE** | **GL MODE** (RATE: GLIDE is the time an octave takes; TIME: the time any glide takes) |
| **OSC 3/4** | TYPE | the Type's 5th control | **VOICE** (POLY, MONO, LEG, UNI) | **DETUNE** (unison spread) | **PRIOR** (LAST, LOW, HIGH) |
| **OSC 4/4** | TYPE | **ALLOC** (ROT: notes take the voices in turn; REUSE: the nearest free one) | | | |
| **FILT 1/2** | **TYPE**: LP 24, LP 12, BP, HP | **CUTOFF** | **RESO** | **ENV** (how far the filter's envelope moves it, either way) | **DRIVE** |
| **FILT 2/2** | TYPE | **KEY** (the cutoff follows the note) | **LINK**: AMP or OWN | | |
| **ENV** AMP | | **ATTACK** | **DECAY** | **SUSTAIN** | **RELEASE** (times in MS under a second, then S, as 1.2S; SUSTAIN in %; both envelopes) |
| **ENV** FILT | | **ATTACK** | **DECAY** | **SUSTAIN** | **RELEASE** (the filter's own envelope) |
| **FX 1**, **FX 2**, **FX 3** | **TYPE** | TIME | DEPTH | AMOUNT (named by the type) | |
| **SENDS** | | **DELAY** | **REVERB** | **CHORUS** | |
| **SLICER** | **SLICE** (its mode) | **PAT** | **RATE** | **DEPTH** | |
| **LFO 1** | **WAVE** | **RATE** | **PHASE** | **FADE** | **POL** |
| **LFO 1** sync | WAVE | **SYNC** | **TRIG** (NOTE, FREE, PATT) | **E SYNC** (both envelopes in note values) | |
| **LFO 2** | **WAVE** | **RATE** | **SYNC** | **TRIG** (NOTE, FREE, PATT; FREE to start) | |
| **MATRIX** | | **SOURCE** (row) | **DEST** (column) | **AMOUNT** | **CLEAR** (on AS1, AS2: **TARGET**) |

### The oscillator

**SELECT** on any OSC page picks the **Type** from one list of 26, the same on every voice: ACID (the 303), JUNO (the Juno DCO), the Plaits models (VA, VA VCF, FOLD, PHASE D, 2-OP FM, WAVETABLE, TERRAIN, ADDITIVE, CHORD, STR MACH, SWARM, FORMANT, CHIPTUNE, STRING, MODAL, NOISE, KICK, SNARE, HI-HAT) and the Elements models (BOUNCE, PLUCKED, BOWED, BLOWN, OMINOUS). KNOB 1 to 3 are its three macros and KNOB 4 its fourth control, renamed for each Type (VA: DETUNE, SQUARE, SAW; ACID: WAVE, ACCENT, SLIDE; JUNO: WAVE, PW, SUB). Turning TYPE changes only the oscillator: the filter, envelopes, FX and voice stay. Another engine's Type starts its macros at plain defaults. ACID plays one note at a time, JUNO up to six, the heavy models (STR MACH, STRING, BOWED, BLOWN, OMINOUS) one. On the FM-1, voices 1 and 2 cannot play STRING, so SELECT skips it there; voice 3 has all 26 ([section 13](#13-known-limits)). Plaits' 6-OP A, B, C, SPEECH and PARTICLE are no longer in PHEBUS: a project, pattern or user preset that used one plays VA there instead. For vowel sounds, a **VOWEL** FX slot is a formant filter on any Type ([FX](#fx-inserts-and-sends)).

### The filter

One resonant filter on every voice: a four-pole ladder whose TYPE gives 24 or 12 dB low-pass, band-pass or high-pass. On ACID and JUNO, LP 24 is their own ladder (the 303's, the Juno's IR3109); the line under the filter's name says which. RESO at the top self-oscillates. DRIVE pushes the sound into it. KEY at 100 % follows the note exactly.

**LINK** chooses the filter's envelope: **AMP** follows the amp ENV (one envelope for level and tone, the MiniFreak's quick way) or **OWN** uses its own ADSR on ENV's FILT page. While it is linked, that page shows the amp values in grey; turning any of its knobs makes it OWN, starting from the amp values (FILTER ENV: OWN).

**LFO SYNC TRIG**: NOTE restarts the LFO at each new phrase, FREE never restarts it, PATT restarts it each time the pattern comes round to step 1.

### FX: inserts and sends

**FX** first opens this voice's own effects, in its colour: **INS** (SEL: FX 1, FX 2, FX 3), then **SENDS**, then **SLICER**; one more press is **MIX** and the next **STUT**, the whole mix's effects and its stutter lane, in white ([section 9](#9-fx-glo-and-the-mixer)). Three **insert** slots in series after the filter, all OFF to start. **SELECT** picks a slot's TYPE; its knobs are named by the type:

| Type | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| **PHASER**, **FLANGE** | RATE | FDBK | MIX | |
| **DIST**, **SOFT**, **HARD**, **FOLD**, **FUZZ** | TONE | DRIVE | MIX | |
| **CRUSH** | RATE | BITS | MIX | |
| **EQ** | LOW | MID | HIGH (-12 to +12 dB) | |
| **VOWEL** | VOWEL (U O A E I, and between) | RESO | MIX | RATE (KNOB 4: OFF, or a sweep through the vowels and back in 1/4 to 4/1) |

A voice can have one FLANGE; SELECT skips it when another slot has it.

**VOWEL** is PERFORM's VOWEL pad as a voice's own formant filter: three resonant peaks on the first three formants of the vowel, morphing smoothly as VOWEL turns from U through O, A and E to I. RESO narrows the peaks. RATE sweeps from the vowel VOWEL is on to I and back over the span, on the song's beat while it plays and at its tempo while stopped; OFF keeps it still. The picture draws the three peaks over the five vowels, the one heard in white, and moves with the sweep. Every knob locks on a step, as any slot's.

**SENDS** (after FX 3): how much of this voice goes to the whole mix's **DELAY**, **REVERB** and **CHORUS**, 0 to start. A voice has three inserts and all three sends at once. The delay's time, the reverb's size and the chorus's rate are not on any voice page: they are FX's MIX pages ([section 9](#9-fx-glo-and-the-mixer)).

### The mod matrix

LFO's last category is a grid of 7 sources (rows) by the destinations (columns), six columns in view at a time; the view slides with the cursor.

- **Sources**: LFO 1, LFO 2, AENV (amp envelope), FENV (the filter's envelope), PENV (a fast pitch fall at each note's start), VEL, KEY.
- **Destinations**: PIT, M1 M2 M3 (the macros), CUT, RES, LVL (only ever down), PAN, FX 1 FX 2 FX 3 (each insert slot's AMOUNT), then one column for **each parameter mapped** (three letters: ATK, FAT for the filter envelope's attack, DRV, L1R and L2R the LFOs' rates, 1T for FX 1's first knob, E4 for the Type's fourth control ...) and a last **+** column to make another (KNOB 4 TARGET picks its parameter, any lockable sound value; one column a parameter).

A filled square is a positive amount, an empty one negative, bigger for more. Six cells are the routings shown on other pages too: LFO 1 > PIT, LFO 1 > CUT, LFO 1 > LVL, FENV > CUT (FILT's ENV), PENV > PIT, KEY > CUT (FILT 2's KEY). Besides them a voice holds **19 cells**, on any columns; one more says **MATRIX FULL: 19 CELLS** and nothing changes. A voice can map up to 19 different parameters (every cell on its own). PIT, M1 to M3, CUT and RESO move each note with its own envelopes; every other column moves the whole voice, with the envelopes and velocity of the note started last.

### Mapping: hold LFO or ENV

On any of a synth voice's sound pages (OSC, FILT, ENV, FX, SENDS, SLICER, LFO, MATRIX), **hold LFO** (or **ENV**) and turn a knob: the page stays where it is, and the knob's dial now shows how much the LFO moves it.

- **Which LFO, which envelope**: the one you looked at last (LFO 1 if none yet; the amp envelope if none yet). The tab row says **MAP LFO 1** (outlined), and what **SEL** flips to: tap SEL while holding for the other one.
- **The dials**: each knob's amount from that source, right +, left -, back to 0 removes it. A set amount is **boxed** in the voice's colour (a lock is inverted; a map is boxed); 0 is grey; a knob that cannot be mapped is dark grey "--" and a turn says so (CUTOFF: NOT MAPPABLE, ATTACK: NOT FROM ITSELF).
- **OCT-** while holding removes every mapping from that source on this page (SAVE + OCT- brings them back). PRESETS is still LFO's MOD DEPTH and ENV's ENV LENGTH.
- **One source of truth**: each amount is a cell of the MATRIX. CUTOFF and RESO are the CUT and RESO columns, the OSC page's three macros M1 to M3, TUNE the PIT column (vibrato), an insert's AMOUNT its FX column; every other knob gets a column of its own. LFO 1 on CUTOFF is the same value as LFO 1 > CUT on the grid; the FILT envelope on CUTOFF is FILT's ENV knob.
- **Not mappable**: TYPE, OCT, GL MODE, VOICE, PRIOR, ALLOC, the filter's ENV, KEY and LINK (modulation amounts and switches), the LFO's POL, SYNC, TRIG, E SYNC, LFO 2's SYNC and TRIG, the SLICER's PAT and RATE, the MATRIX page's knobs. An envelope cannot move its own times and level. An LFO may move its own RATE, PHASE and FADE.
- **Outside the hold** a knob something moves has a small **wave** under its dial.
- Velocity and key: on the MATRIX page only. On HOME, the steps and every other page, holding LFO or ENV is the PRESETS pair. On the drums' sound pages holding LFO maps too (section 5, "Hold LFO on a drum sound"); holding ENV there stays the PRESETS pair.

### The GRID: steps on the keys

**Tap SEQ** for the selected voice's GRID (its steps; they show only on SEQ). The 16 white keys are the 16 steps of the page shown. They play nothing. Under the steps: a line about the step held or under the cursor, the tab row (the categories of the last button pressed) and the dials.

| You do | Result |
| --- | --- |
| **tap an empty step** | it is set with the **pen** (the last note or chord you played, or TRIG's KNOB 1) at velocity 100; you hear it |
| **tap a set step** | a quick tap (under 0.4 seconds) clears it when the key comes up; held 0.4 seconds or more, or with a knob turned while holding it, it stays |
| **hold a step** | the step is selected: the line shows STEP n HELD, its note and its locks |
| **hold a step and turn a knob on a sound tab** | that value is **locked** on the step (drawn inverted; the tile gets a small square) |
| **hold a step + OCT-** | minus removes: on TRIG the step itself (its note, locks, nudge, condition); on a lock view the lock of the knob last turned, again every lock, again the step |
| **EDIT**, **ENV**, **LFO**, **FX**, nothing held | that button's real page (the steps go, the keys play notes) |
| **EDIT**, **ENV**, **LFO**, **FX**, **SEL**, a step held | the lock view: that page's knobs under the steps (the tab row says LOCK: and the page); let go of the step: TRIG again |
| **SEQ** | TRIG; again PATTERN (GATE DIV SWING STEPS; SEL: SHIFT); again A-D (the patterns, drawn as four tiles); again TRIG |
| **SELECT** | the TYPE of the page shown (a step held: locked on it, where it can be) |
| **black keys 1 to 4** (F#3 G#3 A#3 C#4) | the **page tiles** BAR 1 to BAR 4 under the steps, as many as the pattern has: a key shows that bar. Its light: lit for the bar in view, blinking for the bar the playhead is on, dim for the others. The other black keys do nothing here |
| **OCT-**, **OCT+** tapped (nothing held) | the page of steps before or after; OCT+ on the last page adds a copy of it (up to 64 steps). On A-D: the pattern before or after. Twice quickly: the octave |

**TRIG** with a step held: KNOB 1 NOTE (by scale degrees), LEN (in steps; the steps after become ties), VEL, COND (-, FILL, NOFL, CHNC; a voice with any FILL or NOFL step plays its own steps in a fill, AUTO or STEPS). TRIG 2/2 (SEL): FLAG (-, ACC, SLD, A+S), RETRIG (x1 to x4: the step repeated in its time), NUDGE. A note recorded live shows its LEN to a tenth of a step (1.6) and a thin bar over the steps it is held across; LEN on it moves a step a click (down to 0.1, up to the pattern's length) and writes no ties; its NUDGE is where it was played; RETRIG on it makes it a plain step note (one step, retriggered). With nothing held: NOTE (the pen), STEP (the cursor), HIT (right sets the cursor's step, left clears it), VEL.

**Locks.** The Rytm's way: hold a step, turn whatever is on the knobs. The page buttons and SEL change the page while you hold it (the lock view), so you can lock the cutoff, tap ENV and lock the decay in one hold. SELECT with a step held locks the page's type where it can (the filter's TYPE, the LFO's WAVE, the SLICER's mode); the oscillator Type, an FX slot's TYPE, VOICE, PRIOR and the matrix's cursor cannot be locked (TYPE: NOT LOCKABLE). A voice holds **24 locks**.

**SPICE.** On TRIG 2/2 with nothing held (SEL on TRIG): KNOB 1 **SPICE**, 0 to 100 %, a knob to play your part with. The more you turn it, the wilder the part gets, in layers that come in one after the other and grow as you turn:

| SPICE | what joins in |
| --- | --- |
| from 1 % | velocities and note lengths start to vary |
| from 4 % | some notes nudged a step earlier or later onto an empty step: notes on the 16th offbeats move onto the 8ths first; notes on 8ths move off them only from 40 % |
| from 18 % | octave jumps, up or down, inside the part's range (a bass line stays low) |
| from 33 % | extra notes on empty steps, from the voice's scale (ARP > KEY's SCALE and ROOT; on CHR the notes the pattern already uses), near the note before. They go on the 8ths; from 50 % some go on the 16th offbeats, never more than about 3 for every 7 on 8ths. From 70 % some run up or down the scale as fills |
| from 52 % | a ratchet (a note played twice in its step) once a bar; from 70 % twice a bar, never more, and no more than one for every 3 notes in the bar |
| from 75 % | wider leaps (two octaves) and more of everything |

The same SPICE sounds the same every time round, so you can find a setting you like and keep it; turn it back to **0 %** and you hear exactly what you wrote. Nothing is ever written into your steps, and recording writes only what you play. Ties, slides, a step's condition and its nudge are left as they are, and locks stay on their steps. The steps show it: a note SPICE moves is dimmed and struck through, a note it plays on an empty step is a white tile with its name, an octave an arrow, a ratchet dots at the right. Each pattern A to D keeps its own SPICE, on each voice. The drums have their own SPICE too (the drum screen's TRIG 2/2, below).

**STEP REC.** With the song stopped, on a synth voice's GRID, tap **REC**. A red frame marks the step the next note goes on. Play a note or a chord (keys held together: written when the last comes up); the frame moves on. OCT- and OCT+ tapped move the frame a step back or on (twice quickly: the octave), KNOB 1 the octave, KNOB 2 moves the frame, KNOB 3 the velocity, KNOB 4 the pattern length. SEQ writes a rest (rhythm; keys held: their notes first), ARP a tie (a note matter). SAVE + OCT- undoes the whole pass. Tap **REC** again to finish. With the song playing, REC on the GRID records live instead (LIVE REC).

**A page stays put.** A bar you pick (a page tile or OCT- / OCT+) stays in view while the song plays on; the playhead still shows (a white line under its tile) as it passes through. Not picked, the view follows the playhead from bar to bar. To follow again: pick the bar the playhead is on, or leave the screen and come back.

**Undo.** **SAVE + OCT-** undoes, **SAVE + OCT+** redoes. One step: the last thing done. The bar says what came back (VOICE 1 BACK); after anything done at once it reminds you: UNDO: SAVE -.

**Clear, double, shorten.** **Hold SEQ and press OCT-**: the selected voice's steps are cleared, the same as hold EDIT + OCT-, at once (VOICE 1 CLEARED. UNDO: SAVE -, or DRUMS CLEARED): steps, locks, nudges and conditions go, the sound stays; SAVE + OCT- brings them back. Pressing OCT- again here does not go on to RESET VOICE (that is hold EDIT's alone). A voice with nothing in it says NOTHING TO CLEAR. **Hold SEQ and press OCT+**: the pattern is doubled as a clone, its steps with their locks, nudges and conditions copied after themselves (up to 64 steps); one undo. **Hold SEQ and turn KNOB 4**: the length in whole bars, 1 to 4 (the dial says 1BAR to 4BARS; from an odd length the first click goes to the bar in the direction turned). Nothing is deleted, so it never asks: the steps past the length stay stored (in a stored pattern and the saved project too) and play again when the pattern is made longer. Single steps: SEQ > PATTERN's STEPS.

### Presets

**PRESETS** browses the voice's sounds, grouped by kind (BASS, KEYS, ORGN, PAD, LEAD, PLCK, STAB, FX, INIT), then your user presets. Each engine has an INIT sound: INIT ACID, INIT JUNO, INIT ELEMNT (Elements), INIT PLAITS. **Tap SAVE** for its categories, one a press: **PROJECT** (this project and the spare: KNOB 1 COPY, KNOB 2 SWITCH, KNOB 4 NEW; [section 8](#8-patterns-a-to-d-recording-and-saving)), **PRESETS** (KNOB 1 the sound, KNOB 2 the engine, the page showing the sound large between the ones before and after it, the big list's look; -/+ the sound before / after, a single tap waiting 0.3 seconds so a double tap loads nothing), **USER** (KNOB 1 SLOT 1 to 32, KNOB 2 LOAD, KNOB 3 ERASE, KNOB 4 SAVE; -/+ the slot), **KITS** (your drum kits, [section 5](#5-drum-the-drums)), **PATTERNS** (store A to D, [section 8](#8-patterns-a-to-d-recording-and-saving)), **TOOLS** (KNOB 1 CLEAR clears the pattern, KNOB 2 INIT loads the engine's INIT sound). USER's LOAD and TOOLS' CLEAR and INIT happen at once, once a turn, and SAVE + OCT- takes them back; USER's ERASE and SAVE write to flash, so they ask: turn it, then hold SAVE until the ring fills. A turn of PRESETS is undone the same way: SAVE + OCT- brings back the sound you had before the turn, edits and all. **An INIT sound always loads dry** (no FX slot, no send); the other factory sounds bring their own effects.

### Key, scale and chords (ARP, then KEY)

Ben chose to put them under ARP: tap **ARP** for the arpeggiator (SEL: ARP 2), tap it again for **KEY**, and **SEL** walks KEY's pages:

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| **KEY** | **ROOT**: the key of the song (all three synth voices) | **SCALE**: CHROM, MAJ, MIN, DOR, MIX, PEN, MPEN, HARM, PHRY, LYD, LOC, MEL, BLUES, WHOLE, DIMHW, DIMWH (all three voices) | **QUANT**: OFF, SNAP (keys round to the scale), WHITE (white keys walk the scale, black keys silent) | **CHORD**: OFF, TRIAD, 7TH, 9TH, SUS4, POWER |
| **KEY 2** | **TRANS**: -24 to +24 semitones | **STRUM** | **SMOOTH**: OFF, ON (smooth voicing, below) | |
| **PROG** | **KEYS**: OPEN (the keys play chords as above) or PROG (the keys play a progression) | **PROG**: the progression, 1 to 27 (the big list, with its group at the top) | **B-SIDE**: A (the progression itself), RELATV, BORROW, PIVOT, CIRCLE, PEDAL | |
| **FOLLOW** (voices 2 and 3) | **FOLLOW**: OFF, ON | **CLASH**: CHORD, NICE, SCALE, FREE | **BASS**: ROOT, 3RD, 5TH, 7TH, PEDAL | **PEDAL**: COMMON, 5TH, 3RD |

With a chord mode on, the white keys walk the scale from C4 and each plays the chord of its degree. **On the KEY pages** the black keys change it while held, drawn in the black-key strip: F# **3RD** flips the third, G# **7TH** adds the 7th, A# **SUS4**, C# **9TH**, D# **INV** inverts it, and the last black key, F#5, **BORROW**: the chord of the same white key from the parallel mode (in a major key i, ii°, bIII, iv, v, bVI, bVII; in a minor key I, ii, iii, IV, V, vi, vii°). Elsewhere the black keys do nothing in chord mode (Ben: black keys only live when drawn). They keep working under a screensaver.

**Hold ARP** (NOTES): held 0.4 s and let go without touching anything (synth voices), it opens KEY's last page: PROG on voice 1 (3/3), FOLLOW on voices 2 and 3 (4/4); used while held it is momentary: **OCT- / OCT+** move every note of the selected voice's pattern a semitone down or up (one undo each; a double tap there is simply two semitones); **PRESETS** turns TRANS.

#### Chords for French touch loops

Ben asked for help writing Daft Punk and French touch chord loops without being a pianist, and for something that teaches what an unresolving loop feels like. Four tools do it, each a page under KEY:

- **SMOOTH** (KEY 2, KNOB 3): each chord takes the inversion and octave **nearest the chord before**, the fewest semitones moved in all, so the body of the chords barely moves (Ben's notes: "1-3-5 triad, minimal inter-chordal movement"). The chords stay in two octaves around the key's tonic at the keys' octave (F#3 to E5 in C), so a loop never drifts up or down the keyboard. It works on chords you play, on KEYS PROG's chords, and what you record keeps the voicing you heard.
- **KEYS PROG** (PROG, KNOB 1): the keyboard stops being a box of chords and becomes **one progression**: the white keys from **C4 upward** play its chords **in order** (up to ten: C4 to E5). Nothing else sounds, so there are no zones to remember. KNOB 2 picks the progression from a library of **27**, in five groups: **FLOAT** (bright, open loops ending on IV or a sus4), **DISCO** (filter disco: sevenths, ii-V movement), **MELANCHOLY** (minor loops, borrowed iv, bVI, bVII), **PEDAL** (chords that share a note, for a held bass), **LONG** (six to ten chords). Each is stored as scale degrees, so it plays in the voice's ROOT and SCALE: a minor progression in a major key plays on its relative minor (A minor in C), a major one in a minor key on its relative major. The keys show the loop's shape: its keys glow, the chord you played last is lit. The black keys still change the chord while held (BORROW included).
- **B-SIDE** (PROG, KNOB 3): five suggestions for a **B section** that suits the chosen loop, worked out from it, and the keys play the one you pick: **RELATV** (the same loop a third down, a third up for a minor loop: two notes of three kept, the mood shifts), **BORROW** (the parallel key's colours: in major iii IV vi vii become bIII iv bVI bVII), **PIVOT** (the loop moved to the IV area), **CIRCLE** (a walk of fifths back into the loop's first chord), **PEDAL** (the same chords over one held bass note, the note they share most). Turn it back to **A** for the loop itself.
- **FOLLOW** (FOLLOW, voices 2 and 3 only): voice 1 is the chords. With FOLLOW ON, everything voice 2 or 3 plays (its pattern, its arp, the keys) **moves with the chord voice 1 is sounding**: write the bass or the lead once, over voice 1's **first** chord (its progression's, or its pattern's first step; with neither, the key's I: the page says **WRITE OVER C (I)**), and when the chords go 4-3-1-5 the line goes with them, moved in the scale the short way round. A borrowed chord (bVI) moves it in the parallel mode's notes. **CLASH** then decides how much it may rub: **CHORD** every note goes to the nearest note of the chord, **NICE** the chord's notes and the good tensions (the 9th, the 13th, the 11th on a minor chord) stay, a note a semitone above a chord note (a b9, the 4th over a major 3rd) goes to the nearest chord note, **SCALE** any note of the scale, **FREE** moved and nothing else. **BASS** (Ben's 3-layer stack: "do not play the root in the bass"): the notes on the chord's root play its **3RD**, **5TH** or **7TH** instead (the scale's 7th if the chord has none), or the **PEDAL** note: **COMMON** the note voice 1's chords share most, **5TH** the key's 5th (Ben's "5th pillar"), **3RD** the 3rd of the first chord. A note held through a chord change moves to its new place; nothing is left hanging.

**The screen teaches as you play.** On KEY and KEY 2 the chord the voice sounds is named at the top right, its **numeral and name** (**vi Am9**, **bVI Abmaj7**: numerals from the major scale of the key, lower case minor, ° diminished, ø half-diminished; grey once let go). The **PROG** page shows the progression's name and group (or what the B-SIDE did), its chords as tiles in key order with their numerals, the one playing lit, and under them the chord large. The **FOLLOW** page shows the chord voice 1 sounds now, large, in voice 1's colour, what the line is written over, and the twelve notes from the key's root: voice 1's chord notes in its colour, the others this CLASH lets through in grey, the rest dark, and a white bar under the note BASS sends the root to.

**How to write a French touch loop on PHEBUS, five minutes:**

1. **ARP, ARP**: KEY. Set ROOT and SCALE (A, MIN for a dark one; C, MAJ for a bright one). SEL: KEY 2, turn **SMOOTH** ON.
2. SEL: **PROG**. Turn **KEYS** to PROG, then turn **PROG** through the list: try **SAD ROBOT** (i bVI bIII bVII) or **FLOAT 4** (I iii vi IV). Play C4, D4, E4, F4 in turn, a bar each, and loop it. Watch the numerals: the loops that feel endless end on IV, bVII, V or a sus4, never on I.
3. Hold **F#5 (BORROW)** under one chord: the iv or bVI is the bittersweet note French touch lives on. Hold **9TH** (C#) or **7TH** (G#) for more colour.
4. Record it on voice 1 (REC, play the four keys in time). Then select **voice 2**: on its KEY pages, SEL to **FOLLOW**, turn it ON, CLASH **CHORD**, BASS **ROOT**. Program a simple bass on its GRID on the first chord's root (A for SAD ROBOT): eighths, an octave jump. Press PLAY: the bass walks the progression on its own. Turn **BASS** to 3RD or **PEDAL** (COMMON) for the weightless, rootless sound.
5. Select **voice 3**, FOLLOW ON, CLASH **NICE**, and play or record a lead over the first chord: it follows too, and its rough notes are smoothed. Try **SCALE** for more bite, **FREE** for the clashes. For the B section, go back to voice 1's PROG page and turn **B-SIDE**: RELATV or BORROW keep the mood, CIRCLE walks back into A.

---

## 5. DRUM: the drums

The drums work the Rytm's way. The drum voice has 16 sounds, laid out as **the drum grid**, like the Analog Rytm's pads (Ben: "Cymbals near the top. Toms on the second row. Kick in the bottom left with snares in the right hand corner and hi hats in the top left corner"; the grid as he typed it):

| | Column 1 | Column 2 | Column 3 | Column 4 |
| --- | --- | --- | --- | --- |
| **top row** | HAT | OP HAT | RIDE | CRASH |
| **row 2** | PEDAL | CONGA | C-BELL | SHAKER |
| **row 3** | KICK 2 | LO TOM | HI TOM | CLAP |
| **bottom row** | KICK | RIM | SNARE 2 | SNARE |

**Two key orders over the one grid** (Ben, 23 Nov 2026, 22:45 to 22:48). The picture above never changes; which white key is which sound depends on what the keys are doing:

| Key | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **Playing, RETRIG, SELECT** (the Rytm's order: the bottom row first, left to right, then up a row) | **KICK** | RIM | SNARE 2 | SNARE | KICK 2 | LO TOM | HI TOM | CLAP | PEDAL | CONGA | C-BELL | SHAKER | HAT | OP HAT | RIDE | CRASH |
| **The mixer's mutes and solos** (Ben's 21:10 order: down each column, top to bottom) | HAT | PEDAL | KICK 2 | **KICK** | OP HAT | CONGA | LO TOM | RIM | RIDE | C-BELL | HI TOM | SNARE 2 | CRASH | SHAKER | CLAP | SNARE |

- **The Rytm order** (Ben: "Rytm order: bottom row first"; of SELECT, "It should follow the Rytm order"): the keys that play the sounds by hand (HOME, live recording, a sound's key held + OCT- to erase its hits), hold SEQ's RETRIG keys and their tiles, the key lights for hits, and SELECT's walk through the sounds on the drum screen (KICK, RIM, SNARE 2, SNARE, KICK 2 ... CRASH, then round to KICK). CHROMATIC's OCT- / OCT+ follow SELECT's order. A new project starts on KICK, key 1.
- **The mixer keeps the columns** (Ben, 22:46: "Are you undoing the very specific order that I've specified for the mixer for muting the drums?"): hold GLO, and key 4 mutes the KICK, key 16 the SNARE, key 1 the HAT. PERFORM's pads also count down columns (22:07), so the mixer and PERFORM agree with each other, and the hand-played keys count along the rows. That difference is Ben's choice.

It is only where each sound sits and which key reaches it: the slots, your projects, the kits, the MIDI notes, the trigs and locks and PERFORM's drum mutes are unchanged by it, so a project saved earlier plays the same. On the drum screen's steps the 16 keys are still the selected sound's 16 steps, in order.

The closed hat cuts the open hat. **Ghost and hard hits come from velocity** (Ben: "Move ghost hits elsewhere"): the keys play and record at the velocity TRIG's KNOB 1 sets with no step held (100 to start; turn it to about 40 for ghosts, 127 for hard hits), and a hit already on a step gets its own with the step held and TRIG's VEL. OCT- with a key is only ever erase: **a drum key held, then OCT-**: that sound's hits are erased from the pattern (playing: from each step the playhead passes while you hold the key; stopped: all at once). The black keys play no drum sound.

### The drum screen

Tap **SEQ** or **EDIT** with DRUM selected. The header shows DRUM and the **SELECT chip: the selected slot** (SELECT picks it). The body shows the **slot's name** large (SNARE), under it the kit (or CUSTOM) and how many trigs the slot has (606  4 TRIGS; with a step held: STEP 5 HELD), and the **slot map** top right (16 tiles in the drum grid: HAT top left, KICK bottom left, SNARE bottom right; a slot with hits dim teal, lit as it plays, the selected one framed white, a yellow bar muted, ice blue soloed).

**The keys are the steps, and only the keys** (Ben, 23 Nov 13:35: "I don't need to see the sequence on screen, it's shown on my keys"): the 16 white keys are the selected slot's 16 steps of the page shown, their lights its hits; the screen does not draw them again. Under the name:

- on a sound page (SRC, FLTR, AMP, LFO): where the sound comes from and its place in the list PRESETS browses (**606 · 8/41**), then **a picture of the page**, in teal: on SRC and AMP the sound's level over time (a noise of its own in grey, its pitch sweep a white line from the top), the time axis scaled to the sound and its span named; on FLTR the filter's curve; on LFO the LFO's wave. With a step held: that step's locks (LOCK DECAY TUNE);
- on SEQ (TRIG, PATTERN, A-D): which steps the keys are on (KEYS 1-16 OF 64) and, with a step held, its values (VEL, RETRIG, NUDGE, the condition and chance, NOTE, how many locks); nothing held, the velocity new hits and the keys play at;
- on FX: the page's own picture. SENDS draws the sound's delay and reverb as a synth voice's SENDS page does, with a small kit map of which of the 16 sounds go through the kit's pages (KIT FX); INS the insert's tile and curve; SLICER its pattern. The line above says **THE KIT: 13 OF 16 SOUNDS** on the kit's pages, or **LOCK ON THE STEP** while a step is held.

Then the tab row (the categories of the button pressed: SRC FLTR for EDIT, AMP for ENV, LFO, the FX group, TRIG PATTERN A-D for SEQ) and the dials in teal.

| You do | Result |
| --- | --- |
| **SELECT** | the selected sound, one of the 16 a detent (heard while stopped), on every tab except the kit's INS and SLICER (there it is their type, as on a synth voice) and KIT FLT (nothing), in the Rytm order: KICK, RIM, SNARE 2, SNARE, KICK 2 ... RIDE, CRASH, then round to KICK (left: the other way). A new project starts on KICK |
| **tap an empty step** | a hit of the selected sound (velocity 100, or TRIG's KNOB 1 with nothing held) |
| **tap a hit** | it goes when the key comes up, unless a knob was turned |
| **hold a step and turn a knob** | lock that value on that sound's hit only (drawn inverted) |
| **hold a step + OCT-** | the lock of the knob last turned goes; again (or none turned): every lock; again: the hit itself. On TRIG: the hit itself, with all it holds |
| **EDIT** | SRC; again FLTR, again KIT FLT, then SRC. **SEL**: the page inside (SRC 1/3 .. 3/3, FLTR 2/2) |
| **ENV**, **LFO** | AMP, LFO (SEL: their 2/2) |
| **EDIT** (third press) | **KIT FLT**: the kit's FILTER (LP / HP), after a divider: the header says KIT, SELECT does nothing |
| **FX** | **INS** (the kit's INSERT: TYPE on SELECT, its three values on KNOB 1 to 3, MIX on KNOB 4; one page), **SENDS** (the selected sound's DELAY, REVERB, KIT FX; SELECT picks the sound), **SLICER** (the kit's: its mode on SELECT, PAT RATE DEPTH on KNOB 1 to 3), then MIX (DELAY, REV/CHO, MASTER: the whole mix, white) and STUT: a synth voice's order |
| **SEQ** | TRIG (SEL: TRIG 2/2); again PATTERN (DIV SWING STEPS; SEL: SHIFT); again A-D |
| **OCT-**, **OCT+** tapped | pages of steps, as on the synth steps (A-D: the pattern); twice quickly: the octave |
| **black keys 1 to 4** | the page tiles 1 to 4 at the right of the line under the name (not on the kit's FX pages, in CHROMATIC or MUTE, or with a step held): a key shows that page, which stays put as on the synth steps |
| **PRESETS** | the selected slot's sound (below: Kits and sounds) |

The page buttons and SEL also work with a step held, as the Rytm's page keys do; SELECT does not change the sound while a step is held (LET GO OF THE STEP). With nothing held, a knob changes the selected sound.

### The sound pages

| Page | a HEX sound (from HEX BOOM .. HEX ROOM, MY HEX, INIT HEX) | a CLASSIC sound (from the 606, 808, 909 and the rest, INIT CLASSIC) |
| --- | --- | --- |
| **SRC 1/3** | TUNE, P AMT, P DECAY, LEVEL | TUNE, FINE, WAVE, LEVEL |
| **SRC 2/3** | MODEL, MOD, M PITCH, FM | SWEEP, SW TIME, PART2, P2 LVL |
| **SRC 3/3** | TRANS, T LEVEL, T PITCH, P SLOPE (FINE on CYM, HAT) | NOISE, NS LVL, CLICK, CHIP |
| **FLTR 1/2** | CUTOFF, RESO, (none: no filter envelope), TYPE | CUTOFF, RESO, ENV, TYPE |
| **FLTR 2/2** | DRIVE, WAVE, CRUSH | DRIVE, HPF, TONE |
| **AMP** (one page) | ATTACK, DECAY, SLOPE, DISTORT | HOLD, DECAY, NS HOLD, NS DEC |
| **FX > SENDS** | DELAY, REVERB, KIT FX | the same |
| **LFO 1/2** | SPEED, DEPTH, DEST, WAVE | the same |
| **LFO 2/2** | SYNC, FADE, PHASE, MODE | the same |

A sound's **LEVEL** is KNOB 4 of SRC 1/3, the first page EDIT shows, on every sound, and reads 0 to 100 on both machines (a locked step's LEVEL too); WAVE (HEX) and TONE (CLASSIC), which had that knob, are on FLTR 2/2, SRC 2/3 being full; a HEX sound's CRUSH is there too, beside DRIVE, so AMP is one page on every sound. Locks, the LFO's DEST, MIDI learn and your kits keep pointing at the same LEVEL, WAVE, TONE and CRUSH as before. FLTR starts as a synth voice's FILT: CUTOFF, RESO, ENV. Its TYPE stays on KNOB 4 and DRIVE leads 2/2, because the drum screen's SELECT picks the sound (on a synth voice TYPE is SELECT's and DRIVE takes KNOB 4). The sound's own sends are FX > SENDS (DELAY, REVERB), not on AMP any more. Every sound has its own LFO: DEST is PITCH (up to 12 semitones), CUT, RES or LEVEL; MODE is TRIG (restarts at each hit), FREE or ONE (one cycle).

**Every slot is the project's own.** Turning a knob changes that slot's sound in this project at once; the kit it came from never changes, and nothing asks. Each slot shows its machine's own parameters (the table above), so a kit with HEX and CLASSIC sounds side by side shows each slot's own. Locks work as on the synth voices; MODEL cannot be locked.

### TRIG: the hit's own values

| TRIG | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| **1/2** | **NOTE** (a pitch lock) | **CHANCE** 1 to 99 % | **VEL** 1 to 127 | **COND**: -, FILL, NOFL, CHNC |
| **2/2** | **LENGTH** of the retrig, 1/8 step to 16 steps or INF | **RETRIG**: OFF, 1/1 .. 1/80 | **NUDGE** | **CURVE** of the retrig's velocity, -128 to 127 |

The knobs are in a synth voice's TRIG places: VEL and COND on KNOB 3 and 4 of 1/2, RETRIG and NUDGE on KNOB 2 and 3 of 2/2, NOTE on KNOB 1. With nothing held, TRIG's KNOB 3 is the velocity new hits get (100 to start), and on TRIG 2/2 KNOB 1 is the drums' **SPICE** (0 to 100 %, as on a synth voice): from 1 % the velocities vary, from 4 % hits on the 16th offbeats move a step onto an 8th (hits on 8ths only from 40 %), from 18 % ghost notes come in on the snares, the rim and the hats, from 33 % extra hits on the sounds the beat uses and the ones next to them in the kit (hats and percussion mostly). Ghosts and extras go on the 8ths first; the 16th offbeats get some from 40 % (ghosts) and 55 % (extras), fewer than the 8ths. From 52 % one flam or two-hit roll a bar across the whole kit, from 70 % two, never more. The kick stays where you put it, and none is added, until 80 %. 0 % is your beat exactly; the same SPICE plays the same way every time. The other knobs say HOLD A STEP. A pattern holds 64 hits with a condition, chance, nudge or retrig (TRIG EXTRAS FULL: 64) and 128 sound locks (SOUND LOCKS FULL: 128).

### Hold LFO on a drum sound

Ben: "Hold LFO maps on drums too". On a drum sound page (SRC, FLTR, AMP, LFO, and FX > SENDS), **hold LFO and wiggle a knob**: that knob becomes the slot's LFO destination, and the turn is its amount (DEPTH), right +, left -, back to 0: off. The page stays; the tab row says **MAP LFO** (outlined, as on the synths); the dials show the amount on the knob the LFO moves and 0 on the others; a knob that cannot be mapped (a named value: WAVE, TYPE, MODEL, NOISE, TRANS; the LFO's own knobs) is dark grey "--" and a turn says so. A sound has one LFO and so one destination: wiggling another knob moves it there, and the screen says so (**LFO > CUT (WAS DECAY)**). **OCT-** while holding takes it off (SAVE + OCT- brings it back). Outside the hold the knob it moves has the small wave under its dial. SEL does nothing here (one LFO). **Hold ENV** on the drums stays the PRESETS pair (a drum sound has no envelope to map).

The LFO's DEST knob (LFO 1/2) lists the same: PITCH, CUT, RESO, LEVEL, then every knob of the slot's machine that can be wiggled (HEX: FINE ATK DEC SLOPE P AMT P DEC M PIT FM T LVL T PIT DRIVE DIST CRUSH REV DEL; CLASSIC: FINE SWEEP SWTIM HOLD DECAY TONE PART2 P2LVL CLICK NS LVL NS HLD NS DEC ENV HPF CHIP DRIVE REV DEL). PITCH, CUT, RESO and LEVEL move the hit as it rings; on a HEX sound every other knob does too; on a CLASSIC sound the others (and the sends on both) take the LFO's value as the hit starts, so the LFO changes them hit by hit.

### Modes and live play

- **Mutes and solos**: on the mixer. **Hold GLO** (whichever voice is selected): the 16 white keys mute and unmute the 16 sounds in the mixer's order, down the grid's columns (key 4 the KICK, key 16 the SNARE; yellow; playing by hand counts the other way, the Rytm's: see the drum grid above); hold **OCT+** and tap a key to solo it (ice blue), or hold the key and press OCT+: either order; OCT- clears them all. Mutes and solos are not saved. For quick drops, PERFORM has four drum mutes of its own (KICKS, TOPS, SH+CL, HT+SN, held or latched).
- **CHROMATIC mode**: tap **ARP** (the drum voice's ARP group has this one category). The 27 keys play the selected sound (SELECT changes it) at pitches, C4 (key 5) its own; OCT- and OCT+ tapped step the sound (in SELECT's order, stopping at KICK at the start and CRASH at the end), twice quickly move the keys an octave (-2 to +2). The knobs are the selected sound's own (the last of its pages you used, SRC if you came from the kit's FX pages). Recorded live, each hit keeps its pitch as a NOTE lock. ARP again, or any other page button, leaves it.
- **RETRIG**: hold **SEQ** and press a key: that key's sound (the Rytm order: key 1 the KICK, key 4 the SNARE) repeats while held, at the rate KNOB 1 sets (all 17, 1/1 to 1/80).
- **FILL**: hold **SEQ** and **PLAY**: a fill while PLAY is held (the transport is not touched; with SEQ kept open and not held, PLAY starts and stops as anywhere); **OCT+** with them latches it, SEQ + PLAY again (or STOP) ends it. **SEQ + D#4** (BAR) fills the next bar. FILL shows in every header. What a fill plays is **FILL** on SEQ's PATTERN 2/2, KNOB 4, kept with the project:
  - **AUTO** (new projects, and projects saved before it): the last 1 or 2 beats of the bar (picked at random; the last beat when the fill starts after beat 3) play a fill from a built-in library instead of the pattern, on all four parts: the drums (16 fills: snare and tom runs, rolls, flams, kick pushes, open hats, claps; some end with a crash on the next one), the bass (10: walk-ups, octave jumps, notes leading into the next chord), the keys (10: stabs, rolls, strums, climbing inversions, the next chord pushed early) and the lead (10: runs, turns, pickups, a trill). The notes follow the chord voice 1 plays there and the chord it plays at the next bar, in each voice's KEY, around each part's own notes and at its velocity. At the next bar's one the pattern is back; held or latched, every bar gets a new fill in its last beats, never the same one twice in a row. A part with an empty pattern stays silent, and **a part with any step set to FILL or NOFL plays its own steps** instead. Each voice plays the part its pattern suits: chords (or KEYS PROG) the keys' fills, low single notes the bass's, other single notes the lead's (an empty pattern: voice 1 keys, voice 2 bass, voice 3 lead). SPICE adds nothing during a fill; with ARP on, the arp plays the fill's notes; FOLLOW holds voice 1's chord for the fill.
  - **STEPS**: the Analog Rytm's way: only the steps whose COND is FILL (they play only in a fill) or NOFL (they rest in a fill) change; nothing else does. The SEQ hold screen says **fill on: auto** or **fill on: steps** while a fill is on.
- **Effects, as on a synth voice** (Ben, 23 Nov 2026: "ENV should be for dry sound design / modulation. Edit should be for the same. FX should be for FX"; "FILTER should live under Edit. Filter envelope should live under ENV. Sends should live under FX"; "Just mirror the synths as closely as possible"). EDIT and ENV are the sound only: SRC, FLTR, AMP, LFO, no sends. **Tap FX**: **INS** (the kit's **INSERT**: TYPE on SELECT, three values, its MIX on KNOB 4; one page), **SENDS** (the selected sound's own: **DELAY**, **REVERB**, **KIT FX**; SELECT picks the sound, the header names it), **SLICER** (the kit's: its mode on SELECT, PAT RATE DEPTH on KNOB 1 to 3), then **MIX** (the whole mix's pages, white) and **STUT**. The kit's FILTER (LP / HP, HOME's KNOB 1 on the drums) is EDIT's third category, **KIT FLT**, after the sound's own SRC and FLTR and a divider.
- **The kit's pages** (INS, SLICER, KIT FLT) act on all 16 sounds at once: the header says **KIT**, the big name says KIT and the kit's name, no sound is framed in the map, SELECT turns the INSERT's TYPE and the SLICER's mode (as on a synth voice; nothing on KIT FLT), and the line says how many sounds go through them: **THE KIT: 13 OF 16 SOUNDS**. The INSERT's types are OFF, SOFT, HARD, FOLD, FUZZ, CRUSH, PHASER, FLANGE and CHORUS; KNOB 1 to 3 are named by the type (the drives: DRIVE, TONE, LEVEL; CRUSH: BITS, RATE, LPF; PHASER, FLANGE, CHORUS: RATE, DEPTH, FDBK) and KNOB 4 is its MIX. An empty INSERT says **EMPTY: SELECT PICKS A TYPE** and shows no values, MIX included. On the drums' **MIX** pages (the one white MIX screen every voice shows, [section 9](#9-fx-glo-and-the-mixer)) the white keys stay the drum voice's steps, and the page of steps follows the playhead as on the drum screen.
- **KIT FX** (Ben: "a KIT FX switch per sound"), on each sound's SENDS page, KNOB 3: **ON** (to start) the sound goes through the kit's FILTER, INSERT and SLICER; **OFF** it goes straight to the mix, untouched by them, its own DELAY and REVERB still working. Example, **stutter the tops, leave the kick alone**: select KICK (SELECT), FX until SENDS, turn KNOB 3 to OFF; then FX to SLICER and switch it on: the hats and snares stutter, the kick plays straight. The mixer's mutes and solos, PERFORM's drum mutes, chokes and the sends work the same for both.
- **Locks**: hold a step and turn a knob on any of these pages to lock it on that step: on SENDS, DELAY and REVERB lock that sound's send on that hit (as AMP's second page once did); KIT FX cannot be locked (it is the sound's switch). **Hold LFO** on SENDS maps the sound's LFO onto DELAY or REVERB, as on its other pages (KIT FX: not mappable).
- **In the simulator**: select the drums (**Right**, ALGORITHM, to DRUM), press **1** (FX) twice for **SENDS**: **Up / Down** (SELECT) picks the sound, the knobs are DELAY, REVERB, KIT FX (KNOB 3: turn it left for OFF). Press **5** (EDIT) three times for **KIT FLT**.
- **There is no kit-wide send any more** (Ben: "Remove them"). An old project that used FX > SENDS on the drums has those amounts added to every sound's own sends when it loads (clamped to the most a send can be), so it sounds the same; with the drum SLICER on it is close but not exact (the kit's share used to go in after the SLICER).

### Kits and sounds

**The kit is 16 slots, one per white key** (which key: the drum grid above). Each slot holds one whole sound: its machine, every parameter on its pages, its sends, its LFO and its name ("606 SNARE"). The slots are this project's own: what you do to them is saved with the project and never changes a built-in kit. A new project starts with the 606's 16 sounds.

**Any slot can hold any sound from any kit.** There are two drum machines, and each slot plays with its own:

- **HEX**: the LXR-02's drum voices (the HEX kits: HEX BOOM, HEX ACID, HEX METAL, HEX GLITCH, HEX ROOM, and the old MY HEX kits)
- **CLASSIC**: the synthesised model of the classic drum machines (the 606, 808, 909 and the 29 other kits)

So an 808 snare can sit in a 606 kit, or a HEX kick beside a CLASSIC hat.

**PRESETS does two jobs, and the screen always says which**, while you turn it and 1.5 seconds after (the big list: see "Choosing from a list" in [section 2](#2-the-controls-and-the-screen)). Factory kits load from HOME's PRESETS knob only; SAVE > KITS holds your own six:

| Where | PRESETS changes | The screen says |
| --- | --- | --- |
| the drum screen (any tab: SRC, FLTR, AMP, LFO, FX, TRIG) | the **selected slot's sound** (SELECT picks the slot) | the **big list** over the whole screen: the sound you are on large and teal in the middle (**808 SNARE**), two names above and two below, and at the bottom its group and place, **SNARE 6 / 41**. A sound you have edited shows as AS IT WAS where you started. Once you stop, the line under the header gives its place: **808 · 6/41** |
| HOME (the drums selected) | the **whole kit**: all 16 slots, factory kits and yours | the big list of kits (**808**, CUSTOM where you started from a changed kit), its place at the bottom |

**Changing one sound.** On the drum screen each click of PRESETS puts the next sound of the list into the selected slot at once, and you hear it (stopped: once a click; playing: in the pattern). Turn back to where you started and you have the sound you had, exactly, with any changes you had made to it. **SAVE + OCT-** takes the whole browse back in one go (SAVE + OCT+ brings it again).

**The list, for the selected slot** (Ben: "Same kind first, then all"):

1. **INIT HEX** and **INIT CLASSIC**: a plain starting sound of each machine, for sound design from scratch. They suit the slot: on a kick, tom, conga or cowbell slot a clean sine thump at the slot's pitch; on a snare, clap or rim slot a sine and a noise burst; on a hat, cymbal or shaker slot a plain high-passed noise burst. No transient, no FM, no drive.
2. **The slot's own kind from every kit**, in kit order: on the snare slot HEX BOOM SNARE, HEX ACID SNARE ... 808 SNARE, 909 SNARE, 606 SNARE ... JAZZ SNARE, then the MY HEX and MY KIT snares.
3. **Every other kind**, KICK to COWBELL, each from every kit.

The kinds are the 16 slots every kit shares: KICK, KICK 2, SNARE, CLAP, HAT, OPEN HAT, PEDAL, RIM, SNARE 2, LOW TOM, HI TOM, CRASH, RIDE, SHAKER, CONGA, COWBELL. The HEX kits and MY HEX kits have the same 16; a sound in one of your kits counts as the kind of the slot it sits in there. The list goes round from the last to the first.

**Walkthrough: an 808 snare in the 606 kit.**

1. Start a new project (SAVE > PROJECT > NEW): the kit is the 606.
2. Turn **ALGORITHM** to **DRUM** and tap **EDIT**: the drum screen, SRC. The line under the big name says **606 SNARE** when SNARE is selected; turn **SELECT** until the header's chip says **SNARE**.
3. Turn **PRESETS** two clicks to the **left**. The big list shows **909 SNARE**, then **808 SNARE** in the middle: stop there. You heard each one, and once you stop the line under the header says **808 · 6/41**. (The snares go HEX BOOM .. HEX ROOM, 808, 909, 606, 80S ...: right from the 606 are the 80S, VINTAGE and the rest.)
4. That's it: the snare slot is the 808's snare, the other 15 are still the 606's. HOME's DRUM zone now says **CUSTOM**. Tap **EDIT** to shape it: its pages are the CLASSIC machine's.
5. Changed your mind? Turn PRESETS back to 606 SNARE, or SAVE + OCT-.

**Starting from a machine instead**: turn PRESETS left from any sound until **INIT HEX** or **INIT CLASSIC** (they are the first two in the list), then tap EDIT and build the sound.

**Locks when a slot changes machine.** A lock on a send, the LFO or the pitch (NOTE) belongs to every machine and stays. A lock on one machine's own knob goes over to the other machine's knob of the same name (TUNE, CUTOFF, RESO, TYPE, DRIVE, DECAY, LEVEL, WAVE) at the same place in its range (a TYPE or WAVE only where the other has the same name); the rest are taken off, and the band says how many (2 LOCKS OFF, or 3 LOCKS MOVED). Turning back to the first sound brings every lock back as it was.

**The chokes belong to the slots**: whatever sounds sit in them, the HAT and PEDAL slots cut the OPEN HAT slot.

**Loading a whole kit.** Factory kits load from HOME only. On HOME (drums selected) PRESETS steps through the kits: five HEX kits (HEX BOOM, HEX ACID, HEX METAL, HEX GLITCH, HEX ROOM), 32 CLASSIC kits (808, 909, **606**, 80S, VINTAGE, TRAP, DRILL, BOOMBAP, LO-FI, PHONK, HOUSE, D.HOUSE, TECHNO, MINIMAL, ELECTRO, DISCO, GARAGE, JUNGLE, DUBSTEP, DEMBOW, AMAPIANO, AFRO, LATIN, TRIBAL, SYNTHWV, CHIP, ARCADE, GLITCH, INDUSTR, HYPER, AMBIENT, JAZZ), then your kits. A kit replaces all 16 slots. If the kit is still exactly the kit you loaded, it loads at once (nothing to lose). If you changed any slot (HOME says CUSTOM), it loads at once too and the bar says **808 LOADED. UNDO: SAVE -**: SAVE + OCT- brings your changed kit back (or turn PRESETS back to CUSTOM, which stays in the list while you turn).

**Your kits: SAVE > KITS** (on the drums SAVE walks PROJECT, KITS, PATT, TOOLS: there is no PRESETS or USER; tap SAVE twice; on a synth voice KITS is the fourth tap). Six places, **MY KIT 1 to 6**, each a whole kit of 16 slots of any machines. KNOB 1 picks one; turn **KNOB 2 LOAD**, **KNOB 3 ERASE** or **KNOB 4 SAVE** to the right. SAVE into an empty place stores at once when stopped; over a kit, and ERASE, ask first (hold SAVE: red ring). **While playing**, SAVE and ERASE ask **HOLD SAVE TO STOP AND SAVE** or **HOLD SAVE TO STOP AND ERASE** and the hold screen says **THIS WILL STOP THE AUDIO**: the ring is red over a stored kit or an erase and white into an empty place; held to the end, the transport stops and the kit is written. LOAD loads at once, over a changed kit too (MY KIT 1 LOADED. UNDO: SAVE -), as PRESETS does; SAVE + OCT- brings back the kit you had. Your kits are in the PRESETS lists too (whole on HOME, sound by sound on the drum screen). Until you save over them, places 1 to 4 hold your old **MY HEX 1 to 4** (marked OLD), which load as they always played. On a synth voice, SAVE > PRESETS and USER are the synth's; turning ALGORITHM to the drums while on either lands on KITS, and turning back to a synth returns it to the page it was on.

**Patterns A to D share the project's one kit.** An older project whose patterns played different kits now plays every pattern on the kit of the project as it was saved (the kit playing then, with its edits): switching to a pattern that had another kit keeps these 16 slots, so that pattern's hits play on them (its trigs, locks of the sounds and velocities as they were; a lock of the kit number does nothing). Load that other kit by hand (PRESETS on HOME) or keep it as MY KIT n to switch to it.

**Old projects** load with the same sound: the kit they played (with your copy of it) becomes the 16 slots, and their locks stay. If a project had a copy of a kit it was not playing, that copy is kept as one of your kits in a free place (MY KIT 5 or 6), and the screen says which.

---

## 6. PERFORM: the pads

PERFORM works the way the MPC's pad effects do: each key is one effect on the whole mix, on while you hold it; several play at once; a latch keeps one on; the four knobs set the last pad you pressed. It is Ben's set (23 Nov, 14:13: "If you could play all those mutes and fx in one place that would be a power house for keeping beats varied in daft punk style drops"): the effects on the white keys, the mutes and four extras on the black keys.

**In and out.** Hold **FX**: PERFORM shows while you hold it and the keys are pads. Let go and the keys play notes again. Hold FX until PERFORM shows (about 0.4 seconds) untouched and let go, and it stays open (LOCK on the line under the header); tap FX again or any page button to leave. Tapped, FX opens this voice's own effects first (INS), then SENDS, SLICER, the whole mix's MIX pages and STUT. PLAY and REC work while it is open. Pads never play or record notes.

**The pad map**, as the screen draws it (Ben, 23 Nov 2026, 22:07: "Group them by type into columns as much as possible. With the exception of the black keys which make sense being a row"). Under the line with the last pad's name, the eleven black keys sit on **one row**, in key order, as the black keys sit above the white ones; their names are short so they all fit. Under them, the sixteen white keys are **four columns of four**, one kind of effect in each, with its name over the column. The keys run **top to bottom** in a column, as on the drum grid: column 1 is keys 1 to 4, column 2 keys 5 to 8, and so on. Each pad's key is fixed; the grid is only how the screen draws them.

```
 black keys   F#3  G#3  A#3 | C#4    D#4    F#4    G#4   | A#4      C#5    D#5     F#5
 on screen    1    2    3   | KIK    TOP    S+C    H+S   | REV      STP    DN      UP
 the pad      V1   V2   V3  | KICKS  TOPS   SH+CL  HT+SN | REVERSE  STOP   SWP DN  SWP UP
 colour       purple, blue, | teal: the drum mutes        | white and grey: the whole mix
              coral         |                             |

 white keys   REPEAT         TIME           FILTER          COLOUR
              key 1  1/1     key 5  1/16    key 9  ISO LO   key 13 CRUSH
              key 2  1/2     key 6  HALF    key 10 ISO MID  key 14 PHASER
              key 3  1/4     key 7  ECHO    key 11 ISO HI   key 15 JET
              key 4  1/8     key 8  VERB    key 12 MOTION   key 16 VOWEL
```

REPEAT is the beat repeats, TIME the sixteenth, half time and the two throws, FILTER the isolator and the motion filter, COLOUR the crusher, phaser, flanger and vowel filter. On the black row, 1 2 3 are the three voices' mutes in their colours (as the voices are numbered in the bar at the foot of the screen), KIK TOP S+C H+S the drum mutes, REV STP DN UP reverse, tape stop and the two sweeps. A black key not pressed is drawn black, with a line under its name; pressed, it fills like a pad (latched: a white dot at its foot). The caption names the pad in full (MUTE VOICE 1, SWEEP DOWN).

| Key | Pad | Does |
| --- | --- | --- |
| key 1 (F3) | **1/1** | replays the bar before (the sequencer: every voice plays the last bar again; needs the transport running) |
| key 2 (G3) | **1/2** | replays the half bar before |
| key 3 (A3) | **1/4** | repeats the last quarter note, on the grid |
| key 4 (B3) | **1/8** | repeats the last eighth |
| key 5 (C4) | **1/16** | repeats the last sixteenth |
| key 6 (D4) | **HALF** | half time: the mix at half speed |
| key 7 (E4) | **ECHO** | throws the mix into the delay; it rings out after you let go |
| key 8 (F4) | **VERB** | throws the mix into the reverb; it rings out |
| key 9 (G4) | **ISO LO** | isolate the lows: only the mix below 220 Hz |
| key 10 (A4) | **ISO MID** | isolate the mids: only 220 Hz to 1.1 kHz |
| key 11 (B4) | **ISO HI** | isolate the highs: only above 1.1 kHz |
| key 12 (C5) | **MOTION** | a band-pass that sweeps up and down in time with the beat |
| key 13 (D5) | **CRUSH** | a subtle bit crusher: a little thin and papery, gritty |
| key 14 (E5) | **PHASER** | a phaser on the whole mix |
| key 15 (F5) | **JET** | a jet flanger on the whole mix |
| key 16 (G5) | **VOWEL** | a vowel (formant) filter on the whole mix |
| F#3 | **V1** | mute voice 1 |
| G#3 | **V2** | mute voice 2 |
| A#3 | **V3** | mute voice 3 |
| C#4 | **KICKS** | mute the kicks and the low tom |
| D#4 | **TOPS** | mute every drum but the tops: snare, clap, the hats, shaker |
| F#4 | **SH+CL** | mute every drum but the shaker and the clap |
| G#4 | **HT+SN** | mute every drum but the hats and the snare |
| A#4 | **REVERSE** | the mix backwards |
| C#5 | **STOP** | tape stop |
| D#5 | **SWP DN** | a low-pass sweeping down, then held |
| F#5 | **SWP UP** | a high-pass rising, then held (the riser) |

**The isolator** (Ben: "isolate, as in - I want to hear this band"; "Daft punk values of 220hz bass 1.1khz mids, high 1.1khz +"). Hold one ISO pad and you hear only that band; hold two and you hear both; hold all three and you hear the whole mix again. The bands are Linkwitz-Riley crossovers (24 dB an octave), so they add back up to the mix: all three held measure within 0.1 dB of the dry level at every frequency, and two held are exactly the mix without the third. Pressing and letting go crossfades (no click). The three pads share their knobs: **LOW X** (the low crossover, 220 Hz to start; 80 to 500 Hz), **HIGH X** (1.1 kHz to start; 600 Hz to 4 kHz) and **AMOUNT** (100 %: the other bands gone; 50 %: down 6 dB).

**The mutes** (Ben: "Hold to mute, latch with OCT+"). Each mutes its part while you hold it, and OCT+ latches it like any pad. A muted part keeps playing unheard, so it comes back exactly in place, with a short fade (about 6 ms) so nothing clicks. The drum mutes go by the 16 slots:

| Mute | Silences | Leaves |
| --- | --- | --- |
| **KICKS** | KICK, KICK 2, LO TOM | everything else |
| **TOPS** | KICK, KICK 2, RIM, LO TOM, HI TOM, CRASH, RIDE, CONGA, COWBELL | SNARE, SNARE 2, CLAP, HAT, OP HAT, PEDAL, SHAKER |
| **SH+CL** | every slot but two | SHAKER, CLAP |
| **HT+SN** | every slot but five | HAT, OP HAT, PEDAL, SNARE, SNARE 2 |

Snare means SNARE and SNARE 2; RIM is not a snare here. Hold several drum mutes and what each mutes adds up: you hear only what **all** of them leave (KICKS with HT+SN: the hats and the snares). A muted kick no longer pumps the voices through DUCK. These mutes are PERFORM's own: they never change the mixer's mutes and solos (hold GLO), and a part is silent if either mutes it.

**The extras.** **REVERSE** and **STOP** take LENGTH (REVERSE) or TIME (STOP) on KNOB 1 and AMOUNT on KNOB 4. **SWP DN** sweeps a low-pass from open down to its RANGE, **SWP UP** a high-pass from the bottom up to its RANGE (a high-pass rising is the classic riser: the mix thins out towards the drop). Each takes its LENGTH to get there, in time with the tempo, and holds there until you let go; let go and the mix comes back smoothly (about 50 ms).

- The repeats lock to the grid. **1/1** and **1/2** are too long for the 0.74-second buffer, so the sequencer replays the bar or half bar before; they need the transport running.
- **ECHO** and **VERB** throw the mix into the whole mix's delay and reverb; they ring out after you let go. The delay's time and the reverb's size and damp are the FX button's pages, not the pads'.
- One time effect plays at a time (a repeat, HALF, REVERSE, STOP or JET: the last pressed; let it go and an earlier one still held comes back), with every colour effect (the ISO pads, MOTION, CRUSH, PHASER, VOWEL, the sweeps), the throws and the mutes on top.

**Latch.** Hold **OCT+** and press a pad, or press **OCT+** while holding pads: they stay on with no key held (a white dot on the pad; **PF** and how many in every header, F+P with a fill on; their names on HOME). Press a latched pad again to turn it off. **OCT-** unlatches every pad (with pads held: only theirs); STOP does too. Latched pads keep playing after you leave PERFORM. The line under the header says it: [-] OFF [+] LATCH.

**PRESETS** while FX is held turns **FX MIX**, the whole mix's effect return (the header's chip names it).

**The screen.** The strip is the one black row: the three voice mutes in their voices' colours (1 purple, 2 blue, 3 coral), the four drum mutes teal (a mute acts on that voice only), then the four extras, white and grey like every effect (the whole mix). The four columns of white keys are named REPEAT, TIME, FILTER, COLOUR. Held: filled (a mute in its colour, an effect white); latched: dimmer with a white dot; played back by the STUTTER lane: a white bar under it; the knobs' pad outlined. The line under the header names the pad you pressed last and says HELD, LATCHED, FROM LANE or LAST PAD.

**The knobs** set the last pad pressed that has knobs (pressing a mute leaves the knobs where they were). KNOB 4 is AMOUNT (the wet level) wherever a pad has one.

| Pad | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| 1/4, 1/8, 1/16 | PITCH (-12 to +12) | DECAY | GATE | AMOUNT |
| HALF, REVERSE | LENGTH | | | AMOUNT |
| ECHO | | FDBK | | AMOUNT |
| VERB | | | | AMOUNT |
| ISO LO, MID, HI (shared) | LOW X (220 Hz) | HIGH X (1.1 kHz) | | AMOUNT |
| MOTION | RATE (1/4 to 2/1 bars; 1/1 to start) | DEPTH (how many octaves it travels) | RESO | AMOUNT |
| CRUSH | BITS (9 to start) | RATE (2: half the sample rate) | THIN (20 %: the lows a touch down) | AMOUNT |
| PHASER | RATE (1/4 to 4/1; 1/1) | DEPTH | FDBK | AMOUNT |
| JET | RATE (2/1: two bars a sweep) | FDBK (80 %) | | AMOUNT |
| VOWEL | VOWEL (U O A E I, and between) | RATE (OFF, or a sweep through the vowels and back in 1/4 to 2/1) | RESO | AMOUNT |
| STOP | TIME | | | AMOUNT |
| SWP DN, SWP UP | LENGTH (1/4 a beat to 4/1 four bars; 1/1 a bar) | RESO | RANGE (where it ends, in Hz) | SLOPE (12 or 24 dB) |
| 1/1, 1/2, the mutes | | | | |

At their start CRUSH is subtle (BITS 9, RATE 2, THIN 20 %: the difference from the dry mix measures about 18 dB down); turn BITS down and RATE up for more. MOTION at its start sweeps from 150 Hz up about four octaves and back once a bar.

The knob settings last until power-off and are not saved, except those recorded into the STUTTER lane.

**From an older project.** A STUTTER lane recorded with an older PHEBUS holds pads that have moved or gone. On loading, each recorded pad becomes the pad it is now where that is honest: LP becomes SWP DN, HP becomes SWP UP, KILL DRUMS becomes SH+CL (the drum mute that leaves least), KILL BASS becomes V1 (or V2, V3 if its VOICE knob picked them), FLNG becomes JET, 1/32, 8T and 16T become the lane's own repeats at those lengths (section 7), and the rest keep their pad. GATE, DROP and LCUT have no pad now: they are dropped, and the screen says how many (LANE: 2 OLD PADS DROPPED).

---

## 7. The STUTTER lane

The STUTTER lane is PHEBUS's FX track: a sequencer part that plays no notes, and no voice. It sequences the PERFORM pads step by step, the way the drum screen sequences a drum sound (Ben: "a selector similar to the drums that you could then add in step by step"), and the pads you play while recording land in it too.

**How to get there** (Ben, 23 Nov 2026, 15:55: "Both on FX as you've recommended but don't walk the PERFORM page"): **tap FX** until the tab row's **STUT** is lit: on a synth voice INS, SENDS, SLICER, MIX, then STUT (the fifth tap from anywhere else); on the drums the same five (INS, SENDS, SLICER, MIX, STUT: the kit's filter is EDIT's). It is a whole-mix screen: the tag **MIX**, the title **STUTTER**, white and grey, whichever voice is selected. The voice stays selected (its name underlined in the strip): ALGORITHM still picks 1, 2, 3 or DRUM and the lane stays on screen. FX again goes round to the voice's first category; any other button leaves it as from any category. PERFORM is not on the way: it is **hold FX** only, from here too.

| You do | Result |
| --- | --- |
| **SELECT** | the pad: 1/1, 1/2, 1/4, 1/8, 1/16, HALF, ECHO, VERB, ISO LO, ISO MID, ISO HI, MOTION, CRUSH, PHASER, JET, VOWEL (PERFORM's columns), V1, V2, V3, KICKS, TOPS, SH+CL, HT+SN, REVERSE, STOP, SWP DN, SWP UP (its black row), then the lane's own 1/4T, 1/8T, 1/16T, 1/8D, 1/16D, 1/32; round. 1/4 to start. The header's chip and the line under it name it |
| **the white keys** | the pad's steps on the page shown: lit, it plays over that step |
| **tap an unlit step** | it lights. Next to a lit step of the same pad it joins it: one **move** |
| **tap a lit step** | it goes out when the key comes up, unless a knob turned. Out of the middle of a move, the move splits in two |
| **KNOB 1** (nothing held) | the amount new steps take: the pad's own PERFORM knob (AMOUNT, TIME on STOP, RANGE on the sweeps), set here or in PERFORM; each step tapped in keeps the value it had. Grey on 1/1, 1/2, the mutes and the lane's own repeats (none) |
| **hold a step + KNOB 1 LEN** | its move's length in steps, from the move's first step (past the lane's end it carries on from step 1) |
| **hold a step + KNOB 2** | its move's amount, named as PERFORM names it: AMOUNT, TIME on STOP, RANGE on the sweeps. 1/1, 1/2, the mutes and the lane's own repeats have none |
| **hold a step + OCT-** | the pad's move over that step goes, all of it (a step that press lit goes out again) |
| **KNOB 2 ON** | the lane ON or OFF, its moves kept (HOME's FX place, KNOB 1 LANE, too) |
| **KNOB 3 PADS** | how many moves, of 31; turn it: every move goes at once (PADS CLEARED. UNDO: SAVE -); SAVE + OCT- brings them back |
| **hold SEQ + OCT-** | the same clear as KNOB 3, at once (PADS CLEARED. UNDO: SAVE -). Hold SEQ + OCT+ does nothing here |
| **KNOB 4 STEPS** | the lane's length, 1 to 64 |
| **OCT-**, **OCT+** tapped | page, 16 steps (a bar) each (they go round; the length is KNOB 4's) |
| **black keys 1 to 4** | the **page tiles** 1 to 4, as on the GRID (Ben: "Black keys 1-4 pick the page; it stays put"): a key shows that bar, as many as the lane has. Lit for the bar in view, blinking for the bar the playhead is on, dim for the others. Not with a step held |
| **SAVE + OCT-** | undo an edit, an erase, a clear, or a take's pads |

**Moves.** Each run of neighbouring steps of one pad is one move, and each move is one of the lane's **31**. The 32nd, or a split that needs one more, says **LANE FULL** and nothing changes. The line under the header says **PADS** and how many of 31.

**The black keys** pick the page (1 to 4, the page tiles) and nothing else on the lane: the strip of repeats is gone (Ben: "Remove it, SELECT does that job"); the other seven are not drawn, dark, and a press does nothing. To play a stutter by hand, **hold FX** for PERFORM. The page shown stays where you put it while the lane plays (the playhead's bar is marked under its tile); a shorter lane loaded or chained in shows its last bar if the one shown is gone.

**The screen**, in the drum screen's order (Ben: "Tiles = picked pad; rows = only the others"). First the pad: its short name tall, in its colour (an effect white, a mute its voice's), beside it its name in words (with a step held: STEP n) and PADS n/31 ("+n" for other moves the rows cannot show). Then its steps: the 16 of the page as tiles in two rows of 8, a move drawn as one bar with its amount at its start, the step held white, the step playing underlined. At the right of the PADS line, the page tiles 1 to 4 (the bar shown light, a white line under the playhead's). Then **the other pads' moves**, quieter, named, under the steps they cover (steps 1 to 8 the first row, 9 to 16 the second), a line under one while it plays. The keys show only the pad picked, as on the drum screen.

**How it plays.** Steps are 1/16 and ignore swing. A move plays its pad over its steps exactly as if you held that pad in PERFORM for those steps, with the move's amount. A pad you play live comes before the same pad in the lane. A lane saved before the pads could be entered by steps keeps its lit steps and plays them as it always did: each shows under its pad (1/4, 1/8, 1/16, 1/32, 1/2, 1/1), costs none of the 31, and becomes a move when a neighbour joins it or a knob changes it.

**Recording on the lane.** **Tap REC on STUT** and the take is the lane's alone: no voice is armed (the strip shows no red dot; the header's red disc says it records). Playing, it records at once; stopped, the REC screen says **press play / hold FX, play the pads** (a key is a lane step, so no note starts it): PLAY starts the take; hold FX to play the pads into it. Turning ALGORITHM during it does not arm a voice. REC again stops it. REC anywhere else arms the selected voice, as ever, and its take records the pads into the lane too.

**What the other buttons do on STUT.** Hold **SEQ**, **ARP**, **EDIT**, **GLO**, **SAVE**, **ENV**, **LFO**: their layers, on the voice still selected, as on any FX page (hold ARP + OCT+: that voice's pattern up a semitone; hold EDIT + OCT-: VOICE 1 CLEARED, at once). **Hold SEQ + OCT-** clears the lane's pads at once, the same as turning KNOB 3 (PADS CLEARED. UNDO: SAVE -; an empty lane says NO PADS IN THE LANE), and hold SEQ's legend says **[-] CLEAR** here. It never reaches a voice from the lane screen (hold EDIT + OCT- does, and names the voice). Hold SEQ's OCT+ (double) is dark and does nothing on the lane: its length is its own KNOB 4. **Hold FX**: PERFORM over it. **PRESETS** does nothing here; **SELECT** picks the pad. **SAVE + OCT- / OCT+** undo and redo the lane's own edits. A **lane step held**: OCT- lit (its move), the other steps lit, every page button dark and ignored until you let go (as with a step held on the GRID).

**Recording pads.** While the sequencer records (REC while playing, any voice, or the lane's own take), each pad you play is written as a span: which pad, from press to release (to the nearest 1/16), and the knob you turned while it played. A latched pad records from latch to unlatch. A pad recorded over its own earlier span replaces it; other pads overdub. Each is a move under its pad, as if entered by steps. The 32nd says LANE FULL: 31 PADS.

---

## 8. Patterns A to D, recording and saving

### Patterns

A **pattern** holds all four voices' sounds and steps, the kit and the STUTTER lane. There are four, **A to D**. **SEQ plays them, SAVE stores them** (Ben: "The sequence button should be in charge of patterns"; storing is a keeping job, SAVE's).

| Control | Does |
| --- | --- |
| **SEQ, SEQ, SEQ** (the A-D category) | four tiles, **PATTERN A to D**, each **STORED**, **PLAYING** (a white bar), **QUEUED** (outlined: it plays at the next bar) or **EMPTY**, as hold SAVE and HOME draw them, on every voice. KNOB 1 the pattern to play; **OCT- / OCT+** the one before / after (stopped, a single tap waits 0.3 seconds, so a double tap loads nothing). Playing: on the next bar (NEXT: A). Stopped: loaded (PATTERN A LOADED). Empty: EMPTY A. **KNOB 4 CHAIN**: OFF or ON (below) |
| **hold SEQ + F#3, G#3, A#3, C#4** | play A, B, C, D (drawn A B C D in the strip; the one playing lit), the quick way |
| **SAVE five times** (the PATTERNS category) | the four patterns, STORED or EMPTY, the one playing marked. KNOB 1 picks one (OCT- / OCT+ too), **KNOB 2 STORE** turned right stores into it; over a stored one it asks (HOLD SAVE TO STORE PATTERN A): hold SAVE until the ring fills |
| **hold SAVE + key 1 to 4** | the shortcut: store into A to D. Over a used pattern it asks (HOLD SAVE TO STORE PATTERN A): SAVE is already held, so the ring fills at once; let go before and nothing is stored |

While a pattern plays, what you change in it is kept in it. **Tap SAVE** on its own for the SAVE pages.

**CHAIN** (SEQ > A-D, KNOB 4 right; OFF to start, kept with the project). With CHAIN on, a stored pattern playing goes on to the next stored one when it has played its own length (its longest voice, in whole bars), A, B, C, D and round again: four 4-bar patterns play as one 16-bar piece. A pattern not stored is skipped (its tile says SKIPPED). The next one is framed and named NEXT, and the line above says where you are: CHAIN: BAR 2 OF 4, THEN B. Each pattern brings its steps, locks, lengths and STUTTER lane, but **the sounds stay as they are**: a sound you change carries on through the chain, and no pattern's stored sound is overwritten. The pattern you leave keeps its steps first, so a take recorded into it is never lost, and recording carries on into the next one (SAVE + OCT- does not reach back across a change). A step held as the next pattern comes in (on the GRID, the drum screen, the STUTTER lane, or notes held in STEP REC) is let go there: letting go and turning a knob do nothing to the new pattern, and what the press already did stays in the one it was made in. The same when a pattern you picked comes in while playing. Start the chain from a stored pattern (picked, loaded or stored). CHAIN off: a pattern change loads that pattern's own sounds, as before.

### Recording live

| You do | Result |
| --- | --- |
| **tap REC, playing** | records now |
| **tap REC, stopped** | arms it (REC READY); recording starts on your first note, or after a count-in. On a synth voice's steps: STEP REC |
| **tap REC again** | stops or cancels |
| **hold REC** | nothing more (Ben: "I don't like the record button taking things away"). To clear the selected voice: **hold EDIT and press OCT-**: cleared at once (VOICE 1 CLEARED. UNDO: SAVE -); SAVE + OCT- brings it back |
| **hold EDIT, OCT- twice** | **RESET VOICE 1**: its steps cleared and its sound back to the voice's start (voice 1 and 3 INIT JUNO, voice 2 the ACID bass; dry). Its level, pan, pattern length, DIV, swing, gate and the key stay. The second OCT- while EDIT is still held, at once (VOICE 1 RESET. UNDO: SAVE -); a third press does nothing more; let go of EDIT and the next EDIT + OCT- clears again. One SAVE + OCT- brings back the steps and the sound as they were before the first press. On the drums the second press does nothing (the kit is changed from PRESETS on HOME) |

The REC screen: KNOB 3 **START** (NOTE or COUNT), KNOB 4 **QUANT** (0 to 100 %, 5 % a click; 0 % to start, kept with the FM-1's settings); the length is SEQ's PATTERN page (or hold SEQ). Rolls are recorded as retrigs. PERFORM pads go into the STUTTER lane. REC tapped on FX's STUT records the lane alone (no voice armed; stopped, PLAY starts it).

**A synth voice records what you play, as you play it** (Ben: "Record as played, QUANT knob"; "Replay exactly as played"). Each note goes on its nearest step of the voice's DIV, but keeps where in that step you played it (its NUDGE) and how long you held it (its LEN, to a tenth of a step). The steps after it are left as they are: no ties are written. So a low note held on a MONO or LEGATO bass while you play a line over it plays back as you played it: the low note stays held under the line, the line glides over it as it did, and letting go of a line note falls back to the held note. On a POLY voice notes held over each other sustain together. **QUANT** pulls each note's start towards its step: 0 % exactly as played, 50 % halfway, 100 % on the step. The length is always what you held. QUANT acts on what you record next; the notes already recorded keep their timing. Swing moves a played note with its step: it keeps its place in the step. Notes played into the same step share it: a chord starts with its first note and lasts as long as its longest; on a MONO or LEGATO voice a second note in a step replaces the first unless the first is still held. The drums, the arp, rolls and STEP REC record as before.

**Erase a note or a sound**: hold its **key** on a screen where the keys play (HOME, a sound page), then press **OCT-**: playing, it goes from each step the playhead passes while you hold the key; stopped, from the whole pattern. SAVE + OCT- undoes it.

**Hold SEQ** (RHYTHM): the white keys **ROLL** (a held key repeats at KNOB 1's RATE: 1/8, 1/16, 1/32, 32T, 1/64; on the drums RETRIG, 1/1 to 1/80; the tiles read the keys in rows from the bottom, as hand play, RETRIG and SELECT do), **KNOB 2 SHIFT** moves the pattern a step later or earlier, **KNOB 3 GATE** (a synth voice; the drums have none: the knob is empty), **KNOB 4 STEPS** in whole bars (1BAR to 4BARS; the steps past the length are kept); F#3 to C#4 play the patterns, D#4 the fill bar, **PLAY** the fill; **OCT-** clears the voice's steps (at once: VOICE 1 CLEARED. UNDO: SAVE -; empty: NOTHING TO CLEAR; on FX's STUT the lane's pads instead), **OCT+** doubles it as a clone (nothing on STUT); **PRESETS** the swing (swing has no knob on this screen). The pattern's GATE, DIV and SWING are also SEQ's PATTERN page (and SHIFT is its 2/2 too, with FILL on KNOB 4: AUTO or STEPS, what a fill plays; see FILL in [section 5](#5-drum-the-drums)).

**Hold ARP** (NOTES): held 0.4 s and let go untouched on a synth voice, it opens KEY's last page (PROG on voice 1, FOLLOW on voices 2 and 3); with OCT- / OCT+ used while held (momentary): transpose the selected voice's pattern a semitone; PRESETS its TRANS. Tap ARP for the arpeggiator pages (ARP: MODE, RATE, RANGE, GATE; ARP 2: SWG, PROB, HOLD, ORD). **MODE**: UP, DN, UPDN, RND, or ORD, the keys in the order you pressed them. **RANGE** +0 plays only the keys held; +1 to +3 climbs that many octaves above. ARP 2's **ORD** sets what UP, DN and UPDN walk: NOTE (low to high) or PLAY (the order pressed). **Recorded, the arp writes one note a step** (its latest), never a pile of notes; chords played by hand still record as chords. **ARP on arpeggiates what is already in the pattern too**: a sequenced chord (recorded from KEYS PROG, a chord mode, or several notes) is played one note at a time by the arp, with its MODE, RATE, RANGE, GATE, SWG, PROB and ORD, for as long as the step lasts (its gate, ties carry it on; a note recorded live: as long as it was held); a single note repeats at the arp's RATE. Keys you hold win over the pattern. FOLLOW still reads the chord, not the arp's note. Ratchets on a step are not played while ARP is on. Turn ARP off for the chords as written. **STOP always quiets the arp**, a latched (HOLD) chord too: it is paused, not cleared, and PLAY or a new key brings it back; ARP off clears it. RANGE can't go below +0. KEYS PROG keys work with the arp: it plays the chord's own notes. On screen the ARP page draws the arp as a row of stones, one a note in the order it plays them, the one playing lit; ARP 2 draws the same stones with its own four on them: SWING moves every second stone late, PROB leaves the stones it may skip hollow, HOLD draws a line under them, and ORD's order is named at the top (BY PITCH or AS PRESSED).

### Saving, switching off, and the spare

Ben (22:45): "Just enough so that I can keep one in the bank. So one live one and one dead one. Or even just the option of turning the device off and on again without having lost what I was working on".

**What the FM-1 keeps by itself.** **This project** (all four voices, the kit, the STUTTER lane, and patterns A to D) saves itself to flash, but **only while stopped**: a flash write stalls the sound for about 50 ms, so nothing is written while the sequencer plays.

| What | Written to flash | Switched off before that |
| --- | --- | --- |
| the working project (sounds, steps, kit, tempo, lane) | 0.3 s after you stop (once the sound has died away under -60 dB and the panel is untouched); a change made while stopped: 2.5 s after your last touch. At most one save every 5 s | lost back to the last save |
| patterns A to D (hold SAVE + key 1 to 4, or SAVE > PATTERNS) | stored at once in memory (PATTERN A STORED), written once stopped, quiet and untouched for 1.5 s | a pattern stored while playing and not yet written is lost |
| the spare (SAVE > PROJECT > COPY) | at once, while stopped (it refuses while playing) | nothing to lose: COPY writes before it says COPIED TO SPARE |
| your kits (SAVE > KITS), user presets (SAVE > USER) | at once, when you store them (a kit while playing: after the transport has stopped, once you confirm) | nothing to lose |
| settings (lights, MIDI, SYNC, the MY HEX kits) | with the patterns: once stopped, quiet and untouched for 1.5 s | the last change |

So the safe habit is the one PHEBUS asks for anyway: **stop, wait a second, then switch off**. Switching off **while playing** loses everything since the last stop (edits, takes, a pattern stored while playing, a tempo change). The FM-1's power switch is not seen by the firmware (it cuts the power in hardware), so there is no last-moment save. An update or UBOOT writes everything first.

**How to tell.** The **white dot** in the header means the project in memory is not yet in flash. **Hold SAVE** and the screen says it in words: PROJECT: SAVED, or PROJECT: NOT SAVED YET (in white), or STOP TO SAVE while playing. SAVE > PROJECT says the same next to THIS PROJECT.

**Hold SAVE** (the patterns' layer, titled PATTERNS), in plain words (Ben, 22:45):

```
 PRESS KEY 1-4: STORE PATTERN                   [-] UNDO [+] REDO
 [ A STORED ] [ B PLAYING ] [ C EMPTY ] [ D EMPTY ]
 PROJECT: SAVED
 IT SAVES ITSELF WHEN YOU STOP
 COPY TO SPARE: SAVE > PROJECT
```

**The spare: SAVE > PROJECT** (tap SAVE once: it is SAVE's first category). One more project, saved in flash beside this one: "one live one and one dead one". The page shows both, so you can tell them apart:

```
 THIS PROJECT            SAVED
 4 PATTERNS  92 BPM
 KIT: CUSTOM
 SPARE
 2 PATTERNS  120 BPM            (or EMPTY)
 KIT: 808
```

| Knob, turned right | Does |
| --- | --- |
| **KNOB 1 COPY** (copy to spare) | copies the whole of this project (its four patterns, kit, sounds, lane) to the spare. Into an empty spare: at once (COPIED TO SPARE). Over a used spare it asks **HOLD SAVE TO COPY TO SPARE**; the hold screen: COPY THIS PROJECT TO SPARE, THE PROJECT IN YOUR SPARE WILL BE REPLACED FOR GOOD (red) |
| **KNOB 2 SWITCH** (switch to spare) | this project and the spare change places, so you can go back and forth between two sketches; nothing is ever lost (SWITCH again is where you started). It asks **HOLD SAVE TO SWITCH TO SPARE**; the hold screen: THIS ONE BECOMES YOUR SPARE, NOTHING IS LOST (white). With the spare empty: SPARE IS EMPTY: COPY FIRST |
| **KNOB 4 NEW** (start new) | a fresh project (the dry start, the 606, 90 BPM, patterns A to D emptied). It asks **HOLD SAVE TO START NEW**; the hold screen's title is START A NEW PROJECT. **With the spare empty**, the project you leave (its four patterns too) is saved as your spare first: THIS ONE IS SAVED AS YOUR SPARE, NOTHING IS LOST (white; SWITCH brings it back). **With the spare used**, the spare is untouched and this project goes: THIS ONE AND ITS PATTERNS WILL BE ERASED FOR GOOD, YOUR SPARE STAYS AS IT IS (red) |

There is no LOAD: SWITCH does it without losing this project (to load the spare over this one, SWITCH, then COPY). All three work only while stopped (STOP PLAYING FIRST). A power cut during COPY or SWITCH never loses either project: SWITCH is one small write that turns a pointer, and COPY writes the new copy beside the old one and switches over only at the end (tested with a cut after every single write).

- **Not in a project**: SYNC, the MIDI settings, the lights and the menu settings belong to the FM-1.

PHEBUS reads projects saved by the firmware it grew from; other firmware cannot read PHEBUS's projects.

---

## 9. FX, GLO and the mixer

### The FX button: this voice, then the whole mix

Ben: "Voice FX, then mix FX". **Tap FX** for the selected voice's own effects, in its colour: **INS** (its three inserts, SEL: FX 1, 2, 3), then **SENDS**, then **SLICER** (on the drums the same order: the kit's INS, the selected sound's SENDS, the kit's SLICER). One more press is **MIX**: the whole mix's effects, white and grey with the tag **MIX**, after a divider in the tab row, whichever voice is selected. One more is **STUT**, the **STUTTER lane** ([section 7](#7-the-stutter-lane)), the whole mix's stutter sequence (Ben, 23 Nov 2026, 15:55: "Both on FX"). FX again goes round to INS. **Hold FX** for PERFORM ([section 6](#6-perform-the-pads)): PERFORM is never a tap category ("The perform page is only in the long press for FX button").

| FX taps (synth voice) | 1 | 2 | 3 | 4 | 5 | 6 |
| --- | --- | --- | --- | --- | --- | --- |
| category | INS | SENDS | SLICER | MIX | STUT | INS again |
| colour | the voice's | the voice's | the voice's | white | white | |

| MIX page (SEL) | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| **DELAY** | TIME | FDBK | COLOUR | MIX (its return) |
| **REV/CHO** | SIZE | DAMP | RATE (the chorus's) | DEPTH (the chorus's) |
| **MASTER** | DUST | DUCK | | |

There is one delay, one reverb and one chorus for the whole FM-1. Each voice sends to them from its own **SENDS** page; each drum sound from its own FX > SENDS; PERFORM's ECHO and VERB throw into them. DUST is an old sampler and record; DUCK pumps the synth voices on every kick. **MIX is one white screen whichever voice is selected**, and each page draws what its knobs do: DELAY its taps (spaced by TIME, falling by FDBK), REV/CHO the reverb's tail over the chorus's wave, MASTER the output meter with the DUCK's dip and the DUST. With the drums selected the white keys are the drum voice's steps on these pages (a tap sets a hit of the selected sound; the page of steps follows the playhead as on the drum screen); on a synth voice they play notes. The knobs are not lockable there.

### GLO: the settings

Tap **GLO** for its categories, one a press: **GLOBAL**, **SYSTEM**, **MIDI** (SEL: MIDI 2, MIDI 3), **DEVICE** (the FM-1's own settings, [section 10](#10-settings-midi-and-usb)), then GLOBAL again; the tabs read GLOB SYS MIDI DEV. The tag is **GLO**, white and grey. Each knob is a row: its number, its name and its value at the right; the dials under say the same. Each setting has one home: MIDI OUT and IN are on MIDI 2 only.

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| **GLOBAL** | BPM (40 to 240): **the tempo, its one place** | CLICK (OFF, REC, ON) | TUNE | |
| **SYSTEM** | SYNC | USB: the port's state (OFF, WAIT, BUS, ENUM) until a computer has set it up, then CPU in % | | |
| **MIDI** | CH1 | CH2 | CH3 | CH4 |
| **MIDI 2** | IN | OTHER | OUT | BEND |
| **MIDI 3** | KNOBS | **LEARN** (MIDI LEARN on / off) | **CLEAR** (forget every learned CC: turn right, HOLD SAVE TO CLEAR MIDI LEARN, hold SAVE until the ring fills; it shows how many CCs are learned and is grey when there are none) | |
| **SCREEN** (DEVICE) | SAVER (30S, OFF) | | | |
| **LIGHTS** (DEVICE) | DISCO | LIGHTS | KEYS | NOTES |
| **AUDIO** (DEVICE) | LOWCUT | USB (MIX, FULL, STEMS) | | |
| **TOOLS** (DEVICE) | CALIB (the hardware calibration: turn right) | ABOUT (turn right) | LOAD (turn right) | |

### The mixer (hold GLO)

Hold **GLO** for the mixer (hold it until it shows, about 0.4 seconds, untouched, and let go to keep it). It is one map, whichever voice is selected (Ben, 14:19: "This global screen is kind of hard to figure out ... What voice is the keys?"): the **16 white keys are the 16 drum sounds**, the black keys **F#3 G#3 A#3 C#4 are voice 1, 2, 3 and the drums**.

The 16 tiles are the drum grid (Ben, 21:10: "make notes 1-4 mute the drum voices in the left column, 5-8 ... column 2, 9-12 ... column 3 and 13-16 ... the right hand column"), each key down its column, top to bottom:

| | Column 1 | Column 2 | Column 3 | Column 4 |
| --- | --- | --- | --- | --- |
| **top row** | HAT (key 1) | OP HAT (key 5) | RIDE (key 9) | CRASH (key 13) |
| **row 2** | PEDAL (key 2) | CONGA (key 6) | C-BELL (key 10) | SHAKER (key 14) |
| **row 3** | KICK 2 (key 3) | LO TOM (key 7) | HI TOM (key 11) | CLAP (key 15) |
| **bottom row** | KICK (key 4) | RIM (key 8) | SNARE 2 (key 12) | SNARE (key 16) |

```
 black keys   F#3 V1   G#3 V2   A#3 V3   C#4 DRUM          (the other seven black keys: nothing, not drawn)
 white keys   1-4      HAT  PEDAL  KICK 2  KICK            (the left column, top to bottom)
              5-8      OP HAT  CONGA  LO TOM  RIM          (column 2)
              9-12     RIDE  C-BELL  HI TOM  SNARE 2       (column 3)
              13-16    CRASH  SHAKER  CLAP  SNARE          (the right column)
```

**Not the order you play in.** On the mixer the keys count down the columns (Ben's 21:10 order, kept at 22:46), as PERFORM's pads do; when you play the drums by hand, RETRIG or turn SELECT, they count the Rytm's way, along the bottom row first (key 1 KICK, key 4 SNARE, key 13 HAT, key 16 CRASH). The tiles are the same picture either way. In the simulator, playing by hand: **Z** KICK, **X** RIM, **C** SNARE 2, **V** SNARE, **B** KICK 2, **N** LO TOM, **M** HI TOM, **,** CLAP, **.** PEDAL, **/** CONGA, **Q** C-BELL, **W** SHAKER, **R** HAT, **Y** OP HAT, **U** RIDE, **O** CRASH.

| Control (GLO held) | Does |
| --- | --- |
| **tap a key** | mute that drum sound (the table above: key 4 the KICK, key 16 the SNARE) or voice (yellow M); again: unmute |
| **hold OCT+ and tap a key** | solo it (ice-blue S): "plus = only this"; again: off. Several solos add up |
| **OCT-** | every mute and solo off |
| **SEL** | the second page: the knobs set the pans (L, C, R); SEL again: the levels |
| **KNOB 1 to 4** | the levels (or the pans) of voices 1, 2, 3 and the drums |
| **PRESETS** | the **TEMPO** |

**A solo is a solo.** Solo anything, a voice or a drum sound, and only what is soloed is heard: solo the snare and voices 1 to 3 go quiet with the other drums; solo voice 1 and the drums go quiet. Solo the DRUM key (C#4) to hear every drum and no voice. A muted voice or sound fades out in a few milliseconds; a muted voice's pattern runs on silently. The mutes and solos are performance state (OCT- clears them all).

**The screen.** The line under the header says what a tap does: TAP A KEY: MUTE, and the -/+ legend at its right: [-] CLEAR, [+] SOLO. Under it, in the black-key strip's place, the four voices, each over its knob's column: its name in its colour and its level as a bar with the meter running in it. Then the 16 drum sounds as 4 x 4 tiles in the drum grid (cymbals and hats at the top, KICK bottom left, SNARE bottom right; keys 1 to 4 the left column, top to bottom), each named in teal; the tile that changes is the one under the key you pressed. Muted: the tile or cell yellow with an M in a black tab; soloed: ice blue with an S; silenced by a solo elsewhere: dark grey. The four dials are the levels (LEVEL) or, after SEL, the pans (PAN), each in its voice's colour.

**In the simulator.** Hold GLO: keep the **6** key down, or double-click (or shift-click) GLO on the page so it stays down (click it again to let go). Mute: click a key, or press its computer key (the white keys **Z X C V B N M , . /** then **Q W R Y U O**; F#3 G#3 A#3 C#4 are **S D F H**). For the drum sounds that is:

| Computer key | Z | X | C | V | B | N | M | , |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Sound | HAT | PEDAL | KICK 2 | KICK | OP HAT | CONGA | LO TOM | RIM |
| **Computer key** | **.** | **/** | **Q** | **W** | **R** | **Y** | **U** | **O** |
| Sound | RIDE | C-BELL | HI TOM | SNARE 2 | CRASH | SHAKER | CLAP | SNARE |
 Solo: hold **]** (OCT+) as well, or shift-click OCT+ on the page so it stays down, then click the key (shift-click OCT+ again to let it up). Clear: **[** (OCT-). The pans: **2** (SEL).

---

## 10. Settings, MIDI and USB

### DEVICE: the FM-1's own settings

GLO's last category, **DEVICE** (tap GLO until it shows). Its four pages are normal GLO pages, with the header GLO, the tab row and the dials: **SEL** goes to the next page (round), KNOB 1 to 4 set the rows, OCT- / OCT+ step the knob last turned, GLO goes on to GLOBAL. These settings belong to the FM-1, not to a project, and are kept once the music stops.

| Page | Knobs |
| --- | --- |
| **SCREEN** | SAVER (KNOB 1; 30S: the screensaver comes on by itself after 30 seconds without a knob or button; OFF: never) |
| **LIGHTS** | DISCO, LIGHTS, KEYS (OFF, C, WHITE, ALL), NOTES |
| **AUDIO** | LOWCUT (the speaker's), USB (USB audio: MIX, FULL, STEMS) |
| **TOOLS** | CALIB (the hardware calibration), ABOUT, LOAD |

USB takes effect at the next start (the row says RESTART until then). CALIB, ABOUT and LOAD open with a turn right; ABOUT shows PHEBUS, its version, the flash chip and the credits on two pages (KNOB 2 right again for the second, left for the first), and OCT- goes back to TOOLS. LOAD shows how hard the two processors are working: CPU0 and CPU1, the average and the peak over the last 3 seconds (100 % is all the time there is; from 85 % the overload guard starts to lighten the load, so a peak from 85 % shows in red). Under CPU0's bar, **PEAK: WORK, WAIT, I/O** splits CPU0's peak into its own sound work, the time it waited for CPU1 to finish its share, and I/O (the keys, the lights and the USB audio); a big WAIT means CPU1 had the heavier share at that moment. Then, since power-on, how often the guard stepped in (OVERLOADS, HEAVY ones at 95 %), and under it **SAVER ON**: how many of those came while a screensaver was showing, with CPU0's highest peak while one showed. DROPOUTS (moments the sound could not keep up), and what it lightened: EFFECTS THINNED (ISO and PHASER in their lighter form, still heard), DRUM SOUNDS CUT (the quietest drum sounding at that moment, never a kick while another sound is left), TAILS FADED, NOTES FADED and MODAL MODES CUT. Only the counts above 0 are listed, so it all fits on one page (SINCE POWER-ON: NONE when nothing has happened yet). It updates twice a second; OCT- goes back to TOOLS. While the guard is at work a screensaver's picture holds still for that moment (drawing it takes time from the sound), then goes on from where it paused. MIDI LEARN's CLEAR is on GLO > MIDI 3, beside LEARN.

### The lights and DISCO

Every button and key has an LED with three levels: **lit**, a **glow** (about a twenty-fourth as bright) and a **backlight** (fainter still; GLO > DEVICE > LIGHTS sets it). The knobs have none.

**While you hold something** (a button, OCT- or OCT+, a step, a key, a pad), every button and key that does something together with it is lit and everything else is dark, the backlight too; the button you hold stays lit. A dark button does nothing with what you hold (pressed, it is ignored). A question waiting (HOLD SAVE TO ...) lights SAVE alone, pulsing. **With nothing held, SEL glows when a tap of it has a page to turn** (the category shown has two pages or more: the tab row's "2/4", the drum screen's halves, GRID's TRIG 1/2, HOME's screensaver scenes); where it would do nothing (a category of one page, a screensaver that came by itself, which a press only wakes) it is dark. Held, a mixer's SEL (the pans) or a mapping's SEL (the other LFO or envelope) is lit with the hold's other hints. Black keys light only where the screen's strip draws them (and as notes where the keys play notes); a black key with no job stays dark even pressed.

| Hold | Lit |
| --- | --- |
| **SEQ** | PLAY (fill), OCT- OCT+ (clear, double; with PLAY held: unlatch, latch; on FX's STUT OCT- alone, the lane's pads), the white keys (roll / retrig), F#3 G#3 A#3 C#4 D#4 (A B C D BAR) |
| **SAVE** | OCT- OCT+ (undo, redo), keys 1 to 4 (store) |
| **EDIT** | OCT- (clear the voice) |
| **ARP** | OCT- OCT+ (a semitone; synth voices) |
| **GLO** | the 16 white keys (the drum sounds), F#3 G#3 A#3 C#4 (the voices), SEL (the pans), OCT- while anything is muted or soloed (clear) |
| **FX** | every key (all 27 are pads); OCT+ while a pad is held (latch), OCT- while something is latched |
| **LFO / ENV** (mapping) | SEL (the other source), OCT- (remove) |
| **OCT- / OCT+** | the other (octave 0) |
| **a step** | the page buttons with another page to show (EDIT ENV LFO FX SEQ), SEL, OCT- (erase), the other steps |
| **a key (a note, a sound)** | OCT- (erase it from the pattern) |

**DISCO** (GLO > DEVICE > LIGHTS, KNOB 1; kept with the device's settings, not the project; NORMAL to start): how much the lights move.

| Light | QUIET | NORMAL | SHOW |
| --- | --- | --- | --- |
| the page's button, the held button, REC recording, the octave | glow | lit | lit |
| the hints of a hold (above) | backlight | lit | lit (they win over the show) |
| SEL with nothing held, when it has a page to turn | backlight | glow | glow |
| the confirm's SAVE | glow, still | pulses | pulses |
| a layer kept open (LOCK) | glow, still | blinks | blinks |
| PERFORM: pads held / latched | glow, still | lit / blinking | lit / blinking |
| the steps (GRID, drum screen, lane), the step held, the keys held | glow | lit | lit |
| the play head over the steps, the lane's blinking steps | off | blinks | blinks |
| PLAY on each beat, the count-in's beats | off (PLAY glows while playing) | flashes | flashes |
| REC armed | glow, still | blinks | blinks |
| drum hits on the keys, NOTES (the synth's notes) | off | lit | lit |
| the landmarks (keys 1 5 9 13), the KEY page's chord keys | backlight | glow | glow |
| the LIGHTS and KEYS backlight (GLO > DEVICE) | at most LOW | as set | as set; every button's backlight HIGH |
| the keys dancing: every voice's notes, the drum hits, the step running along the white keys, the mix's level up from the lowest key | off | off | on (nothing held, keys playing notes) |
| HOME's FLOW band | stands still | flows | flows |
| the screensavers | opened, or after 30 s untouched (SAVER) | opened, or after 30 s untouched (SAVER) | opened, or after 30 s untouched (SAVER) |
| the boot screen (3 s) | as always | as always | as always |

DISCO is a ceiling over LIGHTS, KEYS and NOTES: they still set what they set, but QUIET holds the backlight at LOW at most and turns NOTES off whatever it says (the NOTES row is grey then). **QUIET also dims the screen** (Ben's answer): everything on it is drawn at about half its light (9/16), still readable; NORMAL and SHOW bring it back. The FM-1's screen light itself is on or off only (a plain switch line in its wiring), so the dimming is done in the picture; it does not save battery.

### Screensavers

The screensaver is HOME's second category: on HOME tap **HOME** again (the **>** after the deck's FLOW band): one of the five opens, picked at random, never the one shown last, with a small grey caption for a couple of seconds ("1/5 FLOW   SEL: NEXT"). **SEL** goes to the next one: **FLOW**, **EYES**, **DESERT**, **THIRD EYE**, **BEACH**, each driven by the four voices' levels in their colours. **BEACH** is the four characters on a tropical beach by a trippy ocean: while the song plays each dances on the beat as long as its own voice sounds (the crocodile with the drums) and hops on its notes; otherwise they sway gently. With DISCO on QUIET the beach stands still. HOME again is HOME, or, when HOME brought you here from another page or from a layer kept open (two or three taps of HOME with nothing else touched in between), the screensaver is drawn over where you were and HOME takes it away: the same page, the keys' mode and the layer kept open. Any other page button closes it. Nothing is drawn across them as a line; once in a long while (about every half minute at most, a kick very rarely) a few rows slip sideways for a moment. At power-on a boot screen of about 3 seconds shows one of the five at random, a different one each time, with PHE and BUS in black (over BEACH: its sea and sky, without the characters); any key skips it.

**The keys stay live.** Under the screensaver the keys do what they did on the page underneath: PERFORM's pads (and its black-key mutes) when PERFORM is kept open, the mixer's mutes, notes, the drums' pads, CHROMATIC. The screen shows only the picture. On the steps (a voice's GRID, the drum screen, the STUTTER lane) the keys play notes instead, so a pattern is never changed out of sight; the steps are back when the screensaver goes. EDIT and SAVE kept open are not carried under it (their keys erase and store).

**By itself after 30 seconds.** With GLO > DEVICE > SCREEN > SAVER on 30S (the default), the screensaver fades up by itself after 30 seconds without a knob (MASTER too), OCT- / OCT+ or a panel button. Playing the keys, MIDI and the music playing do not count. It comes over whatever page you are on, and the keys stay live as above. Any knob, OCT- / OCT+ or panel button wakes it, back to exactly the page you were on, and that touch only wakes it (it changes nothing). **PLAY** and **REC** work as always and do not wake it. It does not come on while a question or a message is on screen, while recording, armed or in STEP REC, while a step or a button is held, during the boot screen, or with EDIT or SAVE kept open. SAVER on OFF: only HOME opens it.

### MIDI

- **CH1 to CH4** (GLO > MIDI): the channels of voices 1, 2, 3 and the drums (1, 2, 3 and 10 to start). OFF: nothing in or out.
- **IN** (MIDI 2): one channel plays the selected voice, NOTES (each channel its voice), or CLOCK only. **OTHER**: SEL or OFF. **OUT**: KEYS (what you play) or SEQ (the sequencer too). **BEND**: 1 to 12 semitones.
- **KNOBS** (MIDI 3): what a controller's knobs do: PANEL, AUTO, 1-8, 70-77 or GM.
- **SYNC** (GLO > SYSTEM): INT, USB or TRS. START plays from the top, CONTINUE carries on, STOP stops; with no clock pulse for half a second, the FM-1 goes back to its own tempo.
- **CCs** (with MIDI 3 KNOBS on GM; PANEL takes 70 to 77 for the FM-1's knobs): 5 GLIDE, 7 LEVEL, 10 PAN, 71 RESO, 72 release, 73 attack, 74 the voice filter's CUTOFF (on the drum channel: the drum voice's FILTER), 75 decay, 91 / 93 / 94 the reverb, chorus and delay sends (the SENDS page), 64 sustain, 120 and 123 all sound and all notes off, 121 reset.
- **Program Change** loads the voice's n-th sound (on the drum channel, kit n). **MIDI LEARN**: GLO > MIDI 3, KNOB 2 LEARN right (LEARN in every header), turn a knob (or SELECT) on screen, move the controller's knob; KNOB 2 left ends it. KNOB 3 CLEAR forgets every learned CC (turn right, then hold SAVE).
- MIDI comes in on the 3.5 mm TRS jack (try the other adapter type if nothing plays) or USB from a computer or phone. A USB keyboard plugged straight in cannot work. No Bluetooth MIDI.

### USB audio

The FM-1 is a class-compliant USB audio input. GLO > DEVICE > AUDIO > USB: **MIX** (the whole mix, following the MASTER knob), **FULL** is a fixed level, **STEMS** (next start) gives six channels: each voice mono plus the effects return in stereo, at 44.1 kHz.

---

## 11. Backup and install

**Back up first.** The backup page (`web/editor.html`, Chrome or Edge, FM-1 on USB) has three buttons: **Connect**, **Save backup** and **Restore**. A backup holds the working project with its kit, the four patterns, the 32 user presets, the MY HEX kits, your drum kits MY KIT 1 to 6, your spare project (while there is one) and the settings. A backup made without your kits or without the spare still restores; it leaves those on the FM-1 as they are. Save one before you flash anything. A format 8 backup is refused by firmware older than its protocol.

**Build.** See [BUILDING.md](BUILDING.md): `./build.sh` with JieLi's toolchain and the AC79 SDK (on GitHub Actions or in Docker). The package is `build/phebus.fwsc` (the same file as `build/felucca.fwsc`), with the identity **FM-1_926**.

**Install** ([section 14](#14-the-first-install) has the order and the checks):

- from the command line: `python3 tools/fm1_install.py build/felucca.fwsc` (needs `pip3 install mido python-rtmidi`); `--info` shows the connected FM-1's identity;
- or a local copy of the web installer, as BUILDING.md describes.

**Recovery.**

| Situation | What to do |
| --- | --- |
| it will not start | hold **OCT-** while switching on: PHEBUS USB RESCUE. Install again. Two failed starts in a row also come up in rescue |
| an install stopped half-way | the FM-1 waits in update mode: install again |
| buttons or knobs do the wrong thing | hold **OCT- and OCT+** while switching on, or GLO > DEVICE > TOOLS > CALIB |
| UBOOT is needed | hold OCT- and OCT+ for 5 seconds while stopped; let go to cancel |
| it no longer starts at all | recovery needs FM-1-transporter (see BUILDING.md) |
| back to the official firmware | save a backup, then M-VAVE's updater, M-UPGRADE, and the official firmware from m-vave.com (not tested with PHEBUS) |

---

## 12. Every gesture

The four ways ([section 2](#2-the-controls-and-the-screen)): a labelled button (again: its next category), SEL (PAGE: the next page inside), SELECT (knob 5: the type; on the drums the sound), and only then holds and combos. Every control has one idea (section 2's first table).

### The same gesture, the same meaning

| Gesture | Means, wherever it works |
| --- | --- |
| tap a labelled button | its group's first category; on it already, the next category (round). From the steps with nothing held: that button's real page |
| tap SEL | PAGE: the next page of the category shown (round); one page: nothing |
| SELECT | knob 5: the type of the page (synth); the sound (drum screen). No chip in the header: nothing |
| tap OCT- / OCT+ | the screen's minus / plus (the table below; the legend says what) |
| OCT- / OCT+ twice within 0.3 s | the octave down / up (CHROMATIC: its keys' octave); both at once: 0 |
| OCT- with a thing held | remove it: a step, its locks, a key's note or a drum sound's hits from the pattern, the held pads' latches; with EDIT held the voice (at once; SAVE + OCT- undoes it) |
| OCT+ with the thing held | latch it (PERFORM pads; the FILL: SEQ + PLAY + OCT+); on the mixer, OCT+ with a key held, in either order: solo it ("plus = only this") |
| hold a button | its layer: a performance layer or a shortcut; with OCT- / OCT+ its minus and plus; with PRESETS its pair |
| hold a layer button 0.4 s (its screen shows), untouched, let go | keep the layer open (LOCK), every layer |
| hold SAVE (a question showing) | yes: the ring fills, it is done |
| hold a step + a page button / SEL + a knob | the lock view, a lock on that page (Ben's Rytm lock): one of the three three-control gestures, with the FILL's latch (SEQ + PLAY + OCT+) and the mixer's solo (GLO + a key + OCT+) |
| a black key | its job only where drawn in the strip; elsewhere a note or nothing |

### What a single tap of OCT- / OCT+ does, screen by screen

| Screen | OCT- / OCT+ tapped | Legend |
| --- | --- | --- |
| the synth steps (TRIG, PATTERN), the drum screen (every tab), the STUTTER lane | the page of steps before / after (OCT+ on the last adds a copy of it; the lane goes round) | STEPS |
| SEQ's A-D | the pattern before / after (queued while playing, loaded stopped) | PATT |
| a step held (steps, drums) | OCT-: remove (the step on TRIG; on a lock view the last lock, every lock, then the step). OCT+: nothing | ERASE |
| a lane step held | OCT-: its recorded pads | ERASE |
| STEP REC | the step before / after (the red frame) | STEP |
| the drums' CHROMATIC | the sound before / after | SOUND |
| SAVE > PRESETS | the sound before / after (a synth voice; the drums have no SAVE > PRESETS: KITS) | SOUND |
| SAVE > KITS | the kit place before / after | KIT |
| SAVE > USER | the slot before / after | SLOT |
| every other page (the sound pages, ARP, KEY, GLO, FX's MIX) | the knob last turned there (or SELECT) one fine step down / up; nothing turned yet: nothing | the knob's name (RESO, BPM, TYPE ...) |
| SAVE > TOOLS and SAVE > PROJECT (their knobs are GO knobs) | nothing | none |
| HOME, the screensaver, the REC screen | nothing | none |
| ABOUT and LOAD (GLO > DEVICE > TOOLS) | OCT- goes back to TOOLS | none |
| a layer | the layer's own (the table in section 2) | at the right of the line under the header |
| the mixer (hold GLO) | OCT-: every mute and solo off; OCT+ held with a key: solo | CLEAR, SOLO |

### Anywhere

| Gesture | Does |
| --- | --- |
| tap PLAY | start or stop (with SEQ held: the FILL) |
| tap REC | record or arm (stopped, on a synth voice's steps: STEP REC) |
| hold REC | nothing more |
| tap HOME | HOME; on HOME the screensaver; on the screensaver HOME, or where HOME's taps began (the page, the keys' mode, a layer kept open, live under it) |
| hold HOME | nothing (the FM-1's settings are GLO > DEVICE) |
| tap EDIT, ENV, LFO, FX, SEQ, ARP, GLO, SAVE | that button's categories, one a press (the button map, section 2) |
| tap SEL | the next page |
| ALGORITHM | the voice: 1, 2, 3, DRUM, on every screen; on HOME then FX (the whole mix's knobs) |
| PRESETS | the selected voice's sound, on every screen of it (drums: on the drum screen the selected slot's sound, elsewhere the whole kit); with a button held, its pair |
| MASTER | the volume, always |
| a key held, then OCT- | that note or sound erased from the pattern |
| hold SAVE + OCT- / OCT+ | undo / redo |

### Sound pages and the synth steps

| Gesture | Does |
| --- | --- |
| EDIT / ENV / LFO / FX | OSC, FILT / AMP, FILT ENV / LFO 1, LFO 2, MATRIX / INS, SENDS, SLICER, MIX |
| SEL | OSC 1 to 4, FILT 1 to 2, LFO 1's sync page, FX 1 to 3, the MIX pages |
| SELECT | OSC: Type; FILT: TYPE; FX 1 to 3: TYPE; SLICER: mode; LFO 1, LFO 2: WAVE |
| SEQ | the steps: TRIG, again PATTERN, again A-D |
| a FILT ENV knob while LINK is AMP | the filter's envelope becomes OWN |
| keys | notes (sound pages); steps (SEQ) |
| steps: tap an empty / set step | set with the pen / clear on release (a quick tap; held 0.4 s+ it stays) |
| steps: a page button, nothing held | its real page (the steps go) |
| steps: hold a step + a page button / SEL | the lock view (LOCK: page); let go: TRIG |
| steps: hold a step + knob or SELECT | lock (TRIG: NOTE LENGTH VEL COND; SEL: FLAG RETRIG NUDGE; the drums' TRIG: NOTE CHANCE VEL COND, SEL: LENGTH RETRIG NUDGE CURVE) |
| steps: hold a step + OCT- | remove (TRIG: the step; a lock view: the last lock, every lock, the step) |
| steps: nothing held, TRIG 1/2 / 2/2 | NOTE (pen), STEP, HIT, VEL / SPICE |
| steps: OCT- / OCT+ tapped | pages of steps (OCT+ on the last adds one); the page picked stays put |
| steps: black keys 1 to 4 | the page tiles: bar 1 to 4, as many as the pattern has; the bar picked stays put |
| steps: tap REC | stopped: STEP REC; playing: LIVE REC |
| STEP REC: keys, SEQ, ARP, KNOB 2, OCT- / OCT+ | note or chord, rest, tie, the cursor, the step before / after |
| KEY pages, chord mode: black keys held | 3RD, 7TH, SUS4, 9TH, INV (drawn) |
| a sound page: hold LFO / ENV + a knob | map that LFO / envelope onto the knob (bipolar; 0 removes); SEL the other source; OCT- remove them here |

### Drum screen

| Gesture | Does |
| --- | --- |
| SELECT | the selected sound (the header's chip names it), in the Rytm order: KICK, RIM, SNARE 2, SNARE, KICK 2 ... CRASH, round. On the kit's INS and SLICER pages: the insert's type, the slicer's mode (KIT FLT: nothing) |
| EDIT / ENV / LFO / FX / SEQ | SRC, FLTR, KIT FLT / AMP / LFO / INS, SENDS (the sound's), SLICER, MIX, STUT / TRIG, PATTERN, A-D (also with a step held) |
| SEL | the page inside (SRC 1/3 .., FLTR 2/2, TRIG 2/2, PATTERN 2/2, the MIX pages) |
| tap an empty step / a hit | a hit / clear on release |
| hold a step + knob | lock on that sound's hit (on FX: the drum voice's own page) |
| hold a step + OCT- | remove (the last lock, every lock, the hit; on TRIG the hit) |
| OCT- / OCT+ tapped | pages of steps (A-D: the pattern) |
| tap ARP | CHROMATIC mode (OCT- / OCT+: the sound; twice quickly its octave; ARP again: off) |
| hold SEQ + key | RETRIG (KNOB 1 its rate) |
| hold SEQ + PLAY (+ OCT+) | FILL while held (latched) |
| PRESETS | the selected slot's sound (SOUND 808 SNARE; turn back: the sound you had; SAVE + OCT-: undo) |

### STUTTER lane

| Gesture | Does |
| --- | --- |
| tap FX (from INS, SENDS, SLICER, MIX) | reach it: STUT, after MIX; again: round to INS |
| tap a step | light it / put it out on release |
| SELECT | the pad |
| black keys 1 to 4 | the page tiles: bar 1 to 4; the bar picked stays put. The other black keys: nothing |
| hold a step + KNOB 1 / KNOB 2 / OCT- | its move's length / its amount / the move goes |
| KNOB 1 to 4 | the amount for new steps, ON, PADS (turned: clears every move at once; SAVE + OCT- undoes it), STEPS |
| hold SEQ + OCT- | clears every move at once, as KNOB 3 (SAVE + OCT- undoes it); hold SEQ + OCT+: nothing |
| OCT- / OCT+ tapped | page |
| tap REC | the lane's own take (no voice armed); stopped: PLAY starts it |
| ALGORITHM | the voice changes, the lane stays |
| any other page button, HOME | leave, as from any category |

### PERFORM (hold FX)

| Gesture | Does |
| --- | --- |
| a white key | its effect while held (1/1 1/2 1/4 1/8 / 1/16 HALF ECHO VERB / ISO LO ISO MID ISO HI MOTION / CRUSH PHASER JET VOWEL) |
| F#3 G#3 A#3 / C#4 D#4 F#4 G#4 | mute voice 1, 2, 3 / KICKS, TOPS, SH+CL, HT+SN while held |
| A#4 C#5 D#5 F#5 | REVERSE, STOP, SWP DN, SWP UP while held |
| hold OCT+ + pad, or OCT+ with pads held | latch |
| a latched pad / OCT- | unlatch it / all (pads held: theirs) |
| KNOB 1 to 4 | the last pad's knobs |
| PRESETS | FX MIX |
| FX (kept open), HOME, any page button | leave (latches play on) |
| hold FX 0.4 s untouched, let go | keep it open |
| REC while playing | record the pads into the lane |

### Layers

| Hold | Gesture | Does |
| --- | --- | --- |
| SEQ | white key / black key 1 to 4 / D#4 / PLAY | roll (drums: RETRIG of that key's sound, the drum grid's order; the tiles drawn as the grid) / play A to D / fill bar / FILL |
| SEQ | KNOB 1 to 4 / OCT- OCT+ / PRESETS | RATE, SHIFT, GATE, STEPS (in bars) / clear the voice's steps (at once), double (a clone) / SWING |
| ARP | OCT- OCT+ / PRESETS | the pattern a semitone / TRANSP |
| GLO | white keys / F#3 G#3 A#3 C#4 / OCT+ held + a key / OCT- / SEL / KNOB 1 to 4 / PRESETS | mute a drum sound (keys 1 to 4 the grid's left column, top to bottom: HAT PEDAL KICK 2 KICK ... key 16 SNARE) / mute a voice, the drums / solo it / clear all / the pans' page / levels (pans) / TEMPO |
| SAVE | keys 1 to 4 / OCT- OCT+ | store A to D / undo, redo |
| EDIT | OCT- / PRESETS | clear the voice (at once; again: reset it) / LEVEL |
| ENV, LFO | PRESETS | ENV LENGTH, MOD DEPTH |
| ENV, LFO (a synth sound page) | KNOB 1 to 4 / SEL / OCT- | the source's amount onto the knob (MAP) / the other LFO, envelope / remove its mappings on the page |
| any (a layer, a step, a key) | another button | lit: does something with it; dark: nothing (pressed, ignored) |
| SEL, HOME, REC | | nothing |
| any | hold 0.4 s untouched, let go | keep it open (LOCK) |

### Screensaver, ABOUT, LOAD, power-on

| Gesture | Does |
| --- | --- |
| OCT- (ABOUT, LOAD) | back to TOOLS; another button closes it and does its own job |
| SEL (screensaver) | the next one |
| any knob, OCT, a panel button (the screensaver that came by itself) | wakes it, nothing more; PLAY and REC as always |
| hold OCT- while switching on | USB rescue |
| hold OCT- and OCT+ while switching on | hardware calibration (also GLO > DEVICE > TOOLS > CALIB) |
| hold OCT- and OCT+ 5 s, stopped | update mode (UBOOT) |

### Where a gesture means something else, and why

- **SELECT on the drum screen** picks the sound, not a type: Ben's choice. The drum sound's own WAVE, MODEL and filter TYPE stay on knobs. The kit's INS and SLICER pages are the exception: there SELECT is the type, as on a synth voice.
- **The octave is a double tap** of OCT- or OCT+: the one double press, Ben's choice, so that a single tap is always the screen's minus or plus.
- **A drum key held, then OCT-** erases that sound's hits. OCT- held first and then a key is just the hit (there is no ghost hit: ghosts come from TRIG's velocity).
- **OCT+ on the STUTTER lane's last page** goes round to page 1 instead of adding a page: the lane's length is KNOB 4's.
- **The drum voice's ARP** has one category, CHROMATIC: pressed again it ends it. Picking the drum voice while a synth voice's ARP or ARP 2 is shown lands on CHROMATIC; picking a synth voice again from there goes back to that ARP page.
- **The mixer's keys** are the same whichever voice is selected: the white keys the 16 drum sounds, F#3 to C#4 the four voices. OCT+ is held with a key to solo (no SOLO mode to remember).
- **The drum screen draws no steps** (Ben, 23 Nov 13:35): the keys and their lights are the steps on every drum tab; the screen shows the sound instead. The synth voices' steps show on SEQ, where their note names and chords are drawn (the keys cannot show those).
- **Power-on holds** (rescue, calibration, update mode) are the loader's and the recovery's, not the UI's: left as they are.
- **Three controls at once**, the only ones: hold a step, change the page with a page button or SEL, turn a knob (a lock on another page); latch the FILL (SEQ + PLAY + OCT+); solo on the mixer (GLO + a key + OCT+, either order). Everything else is one or two controls.

---

## 13. Known limits

- **Nothing has been measured on a real FM-1.** Sound, timing, the processor's headroom and the screen's speed are unknown. Everything here comes from the code and the host tests.
- **PHEBUS_ARENA_T12** (a setting of the device build only): voices 1 and 2 have less memory for an oscillator than voice 3. On the FM-1 itself, one Type (STRING) plays on voice 3 only: SELECT skips it on voices 1 and 2 (a project or user preset that already has it there keeps it, silent, and the OSC page says NOT ON THIS VOICE). Its sounds (KS GUITAR, KS HARP) are in voice 3's PRESETS list only. The simulator has no such limit.
- **Polyphony**: eight notes shared by the three synth voices; JUNO up to six; ACID and the heavy Types one.
- **No velocity or pressure on the keys**: they are plain switches. Set the drums' velocity on TRIG (KNOB 1 with nothing held: the keys and new hits; a step held: its VEL), or play PHEBUS from the MPC's pads over MIDI.
- **The PERFORM time effects and the STUTTER lane are mono** (16-bit, 12 dB of headroom kept); the buffer is 0.74 seconds, and below about 84 BPM a quarter-note loop is cut to 0.72 seconds.
- **Limits per pattern or voice**: 24 locks a synth voice, 128 drum sound locks and 64 hits with extras a pattern, 19 matrix cells a voice, 31 recorded pads in the lane, one kit of 16 slots a project, six kits of your own (SAVE > KITS).
- **Mutes, solos and PERFORM's knob settings** are not saved.
- **The newer, slower flash chip** (UC25HQ80, JEDEC 0xB36014, in FM-1s sold from late 2026; the M-VAVE logo under the screen means it): PHEBUS waits for it. A 4 KiB erase may take up to 2 seconds and a page write up to 50 ms (the old limits were 500 ms and 10 ms), and the sound stops for as long as that takes: every flash write runs with the interrupts off, so a user kit written to flash can hold the sound, the sequencer, MIDI clock and USB for up to about 2.75 seconds. An operation that finishes after the old limits is counted as late and succeeds. If the chip is still busy after the new limits, the FM-1 resets the chip and restarts by itself instead of carrying on (what was not yet saved is lost; saved work is safe, as every project is written to two copies). The installer's update loader waits the same 2 seconds and 50 ms, so an install copes with the slower chip too. The loader's change is its waits only: past them it stops with an error, the FM-1 waits in update mode and installing again carries on. The watchdog (about 8 seconds) is fed before every erase when PHEBUS saves and when it stages an update of itself, so a long save (COPY TO SPARE makes about 22 erases) cannot trip it. This follows ChoralRoot 0.32's finding (by Quixotic7); the fix is felucca-bsp's (#12, by Julius Vitkauskas, merged by Charles Vestal). PHEBUS's code is its own and copies none of theirs.
- **Old projects** are converted when loaded; some conversions are approximate (drum levels become velocities, old effects become FX slots, and past three effects the smallest sends go). Projects older than the firmware PHEBUS grew from (formats 1 to 6) are no longer read: a backup holding one restores everything else, and that project is refused.

---

## 14. The first install

Do these in order, before and after the first flash. Flashing is a normal step: the install can be repeated, and a failed one leaves the FM-1 waiting in update mode.

1. **Back up** what the FM-1 holds (the backup page, [section 11](#11-backup-and-install)), and **note the official firmware version** the unit came with. Keep M-UPGRADE and that firmware to hand.
2. **Build** PHEBUS with the JieLi toolchain and check the build's report: the image, `.data+.bss` and the pool must fit, with the pool's 8 KiB rule met.
3. **Install**, then check the boot screen, the USB rescue (hold OCT- at power-on) and the hardware calibration (GLO > DEVICE > TOOLS > CALIB).
4. **Note the flash chip.** GLO > DEVICE > TOOLS > ABOUT names it at the right of the VERSION line: `FLASH P25Q80` (the Puya chip of the first FM-1s) or `FLASH UC25HQ80` (the slower chip of units sold from late 2026); an unknown chip shows its six-digit id instead. On the UC25HQ80, check that saving never stalls the screen or the sound (step 8).
5. **Listen**: each Type on each voice (on voices 1 and 2, SELECT should skip the six Types above), the filter against a 303 and an SH-101, the 606 kit.
6. **Load**: the default mix with a six-note chord on voice 2, three heavy Types at once, five PERFORM pads stacked. Watch GLO > SYS, KNOB 4 (CPU) and listen for dropouts.
7. **Timing**: drum nudges and retrigs, the MIDI clock to and from the MPC Sample, the STUTTER lane's 1/2 and 1/1 replays.
8. **Saving**: that an autosave never stalls the screen or the sound, that the -60 dB silence threshold suits the real noise floor, patterns A to D across a power cycle, COPY TO SPARE and SWITCH TO SPARE and a power cycle after each, a kit saved while playing (the audio stops for the write), the backup page against the new firmware. Every project is written to two copies, so a failed save loses only that save, never the copy before it.
9. **The screen**: every screen at real size and speed, the screensavers and the boot's random pick.

---

## 15. Credits and licences

Credits: see the [README](README.md#credits).

**Licence**: GPL-3.0-only, with the additional permission and the other licences listed in [LICENSING.md](LICENSING.md); see also [LICENSE](LICENSE) and the files in `LICENSES/`. If you share PHEBUS or firmware made from it, share its complete source under the same licence. PHEBUS comes with no warranty. M-VAVE and FM-1 are trademarks of their owners. PHEBUS is not affiliated with or endorsed by M-VAVE, Arturia, Elektron, Akai, Mutable Instruments, Erica Synths or the projects named in the credits.

---

## 16. Glossary

| Word | Means |
| --- | --- |
| **voice** | one of the four instruments: 1, 2, 3 (synth) and DR (drums). The screen always says VOICE, never TRACK |
| **step** | one place in a pattern, 1 to 64; a white key on the GRID, the drum screen and the lane. "STEP 5 HELD" |
| **trig** | what sits on a step: a note or a drum hit. TRIG is also the tab with the held step's own values |
| **category** | what a labelled button opens, one a press: EDIT's OSC and FILT, FX's INS SENDS SLICER MIX ... The tab row names them |
| **page** (of a category) | one screen of it: "2/4" at the right of the tabs; **SEL** walks them. (A page of steps: 16 steps, one bar at 1/16; OCT- / OCT+ or the page tiles on black keys 1 to 4) |
| **SEL (PAGE)** | the button that walks the pages of the category shown. Held: nothing |
| **SAVE** | keep and confirm: the SAVE pages (PROJECT, PRESETS, USER, KITS, PATTERNS, TOOLS); held, store a pattern, undo, redo, the confirm's ring |
| **SELECT** | the knob: knob 5, the type of a synth page (named in the header's chip); on the drum screen the sound |
| **type** | what SELECT turns: the oscillator Type, the filter's TYPE, an insert's TYPE, the LFO's WAVE, the SLICER's mode |
| **tab** | the row naming the categories of the last button pressed, the one shown filled |
| **lock** | a value set on one step only: hold the step and turn the knob. Drawn inverted |
| **condition** | when a step plays: -, FILL, NOFL, CHNC |
| **retrig** | a step repeated: a drum hit at a rate, a synth step 1 to 4 times in its time (RETRIG on both). Never RTRG or RATCH |
| **roll** | a held key repeated (hold SEQ on a synth voice; on the drums the same is RETRIG) |
| **layer** | what the keys, knobs, OCT- / OCT+ and PRESETS do while a button is held |
| **PERFORM** | the pads layer, opened by holding FX: the effects on the white keys, the mutes and four extras on the black keys. Its effects are **pads** |
| **FX** | the button: this voice's own effects (INS, SENDS, SLICER; on the drums the kit's INS and SLICER around the selected sound's SENDS), then **MIX**, the whole mix's (DELAY, REV/CHO, MASTER), then **STUT**, the STUTTER lane; held, PERFORM |
| **MIX** | FX's whole-mix category, the shared effects, white; the tag of its pages and of the STUTTER lane; also the mixer's title (hold GLO) |
| **insert** | one of a voice's three FX slots, in series: its own effect |
| **send** | how much of a voice goes to the whole mix's delay, reverb or chorus: its SENDS page |
| **confirm** | hold SAVE until the ring fills, when a white bar says HOLD SAVE TO ...: only what undo cannot bring back asks (red ring: something is erased or replaced for good; white: nothing is lost). Everything else happens at once and says UNDO: SAVE - |
| **latch** | keep a pad or the FILL on with no finger on it: OCT+ with it held |
| **minus, plus** | a tap of OCT- / OCT+: the screen's minus and plus, named by the **-/+ legend** at the right of the tab row |
| **double tap** | OCT- or OCT+ twice within 0.3 s: the octave (the one double press) |
| **PRESETS pair** | what PRESETS turns while a button is held: FX MIX, SWING, TRANSP, LEVEL, ENV LENGTH, MOD DEPTH, TEMPO |
| **FX MIX** | the whole mix's effect return, 0 to 100 % (FX + PRESETS) |
| **black-key strip** | the two rows under the header that name the black keys' jobs; a black key does something only where it is drawn |
| **mixer** | hold GLO: the 16 drum sounds on the white keys (the drum grid, keys down its columns), the voices on F#3 to C#4; a tap mutes, OCT+ with a key solos, OCT- clears, SEL the pans |
| **drum grid** | where the 16 drum sounds sit, as on an Analog Rytm: HAT OP HAT RIDE CRASH / PEDAL CONGA C-BELL SHAKER / KICK 2 LO TOM HI TOM CLAP / KICK RIM SNARE 2 SNARE; played by hand, by RETRIG and by SELECT the keys count the Rytm's way, the bottom row first (key 1 KICK, key 4 SNARE, key 16 CRASH); on the mixer they run down its columns (key 1 HAT, key 4 KICK, key 16 SNARE) |
| **spare** | SAVE > PROJECT: one more project saved in flash beside this one; COPY copies this project to it, SWITCH swaps the two, NEW starts this one afresh |
| **KIT** | on the drums, the kit's own pages (INS, SLICER, EDIT's KIT FLT), acting on all 16 sounds: the header says KIT and SELECT does nothing there |
| **KIT FX** | each drum sound's switch on its SENDS page: ON through the kit's FILTER, INSERT and SLICER, OFF straight to the mix |
| **lock view** | a synth voice's steps with a step held and a page button pressed: that page's knobs under the steps (LOCK: in the tab row) |
| **A-D** | SEQ's third category: the patterns to play, four tiles (A B C D), and CHAIN |
| **CHAIN** | A-D's KNOB 4: the stored patterns played in a row, each its own length, the sounds kept across |
| **RESET VOICE** | hold EDIT, OCT- twice: a voice's steps cleared and its sound back to its start |
| **GATE** | how long a synth step sounds, as a share of the step: the pattern's GATE, on SEQ's PATTERN page and on KNOB 3 while SEQ is held. The drums have none |
| **PROJECT** | this project (all patterns, kit, lane and sounds) and the spare beside it: SAVE's first category, tab PROJ |
| **STUT** | FX's last category, the STUTTER lane (tab STUT, tag MIX); on/off on HOME's FX place, KNOB 1 LANE; a tap of FX there opens it |
| **screensaver** | HOME's second category: FLOW, EYES, DESERT, THIRD EYE, BEACH. One opens at random (tap HOME again), SEL goes to the next; it also fades up by itself after 30 seconds without a knob or button (GLO > DEVICE > SCREEN > SAVER), the keys live under it |
| **STUTTER lane** | the whole mix's stutter sequence, a part that plays no notes: FX's last category **STUT** (tag MIX, title STUTTER); on/off on HOME's FX place, KNOB 1 LANE |
| **pattern** | one of A to D: all four voices' sounds and steps, the kit and the lane. SEQ plays them, SAVE stores them |
| **kit** | the drum voice's 16 slots, the project's own; HOME names the kit you loaded, CUSTOM once a slot differs. Your kits: SAVE > KITS (MY KIT 1 to 6) |
| **slot** | one of the kit's 16 places (one per white key; SELECT picks it on the drum screen). It holds one whole sound of either machine |
| **sound** (drums) | what a slot holds: its machine, its parameters, sends, LFO and name ("808 SNARE"); PRESETS on the drum screen picks it |
| **HEX**, **CLASSIC** | the two drum machines: the LXR-02's voices, and the synthesised model of the 606, 808, 909 and the rest. Each slot plays with its own |
| **INIT HEX**, **INIT CLASSIC** | the plain starting sound of each drum machine, first in every slot's sound list |
| **Type** | the oscillator model, SELECT on OSC, 26 of them |
| **macro** | one of a Type's three knobs, M1 M2 M3 in the matrix |
| **mute**, **solo** | yellow M, ice-blue S. The mixer's: tap a key / OCT+ held with a key; a solo anywhere leaves only what is soloed. PERFORM's mutes (V1 V2 V3 KICKS TOPS SH+CL HT+SN) are separate, held or latched |
| **isolate**, **ISO** | PERFORM's ISO LO, ISO MID, ISO HI: hear only that band (below 220 Hz, 220 Hz to 1.1 kHz, above 1.1 kHz); two held: both; three: the whole mix |
| **MOTION** | PERFORM's band-pass that sweeps up and down in time with the beat |
| **sweep** | PERFORM's SWP DN (a low-pass closing) and SWP UP (a high-pass rising): to their RANGE in their LENGTH, then held |
| **repeat**, **stutter** | the mix replayed at a length (1/4, 1/8T ...): PERFORM's top pads, the lane's lit steps and its black keys |
| **map**, **mapping** | a source (LFO 1, LFO 2, the amp or filter envelope) moving a knob: hold LFO or ENV on a sound page and turn the knob; a cell of the MATRIX. Boxed while held, a small wave under the dial otherwise |
| **cell** | one source-to-destination amount in the MATRIX; 19 a voice besides the six fixed ones |
| **hint** | a button or key lit while you hold something: it does something with it |
| **DISCO** | GLO > DEVICE > LIGHTS: QUIET (dim, nothing moves), NORMAL, SHOW (the keys dance) |
| **glow**, **backlight** | the LEDs' two dim levels under lit |
| **voice colours** | 1 purple, 2 blue, 3 coral, drums teal |
| **GLO** | everything global (GLOBAL with the tempo, SYSTEM, MIDI with LEARN, DEVICE the menu) and, held, the mixer |
| **KEY** | ARP's second category: the key, scale and chords of the synth voices |

### Dictionary

One spelling for each word on the screen, seven characters or fewer (a knob's whole column), spelt out where it fits, UK English where the room allows (the code keeps them in one place, `firmware/src/words.h`). Tab labels take their whole word where the row has room beside the page count and the -/+ legend (FILTER, MATRIX, INSERT, SENDS, SLICER, KIT FLT, GLOBAL, SYSTEM, DEVICE, PRESETS, TOOLS, PATTERN, CHROMATIC, SAVER, STUTTER, PROJECT), else the short one (FILT, MTRX, INS, SEND, SLIC, KFLT, GLOB, SYS, DEV, PRST, TOOL, PATT, CHRM, SAVR, STUT, PROJ), the one with most to lose first; SRC, FLTR and AMP stay (the Rytm's words).

| Word | Means |
| --- | --- |
| **DETUNE**, **BRIGHT**, **STRUCT** | the synth knobs (never DTUNE, BRIT, STRC) |
| **PHASER**, **FLANGE**, **CHORUS**, **REVERB** | the effect types |
| **VOWEL** | the formant filter: PERFORM's pad and a voice's FX slot type, and its knob (U O A E I) |
| **LP 24**, **LP 12** | the filter types |
| **FX 1**, **FX 2**, **FX 3**; **LFO 1**, **LFO 2** | always with the space |
| **COLOUR** | the delay's tone |
| **ATTACK**, **DECAY**, **SUSTAIN**, **RELEASE** | the envelopes' stages, in full |
| **NS LVL**, **NS HOLD**, **NS DEC**, **NS FREQ** | a drum sound's noise layer (LVL and DEC: eight letters would not fit) |
| **P AMT**, **P DECAY** | a drum sound's pitch envelope |
| **SCALE**, **QUANT** | ARP > KEY |
| **DEPTH** | an FX slot's second knob |
| **E SYNC** | the envelopes' times in note values |
| **ELEMNT** | the ELEMENTS engine where six letters are the room |
| **CLEAR** | SAVE > TOOLS's pattern clear, MIDI 3's LEARN clear |
| **COPY**, **SWITCH**, **NEW** | SAVE > PROJECT's dials: copy to spare, switch to spare, start new |
| **SLICE** | the slicer's mode |
| **VOICE** | one of the four instruments, never TRACK |
| **RANGE** | the arp's octaves: +0 to +3 above the keys held |
| **SMOOTH** | KEY 2: each chord voiced nearest the last |
| **KEYS** | KEY > PROG: OPEN (chords on the keys) or PROG (the keys play a progression); GLO > LIGHTS has its own KEYS (which keys light) |
| **PROG**, **B-SIDE** | KEY > PROG: the progression, and its B section (A, RELATV, BORROW, PIVOT, CIRCLE, PEDAL) |
| **FOLLOW**, **CLASH**, **BASS**, **PEDAL** | KEY > FOLLOW (voices 2 and 3): move with voice 1's chords; how much they may rub (CHORD, NICE, SCALE, FREE); what the root plays (ROOT, 3RD, 5TH, 7TH, PEDAL); which pedal note (COMMON, 5TH, 3RD) |
| **BORROW** | the KEY strip's last black key (F#5): the chord from the parallel mode |

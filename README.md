# BOURDON

<img src="fmhub.png" alt="The BOURDON icon: a bumblebee with stripes of pink, yellow and turquoise waves" width="160">

BOURDON is a firmware for the M-VAVE FM-1 that makes it a drone instrument. It replaces the firmware of the FM-1.

<a href="https://thefirmwarehub.com/firmware/bourdon/"><img src="fmhub-badge.png" alt="BOURDON on The Firmware Hub" width="205"></a>

BOURDON is on [The Firmware Hub](https://thefirmwarehub.com/firmware/bourdon/), which can install it from the browser. The
guide, with the screens, is at [kevinsint.live/apps/bourdon](https://kevinsint.live/apps/bourdon/).

It has five voices, `OP1` to `OP5`. `OP1` to `OP4` each have a style that you choose, `OP5` is always a BOW (a bowed string), and each has a free frequency (no notes, no keyboard), a few knobs
that you play. A kick drum is on `OP6`. A mixer and a chain of effects (delay, reverb, DJ filter, compressor) come
after the voices and the kick. The kick can duck the voices: each hit pulls them down for a moment.

BOURDON is not a product of M-VAVE, and M-VAVE does not support it.

## State

Version V0.41. This is early work. Until V0.33 its name was DR1.

- The ten styles and the ranges of the knobs are a first estimate.
- The processor has a limit. The thin line at the bottom of the screen is its load, pink above 80 %; at 100 % the sound breaks up. Five voices
  take about 66 %, and about 85 % with the kick hit four times a second and the duck on. A METAL voice takes the most of the styles.
  A muted voice that the BOW (`OP5`) does not take as its SOURCE, a silent kick, and a delay and a reverb with nothing in them take almost nothing.
- The firmware saves the values only when you press `SAVE`. At power-on it starts with the values saved last, and
  the same voices muted (one voice is always heard at a start: if all five were muted, `OP1` is not). The DJ filter's
  `FILTER` knob always starts in its middle (no filter). The save keeps each style's own values of `OP1` to `OP4` too (a save of an older firmware has every other style at its power-on values). A save can be heard: the sound stops for a moment while the flash is written.
- It is tested on one FM-1 only, with the Puya P25Q80 flash.

## Before you install

**You install this at your own risk.** An install that goes wrong can leave an FM-1 that does not start. There is a
rescue tool (see "Back to the stock firmware"), but there is no warranty of any kind.

- BOURDON replaces the firmware that is on the FM-1. Your FM-1 is not an FM synthesizer while BOURDON is on it.
- BOURDON can replace itself, or go back to another firmware, only on an FM-1 with one of these two flash parts: Puya
  P25Q80 (the first units) or UC25HQ80 (newer units). On a different part, BOURDON refuses the update and only the
  rescue tool can replace it.
- What we tested (V0.34, the same firmware as V0.35 but for its identity, on one FM-1): an install over DR1 V0.33, the way back to M-VAVE's stock firmware V15, and
  an install over V15. Earlier versions were also installed over a firmware of the Felucca family.

## Install

You need a Mac or a Linux computer, a USB cable, Git and Python 3.12. (The installer's MIDI library has ready
packages for Python 3.12 and older only.)

1. Get this repository with its submodule. The installer is in the submodule.

   ```sh
   git clone --recurse-submodules https://github.com/kevinsint/bourdon.git
   cd bourdon
   ```

2. Make a Python environment with the installer's two libraries.

   ```sh
   python3.12 -m venv .venv
   .venv/bin/pip install -r requirements.txt
   ```

3. Download `sint_fm1_bourdon.fwsc` from the [latest release](https://github.com/kevinsint/bourdon/releases/latest) into
   this folder. Compare its SHA-256 with the one in the release notes.

   ```sh
   shasum -a 256 sint_fm1_bourdon.fwsc
   ```

4. Connect the FM-1 to the computer with the USB cable and turn it on. Close every program that uses MIDI.

5. Read what is on the FM-1 now, and write it down. You need it if you want to go back.

   ```sh
   .venv/bin/python bsp/tools/fm1_install.py --info
   ```

6. Install. The tool shows what it will do and asks you to confirm. Do not disconnect the FM-1 before it restarts.

   ```sh
   .venv/bin/python bsp/tools/fm1_install.py sint_fm1_bourdon.fwsc
   ```

After the restart the screen shows `OP1 FLOOR` and a frequency. The first start has `OP1` heard and `OP2` to `OP5` muted (`OP1` to `OP4` are FLOOR, REED, GLASS, GROWL, and `OP5` is the BOW): mute and unmute with an OP key and `OCT-`.

### Install a newer BOURDON over BOURDON

BOURDON has its own USB name, `SINT_BOURDON`, so tell the installer where to look:

```sh
.venv/bin/python bsp/tools/fm1_install.py sint_fm1_bourdon.fwsc --port SINT
```

`SINT` also finds an FM-1 with DR1 on it (the name of this firmware until V0.33). A Mac keeps the first MIDI name it
saw for a device: after a change from DR1, its MIDI port can still be `SINT_FM1_DR1`.

If an install was cut off, run the same command again: it continues.

## Back to the stock firmware

1. Download the official FM-1 firmware V15 (`FM-1.fwsc`) from M-VAVE (m-vave.com, Download, PC Firmware).
2. Install it with the same tool:

   ```sh
   .venv/bin/python bsp/tools/fm1_install.py FM-1.fwsc --port SINT
   ```

If the FM-1 does not start any more, use the rescue tool of the base: `bsp/tools/fm1_rescue.py`. Its instructions
are at the top of that file.

## How to play

The full list of the controls is in [pannel-description.md](pannel-description.md). The short form:

| Control | Use |
|---|---|
| `OP1` to `OP5` keys | A press selects the voice, on every page. In the end of the chain (`GLO`), on any of its modules, it opens the mixer on the voice's channel. The voices are always on: a voice is silenced by its mute, `OCT-` with its OP key, on every page. |
| `SELECT` | The voice: the next or the one before, OP1 to OP5, then the kick (`OP6`), a click each (as the OP keys), and it stops at the ends. With `LFO` held, or in assign mode (see `LFO`): the LFO. While the `EDIT` menu is open it chooses the action. |
| `ALGORITHM` | The same in every layer. On `OP1` to `OP4`: STYLE, the voice's style, one a click over nine styles: FLOOR, REED, GLASS, GROWL, TIDE, PULSE, RUNG, METAL, FORM (the rungler, a piece of metal, a formula: each a sound engine of its own, then a filter and a level; see layer 4 below). It stops at both ends, and `OCT-` does not snap it. The line under the dials shows its name. Each style keeps its own knobs, its GAIN and its LFO amounts: turn to another style and back, and the first style comes back as you left it; a style the voice never had keeps the values in hand, as before, so the level does not jump. The frequency and the LFO amounts onto it stay with the voice. An LFO can move it (then the voice plays that style with the values it has). On `OP5`, the BOW (a bowed string: no filter and no reverb of its own, as the other styles have, and a feedback loop of its own, on layers 4 and 5; its knobs are the bow's and the string's, see `KNOB1` to `KNOB4` below): SOURCE, what that loop takes, with no LFO amount (see layer 4 below): `OP5` is a BOW always, and no other voice is. |
| `KNOB1` to `KNOB4` | Layer 1: TONE, SPEED, GRIT; `KNOB4` is nothing. SPEED is the speed of the style's own LFOs (not the twelve of the LFO page), shown as a factor, X0.3 to X3.8; an LFO of the LFO page can move it. TONE and GRIT show 0 to 100 %. A FLOOR voice is a designed voice: its keys and knobs are Kevin's design (see "A designed voice" below). On a BOW voice these are PRESS (how hard the bow presses on the string: from 32 on the knob, 0 to 100 %; below 32 the bow is in the air, and the screen says how high, "AIR 60%"), SPEED (how fast the bow goes, 0 to 100 %; at 0 the bow is off the string and the string rings free), POINT (where the bow touches, as a distance from the bridge in percent of the string, 40 % to 3 %); `KNOB4` is nothing. The bow has a body: when PRESS goes from the air down to the string, the bow lands with a hit, a short sound on the string as big as the speed of the landing; it is springy, so it jumps again, each time lower, and lifts when PRESS goes back up. With SPEED at 0 a landing alone makes a struck string, and the string rings for its RING time. An LFO on PRESS that goes from below 32 to above it lands and lifts the bow again and again. Layer 2: `KNOB1` is FREQ, the voice's frequency; `KNOB2` is nothing (on a BOW voice: RING, how long the string keeps its sound, 0.3 s to 20 s); `KNOB3` is nothing (the GAIN is on white key 8); `KNOB4` is nothing (on a BOW voice: BOUNCE, how much the bow jumps when it lands, 0 to 100 %: at 0 it lands dead, at 100 it ricochets, several bounces each shorter than the last). Layer 3 is a BOW voice's alone: `KNOB3` BRIGHT, what the bridge keeps of the highs, 500 Hz to 12 kHz (the string's own: it stays here); on any other style white key 3 does nothing. Then the HOWL's two layers, a voice's own, on the first free keys after its style's (Kevin, 2026-12-08, D15: "remove loop as a global feature for all voice, and make it specific so in the first layers"): white keys 3 and 4 on a REED, GLASS, GROWL, TIDE or PULSE, 5 and 6 on a RUNG, METAL or FORM, 6 and 7 on the BOW (below). The three layers every voice has, the same on all, designed or not (Kevin, 2026-12-08: "the loop, filter, gain and vca are 100% the same across all voices", then D15): white key 8 the GAIN on `KNOB3` (the voice's level, the same as in the mixer: OFF, then 0.39 dB a place up to 0 dB, and on up to +24 dB; a turn that goes over 0 dB, from either side, stops on 0 dB, and the next turn goes on; with `OCT-` held its places are OFF, -25, -12 (power-on), 0 and +24 dB; the three other knobs empty), white key 9 the band at the end of the voice, white key 10 the VCA (below). The band: `KNOB1` HP (the low cut), `KNOB2` POSITION (moves the two cuts together), `KNOB3` nothing, `KNOB4` LP (the high cut), 20 Hz to 20 kHz, 24 dB an octave each; the band's width is LP less HP. At power-on the band is open. When a turn of HP or LP opens the band again (HP at 0 and LP at 127), POSITION goes back to its middle: it does nothing to a band that is open. It moves only at that turn, so you can turn POSITION after it. While you turn HP, POSITION or LP, and for a second after, the screen shows the band's curve in place of the scene: in yellow where the knobs put it, in lilac as the LFOs move it now. Layers 3, 4 and 5 (white keys 3 to 5) are a BOW voice's; a RUNG, METAL or FORM voice has layer 4 (below); a voice of another style has keys 1 and 2, and keys 3 to 5 and the keys past 10 do nothing there. On a BOW voice, layer 4: `KNOB1` is STRUCTURE, which pulls the partials of the string out of tune while the pitch stays. At 64 the string is in tune: its second partial is twice the pitch, as on any string. Up from 64 the partials stretch toward a bell, glass or metal (at 127 the second partial is about 2.5 times the pitch); down from 64 they squeeze toward a gong (at 0, about 1.8). The screen shows the second partial as a multiple of the pitch ("2ND X2.52"). A string that is struck (SPEED 0, a landing) shows it best. A bowed string keeps its pitch (within about 2 %) and has the partials too, but the bow pulls them back toward tune, so struck it is strongest. `KNOB2` is FEEDBACK, how much of the SOURCE goes back into the bow. It goes through the loop of layer 5. With SOURCE SELF it is the string's own sound: 0 % (none: the string is alone, at power-on) to 100 % (a full sample back is the bow's top speed) and on to 198 % (nearly twice); it works only while the bow touches the string, and above 100 %, or with a high RESONANCE, the string can sing by itself after the bow lifts, at a steady level, and it can be loud: start with the voice's GAIN low. With another voice as SOURCE it is 0 to 100 % of that voice's sound. `ALGORITHM` (in every layer of `OP5`) is SOURCE, what the loop takes: SELF, the string's own sound, or one of the other voices, OP1 to OP4 (the BOW is OP5: never itself); a click is one stop, and `OCT-` held does not change that. An LFO cannot move it. A BOW takes its own sound or another voice, never both. `KNOB3` and `KNOB4` are nothing. Layer 5 is that loop, a comb filter and then a low-pass; only what goes back into the bow goes through it (the string's own sound or the other voice's), the sound you hear is not filtered. `KNOB1` is COMB, how much the comb filter rings, from 0 % (off: the loop is as it was without it) to 100 % (a peak 24 dB high); with COMB high and FEEDBACK up, the loop tends to sing at the notes of COMB FREQ, and it can be loud. `KNOB2` is COMB FREQ, the note the comb rings at, from 20 Hz to 5 kHz, shown in hertz; it rings at that note and at all its multiples, and the loop sings at one of these notes, not always the one you set. `KNOB3` is CUTOFF, the low-pass filter, from 20 Hz to 20 kHz, in hertz; at the top it says OFF: there is no filter. Above CUTOFF what goes back is cut by 24 dB for each octave, so CUTOFF also cuts the comb's high notes. `KNOB4` is RESONANCE, how much the filter rings at the cutoff, shown as the height of its peak there, from -3 dB (none) to 22 dB; with CUTOFF near a note of the string and RESONANCE high, the loop sings at that note. In layer 5 the screen shows, in place of the scene, what the loop lets through from 20 Hz to 20 kHz: the comb's teeth under the low-pass's curve, in yellow where the knobs put it and in lilac as the LFOs move it now, with lilac dots at the voice's frequency and its multiples. RUNG, METAL and FORM: in layer 1 TONE opens their filter, GRIT is its resonance, SPEED the speed of the one slow LFO that moves the filter a little. Layer 4 holds the engine's own four values; the three styles share the four knobs, so a value stays on its knob when the style changes, and the names under the dials are the style's. RUNG, the rungler, is two oscillators and a shift register of 8 bits that drive each other (the rungler of a Benjolin): FREQ is oscillator A's pitch, `KNOB1` RATE is the clock of oscillator B (0.2 Hz to 2 kHz), `KNOB2` RUNG how far the register's last three bits bend the two (OFF to 36 semitones), `KNOB3` LOOP how often the register keeps its own bit in place of A's (0 to 100 %: at 100 % it plays a pattern of 8 steps), `KNOB4` XOR the sound, from A's triangle (0 %) to the exclusive-or of the two squares (100 %). METAL is a piece of metal, eight modes that ring, hit by dust: FREQ is its lowest mode, `KNOB1` SHAPE the metal (STRING at 0, BAR at 64, BELL at 127, and the part of the way between, in percent), `KNOB2` RING how long it rings (to -60 dB, 50 ms to 20 s), `KNOB3` DUST how many hits a second (0.5 Hz to 2 kHz, at random), `KNOB4` HIT soft to hard (0 to 100 %). FORM, the formula, is one formula of a counter t (bytebeat): its sound is the low 8 bits of the formula, t steps 64 times a cycle of FREQ (a FREQ of 125 Hz is 8000 steps a second), `KNOB1` FORM chooses one of 16 formulas and the screen shows it as it is written, "t*(t>>A|t>>B)" (the longest five in small letters), `KNOB2` A and `KNOB3` B are its two numbers, 0 to 15, `KNOB4` LOOP how many steps of t before it starts again (256 to 4194304, or ENDLESS at the top). Each of the four is a list of 16 choices: a click is one choice, at any speed of the turn and with `OCT-` held too, and it lands in the middle of the next choice's part of the knob (so a small LFO amount does not flip it); it stops at the ends. At power-on the four are 31, 87, 68 and 64: RUNG's B at 1.9 Hz, METAL a string a quarter of the way to a bar ringing 3 s, FORM's "t*(t>>A|t>>B)" with A 10 and B 8. A disruptor sent to PITCH does not bend these three. The value line has the whole width in layers 3, 4 and 5. If a voice on layer 4 or 5 changes to a style that has no such layer, the screen goes to layer 1. An LFO can move each value that these four knobs hold, in every layer but the HOWL's. On the screen the word under a dial has four letters at most (FDBK is FEEDBACK, SPD is SPEED); the line below the dials has the full name, for nearly all of them, when you turn the knob. |
| FREQ | A very slow turn is the smallest step; a fast turn goes far, up to an octave for a quarter of a turn. With `OCT-` held: by notes. With `OCT+` held: by octaves. On a note, the screen shows the note's name: in white when the note is in the key of the SEL page (ROOT, SCALE, MODE), in lilac when it is not. Every note can be taken. An LFO can move it. |
| White keys 1 and 2, and 3 to 5 on `OP5` (the BOW), 4 on a RUNG, METAL or FORM voice; the HOWL's two after them; 8 to 10 on every voice; on a designed voice (a FLOOR) the keys of its design and 8 to 10 | The layer in hand: layer 1 or 2 (3 to 5 on `OP5`, 4 on a RUNG, METAL or FORM voice), the HOWL's two on the first free keys after them (3 and 4, 5 and 6 on a RUNG, METAL or FORM, 6 and 7 on `OP5`), and on every voice, designed or not, the same three: 8 the GAIN, 9 the band, 10 the VCA. A designed voice has no HOWL key: its loop is its design's. The keys are lit; the one in hand blinks. On the screen, at the left of the knobs, a small square for each of the 16 white keys at its own place: lilac for a layer, yellow for the layer in hand, white key 1 at the top. |
| `OCT-` | Held: a knob snaps. Each click takes its value to the next of its bottom, its middle, its value at power-on and its top. In the mixer, the knob of a voice's level does not snap: held, it sets the voice's DUCK. |
| `GLO` | The end of the chain (EOC), on its module open last (the mixer, the first time), then play again. |
| `HOME` | Back to the page of the selected OP, from any page: the play page, or the kick's page when `OP6` is selected. It also ends assign mode (see `LFO`). `GLO` and `FX` go back to the same page. |
| `FX` | The next disruptor's page: NOISE, CHOP, RING, then the play page again. |
| `LFO` | Pressed and let go: the LFO bank's page; again: back. Held on the play page: the amounts of the bank's LFOs on the selected voice. With `OCT-` held, a press of `LFO` is assign mode: the LFO key is held for you, on every page, until you press `LFO` or `HOME` again (neither opens a page); both hands are free for the knobs. The `LFO` light blinks, on the same blink as every light that blinks, and on the bank's page the white keys 1 to 4 still choose the layer. It is not saved: it is off at power-on. |
| `MASTER` | The output level. |
| `SEL` | Opens the SEL page; pressed again, it goes back to the page before (its light blinks while the page is open). `KNOB1` is TEMPO (the clock's tempo, 10 to 300 BPM, 60 at power-on; `OCT-` held: to the next ten; every light that blinks follows it, in STOP too, and all blink alike: dark for a quarter of a beat, every second beat, and two, four or eight times as often under 60, 30 and 15 BPM), `KNOB2` is ROOT (C to B), `KNOB3` is SCALE (OFF, MAJOR, HARM MIN, MELO MIN; at OFF there is no key: every note's name is white, and ROOT and MODE do nothing) and `KNOB4` is MODE (1 to 7: the step of the scale that the way up from the ROOT starts at, so ROOT C, MAJOR, MODE 2 is C dorian; on MAJOR the screen shows its name, IONIAN, DORIAN, PHRYGIAN, LYDIAN, MIXOLYD, AEOLIAN or LOCRIAN, and on the two others "MODE 3"). ROOT, SCALE and MODE are the global key: on the play page, the name of the FREQ's note is white when the note is in the key and lilac when it is not; the three lists go one a click and stop at their ends. With `LFO` held: `SELECT` chooses the LFO and `KNOB1` is its amount on the tempo. The page also shows the version and the processor's load. |
| `SEQ` | Opens the kick's sequencer's page; pressed again, it goes back to the page before (its light blinks while the page is open). See the kick's sequencer below. Button 11: not confirmed on an FM-1. |
| `PLAY/STOP` | A switch between PLAY and STOP. STOP cuts the sound at once, with the echoes and the reverb's tail, and stops the LFOs, the clock and the kick. PLAY starts all again from the first beat, each LFO from its start with its PHASE, with the mutes as they were. Nothing is muted and no page changes. Its light is lit in PLAY and blinks in STOP. The FM-1 always starts in PLAY: `SAVE` does not keep it. On the USB serial port, the character `P` is one press of it, and the status line says `stop=1` or `stop=0`. |
| `SAVE` | Saves all the values (a save of before, where the BOW was on another voice, loads with the first such BOW on `OP5`, swapped with the voice that was there, and a FLOOR in the place of each other BOW; with no BOW at all, `OP5` becomes a BOW with its other values as they were; in a save of before, the kick's old FILTER becomes its HP (right of its middle) or its LP (left of it), and its RUMBLE is dropped; in a save of before, a FLOOR's SPEED and GRIT meant other things, so each FLOOR has SPEED and GRIT at their power-on values with no LFO on them, and the rest of it as it was): the voices, the mixer, the effects, the disruptors, the LFOs, the envelopes and each voice's VCA (layout 25: a save of before loads with every envelope at its power-on values and every VCA at 100 % with no amount, as it sounded; the builds of layout 24 do not read a layout 25 save), each voice's designed knobs (layout 26: a save of before loads with them at 0, and a FLOOR's loop knobs of layouts 24 and 25 are not read: dial a FLOOR again; the builds of layout 25 do not read a layout 26 save), the tempo and the global scale. The FM-1 starts with them at the next power-on; the mutes are saved too, and the DJ filter's `FILTER` knob starts in its middle. Its light blinks on the tempo for two seconds after a good save, and stays dark after a save that failed. A save also fails, and writes nothing, when the values do not fit in the flash's room: that takes very many LFO amounts (over 1000 set on top of the values at power-on). |
| `EDIT` | Opens a menu of four actions on the selected voice (`EDIT OP1`). `SELECT` chooses one, `EDIT` again does it, and any other button or an OP key closes the menu and does nothing. `RANDOM VOICE`: on `OP1` to `OP4`, the style it leaves keeps its values (as a turn of STYLE does), then a new STYLE (one of the nine), TONE, SPEED and GRIT (on a designed voice they are on no key and are not heard: only its STYLE changes the sound), and new LFO amounts onto these four (two LFOs at most on each); on `OP5` the BOW stays and its PRESS, SPEED and POINT (the TONE, SPEED and GRIT places) are new, with new LFO amounts onto these three and none onto STYLE; its frequency, its GAIN, its SOURCE, its band, a BOW's BOUNCE, RING, BRIGHT, STRUCTURE and its loop (FEEDBACK, COMB, COMB FREQ, CUTOFF, RESONANCE), the four knobs of layer 4 of RUNG, METAL and FORM, and the twelve LFOs stay. `RANDOM LFO`: only the LFO amounts onto these four are made again (none onto the BOW's STYLE); the knobs stay. `RESET LFO`: every LFO amount onto the voice goes to 0. `SET VOICE`: TONE, GRIT, SPEED, the band, BOUNCE, RING, BRIGHT, STRUCTURE (64), the loop (FEEDBACK 0, COMB 0, COMB FREQ 184 Hz, CUTOFF OFF, RESONANCE -3 dB) and the four knobs of layer 4 of RUNG, METAL and FORM go back to their values at power-on, and a designed voice's knobs to 0; the STYLE, the frequency and the SOURCE stay. There is no way back but the values saved last. |

**The scenes.** The play page and the kick's page have a still picture for each voice type (FLOOR, REED, GLASS, GROWL, TIDE, PULSE, RUNG, METAL, FORM, BOW, KICK), so that you see at once what the selected OP is. Another `STYLE` has another picture. While you turn the band, in the BOW's layer 5 and in the kick's layer 2, the graph is in its place.

**The kick (`OP6`).** A kick drum, not a voice: `OP6` (or `SELECT` past OP5) selects it and opens its page (in the end of the chain `OP6` opens its channel in the mixer, and `HOME` then its page); `OP1` to `OP5` go back to the play page. Its page has two layers, on white keys 1 and 2. Layer 1: `KNOB1` to `KNOB3` are the MOD LEVEL of its three parts, CLICK, BODY and TEXTURE (0 to 100 %; at 0 % a part is off); `KNOB4` is DRIVE, an overdrive from clean (0 %) to hard (100 %). `ALGORITHM` holds nothing: the kick's sequencer hits it (`SEQ`, below), and the top line says SEQ as a reminder. Layer 2: `KNOB1` is HP, a high-pass from off (0) to 20 kHz (the screen says it in Hz), `KNOB2` is LP, a low-pass from 20 Hz up to open (at 127 the screen says LP OFF; below it, the cut in Hz), `KNOB3` is HPQ and `KNOB4` LPQ, the resonance of each cut in dB, as the DJ filter's; the picture is the curve of both cuts, flat with HP off and LP open. The other white keys hit the kick by hand. With `LFO` held, `SELECT` chooses the LFO and the knobs are its amounts onto what they hold, in both layers: all eight take an LFO. `OCT-` and `OP6` mute it. A muted kick rests once its fade is out (it takes almost no time of the processor): a hit then plays nothing, and is not kept for later. A kick that is not hit rests too, once its last sound has been over for 0.75 s; a hit wakes it at once. In the mixer the kick is the sixth strip; its level is set on its channel (MIX OP6). Its knobs, amounts, channel and mute are saved. A save of before loads: with the old FILTER right of its middle, HP is twice the turn and LP is open; left of it, LP goes down by twice the turn and HP is off; in the middle, HP is off and LP open; the FILTER's LFO amounts go to the cut it was on, doubled. The old RUMBLE is dropped, and a save with HP alone (the layout before) loads with LP open and no LPQ. Its sound is the Kick Craft page's kick without the page's RUMBLE, which is not here, and without the page's two low cuts (three 30 Hz high-passes, one on the body and one on the click). A new hit stops the old kick at once and its last value fades out in 2 ms, so that a long GATE does not click. Without the cuts it has more sub-bass (9 dB more at 20 to 40 Hz, 18 dB more under 20 Hz, 3 dB more at 40 to 80 Hz) and takes less of the processor (about 2 points of it). The cuts were taken out on 2026-12-03, for the load and after a listening on an FM-1 with and without them.

**The kick's sequencer (`SEQ`).** `SEQ` opens its page; pressed again, it goes back to the page before (its light blinks while the page is open). No step is set by hand: twelve knobs on three layers make the loop, and it runs on the clock of the SEL page, so `PLAY` starts it on its first step. Layer 1 (white key 1): `KNOB1` HITS (0 to 16 hits in the loop, as far from each other as possible; 0 at power-on: the kick is silent until you turn it), `KNOB2` BREAK (the hits leave their even places, one after the other), `KNOB3` ROLL (a hit becomes 2 to 8 quick hits), `KNOB4` GATE (how long the body holds before it falls, 0 to 8 steps, shown in steps and in ms at the tempo). Layer 2 (white key 2): `KNOB1` VARY (how far a variation loop goes), `KNOB2` PROB (the chance of each hit), `KNOB3` JITTER (each hit early or late, shown as the most in ms), `KNOB4` SWING (50 to 75 %). Layer 3 (white key 3): `KNOB1` STEPS (1 to 16), `KNOB2` SHIFT (the loop turned so many steps), `KNOB3` CURVE (a roll's hits even, slowing down or speeding up), `KNOB4` SPREAD (each step its own gate; the screen shows the shortest and the longest, in steps). HITS, STEPS and SHIFT go one a click and stop at their ends; the others turn as the play page's knobs (`OCT-` held: they snap). `ALGORITHM` is the length of a step in layers 1 and 3 (1/4, 1/8, 1/8T, 1/16 at power-on, 1/16T, 1/32 of a bar of four beats) and in layer 2 which loops are variations (EVERY 8, 4, 2 or 1 loops, or NEW: each loop a new variation). `PRESETS` is the DICE, 1 to 128: a new pattern for the same knobs; turned back, the pattern comes back. The other white keys hit the kick by hand. With `LFO` held, `SELECT` chooses the LFO and the four knobs are its amounts onto what they hold, in the three layers. The screen shows the loop that plays now, as the LFOs make it: each hit with its gate, a cell for each step, the step now in the yellow frame; under the value line, the eight loops, a variation tall and white (only when VARY can be above 0: its knob is above 0, or an LFO has an amount on it; else that place is empty). The kick plays one hit in each call of the sound (5.8 ms): at very fast steps a full ROLL on every step cannot play all its hits. Its values and their LFO amounts are saved; a save made before the sequencer starts it with HITS 4 when an LFO hit the kick (its TRIG) and HITS 0 when none did. On the USB serial port, `Q<n><hh>` sets value n (0 HITS to E the DICE) to hh (00 to 7F), and the status line says `seq=` and the fifteen values. `SEQ` is button 11 of the bottom row: not confirmed on an FM-1.

**The HOWL (two keys after a voice's own: 3 and 4, 5 and 6 on a RUNG, METAL or FORM, 6 and 7 on the BOW).** Every voice of a style with no design has a feedback effect after its GAIN: what the voice gives and what the HOWL gave one cycle of its pitch ago go through a low-pass with its resonance, a wave folder and a soft limit, and that comes back again and again; with FOLD or RESONANCE up it sings by itself under 100 % of FEEDBACK. Layer 6: `KNOB1` MIX, how much of the HOWL is added over the voice, its level following the voice's and never louder than it (OFF at 0, at power-on: no HOWL, the voice as before; then 1 to 100 %); `KNOB2` PITCH, the HOWL's pitch from the voice's FREQ, -24 to +24 semitones, turned as FREQ is: slow, 1/128 of a semitone a click; fast, up to 2 semitones a click; with OCT- held, to whole semitones; with OCT+ held, an octave a click, stopping at -24 and +24 ("PITCH +12 ST" on a whole semitone, hundredths between two: "PITCH +7.25 ST", "PITCH -0.50 ST"; 0 at power-on); `KNOB3` FEEDBACK, 0 to 127 %: under 100 % a tuned echo that ends, over it the HOWL sings on by itself, as loud as the voice, and it goes quiet when the voice does (90 % at power-on); `KNOB4` DETUNE, a second voice of the HOWL up to 50 cents higher ("DETUNE +20 CENTS"; OFF at power-on). Layer 7: `KNOB1` CUTOFF, the low-pass, 20 Hz to 7.1 kHz (2.0 kHz at power-on); `KNOB2` RESO, its resonance, 0 to 100 % ("RESONANCE 50%"); `KNOB3` FOLD, the wave folder, OFF to X8.9 (how many times higher the wave goes before it is folded back); `KNOB4` nothing (the VCA is on white key 10). The voice's mute, its DUCK, its pan and its two sends come after the HOWL, so the delay and the reverb take it: POST sends take the sound after the GAIN and the HOWL, PRE sends the voice before its GAIN with the HOWL added by MIX. A BOW that takes the voice as its SOURCE hears the voice without it. The values glide: no click when a value, the FREQ or MIX moves. No LFO moves the HOWL's values. The instrument has two HOWLs: the first two voices that turn MIX up have one; a third voice with MIX up has none and sounds as with MIX at OFF, and the line under its dials says "MIX FULL: 2 LOOPS". When one of the two turns MIX back to OFF, the third takes the free one. A change of style, RANDOM VOICE and SET VOICE keep the HOWL's values: they are the voice's. SAVE keeps them, the fine part of PITCH too (layout 23: V0.40 and the builds of layout 22 do not read it; a save of layout 22 loads with PITCH as it was, a save of before has every HOWL at its power-on values: MIX OFF).

**A designed voice.** A style can be designed in Macro Craft, Kevin's voice designer: its buttons 1 to 16 are the white keys 1 to 16, each with four knobs, and each knob moves many things of the sound together, as he set them. The FM-1 plays the design as Macro Craft does (`tools/designs/<style>.json`, made into `app/design_table.h` by `tools/design_to_c.js`). On a designed voice the play page has the design's keys and knobs and nothing else: a white key is a layer when the design has a knob on it, and its knobs are the design's; a knob the design does not have draws nothing (no dial, no name), and the knobs of the other styles are not shown. Its loop is its design's alone, as Macro Craft plays it: no HOWL key (Kevin's D16, 2026-12-08). Keys 8 to 10 are as on every voice, the same on all (the GAIN on 8, the band on 9, the VCA on 10): a design cannot use Macro Craft's buttons 8 to 10 (`tools/design_to_c.js` refuses it). What the page does not show is heard at its power-on value: TONE, SPEED and GRIT in their middle, the raw HOWL off (MIX 0), no LFO on them, so the design's loop moves from there, as on the page; the GAIN, the band and the VCA are the voice's own, and the design's GAIN, LOW and HIGH move from what you set; the voice keeps its own values for a style with no design. A value that the design rests somewhere else (Macro Craft's Make It the Rest) rests there on the FM-1 too, with a link on it or none, and its links move it from there. A value held as a try on the page is not in the design: `tools/design_to_c.js` says WARNING for it, and the FM-1 does not play it. A knob turns as a play knob does, 0 to 100 % ("MOV 50%"; `OCT-` snaps it), 0 at power-on; the word under its dial is its name in the design (cut to the letters that fit), the value line has the whole name. The design's FREQ knob is the voice's FREQ, turned as FREQ is (`OCT-` by notes, `OCT+` by octaves), within the design's FREQ range, as Macro Craft's knob (Kevin's D19, 2026-12-08; his FLOOR: 10 Hz to 440 Hz): a turn stops at its ends, an octave that does not fit is not taken, and the dial shows the place in that range. A FREQ outside the range (saved before) stays as it is until you turn it; the first turn, either way, takes it to the nearest end. No LFO and no envelope moves a designed knob: `LFO` held on one does nothing (`ALGORITHM` and `PRESETS` still take their amounts onto STYLE and FREQ). `ALGORITHM`, `SELECT`, the OP keys, the mixer (the voice's GAIN is there) and the other pages are as on every voice. The knobs are the voice's: a change of style and RANDOM VOICE keep them, SET VOICE puts them at 0. SAVE keeps them (layout 26). A knob whose links all move a value of two places (the loop's POLARITY and ORDER) is a switch (Kevin, 2026-12-11: "when a button has only two values, rotate left value 1, rotate right value 2, no percent"): a click to the left is its first value, a click to the right its second, whatever the size of the click; its dial is at the left or the right end and the value line says the value (`+` or `- INVERTED`, `LP > FOLD` or `FOLD > LP`), never a percent; a place saved before gives the value it gave, and the first click puts it at an end. Kevin's FLOOR (his design of 2026-12-11): white key 1, "Sound", `KNOB1` FREQ, `KNOB2` GRIT, `KNOB3` MOV, `KNOB4` STRS; white key 2, "Feedback", `KNOB1` FBK, `KNOB2` GRIT, `KNOB3` POL, `KNOB4` MODE (the loop's order: its low-pass then its wave folder at the left, the folder then the low-pass at the right; the switch waits for the loop's sound to cross zero, so it does not click); white keys 8 to 10 the GAIN, the band and the VCA. Kevin's rule (2026-12-08): "Never transform a voice when we are making an ux ui change. If it can happen, you have to let me know so we can choose a way to do it." `tests/style_test.c` checks every change against the sound of 3000 voices at random (`tests/voice_patch_golden.h`).

**The VCA (white key 10, `KNOB4`).** Every voice has a VCA after its HOWL: the delay, the reverb, the DUCK and the voice's mute, pan and sends take what it gives; a BOW that takes the voice as its SOURCE hears the voice without it. Its level is 0 to 100 % (100 % at power-on: the voice as before). Hold `LFO` and turn it: the chosen LFO's amount onto it, -100 to 100. Hold `ENV` and turn it: the chosen envelope's amount (`SELECT` chooses ENV 1 to 12 while `ENV` is held; the top line says "ENV 3", the line under the dials "VCA +38", and the row of the twelve envelopes is over the voices' boxes). The VCA is its level plus each LFO's output (-1 to 1) times its amount plus each envelope's level (0 to 1) times its amount, never under 0 % nor over 100 %. To gate a voice by an envelope: its VCA at 0 %, the envelope's amount at +100 (at +30 it only pumps the voice). A change of style, RANDOM VOICE and SET VOICE keep the VCA and its amounts; RESET LFO takes the LFOs' amounts away, not the envelopes'. SAVE keeps them (layout 25).

**The envelopes (`ENV`).** Twelve envelopes for the whole instrument, ENV 1 to 12, on the clock of the `SEL` page. A short press of `ENV` opens their page; again: back. Each one is an ADSR that its own sequencer trigs: the sequencer is an LFO's steps of the LFO page (the same Euclidean patterns), free at its RATE or synced by its RATIO (`ALGORITHM`), `OCT+` its SYNC. Each step that plays is a trig: the ATTACK goes from where the level is to the top in its time, the DECAY down to the SUSTAIN in its time, it holds the SUSTAIN while the gate is open (GATE: 0 to 100 % of the step, from the trig; the attack always gets to the top), then the RELEASE goes to 0 in its time. A time is 1 ms to 10 s. The white keys 1 to 4 choose the layer: 1 ATTACK, DECAY, SUSTAIN, RELEASE; 2 PROB, STEPS, TRIGS, SHIFT; 3 LOOP, NAP, WAKE, L SHIFT; 4 GATE, PHASE, PAD, RAND. The screen shows the envelope's shape, each part as long as its time, with a yellow mark where it is now, and the row of the twelve envelopes, each with a bar that follows it (its pattern in layer 2, its loop in layer 3, as on the LFO page). An envelope with the same sequencer values as the LFO of its number trigs on the same steps. Hold `LFO` on the ENV page: the chosen LFO's amounts onto the sixteen values. At power-on each envelope trigs once a beat, ATTACK 12 ms, DECAY 0.2 s, SUSTAIN 60 %, RELEASE 0.3 s, GATE 50 %; no voice takes it until you give it an amount. The envelopes start again with PLAY. `ENV` is button 4, measured on an FM-1 (2026-12-07: `ENV` held with the VCA's knob set ENV 1's amount onto a voice's VCA).

**A BOW's SOURCE.** On `OP5` (the BOW), in every layer, `ALGORITHM` chooses what its loop takes: SELF, or another voice, OP1 to OP4. With SELF, the string's own sound goes back into the bow's speed. With another voice, the BOW is a resonator: that voice's sound pushes the string and is not heard through it, and the string rings at its own pitch when that voice plays. A BOW takes one or the other, never both. `KNOB2` (FEEDBACK) sets how much, and layer 5 (COMB, COMB FREQ, CUTOFF, RESONANCE) shapes what comes in, for both. With a voice as SOURCE, FEEDBACK goes from 0 to 100 % of that voice's sound; at 0 nothing comes in. NOISE sent to SOUND scratches the string the same way. That voice's GAIN is the volume of what comes in: at OFF nothing does, at 0 dB its sound as it is, and over 0 dB it pushes the string harder. Its mute, its DUCK and its pan change nothing: mute it, and you hear only the string. A string that another voice pushes is quiet when that voice is far from the string's pitch: turn that voice's GAIN up, or the BOW's GAIN, over 0 dB. A muted voice still runs while the BOW that is heard takes it as its SOURCE with FEEDBACK above 0, or with an LFO on FEEDBACK; every other muted voice rests.

**The disruptors.** Three sources that the five voices share. On each one's page, `KNOB1` to `KNOB3` are its own
values, `KNOB4` is how much of it the selected voice takes, and `ALGORITHM` is where that voice takes it: its sound,
its PITCH or its CUTOFF. A disruptor that no voice takes is OFF and uses no processor time.

- NOISE: RATE (how often it takes a new value: from a hiss down to slow steps), BITS (12 down to 1) and DUST (values
  left out: cracks, shown in percent). Into a voice's SOUND, it is added before the voice's filter.
- CHOP: a pulse. RATE (one in four seconds up to a buzz), WIDTH (how long each pulse is open) and SKIP (pulses left
  out at random, in percent). Into a voice's LEVEL, it cuts the voice between the pulses.
- RING: a tone of its own. FREQ, FOLD (the sine bent over on itself: clean to harsh, shown as a factor, X1.0 to X4.0) and DRIFT (its frequency
  wanders, shown in semitones each way, up to 12 ST). Into a voice's LEVEL, it is a ring modulation: the voice's sound times the tone.

**The LFO bank.** Twelve LFOs for the whole instrument, and a clock. A short press of `LFO` opens their page. `SELECT`
shows an LFO. An LFO is a shape, steps that play or not, and a loop. `ALGORITHM` is its shape, one of 14: GATE,
RATCHET 2, RATCHET 4, SOFT GATE, TRIANGLE, TRAPEZOID, SINE, HUMP, EXP, SOFT EXP, LOG, SOFT LOG, RANDOM, SOFT RANDOM
(in layer 4: its RANGE, BOTH or UP). `OCT+` turns SYNC on or off. `PRESETS` holds nothing here. The clock's tempo, 10 to 300 BPM
(60 at power-on), is on the `SEL` page.

The white keys 1 to 4 (the four leftmost) choose the layer: what the four right knobs hold. They are lit, and the one in hand blinks. At the left of the knobs, the screen has a small square for each layer; the yellow one is the layer in hand.

- WAVE: RATE, WIDTH, LEVEL and OFFSET. RATE is free, one cycle in 63 seconds up to 24.5 cycles a second; with SYNC,
  a ratio to the clock, one of 26: one cycle in 32, 24, 16, 12, 8, 7, 5, 4, 3 or 2 beats; 2 cycles in 3 beats,
  5 in 7, 3 in 4; 1 beat; 4 in 3, 7 in 5, 3 in 2; then 2, 3, 4, 5, 6, 7, 8, 12 or 16 cycles a beat. WIDTH is the shape's own value: how long a gate is
  up, where a triangle's top is, how long an envelope falls, how far the random heights go.
- STEPS: one cycle of the shape is one step. PROB is how often a step plays. STEPS, TRIGS and SHIFT make a Euclidean
  pattern: TRIGS of the STEPS play, as far from each other as possible. A step that does not play keeps the
  value the last played step ended on: the output does not jump.
- LOOP: the LFO starts again after LOOP beats (a free LFO: after LOOP cycles), and its random heights and steps are
  the same each time round. NAP and WAKE: it sleeps for NAP loops after WAKE loops. L SHIFT moves where that starts.
- Layer 4 (white key 4): the PHASE, the SLEW (how soft its moves are, shown as the part of a cycle a full swing takes), PAD (empty steps at the pattern's end) and
  RAND (random trigs in the empty steps). `ALGORITHM` is the RANGE there. An LFO can move these four too.

To give an LFO to another LFO, hold `LFO` on the LFO page. Choose the source with `SELECT`, then turn a knob: its
amount on the value that knob holds, for the LFO on the screen. Its amount on the tempo is on the `SEL` page: hold `LFO` there, choose the source with `SELECT`, and turn `KNOB1`.

To give an LFO to a voice, hold `LFO` on the play page. Choose the LFO with `SELECT`, then turn a knob: `KNOB1` to
`KNOB3` are its amounts on TONE, SPEED and GRIT (on a designed voice its designed knobs take none; `ALGORITHM`, `PRESETS` and white keys 8 to 10 as on every voice), `ALGORITHM` on STYLE, in every layer (not on `OP5`, the BOW), `PRESETS` on FREQ; in layer 2, `KNOB1` on FREQ (on a BOW voice, `KNOB2` on RING and `KNOB4` on BOUNCE, and in layer 3 `KNOB3` on BRIGHT); on white key 8, `KNOB3` on GAIN; on white key 9, on HP, POSITION and LP (on a BOW voice, in layer 4, `KNOB1` on STRUCTURE and `KNOB2` on FEEDBACK; in layer 5, `KNOB1` to `KNOB4` on COMB, COMB FREQ, CUTOFF and RESONANCE; on a RUNG, METAL or FORM voice, in layer 4, `KNOB1` to `KNOB4` on its four) (100 is an octave each way; on TONE, SPEED and GRIT, 100 is the knob's whole travel each way, and an LFO never takes the value past the knob's two ends; on GAIN, 100 is 127 places each way, but up only to 0 dB, or no higher than the knob when the knob is above 0 dB; on STYLE, 100
is the whole list of the nine styles each way, and the voice changes to the nearest style, with no BOW among them). 1 a click notch
by notch, up to 20 a click turned fast; with `OCT-` held, to the next of -100, -50, 0, 50, 100; below 0 the LFO moves the value upside down. The
amounts are the selected voice's. Each dial is a round knob with a dark line where you set it, and each of the four knobs has its own colour: pink, yellow, turquoise and violet, from the left. When LFOs move the knob, a
yellow arc on its ring shows the range they move it over, and a lit dot shows where the value is now. The arc is the
real range: an LFO that goes up only moves the value to one side of the line, and less LEVEL makes the arc shorter.
While you hold the key, the arc is turquoise and shows the range of the chosen LFO alone. Under each dial, small marks show
the LFOs that move that knob.

Each time you choose an LFO with `SELECT` while `LFO` is held (or in assign mode), the top line shows its wave, small and
still, for a second: on the play page, the kick's page, the kick's sequencer's page, the LFO page and the `SEL` page.

**The end of the chain (EOC).** Its modules are in a row: the mixer (MIX), the duck, the delay, the reverb, the DJ filter, the compressor.
`SELECT` goes from one to the next, six stops, and skips the mixer's channels: the OP keys open those. From a channel, a click to the left is MIX with no channel, and a click to the right is DUCK. The output never clips: the voices and the kick are added as they are, and the compressor, which looks 0.7 ms ahead, has a ceiling at a full sample. One light is in the row:
under OUT, a pink LIM while that ceiling holds the output (all the sound is pulled down, and comes back at the compressor's RELEASE). On MIX with no channel, `KNOB1` to
`KNOB4` are the levels of OP1 to OP4 (OP5's and the kick's are set on their channel). On a channel, the knobs are its LEVEL (a voice's goes from OFF up to +24 dB, 0 dB at place 127 of 188; the kick's stops at 0 dB; the faders' line has one scale for all six strips, with a small mark at 0 dB), SEND 1 (to the delay), SEND 2 (to the
reverb; both in dB below the top) and PAN, and `OCT+` changes its sends from PRE to POST. The mixer shows six channels: OP1 to OP5 are the voices',
OP6 the kick's. An OP key, `OP6` too, opens the mixer on its channel from any module of the chain; `HOME` then goes to the page of that OP. When `GLO` comes back to the mixer on a channel, it is the selected OP's. An OP key with `OCT-` held mutes its voice, or not, on every page; it then selects nothing. This is the one way to mute a voice.
The channel and its two sends fade out in about 0.3 s. A muted voice still runs while the BOW that is heard takes it as its SOURCE; every other muted voice rests (it takes no time of the processor), and takes its sound up again from its start when it is unmuted. An OP key's light is always on; while its voice is muted, it goes off for a quarter of a beat, every second beat. On the screen, a muted channel's OP box and its strip's marks are pink. At power-on the voices
muted are the ones that were muted when you pressed `SAVE` (at the first start, `OP2` to `OP5`; never all five). Any button with no use (`ARP`, `REC`) mutes all five and the kick; `PLAY/STOP`, `SEQ` and `ENV` are not among them. On an effect, the four right knobs are its values. The delay
is silent until you turn its LVL up. The delay and the reverb rest (they take almost no time of the processor) when nothing is sent to them and their last echo or tail is over; a send wakes them at once, with no change in the sound. The DJ filter (FILT) is on all the sound, in stereo, before the compressor: a
low-pass and a high-pass of 24 dB an octave on one knob. `KNOB1` in its middle (OFF, at power-on) is no filter; turned
left it is the low-pass (LP), down to 100 Hz; turned right it is the high-pass (HP), up to 4 kHz. With `OCT-` held it
is free: it goes past these limits, to 20 Hz and 20 kHz, and through the middle with no stop. About half a turn goes from OFF to a
limit; every click is the same step, however fast you turn, and the filter glides to it, so a sweep is smooth. The
knob always stops in the middle: stop turning for half a second, then turn again to go on. While it holds in the middle, a small padlock beside the name FILTER says why the knob does nothing; it goes away when the half second has passed (and with `OCT-` held, which is free, it is not there). `KNOB2` is the resonance of the low-pass and `KNOB3` the resonance of the high-pass:
a wide peak at the cut. The screen shows what a knob sets, not its place: the cut in Hz, the peak in dB.

On the LFO page, the picture of a faster LFO has more steps in it, each narrower, so the wave does not go by too fast
to see. On the play page's band (white key 9), HP and LP show their frequency and POSITION shows the band, in Hz.

## Build from source

You need Docker, Git, `curl` and Python 3.12. The compile step runs in a Linux x86-64 container, because the chip
maker's toolchain is for that system only.

```sh
git clone --recurse-submodules https://github.com/kevinsint/bourdon.git
cd bourdon
scripts/setup.sh            # one time: downloads JieLi's toolchain and AC79 SDK, checks them by hash, makes .venv
scripts/build.sh            # makes build/sint_fm1_bourdon.fwsc
```

`scripts/setup.sh` puts the toolchain and the SDK in `~/.jieli`. They are not in this repository.

The tests:

```sh
tests/run_host_tests.sh     # on your computer: no FM-1, no toolchain
tests/build_test.sh         # builds the package and checks it
```

## Licence and credits

BOURDON is under the GNU General Public License, version 3 only (GPL-3.0-only): see [LICENSE](LICENSE). The versions up
to V0.27 were published under the Mozilla Public License 2.0, and those copies stay under it.

BOURDON is made by Kevin Sint: [kevinsint.live/apps/bourdon](https://kevinsint.live/apps/bourdon/).

- BOURDON is built on [felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita, Hügelton Instruments
  (MPL-2.0). It is the `bsp` submodule, used unchanged: the chip and board code, the update loader, the package
  builder and the installer.
- `tools/fm1img.py` and `tools/lz4blk.py` come from that family of projects (MPL-2.0; their authors are named in the
  files). `app/app.ld` is felucca-bsp's memory map with more RAM. These three files stay under the MPL-2.0: its text
  is in [LICENSES/MPL-2.0.txt](LICENSES/MPL-2.0.txt).
- The scenes in `tools/scenes/` were drawn with an image generator and cut to the screen's size and four of its colours.
- A built package holds three files of JieLi's AC79 SDK, which is under the Apache License 2.0. Its text is in
  `bsp/LICENSES/Apache-2.0.txt` and goes with every release.

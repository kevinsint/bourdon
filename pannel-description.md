# The FM-1 front panel

What is on the panel, where it is, and the name or number the code uses for each item.

How sure each code reference is:

- **measured**: read from this FM-1 with `tools/fm1_keys.py`, or proved in use.
- **named**: felucca-bsp gives it a name (`bsp/boards/fm1/fm1_input.h`, `bsp/boards/fm1/fm1_adc.h`).
- **assumed**: taken from the panel order and not yet checked on the FM-1. Check it before the code depends on it.

## The layout

```
 MASTER   SELECT                          KNOB1  KNOB2  KNOB3  KNOB4
 PRESETS  ALGORITHM      [ screen ]
                                          FX    SEL   ENV   LFO   EDIT  GLO
 OCT-     OCT+                            HOME  SAVE  ARP   SEQ   PLAY  REC

 [ keyboard: 27 keys, F to G, the black keys labelled OP1 ... POLY ]
```

The exact place of the four left knobs in their cluster is not confirmed (drawn here as two rows of two).

## Top left: four knobs

| Label | What it is | Code reference | Sure? | Use in BOURDON today |
|---|---|---|---|---|
| MASTER | a potentiometer (it has end stops) | `fm1_adc_read(FM1_ADC_MASTER)`, 0..1023 | named | the output level: `drone_controls.master` |
| SELECT | an encoder (no end stops, 23 clicks a turn) | encoder 0: `fm1_enc_take(0)`, `ENC_SELECT` in `app/main.c` | measured (in use) | the end of the chain's module (six stops; until V0.40 the mixer's channels too, twelve), the bank's LFO (and with the LFO key held, the LFO the amounts are of). On the play page and the kick's page: the voice, OP1 to OP5, then the kick (it held the FREQ until V0.35; with the LFO key held or latched it chooses the LFO). On the disruptors' pages: none. On the kick's sequencer's page: the sequencer, KICK, SEQ 1 to SEQ 12 (thirteen stops; with the LFO key: the LFO, with the ENV key: the envelope) |
| PRESETS | an encoder | encoder 6 | measured | nothing on the bank's page, the SEL page and the play page without the LFO key (it was the clock's tempo, and with the LFO key held the amount onto the tempo: both are KNOB1 of the SEL page now); with the LFO key held on the play page: the amount onto FREQ. On the kick's sequencer's page: the DICE, 1 to 128 (without the LFO key) |
| ALGORITHM | an encoder | encoder 1 | measured | on the play page, in every layer (until V0.40 the style in the first and the SOURCE in the fourth alone): the selected voice's style (OP1 to OP4); on OP5, the BOW, its SOURCE (SELF, or a voice: OP1 to OP4; a click a stop, no snap with OCT-; no LFO on it). On the bank's page: the LFO's shape (V0.33). On the kick's page: none (until the SEQ page, its TRIG). On the kick's sequencer's page (and SEQ 1 to SEQ 12's): LENGTH, a step's length, in every layer. On the ENV page: none (it was the trig clock until layout 29) |

## Below them: two buttons

| Label | Code reference | Sure? | Use in BOURDON today |
|---|---|---|---|
| OCT- | button 0: `FM1_BTN_OCT_DOWN` | named | the snap key: held, a knob snaps to its places (see "A knob's turn" below); in the mixer, held, the knob of a voice's level is its DUCK and does not snap (V0.40) |
| OCT+ | button 1: `FM1_BTN_OCT_UP` | named | held: the FREQ (KNOB1 of the play page's second layer) moves by octaves (V0.31); in the mixer: PRE or POST; on the bank's page: the LFO's SYNC (V0.32); on the SEQ page's third layer: PER, BAR or LOOP (its light is dark on the first two layers) |

## Centre: the screen

A square colour panel, 240 by 240 pixels (ST7789, RGB565). Driver: `bsp/boards/fm1/fm1_lcd.h`
(`fm1_lcd_fill_rect`, `fm1_lcd_blit`). Text: our 5 by 7 font, `app/font.h`. What it shows: `app/view.h`.

## Right of the screen: four knobs

All four are encoders.

| Label | Code reference | Sure? |
|---|---|---|
| KNOB1 | encoder 2 | measured |
| KNOB2 | encoder 3 | measured |
| KNOB3 | encoder 4 | measured |
| KNOB4 | encoder 5 | measured |

The encoders' numbers were read on Kevin's FM-1 on 2026-11-17, by turning each knob: SELECT 0, ALGORITHM 1, KNOB1 2,
KNOB2 3, KNOB3 4, KNOB4 5, PRESETS 6.

### The play page (V0.20)

From V0.20 the instrument is played, not built. There are five voices, OP1 to OP5 (three, OP1 to OP3, until store layout 13). OP1 to OP4 each have a style: a patch
made in advance (`app/style.h`: FLOOR, REED, GLASS, GROWL, TIDE, PULSE, RUNG, METAL, FORM). OP5 is the BOW always (`DRONE_STRING_VOICE` in `app/drone.h`: the engine plays a string only there), and no other voice is: the rule is `style_allowed` in `app/style.h`, and every place that makes or changes a style keeps it (the STYLE knob, an LFO's push, RANDOM VOICE, the serial port's `S`, the start, the saved values). `STYLE_BOW` keeps its number, 6, in the list, so that a saved style keeps its meaning; the STYLE knob goes over the nine others (`style_turned`), a click a stop, and OCT- does not snap it. At power-on OP1 to OP4 are FLOOR, REED, GLASS, GROWL, and OP5 is the BOW with its start values. The serial port's `S<voice 1-5><style 0-9>` (a test command, `serial_command` in `app/main.c`) sets a voice's style as the knob does, but it does nothing for voice 5 and nothing for style 6 (BOW) on voices 1 to 4 (`style_settable`), and the status line still answers. There are no notes: a voice's frequency is
free, in steps of 1/128 of a semitone, and the screen shows it in Hz.
Over the dials, on the play page and on layers 1 and 3 of the kick's page, is a scene: a still picture of 224 x 62 pixels in four colours for each voice type, with no frame and no name (the top line has it) (`view_scene` in `app/view.h`; the data is `app/scenes.h`, 3476 bytes each in the flash, made by `tools/scenes.py` from the pictures in `tools/scenes/`). It is drawn when the page opens or the voice's type changes, by the knob, by an LFO or by another OP, and not again. Until then the place had the voice's sound as a scope, and the kick's last hit, drawn up to ten times a second; the engine makes neither picture any more.
On each page with four dials the name of what a knob holds is under its dial, in four letters at most (FDBK for FEEDBACK: the list of the words is `app/labels.h`), 14 pixels high in a
narrow font (`font_tall_glyphs` in `app/font.h`, `view_dial_name` in `app/view.h`), white for the knob turned last. The value line has the full name of the knob turned last (not for STRUCT, "2ND X2.52", and the few others that say what they set in place of their name).

| Control | Layer 1 (white key 1; at power-on) | Layer 2 (white key 2) |
|---|---|---|
| White keys 1 and 2 (keys 0 and 2); a BOW voice has a third, a fourth and a fifth on white keys 3 to 5 (keys 4, 6 and 7); a RUNG, METAL or FORM voice has a fourth on white key 4 (key 6); a voice with no design has the HOWL's two after its own (Kevin, 2026-12-08, D15: "remove loop as a global feature for all voice, and make it specific so in the first layers"; `panel_play_loop_layer` in `app/panel.h`): white keys 3 and 4 (keys 4 and 6) on a GLASS, GROWL, TIDE or PULSE, none on a REED (Kevin, 2026-12-15: "remove the feedback loop on the reed voice"; `style_has_howl` in `app/style.h`), 5 and 6 (keys 7 and 9) on a RUNG, METAL or FORM, 6 and 7 (keys 9 and 11) on the BOW; every voice, of any style, designed or not, has the same three (Kevin, 2026-12-08: "the loop, filter, gain and vca are 100% the same across all voices", then D15; `PANEL_PLAY_FIXED`): the GAIN on white key 8 (key 12), the band on 9 (key 14) and the VCA on 10 (key 16) | the layer in hand: what the four right knobs and ALGORITHM hold. The keys are lit; the one in hand blinks. A voice of another style has two layers, the HOWL's two and the three, and the keys between them do nothing (white key 3 held the band until 2026-12-08); when the voice in hand on a layer stops having it (its style changes, an LFO on STYLE too: a BOW's fifth on a RUNG, or any fourth on FLOOR) or another voice is selected, layer 1 is in hand. On the screen, at the left of the dials: a small square for each of the 16 white keys, 3 pixels, white key 1 at the top, a layer's a lilac frame, the layer in hand's in yellow (V0.37; small since the five went past white key 7) | the same |
| OP1 to OP5 keys | a press selects the voice (from V0.40; until V0.38 a short press turned it on or off, and a hold of 1 s selected it). The voices are always on: a voice is silenced by its mute: its OP key with OCT- held, on every page | the same |
| SELECT (encoder 0) | the voice: the next or the one before, OP1 to OP5, then the kick (OP6), a click each, stopping at the ends, as an OP key selects it (`panel_voice_select` in `app/panel.h`; `controls_show` in `app/main.c`). It held the FREQ until V0.35; the FREQ is on KNOB1 of layer 2 now. With the LFO key held or latched (assign mode): the LFO, see the bank's page. While EDIT's menu is open: the action | the same |
| ALGORITHM (encoder 1) | the same in every layer. STYLE, on OP1 to OP4: the voice's style, one a click over nine stops (FLOOR, REED, GLASS, GROWL, TIDE, PULSE, RUNG, METAL, FORM: no BOW); it stops at the ends. It has no dial: the value line shows the style's name ("GROWL"), and the top line the style the voice sounds in now. Each style keeps its own values (layout 21, Kevin's D38): when STYLE leaves a style, the voice's knobs, its GAIN (its level, the mixer's) and the LFO amounts onto them stay in that style's memory, and the ones of the style it comes to come back; a style the voice never had comes with the values in hand, as a turn did before (Kevin's D42: no jump of the level). The FREQ and its LFO amounts, the amounts onto STYLE, the SOURCE and the disruptors are the voice's, whatever the style (`style_memory_t`, `play_style_set` in `app/style.h`; the serial port's S sets a style the same way). An LFO's push does not: the voice plays the pushed style with the values in hand. An LFO can move it: with the LFO key held, ALGORITHM is the amount ("STYLE +40"). On layer 4 of a RUNG, METAL or FORM voice, a style with no such layer puts layer 1 in hand. On OP5, the BOW: its SOURCE (see layer 4 below), and no amount; the top line says BOW | none (until layout 16 it was the kind of the voice's link) |
| KNOB1 (encoder 2) | TONE: dark to bright (the screen: 0 to 100 %, as the style moves a cutoff, a resonance or a cable with it). A REED voice is a designed voice since 2026-12-16 (Kevin: "REED is pretty much crafted already"; `tools/designs/reed.json`, `design_1` in `app/design_table.h`: white key 1 FREQ, DIR, PD1; white key 2 P2, PH, GRIT, SYNC), so its knobs are its design's, as a FLOOR's, and it has no TONE: the style has no route any more. What its design moves (REED was made again on 2026-12-13, and is two oscillators since 2026-12-14): a phase distortion oscillator, a PD RESO since 2026-12-15 (Kevin: "this voice is only reso"), and a second VCO that is not heard, DRONE_MOD, which moves the first at audio rate, its phase, its frequency and its PD amount, by three depths in the voice's source places; its pitch is free, 24 semitones each way in 1/128 semitone, the design's to set, and it has no detune of its own (Kevin, 2026-12-16: "remove vco detune, not useful"); no VCA, no filter, no LFO. Its noise (FLOOR's own, with its sample rate, 10 kHz at most, onto the frequency of the second oscillator, not into the sound, `noise_to` in `app/drone.h`) is off until a design moves it, and so is its switch that reads the resonant wave backward, each cycle from its end (Kevin, 2026-12-16: "create a switch to revert the resonance waive form, like it is backward"; `pd_back` in `app/drone.h`, FORWARD or BACKWARD on the screen), and so is the sync of its second oscillator to the first (Kevin, 2026-12-16: "add on/off to sync vco 2 to 1 where the pitch will easyly snap into sync but can also be a bit flexible and get out of sync", his D10: a pull): with the sync on, the second is on the simple ratio of the first's frequency nearest to its own pitch (every p : q of 1 to 4: 11 places in its four octaves) and nowhere between two (Kevin, 2026-12-16: "ok just snap it, now in between when sync", his D13: "Ratios only: 11 places, always locked"; `drone_vco_step`), and the first pulls its phase so that the two turn together from the same place each time ; a third value is the hard sync (Kevin, 2026-12-16: "add 3option hard sync"): the second keeps its own free pitch and starts again with each cycle of the first, so the sound holds still at any pitch, with the hard sync's own edge (`mod_sync`: `DRONE_SYNC_RATIO`, `DRONE_SYNC_HARD`; `drone_pd_sync` and `drone_pd_hard` in `app/drone.h`) (`STYLE_REED` in `app/style.h`; the waves PD SAW, PD SQUARE and PD RESO and their modulator are `drone_pd_oscillator` in `app/drone.h`). On a designed voice (a FLOOR or a REED): its design's, see "A designed voice" below. On a BOW voice: PRESS, where the bow is and how hard it presses. From 32 up the bow is on the string, with a force: 0 at 32, half at 64 (power-on: the sound PRESS 64 always had), all of it at 127, in two straight lines; the friction's slope comes from the force, 6 to 0.4 (up the knob is a heavier bow). The screen: the force, "PRESS 50%" (0 % at 32, 100 % at 127). Under 32 the bow is in the air, at a height of the top one (0: all of it, 31: a 32nd), and does not touch the string: the screen says "AIR 60%". The bow has a body (a mass on a soft spring, 3.5 Hz, to the place PRESS gives, and a stiff one-sided spring, 150 Hz, under the string's line): when PRESS goes from the air to the string the bow lands, and a short hit (a half sine of 1 ms, as big as the speed of the landing) goes into the string at the bow; the bow jumps again, each time lower, as BOUNCE says, and when PRESS goes back to the air the bow lifts and its force on the string is 0 within a few ms, then the string rings by RING. The bow's push goes from 0 to all of it over the first 5 % of the force: no hard switch. A landing with SPEED 0 is a struck string, the one sound a still bow can make. The bow never jumps at a start or at a style change: it starts at rest on the place PRESS gives | FREQ: the voice's frequency (V0.31's steps): a very slow click (250 ms or more) is 1/128 semitone; turned faster, a click is 1/64, 1/16, 1/4, 1, then 2 semitones (a click in less than 15 ms): a quarter of a turn, 6 clicks, is then an octave. With OCT+ held: an octave a click. With OCT- held: by notes, the first click to the nearest note that way, then a semitone a click. An LFO can move it (its dial shows the range) |
| KNOB2 (encoder 3) | SPEED: the speed of the style's own LFOs, four times slower to four times faster; the screen shows the factor, X0.3 to X3.8, X1.0 in the middle. On a REED voice this knob is not shown (a designed voice, and REED has no LFO). On a BOW voice it is the bow's speed: 0 to a quarter of a full sample, 64 an eighth; the screen: 0 to 100 %. Below 0.02 of a full sample the bow comes off the string, so at 0 the string rings free for its RING time (a bow that rested on it would mute it); BOW has no LFO of its own. An LFO of the bank can move it (its dial shows the range), no further than the knob's two ends (V0.37). Until V0.35 this knob was MOVE, the depth of the style's own LFOs: they go as deep as the style has them now | none: it held the SPEED until V0.35; the SPEED is in layer 1 now, with the knobs to play. On a BOW voice: RING, how long the string keeps its sound: the time of a fall of 60 dB, 0.3 s to 20 s, the same at every pitch (a high pitch with a dark bridge falls faster than RING says: the low-pass itself takes more from it); 78, about 4 s, at power-on; the screen: seconds. The string loses its level in steps of 16 bits, so a very long RING is exact only for the first 30 dB or so |
| KNOB3 (encoder 4) | GRIT: clean to rough (the resonance, the feedback cable's level; the screen: 0 to 100 %). On a REED voice this knob is not shown (a designed voice): its GRIT is its design's, on white key 2, KNOB3. On a BOW voice: POINT, where the bow touches the string, as a part of its length from the bridge: 0.40 (to the neck) at 0, 1/8 at 64, 0.03 (to the bridge) at 127; the screen: the distance from the bridge in percent, 40% to 3%. Near the bridge it is louder | nothing: the GAIN is on white key 8's KNOB3 (below), on every voice. Until 2026-12-08 it was here: the voice's level, the same value as its channel's LEVEL in the mixer (the value line has it in dB, as the mixer), 0 to 188 (`DRONE_FADER_TOP`): see the mixer below, 0 dB at place 127, +24 dB at 188; a turn that goes over 0 dB stops on it, and with OCT- held the places are 0, 64, 96, 127 and 188 (`mixer_fader_turned` in `app/mixer.h`). An LFO can move it (V0.37): its dial shows the range, from the knob's value, up to 0 dB at most (127 places each way for an amount of 100; `drone_fader_room`: the highest place an LFO takes it to is 0 dB, or the knob itself when the knob is above 0 dB); the fader in the mixer stays where the knob is |
| KNOB4 (encoder 5) | none (until layout 16 it was LINK, how much the voice takes from the voice before it: the link between the voices is gone; it stays only as a BOW's SOURCE) | none. On a BOW voice: BOUNCE, how much the bow jumps when it lands: the damper of the stiff spring, so that a landing gives back 0.7 of its speed at 127 and nothing at 0 (the bow lands dead: one contact); 51 (40 %) at power-on, about 4 contacts from the top height; at 127 about 10 contacts in 0.4 s, each gap shorter than the one before; the screen: 0 to 100 %. (Until layout 16 it was OWN, on a voice whose link was THROUGH) |
| OCT- | held: a knob snaps to its places (see "A knob's turn" below); the FREQ goes by notes. With it held, a press of LFO is assign mode (see LFO) | the same |
| OCT+ | held: the FREQ moves by octaves; an octave that does not fit is not taken | the same |
| GLO | the end of the chain, on the module open last (the mixer the first time), then play again (V0.38); its light blinks in the end of the chain | the same |
| FX | the next disruptor's page (V0.30): the noise, the pulse (CHOP), the sine (RING), then the play page; its light blinks in the three | the same |
| LFO | pressed and let go: the bank's page (V0.32). Held: the amounts of the bank's LFOs on the selected voice (see the bank's page). With OCT- held, a press of LFO is assign mode (`panel_lfo_button`, `panel_t.lfo_latched`): the key is held for us, on every page, until LFO or HOME is pressed; the latching press and the ending press, and their releases, open no page. Its light blinks (`panel_latch_light`); on the bank's page the white keys 1 to 4 choose the layer (they do not while the key itself is down). OCT- still snaps the amounts and OCT- with an OP key still mutes. Not saved: off at power-on | the same |
| SEL | pressed: the SEL page, and back to the page before (before, held: the version and the load) | the same |

A designed voice (layout 26; Kevin, 2026-12-07: "make sure i can have all of them. so it really becomes a voice designer"). A style can have a design, made in Macro Craft (`local/macro_craft`), his voice
designer: its buttons 1 to 16 are white keys 1 to 16 (keys 0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26: `panel_layer_key` in `app/panel.h`), each with four knobs, KNOB1 to KNOB4; a
knob moves many values of the voice's controls, each by a link, as he set it. His export (`tools/designs/<style>.json`) is made into `app/design_table.h` by `tools/design_to_c.js`, and
`design_apply` in `app/design.h` plays it as Macro Craft does, after `style_patch` and `mixer_apply` (`play_voice_patch` in `app/style.h`, which `play_apply` in `app/main.c` sends; with a cable on a designed knob the engine applies it itself, each call). Today FLOOR and REED are the designed styles (`tools/designs/floor.json`, `tools/designs/reed.json`). The rule
(Kevin, 2026-12-07: "there is no usual control, if not done in craft, it's not showing in the fm1 app"; `panel_voice_knob`, `panel_voice_layers` in `app/panel.h`):

| Control | On a designed voice |
|---|---|
| White keys 1 to 16 | a key is a layer when the design has a knob on it; lit, the one in hand blinks; the other keys do nothing on the play page. No HOWL key: its loop is its design's alone, as Macro Craft plays it (Kevin's D16, 2026-12-08). White keys 8 to 10 are as on every voice, the same on all: the GAIN on 8, the band on 9 (its graph too), the VCA on 10, with their LFO amounts (the VCA's envelopes too). A design cannot use Macro Craft's buttons 8 to 10: `tools/design_to_c.js` refuses it ("buttons 8 to 10 are the FM-1's GAIN, filter and VCA on every voice"), and the firmware leaves out a knob there. Key 3 is the design's to use |
| KNOB1 to KNOB4 | the design's knob on that key, or nothing at all (no dial, no name, no value: `view_dial_blank` in `app/view.h`; a turn does nothing): no TONE, SPEED, GRIT or HOWL of the style's own. A knob is 0 to 127 (0 at power-on), turned as a play knob (OCT- snaps it to 0, 64 and 127); the word under its dial is its name in the design (a name wider than its place is cut to its first letters that fit), the value line "MOV 50%". The design's FREQ knob (`freq_slot`) is the voice's FREQ, turned as FREQ is (OCT- by notes, OCT+ by octaves), "FREQ 92.5", within freq_left .. freq_right as Macro Craft's knob (Kevin's D19, 2026-12-08; `panel_freq_turned_within`): a turn stops at the ends, an octave that does not fit is not taken, its dial is the place in that range; a FREQ outside it (saved before) is not changed until a turn, and its first turn takes it to the nearest end |
| The LFO key held | ALGORITHM the amount onto STYLE, PRESETS onto FREQ, the VCA its own; a designed knob (not its FREQ knob) the LFO's amount on it, "MOV +40", one of its three cables (below); the FREQ knob the LFO's amount onto the FREQ, "FREQ +40", the one PRESETS sets (Kevin: "every knob the same") |
| The ENV key held | the same knobs as the LFO key, with the envelope SELECT chooses: the VCA's, a designed knob's (not its FREQ knob), "MOV -30", one of its three cables; the FREQ knob, ALGORITHM and PRESETS their envelope's amounts too (step 2, below) |
| ALGORITHM, SELECT, OP keys, the mixer, the other pages | as on every voice (the voice's GAIN is in the mixer) |

A designed knob's cables (Kevin, 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo and the envelope"; `app/knob.h`): a knob has three at most, each from one of the bank's twelve LFOs or one of the twelve envelopes, by an amount of -100 to 100 (his D2: "limit the assignment modulator to a knob to 3, like 2 lfo + 1 env, 2env 1lfo, 3 env"). Its place is its knob's place plus each cable's output times its amount, kept within 0 and 127: at 100, an LFO at its top moves the knob its whole travel up, at its bottom its whole travel down, as on every knob (`knob_moved_q8`); an envelope gives 0 to its top, so it moves the knob one way, as on the VCA. The design follows the moved place: every link of the knob, with its curve and its Together mode. A switch goes from stop to stop, the nearest to where its cables have it. The amount turns as any amount (1 a click notch by notch, faster up to 20; with OCT- held to the next of -100, -50, 0, 50, 100); an amount of 0 frees its cable. A fourth source on a knob that has its three is refused: nothing changes, and the value line says "MOV 3 MAX" (his D3; `KNOB_FULL_TEXT`). The dial has the range the cables move it over, in turquoise while the key is held, and its marks. The FREQ knob has no cable of its own: with the LFO key it is the LFO's amount onto the FREQ, "FREQ +40" (the one PRESETS sets, as KNOB1 of the second layer on a voice with no design), and with the ENV key the envelope's. The engine moves the knobs at the start of each render call, on the first core (`drone_knobs_run` in `app/drone.h`, `design_apply_moved` in `app/design.h`); a voice with no cable costs nothing more. The cables are the voice's, as its places: a change of style, RANDOM VOICE and RANDOM LFO keep them, RESET LFO takes the LFOs' away and keeps the envelopes', SET VOICE takes them all away, the swap of two voices takes them. SAVE keeps them (layout 27; a save of before loads with no cable).

**Every knob's three cables (step 2, layout 28).** Every other knob that takes the bank's LFOs has the same three cables in the place of its row of twelve LFO amounts, and so takes the envelopes too (Kevin, 2026-12-17; `app/knob.h`): a voice's knobs (TONE, SPEED, GRIT, STYLE, FREQ, GAIN, the band, a BOW's and a source's own) and its VCA, the kick's eight, the sequencer's twelve, the bank's own LFOs' sixteen, the tempo, and the envelopes' sixteen. Three at most on a knob, any mix of LFOs and envelopes; a fourth is refused and the value line says "TONE 3 MAX"; an amount of 0 frees its cable. The ENV key held works on every page where the LFO key held sets amounts, as on the VCA: SELECT chooses the envelope (on the play page, the kick's and the sequencer's the one the ENV page shows; on the bank's page, the ENV page and the SEL page a source of its own, as the LFO key's), and a knob sets that envelope's cable. The top line says "ENV 3" in turquoise (on the bank's page "ENV 2 > LFO 5", on the ENV page "ENV 1 > ENV 3", on the SEL page "ENV 7 > TEMPO"), the row of the twelve envelopes is shown with the chosen one framed, and the dials' marks and turquoise ranges are the envelope's. A short press of the ENV key still opens the ENV page, and goes back from it. The law of every knob is one (`knob_cabled_q8`): each cable adds its output times its amount; at 100 an LFO moves the knob its whole travel each way, an envelope its whole travel one way. The VCA keeps its own law (its gain from point to point every 32 frames). An envelope onto the bank's own knobs, the tempo or an envelope's knobs takes its level at the end of the call before; onto all the rest (the kick, its sequencer, the voices) its level at the end of the call. With three sources or fewer on each knob the sound is the same, sample for sample, as with the rows (`cables_tests` in `tests/drone_test.c`, against 5b26461's engine). The engine reads three cables where it read twelve amounts. A save of layout 27 or older loads each row as its knob's cables: with three or fewer, the same amounts; with more, the three largest (each held within -100 and 100 first; a tie: the lower LFO, an LFO before an envelope) (`store_values_from_27`, `knob_mods_of_amounts`).
What the page does not show is heard at its power-on value (`style_heard` in `app/style.h`): the knobs in their middle (TONE, SPEED, GRIT) and no LFO amount onto them; the voice's FREQ, the amounts onto FREQ and STYLE, its disruptors, and the three every voice has, its GAIN, its band (with the amounts onto the GAIN and the band) and its VCA, are its own: the design's GAIN, LOW and HIGH move from the player's. Its raw HOWL is at its start (MIX 0), so the design's loop moves from there, as on the page (D16: the one change of the sound in that change, Kevin's choice). A value that the design rests elsewhere (Make It the Rest, `rest` of `design_target_t` in `app/design.h`) is at that rest, with links or none, and its links move it from the rest, as Macro Craft plays it; the voice's own noise, its loop's LFO and its loop's compressor start where Macro Craft's page has them. `tools/design_to_c.js` warns (WARNING) of a try held on the page: it is not in the design. The voice's own values stay as they are, for a style that has no design. A style that has no design is played as before (Kevin: "don't change other not yet crafted").
A switch (Kevin, 2026-12-11: "when a button has only two values, rotate left value 1, rotate right value 2, no percent"): a knob whose links all move a discrete value, a byte of 2 to 8 places (Kevin, 2026-12-16: "don'T use percentage when it's discreet values for the knobs. that's a rule to remember"; two places alone until then), set by the converter in `design_t.switched`. Its stops are even over the knob, one for each value its first link goes over (0 and 127 for two, 0, 64 and 127 for three: `design_stepped` in `app/design.h`); a click goes one stop, the ends hold, there is no acceleration, and OCT- does not snap it (`panel_switch_turned` in `app/panel.h`). Its dial is on the value's stop and its value line is the value's name alone (`view_switch_text` in `app/view.h`: Loop Polarity `+` or `- INVERTED`, Loop Order `LP > FOLD` or `FOLD > LP`, a REED's `FORWARD` or `BACKWARD` and `SYNC OFF`, `SYNC RATIO` or `SYNC HARD`, a VCO's wave, a filter's type, an LFO's wave, any other its number, `1`, `2` ..), no percent. The value is counted from the style's own (`design_target_t.home`). A place saved before gives the value it gave (`design_switch_state`: 0 to 63 the first, 64 to 127 the second, for a link from 0 to 1) until its first click; the sound is `design_apply`'s as before, so the saved layout does not change.
The places are the voice's, whatever the style (`design_place` in `play_voice_t`): a change of style and RANDOM VOICE keep them, SET VOICE puts them at 0, and the swap of two voices takes them. The screen: the 16 small squares, as on every voice.

Kevin's FLOOR (`tools/designs/floor.json`, his design of 2026-12-11): white key 1 "Sound": KNOB1 FREQ, KNOB2 GRIT, KNOB3 MOV, KNOB4 STRS; white key 2 "Feedback": KNOB1 FBK, KNOB2 GRIT, KNOB3 POL, KNOB4 MODE (the loop's low-pass and wave folder: which comes first); white keys 8 to 10 the GAIN, the band and the VCA.
Kevin's REED (`tools/designs/reed.json`, his design of 2026-12-16): white key 1: KNOB1 FREQ, KNOB2 DIR (a switch: the resonant wave read FORWARD or BACKWARD), KNOB3 PD1 (the resonance, from the note up to 16 times the note); white key 2: KNOB1 P2 (the second oscillator's pitch, two octaves each way), KNOB2 PH (how far it moves the first one's phase), KNOB3 GRIT (how far it moves the first one's frequency and its resonance), KNOB4 SYNC (a switch of three values: SYNC OFF, SYNC RATIO, SYNC HARD); white keys 8 to 10 the GAIN, the band and the VCA.
Kevin's rule (2026-12-08): "Never transform a voice when we are making an ux ui change. If it can happen, you have to let me know so we can choose a way to do it." `tests/style_test.c` holds every change to the sound of 3000 voices at random, 300 of each style, as ddaca67 made them (`tests/voice_patch_golden.h`, made by `tests/voice_cases.h`).
Until layout 26 FLOOR's knobs were copied by hand (FLOOR's macros, layout 20, and its loop, layout 24): they are gone, and a save of before loads with every designed knob at 0.

The band (white key 9 on every voice since 2026-12-08: Kevin, "filter 8"; layer 3, white key 3, from V0.40 until then): the band at the end of the voice, after its chain and its disruptors and before its
fade, the mixer and the sends. It is a low cut and a high cut (four poles, 24 dB an octave each, Butterworth: flat, no peak, 3 dB down at the cut), from 20 Hz to
20 kHz over a knob's 127 steps; its width is LP less HP (`drone_band` in `app/drone.h`). At power-on, and in a save of V0.38, it is open: the voice sounds
as it did.

| Control | The band (white key 9) |
|---|---|
| KNOB1 (encoder 2) | HP: the low cut, from none (0) up; it stops at LP when LP is on: the two touch, they never cross (`panel_band_hp` in `app/panel.h`) |
| KNOB2 (encoder 3) | POSITION: moves the two cuts together, on a band-pass alone, HP and LP both on (Kevin, 2026-12-10); 64, the middle, at power-on. With no cut or one, it is at 64 and does nothing, its clicks and the LFOs' amounts onto it too: its dial is dim with no line, its name dim, and its line says POSITION OFF (`drone_band_pass` in `app/drone.h`, `panel_band_position` in `app/panel.h`; `style_patch_with` in `app/style.h` gives the engine neither then). On a band-pass it stops where a cut comes to its end, HP at 1 or LP at 126: it never turns a cut off (`drone_band_shift_of`, the LFOs' move too). With POSITION off its middle, a turn of HP or LP toward its end can move it back toward 64 |
| KNOB3 (encoder 4) | nothing. A BOW voice's BRIGHT, its string's own, is KNOB3 of its white key 3, alone there: BRIGHT, what the bridge keeps of the highs: the cut of the bridge's low-pass, 500 Hz to 12 kHz (geometric); 79, about 3.6 kHz, at power-on; the screen: Hz ("BRIGHT 3.6K") |
| KNOB4 (encoder 5) | LP: the high cut, from none (127, at power-on) down; it stops at HP when HP is on (`panel_band_lp` in `app/panel.h`) |
| ALGORITHM (encoder 1) | as in layer 1. The value line has the whole width |

A BOW voice has a fourth layer (white key 4):

| Control | Layer 4 (a BOW voice only) |
|---|---|
| KNOB1 (encoder 2) | STRUCTURE: a long allpass in the string's loop (as the string of Mutable Instruments Rings) that pulls the partials out of tune, up toward a bell, glass or metal, down toward a gong, while the pitch stays. 64 at power-on: the allpass has no gain, the string is in tune and the second partial is 2.00 times the pitch. The gain is (value - 64) / 64 * 0.6: at 127 about +0.6, the second partial at 2.5 times the pitch (the partials 1, 2.5, 3.8, 4.6); at 0 it is -0.6, the second partial at 1.8 (1, 1.8, 2.4, 3.3). The allpass is a quarter of the string's period long, and the neck's line is shorter by the delay it makes at the pitch, so the pitch stays on a string that is struck (L is a whole number of frames; what it is short of a quarter of the period is taken off the neck's line too, exact at 64). A bow, which pushes the string toward a harmonic wave, pulls the partials back toward tune: struck it is strongest. A bowed string keeps its pitch (the strongest line is 1.00 at 0, 1.01 at 100 and 0.98 at 127 times the pitch, the other values at power-on) and has the second partial near 1.8 and 2.5. The screen: the second partial as a multiple of the pitch, "2ND X2.52" (a table of the loop's phase, 2.00 at 64); name STRUCT. An LFO can move it (its dial shows the range) |
| KNOB2 (encoder 3) | FEEDBACK: how much of the SOURCE goes back into the bow, through the loop of layer 5 (V0.40). With SOURCE SELF, the string's own sound goes back into the bow's speed: 0 % (none, at power-on: the string is alone) to 100 % at 64 (a full sample back is the bow's top speed) and on to 198 % at 127 (nearly twice). With a voice as SOURCE: 0 to 100 % of that voice's sound, 127 all of it (the law the link had; layout 16). The screen says it so: "FEEDBACK 100%" with SELF at 64, "FEEDBACK 50%" with a voice at 64. With SELF the whole speed grips and slips, and it works only while the bow touches the string; above 100 %, or with a high RESONANCE, the string can sing by itself after the bow lifts, at a steady level, and it can be loud. At 0 the loop does no work and the voice sounds as it did, sample for sample. The screen: "FEEDBACK 100%"; name FEEDBACK. An LFO can move it (its dial shows the range), no further than the knob's ends |
| KNOB3 (encoder 4), KNOB4 (encoder 5) | nothing. The value line has the whole width, as in layers 3 and 5 |
| ALGORITHM (encoder 1) | SOURCE: what the loop takes. SELF (at power-on): the string's own sound, back into the bow's speed (the loop as before). Or OP1 to OP4 (the BOW is OP5: never itself): that voice's sound pushes the string, by FEEDBACK, through the loop's comb and low-pass; the BOW is then a resonator for that voice. A BOW takes its own sound or an external voice, never both. One click is one stop (SELF, then the others in order, stopping at both ends); OCT- does not snap it, and the LFO key gives it no amount. The screen: the value line says "SOURCE SELF" or "SOURCE OP2" while it is turned, and the source, "SELF" or "OP2", is at the right of the value line, in lilac, in this layer. A source that is the voice's own number, or past OP5, is SELF. It is saved with SAVE (store layout 16: a BOW's byte that was the link's kind; from layout 17 only OP5 has one: the others have SELF) |
| FEEDBACK and layer 5 | FEEDBACK is the amount for both sources, and layer 5 (COMB, COMB FREQ, CUTOFF, RESONANCE) shapes both |

A BOW voice has a fifth layer (white key 5, key 7; V0.40): the loop that FEEDBACK goes through (the SOURCE, SELF or a voice, goes through it), a comb filter and then a low-pass of four poles (`drone_loop_piece` in `app/drone.h`, the same samples as the Bow Craft page's engine). It is in the loop only: the sound you hear is not filtered.

| Control | Layer 5 (a BOW voice only) |
|---|---|
| KNOB1 (encoder 2) | COMB: how much the comb filter in the loop rings, 0 % (off, at power-on: the loop is as it was without it) to 100 % (a peak 24 dB high). It is before the low-pass, so CUTOFF also cuts the comb's high notes. With COMB high and FEEDBACK up, the loop tends to sing at the notes of COMB FREQ, and it can be loud. The screen: "COMB 80%"; name COMB |
| KNOB2 (encoder 3) | COMB FREQ: the note the comb rings at, and all its multiples, 20 Hz to 5 kHz (20 Hz * 250^(value / 127)); 51, 184 Hz, at power-on. The loop sings at one of these notes, not always the one set. The screen: the hertz, "COMB FREQ 262 HZ", "COMB FREQ 1.2 KHZ"; name C.FREQ |
| KNOB3 (encoder 4) | CUTOFF: the low-pass in the loop, 20 Hz to 20 kHz on the DJ filter's curve (20 Hz * 1000^(value / 127)), 24 dB an octave above it. At the top (127, at power-on) there is no filter: what goes back is not filtered. The screen: the hertz, "CUTOFF 520 HZ", or "CUTOFF OFF"; name CUTOFF |
| KNOB4 (encoder 5) | RESONANCE: how much the low-pass rings at its cutoff, as the height of its peak there: -3 dB (none, at power-on: a Butterworth's, 3 dB down at the cut) to 22 dB, a wide peak; the FILT page's law. With CUTOFF near a note of the string and RESONANCE high, the loop sings at that note. The screen: "RESONANCE 3 DB"; name RESO |
| ALGORITHM (encoder 1) | SOURCE, as in layer 4. The value line has the whole width |

In layer 5 the sound's place has a picture of what the loop lets through (`view_loop_graph` in `app/view.h`): 20 Hz at the left to 20 kHz at the right, as the band's graph, 0 dB on a dim dashed line at about a third of the height and 0.8 pixel a dB, the comb's teeth (where more than a tooth falls in a column, their mean) under the low-pass's curve, dim dashes at 100 Hz, 1 kHz and 10 kHz, and lilac dots at the voice's FREQ and its multiples, the string's partials. In yellow the loop as the knobs set it; in lilac under it the loop now, as the bank's LFOs move it. It is drawn again only when one of the four, their LFOs or the FREQ change. The five are saved with SAVE (store layout 10). When the loop comes back on (FEEDBACK from 0, by the knob or an LFO), it starts clear: what it held before does not come back as a click.

A RUNG, METAL or FORM voice (RUNGLER, METAL and FORMULA in the code: the names have five letters at most, so that the top line has room for the name, a space and a frequency of 8 characters, "159.1 HZ") is a sound engine of its own, then a low-pass and a level (`app/style.h`): its VCO is the engine (`DRONE_RUNGLER`, `DRONE_METAL`, `DRONE_FORMULA` in `app/drone.h`; the engines are `app/rungler.h`, `app/metal.h` and `app/formula.h`, the same samples as the Voice Lab pages'), its VCF a ladder at 3.5 kHz with no resonance, which TONE moves by up to 40 steps each way and GRIT's resonance by up to 60, and one slow sine LFO moves the cutoff by 12 % of its reach, so that SPEED has the job it has on FLOOR; its VCA is 70 on RUNG, 127 on METAL and 90 on FORM, so that the three are about as loud at their start (METAL is still about 6 dB under FLOOR). Layers 1 to 3 are as on any style. A voice has one engine of each: the chain's first VCO of that wave (a second one lets the sound through, as a second STRING); it starts from rest when its block is new or moves along the chain. FORM's counter t takes 64 steps a cycle of the FREQ (125 Hz: 8000 steps a second), at most one a frame (689 Hz and up). It has a fourth layer (white key 4, key 6), the engine's four values. The three share the four knobs (SOURCE1 to SOURCE4 in the code): a value stays on its knob when the style changes, and each style gives it its own name and meaning. At power-on the four are 31, 87, 68 and 64, where each of the three sounds from its first frame and keeps moving.

| Control | Layer 4, RUNG | Layer 4, METAL | Layer 4, FORM |
|---|---|---|---|
| KNOB1 (encoder 2) | RATE: the clock of oscillator B, 0.2 Hz to 2 kHz (0.2 Hz * 10000^(value / 127)); each rise of B's square shifts the 8-bit register. The screen: "RATE 1.9 HZ" | SHAPE: the metal, its eight modes' places from a string (0, the modes at 1 to 8 times the lowest) to a free bar (64) and a bell (127), a straight line between. The screen: "SHAPE STRING", "SHAPE BAR", "SHAPE BELL" at those three, the part of the way from the string to the bell between, "SHAPE 25%" | FORM: one of 16 formulas, 8 knob steps each; a click is one formula, at any speed and with OCT- held (`panel_zone_turned` in `app/panel.h`: the click lands in the middle of the next zone, 4 + 8 n; it stops at the ends) The screen: the formula as it is written, "t*(t>>A|t>>B)", with no name before it; the five longest (19 to 21 characters) in the small size |
| KNOB2 (encoder 3) | RUNG: how far the register's last three bits (the rung, 0 to 7) bend A up and B down, up to 3 octaves at 127. The screen: what a full rung bends, "RUNG 24.7 ST", "RUNG OFF" at 0 | RING: how long the modes ring, to -60 dB, 50 ms to 20 s (50 ms * 400^(value / 127)); the higher modes ring shorter. The screen: "RING 3.0 S" | A: the formula's first number, 0 to 15, a click each, as FORM. The screen: "A 10" |
| KNOB3 (encoder 4) | LOOP: the chance that the register takes back its own last bit in place of A's square, 0 to 100 %: at 100 % it plays a pattern of 8 steps. The screen: "LOOP 54%" | DUST: hits a second, at random, 0.5 to 2000 (0.5 * 4000^(value / 127)); the power stays the same. The screen: "DUST 42.4 HZ" | B: the formula's second number, 0 to 15, a click each. The screen: "B 8" |
| KNOB4 (encoder 5) | XOR (the page's TONE: TONE is layer 1's name): the sound, from A's triangle (0 %) to the exclusive-or of A's and B's squares (100 %). The screen: "XOR 50%" | HIT: soft (0 %, a grain of 4 ms) to hard (100 %, a click). The screen: "HIT 50%" | LOOP: how many steps of t before it starts again, 256 to 4194304 by octaves, or ENDLESS (120 and up), a click each. The screen: "LOOP 65536", "LOOP ENDLESS" |
| ALGORITHM (encoder 1) | STYLE, as in layer 1. The value line has the whole width | the same | the same |

Each of the four takes an LFO (the LFO key held, the same knob): the value line says the name and the amount, "RATE +38", "SHAPE +38", "FORM +38". The sound's place keeps the scene. The four are saved with SAVE (store layout 11); a record of layout 10 or older is loaded with them at their power-on values and no LFO on them.

Every voice of a style with no design has two more layers, the HOWL's, on the first two free keys after its style's (D15: white keys 3 and 4, 5 and 6 on a RUNG, METAL or FORM, 6 and 7 on the BOW; white keys 6 and 7 on every voice from 2026-12-05 to D15), then on every voice the GAIN (8), the band (9) and the VCA (10): the HOWL, a feedback effect after the voice's GAIN (`drone_howl_frame` and `drone_out_howled` in `app/drone.h`; Kevin's design on the Voice Test page, the same sound in whole numbers). What the voice gives, by its GAIN, and what the HOWL gave one cycle of its pitch ago (read between two frames of its line; with DETUNE above 0, the mean of that and a second read up to 50 cents higher) go through a low-pass of two poles with its resonance (a state-variable filter run two times a frame), the wave folder (FLOOR's: `drone_folded`), a soft limit x / (1 + |x|) and a cut of what is under 7 Hz; that is the HOWL's sound and what its line keeps, and MIX adds it over the voice, kept no louder than the voice (a gain found a piece of 32 frames at a time, from the voice's peak and the HOWL's, each falling 20 dB in 150 ms; a silent voice gives a silent HOWL, the line still runs). FOLD and RESONANCE are inside the loop: their gain makes it louder, and with them up it sings by itself under 100 % of FEEDBACK. Its pitch is the voice's FREQ, as the knob sets it (no LFO moves it), and PITCH; a low HOWL that sings by itself is a little sharp (at 65 Hz about 20 cents: the cut under 7 Hz), as the page's is. The seven values are the voice's (`play_voice_t`'s `howl`), whatever its style (a REED keeps them and does not sound them: the engine gets MIX 0): a change of style, RANDOM VOICE and SET VOICE keep them, and no LFO moves them (they have no amount).

| Control | The HOWL's first layer (white key 3; 5 on a RUNG, METAL or FORM; 6 on the BOW) | Its second (the next key) |
|---|---|---|
| KNOB1 (encoder 2) | MIX: how much of the HOWL is added over the voice; its level follows the voice's, never louder than it, 0 to 127. The screen: "MIX OFF" at 0 (at power-on: no HOWL, the voice's sound as before, to the sample), else "MIX 50%" | CUTOFF: the low-pass, 20 Hz * 2^(value / 15), 20 Hz to 7.1 kHz; 100 at power-on. The screen: "CUTOFF 2.0 KHZ" |
| KNOB2 (encoder 3) | PITCH: the HOWL's pitch from the voice's FREQ, -24 to +24 semitones, turned as FREQ is: slow, 1/128 of a semitone a click; fast, up to 2 semitones a click; with OCT- held, to whole semitones; with OCT+ held, an octave a click, stopping at -24 and +24 (`panel_pitch_turned`, the places 0 to 6144 in 1/128 semitone: the whole semitones in `howl`, the part above them in `howl_fine`); 0 at power-on. The screen: "PITCH +12 ST" on a whole semitone, "PITCH +7.25 ST" or "PITCH -0.50 ST" between two (hundredths, rounded from the 1/128), "PITCH 0 ST" (PTCH under the dial) | RESONANCE: its peak, 0 to 100 %; 0 at power-on. The screen: "RESONANCE 50%" (RESO under the dial) |
| KNOB3 (encoder 4) | FEEDBACK: what of the HOWL comes back, 0 to 127 %: under 100 % a tuned echo that ends, over 100 % it sings on by itself, as loud as the voice (never louder), and it goes quiet when the voice does; 90 at power-on. The screen: "FEEDBACK 90%" | FOLD: the wave folder, OFF (at power-on) to 8.9 times higher, folded back; its first 8 steps mix it in. The screen: "FOLD X5.0" |
| KNOB4 (encoder 5) | DETUNE: a second read of the HOWL's line, 0.4 to 50 cents higher, mixed half and half with the first; OFF at power-on. The screen: "DETUNE +20 CENTS" (DTUN under the dial) | nothing (the VCA is on white key 10 since 2026-12-08; it was here:) VCA (layout 25; Kevin's D26, 2026-12-07): the voice's level after its HOWL, 0 to 100 %, 5 a click fast, 1 notch by notch; 100 % at power-on (the voice's sound as before, to the sample). It takes the bank's LFOs (the LFO key held) and the envelopes (the ENV key held): see "The VCA" below. The screen: "VCA 100%" |
| ALGORITHM (encoder 1) | STYLE (a BOW's SOURCE), as in layer 1. The value line has the whole width | the same |

The HOWL is after the voice's GAIN (its boost over 0 dB too) and before its mute's fade, its DUCK, its pan and its two sends: the delay and the reverb take it. A POST send takes the sound after the GAIN, the HOWL and the DUCK; a PRE send the voice before its GAIN with the HOWL added by MIX (at MIX 0 what it took with no HOWL), so the HOWL comes in and goes out of the sends with no step. A BOW that takes the voice as its SOURCE hears the voice without the HOWL (`sent` is before it). Its values glide over a call (5.8 ms): no click when a value, the FREQ or MIX moves. The engine has two HOWLs (`DRONE_HOWLS`, each a line of 5400 frames, 10.8 KB, in `drone_t`): a voice with MIX above 0 takes a free one, OP1 first, and it starts clear; it keeps it until its MIX is 0 and the MIX has glided out, or the voice rests (its mute's fade has ended). A third voice with MIX up has none and sounds as with MIX 0: the value line of its MIX says "MIX FULL: 2 LOOPS" (`drone_howl_full`); when one of the two goes back to 0, it takes the free one. SAVE keeps the seven values of each voice (layout 22: each as its difference from its power-on value; layout 23 adds the fine part of each PITCH, 1/128 semitone, as it is, after the HOWLs; V0.40 and the builds of layout 22 do not read a layout 23 save; layout 24 adds each voice's four loop macros, a FLOOR's FBK, PTCH, GRIT and FLD, as they are, at the values' very end; the builds of layout 23 do not read a layout 24 save, and a record of layout 23 or older is loaded with the four at 0: a FLOOR's loop off); a record of layout 22 is loaded with every PITCH as it was, no fine; a record of layout 21 or older is loaded with every HOWL at its power-on values, MIX 0.

SYMPA and TUNE are still the eighth and the ninth value of the string in the engine (`DRONE_STRING_TUNE` and `DRONE_STRING_SYMPA`, two sympathetic strings with no bow, `drone_sympa_frame`), but no knob holds them: `style_patch` gives the engine SYMPA 0 and no LFO on it, so the strings do no work, and a save of layout 8 or 9 is loaded with SYMPA 0 and TUNE 64 and no amount on them.

STRUCTURE is the seventh value of the string (`DRONE_STRING_STRUCTURE`, with its bank cable). The allpass is on the nut's side, so the bow's place from the bridge (POINT) is the string's own; at 64 it is a plain delay of a quarter of the period (whole frames, no interpolation), the neck's line is that much shorter, and the sound is the same, sample for sample, as before STRUCTURE.

While HP, POSITION or LP is turned, and a second after the last click, the band's graph is in the sound's place:
how far down each frequency comes out, 20 Hz at the left to 20 kHz at the right, 0 dB at the top to 48 dB down at
the bottom, dim dashes at 100 Hz, 1 kHz and 10 kHz. In yellow the band where the knobs put it; in lilac under it, when the LFOs move it, the band now (it moves with
them, ten times a second). An LFO's amount onto HP, POSITION or LP turned (the LFO key held) shows the graph too (`view_band_graph` in `app/view.h`, `panel_band_graph` in `app/panel.h`).

When the frequency is on a note, the top line shows the note's name in white (A4 is 440 Hz) in the place of the hertz.

A knob's turn, on every page (a value's knob and an LFO's amount; not the FREQ, and not a value of one step
a click on a patch's, the bank's or a disruptor's page: a choice, a count, a pitch in semitones): turned notch by notch (a click each
120 ms or more), a click moves the value by 1, its smallest step. Turned faster, a click moves it further: by half of
its own click (2 for a play knob), its own click (4), then 2 and 4 times that (16, a click in less than 15 ms).

With OCT- held, a knob snaps: each click takes the value to the next of its places that way. A value: its bottom, its
middle, its value at power-on and its top. An LFO's amount: -100, -50, 0, 50, 100. The tempo: the next 10 BPM. The
FREQ: notes. ALGORITHM does not snap. A
value that is a list inside the knob's 0 to 127 (FORMULA's FORM, A, B and LOOP: 16 zones of 8) goes a choice a click as well, at any speed, with or without OCT-: `panel_zone_turned`. (Until V0.35 OCT- was the shift key: the knobs' second set, and the
smallest steps. The second sets are layers now, on the leftmost white keys, the first layer on the first key (V0.37; in V0.36 they were on the rightmost).)

A knob at 64 leaves the patch as its style has it. The screen shows a still scene for the voice's type (see the scene above), a dial for each right knob (a round knob with a dark line where it is set, in a ring; each of the four knobs has its own colour: violet, turquoise, yellow and pink, from the left), and the name and
the value of the knob turned last. Under each dial (V0.32), twelve small marks: one for each of the bank's LFOs,
taller and lilac when it has an amount on that knob for the selected voice. When the bank moves a knob's value, a
yellow arc on the ring shows the range the LFOs move it over, and a lit dot on the ring shows the value now. The range
is made of what each LFO gives, as its RANGE, LEVEL and OFFSET are set (not as another LFO moves them), times its
amount: an LFO that goes up only moves the value to one side of the knob's line only.

A BOW's SOURCE (layout 16; the BOW is OP5's alone from layout 17; V0.21 to V0.40 had a link between the voices, with kinds FOLLOW, THROUGH and FM, LINK and OWN: gone). See layer 4 above. A BOW voice whose link was THROUGH and open in a record of layout 15 or before takes the voice before it (OP2 to OP1, OP3 to OP2, OP4 to OP3, OP5 to OP4, OP1 to OP5) as its SOURCE, with its LINK as its FEEDBACK and the LFO amounts on LINK on its FEEDBACK (`store_link_to_source` in `app/store.h`); every other voice has SOURCE SELF. Then the BOW's place (layout 17, `store_styles_by_rule` in `app/store.h`), for a record of layout 16 or older, in this order: (a) if OP5's saved style is not BOW (or the record had no OP5: layout 12 or older) and a voice among OP1 to OP4 has the style BOW, the first such voice swaps places with OP5: its play values, its mixer channel, its mute, its duck amount, and every voice's SOURCE that names one of the two then names the other; (b) every other BOW among OP1 to OP4 becomes a FLOOR, its other values as they are; (c) OP5, if it is not a BOW (the record had none), becomes a BOW, its other values as they are; (d) OP5 has no LFO amount onto its STYLE and no push, and OP1 to OP4 have SOURCE SELF. A record of layout 17 that breaks the rule (this firmware cannot make one) is put right the same way when it is loaded. Engine: `loop_source` in `drone_voice_controls_t` (`app/drone.h`). The BOW takes a voice's sound after that voice's GAIN, with what an LFO adds to it and its boost over 0 dB, and before its mute, its duck and its pan (`drone_taken_by_gain` in `app/drone.h`; at 0 dB the sound goes in as it is, to the bit), so the GAIN is the volume of what comes in, also for a muted voice; a string that another voice pushes is quiet when that voice is far from the string's pitch: turn that voice's GAIN or the BOW's up over 0 dB.

Code: `style_list` and `style_patch` in `app/style.h`; `panel_freq_turned`, `panel_play_knob` and `panel_voice_key` in
`app/panel.h`; `play_controls` in `app/main.c`; `view_play` in `app/view.h`.

### The mixer (V0.24; the end of the chain's first module from V0.38)

The mixer is after the voices, the first module of the end of the chain (V0.38; until V0.37 it had a page of its own
between the play page and EOC): a channel for each voice, with its level, two sends and its pan (the order of the four right knobs). SEND 1 goes into the
delay and SEND 2 into the reverb; the delay's echoes still go into the reverb. A channel's two sends are taken before
its level (PRE, at power-on) or after it (POST). At power-on: the level 12 dB down (place 96), the pan in the centre,
the two sends 32. The screen shows a send in dB below its top (0, -12, OFF), as the engine's gain is the place / 128.

The level is a fader with a log curve (V0.25): 0 dB at place 127 (`DRONE_FADER_UNITY`), 0.39 dB a place, 50 dB down at place 1, silent at 0;
a voice's goes on above 0 dB by the same 0.39 dB a place to +24 dB at place 188 (`DRONE_FADER_TOP`), and the kick's channel stops at 127. The screen shows it in dB: OFF, -12, 0, +1 to +24
(rounded: a place or two over 0 dB is still 0). A voice's level over 188 in a record is held to 188 when the record is read and again in `mixer_apply`. A turn that goes over 0 dB, from either side, stops on 0 dB, as the pan
stops in its centre (`mixer_fader_turned`); with OCT- held the places are 0, 64, 96, 127 and 188 (the kick's: 0, 64, 96, 127). The DUCK amounts stay 0 to 127. The pan (V0.25) goes as far to the right as to the left (L 64 .. 0 .. R 64) and stops at 0
when a turn goes over the centre; the next turn leaves it.

| Control | Alone | With OCT- held (snap) |
|---|---|---|
| SELECT (encoder 0) | the end of the chain's modules, six stops: MIX with no channel (at power-on), the duck, the delay, the reverb, the DJ filter, the compressor. It skips the channels, which the OP keys open (until V0.40 they were stops, twelve in all): on a channel, a click to the left is MIX with no channel, a click to the right the duck. The channel is always the selected OP's, also when another one was selected on another page before GLO (`panel_mixer_channel`); GLO out and in again keeps it open | the same |
| OP1 to OP6 keys | from any module of the end of the chain, the mixer opens on the key's channel (`panel_select_op`), and its voice, or the kick (OP6), is the one selected: GLO and HOME go to its page (after V0.40; in V0.40 OP6 opened the kick's page, and OP1 to OP5 left an effect's page open). Its light is always on, and goes off for a quarter of a beat every second beat while its voice is muted (`panel_op_lights` in `app/panel.h`) | on every page: the voice's mute, or not; it selects nothing (`panel_op_mutes`) |
| KNOB1 to KNOB4, no channel selected | the levels of OP1, OP2, OP3, OP4 (OP5's and the kick's are set on their channel) | the DUCKs of OP1, OP2, OP3, OP4 (V0.40; OP5's is set on its channel); they do not snap |
| KNOB1 to KNOB4, a channel selected | its LEVEL, its SEND 1, its SEND 2, its PAN (`panel_mixer_knob` in `app/panel.h`; the saved record keeps `mixer_channel_t`'s order: level, pan, send 1, send 2) | KNOB1: the channel's DUCK (V0.40), which does not snap; the kick has none, so its LEVEL snaps there. KNOB2 to KNOB4: each click to the next of the value's places |
| OCT+ | the selected channel's sends: PRE or POST | the same |

A voice's DUCK (V0.40) is how far a hit of the kick pulls the voice down: OFF at power-on (0), then 0.39 dB a place, as
the fader, to 50 dB (127). It is on the knob of the voice's level with OCT- held, so a level does not snap in the mixer
(Kevin's choice: "level volume need no snap"); it turns by the level's steps and stops at its ends. The value row then
shows it in the level's place, its name in turquoise (DUCK, or OP1 to OP4 with no channel) and its value in dB below the
voice's level ("-12 DB", "OFF"). On a voice's strip a turquoise bar goes from the fader's handle down by the DUCK, on the
fader's own scale: where a hit takes the level. The kick's strip has none. The duck's times are a module of the end of
the chain (see below). Code: `mixer_duck` in `app/main.c`, `MIXER_DUCK`, `mixer_duck_turned` and `mixer_apply` in
`app/mixer.h`, `panel_mixer_value` in `app/panel.h`. The DUCKs and the duck's four values are saved (layout 14; a record
of an older layout is loaded with every DUCK OFF and the four values as at power-on).

The pan in the centre has all of the voice at both sides; to one side, the other side goes down to nothing. The
screen has the end of the chain's row at the top, MIX in the yellow frame, and below it six strips (V0.40): one for
each voice (the pan's mark, the level's fader, the two sends as thin bars, PRE or POST), OP1 to OP5, and the kick's, OP6. The faders' line is one scale of 188 places for all six strips, with a small mark at 0 dB (place 127): a voice's handle goes up to +24 dB above it, the kick's stops at it, and a DUCK's bar hangs from the handle on the same scale. The selected channel's strip has the yellow frame; a muted channel's marks are pink. Below
them a row with the name and the value of what each right knob holds. At the bottom, as the keys are: a box for each
OP key (the selected one's with the yellow frame); a muted voice's box is pink. A voice's mute is its OP key with OCT-
held, on every page (the white keys at the left of the OP keys muted in the end of the chain for a time in V0.40's
making: no more). The channel and its two sends fade out at the voice's FADE. A muted voice still runs while a BOW that is heard takes it
as its SOURCE; every other muted voice rests (it takes no time of the processor), and takes its sound up
again from its start when it is unmuted (`runs` in
`drone_render`, `app/drone.h`). The kick (OP6) rests when it is muted and its fade is out: a hit then plays nothing and
is not kept, and it does not draw; it rests too when it is not hit and its last sound has been over for 0.75 s, and a hit
wakes it at once (`drone_kick_run` in `app/drone.h`, `kick_hush` and `kick_idle` in `app/kick.h`).

Code: `app/mixer.h`; `panel_mixer_value`, `panel_eoc_select` and `panel_glo_key` in `app/panel.h`; `mixer_controls` in
`app/main.c`; `view_mixer` in `app/view.h`; `pan`, `send`, `send_reverb`, `post` and `muted` in `drone_voice_controls_t`;
`panel_op_mutes` and `panel_op_lights` in `app/panel.h`; `mixer_muted` in `app/main.c`. `mixer_muted` is saved (layout 4,
`store_values_t.muted`); at a start `mixer_muted_at_start` in `app/mixer.h` unmutes voice 1 when all the voices are muted.

### The disruptors (the noise V0.29; the pulse and the sine V0.30)

A disruptor is a source that the five voices share; each voice takes an amount of it. There are three, each with a
page. The FX button goes from any other page to the first one, then to the next: NOISE (DS1 on the screen), CHOP (DS2),
RING (DS3), then the play page. Its light blinks in the three. GLO there opens the end of the chain.

The controls are the same on the three pages:

| Control | Alone | With OCT- held (snap) |
|---|---|---|
| The OP keys | as on the play page: a press selects the voice | the same |
| SELECT, OCT+ | none | none |
| ALGORITHM | where the selected voice takes this disruptor: its sound (SOUND or LEVEL on the screen), PITCH, CUTOFF | the same |
| KNOB1 to KNOB3 | the disruptor's own three values, the same for the five voices | each click to the next of the value's places |
| KNOB4 | how much of this disruptor the selected voice takes: 0 (none, at power-on) to 127 | each click to the next of the value's places |

| Disruptor | KNOB1 | KNOB2 | KNOB3 |
|---|---|---|---|
| NOISE | RATE: a new value 0.7 times a second to every frame (44 kHz), 8 steps for twice as often; at power-on: every frame | BITS: 1 to 12; at power-on: 12 | DUST: values left out, 0 (none, at power-on) to 127 (nearly all); the screen: 0 to 99 % |
| CHOP | RATE: 0.26 to 392 pulses a second, 12 steps for twice as fast; at power-on: 6 a second | WIDTH: the part of each cycle the pulse is open, 1 % to 100 %; at power-on: 50 % | SKIP: pulses left out at random, 0 (none, at power-on) to 127 (nearly all); the screen: 0 to 99 % |
| RING | FREQ: 8.2 Hz to 12.5 kHz, a semitone a click; at power-on: 220 Hz | FOLD: 0 (a sine, at power-on) to 127 (four times its height, folded back at a full sample: harsh); the screen: X1.0 to X4.0 | DRIFT: its frequency wanders, 0 (not, at power-on) to 127 (an octave each way; a new place to go to five times a second); the screen: 0 to 12 ST |

The noise takes a new random value at its RATE and holds it until the next one. BITS is how many heights a value can
have: 12 bits is smooth, 1 bit is two heights only (a full sample up or down). DUST leaves values out, with silence in
their place: the higher it is, the more the noise is separate cracks. The pulse is 0 or a full sample; its edges take
half a millisecond, so that a cut has no click.

Where a voice takes a disruptor:

- Its sound. NOISE (SOUND on the screen): the noise is added at the start of the voice's chain, so the voice's filter
  and its feedback cable shape it. CHOP (LEVEL): after the voice's chain, the voice is cut while the pulse is closed;
  with the amount all open it is nearly silent there, with less it only gets quieter. RING (LEVEL): after the voice's
  chain, the voice's sound times the sine, a ring modulation: with the amount all open only the sum and the
  difference of the two frequencies are left, with less the voice's own sound stays with them. The voice must be on.
- PITCH: the disruptor bends the pitch of the voice's oscillators, frame by frame: with the amount
  all open, the noise and the sine take it from nearly nothing to nearly twice the frequency, and the pulse lifts it to
  nearly twice while it is open. Several disruptors bend it together.
- CUTOFF: the disruptor moves the cutoff of the voice's filters, up to 3 octaves (the noise and the sine each way, the
  pulse up). The cutoff takes its value one time a render call (172 times a second) and glides there: the noise's and
  the sine's first value of the call, the pulse's mean over the call. So a fast noise or sine gives a shake and a slow
  one gives steps or a sweep.

The screen shows OFF while no voice that is on takes any of the page's disruptor: it then does not run and takes no
processor time. The picture is the disruptor as its values make it (not to a scale of time; a pulse that SKIP leaves
out is a dim outline); over each voice's box, a bar for its amount and an arrow when it has some.

Code: `drone_noise`, `drone_chop`, `drone_ring` and `drone_dis_spec` in `app/drone.h`, `dis` and `dis_to` in
`drone_voice_controls_t` and `play_voice_t`; `panel_fx_key`, `panel_page_dis` and `panel_dis_spec` in `app/panel.h`;
`dis_controls` in `app/main.c`; `view_dis` in `app/view.h`.

### The load, and the two cores (V0.42)

The load (the top line of the SEL page, and the thin line at the bottom of every page) is the longest render of the last quarter second, as a part of the time of
one audio block (256 frames, 5.8 ms). Since V0.42 (Kevin, 2026-12-17: "reduce all voices processing load by half without changing the sound") the render is on the
FM-1's two cores, to the same samples as on one. Its first part (the bank, the envelopes, the kick's sequencer, the duck, the disruptors) is the first core's; then the
voices and the kick are in two sides, one on each core at the same time (`drone_play_side` in `app/drone.h`; the heaviest voice first onto the side with less, by
each one's time in the block before; the BOW and the voice it takes on one side); then the delay, the reverb, the DJ filter and the compressor are the first core's
again. The first core runs the engine from RAM (`app/audio.c`), the second from the flash (`side_one` in `app/main.c`): the two must not run the same code in RAM at
the same time. If the second core does not start or fails (felucca-bsp's `fm1_cpu1.h`, with its fallback), the first core renders the two sides, until power-off.
The serial port's status line has `core2=` (three digits: it runs, why it does not, the render uses it), `lost=` (the jobs that failed) and `sides=` (each side's
ticks in the last block); `K` puts the render on one core, or again on two, and `c` prints the last crash's record.

### The SEL page: the tempo and the global scale

The SEL button (button 3), pressed, opens the page, and pressed again it goes back to the page before (`panel_sel_key`; its light blinks while the page is open). Until V0.40, SEL held showed the version and the processor's load over any page: the page shows them now (SEL, the version and the load in the top line; the load is also the thin line at the bottom, as on every page).

| Control | Value |
|---|---|
| KNOB1 (encoder 2) | TEMPO: the clock's tempo, 10 to 300 BPM, 60 at power-on, 1 BPM a click up to 8 turned fast (the same steps as PRESETS had on the bank's page); with OCT- held, to the next 10. The screen: a dial, and "TEMPO 120 BPM" on the value line. With the LFO key held: the amount of the chosen LFO on the tempo, -100 to 100 (100 at full output is twice the tempo), 5 a click, with OCT- to the next of -100, -50, 0, 50, 100; the value line says "TEMPO +40" |
| KNOB2 (encoder 3) | ROOT: the global scale's first note, C, C#, D, D#, E, F, F#, G, G#, A, A#, B, one a click, stopping at the ends; C at power-on. No LFO |
| KNOB3 (encoder 4) | SCALE: OFF, MAJOR, HARM MIN (harmonic minor), MELO MIN (melodic minor, the way up), one a click; MAJOR at power-on. OFF (after V0.40): there is no key, every note's name is white, the screen says SCALE OFF in the key's place, and ROOT and MODE keep their values and do nothing. Saved as 3, after the three scales (`DRONE_SCALE_OFF`; its place on the knob is `panel_scale_place`). No LFO |
| KNOB4 (encoder 5) | MODE: 1 to 7, the step of the scale that the way up from the ROOT starts at (ROOT C, MAJOR, MODE 2: C dorian); 1 at power-on. On MAJOR the screen shows its name: IONIAN, DORIAN, PHRYGIAN, LYDIAN, MIXOLYD, AEOLIAN, LOCRIAN; on the two others "MODE 3". No LFO |
| SELECT, ALGORITHM, PRESETS | nothing (their clicks are dropped). With the LFO key held, SELECT chooses the source LFO, 1 to 12; with the ENV key held, the source envelope, ENV 1 to 12 |
| LFO key | pressed and let go: the bank's page, and from there the LFO key goes back to the SEL page; held: the amount onto the tempo, as above. The screen's top line is then the path, "LFO 4 > TEMPO" (after a click of SELECT the LFO's wave too: see "The preview" below), and the row of the twelve LFOs is at the bottom with the source in the turquoise frame. The ENV key held: the same with an envelope, "ENV 7 > TEMPO", and the row of the twelve envelopes (layout 28: the tempo has three cables, LFOs and envelopes mixed) |

ROOT, SCALE and MODE are `drone_controls_t`'s `key` (`drone_key_t`): on the play page the FREQ's note name is white when the note is in this key and lilac when it is not (`view_pitch_in_key` in `app/view.h`); the engine's TUNE (`drone_tune_intervals` in `app/drone.h`) has its chords in it, but no knob holds TUNE. They are saved with SAVE (store layout 9 on). The screen draws the three lists as names where a dial would be (they are lists, as the STYLE is), each with the knob's name under it; the one turned last is white, and the value line says "ROOT G", "SCALE HARM MIN" or "MODE DORIAN". The marks under the TEMPO dial are the LFOs that have an amount on the tempo.

### The kick's sound (OP6)

The kick (`app/kick.h`) is the Kick Craft page's kick (its three parts, CLICK, BODY and TEXTURE, in whole numbers) without the page's RUMBLE and without the page's two low cuts: the three 30 Hz high-passes that the page puts on the body and on the click (its HPF switch, ON in the page's preset). With them out the kick has more sub-bass: 9 dB more at 20 to 40 Hz, 18 dB more under 20 Hz and 3 dB more at 40 to 80 Hz (measured on one hit), and it takes less of the processor: the kick went from 18.5 % to 16.3 % on Kevin's patch. The cuts were taken out on 2026-12-03 because of the load and because Kevin kept the sound on his FM-1 (the test build with them out; "keep them out"). `tests/kick_test.c` still measures the kick against the page, with the page's HPF OFF (`tools/kick_golden.js`); `tools/kick_values.js` does not read the preset's HPF. A new hit stops the old kick at once and its last value fades out in 2 ms, so that a long GATE does not click. The kick's page has nine knobs on three layers, in the order of the `DRONE_KICK_` enum (a knob is the layer times four and the encoder: `panel_kick_knob`, no table; the third layer's last three places hold none, and `panel_kick_knob` gives -1 there), and all nine take the bank's LFOs with the LFO key held, and the envelopes with the ENV key held, three cables a knob (layout 28). Layer 1: CLICK, BODY, TEXTURE (their MOD LEVELs, "BODY 50%") and DRIVE ("DRIVE 40%"). Layer 2: HP, LP, HPQ, LPQ. HP is a high-pass of the DJ filter's law (`KNOB1`, 0 to 127: 0 is off, else its cut is 20 Hz * 1000^(value / 127), up to 20 kHz; the screen says it in Hz, "HP 120 HZ", or "HP OFF"); LP is its low-pass by the same law, turned the other way (`KNOB2`, 0 to 127: 127 is open, "LP OFF", else its cut is 20 Hz * 1000^(value / 127), "LP 8 KHZ"; power-on 127); both turn as any play knob, with no rest in the middle and no padlock. HPQ and LPQ are the two resonances, the DJ filter's laws ("HPQ 3DB", "LPQ 3DB"). Layer 3 (white key 3; Kevin, 2026-12-21, his D2: "Third layer, white key 3"): TAIL on `KNOB1` (0 to 100 steps of 2 %, 4 steps a click, 100 % at power-on, `OCT-` snaps it to 0, 50 and 100; the screen says "TAIL 100%"). It is how much of a hit's gate lengthens the DECAY of the kick's body (Kevin: "use a decay from the trigger, but make it longer if the gate is longer, so the kick doesn't sound sustained"): `drone_kick_tail` gives the frames, gate x TAIL, in 32 bits (the gate's top 24 bits and its low byte are multiplied apart; a gate is up to 8.5 million frames), and `kick_longer` (`app/kick.h`) makes the next hit's body DECAY so many frames longer: the fall is slower, so that it is over that much later, and the voice lives three times those frames longer, so the body is silent by its end. At 0 the kick is the plain kick, to the sample, with any GATE; at 100 % the DECAY is longer by the whole gate. TAIL is read at the hit, with its cables as they are in that call, and kept for that note; a cable that moves it in a note changes the next hit. A hit by hand takes TAIL's part of GATE's own length. The gate (`call->kick_hold_frames`, the sequencer's hold, the envelopes' GATE OPEN) is not changed by TAIL. The empty places' clicks are taken and dropped and do not change the knob turned last; the value line is empty when that knob is one of them. The picture of layer 3 is the kick's scene again (`view_kick_curve` is layer 2 alone). The engine takes less of LPQ near LP's open end (`drone_kick_lpq`: none at 127, all of it from 24 steps below); the curve shows what is heard, the value line the knob's own LPQ. The picture of layer 2 is the curve of both cuts (`view_kick_cuts` gives the DJ filter's cut places: the high-pass HP * 256, the low-pass (127 - LP) * 256). The saved record keeps its eight places for the kick's knobs and amounts (store layout 19, the same bytes as 18 and 17), a knob each, and TAIL apart in layout 31 (`kick_tail`, its value XOR its start, 50, so 0 is the start, and `kick_tail_mod`, its three cables, the last bytes of the values: a record of layout 30 or older loads with TAIL 100 % and no cable, `store_values_first`; `store_kick_load` holds it within its top; a firmware of layout 30 does not read a layout 31 save): CLICK, BODY and TEXTURE on 0 to 2, LP on 3 (the place the RUMBLE had), HP on 4 (the FILTER's), LPQ on 5, HPQ on 6, DRIVE on 7. A record of layout 18 had 0 on places 3 and 5: it loads with LP 127 (open), LPQ 0 and no LFO on either. A record of layout 12 to 17 has its FILTER (0 to 128, the middle 64) on place 4, the rumble on 3, LPQ on 5 and HPQ on 6: FILTER right of its middle gives HP twice the turn from the middle, at most 127, and LP open; left of it, LP is 127 less twice the turn (0 at least) and HP is 0; in the middle, HP 0 and LP open. The FILTER's LFO amounts, doubled and held within -100 and 100 (the knob had half the travel for each cut), go to the cut that its value is on: HP's right of the middle, LP's left of it, both in the middle (each takes its own side of the LFO, as the one knob did); the other cut has none. HPQ and LPQ keep their values and amounts; the rumble's value and amounts are dropped. A record of before layout 12 has the kick at its start (`store_kick_from_18`, `store_kick_from_filter`, `store_kick_at_start`, `store_kick_load` in `app/store.h`).

### The kick's sequencer (the SEQ button)

The SEQ button (button 11, assumed: not confirmed on an FM-1) opens the page, and pressed again it goes back to the page before (`panel_seq_key`; its light blinks while the page is open). HOME, GLO, FX, SEL and the LFO key leave it as from any page; OP1 to OP5 select the voice and open the play page, OP6 opens the kick's page; OCT- with an OP key mutes, as on every page. No step is set by hand: twelve knobs on three layers make a loop of 1 to 64 steps (Kevin, 2026-12-20: "Limit seq length at 64"; a saved value above 64 plays as 64) (`app/kickseq.h`, the law in `app/seqlaw.h`), which runs on the bank's clock (the tempo of the SEL page), so PLAY starts it on its first step, with a hit at the first frame when that step has one. The engine hits the kick at the frame where its clock goes over a hit's time (`drone_kick_hit` in `app/drone.h`), and the kick's body's DECAY is longer by TAIL's part of the hit's gate, cut by the next hit (`kick_longer` in `app/kick.h`, `drone_kick_tail` in `app/drone.h`; the body falls from the hit, never flat). The gate itself is the same at any TAIL. One hit a call (5.8 ms): hits closer than that fuse into one. A muted kick's hits still duck the voices. The page is the one Kevin approved on 2026-12-19 (his D5 "Approve" of the mapping, D6 "Remove them for now, KNOB4 of layer 2 stays free", D8 "F: curve over the hits"; `local/specs/seq_branches_mapping.md`, the mock-up `local/seq_mockups.png`, built from the real code in `local/seq_built.png`).

| Control | Layer 1, the trunk (white key 1) | Layer 2, the curve (white key 2) | Layer 3, the gate (white key 3) |
|---|---|---|---|
| KNOB1 (encoder 2) | STEPS: the loop's length, 1 to 64 (16 at power-on); with OCT- held, to the next multiple of 16 each click, 1, 16, 32, 48, 64 (`panel_seq_steps_snapped`; Kevin, 2026-12-20: "Shift (oct-) + step = increment by 16"). "STEPS 16" | CURVE: where the hits fall in the loop: LIN, evenly, in the middle (at power-on); above it EXP, the hits bunched at the start of the loop and spread toward its end; below it LOG, the other way. "CURVE LIN", "CURVE EXP 57%", "CURVE LOG 30%" | SHAPE: the gate curve, FLAT RISE HILL FALL DIP SINE SQUARE, and between two of them a share of the way. "SHAPE SINE" |
| KNOB2 (encoder 3) | HITS: 0 to 64 hits in the loop, held to the steps before the rests (0 at power-on for the kick: silent; 4 for a SEQ n). "HITS 8 OF 16" | GRID: the hits snap to a grid of OFF, 16, 24, 32, 48, 64, 96, 128, 192, 256, 384 or 512 points over the whole loop. "GRID OFF", "GRID 128" | CYCLES: the curve's turns: 1/4, 1/2, 3/4, 1, 3/2, 2, 3 or 4, a bar (PER BAR) or a loop (PER LOOP) long. "CYCLES 2 A BAR", "CYCLES 1/4 A LOOP" |
| KNOB3 (encoder 4) | ROT: the hits turned so many places, 0 to 127, taken modulo the steps before the rests. "ROT 3" | BRANCHES: 1 to 4 loops in a chain: loop 1 is the trunk, the others move some hits (the DICE says which and where). "BRANCHES 3" | GATE: each hit's gate, OFF, or from 1/64 step by octaves (14 places an octave) up to 8 steps; OFF is a trig only. "GATE OFF", "GATE 0.031 STEP", "GATE 1.49 STEPS" |
| KNOB4 (encoder 5) | REST: the last steps of the loop with no hit, 0 to 127, kept below STEPS. "REST 8" | PHASE: where the gate curve starts, 0 to 127 (1/128 of a turn), going round at both ends as an LFO's PHASE (Kevin, 2026-12-20). "PHASE 90" | DEPTH: how far the curve moves the gate, up to a gate times 4 ("DEPTH X4.0"; 0 is X1.0: the curve does nothing) |
| ALGORITHM (encoder 1) | LENGTH: a step's length, 1/4, 1/8, 1/8T, 1/16 (at power-on), 1/16T, 1/32 of a bar of four beats. "LENGTH 1/16" | LENGTH, as in layer 1 | LENGTH, as in layer 1 |
| OCT+ | nothing (its light is dark) | nothing (its light is dark) | PER: BAR or LOOP, as OCT+ switches a mixer channel's sends PRE or POST; the value line then says CYCLES ("CYCLES 1 A LOOP"). Its light is lit on this layer only (`panel_seq_oct_up`, `panel_seq_lights`) |
| PRESETS (encoder 6) | the DICE, 1 to 128: every choice the knobs leave to chance comes from it, so the same values always give the same loop (and the same branches); turned back, a pattern comes back. "DICE 12" | the same | the same |
| SELECT (encoder 0) | the sequencer the page is of: KICK, SEQ 1, SEQ 2 .. SEQ 12 (thirteen stops, one a click, it stops at both ends; the page opens on the one that was open last); with the LFO key held or latched, the LFO; with the ENV key held, the envelope | the same | the same |
| LFO key held or latched | SELECT chooses the bank's LFO, and KNOB1 to KNOB4 are its amounts onto what they hold, -100 to 100 (each knob's whole range each way, kept within its ends), "HITS +40"; ALGORITHM, OCT+ and PRESETS take none, and nothing else moves | the same | the same |
| ENV key held | the same with an envelope: its cables onto what the knobs hold, three at most a knob ("HITS 3 MAX" at a fourth); the top line says "ENV 3", the row of the twelve envelopes in the branches' place | the same | the same |

STEPS, HITS, ROT, REST, GRID, BRANCHES, CYCLES, LENGTH, PER and the DICE go one a click and stop at their ends (`panel_seq_clicked`); STEPS with OCT- held goes to the next multiple of 16; CURVE, SHAPE, GATE and DEPTH turn as a play knob does, and with OCT- held they snap. EDIT does nothing there. White keys 1 to 3 choose the layer (lit; the one in hand blinks); the other white keys hit the kick by hand, as on its page (on SEQ 1 to SEQ 12 too). A value that a click would put out of its range stays at its end ("STEPS" is 1 at least). Gone from before layout 30: BREAK, ROLL, VARY, EVERY, PROB, JITTER, SWING, SHIFT (ROT took its place) and SPREAD; "We'll come back to the other parameters afterward" (Kevin, 2026-12-18).

The screen (`view_seq` in `app/view.h`): OP6 in the white box, SEQ, the DICE ("#12") in lilac, and at the right LENGTH ("1/16"; on layer 3 with PER, "1/16 LOOP" or "1/16 BAR": small letters, white, where there is no room for the big ones). The picture is the box, the loop that plays now with the values as the engine has them (the LFOs' amounts in) and its branch: no outline; 16 steps a row of 14 pixels; always 4 rows, whatever STEPS: a row is 15 pixels (a loop of 16 steps fills the first row, 32 the first two, 64 all four; the rows past the loop stay night, with no dash, no bar and no curve; Kevin, 2026-12-20: "make the seq height always the same", his D8 "B: four rows"). Under each step a dash at the row's foot (2 pixels high, at 11 of the row's 13), a 2 pixel dot for a rest (the steps past the hits' zone), and the step now white. Each hit a bar from its exact time (not on the step's place when CURVE or the DICE moved it), as wide as its gate as it plays (`seqlaw_gate`, 14 pixels a step less 1, cut 1 pixel before the next hit, the last one at the loop's end over the rests, going on at the next row; GATE OFF or a gate under 2 pixels: 2 pixels; Kevin, 2026-12-20: "the width of the gate icon should reflect the reality"), 10 pixels tall, stopping 1 pixel above the dashes, the bar of the step now white. On layers 2 and 3 the gate curve over the bars in turquoise (the colour of what modulates), a part on each row with the row's middle at its middle; it shows the shape and the turns, DEPTH moves it, and the length is on the value line; GATE OFF: no curve. Then four dials with the LFOs' marks and arcs, the value line (every text fits 224 pixels), and in the place over the voices' boxes the branches: BRANCHES 1 leaves it empty, else one cell a loop of the chain, the trunk white, the branches lilac, the loop now in a yellow frame. With the LFO key held: the top line as the kick's page has it (LFO 3, its wave's name, the preview), and the row of the twelve LFOs in the branches' place. In STOP the engine gives the first step and the values as the knobs are. The values and their amounts are saved (store layout 30).

On the USB serial port `Q<n><hh>` sets value n of the kick's sequencer (0 STEPS to E the DICE) to hh, 00 to 7F; `W<s><n><hh>` sets value n of sequencer s (0 the kick's, 1 to C SEQ 1 to SEQ 12) to hh, 00 to FF kept in the range of its knob (STEPS and HITS at 64). The status line gives `seq=` (the kick's fifteen values) and `seqs=` (SEQ 1 to SEQ 12's, 180 values), so that `local/load_test.py` can set all thirteen at the bench's worst case and put them back.

**SEQ 1 to SEQ 12 (layout 29; Kevin, 2026-12-18: his D4, "Copies of the kick SEQ x 12").** SELECT on this page goes KICK, SEQ 1 .. SEQ 12. SEQ n is a copy of the kick's sequencer: the same fifteen values, the same three layers and knobs, the same law (`kickseq_run`), run always on the bank's clock; it trigs no sound, only what takes it as its TRIGGER: an envelope's (the ENV page) or a bank LFO's (the LFO page, layer 5). KICK is the page described above. At power-on a SEQ has HITS 4 (a hit a beat at 1/16) and GATE 2 steps (the knob's place 99: half a beat: an envelope that takes it has a sustain); its other values are the kick's at power-on; each envelope's TRIGGER is the SEQ of its own number. Each of the twelve knobs takes three cables, with the LFO key or the ENV key held, as the kick's ("HITS 3 MAX" at a fourth); their LFOs and envelopes show as used on the rows. The screen, SEQ n: no OP6 box; "SEQ 4" in yellow, the DICE ("#12") in lilac, and at the right in small letters what takes SEQ n as its TRIGGER, the envelopes then the LFOs ("ENV 2 ENV 7 LFO 5"; what does not fit is "+3"), and under it LENGTH ("1/16"; on layer 3 "1/16 LOOP"); the picture, dials, value line and branches as the kick's. In the bottom boxes the yellow mark is under the voice selected, not the kick's. The SEQs' values and cables are saved (layout 29 on; their meaning is layout 30's); the picture comes from the engine when asked (`drone_seqs_view_t`).

### The VCA (layout 25; Kevin's D26 and D27, 2026-12-07)

Each voice, OP1 to OP5, has a VCA after its HOWL and before its mute's fade, its DUCK, its pan and its two sends (`drone_vca` in `app/drone.h`, in `drone_out` and `drone_out_howled`): the delay, the reverb and a PRE send take it as the mix does, the DUCK pulls the sound it gives, and a BOW that takes the voice as its SOURCE hears the voice without it (`sent` is before the HOWL). Its gain is its level (KNOB4 of the play page's white key 10, on every voice, the key's one knob; white key 7 until 2026-12-08) and the bank's LFOs and the envelopes by amounts, each -100 to 100, held within 0 and 100 % (Kevin's rule for every LFO: "-100% 0 +100% * applied amount% + knob", never past the knob's ends): an LFO adds its output (-1 to 1) times its amount, an envelope its level (0 to 1) times its amount. A straight gain: the level and the LFOs glide over a render call (5.8 ms), and each envelope comes in every 32 frames (0.73 ms), so a knob or an amount that jumps makes no click and a short attack is a slope, not a step. At 100 % with no amount the voice's samples are as with no VCA, to the bit. To gate a voice by an envelope: its VCA at 0 %, the envelope's amount at +100 (at +30 it only pumps it).

| Control, play page, white key 10 | Alone | With OCT- held (snap) |
|---|---|---|
| KNOB4 | the VCA's level, 0 to 100 % | to 0, 50 or 100 % |
| LFO key held + KNOB4 | the chosen LFO's amount onto the VCA, -100 to 100 ("VCA +38"); SELECT chooses the LFO. Its marks and its turquoise range are on the VCA's dial | to the next of -100, -50, 0, 50, 100 |
| ENV key held + KNOB4 | the chosen envelope's amount onto the VCA, -100 to 100 ("VCA +38"); SELECT chooses the envelope (ENV 1 to 12). The VCA takes three cables at most, LFOs and envelopes mixed (layout 28; "VCA 3 MAX" at a fourth). The top line says "ENV 3" in turquoise, the dial has in turquoise the range that envelope moves the VCA over and its twelve marks are the envelopes', and the row of the twelve envelopes is over the voices' boxes, the chosen one in a turquoise frame. A turn while ENV is down: its release opens no page | the same snap |

The VCA's level and its three cables are the voice's, whatever its style: a change of style, RANDOM VOICE, RANDOM LFO and SET VOICE keep them; RESET LFO takes the LFOs' cables away (the envelopes' stay). SAVE keeps them (layout 25; three cables from layout 28). Code: `vca_less` and `vca_mod` in `play_voice_t` (`app/style.h`) and `drone_voice_controls_t` (`app/drone.h`); `PANEL_PLAY_VCA` in `app/panel.h`; `cable_controls` in `app/main.c`; `view_vca_dial` in `app/view.h`.

### The LFO bank (V0.32; the shapes, the steps and the loops V0.33)

Twelve LFOs for the whole instrument (`drone_bank_t` in `app/drone.h`), apart from the LFOs inside each style, and a
clock: a tempo, 10 to 300 BPM, 60 at power-on. A bank LFO is free, at its own RATE, or synced: locked to the clock by a
ratio. The bank runs all the time, also with every voice off. From V0.33 an LFO is a SHAPE with a WIDTH, steps that
play or not, and a loop.

A short press of the LFO key (pressed and let go with no knob turned while it is down) opens
the bank's page from any page; on the bank's page it goes back to the page that was open before. Its light is on in
the bank's page. GLO and FX there open their pages as from the play page.

| Control | Alone | With OCT- held (snap) |
|---|---|---|
| White keys 1 to 5, the five leftmost (keys 0, 2, 4, 6, 7; until V0.36: white keys 13 to 16; the fifth since layout 29) | the layer in hand, the set the four right knobs hold: layer 1 (WAVE), layer 2 (STEPS), layer 3 (LOOP), layer 4 (`PANEL_BANK_MORE` in the code) and layer 5 (`PANEL_BANK_TRIG`: the TRIGGER). The screen shows no name for them (V0.37; until V0.36 the top line had WAVE, STEPS, LOOP and "+"): at the left of the dials there is a small square for each layer, layer 1 at the top, and the layer in hand's is yellow (`view_layers` in `app/view.h`). The five are lit; the one in hand blinks | the same |
| SELECT | the LFO shown, 1 to 12; it stops at the ends | the same |
| ALGORITHM | SHAPE: GATE, RATCHET 2, RATCHET 4, SOFT GATE, TRIANGLE, TRAPEZOID, SINE, HUMP, EXP, SOFT EXP, LOG, SOFT LOG, RANDOM, SOFT RANDOM. A new shape sets the RANGE that fits it. In layer 4: the RANGE, BOTH (up and down from the value) or UP (up only) | the same |
| OCT+ | SYNC on or off | the same |
| PRESETS | nothing (it was the tempo, now KNOB1 of the SEL page) | nothing |
| OP1 to OP5 keys | as on the play page | the same |
| LFO key | pressed and let go: back to the page before; held: the amounts onto this LFO (below) | the same |

The four right knobs, by layer:

| Set | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
|---|---|---|---|---|
| WAVE | free: RATE, one cycle in 62.6 s to 24.5 cycles a second (2 a click). Synced: the RATIO, one of 26 (V0.40; 12 before): one cycle in 32, 24, 16, 12, 8, 7, 5, 4, 3, 2 beats; 2 cycles in 3 beats, 5 in 7, 3 in 4; 1 beat; 4 in 3, 7 in 5, 3 in 2; then 2, 3, 4, 5, 6, 7, 8, 12, 16 cycles a beat. The screen says "4 BEATS", "2 IN 3 BEATS", "X5" | WIDTH, 0 to 100 %: the shape's own | LEVEL, 0 to 100 %: how far it goes; all its amounts share it | OFFSET, -100 to +100 %: a fixed height that is added |
| STEPS | PROB, 0 to 100 %: how often a step plays | STEPS, OFF or 1 to 16: the Euclidean pattern's length | TRIGS, 1 to 16: how many of the steps play, as far from each other as possible | SHIFT, 0 to 15: turns the pattern |
| LOOP | LOOP, OFF or 1 to 32: the beats (a free LFO: the cycles) before it starts again | NAP, OFF or 1 to 8: the loops it sleeps | WAKE, 1 to 8: the loops it plays before it sleeps | L SHIFT, 0 to 8: moves the start of the wake and the nap |
| Layer 4 | PHASE: where the LFO is in its cycle, 2.8 degrees a step; it goes round. A synced LFO: its place against the clock | SLEW: 0 none; 127: a full swing takes a whole cycle; the screen: the part of a cycle a full swing takes, 0 to 100 % | PAD, 0 to 8: empty steps at the pattern's end | RAND, 0 to 8: random trigs in the empty steps |
| Layer 5 (white key 5) | TRIGGER: what starts its cycle again, one of 26 stops: OFF, LFO 1 to LFO 12, SEQ 1 to SEQ 12, KICK (the kick's sequencer); one stop a click, no snap ("TRIGGER SEQ 4"; TRGR under the dial) | THRESH, -100 to +100 % of a full output, 5 a click ("THRESH +40%"; THRS): where an LFO as the TRIGGER trigs it | SLOPE, RISE or FALL ("SLOPE RISE"; SLP): going up past THRESH, or down | nothing (an empty place) |

What WIDTH does: GATE and SOFT GATE, the part of the step it is up (0 always down, 100 always up); RATCHET 2 and
RATCHET 4, how many of its 4 or 8 places have a pulse; TRIANGLE, SINE and HUMP, where the top is (TRIANGLE: 0 a ramp
down, 50 a triangle, 100 a ramp up); TRAPEZOID, the length of its flat top; EXP and LOG (and their SOFT forms, with a
short rise), the time of the fall; RANDOM, how far a new height can be from the middle; SOFT RANDOM, how round its
hills are. The range a shape starts with: BOTH for GATE, SOFT GATE, TRIANGLE, TRAPEZOID, SINE, RANDOM and SOFT
RANDOM; UP for the others.

**The TRIGGER (layer 5; Kevin, 2026-12-18: "Each LFO will accept, and each envelope will accept, a trigger parameter that can be an LFO or a sequencer"; his D2: "Restart its cycle at PHASE and keep running").** An LFO's TRIGGER is one of OFF (the LFO runs as it always did), an LFO, a SEQ (SEQ 1 to SEQ 12, below) or the kick's sequencer. At each trig the LFO's cycle starts again at its PHASE and goes on at its rate (a synced LFO counts the clock from the trig, until the next one). A SEQ or the kick's sequencer trigs at each of its hits. An LFO as the source trigs where its output goes past THRESH, on its SLOPE (RISE: going up past it; FALL: going down), at the frame in the render call that a straight line between the output at the end of the call before and now gives; after a trig it must go back past THRESH by 2 % of a full output before it trigs again, so a RANDOM or a ratchet near THRESH trigs once. THRESH and SLOPE do nothing with another source: their dials and words are dim (`VIEW_DIM`, `panel_bank_dim`). The screen, layer 5: the wave as it runs again after each trig, a dim line and a white mark under it at each trig, the yellow mark standing in the picture (the picture stands still: the source from its start, a sequencer's first loop from column 30, an LFO's wave from its start); the value line, "TRIGGER SEQ 4", with the shape's name at its right; the row of the twelve LFOs at the bottom. With the TRIGGER OFF the picture is the wave as it comes, as in the other layers. The values are saved (layout 29).

One cycle of the shape is one step. A step plays when its cell of the pattern is a trig (or STEPS is OFF), its chance
is below PROB, and the LFO is not in a nap. A step that does not play keeps the height the last step that played had at its end,
for every shape, so the output does not jump (from V0.40; until V0.38 only RANDOM and SOFT RANDOM kept it, the others went to the OFFSET alone). Every random choice comes from the LFO's number and the step's number, so a loop plays the
same heights and the same steps each time round.

The screen: LFO and its number at the top, then WAVE, STEPS and LOOP with a line under the set in hand, FREE or SYNC
at the right and the tempo under it, with a small square that is lit in the first quarter of each beat. The wave: this
step and the next one, as the engine plays them, with a yellow mark where the LFO is now. Below it the name and the
value of the control turned last, with the shape's name in lilac; a dial for each right knob, with the yellow arc and
the lit dot when another LFO moves it. The bottom row, with WAVE: the twelve LFOs, each with a bar that follows
its output; the shown one has the yellow frame, the number is brighter when a voice has an amount of it, and a short
line is under a synced one. With STEPS: the pattern, a cell for each step (white: a trig; lilac: a random trig; a dot:
a pad; yellow frame: the step now). With LOOP: the loop with a mark for each beat and the place of the LFO, and under
it the loops awake (white) and asleep (a frame). The picture, the bars and the square follow the engine ten times a
second; the keys' lights at once.

**The amounts onto an LFO (V0.33).** Hold the LFO key on the bank's page (or the ENV key: an envelope is the source, "ENV 2 > LFO 5", and the row is the twelve envelopes'; three cables a knob from layout 28). SELECT chooses the source LFO (LFO 1 at
power-on; it stays between two holds). KNOB1 to KNOB4 are the source's amounts, -100 to 100, as any knob (1 a click
notch by notch; with OCT-: to the next of -100, -50, 0, 50, 100), on the four values of the layer in hand, for the shown
LFO: RATE, WIDTH, LEVEL, OFFSET; PROB, STEPS, TRIGS, SHIFT; LOOP, NAP, WAKE, L SHIFT; and, from V0.37, layer 4's PHASE, SLEW, PAD, RAND (each its whole range at 100, kept in its knob's range: a PHASE that an LFO moves stops at its ends, it does not go round), and from layout 29 layer 5's TRIGGER, THRESH, SLOPE (its fourth place holds nothing, with the key held too; each takes three cables, "THRESH 3 MAX" at a fourth). PRESETS is the source's amount on the tempo (100: twice
or half). While the key is down the knobs do not change the LFO's own values. An amount on RATE does nothing on a
synced LFO. The top line shows the path (LFO 4 > LFO 1) and, after a click of SELECT, the source's wave (see "The preview" below), each dial has in turquoise the range the source alone moves its
value over, with the knob's line on the value, and the row of twelve has a turquoise frame on the source.

**The amounts.** Hold the LFO key on the play page. SELECT chooses the LFO (the same one the bank's page shows). Then (the ENV key held: the same knobs, the envelope the ENV page shows; three cables a knob, layout 28):

| Control, the LFO key held on the play page | Alone | With OCT- held (snap) |
|---|---|---|
| KNOB1 to KNOB4, layer 1, and ALGORITHM, every layer | the LFO's amount on the selected voice's TONE, SPEED, GRIT (KNOB4 holds nothing) and STYLE (on a designed voice: STYLE, and on each of its designed knobs, in every layer, one of the knob's three cables: see the designed voice) (on OP1 to OP4; on OP5, the BOW: PRESS, SPEED, POINT and no STYLE; the value line says PRESS +38; an LFO on PRESS that crosses 32 lands and lifts the bow): -100 to 100, as any knob (1 a click notch by notch, then 3, 5, 10, 20); 0 is none, below 0 the LFO upside down | to the next of -100, -50, 0, 50, 100 |
| KNOB1, KNOB3 and KNOB4, layer 2, and KNOB3 of white key 8 | the amounts on its FREQ (at 100, an octave each way) and, on white key 8, its GAIN (V0.37; at 100, 127 places each way, up to 0 dB or to the knob's place when that is higher, see the GAIN); on a BOW voice KNOB2 is the amount on its RING and KNOB4 the amount on its BOUNCE, on another voice KNOB2 and KNOB4 hold nothing. The rule: each value that KNOB1 to KNOB4 hold, in each layer, takes an LFO | the same snap |
| KNOB1 to KNOB4, white key 9 (the band) | the amounts on its HP, POSITION and LP (at 100, the knob's whole travel each way, no further than its ends) (V0.40); on a BOW voice KNOB3 of its white key 3 is the amount on its BRIGHT | the same snap |
| KNOB1 and KNOB2, layer 4 (a BOW voice) | the amounts on its STRUCTURE and its FEEDBACK (at 100, the knob's whole travel each way, no further than its ends); the value line says "STRUCT +38", "FEEDBACK +38" | the same snap |
| KNOB1 to KNOB4, layer 5 (a BOW voice) | the amounts on its COMB, COMB FREQ, CUTOFF and RESONANCE (at 100, the knob's whole travel each way, no further than its ends; V0.40); the value line says "COMB +38", "COMB FREQ +38", "CUTOFF +38", "RESONANCE +38" | the same snap |
| KNOB1 to KNOB4, layer 4 (a RUNG, METAL or FORM voice) | the amounts on its four (at 100, the knob's whole travel each way, no further than its ends); the value line says the style's name for each, "RATE +38", "SHAPE +38", "FORM +38" | the same snap |
| PRESETS | the amount on its FREQ, in all the layers | the same snap |
| ALGORITHM on a BOW voice (its SOURCE), OCT+ | nothing | nothing |

At 100 and the LFO at its top, TONE, GRIT and SPEED move as if their knob went its whole range, but never past the
knob's two ends (V0.37; until V0.36 an LFO took TONE and GRIT past them): the value is the knob's place, plus
each LFO's output times its amount, kept in the knob's range. The STYLE the whole list of the nine styles (no BOW): the voice takes the style nearest to where the LFOs have it, and stops at the
list's ends (`style_pushed`, `style_now`; OP5, the BOW, has no amount onto its STYLE). A new style is a new patch (other oscillators, another filter), so the change is a hard step; the top
line shows the style the voice sounds in now, and the value line the style ALGORITHM is on, when it is turned. The main loop makes the
change, from the bank as the engine gave it last (one render call, 5.8 ms, or a few). A
turn while the LFO key is down: its release opens no page. The top line shows LFO and its number in turquoise in the place
of the style, and its wave's name in lilac in the place of the frequency (at half the size when there is no room for it: SOFT RANDOM, and a name of 9 letters with LFO 10 to 12); each dial has in turquoise the range this LFO alone moves
its knob over, and the dot where it has it now, with the knob's line where the knob is; its mark under each dial is
turquoise; the value line is the knob's name and the amount (TONE +38); the row of the twelve LFOs is in the place of the
links, with a turquoise frame on the chosen one. Let go of the key: the page is as before.

**The preview.** With the LFO key held or latched, a click of SELECT shows the wave of the LFO it chose at the right of the
top line, in turquoise, until a second after the last click (`panel_lfo_preview` in `app/panel.h`, `view_preview` in
`app/view.h`). It does not move: it is the wave as the LFO's own knobs set it (no cable of another LFO), from its first step,
as PLAY starts it, with its PHASE. A faster LFO has narrower steps, as in the bank's picture. On the play page, the kick's
page and its sequencer's it is 96 pixels wide, in the place of the wave's name; on the bank's page and the SEL page, where the chosen LFO is the
source, it is 40 pixels wide, after the path. Let go of the key: it is gone at once.

LFO key held on the ENV page: the source LFO's amounts onto the shown envelope's values (see "The envelopes" below).

Code: `drone_bank_spec`, `drone_bank_shape`, `drone_bank_height` and `drone_bank_view_t` in `app/drone.h`; `bank_amount` in `play_voice_t`
and `style_patch` in `app/style.h`; `panel_lfo_key`, `panel_bank_holds`, `panel_bank_turned`, `panel_bank_apply`, `panel_tempo_turned`,
`panel_banked` and `panel_bank_lights` in `app/panel.h`; `bank_controls`, `amount_controls` and `bank_take` in
`app/main.c`; `view_bank` and `view_play` in `app/view.h`.
The tempo and the amounts onto it are on the SEL page now (`panel_sel_knob` and `panel_sel_apply` in `app/panel.h`, `sel_controls` in `app/main.c`).

### The envelopes (ENV; layout 25, Kevin's D27 and D28, 2026-12-07; their sequencer gone and a TRIGGER in its place, layout 29, 2026-12-18)

Twelve envelopes for the whole instrument, ENV 1 to 12 (`drone_env_run` in `app/drone.h`), on the bank's clock. Kevin, 2026-12-18: "I no longer want an integrated sequencer inside the envelopes. The envelopes will be triggered either by LFOs or by sequencers". An envelope is an ADSR with a curve on each stage, trigged by its TRIGGER: OFF (it trigs nothing; one that was running goes on to its end), a bank LFO (where its output goes past THRESH on its SLOPE, as for an LFO's TRIGGER: see the bank's page, layer 5), a SEQ (SEQ 1 to SEQ 12) or the kick's sequencer (at each of its hits). A trig starts the ATTACK from where the level is (a retrig makes no jump), then:

- ATTACK: from that level to the top, in the ATTACK's time (from 0 the whole time);
- DECAY: from the top to the SUSTAIN, in the DECAY's time;
- SUSTAIN: 0 to 100 % of the top, held while the gate is open;
- RELEASE: from where the level is to 0, in the RELEASE's time, when the gate lets go, but never before the ATTACK is at the top.

GATE (Kevin's D3, "choice from Open while the LFO stays past THRESH or trig"): OPEN, the gate stays open while the source holds it (an LFO: until it goes back past THRESH by 2 %; a SEQ or the kick's: its GATE, the same at any TAIL; a GATE of 0: a trig only); TRIG: a trig only, the ATTACK then at once the RELEASE.

CURVE (his D7, "both, can go from exp to log"): each of the ATTACK, DECAY and RELEASE has a curve, 0 to 127, a knob from LOG through LIN (64, a straight line: the envelope of before, to the sample) to EXP. EXP: the level follows an exponential of time, so a rising stage starts slow and ends fast, a falling one falls fast, then slowly; LOG is its mirror; the strongest (0 and 127) is e^6 over the stage (`drone_env_curve_q15`). A stage ends on its level on its frame with any curve and never goes back. The screen says it "LIN", "EXP 50%" or "LOG 30%" (the share of its way from LIN to its end).

A time is 1 ms to 10 s, 1 ms * 10000^(knob / 127), exponential across the knob (`drone_env_frames`). The output is 0 to 1. It goes on 32 frames at a time (0.73 ms) while a voice that sounds takes it (an amount onto its VCA), and a whole render call at a time when none does: its level at each call's end is the same, so the screen follows every envelope. STOP and PLAY start the bank again from its first step. At power-on each envelope's TRIGGER is the SEQ of its own number (ENV 1 SEQ 1 ..), GATE OPEN, ATTACK 12 ms, DECAY 0.2 s, SUSTAIN 60 %, RELEASE 0.3 s, every curve LIN, THRESH 0 %, SLOPE RISE: a trig a beat, held half a beat; no voice takes any. A save of layout 28 or older loads each envelope's old sequencer as the SEQ of its number, as close as the kick's law goes (`store_seq_of_env`: Kevin's ENV 1 became SEQ 1 at 1/32, STEPS 8, HITS 1, GATE 127) and its TRIGGER as that SEQ.

A short press of the ENV key (button 4, measured on an FM-1, 2026-12-07; until layout 25 it muted all the voices and the kick) opens the ENV page from any page; on it, it goes back to the page that was open before. Its light blinks on the ENV page.

| Control, ENV page | Alone | With OCT- held (snap) |
|---|---|---|
| White keys 1 to 3 | the layer in hand (lit, the one in hand blinks; a square at the left of the dials) | the same |
| SELECT | the envelope shown, ENV 1 to 12; it stops at the ends | the same |
| ALGORITHM, OCT+, PRESETS | nothing | nothing |
| LFO key | pressed and let go: the bank's page; held: the amounts onto this envelope (below) | the same |

| Layer | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
|---|---|---|---|---|
| 1 | ATTACK ("ATTACK 12 MS"; ATK under the dial) | DECAY ("DECAY 0.2 S"; DCY) | SUSTAIN, 0 to 100 % (SUS) | RELEASE (REL) |
| 2 | ATK CURVE ("ATK CURVE EXP 50%"; ACRV) | DCY CURVE (DCRV) | REL CURVE (RCRV) | nothing (an empty place) |
| 3 | TRIGGER, OFF, LFO 1 to 12, SEQ 1 to 12, KICK; one stop a click ("TRIGGER SEQ 4"; TRGR) | THRESH, -100 to +100 %, 5 a click ("THRESH +40%"; THRS) | SLOPE, RISE or FALL (SLP) | GATE, OPEN or TRIG |

A switch says its name, never a percentage. Each of the eleven values takes three cables (below). THRS and SLP are dim (`VIEW_DIM`, the dial and the word) when the TRIGGER the engine has is not an LFO: they do nothing then (`panel_env_dim`; with a key held the dial is the cable's, turquoise).

The screen (the approved mock-up `local/trig_mockups.png`; built: `local/trig_built.png`): ENV and its number in yellow, the TRIGGER ("SEQ 4", "LFO 3", "KICK", "OFF") at the right where SYNC or FREE was, the tempo under it with the beat's square. Layers 1 and 2: the shape of one trig from its start (the stages as the curves bend them, a column a step of the engine's own stages), a dim line at the trig, the SUSTAIN dashed, a lilac tick where the gate lets go (none for a trig only), the yellow mark where the envelope is now; in layer 2 each stage's curve named in small lilac letters, EXP, LIN or LOG. The gate in the picture is the source's: a SEQ's or the kick's GATE at the tempo, an LFO's until its wave goes back past THRESH, with no source an ATTACK and two DECAYs; the picture is as wide as it is long. Layer 3 with an LFO as the source: its wave in turquoise, THRESH a dashed lilac line ("+40%" at the top left), a white mark where it trigs, and below it the envelope in yellow from each trig, a lilac tick where the gate lets go. Layer 3 with a SEQ or the kick's sequencer: its hits as white ticks on a time line, a line for each step and a taller one every four, and the envelope below in yellow from each hit; both stand still, from the source's start. With no source (OFF) layer 3 shows the shape. Then the value line, a dial for each right knob with its twelve marks, and the row of the twelve envelopes, each with a bar that follows its level, the shown one in the yellow frame, a brighter number when a voice takes it.

**The amounts onto an envelope.** Hold the LFO key on the ENV page (or latch it), or the ENV key: an envelope is the source then ("ENV 1 > ENV 3", the row of the twelve envelopes with the source framed in turquoise and the shown one in yellow; an envelope onto its own knobs takes its level of the call before, so no loop runs away). SELECT chooses the source LFO; KNOB1 to KNOB4 are its amounts onto the values of the layer in hand, -100 to 100 (Kevin's rule: every knob takes an LFO), each value's whole range at 100, kept within its knob's ends (a layer's empty place holds none). The top line says "LFO 5 > ENV 3", the dials have in turquoise the source's range, and the row is the twelve LFOs with the source in a turquoise frame. They carry the LFOs' outputs of the same render call. ALGORITHM and OCT+ do nothing while the key is down.

SAVE keeps the twelve envelopes' eleven values and their cables, SEQ 1 to SEQ 12 and the LFOs' TRIGGERs (layout 29; the envelopes' values and amounts from layout 25, their three cables a knob from layout 28). Cost: they are timed as the BANK's part ENVS in the status line's `part=` (after LFOS: the field has twelve parts now, 72 digits). Code: `drone_env_spec`, `drone_env_advance`, `drone_env_run` and `drone_env_view_t` in `app/drone.h`; `panel_env_key`, `panel_env_holds` and `panel_env_apply` in `app/panel.h`; `env_controls` and `bank_take` in `app/main.c`; `view_env`, `view_env_levels` and `view_trigger_take` in `app/view.h`.

### A knob's turn in the code

One rule for every knob that holds a value: `panel_knob_steps` in `app/panel.h` (the steps for the clicks, by the
time each click took) and `knob_turned` in `app/main.c` (the value after them, or after a snap: `param_snapped` in
`app/params.h`). It took the place of V0.25's velocity (`panel_velocity`). FREQ has its own steps (V0.31:
`panel_freq_steps`).

### The patch's pages (no key opens them from V0.20; they wait for the EDIT key)

A voice is a patch (from V0.11): a chain of blocks. OCT- is the
shift key (from V0.12), and a patch's pages (PATCH, LFO 1, LFO 2, LFO 3, FEEDBACK from V0.14) use the controls this
way (the REVERB page moved to the end of the chain in V0.19, see below):

| Control | Alone | With OCT- held (snap) | With the LFO key held |
|---|---|---|---|
| SELECT (encoder 0) | the cursor along the chain: each block, the empty place, OUT | the block for the cursor's place: none (take it away), VCO, VCF, VCA, FX; applied when OCT- is let go | none |
| PRESETS (encoder 6) | none | the block one place left or right | none |
| ALGORITHM (encoder 1) | the block's kind: the VCO's wave, the VCF's filter. On an LFO page: the LFO's wave | the same | none |
| KNOB1 (encoder 2) | VCO: PITCH. VCF: CUTOFF. VCA: LEVEL. FX: MIX. OUT: LEVEL. On an LFO page: SPEED | VCO: FINE. The others: the same value in the smallest steps | the amount of the LFO's cable to that value, 5 a click (with OCT-: 1) |
| KNOB2 (encoder 3) | VCF: RESONANCE. FX: DECAY. OUT: FADE | the same value in the smallest steps | the cable to that value (not to FADE) |
| KNOB3 (encoder 4) | FX: TONE. OUT: SEND | the same value in the smallest steps | the cable to SEND |
| KNOB4 (encoder 5) | none | none | none |
| OCT+ | the VCO under the cursor an octave up | an octave down | the same |
| LFO key | none from V0.32 (it opens the bank's page) | the same | - |
| SEL | pressed: the SEL page, and back to the page before (before, held: the version and the load) | the same | the same |

On an LFO page (V0.14): KNOB1 is the SPEED and KNOB2 the DEPTH, which all the LFO's cables share. With the LFO key held
there, KNOB1 and KNOB2 are the cables from this LFO to the speed and the depth of the first other LFO, KNOB3 and KNOB4
to the second other LFO (from LFO 2: LFO 1, then LFO 3).

On the FEEDBACK page (V0.14, the time from V0.15, the names and the cable over the row from V0.18): KNOB1 is OUTPUT, the place of the block the sound is taken
after, KNOB2 is INPUT, the place of the block it goes back in before (arrows on the cable show the direction), KNOB3 the LEVEL (0: none, 64: as loud as it came, 127: twice),
KNOB4 the TIME, 0.36 to 6.14 ms: 4 frames a click (0.09 ms), 1 frame with OCT- (0.02 ms). With the LFO key held, KNOB3 is
the cable from the LFO to the level. (Its scope is gone with the play page's.)

The FX block (V0.16) is a small reverb of the voice's own, in the chain: four short delay lines, one sound and not left
and right. The first FX block of a patch has it, another FX block lets the sound through (its name shows NO REVERB).
It does not touch the reverb at the end of the chain: that one is always the shared one, and the voices' sends always
go into it. The voice's reverb starts from rest when its block is new or the voice stops. An LFO's cable can move the
MIX.

The LFO whose cables the knobs turn is the one of the open LFO page, or of the LFO page that was open last (LFO 1 at
power-on).

### The end of the chain: EOC (V0.19)

The GLO button goes from the play page to the end of the chain, on the module open last (the mixer the first time);
its light blinks there. GLO again goes back to the play page. The screen shows EOC in the place of OP1, and the path as
a row (V0.38): the mixer (MIX), then the duck (DUCK, V0.40), which pulls the voices down as they leave the mixer; the mixer's sends go into the delay (DLY), the delay into the reverb (REV); the mixer's dry
sound (DRY) joins them before the DJ filter (FILT, V0.40), then the compressor (COMP), then OUT. SELECT moves the cursor
over six stops: MIX (with no channel: see the mixer above), DUCK, DLY, REV, FILT, COMP; it stops at the ends. KNOB1 to KNOB4 are the open effect's values;
an OP key, OP6 too, opens the mixer on its channel; with OCT- held they snap to their places (`knob_turned` in `app/main.c`), the FILTER's first knob apart (it is free, see below). The LFO key does nothing there.

| Effect | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
|---|---|---|---|---|
| DUCK (V0.40) | ATK, the way down: 1 ms to 100 ms (5 ms at power-on) | HLD, the hold at the bottom: 0 to 508 ms (40 ms) | REL, the way back up: 20 ms to 2 s, the compressor's times (204 ms) | DEP, the depth: how much of each voice's own DUCK a hit takes, 0 to 100 % (100 %) |
| DELAY | TIME, 1 ms to 0.99 s (small steps at the short end; a new time bends the echoes, as a tape) | RPT, the repeats: 0 one echo, 127 they go on; the screen: what goes back in, 0 to 102 % | LP, the echoes' highs (TONE): the cut of a low-pass, 938 Hz to 34 kHz, then OPEN | LVL, the echoes heard and into the reverb; 0 at power-on: no delay; the screen: dB below the top, OFF at 0 |
| REVERB | none from V0.24 (a voice's sends are the mixer's) | the DECAY's time | LP, the tail's highs (TONE): the cut, as the delay's | RET, the return, in dB below the top, OFF at 0 |
| FILTER (V0.40) | the filter, one knob for a low-pass and a high-pass, 0 to 128: 64, the middle, is OFF (at power-on); below it the low-pass (LP) from 20 kHz down, above it the high-pass (HP) from 20 Hz up. It stops at its limits: LP at 100 Hz (15), HP at 4 kHz (113). Every click is 4 steps, however fast the knob turns (`PANEL_DJ_CLICK`): 12 clicks, about half a turn, from the middle to a limit. The cut glides to its new place (most of the way in 50 ms, `drone_dj` in `app/drone.h`), so a sweep is smooth. It always stops in the middle, and stays there until the knob has been still for half a second (`PANEL_DJ_REST_MS`); the next turn leaves. While it holds, a small padlock (9 x 11 pixels, white) is beside the name FILTER (`panel_dj_locked` in `app/panel.h` says it; `view_dj_lock` in `app/view.h` draws it, and only it, when it comes or goes); it is not there with OCT- held. With OCT- held it does not snap and is free: it goes past the limits, to 20 Hz and 20 kHz, and through the middle with no stop and no rest (`panel_dj_filter_turned` in `app/panel.h`). The screen says the side and the cut in Hz | LPQ, the low-pass's resonance, 0 to 127; the screen says its peak's height at the cut, -3 dB (none) to 22 dB | HPQ, the high-pass's, the same | none |
| COMP | THR, the threshold in dB below a full sample, 0 to -47 | the ratio, 1.0 TO 1 (nothing, at power-on) to LIMIT | the release: 20 ms to 2 s for 20 dB | GAIN, 0 to 24 dB louder |

The duck (V0.40): each hit of the kick, by its sequencer, by hand or by the serial port's `H`, pulls the voices OP1 to OP5 down
for a moment, each by its own DUCK (the mixer, above) times DEP. The level goes down in a straight line in dB over ATK,
stays for HLD, and comes back up over REL; a hit during a duck goes on from where the level is. It pulls down what the
voice gives to the mix and to its two sends, PRE or POST, as a mute does, so the echoes and the reverb duck with it; what
a BOW that takes the voice as its SOURCE hears of it does not change, and the kick is never pulled. A muted kick still ducks the voices (Kevin's
choice): the pump with no kick heard. With every DUCK OFF, or DEP at 0, the sound is the same to the sample as with no
duck, and it takes none of the processor. The page's picture is the level around one hit, from the four values, with a
mark at the hit. Code: `drone_kick_hit`, `drone_duck_run`, `drone_duck_places_q8` and `drone_ducked` in `app/drone.h`
(one value of the envelope a call; the channel's glides make the way), `drone_duck_spec`; `view_eoc` in `app/view.h`. The serial port's `V<hh>` (a test command that changes nothing) gives part hh of the instrument's values, 256 bytes in hex, as SAVE would keep them now (`store_values_t`). The serial port's `D<n><hh>` (a test command) sets a voice's DUCK (n 1 to 5) or the DEPTH (n 0) to hh, 00 to 7F, as the knobs do; the status line's `duck=<DEPTH>:<OP1>..<OP5>` says them (two hex digits each). The serial port's `P` (a test command, whole at once) is one press of PLAY/STOP; the status line's `stop=1` (STOP) or `stop=0` (PLAY) says which. The serial port's `Q<n><hh>` (a test command) sets the kick's sequencer's value n (one hex digit, 0 HITS to E the DICE, in `kickseq.h`'s order) to hh, 00 to 7F, kept in its range (STEPS 1 or more); the status line's `seq=`, just before its last text, says the fifteen values (two hex digits each). The status line's `stage=` (60 hex digits, just before `seq=`) says where the time of a render goes: for BANK (the bank, the kick's hit, the duck, the disruptors), OP1 to OP5, KICK, DELAY, REVERB and END (the mix, the DJ filter, the compressor), in this order, three digits of the mean and three of the peak of the last quarter second, in tenths of a percent of the time of one half of the audio's buffer (a value above 0xFFF is 0xFFF); `local/stage_test.py` reads it and prints a table (read only: it sends only `?`). The status line's `part=` (66 hex digits, just after `stage=`, in the same format) says the same for the parts of two stages: the BANK's CLEAR (the buffers), LFOS, SEQ (the kick's hit and sequencer), DUCK and PRE (who runs, the disruptors), then the KICK's VALUES (its values and `kick_take`), ENGINE (its frame loop, or `kick_idle`), SCAN (the silence scan), FILTER, DRIVE (with the limit and the picture) and OUT (its channel); the parts of a stage add up to it, and `local/stage_test.py` prints them under it.

The delay and the reverb rest when nothing goes into them (the reverb takes the echoes too) and their lines have held only 0 for their
whole length (a second, and 98 ms): only the places they read move on, so a send wakes them with the sound the same, to the sample, as
with no rest; at REPEATS 125 and up the echoes never end, and the delay does not rest (`drone_delay` and `drone_reverb` in `app/drone.h`).

The DJ filter and then the compressor are on everything: the voices, the echoes and the reverb together, before the
MASTER knob. The DJ filter is a high-pass and a low-pass of four poles each (24 dB an octave), for the left and for the
right. A cut's resonance makes its two filters ring together: a peak that is wider than one filter's of the same
height. No LFO moves it. Code: `drone_dj` and `drone_dj_of_knobs` in `app/drone.h`, `panel_dj_filter_turned` in
`app/panel.h`, `view_dj_curve` in `app/view.h`. The saved values have its three knobs from layout 3 (`app/store.h`); a
record of before is still loaded, with the filter OFF and each synced LFO at the ratio it had. At every start FILTER is
in its middle (OFF), also after a record is read; the two resonances stay as saved (`store_values_at_start`).

The end never clips (Kevin, 2026-12-08: "the sum must not clip at the mixer"). The voices' and the kick's sum goes on as it
is, with no bend (V0.40 bent it softly to a full sample before the compressor, which could then not prevent it). The
compressor (`drone_compress` in `app/drone.h`) looks `DRONE_AHEAD` frames ahead (32, 0.7 ms): the sound goes out that much
later, when the gain for it is there, so a limiter (RATIO at its top) holds its threshold from the first frame of a hit.
It has a ceiling at a full sample: what would still go out above it (a sum above a full sample with no RATIO, the GAIN)
is taken away by the same gain, and comes back at the RELEASE's speed. A voice's own GAIN above 0 dB still bends that
voice alone (`drone_boosted`), and the kick has its own top (`drone_kick_top`).

The row has one light: under OUT a pink box with LIM while the ceiling holds the output (`out_held`). It stays 300 ms
(`MIX_LIGHT_MS` in `app/main.c`). (V0.40 had two: SAT under MIX and CLIP under OUT.)

A value on the screen is what the knob sets, not the knob's place (Kevin's rule, 2026-11-27): the DJ filter's cut in Hz
and its resonance's peak in dB; on white key 9, HP and LP in Hz and POSITION as the band, "180-3.5K", or OFF with no band-pass
(`view_band_text` in `app/view.h`). It is the same on the other pages that have a key (V0.40): in dB for a linear gain (the sends, LVL, RET), a percent for what moves more than one thing (TONE, GRIT, a designed knob, a disruptor's amount for a voice, and the LFO's SLEW), RPT as what goes back in, the tone filters' cut in Hz (`LP`; the cell has no room for TONE and OPEN), SPEED as a factor, a disruptor's FOLD as a factor, DRIFT in semitones. The older patch pages still show places for some values.

A new SHAPE on an LFO that runs does not click (V0.40): its height goes to the new shape's in 20 ms at the fastest
(`DRONE_BANK_SOFT_FRAMES` in `app/drone.h`). A shape's own edges, a gate's, are still at once.

The LFO page's picture (V0.40): a step is 56 pixels while it takes half a second or more, then 28, 14 and 7 pixels as
the LFO gets twice as fast each time, so the wave goes left at 112 pixels a second at most (`view_bank_points` in
`app/view.h`).

Code: `panel_patch_value`, `panel_patch_spec`, `panel_patch_cable`, `panel_patch_put` and `panel_patch_move` in
`app/panel.h`; `patch_controls` in `app/main.c`.

Code: `panel_eoc_key`, `panel_eoc_select` and `panel_eoc_spec(page, encoder)` in `app/panel.h`; the parameter lists are
`drone_param_spec` (the voice's LEVEL and FADE), `drone_block_spec`, `drone_lfo_spec`, `drone_fb_spec`, `drone_send_spec`,
`drone_reverb_spec`, `drone_delay_spec` and `drone_comp_spec` in `app/drone.h`.
`FM1_NENC` is 7.

## Under the right knobs: twelve function buttons, two rows of six

Buttons are numbered 0 to 13 (`NBUTTON` in `app/main.c`; pressed now: `fm1_in.buttons`, bit n).

Top row:

| Label | Code reference | Sure? | Use in BOURDON today |
|---|---|---|---|
| FX | button 2: `PANEL_BTN_FX` in `app/panel.h` | assumed | the next disruptor's page: NOISE, CHOP, RING, then the play page; its light blinks in the three |
| SEL | button 3: `PANEL_BTN_SEL` in `app/panel.h` | measured | pressed: the SEL page, the tempo and the global scale, the version and the load (before, held: the version and the load on the screen); `panel_sel_key`; its light blinks while the page is open |
| ENV | button 4: `PANEL_BTN_ENV` in `app/panel.h` | measured (in use, 2026-12-07: ENV held set ENV 1 +100 on OP2's VCA) | the ENV page (layout 25): pressed and let go, it opens it, and again goes back; held on every page where the LFO key sets amounts (layout 28): the chosen envelope's cables. Held on the play page, the envelope's amount onto the VCA. Until layout 25 it muted all the voices and the kick |
| LFO | button 5: `PANEL_BTN_LFO` in `app/panel.h` | measured | pressed and let go: the bank's page, and back (V0.32); held on the play page: the bank's amounts on the selected voice; its light blinks in the bank's page, and in assign mode (OCT- held and a press) on the same blink |
| EDIT | button 6: `PANEL_BTN_EDIT` in `app/panel.h` | measured (in use) | a menu of four actions on the selected voice, drawn over the page (`view_edit_menu` in `app/view.h`; the logic is `panel_edit_press`, `panel_edit_click` and `panel_edit_do` in `app/panel.h`). EDIT opens it on the action used last (RANDOM VOICE at power-on) and does nothing yet; its light blinks while it is open. SELECT's clicks choose (a click each, it stops at the ends) and do not do SELECT's own work; EDIT again does the action and closes the menu; any other button or an OP key closes it and does nothing. RANDOM VOICE (V0.38): the style it leaves keeps the voice's values in its memory first, as a turn of STYLE does (from layout 21: `style_memory_keep`); then the selected voice's TONE, STYLE, GRIT and SPEED get any value (the STYLE one of the nine that are not BOW; a designed voice's own knobs, `design_place`, are not touched), and the bank's amounts onto these four are made again, two LFOs at most on each (`play_randomize` in `app/style.h`); on OP5, the BOW, the STYLE stays BOW with no amount onto it, and PRESS, SPEED and POINT (the TONE, SPEED and GRIT places) are drawn; its frequency, a BOW's SOURCE, its GAIN, its band, a BOW's other knobs and its loop, the four knobs of a RUNG's, METAL's or FORM's fourth layer, its disruptors, the amounts onto FREQ, GAIN, the band, the loop and those four, and the bank's LFOs stay. RANDOM LFO: only these amounts are made again, by the same law (`play_random_lfo`; none onto the BOW's STYLE); the knobs stay. RESET LFO: every bank amount onto the voice goes to 0, the FREQ's, GAIN's, the band's and a BOW's STRUCTURE's and its loop's too (`play_reset_lfo`). SET VOICE: TONE, GRIT, SPEED, HP, POSITION, LP, a BOW's STRUCTURE (64) and its loop (FEEDBACK 0, COMB 0, COMB FREQ 51, CUTOFF 127, RESONANCE 0) and the four knobs of a RUNG's, METAL's or FORM's fourth layer (31, 87, 68, 64) go to their start values, and every designed knob of a designed voice (a FLOOR's, a REED's) to 0 (`play_set_voice`); its STYLE, frequency, SOURCE, disruptors and bank amounts stay (`play_set_voice`) |
| GLO | button 7: `PANEL_BTN_GLO` in `app/panel.h` | assumed | the end of the chain (EOC, the mixer its first module), then play; its light blinks in EOC |

Bottom row:

| Label | Code reference | Sure? | Use in BOURDON today |
|---|---|---|---|
| HOME | button 8: `PANEL_BTN_HOME` in `app/panel.h` | assumed | back to the play page, the selected OP's, from any page (V0.40). GLO then opens the module that was open; it also ends assign mode (`panel_home_key`) |
| SAVE | button 9: `PANEL_BTN_SAVE` in `app/panel.h` | measured (in use) | saves all the values the player sets (V0.38; a BOW's RING and BRIGHT and their LFO amounts from layout 5, its BOUNCE and its amounts from layout 6 and its STRUCTURE and its amounts from layout 7, its SYMPA and CHORD and their amounts from layout 8 (the CHORD was never released: a record of layout 8 is loaded with TUNE 64 and no amount on it), from layout 9 its TUNE (in the CHORD's place) and the global scale: ROOT, SCALE, MODE, and from layout 10 its loop, FEEDBACK, COMB, COMB FREQ, CUTOFF and RESONANCE, and their amounts (V0.40), and from layout 11 the four knobs of RUNG, METAL and FORM and their amounts, and from layout 15 the kick's sequencer's fifteen values and their amounts, and from layout 17 the rule that the BOW is OP5's alone (a record of an older layout is loaded with the first BOW swapped with OP5 and the others FLOORs: see "A BOW's SOURCE"), and from layout 18 the kick's HP in the place of its FILTER (see the kick), and from layout 20 a FLOOR's MOV and GRIT in the places of its SPEED and its old GRIT (the bytes are layout 19's; a record of layout 19 or older is loaded with both at their start (0 until layout 26, 64 from it, as on every style) and no amount on them on each FLOOR, also one that the BOW's rule made, all else as saved: `store_floor_from_before`), and from layout 21 each style's memory of OP1 to OP4, its knobs, GAIN and LFO amounts (a record of layout 20 or older is loaded with every memory empty: each style at its power-on values but the one each voice has, which keeps the voice's values: `store_memories_at_start`), each voice's HOWL, its seven values, from layout 22 (a record of layout 21 or older is loaded with every HOWL at its power-on values, MIX 0: `store_howls_at_start`), and from layout 23 the fine part of each HOWL's PITCH (a record of layout 22 or older is loaded with every fine 0, PITCH as it was: `store_howl_fines_at_start`), and from layout 24 each voice's four loop macros, a FLOOR's FBK, PTCH, GRIT and FLD (a record of layout 23 or older is loaded with the four at 0, a FLOOR's loop off: `store_howl_macros_at_start`), and from layout 25 the twelve envelopes' values and the LFOs' amounts onto them, and each voice's VCA, its level and the LFOs' and the envelopes' amounts onto it (a record of layout 24 or older is loaded with every envelope at its power-on values and no amount on it, and every VCA at 100 % with no amount: it sounds as before; the builds of layout 24 do not read a layout 25 save: `store_envs_at_start`), layout 26 each voice's 64 designed knobs (a record of layout 25 or older is loaded with every designed knob at 0, its FLOOR loop knobs of layouts 24 and 25 not read, and a kept memory of FLOOR keeps its SPEED and GRIT, which started at 0 then: `store_designs_at_start`, `store_floor_memories_from_25`; the builds of layout 25 do not read a layout 26 save), layout 27 each designed knob's three cables (a record of layout 26 or older is loaded with no cable: it sounds as before; the builds of layout 26 do not read a layout 27 save: `store_cables_at_start`); from layout 28 every knob's three cables in the place of its twelve LFO amounts (a record of layout 27 or older is loaded with each row as its cables, the three largest of a row of more: `store_values_from_27`; the builds of layout 27 do not read a layout 28 save) (a record of layout 14 or older is loaded with the sequencer at its power-on values, but HITS 4 when its kick had a TRIG LFO and HITS 0 when it had none) (SYMPA and TUNE have no knob: a record of layout 8 or 9 is loaded with SYMPA 0 and TUNE 64 and no amount on them, and with the loop at its power-on values; a record of layout 10 or older is loaded with the four knobs at their power-on values and no amount on them); a record of layouts 1 to 7 is still loaded with what it did not have at its power-on values, a saved PRESS of layout 5 as it is: that layout was never released): `app/store.h`, two slots in the flash at `0xE5000` and `0xE6000`. A start reads the newest one back, with the mutes as saved, all five voices muted too (Kevin, 2026-12-20, his D12: "Start exactly as saved"; until then voice 1 was heard when all five were muted); a record of an older layout than 4, with no mutes, starts as the first start: voice 1 heard. Its light blinks on the tempo for two seconds after a good save and stays dark after one that failed; the serial port's line has `save=` and the erase's time |
| ARP | button 10 | assumed | mutes all the voices and the kick |
| SEQ | button 11: `PANEL_BTN_SEQ` in `app/panel.h` | assumed (not confirmed on an FM-1) | the kick's sequencer's page (`panel_seq_key`), and pressed again back to the page before; it mutes nothing (until then it muted all the voices and the kick). Its light is lit on every page and blinks while the page is open |
| PLAY/STOP | button 12: `PANEL_BTN_PLAY` in `app/panel.h` | measured (in use) | a switch between PLAY and STOP (`transport_press` in `app/main.c`, `drone_controls.stopped`). STOP cuts the sound at once, with the echoes and the reverb's tail, and stops the LFOs, the clock and the kick. PLAY starts all again from the first beat, each LFO from its start with its PHASE, with the mutes as they were. It mutes nothing and changes no page. A start always plays; SAVE does not keep it. The serial port's `P` is one press of it. Its light is lit in PLAY and blinks in STOP |
| REC | button 13 | assumed | mutes all the voices and the kick |

SEL at 3 and LFO at 5 agree with a top row that counts 2 to 7 from the left; the other ten numbers come from that
pattern only.

Each button has a light: `fm1_led_key(n, on)`, n = the button's number. From V0.38 the buttons that have a use
(OCT-, OCT+, FX, SEL, ENV, LFO, EDIT, GLO, SAVE, SEQ; HOME from V0.40; PLAY/STOP) are lit on every page (OCT+ on the SEQ page's third layer only, `panel_seq_lights`), and the one of the open page blinks with the layers' keys: FX on a
disruptor's page, LFO on the bank's page, SEL on the SEL page, SEQ on the kick's sequencer's page, ENV on the ENV page, GLO in the end of the chain, EDIT while its menu is open (`panel_button_lights` in
`app/panel.h`). PLAY/STOP is lit while the instrument plays and blinks, with the same phase, while it is stopped.
All the lights that blink have one blink, on the tempo: dark for the last quarter of every second beat (`panel_blink_dark` in `app/panel.h`), as a muted OP's key (until V0.40 the open page's and the layers' were dark half of the time, assign mode's and SAVE's had a fast one). Their clock is `panel_blink_ms`: the bank's while the instrument plays (two, four or eight times as fast under 60, 30 and 15 BPM), and in STOP, where that one stands still, the lights go on at the TEMPO by the milliseconds. SAVE's light also says how the last save went (`panel_save_light`). The four others are dark; a button held is lit. Until V0.37 a button was lit only while held, and
FX, LFO and GLO stayed on while their page was open.

## Bottom: the keyboard

27 keys, a little more than two octaves, from F to G. The keys are numbered 0 to 26 from the left (`NNOTE` in
`app/main.c`; pressed now: `fm1_in.notes`, bit n). Key 0 is F, so key 1 is the first black key.

Each key has a light: `fm1_led_key(14 + n, on)`, n = the key's number.

The black keys and their labels:

| Label | Note | Code reference | Sure? | Use in BOURDON today |
|---|---|---|---|---|
| OP1 | F sharp | key 1: `panel_op_key[0]` in `app/panel.h` | measured | voice 1: a press selects it (V0.40), and in the end of the chain the mixer opens on its channel |
| OP2 | G sharp | key 3: `panel_op_key[1]` | measured (in use) | voice 2 |
| OP3 | A sharp | key 5: `panel_op_key[2]` | measured (in use) | voice 3 |
| OP4 | C sharp | key 8: `panel_op_key[3]` in `app/panel.h` | assumed | voice 4: as OP1 (a press selects it, with OCT- held its mute; its light), the mixer's fourth strip (store layout 13) |
| OP5 | D sharp | key 10: `panel_op_key[4]` | assumed | voice 5: as OP1, the mixer's fifth strip (store layout 13) |
| OP6 | F sharp | key 13: `PANEL_KICK_KEY` in `app/panel.h` | assumed | the KICK: a press selects it and opens its page (`PANEL_KICK`, `panel_select_op`), and in the end of the chain the mixer on its channel; with OCT- held, its mute (`panel_op_mutes`, bit `MIXER_KICK`); its light as an OP key's. The mixer's sixth strip is its channel. On its page ALGORITHM holds nothing, and the top line says SEQ at its right, in lilac: its hits are set on the SEQ page |
| PIT (pitch) | G sharp | key 15 | assumed | none |
| GLO (global) | A sharp | key 17 | assumed | none |
| MONO | C sharp | key 20 | assumed | none |
| POLY | D sharp | key 22 | assumed | none |

27 keys from F have an eleventh black key (F sharp, key 25). It has no label in this list.

The white keys:

| Keys | Sure? | Use in BOURDON today |
|---|---|---|
| the first five: 0, 2, 4, 6, 7 (`panel_layer_key` in `app/panel.h`; 7 is C, the white key next to B, 6) | assumed (the numbers come from the pattern of the black keys); in use from V0.32 to V0.35 for the LFOs | the layers (V0.37): on the play page 0 and 2 (layers 1 and 2), 4 (white key 3: a layer only on a BOW, its BRIGHT, or as the first HOWL key of a GLASS, GROWL, TIDE or PULSE voice (a REED has none); 4 from V0.40), and 6 and 7 on a BOW voice (layer 4, STRUCTURE and FEEDBACK; layer 5, the loop, V0.40), and 6 on a RUNG, METAL or FORM voice (layer 4, its engine's four); on the bank's page the four, WAVE, STEPS, LOOP and layer 4; on the kick's page 0, 2 and 4 (Kevin, 2026-12-21: TAIL on white key 3), on its sequencer's 0, 2 and 4. In the end of the chain: none (until V0.40's making, 0, 2 and 4 muted OP1 to OP3 there; a voice's mute is its OP key with OCT- held now) |
| the next seven: 9, 11, 12, 14, 16, 18, 19 | assumed, as above | on the play page 9 and 11 are a BOW's HOWL layers (white keys 6 and 7), 9 a RUNG's, METAL's or FORM's second HOWL layer, 12, 14 and 16 the GAIN, the band and the VCA on every voice; on the kick's page, a hit by hand (`panel_kick_hit`: every white key but 0, 2 and 4, which are its three layers); on the kick's sequencer's page too (every white key but 0, 2 and 4, its three layers). Elsewhere none. From V0.32 to V0.35 a press of one of the first twelve chose one of the bank's LFOs and their lights were on; SELECT alone chooses it now |
| the last four: 21, 23, 24, 26 | 21, 23, 24: were in use; 26: assumed | on the kick's page and its sequencer's, a hit by hand, as the seven before (and 6 and 7 on the kick's page and on its sequencer's). Elsewhere none. In V0.36 they were the layers' keys |

## To check an assumed number

- A button or a key: run `tools/fm1_keys.py` and press it; it prints the number.

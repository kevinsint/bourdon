/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The sound engine. It has five voices, and each one is a patch: a chain of up to six blocks, in the order its
 * player gave them, then the voice's fade, send and level. A changed value glides to its new place over one block.
 * The level as a fader's place (GAIN) goes to 24 dB over 0 dB: over it the sound is boosted and bent softly to a full sample (drone_boosted).
 * The blocks:
 *   VCO   adds its wave (a saw, a square, a triangle, a bowed string, or a voice's own source: RUNGLER, METAL or FORMULA) to what
 *         comes in, so the first one starts the sound and a second one is a second oscillator
 *   VCF   one of the four filters
 *   VCA   a level
 *   FX    nothing now: the sound goes through it as it is (the voice's own small reverb is gone; its block type stays for
 *         the screen). The reverb at the end of the chain is the shared one, always, and it hears the voices' sends.
 * The STRING wave is a bowed string that sounds by itself: a loop of two delay lines (5760 frames in all, 11.3 KB, and an allpass line of 1020 more, 2 KB) with a
 * bow, a friction that falls as the string slips, a low-pass at the bridge and an allpass at the nut. The engine has one string (drone_t's `string`, 23.5 KB with its
 * loop), and only one voice plays it: DRONE_STRING_VOICE, OP5, the BOW. A STRING oscillator in another voice's chain plays nothing and lets the sound through.
 * What comes in only pushes
 * the string: the string's sound replaces it, so a BOW that takes another voice (its loop's SOURCE, below) is a resonator that the
 * other voice plays. The string is the chain's first STRING oscillator's: a second one lets the sound through. Nine
 * values of the voice (drone_voice_controls_t's `string`) are the bow's and the string's: PRESS (the height of the bow in
 * the air, and how hard it presses on the string), SPEED (how fast it goes), POINT (where it touches, from the bridge),
 * BOUNCE (how much the bow jumps when it lands), RING (how long the string keeps its sound) and BRIGHT (what the bridge
 * keeps of the highs) and STRUCTURE (a long allpass in the loop that pulls the partials out of tune). TUNE and SYMPA, the two last, were two sympathetic strings'
 * (8 KB of line each, a voice): their knobs left with the loop, and the strings with them; the two values keep their places and do nothing. The bank's cables reach
 * each one (DRONE_BANKED_STRING).
 * The string also has a feedback loop of its own (drone_loop_piece, 9.7 KB): its sound goes back into the bow's speed through FEEDBACK, a comb filter (COMB, COMB FREQ) and a
 * low-pass of four poles (CUTOFF, RESONANCE), five values of the voice (drone_voice_controls_t's `loop`); FEEDBACK 0 is off. The bank's cables reach each one (DRONE_BANKED_LOOP).
 * The loop's SOURCE (`loop_source`) is that sound (SELF), or the sound of another voice that the player selects (drone_loop_take): FEEDBACK, the comb and the low-pass
 * then take it, and it pushes the string where nothing goes back into the bow's speed. It is taken after that voice's own GAIN and before its mute, its duck and its pan
 * (drone_taken_by_gain), so the GAIN sets how hard it pushes, muted or not. One or the other, never both; a change of SOURCE starts the loop clear. A voice with
 * no string (every voice but DRONE_STRING_VOICE, and that one with no STRING oscillator) takes no other voice's sound. OP1 to OP4 are all before the string's voice in the
 * render, and the voice it takes is on its side (drone_sides_give), so it takes the sound of the same call.
 * The RUNGLER, METAL and FORMULA waves are three engines of their own (rungler.h: two oscillators and a shift register that drive each other; metal.h: eight
 * resonators of a piece of metal, hit by dust; formula.h: one formula of a counter t, the sound of its low 8 bits). A voice has one of each, the chain's first VCO of
 * that wave's; a second one lets the sound through, as a second STRING does. Its pitch is the VCO's (FORMULA's counter steps 64 times a cycle of it), and its four values
 * are the voice's `source`, the same four places for the three (drone_voice_controls_t's `source`); the bank's cables reach each one (DRONE_BANKED_SOURCE). Its
 * sound is added as an oscillator's; a disruptor into the pitch does not bend it: the engines take a pitch a call.
 * It starts from rest when its block is new or moves along the chain.
 * A pitch below 11 Hz (pitch 6) sounds an octave or more up (the lines are full), and above pitch 90 (1.5 kHz)
 * the string is weak and not tuned (it is too short). It starts from rest when its block is new or changes its kind.
 * A patch's three LFOs have a speed and a wave, and a cable to each value they move: an amount, -100 .. 100, for
 * each LFO on each value of each block and on the voice's level and send. A negative amount is the LFO upside down;
 * 0 is no cable. The cables are the block's own, so they go with it when it moves along the chain. An LFO also has
 * a depth, which all its cables share, and a cable to the speed and to the depth of each LFO.
 *
 * A patch has one feedback cable: the sound after one block goes back in before another one, through a level of
 * its own (up to twice: with enough of it the loop sings by itself) and bent softly to a full sample, so a loop
 * does not grow without end. What goes back is late by the cable's time, 16 to 271 frames (0.4 to 6.1 ms), as the
 * chain is done a piece at a time and a piece gets what the pieces before it left. So a loop also rings at
 * 1 / time and its multiples. An LFO's cable can move the feedback's level. Since GLASS's own knobs (Kevin, 2026-12-21), the time has a fine part (1/16 frame, read between two
 * frames) and glides to a new place, what comes back can go through a filter of the engine's own (drone_filter: LADDER, MS-20, POLIVOKS, WASP) and come back upside down, each moved by the
 * bank's cables (DRONE_FB_KNOB_..., drone_fb_back): with all five at 0 (FILTER OFF) the cable is as it was, to the bit.
 *
 * The disruptors are three sources that all the voices share; each voice takes an amount of each, into one of three
 * places: its sound, its pitch (the source bends the oscillators; several sources bend it together) or its cutoff
 * (the source moves every filter, up to 3 octaves, one time a render call). A
 * disruptor does not run while no voice that sounds takes some of it.
 *   NOISE  a new random value at its RATE (every frame down to less than one a second), kept in so many BITS (12
 *          down to 1), some of them left out by DUST (silence in their place: cracks). Into a voice's sound: added
 *          at the start of its chain, so its blocks shape it. Into its cutoff: the first value of the call
 *   CHOP   a pulse, 0 or a full sample: its RATE, its WIDTH (how much of each cycle it is open) and SKIP (pulses
 *          left out at random). Its edges take half a millisecond, so that a cut has no click. Into a voice's sound:
 *          the voice is cut while the pulse is closed (after its chain). Into its pitch or its cutoff: up while the
 *          pulse is open; the cutoff takes the call's mean
 *   RING   a sine with a frequency of its own (FREQ), bent over on itself by FOLD (up to four times its height,
 *          folded back at a full sample), and DRIFT lets its frequency wander, up to an octave each way. Into a
 *          voice's sound: the voice's sound times the sine (ring modulation, after its chain)
 *
 * The bank is 12 LFOs for the whole instrument, apart from the patches' own, and a clock (a tempo; one cycle of it is
 * a beat). They move one time a render call, always, also with every voice silent: the screen follows them. A bank
 * LFO is free, at its own RATE, or synced: locked to the clock by a ratio, so that two synced LFOs never drift apart.
 * One cycle of its SHAPE is a step. The SHAPE is one of 14 (gates, ratchets, ramps, a sine, envelopes, random
 * heights), and its WIDTH is each shape's own (a gate's length, a ramp's top, an envelope's time, ...). A step plays,
 * or not: its cell of a Euclidean pattern (STEPS cells, TRIGS of them trigs, turned by SHIFT; then PAD empty cells,
 * and RAND of the empty ones made trigs), its chance (PROB), and its loop's: LOOP beats (synced) or cycles (free),
 * then it starts again at its first step, and with a NAP it plays WAKE loops and rests NAP loops (LSHIFT turns them).
 * A step that does not play holds the height the last step that played had at its end, for every shape: no jump
 * (0 before any step has played). Every random choice is the same for one LFO, one step and one use, so a loop plays the same each time round
 * and the screen can draw the next step before it comes. RANGE makes the height up only or both ways, SLEW slows how
 * fast it moves, LEVEL and OFFSET make its output. A voice takes the bank through cables of its own (an amount, -100
 * .. 100, for each bank LFO): onto its pitch, its LFOs' depth, and up to three values of its patch (its
 * routes). The bank also has cables onto nineteen of its own LFOs' values, and onto the tempo: those carry its outputs
 * of the call before. Its TRIGGER (Kevin's D2, 2026-12-18: "Restart its cycle at PHASE and keep running"): at a trig its cycle starts again where PLAY puts it, its first step
 * at its PHASE, at the trig's frame, and it runs on at its rate (a synced one counts the clock from the trig). drone_bank_view_t is what the main loop reads of it.
 *
 * A voice can have a HOWL (drone_howl_frame), a feedback effect after its GAIN and before its mute, duck, pan and sends: a tuned loop of the voice's FREQ and PITCH, with a low-pass,
 * a wave folder and a soft limit, which MIX adds over the voice, kept no louder than the voice. The engine has two, which the voices take while their MIX is up (drone_howls_give).
 * After the HOWL each voice has a VCA (drone_vca): its level, with the bank's LFOs and twelve envelopes by amounts (DRONE_VCA_TOP). The envelopes (DRONE_ENVS, drone_env_run) are the
 * whole instrument's, as the bank's LFOs: each one an ADSR with a curve on each stage, that its TRIGGER trigs: a bank LFO going past a THRESH, or a sequencer's hits. The sequencers
 * are SEQ 1 .. 12 (DRONE_SEQS, drone_seqs_run), each the kick's law (kickseq.h, seqlaw.h) on its own values, that trigs no sound, and the kick's own. A bank LFO has a TRIGGER too: a trig starts its cycle
 * again at its PHASE.
 *
 * After the voices comes the end of the chain. Each voice sends to it from after its fade and before its level, so
 * a voice with its level down can sound in the effects alone. The sends go into the delay (one line, up to a second,
 * with repeats and a tone), and the sends with the delay's echoes go into the shared reverb. The echoes and the
 * reverb's sound (through RETURN, not the same left and right) come on top of the voices' own sum, and all of it
 * goes through the DJ filter (a low cut and a high cut of four poles, each with its own resonance; the panel has
 * one knob for the two), then the compressor, then the master's level. The voices' sum is not bent on its way: the
 * compressor looks DRONE_AHEAD frames ahead and has a ceiling at a full sample, so the output never clips (drone_compress).
 *
 * The filters are in the style of four old ones, not copies of their circuits:
 *   ladder    four poles (24 dB an octave), soft distortion at its input, resonance that sings by itself
 *   MS-20     two poles, the resonance's path cut off flat (a hard clip)
 *   Polivoks  two poles, each of its two stages distorts softly
 *   Wasp      two poles, a soft distortion that is not the same up and down
 *
 * A call is three parts, for the FM-1's two cores (Kevin, 2026-12-17: the voices' render in half the time, with no sample changed). drone_play_start does all that the
 * voices take as it is: the bank, the envelopes, the kick's hit, the duck, a designed voice's knobs that their cables move (drone_knobs_run), which voices run, the howls, the disruptors; and it gives each voice and the kick a side
 * (drone_sides_give). drone_play_side renders one side's voices and its kick, each into its own state and its side's room (drone_side_t) alone, so the two sides can run
 * at the same time, one on each core: a side reads nothing that the other one writes (the BOW and the voice it takes are on one side). drone_play_end adds the two
 * sides' sums and does the end. The sums are whole numbers added, which give the same in any order: whatever the sides, the samples are the same, and drone_play
 * (the three on one core) gives the same samples as two cores.
 *
 * Whole numbers only, and no product above 32 bits: felucca-bsp's docs/CPU.md reports wrong results from 64-bit
 * multiplies on this processor. The exception the knobs bring (drone_knobs_run): a design's 32 x 32 -> 64-bit products, each in a function of its own on purpose (design.h's
 * design_product, noinline: out of line the product is whole before the next load, as CPU.md found). STOP (drone_controls_t.stopped) fades the sound out over DRONE_STOP_FRAMES, then every call gives 0 and runs nothing; the
 * engine is put back to its start (drone_init) a few calls later, so PLAY is a new start, the same as a new engine's, from the first beat (drone_stopping).
 * It has no hardware code in it, so tests/drone_test.c runs it on a computer.
 *
 *   drone_init(&engine);
 *   drone_render(&engine, &controls, out, frames);    each audio block; out: left, right, 24-bit in int32_t
 */
#pragma once
#include <stdint.h>
#include "params.h"
#include "rungler.h"
#include "metal.h"
#include "formula.h"
#if defined(DRONE_STAGE_NOW) && !defined(KICK_STAGE_NOW)
#define KICK_STAGE_NOW() DRONE_STAGE_NOW()      /* kick.h has no hardware code: it times kick_take through this */
#endif
#include "kick.h"
#include "kickseq.h"
#include "knob.h"                       /* a knob's three cables (knob_mod_t): every knob that takes the bank's LFOs and the envelopes has them */

#define DRONE_VOICES 5u
#define DRONE_STRING_VOICE (DRONE_VOICES - 1u)      /* OP5: the only voice that has a string (the BOW). A STRING block in another voice's chain plays nothing */
#define DRONE_LFOS 3u
#define DRONE_BLOCK_FRAMES 256u         /* the most frames a call renders */
/* the time of each stage of a call (drone_play), read through DRONE_STAGE_NOW(): the file that includes this one defines it before the include, as the
 * processor's tick counter, and the engine then keeps in stage_ticks the ticks of each stage of the last call. Not defined, the engine does no timing
 * at all (no read, no store). No hardware code here: the host tests run this file */
#define DRONE_NSTAGE 10u
enum { DRONE_STAGE_BANK, DRONE_STAGE_OP1, DRONE_STAGE_KICK = DRONE_STAGE_OP1 + 5u, DRONE_STAGE_DELAY, DRONE_STAGE_REVERB, DRONE_STAGE_END };
#ifdef DRONE_STAGE_NOW
#define DRONE_STAGE_LAP(d, stage, last) do { uint32_t now_ = DRONE_STAGE_NOW(); (d)->stage_ticks[stage] = now_ - (last); (last) = now_; } while (0)
#else
#define DRONE_STAGE_NOW() 0u
#define DRONE_STAGE_LAP(d, stage, last) ((void)(last))
#endif
/* two of the stages in parts, for a read on the FM-1 that says which part takes the time: the BANK's CLEAR (the buffers), SEQ (the clock and the sequencers, drone_seqs_run: SEQ 1 .. 12 and
 * the kick's), LFOS (drone_bank_lfos), ENVS (drone_env_run), in that order in a call,
 * DUCK, PRE (who runs, the disruptors), and the KICK's VALUES (its values, the DJ knobs, and kick_take), ENGINE (its frame loop, or kick_idle's, with the rest decision and
 * the hit), SCAN (the silence scan), FILTER, DRIVE (with the limit) and OUT (the channel). One read ends each part; a stage of parts is their sum,
 * so that the sum is the stage to the tick. A part that does not run (the kick at rest does no DRIVE) keeps its read, 0 ticks or near */
#define DRONE_NPART 12u
enum { DRONE_PART_BANK_CLEAR, DRONE_PART_BANK_LFOS, DRONE_PART_BANK_ENVS, DRONE_PART_BANK_SEQ, DRONE_PART_BANK_DUCK, DRONE_PART_BANK_PRE,
       DRONE_PART_KICK_VALUES, DRONE_PART_KICK_ENGINE, DRONE_PART_KICK_SCAN, DRONE_PART_KICK_FILTER, DRONE_PART_KICK_DRIVE, DRONE_PART_KICK_OUT };
#ifdef DRONE_STAGE_NOW
#define DRONE_PART_LAP(d, part, last) do { uint32_t now_ = DRONE_STAGE_NOW(); (d)->part_ticks[part] = now_ - (last); (last) = now_; } while (0)
/* a stage that is parts `from` to `to`: their sum */
#define DRONE_STAGE_OF_PARTS(d, stage, from, to) do { uint32_t part_, sum_ = 0; for (part_ = (from); part_ <= (to); part_++) sum_ += (d)->part_ticks[part_]; (d)->stage_ticks[stage] = sum_; } while (0)
/* kick_take's own time (`kick`, kick.h) is in the ENGINE's lap: it goes to VALUES, which it is part of (never more than the lap) */
#define DRONE_PART_TAKEN(d, take) do { uint32_t took_ = (take) < (d)->part_ticks[DRONE_PART_KICK_ENGINE] ? (take) : (d)->part_ticks[DRONE_PART_KICK_ENGINE]; \
    (d)->part_ticks[DRONE_PART_KICK_ENGINE] -= took_; (d)->part_ticks[DRONE_PART_KICK_VALUES] += took_; } while (0)
/* a side's whole time (drone_play_side): from its start (`from`) to the end of its last stage (`last`), with no read of its own */
#define DRONE_SIDE_TICKS(d, side, from, last) ((d)->side_ticks[side] = (last) - (from))
#else
#define DRONE_PART_LAP(d, part, last) ((void)(last))
#define DRONE_STAGE_OF_PARTS(d, stage, from, to) ((void)0)
#define DRONE_PART_TAKEN(d, take) ((void)0)
#define DRONE_SIDE_TICKS(d, side, from, last) ((void)(from), (void)(last))
#endif
#define DRONE_STOP_FRAMES 512u          /* STOP: the sound goes down to 0 over this many frames (11.6 ms) before it is cut */
#define DRONE_MASTER_MAX 256u
enum { DRONE_LEVEL, DRONE_FADE, DRONE_NPARAM };     /* a voice's own, after its chain */
/* a VCO's wave. The phase distortion waves (drone_pd_oscillator) and the modulator that a PD wave plays (DRONE_MOD: not heard) come after the sources, so that every wave
 * before them keeps its number */
enum { DRONE_SAW, DRONE_SQUARE, DRONE_TRIANGLE, DRONE_STRING, DRONE_RUNGLER, DRONE_METAL, DRONE_FORMULA, DRONE_PD_SAW, DRONE_PD_SQUARE, DRONE_PD_RESO, DRONE_MOD, DRONE_NWAVE };
#define DRONE_NSOURCE 3u                /* the waves DRONE_RUNGLER .. DRONE_FORMULA: each one a voice's own source (rungler.h, metal.h, formula.h) */
_Static_assert(DRONE_FORMULA - DRONE_RUNGLER + 1 == DRONE_NSOURCE, "a source for each wave from RUNGLER to FORMULA, and no other");
enum { DRONE_LADDER, DRONE_MS20, DRONE_POLIVOKS, DRONE_WASP, DRONE_NFILTER };
enum { DRONE_LFO_SPEED, DRONE_LFO_WAVE, DRONE_LFO_DEPTH, DRONE_LFO_NPARAM };
enum { DRONE_LFO_SINE, DRONE_LFO_TRIANGLE, DRONE_LFO_SAW, DRONE_LFO_SQUARE, DRONE_LFO_NWAVE };
enum { DRONE_REVERB_DECAY, DRONE_REVERB_TONE, DRONE_REVERB_RETURN, DRONE_REVERB_NPARAM };
#define DRONE_SLOTS 6u                  /* the most blocks in a patch */
enum { DRONE_BLOCK_NONE, DRONE_BLOCK_VCO, DRONE_BLOCK_VCF, DRONE_BLOCK_VCA, DRONE_BLOCK_FX, DRONE_NBLOCK };
#define DRONE_BLOCK_NPARAM 3u
enum { DRONE_VCO_PITCH, DRONE_VCO_FINE, DRONE_VCO_PD };    /* PD: the phase distortion waves' amount; the other waves do not take it */
enum { DRONE_VCF_CUTOFF, DRONE_VCF_RESONANCE };
enum { DRONE_VCA_LEVEL };
enum { DRONE_FX_MIX, DRONE_FX_DECAY, DRONE_FX_TONE };
/* a voice's STRING's own values (drone_voice_controls_t's `string`), each of a knob's 0 .. 127: the bow's PRESS (below 32
 * the bow is in the air, at a height; from 32 up it is on the string, with a force: the friction's slope 6 .. 0.4, a
 * heavier bow up the knob), SPEED (0 .. a quarter of a full sample), POINT (where it touches: 0.40 of the string from the
 * bridge .. 0.03) and BOUNCE (how much the bow jumps when it lands: none .. a ricochet), then the string's RING (the time
 * of a fall of 60 dB, 0.3 s .. 20 s) and BRIGHT (what the bridge keeps of the highs: the low-pass at 500 Hz .. 12 kHz), and STRUCTURE (a long allpass in the loop that
 * pulls the partials out of tune: 64 none, up toward a bell or metal, down toward a gong; the pitch stays), then TUNE and SYMPA, which do nothing: the two sympathetic
 * strings they were for are gone (their places stay, so that the values after them, the bank's cables and the saved records do not move) */
enum { DRONE_STRING_PRESS, DRONE_STRING_SPEED, DRONE_STRING_POINT, DRONE_STRING_BOUNCE, DRONE_STRING_RING, DRONE_STRING_BRIGHT, DRONE_STRING_STRUCTURE,
       DRONE_STRING_TUNE, DRONE_STRING_SYMPA, DRONE_STRING_NCTL };
enum { DRONE_OUT_LEVEL, DRONE_OUT_SEND, DRONE_OUT_NCABLED };   /* what of a patch's end the LFOs can move */
#define DRONE_AMOUNT_TOP 100
enum { DRONE_LFO_TO_SPEED, DRONE_LFO_TO_DEPTH, DRONE_LFO_NCABLED };     /* what of an LFO the LFOs can move */
enum { DRONE_FB_FROM, DRONE_FB_TO, DRONE_FB_LEVEL, DRONE_FB_TIME, DRONE_FB_NPARAM };
#define DRONE_FB_FRAMES(time) (16u + (time))     /* the feedback's time in frames */
#define DRONE_FB_PIECE 32u              /* with the feedback on, the chain is done this many frames at a time, or the time if that is less */
#define DRONE_FB_RING 512u              /* what the cable remembers: more than the longest time and a piece */
/* the feedback cable's own knobs (Kevin, 2026-12-21, on GLASS: "remove the howl loop, but keep add a phase adjuster to the loop, so i can fine tune it. and the filter and the polarity"): its TIME,
 * the whole frames of fb[DRONE_FB_TIME] and a part of a frame above them (drone_voice_controls_t's `fb_fine`, 1/16 frame) as one number, read between two frames; its POLARITY (`fb_invert`); and
 * a filter on what comes back alone (after Macro Craft's Draft 49: "let me set the feedback filter form wasp, to latter"), the engine's own of a voice's filter block (drone_filter): its FILTER
 * (`fb_filter`: OFF, or LADDER, MS-20, POLIVOKS, WASP), CUTOFF and RESONANCE (`fb_cutoff`, `fb_resonance`, the filters' law). The bank's and the envelopes' cables reach each (DRONE_BANKED_FB).
 * All five at 0 in the controls, FILTER OFF: the cable as it was, to the bit (drone_fb_back) */
enum { DRONE_FB_KNOB_TIME, DRONE_FB_KNOB_CUTOFF, DRONE_FB_KNOB_RESONANCE, DRONE_FB_KNOB_POLARITY, DRONE_FB_KNOB_FILTER, DRONE_FB_NKNOB };
#define DRONE_FB_FINE 16u               /* the time's fine steps in a frame (his D3: "0.36 to 6.1 ms, in fine steps") */
#define DRONE_FB_TIME_TOP (256u * DRONE_FB_FINE - 1u)   /* TIME's top, 1/16 frame over the first 16 frames: 255 frames and 15/16 more */
#define DRONE_FB_FILTER_OFF 0u          /* FILTER: none, what comes back as it was; then each filter, DRONE_FB_FILTER_OF(DRONE_LADDER) .. DRONE_FB_FILTER_OF(DRONE_WASP) */
#define DRONE_FB_FILTER_OF(kind) ((kind) + 1u)
#define DRONE_STRING_NECK 4096u         /* the string's lines: from the bow to the nut and back, the longest period of it ... */
#define DRONE_STRING_BRIDGE 1664u       /* ... and from the bow to the bridge, the most of the string that POINT puts there (0.40) and more: 11.3 KB the two */
#define DRONE_STRING_MIN (16u << 8)     /* the shortest period, q8: a higher pitch sounds an octave or more down */
#define DRONE_STRING_MAX (4080u << 8)   /* the longest, q8: a lower pitch sounds an octave or more up */
#define DRONE_STRING_ALLPASS ((DRONE_STRING_MAX >> 8) / 4u)     /* STRUCTURE's allpass line: a quarter of the longest period, read at whole frames (2 KB) */
#define DRONE_STRING_HIT 44u            /* the frames of a hit when the bow lands: 1 ms */
/* a BOW's own feedback loop (drone_loop_call, drone_loop_piece), apart from the patch's feedback cable: the string's sound goes back into the bow's speed. Its five values
 * (drone_voice_controls_t's `loop`), each of a knob's 0 .. 127: FEEDBACK (the level of what goes back, as the feedback cable's: 0 off, 64 as loud as it came, 127 nearly
 * twice), COMB (how much the comb filter on it rings: 0 none, 127 peaks of 24 dB), COMB FREQ (the note it rings at, with its multiples: 20 Hz * 250^(step / 127), 20 Hz ..
 * 5 kHz), CUTOFF (the low-pass of four poles after it: 20 Hz * 1000^(step / 127); 127 no cut) and RESONANCE (its peak, as the DJ filter's) */
enum { DRONE_LOOP_FEEDBACK, DRONE_LOOP_COMB, DRONE_LOOP_COMB_FREQ, DRONE_LOOP_CUTOFF, DRONE_LOOP_RESONANCE, DRONE_LOOP_NCTL };
/* what a BOW's loop takes (drone_voice_controls_t's `loop_source`): DRONE_LOOP_SELF, its own string's sound, back into the bow's speed; or a voice, 1 .. DRONE_VOICES
 * (1 is OP1): that voice's sound pushes the string, by FEEDBACK, through the loop's comb and low-pass. Its own number, or one past the last voice, is DRONE_LOOP_SELF */
#define DRONE_LOOP_SELF 0u
/* a voice's own source's four values (drone_voice_controls_t's `source`), each of a knob's 0 .. 127: the same four places for the three, each its engine's own four, in order.
 * RUNGLER: RATE, RUNG, LOOP, TONE; METAL: SHAPE, RING, DUST, HIT; FORMULA: WHICH, A, B, LOOP */
#define DRONE_SOURCE_NCTL 4u
/* a voice whose chain has a PD wave and a modulator just after it (DRONE_MOD) takes the same places for the modulator's three depths, each 0 .. 127 (0: none), drone_pd_frame:
 * how far it moves the PD wave's phase (2 cycles at 127, by the square of the depth), its frequency (4 times its step each way at 127, by the square: through zero) and its PD amount
 * (the amount's whole range each way at 127) */
enum { DRONE_MOD_PHASE, DRONE_MOD_FREQ, DRONE_MOD_PD };
_Static_assert(RUNGLER_NVALUE == DRONE_SOURCE_NCTL && METAL_NVALUE == DRONE_SOURCE_NCTL && FORMULA_NVALUE == DRONE_SOURCE_NCTL, "the three sources have four values each");
_Static_assert(DRONE_BLOCK_FRAMES <= METAL_MOST_FRAMES, "METAL renders a whole call");
#define DRONE_COMB_LINE 2208u           /* the comb's line: its longest delay (20 Hz, 2205.9 frames) and a frame to read between two, in 32 bits (8.6 KB) */
#define DRONE_COMB_GAIN_TOP 30802       /* COMB 127: g 0.94 of 32768, peaks of 1 / (1 - g), 24 dB */
#define DRONE_LOOP_RANGE 16384          /* what comes back moves the bow's speed at most this much each way: twice its top speed */
/* the global scale, which the FREQ's note names are white in (view.h): ROOT 0 .. 11 (C .. B), the SCALE (OFF: no scale, every name is white) and the MODE 1 .. 7 (which note of the scale is its first). A key that is all zeros is C major, mode 1 */
enum { DRONE_SCALE_MAJOR, DRONE_SCALE_HARMONIC, DRONE_SCALE_MELODIC, DRONE_NSCALE, DRONE_SCALE_OFF = DRONE_NSCALE };
typedef struct { uint8_t root, scale, mode; } drone_key_t;
_Static_assert((DRONE_STRING_MAX >> 8) * 2u / 5u + 3u <= DRONE_STRING_BRIDGE && (DRONE_STRING_MAX >> 8) + 2u <= DRONE_STRING_NECK,
               "the bridge's line holds 0.40 of the longest period, the neck's line all of it, each with two frames to read between");
#define DRONE_REVERB_LINES 8u
#define DRONE_REVERB_FRAMES 23012u      /* all the lines together: 45 KiB */
/* the end of the chain, after the voices: the sends go into the delay, the delay into the reverb, and the voices with
 * the two into the compressor */
enum { DRONE_DELAY_TIME, DRONE_DELAY_REPEATS, DRONE_DELAY_TONE, DRONE_DELAY_LEVEL, DRONE_DELAY_NPARAM };
enum { DRONE_COMP_THRESHOLD, DRONE_COMP_RATIO, DRONE_COMP_RELEASE, DRONE_COMP_GAIN, DRONE_COMP_NPARAM };
/* the duck (V0.40): each hit of the kick pulls the voices down for a time, each voice by its own amount (drone_voice_controls_t's `duck`) */
enum { DRONE_DUCK_ATTACK, DRONE_DUCK_HOLD, DRONE_DUCK_RELEASE, DRONE_DUCK_DEPTH, DRONE_DUCK_NPARAM };
/* the DJ filter's two cuts: the low cut (a high-pass) and the high cut (a low-pass) */
enum { DRONE_DJ_HIGH, DRONE_DJ_LOW, DRONE_DJ_CUTS };
/* and its knobs on the panel: FILTER, one knob for the two cuts, then the resonance of the low-pass and of the high-pass */
enum { DRONE_DJ_KNOB_FILTER, DRONE_DJ_KNOB_LOW_RES, DRONE_DJ_KNOB_HIGH_RES, DRONE_DJ_NKNOB };
#define DRONE_DJ_MIDDLE 64              /* FILTER's place where no cut is there */
#define DRONE_DJ_LOW_LIMIT 15           /* FILTER stops here on its way down: the low-pass at 100 Hz (the panel's OCT- lets it past) */
#define DRONE_DJ_HIGH_LIMIT 113         /* and here on its way up: the high-pass at 4 kHz */
/* a cut comes in over the first step of its way: at 1/256 of a step a low cut already cuts at 20 Hz, where at 0 it is not there, so a deep sound would jump when it goes out
 * (and a high cut at 20 kHz puts the sound a part of a frame later). Nearer its end than this it is so much of the cut sound and the rest of the sound as it came
 * (drone_cut_piece): a voice's HP and LP, the two cuts of the kick, and the two of the DJ filter at the end of the chain */
#define DRONE_DJ_WET 256
#define DRONE_DJ_TOP (1 << 18)          /* what comes out of it stops here: what the compressor takes at most */
enum { DRONE_DIS_NOISE, DRONE_DIS_CHOP, DRONE_DIS_RING, DRONE_DISRUPTORS };
#define DRONE_DIS_NPARAM 3u             /* each disruptor has three values of its own */
enum { DRONE_NOISE_RATE, DRONE_NOISE_BITS, DRONE_NOISE_DUST };
enum { DRONE_CHOP_RATE, DRONE_CHOP_WIDTH, DRONE_CHOP_SKIP };
enum { DRONE_RING_FREQ, DRONE_RING_FOLD, DRONE_RING_DRIFT };
enum { DRONE_TO_SOUND, DRONE_TO_PITCH, DRONE_TO_CUTOFF, DRONE_NTO };    /* where a voice takes a disruptor */
#define DRONE_CHOP_EDGE 1500            /* what the pulse moves a frame: a full sample in half a millisecond */
#define DRONE_RING_REACH 12             /* DRIFT all up: the frequency wanders this many semitones each way */
#define DRONE_DELAY_FRAMES 44118u       /* what the delay remembers: a second, 86 KiB */
#define DRONE_COMP_PIECE 32u            /* the compressor finds its gain this many frames at a time: 0.7 ms */
#define DRONE_AHEAD DRONE_COMP_PIECE    /* the end's compressor looks this far ahead: the sound goes out this many frames later, when its gain is there (drone_compress) */
#define DRONE_BANK_LFOS 12u
#define DRONE_SEQS 12u                  /* SEQ 1 .. 12: each the kick's sequencer's law (kickseq.h) on its own values, which trigs no sound, only what takes it as its TRIGGER */
/* a trigger (Kevin, 2026-12-18: "Each LFO will accept, and each envelope will accept, a trigger parameter that can be an LFO or a sequencer"): what a bank LFO's or an envelope's TRIGGER
 * takes, one value. OFF none; an LFO where its output goes past THRESH on its SLOPE (drone_trig_cross); a SEQ or the kick's sequencer at each of its hits */
enum { DRONE_TRIG_OFF, DRONE_TRIG_LFO, DRONE_TRIG_SEQ = DRONE_TRIG_LFO + DRONE_BANK_LFOS, DRONE_TRIG_KICK = DRONE_TRIG_SEQ + DRONE_SEQS, DRONE_TRIG_N };
#define DRONE_THRESH_ZERO 100u          /* THRESH's value for 0 %: 0 .. 200 is -100 % .. +100 % of a full output */
enum { DRONE_SLOPE_RISE, DRONE_SLOPE_FALL };    /* SLOPE: a trig where the LFO goes up past THRESH, or down */
#define DRONE_TRIG_BAND 655             /* after a crossing, the LFO goes back past THRESH by 2 % of a full output before it can trig again: a RANDOM or ratchet near THRESH trigs once */
enum { DRONE_BANK_RATE, DRONE_BANK_RATIO, DRONE_BANK_SHAPE, DRONE_BANK_WIDTH, DRONE_BANK_LEVEL, DRONE_BANK_OFFSET, DRONE_BANK_PHASE,
       DRONE_BANK_SLEW, DRONE_BANK_RANGE, DRONE_BANK_SYNC, DRONE_BANK_PROB, DRONE_BANK_STEPS, DRONE_BANK_TRIGS, DRONE_BANK_PAD,
       DRONE_BANK_RAND, DRONE_BANK_SHIFT, DRONE_BANK_LOOP, DRONE_BANK_NAP, DRONE_BANK_WAKE, DRONE_BANK_LSHIFT,
       DRONE_BANK_TRIGGER, DRONE_BANK_THRESH, DRONE_BANK_SLOPE, DRONE_BANK_NPARAM };     /* its trigger (Kevin, 2026-12-18): see DRONE_TRIG_OFF */
enum { DRONE_BANK_GATE, DRONE_BANK_RATCHET2, DRONE_BANK_RATCHET4, DRONE_BANK_SOFT_GATE, DRONE_BANK_TRIANGLE, DRONE_BANK_TRAPEZOID,
       DRONE_BANK_SINE, DRONE_BANK_HUMP, DRONE_BANK_EXP, DRONE_BANK_SOFT_EXP, DRONE_BANK_LOG, DRONE_BANK_SOFT_LOG,
       DRONE_BANK_RANDOM, DRONE_BANK_SOFT_RANDOM, DRONE_BANK_NSHAPE };
/* what of a bank LFO the bank moves */
enum { DRONE_BANK_TO_RATE, DRONE_BANK_TO_WIDTH, DRONE_BANK_TO_LEVEL, DRONE_BANK_TO_OFFSET, DRONE_BANK_TO_PROB, DRONE_BANK_TO_STEPS,
       DRONE_BANK_TO_TRIGS, DRONE_BANK_TO_SHIFT, DRONE_BANK_TO_LOOP, DRONE_BANK_TO_NAP, DRONE_BANK_TO_WAKE, DRONE_BANK_TO_LSHIFT,
       DRONE_BANK_TO_PHASE, DRONE_BANK_TO_SLEW, DRONE_BANK_TO_PAD, DRONE_BANK_TO_RAND, DRONE_BANK_TO_TRIGGER, DRONE_BANK_TO_THRESH, DRONE_BANK_TO_SLOPE,
       DRONE_BANK_NCABLED };
enum { DRONE_BANK_EMPTY, DRONE_BANK_TRIG, DRONE_BANK_RANDOM_TRIG };    /* a cell of the pattern */
enum { DRONE_BANK_USE_HEIGHT = 1, DRONE_BANK_USE_CHANCE = 3, DRONE_BANK_USE_ORDER = 7 };  /* what a random number is for */
#define DRONE_BANK_RATIOS 26u
#define DRONE_BANK_SOFT_FRAMES 882u     /* a new SHAPE: the height goes to it in 20 ms at the fastest, not at once: no click */
#define DRONE_BANK_OFFSET_ZERO 100u     /* OFFSET's value for none: 0 .. 200 is -100 % .. +100 % of a full output */
#define DRONE_TEMPO_LOW 10u             /* BPM */
#define DRONE_TEMPO_HIGH 300u
#define DRONE_TEMPO_START 60u
#define DRONE_BANK_ROUTES 3u            /* a voice's cables from the bank to values of its patch */
/* what of a voice the bank moves: its pitch (all its oscillators), its LFOs' depth and speed, its level,
 * its band's HP, POSITION and LP, its string's nine values
 * (DRONE_BANKED_STRING + DRONE_STRING_...), its string's own loop's five (DRONE_BANKED_LOOP + DRONE_LOOP_...), its source's four (DRONE_BANKED_SOURCE + n),
 * then its routes, then its feedback cable's five knobs (DRONE_BANKED_FB + DRONE_FB_KNOB_...: after the routes, so that the places before them stay where they were) */
enum { DRONE_BANKED_PITCH, DRONE_BANKED_LFO_DEPTH, DRONE_BANKED_LFO_SPEED, DRONE_BANKED_LEVEL,
       DRONE_BANKED_BAND_LOW, DRONE_BANKED_BAND_SHIFT, DRONE_BANKED_BAND_HIGH, DRONE_BANKED_STRING,
       DRONE_BANKED_LOOP = DRONE_BANKED_STRING + DRONE_STRING_NCTL, DRONE_BANKED_SOURCE = DRONE_BANKED_LOOP + DRONE_LOOP_NCTL,
       DRONE_BANKED_ROUTE = DRONE_BANKED_SOURCE + DRONE_SOURCE_NCTL, DRONE_BANKED_FB = DRONE_BANKED_ROUTE + DRONE_BANK_ROUTES };
#define DRONE_NBANKED (DRONE_BANKED_FB + DRONE_FB_NKNOB)
#define DRONE_BANK_ROUTE_REACH 254      /* the most a route can move its value each way: twice its whole range */

static const param_spec_t drone_param_spec[DRONE_NPARAM] = {
    [DRONE_LEVEL] = { 127, 4, 32 },             /* a quarter: all the voices at once stay below the sum's flat top */
    [DRONE_FADE] = { 127, 4, 96 },              /* on and off in 5 ms .. 6 s */
};
/* a voice's level as a fader's place (`level_log`: the instrument's GAIN): 0 silent, then 0.39 dB a place to 0 dB at DRONE_FADER_UNITY, as drone_fader_q8, and on by the same
 * 0.39 dB a place to 24 dB above it at DRONE_FADER_TOP. What moves it (an LFO) takes it up to 0 dB, and above that no further than its knob is: a patch with its GAIN
 * at 0 dB or less never goes over 0 dB */
#define DRONE_FADER_UNITY 127u
#define DRONE_FADER_TOP 188u
static inline uint32_t drone_fader_room(uint32_t place)     /* the highest place that an LFO takes a GAIN of `place` to */
{
    return place < DRONE_FADER_UNITY ? DRONE_FADER_UNITY : place < DRONE_FADER_TOP ? place : DRONE_FADER_TOP;
}
static const param_spec_t drone_lfo_spec[DRONE_LFO_NPARAM] = {
    [DRONE_LFO_SPEED] = { 127, 2, 40 },         /* one cycle in 63 s .. 1/24 s, 12 steps to twice as fast; 40: 6 s */
    [DRONE_LFO_WAVE] = { DRONE_LFO_NWAVE - 1, 1, DRONE_LFO_SINE },
    [DRONE_LFO_DEPTH] = { 127, 4, 127 },        /* all of it: its cables say how far it moves a value */
};
/* a block's parameters; top 0: the block has no such parameter. The pitch in semitones, as MIDI numbers them: 42 is
 * F sharp 2, 92.5 Hz; the fine tuning half a semitone down .. up, 64 is in tune; a phase distortion wave's amount, 0 a sine (drone_pd_knee ..);
 * the cutoff 20 Hz .. 7 kHz, 15 steps an octave */
static const param_spec_t drone_block_spec[DRONE_NBLOCK][DRONE_BLOCK_NPARAM] = {
    /* the PD amount starts at 0, so that a VCO made at its start has the bytes it had before there was one */
    [DRONE_BLOCK_VCO] = { [DRONE_VCO_PITCH] = { 127, 1, 42 }, [DRONE_VCO_FINE] = { 127, 1, 64 }, [DRONE_VCO_PD] = { 127, 4, 0 } },
    [DRONE_BLOCK_VCF] = { [DRONE_VCF_CUTOFF] = { 127, 2, 90 }, [DRONE_VCF_RESONANCE] = { 127, 4, 0 } },
    [DRONE_BLOCK_VCA] = { [DRONE_VCA_LEVEL] = { 127, 4, 127 } },
    /* an FX block does nothing now (the sound goes through it); its values stay for the screen, which draws the end of the chain's reverb as one */
    [DRONE_BLOCK_FX] = { [DRONE_FX_MIX] = { 127, 4, 64 }, [DRONE_FX_DECAY] = { 127, 4, 64 }, [DRONE_FX_TONE] = { 127, 4, 64 } },
};
/* a block's kind: the VCO's wave, the VCF's filter; top 0: the block is of one kind only */
static const param_spec_t drone_block_kind_spec[DRONE_NBLOCK] = {
    [DRONE_BLOCK_VCO] = { DRONE_NWAVE - 1, 1, DRONE_SAW }, [DRONE_BLOCK_VCF] = { DRONE_NFILTER - 1, 1, DRONE_LADDER },
};
static const param_spec_t drone_block_type_spec = { DRONE_NBLOCK - 1, 1, DRONE_BLOCK_NONE };
/* the string's values at a start: the bow as the string had it (PRESS a force of a half, SPEED 1/8, POINT 1/8), BOUNCE 40 % (51 of 127), RING about 4 s,
 * BRIGHT about 3.6 kHz */
#define DRONE_STRING_RING_START 78
#define DRONE_STRING_BRIGHT_START 79
#define DRONE_STRING_BOUNCE_START 51
static const param_spec_t drone_string_spec[DRONE_STRING_NCTL] = {
    [DRONE_STRING_PRESS] = { 127, 4, 64 }, [DRONE_STRING_SPEED] = { 127, 4, 64 }, [DRONE_STRING_POINT] = { 127, 4, 64 },
    [DRONE_STRING_BOUNCE] = { 127, 4, DRONE_STRING_BOUNCE_START },
    [DRONE_STRING_RING] = { 127, 4, DRONE_STRING_RING_START }, [DRONE_STRING_BRIGHT] = { 127, 4, DRONE_STRING_BRIGHT_START },
    [DRONE_STRING_STRUCTURE] = { 127, 4, 64 },
    [DRONE_STRING_TUNE] = { 127, 4, 64 },                           /* no effect: the sympathetic strings are gone */
    [DRONE_STRING_SYMPA] = { 127, 4, 0 },
};
static const param_spec_t drone_loop_spec[DRONE_LOOP_NCTL] = {
    [DRONE_LOOP_FEEDBACK] = { 127, 4, 0 },                          /* off: the loop does no work */
    [DRONE_LOOP_COMB] = { 127, 4, 0 },
    [DRONE_LOOP_COMB_FREQ] = { 127, 4, 51 },                        /* 184 Hz: the octave of the string's start, pitch 42 */
    [DRONE_LOOP_CUTOFF] = { 127, 4, 127 },                          /* no cut */
    [DRONE_LOOP_RESONANCE] = { 127, 4, 0 },
};
static const param_spec_t drone_loop_source_spec = { DRONE_VOICES, 1, DRONE_LOOP_SELF };       /* a choice: SELF, then a voice a click */
/* the source's four at a start, the same for the three, where each one sounds from its first frame and keeps moving: RUNGLER's B at 1.9 Hz, a rung of up to 25 semitones, LOOP
 * 54 %, half the exclusive-or; METAL a string a quarter of the way to the bar, ringing 3 s, 42 hits a second, half hard; FORMULA's t*(t>>A|t>>B) with A 10 and B 8, a loop of
 * 65536 steps (8 s at 125 Hz) */
#define DRONE_SOURCE1_START 31
#define DRONE_SOURCE2_START 87
#define DRONE_SOURCE3_START 68
#define DRONE_SOURCE4_START 64
static const param_spec_t drone_source_spec[DRONE_SOURCE_NCTL] = {
    { 127, 4, DRONE_SOURCE1_START }, { 127, 4, DRONE_SOURCE2_START }, { 127, 4, DRONE_SOURCE3_START }, { 127, 4, DRONE_SOURCE4_START },
};
/* how far an LFO with its amount at the top moves a block's value each way, in the value's own steps: an octave of
 * pitch, the whole PD amount, four octaves of cutoff, the whole resonance, the whole level. 0: the LFOs do not move it */
static const uint8_t drone_block_reach[DRONE_NBLOCK][DRONE_BLOCK_NPARAM] = {
    [DRONE_BLOCK_VCO] = { [DRONE_VCO_PITCH] = 12, [DRONE_VCO_PD] = 127 },
    [DRONE_BLOCK_VCF] = { [DRONE_VCF_CUTOFF] = 64, [DRONE_VCF_RESONANCE] = 127 },
    [DRONE_BLOCK_VCA] = { [DRONE_VCA_LEVEL] = 127 },
    [DRONE_BLOCK_FX] = { [DRONE_FX_MIX] = 127 },
};
#define DRONE_OUT_REACH 127
/* an LFO's speed: two octaves each way (12 steps are twice as fast); its depth: all of it */
static const uint8_t drone_lfo_cable_reach[DRONE_LFO_NCABLED] = { [DRONE_LFO_TO_SPEED] = 24, [DRONE_LFO_TO_DEPTH] = 127 };
static const param_spec_t drone_fb_spec[DRONE_FB_NPARAM] = {
    [DRONE_FB_FROM] = { DRONE_SLOTS - 1, 1, 0 },    /* after this place's block */
    [DRONE_FB_TO] = { DRONE_SLOTS - 1, 1, 0 },      /* before this place's block */
    [DRONE_FB_LEVEL] = { 127, 4, 0 },               /* 0: no feedback; 64: as loud as it came; 127: twice */
    [DRONE_FB_TIME] = { 255, 4, 16 },               /* 16 frames and this many more: 0.36 .. 6.1 ms; 16: 0.7 ms */
};
/* the cable's knobs (DRONE_FB_KNOB_...): TIME's whole frames as fb[DRONE_FB_TIME] (its fine part apart, DRONE_FB_FINE), CUTOFF the filters' (20 Hz * 2^(value / 15)), 100 (2 kHz) at its start,
 * RESONANCE the filters', POLARITY a switch (0 +, 1 upside down), FILTER a list (OFF, LADDER, MS-20, POLIVOKS, WASP), OFF at its start */
static const param_spec_t drone_fb_knob_spec[DRONE_FB_NKNOB] = {
    [DRONE_FB_KNOB_TIME] = { 255, 4, 16 }, [DRONE_FB_KNOB_CUTOFF] = { 127, 4, 100 }, [DRONE_FB_KNOB_RESONANCE] = { 127, 4, 0 }, [DRONE_FB_KNOB_POLARITY] = { 1, 1, 0 },
    [DRONE_FB_KNOB_FILTER] = { DRONE_NFILTER, 1, DRONE_FB_FILTER_OFF },
};
/* how far a cable at 100 at full output moves each, in its steps: their whole range (FILTER over its whole list). TIME's steps are 1/16 frame: the whole frames and the fine part as one number */
static const uint16_t drone_fb_knob_reach[DRONE_FB_NKNOB] = {
    [DRONE_FB_KNOB_TIME] = DRONE_FB_TIME_TOP, [DRONE_FB_KNOB_CUTOFF] = 127, [DRONE_FB_KNOB_RESONANCE] = 127, [DRONE_FB_KNOB_POLARITY] = 1, [DRONE_FB_KNOB_FILTER] = DRONE_NFILTER,
};
static const param_spec_t drone_send_spec = { 127, 4, 32 };     /* a voice's send to the reverb */
#define DRONE_DIS_CUTOFF_REACH 48       /* a disruptor into a voice's CUTOFF, all of it at a full sample: every filter's cutoff this many steps up, 3 octaves */
static const param_spec_t drone_dis_spec[DRONE_DISRUPTORS][DRONE_DIS_NPARAM] = {
    [DRONE_DIS_NOISE] = {
        [DRONE_NOISE_RATE] = { 127, 4, 127 },   /* a new value 0.7 times a second .. every frame, 8 steps to twice as often */
        [DRONE_NOISE_BITS] = { 11, 1, 11 },     /* 1 .. 12 bits */
        [DRONE_NOISE_DUST] = { 127, 4, 0 },     /* how many values are left out: none .. nearly all */
    },
    [DRONE_DIS_CHOP] = {
        [DRONE_CHOP_RATE] = { 127, 2, 55 },     /* 0.26 .. 391 pulses a second, 12 steps to twice as fast; 55: 6 a second */
        [DRONE_CHOP_WIDTH] = { 127, 4, 63 },    /* open 1/128 of the cycle .. all of it; 63: half */
        [DRONE_CHOP_SKIP] = { 127, 4, 0 },      /* how many pulses are left out: none .. nearly all */
    },
    [DRONE_DIS_RING] = {
        [DRONE_RING_FREQ] = { 127, 1, 57 },     /* a semitone a step, as an oscillator's pitch: 8.2 Hz .. 12.5 kHz; 57: 220 Hz */
        [DRONE_RING_FOLD] = { 127, 4, 0 },      /* the sine as it is .. four times its height, folded back */
        [DRONE_RING_DRIFT] = { 127, 4, 0 },     /* how far its frequency wanders: not .. an octave each way */
    },
};
static const param_spec_t drone_dis_send_spec = { 127, 4, 0 };          /* a voice's amount of a disruptor; 0: none */
static const param_spec_t drone_to_spec = { DRONE_NTO - 1, 1, DRONE_TO_SOUND };
static const param_spec_t drone_reverb_spec[DRONE_REVERB_NPARAM] = {
    [DRONE_REVERB_DECAY] = { 127, 4, 64 },      /* down to a thousandth in 0.3 s .. 30 s; 64: 3 s */
    [DRONE_REVERB_TONE] = { 127, 4, 64 },       /* the tail's highs: lost above 1 kHz .. all kept */
    [DRONE_REVERB_RETURN] = { 127, 4, 127 },
};

static const param_spec_t drone_delay_spec[DRONE_DELAY_NPARAM] = {
    [DRONE_DELAY_TIME] = { 255, 4, 152 },       /* 1 ms .. 0.99 s, small steps at the short end; 152: 0.35 s */
    [DRONE_DELAY_REPEATS] = { 127, 4, 64 },     /* what goes back in: none .. a little more than all, so it goes on */
    [DRONE_DELAY_TONE] = { 127, 4, 100 },       /* the echoes' highs, as the reverb's tone */
    [DRONE_DELAY_LEVEL] = { 127, 4, 0 },        /* the echoes heard, and into the reverb; 0: no delay */
};
static const param_spec_t drone_comp_spec[DRONE_COMP_NPARAM] = {
    [DRONE_COMP_THRESHOLD] = { 127, 4, 95 },    /* 48 dB below a full sample .. a full sample, 3/8 dB a step; 95: -12 dB */
    [DRONE_COMP_RATIO] = { 127, 4, 0 },         /* how much of what is above the threshold it takes away: 0 none (1 to 1),
                                                 * 64 half (2 to 1), 127 all (a limiter) */
    [DRONE_COMP_RELEASE] = { 127, 4, 64 },      /* 20 ms .. 2 s for the gain to come back up 20 dB; 64: 0.2 s */
    [DRONE_COMP_GAIN] = { 127, 4, 0 },          /* louder after it: 0 .. 24 dB */
};
static const param_spec_t drone_duck_spec[DRONE_DUCK_NPARAM] = {
    [DRONE_DUCK_ATTACK] = { 127, 4, 5 },        /* the way down: 1 ms .. 100 ms (drone_duck_attack_ms); 5: 5 ms */
    [DRONE_DUCK_HOLD] = { 127, 4, 10 },         /* down for 0 .. 508 ms (drone_duck_hold_ms); 10: 40 ms */
    [DRONE_DUCK_RELEASE] = { 127, 4, 64 },      /* the way back up: 20 ms .. 2 s, the compressor's times (drone_release_ms); 64: 0.2 s */
    [DRONE_DUCK_DEPTH] = { 127, 4, 127 },       /* how much of each voice's own amount a hit takes: none .. all (drone_duck_depth_percent) */
};
#define DRONE_DUCK_FULL (1u << 22)     /* the envelope at the bottom: 2^22 keeps a call's frames (256) times it under 2^32 */
enum { DRONE_DUCK_IDLE, DRONE_DUCK_ATTACK_STAGE, DRONE_DUCK_HOLD_STAGE, DRONE_DUCK_RELEASE_STAGE };
#define DRONE_DUCK_RATE 44118u          /* frames a second */
#define DRONE_DUCK_DB 50u               /* a voice's amount, 0 .. 127: how far a hit pulls it down, a fader's law: 0.39 dB a place, 0 is OFF, 127 is 50 dB */
static uint32_t drone_duck_attack_ms(uint32_t place) { return 1u + ((place & 127u) * 99u + 63u) / 127u; }
static uint32_t drone_duck_hold_ms(uint32_t place) { return (place & 127u) * 4u; }
static uint32_t drone_duck_depth_percent(uint32_t place) { return ((place & 127u) * 100u + 63u) / 127u; }
static uint32_t drone_duck_db(uint32_t amount) { return ((amount & 127u) * DRONE_DUCK_DB + 63u) / 127u; }      /* a voice's amount in dB, rounded */
static const param_spec_t drone_dj_knob_spec[DRONE_DJ_NKNOB] = {
    [DRONE_DJ_KNOB_FILTER] = { 2 * DRONE_DJ_MIDDLE, 4, DRONE_DJ_MIDDLE },   /* 0: the low-pass at 20 Hz; the middle: no cut; 128: the high-pass at 20 kHz */
    [DRONE_DJ_KNOB_LOW_RES] = { 127, 4, 0 },    /* the low-pass's resonance: flat (a Butterworth's) .. a wide peak of 22 dB at the cut */
    [DRONE_DJ_KNOB_HIGH_RES] = { 127, 4, 0 },   /* the high-pass's */
};
/* a voice's HOWL (drone_voice_controls_t's `howl`, drone_howl_frame): a feedback effect after its GAIN. MIX (0: no howl; then how much of the howl is added over the voice), PITCH
 * (-24 .. +24 semitones from the voice's FREQ, the whole semitones in `howl`, and the part of a semitone above them in `howl_fine`, 1/128 of one, as FREQ is turned), FEEDBACK (0 .. 127 %: over 100 it sings with no end), DETUNE (a second read of its line, up to 50 cents higher), CUTOFF (its
 * low-pass, 20 Hz * 2^(value / 15), the filters' law), RESONANCE and FOLD (a wave folder, drone_folded's) */
enum { DRONE_HOWL_MIX, DRONE_HOWL_PITCH, DRONE_HOWL_FEEDBACK, DRONE_HOWL_DETUNE, DRONE_HOWL_CUTOFF, DRONE_HOWL_RESONANCE, DRONE_HOWL_FOLD, DRONE_HOWL_NPARAM };
#define DRONE_HOWL_PITCH_MIDDLE 24      /* PITCH's place for the voice's FREQ itself */
#define DRONE_HOWL_PITCH_TOP (2u * DRONE_HOWL_PITCH_MIDDLE * 128u)     /* PITCH whole, whole semitones and fine, in 1/128 semitone: 0 .. 6144, 3072 the voice's FREQ; at 6144 the fine is 0 */
#define DRONE_HOWLS 2u                  /* the howls of the whole instrument: a voice takes one while its MIX is up (drone_howls_give) */
#define DRONE_HOWL_LINE 5400u           /* a howl's line: its longest cycle, pitch 0 (8.18 Hz, 5396.2 frames), and two frames to read between (10.8 KB) */
static const param_spec_t drone_howl_spec[DRONE_HOWL_NPARAM] = {
    [DRONE_HOWL_MIX] = { 127, 4, 0 },                   /* 0: no howl */
    [DRONE_HOWL_PITCH] = { 2 * DRONE_HOWL_PITCH_MIDDLE, 1, DRONE_HOWL_PITCH_MIDDLE },    /* the whole semitones; the part of one is `howl_fine`, turned as FREQ is (panel_pitch_turned) */
    [DRONE_HOWL_FEEDBACK] = { 127, 4, 90 },             /* the percent itself: 90 %, an echo that rings */
    [DRONE_HOWL_DETUNE] = { 127, 4, 0 },                /* 0: one read; then the second read 0.4 .. 50 cents higher */
    [DRONE_HOWL_CUTOFF] = { 127, 4, 100 },              /* 20 Hz .. 7 kHz; 100: 2 kHz */
    [DRONE_HOWL_RESONANCE] = { 127, 4, 0 },
    [DRONE_HOWL_FOLD] = { 127, 4, 0 },                  /* off .. 8.9 times higher, folded back */
};
/* a howl's LFO (drone_voice_controls_t's `howl_lfo`, drone_howl_values): a triangle that moves its CUTOFF up and down, so that the loop does not sit on one peak
 * (Kevin, 2026-12-05: "subtle to prevent the feedback to self oscillating"). SPEED is the bank LFOs' (62.6 s .. 1/24 s a cycle); AMOUNT 0 is none, 127 an octave each way
 * (DRONE_HOWL_LFO_REACH steps of the cutoff). Macro Craft's for now: the panel and the save have no place for it, so a voice of the FM-1 has it at 0 (style_patch) */
enum { DRONE_HOWL_LFO_SPEED, DRONE_HOWL_LFO_AMOUNT, DRONE_HOWL_LFO_NPARAM };
#define DRONE_HOWL_LFO_REACH 15         /* the cutoff's steps at AMOUNT 127: an octave */
static const param_spec_t drone_howl_lfo_spec[DRONE_HOWL_LFO_NPARAM] = {
    [DRONE_HOWL_LFO_SPEED] = { 127, 2, 64 },            /* 64: 1.6 s a cycle */
    [DRONE_HOWL_LFO_AMOUNT] = { 127, 4, 0 },            /* 0: no LFO */
};

/* A bank LFO's values. Each is one byte, which the audio interrupt reads at once. TRIGS and WAKE are 1 or more: the
 * engine takes 0 as 1 */
static const param_spec_t drone_bank_spec[DRONE_BANK_NPARAM] = {
    [DRONE_BANK_RATE] = { 127, 2, 40 },         /* free: as an LFO's speed, one cycle in 63 s .. 1/24 s; 40: 6 s */
    [DRONE_BANK_RATIO] = { DRONE_BANK_RATIOS - 1, 1, 13 },  /* synced: drone_bank_times cycles in drone_bank_beats beats; 13: 1 beat */
    [DRONE_BANK_SHAPE] = { DRONE_BANK_NSHAPE - 1, 1, DRONE_BANK_SINE },
    [DRONE_BANK_WIDTH] = { 100, 5, 50 },        /* the shape's own: see drone_bank_shape */
    [DRONE_BANK_LEVEL] = { 100, 5, 100 },       /* the output: the height times LEVEL %, */
    [DRONE_BANK_OFFSET] = { 200, 5, DRONE_BANK_OFFSET_ZERO },   /* and OFFSET - 100 % of a full output */
    [DRONE_BANK_PHASE] = { 127, 4, 0 },         /* PHASE / 128 of a cycle on */
    [DRONE_BANK_SLEW] = { 127, 4, 0 },          /* 0: none; 127: a full swing takes a whole cycle */
    [DRONE_BANK_RANGE] = { 1, 1, 0 },           /* 0: down and up; 1: up only */
    [DRONE_BANK_SYNC] = { 1, 1, 0 },            /* 1: locked to the clock */
    [DRONE_BANK_PROB] = { 100, 5, 100 },        /* the chance a step plays, in % */
    [DRONE_BANK_STEPS] = { 16, 1, 0 },          /* the pattern's cells; 0: no pattern, every step plays */
    [DRONE_BANK_TRIGS] = { 16, 1, 4 },          /* how many of them are trigs: 1 .. STEPS */
    [DRONE_BANK_PAD] = { 8, 1, 0 },             /* empty cells after them */
    [DRONE_BANK_RAND] = { 8, 1, 0 },            /* empty cells made trigs, in an order fixed for each LFO */
    [DRONE_BANK_SHIFT] = { 15, 1, 0 },          /* the trigs so many cells later */
    [DRONE_BANK_LOOP] = { 32, 1, 0 },           /* beats (synced) or cycles (free), then it starts again; 0: no loop */
    [DRONE_BANK_NAP] = { 8, 1, 0 },             /* with a loop: so many loops it rests; 0: none */
    [DRONE_BANK_WAKE] = { 8, 1, 1 },            /* and so many before them it plays: 1 .. 8 */
    [DRONE_BANK_LSHIFT] = { 8, 1, 0 },          /* the rests so many loops earlier */
    [DRONE_BANK_TRIGGER] = { DRONE_TRIG_N - 1, 1, DRONE_TRIG_OFF },     /* what starts its cycle again at its PHASE: none, an LFO, a SEQ or the kick's */
    [DRONE_BANK_THRESH] = { 200, 5, DRONE_THRESH_ZERO },                /* an LFO as its trigger: where it trigs, 0 .. 200 is -100 % .. +100 % of a full output */
    [DRONE_BANK_SLOPE] = { 1, 1, DRONE_SLOPE_RISE },                    /* and on which way: going up past THRESH, or down */
};
/* the range a shape starts with: 1 down and up, 0 up only (the panel sets RANGE from it when the SHAPE changes) */
static const uint8_t drone_bank_both_ways[DRONE_BANK_NSHAPE] = {
    [DRONE_BANK_GATE] = 1, [DRONE_BANK_SOFT_GATE] = 1, [DRONE_BANK_TRIANGLE] = 1, [DRONE_BANK_TRAPEZOID] = 1,
    [DRONE_BANK_SINE] = 1, [DRONE_BANK_RANDOM] = 1, [DRONE_BANK_SOFT_RANDOM] = 1,
};
/* the value each of the bank's cables onto a bank LFO moves, and how far an amount of 100 at full output moves it: its
 * rate two octaves each way (12 steps are twice as fast), OFFSET half its range, the others their whole range */
static const uint8_t drone_bank_cabled_param[DRONE_BANK_NCABLED] = {
    DRONE_BANK_RATE, DRONE_BANK_WIDTH, DRONE_BANK_LEVEL, DRONE_BANK_OFFSET, DRONE_BANK_PROB, DRONE_BANK_STEPS, DRONE_BANK_TRIGS,
    DRONE_BANK_SHIFT, DRONE_BANK_LOOP, DRONE_BANK_NAP, DRONE_BANK_WAKE, DRONE_BANK_LSHIFT,
    DRONE_BANK_PHASE, DRONE_BANK_SLEW, DRONE_BANK_PAD, DRONE_BANK_RAND, DRONE_BANK_TRIGGER, DRONE_BANK_THRESH, DRONE_BANK_SLOPE,
};
static const uint8_t drone_bank_cable_reach[DRONE_BANK_NCABLED] = {
    [DRONE_BANK_TO_RATE] = 24, [DRONE_BANK_TO_WIDTH] = 100, [DRONE_BANK_TO_LEVEL] = 100, [DRONE_BANK_TO_OFFSET] = 100,
    [DRONE_BANK_TO_PROB] = 100, [DRONE_BANK_TO_STEPS] = 16, [DRONE_BANK_TO_TRIGS] = 15, [DRONE_BANK_TO_SHIFT] = 15,
    [DRONE_BANK_TO_LOOP] = 32, [DRONE_BANK_TO_NAP] = 8, [DRONE_BANK_TO_WAKE] = 7, [DRONE_BANK_TO_LSHIFT] = 8,
    [DRONE_BANK_TO_PHASE] = 127, [DRONE_BANK_TO_SLEW] = 127, [DRONE_BANK_TO_PAD] = 8, [DRONE_BANK_TO_RAND] = 8,
    [DRONE_BANK_TO_TRIGGER] = DRONE_TRIG_N - 1, [DRONE_BANK_TO_THRESH] = 200, [DRONE_BANK_TO_SLOPE] = 1,
};
/* and a voice's: its pitch an octave each way (in semitones), its LFOs' depth, its level,
 * its band's three values, its string's nine, its loop's five and its source's four their whole range, its LFOs' speed 48 steps each way: 16 times
 * slower or faster, less the voice's limits (bank_low, bank_high) */
static const uint8_t drone_banked_reach[DRONE_BANKED_ROUTE] = {
    [DRONE_BANKED_PITCH] = 12, [DRONE_BANKED_LFO_DEPTH] = 127, [DRONE_BANKED_LFO_SPEED] = 48,
    [DRONE_BANKED_LEVEL] = 127, [DRONE_BANKED_BAND_LOW] = 127, [DRONE_BANKED_BAND_SHIFT] = 127,
    [DRONE_BANKED_BAND_HIGH] = 127, [DRONE_BANKED_STRING + DRONE_STRING_PRESS] = 127, [DRONE_BANKED_STRING + DRONE_STRING_SPEED] = 127,
    [DRONE_BANKED_STRING + DRONE_STRING_POINT] = 127, [DRONE_BANKED_STRING + DRONE_STRING_BOUNCE] = 127,
    [DRONE_BANKED_STRING + DRONE_STRING_RING] = 127, [DRONE_BANKED_STRING + DRONE_STRING_BRIGHT] = 127,
    [DRONE_BANKED_STRING + DRONE_STRING_STRUCTURE] = 127,
    [DRONE_BANKED_STRING + DRONE_STRING_TUNE] = 127,
    [DRONE_BANKED_STRING + DRONE_STRING_SYMPA] = 127,
    [DRONE_BANKED_LOOP + DRONE_LOOP_FEEDBACK] = 127, [DRONE_BANKED_LOOP + DRONE_LOOP_COMB] = 127, [DRONE_BANKED_LOOP + DRONE_LOOP_COMB_FREQ] = 127,
    [DRONE_BANKED_LOOP + DRONE_LOOP_CUTOFF] = 127, [DRONE_BANKED_LOOP + DRONE_LOOP_RESONANCE] = 127,
    [DRONE_BANKED_SOURCE + 0] = 127, [DRONE_BANKED_SOURCE + 1] = 127, [DRONE_BANKED_SOURCE + 2] = 127, [DRONE_BANKED_SOURCE + 3] = 127,
};
/* a synced LFO's ratio: so many cycles (times) in so many beats, from slow to fast. One cycle in 32 .. 2 beats; 2 in
 * 3, 5 in 7, 3 in 4; 1 beat; 4 in 3, 7 in 5, 3 in 2; then 2 .. 16 cycles a beat */
static const uint8_t drone_bank_beats[DRONE_BANK_RATIOS] = { 32, 24, 16, 12, 8, 7, 5, 4, 3, 2, 3, 7, 4, 1, 3, 5, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
static const uint8_t drone_bank_times[DRONE_BANK_RATIOS] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 5, 3, 1, 4, 7, 3, 2, 3, 4, 5, 6, 7, 8, 12, 16 };
/* V0.38's twelve ratios (32, 16, 8, 4, 3, 2 beats, 1 beat, x2, x3, x4, x8, x16), each one's place in the list now:
 * for a saved record of before */
static const uint8_t drone_bank_ratio_of_12[12] = { 0, 2, 4, 7, 8, 9, 13, 17, 18, 19, 23, 25 };

/* ---- the envelopes (ENV 1 .. 12, Kevin's D27 and D28, 2026-12-07): global as the bank's LFOs, each one an ADSR that its TRIGGER trigs ----
 * Kevin, 2026-12-18: "I no longer want an integrated sequencer inside the envelopes. The envelopes will be triggered either by LFOs or by sequencers". TRIGGER (DRONE_TRIG_...): OFF; a bank
 * LFO, where its output goes past THRESH on its SLOPE between the call before and this call (drone_trig_cross, at the frame between the two); a SEQ (SEQ 1 .. 12, DRONE_SEQS) or the
 * kick's sequencer, at each of its hits. GATE (his D3): OPEN, the gate stays open while the source holds it (an LFO: until it goes back past THRESH, by DRONE_TRIG_BAND; a sequencer:
 * its hit's GATE, the same as the kick takes for its TAIL: the gate itself is the same at any TAIL); TRIG, a trig only (the ATTACK, then the RELEASE). OFF trigs nothing, and an envelope that was running goes on to its end. A trig starts the
 * ATTACK from where the level is (no jump), then:
 *   ATTACK   from that level to the top, in the ATTACK's time (from 0 the whole time; a retrig higher up the same time, on a gentler slope)
 *   DECAY    from the top to the SUSTAIN level, in the DECAY's time
 *   SUSTAIN  0 .. 100 % of the top, held while the gate is open
 *   RELEASE  from where the level is to 0, in the RELEASE's time, when the gate lets go, but never before the ATTACK is at the top
 * Each of the ATTACK, the DECAY and the RELEASE has a CURVE (his D7: "both, can go from exp to log"), 0 .. 127: 64 a straight line (DRONE_ENV_LIN, the envelope of before, to the sample),
 * above it toward EXP, below toward LOG (drone_env_curve_q15). EXP: the level follows an exponential of time, so a stage that rises starts slow and ends fast, one that falls falls
 * fast, then slowly; LOG is its mirror; at 0 and 127 an exponential of e^6 over the stage. A stage takes its CURVE at its start, and ends at its level on its frame with any curve.
 * A time is 1 ms * 10000^(knob / 127): 1 ms .. 10 s, exponential across the knob (drone_env_frames). Its output is 0 .. 1
 * (DRONE_ENV_FULL). It goes on a piece of DRONE_ENV_PIECE frames at a time while a voice that sounds takes it (its level at each piece's end: drone_t's
 * `env_at`), and a whole call at a time when none does (the screen still follows it: the same levels, as each piece ends where the whole call does).
 * Its eleven knobs each take the bank's LFOs and the envelopes, three cables a knob (`env_mod`, knob.h): cable k onto value k */
#define DRONE_ENVS 12u
enum { DRONE_ENV_ATTACK, DRONE_ENV_DECAY, DRONE_ENV_SUSTAIN, DRONE_ENV_RELEASE, DRONE_ENV_ATTACK_CURVE, DRONE_ENV_DECAY_CURVE, DRONE_ENV_RELEASE_CURVE,
       DRONE_ENV_TRIGGER, DRONE_ENV_THRESH, DRONE_ENV_SLOPE, DRONE_ENV_GATE, DRONE_ENV_NPARAM };
#define DRONE_ENV_NCABLED 11u           /* an envelope's knobs that take cables: all of them, k is value k */
_Static_assert(DRONE_ENV_NCABLED == DRONE_ENV_NPARAM, "a cable onto each of its values, in their order");
enum { DRONE_ENV_IDLE, DRONE_ENV_ATTACK_STAGE, DRONE_ENV_DECAY_STAGE, DRONE_ENV_SUSTAIN_STAGE, DRONE_ENV_RELEASE_STAGE };
enum { DRONE_GATE_OPEN, DRONE_GATE_TRIG };      /* GATE: held as the source holds it, or a trig only */
#define DRONE_ENV_LIN 64u               /* a CURVE's value for a straight line */
#define DRONE_ENV_FULL (1 << 24)        /* the level at the top: a step of it a frame, times a call's frames, stays under 2^31 */
#define DRONE_ENV_PIECE 32u             /* a used envelope goes on this many frames at a time: 0.73 ms */
#define DRONE_ENV_POINTS (DRONE_BLOCK_FRAMES / DRONE_ENV_PIECE + 1u)     /* its level at a call's start and at each piece's end */
#define DRONE_ENV_NO_TRIG 0xFFFFFFFFu
#define DRONE_ENV_HELD 0xFFFFFFFFu      /* a gate that an LFO holds open: it lets go where the LFO goes back past THRESH */
#define DRONE_ENV_LET_GO 0xFFFFFFFEu    /* drone_env_span's `gate` for no trig, but the gate letting go at its frame */
static const param_spec_t drone_env_spec[DRONE_ENV_NPARAM] = {
    [DRONE_ENV_ATTACK] = { 127, 4, 34 },        /* 12 ms */
    [DRONE_ENV_DECAY] = { 127, 4, 73 },         /* 199 ms */
    [DRONE_ENV_SUSTAIN] = { 100, 5, 60 },       /* % of the top */
    [DRONE_ENV_RELEASE] = { 127, 4, 79 },       /* 308 ms */
    [DRONE_ENV_ATTACK_CURVE] = { 127, 4, DRONE_ENV_LIN }, [DRONE_ENV_DECAY_CURVE] = { 127, 4, DRONE_ENV_LIN }, [DRONE_ENV_RELEASE_CURVE] = { 127, 4, DRONE_ENV_LIN },
    [DRONE_ENV_TRIGGER] = { DRONE_TRIG_N - 1, 1, DRONE_TRIG_SEQ },     /* SEQ 1 for ENV 1: each envelope's start is the SEQ of its own number (drone_env_start) */
    [DRONE_ENV_THRESH] = { 200, 5, DRONE_THRESH_ZERO },
    [DRONE_ENV_SLOPE] = { 1, 1, DRONE_SLOPE_RISE },
    [DRONE_ENV_GATE] = { 1, 1, DRONE_GATE_OPEN },
};
/* envelope e's value p at its start: its TRIGGER the SEQ of its own number, the others drone_env_spec's */
static uint32_t drone_env_start(uint32_t e, uint32_t p)
{
    return drone_env_spec[p].start + (p == DRONE_ENV_TRIGGER ? e % DRONE_SEQS : 0u);
}
/* how far an amount of 100 at full output moves each: its whole range */
static const uint8_t drone_env_cable_reach[DRONE_ENV_NCABLED] = {
    127, 127, 100, 127,                         /* ATTACK, DECAY, SUSTAIN, RELEASE */
    127, 127, 127,                              /* the three CURVEs */
    DRONE_TRIG_N - 1, 200, 1, 1,                /* TRIGGER, THRESH, SLOPE, GATE */
};
/* a SEQ's values at a start: the kick's sequencer's (kickseq_spec), but HITS 4: four on the floor at 1/16, a trig a beat, as an envelope had at its start, and GATE 99: two steps of
 * 1/16 (1/64 step x 2^(98 / 14), seqlaw_gate_length), half a beat, so that a fresh envelope (TRIGGER its SEQ, GATE OPEN) has a sustain, as it held half a beat before the triggers */
#define DRONE_SEQ_HITS_START 4u
#define DRONE_SEQ_GATE_START 99u
static uint32_t drone_seq_start(uint32_t k)
{
    return k == KICKSEQ_HITS ? DRONE_SEQ_HITS_START : k == KICKSEQ_GATE ? DRONE_SEQ_GATE_START : kickseq_spec[k].start;
}
/* a time's frames, 44118 a second: round(44.118 * 10000^(knob / 127)), 1 ms .. 10 s */
static const uint32_t drone_env_frames[128] = {
    44, 47, 51, 55, 59, 63, 68, 73, 79, 85, 91, 98, 105, 113, 122, 131, 141, 151, 163, 175,
    188, 202, 218, 234, 251, 270, 291, 313, 336, 361, 389, 418, 449, 483, 519, 558, 600, 646, 694, 746,
    803, 863, 928, 998, 1073, 1153, 1240, 1333, 1434, 1541, 1657, 1782, 1916, 2060, 2215, 2382, 2561, 2754, 2961, 3183,
    3423, 3680, 3957, 4255, 4575, 4919, 5289, 5687, 6114, 6574, 7069, 7600, 8172, 8787, 9448, 10158, 10922, 11744, 12627, 13577,
    14598, 15696, 16877, 18146, 19511, 20979, 22557, 24253, 26078, 28039, 30148, 32416, 34854, 37476, 40294, 43325, 46584, 50088, 53855, 57906,
    62262, 66945, 71980, 77395, 83216, 89475, 96205, 103441, 111222, 119588, 128583, 138254, 148653, 159835, 171857, 184783, 198682, 213627, 229695, 246972,
    265548, 285522, 306998, 330089, 354918, 381613, 410317, 441180,
};
/* a voice's VCA (D26: after its HOWL, before its mute, duck, pan and sends): its gain is its level (`vca_less`: 100 less it, so that 0 is 100 %, all of it) and the output of each of its
 * cables (`vca_mod`, knob.h: a bank LFO or an envelope, three at most) by its amount, -100 .. 100, held within 0 .. 100 % (Kevin's rule: "-100% 0 +100% * applied amount% + knob",
 * never past the knob's ends). A straight gain, from point to point of the call (drone_vca) */
#define DRONE_VCA_TOP 100u
static const param_spec_t drone_vca_spec = { DRONE_VCA_TOP, 5, DRONE_VCA_TOP };     /* the level: 0 .. 100 %, all of it at a start */

typedef struct {
    uint8_t type;                       /* DRONE_BLOCK_NONE: the chain ends here */
    uint8_t kind;
    uint8_t param[DRONE_BLOCK_NPARAM];
    int8_t amount[DRONE_BLOCK_NPARAM][DRONE_LFOS];      /* the cables: how far each LFO moves each value, -100 .. 100 */
} drone_block_controls_t;

typedef struct {                        /* a cable from the bank to one value of a patch */
    uint8_t block;                      /* the block's place; DRONE_SLOTS: the feedback cable's level */
    uint8_t param;
    int16_t reach;                      /* an amount of 100 at full output moves the value this many steps each way; 0: none */
} drone_bank_route_t;

typedef struct {
    uint8_t on;
    drone_block_controls_t block[DRONE_SLOTS];
    int8_t out_amount[DRONE_OUT_NCABLED][DRONE_LFOS];   /* a patch's cables to its level and its send */
    int8_t lfo_amount[DRONE_LFOS][DRONE_LFO_NCABLED][DRONE_LFOS];   /* and to an LFO's speed and depth: [to][what][from] */
    uint8_t fb[DRONE_FB_NPARAM];        /* a patch's feedback cable */
    int8_t fb_amount[DRONE_LFOS];       /* the LFOs' cables to the feedback's level */
    uint8_t param[DRONE_NPARAM];
    uint8_t lfo[DRONE_LFOS][DRONE_LFO_NPARAM];
    uint8_t send;                       /* to the delay (whose echoes go into the reverb) */
    uint8_t send_reverb;                /* to the reverb */
    uint8_t post;                       /* the two sends are taken after the level; 0: before it */
    uint8_t duck;                       /* how far a hit of the kick pulls it down: 0 OFF .. 127, 50 dB (drone_duck_db) */
    uint8_t muted;                      /* the mixer's mute: the level and the two sends fade to nothing at the FADE's
                                         * rate. It still runs while a heard BOW takes it (its loop's SOURCE); with none, it
                                         * rests after its fade, and starts again from nothing when it is unmuted */
    int8_t pan;                         /* -64: all to the left; 0: the centre, all of it at both sides; 64: all to the right */
    uint8_t level_log;                  /* the level is a fader's place: drone_fader_q8 gives how loud */
    /* the band at its end (drone_band): all 0, it is open and not there */
    uint8_t band_low;                   /* the low cut: 0 none, 127 at 20 kHz (20 Hz * 1000^(value / 127)) */
    uint8_t band_high_less;             /* the high cut: 127 less its place; 0 none */
    int8_t band_shift;                  /* POSITION: both cuts moved so many steps, -64 .. 63 */
    uint8_t string[DRONE_STRING_NCTL];  /* its STRING's values: DRONE_STRING_... */
    uint8_t dis[DRONE_DISRUPTORS];      /* how much of each disruptor it takes; 0: none */
    uint8_t dis_to[DRONE_DISRUPTORS];   /* DRONE_TO_...: where it takes it */
    uint8_t fold;                       /* its wave folder, after its filters (drone_fold): 0 off .. 127 */
    knob_mod_t banked_mod[DRONE_NBANKED][KNOB_MODS];    /* the cables onto each thing the bank moves (knob.h: a bank LFO or an envelope, three at most): [what] */
#define DRONE_BANKED_CABLES DRONE_BANKED_CABLES /* so that the test page's engine (local/voice_test/engine.c), which also builds on an app/ of before, sees that a voice has cables here, not rows */
    uint8_t howl_low_last;              /* the order of its howl's low-pass and wave folder (Kevin, 2026-12-09: "swap the low pass and the fold in the loop"): 0 as it was, the low-pass then the folder; 1 the folder, then the low-pass. Here, in the byte the compiler left
                                         * before bank_route */
    drone_bank_route_t bank_route[DRONE_BANK_ROUTES];       /* where the DRONE_BANKED_ROUTE cables go */
    int16_t bank_low[DRONE_NBANKED], bank_high[DRONE_NBANKED];     /* the furthest the bank moves each, down and up, in its
                                                             * steps: the room a knob has left. The two equal: no limit */
    uint8_t loop[DRONE_LOOP_NCTL];      /* its STRING's own feedback loop: DRONE_LOOP_...; all 0: off */
    uint8_t loop_source;                /* what that loop takes: DRONE_LOOP_SELF, or a voice from 1 (drone_loop_source_spec) */
    uint8_t source[DRONE_SOURCE_NCTL];  /* its RUNGLER's, METAL's or FORMULA's four values */
    uint8_t noise, noise_own[DRONE_DIS_NPARAM];     /* a noise of its own into its sound, before its chain: how much (0: none), and its RATE, BITS and DUST, as the disruptor's */
    uint8_t howl[DRONE_HOWL_NPARAM];    /* its HOWL: DRONE_HOWL_...; MIX 0: none */
    uint8_t howl_lfo[DRONE_HOWL_LFO_NPARAM];    /* its howl's LFO on the CUTOFF: DRONE_HOWL_LFO_...; AMOUNT 0: none */
    uint8_t howl_fine;                  /* its howl's PITCH above the whole semitones of `howl`, in 1/128 semitone (0 .. 127; only the low seven bits count): no step between two semitones */
    uint8_t howl_comp[DRONE_COMP_NPARAM];       /* its howl's compressor, the master's four values (drone_comp_spec): RATIO 0 and GAIN 0, none (drone_out_howled) */
    uint8_t howl_invert;                /* its howl's polarity (Kevin's D1, 2026-12-07): 0 as it was; 1 its line fed back upside down, an octave under its PITCH with its odd harmonics alone */
    uint8_t vca_less;                   /* its VCA's level, DRONE_VCA_TOP less it: 0 is 100 %, as with no VCA (drone_vca) */
    knob_mod_t vca_mod[KNOB_MODS];      /* the cables onto it: a bank LFO or an envelope, three at most */
    uint8_t noise_to;                   /* its own noise onto the frequency of its PD wave's modulator, 0 (none) .. 127, by the law of DRONE_MOD_FREQ (Kevin, 2026-12-15: "apply only to
                                         * vco 2 freq"). After the last: the bytes before it are as they were (tests/voice_patch_golden.h) */
    uint8_t pd_back;                    /* its PD RESO wave backward (Kevin, 2026-12-16: "create a switch to revert the resonance waive form, like it is backward"): 0 as it was; 1 (its low bit)
                                         * each cycle read from its end, so the sine fades in (drone_pd_reso) */
    uint8_t mod_sync;                   /* its PD wave's modulator synced to the wave, DRONE_SYNC_... (Kevin, 2026-12-16: "add on/off to sync vco 2 to 1", his D13: "Ratios only: 11
                                         * places, always locked", then "add 3option hard sync"): 0 free, as it was; RATIO: on the simple ratio of the wave's frequency nearest to
                                         * its pitch, their phases held together (drone_vco_step, drone_pd_sync); HARD: at its own pitch, started again with each cycle of the wave
                                         * (drone_pd_frame). Any other value: free */
    /* its feedback cable's own knobs (DRONE_FB_KNOB_...; Kevin, 2026-12-21, GLASS's), after the last: all 0 (FILTER OFF) is the cable as it was */
    uint8_t fb_fine;                    /* its time above the whole frames of fb[DRONE_FB_TIME], 1/16 frame (0 .. 15: its low four bits) */
    uint8_t fb_filter;                  /* the filter on what comes back: DRONE_FB_FILTER_OFF (0, as it was), or DRONE_FB_FILTER_OF(DRONE_LADDER ..); past the last, WASP */
    uint8_t fb_cutoff;                  /* its CUTOFF, 0 .. 127, the filters' law; heard with a filter alone */
    uint8_t fb_resonance;               /* its RESONANCE, 0 .. 127 */
    uint8_t fb_invert;                  /* the cable comes back upside down (its low bit) */
    /* the fine parts of its level and its two sends, 1/256 of a place each, added to param[DRONE_LEVEL], `send` and `send_reverb` before their cables (drone_voice_end), after the last: all 0 is
     * the voice as it was, to the bit. The mixer's SQUARE curve gives them (T-032 part 1; Kevin, 2026-12-22, his D6 "SQUARE", D7 "Sends and LEVEL": mixer.h's mixer_apply), so that no
     * click of a knob is dead; the whole places stay the engine's units, a level's fader places and a send's straight gain */
    uint8_t level_fine, send_fine, send_reverb_fine;
} drone_voice_controls_t;

/* a designed voice's knobs with their cables (knob.h; Kevin, 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo
 * and the envelope"). The design (design.h: Kevin's knobs from Macro Craft, which this file includes at its end, as it plays them) moves many values of the voice from each knob's place; a knob's
 * three cables move that place, each call (drone_play_start, on the first core: the two cores never run the same code in RAM at the same time). The voice's controls are whole as ever, its
 * design applied at the knobs' places (style.h's play_voice_patch). With a design here, the engine copies them (drone_t's `knobbed`) and applies again the targets that a cabled knob reaches
 * (`reached`, design.h's design_reached), each from its bytes before the design (`unmoved`), the knobs where their cables have them (design_apply_reached): only those, not the whole design
 * (Kevin's D7, 2026-12-17: "Cut it now"). With no design here (0), a voice costs one test. The places, the cables and the controls before the design are the main loop's (style.h's
 * play_voice_t, main.c's play_apply), read where they are: not copied with the controls each call. The audio interrupt runs on the core of the main loop that writes them, which does not
 * run while it does: a turn writes a byte at a time, and play_apply writes these with the interrupts off; a change between two calls is heard from the next one, as a knob's turn is */
typedef struct design design_t;
typedef struct {
    const design_t *design;             /* the voice's style's design; 0: none, the other fields are not read */
    const uint8_t *place;               /* its 64 knobs' places, 0 .. 127 (a slot is key * 4 + knob) */
    const knob_mod_t (*mod)[KNOB_MODS]; /* and their cables, three each */
    const drone_voice_controls_t *unmoved;      /* its controls before its design (style.h's play_voice_unmoved): the reached targets' bytes are taken from them */
    uint32_t reached;                   /* the targets its cabled knobs reach (design.h's design_reached): bit n, target n */
    uint16_t freq;                      /* its FREQ, 1/128 semitone: the design's FREQ knob's place */
} drone_knobs_t;
_Static_assert(KNOB_LFOS == DRONE_BANK_LFOS && KNOB_ENVS == DRONE_ENVS, "a cable's sources are the bank's LFOs and the envelopes");

/* the KICK (OP6): not a voice, a drum of its own, kick.h's engine. Its nine knobs, in the order of its page: the engine's three parts' MOD LEVELs (CLICK, BODY,
 * TEXTURE: kick.h's KICK_CLICK ..) and DRIVE, an overdrive; then a high-pass and a low-pass, each with its own resonance (HP, LP, HPQ, LPQ: the DJ filter's two cuts, a knob each); then TAIL (Kevin,
 * 2026-12-21: "even if the gate can be longer, use a decay from the trigger, but make it longer if the gate is longer, so the kick doesn't sound sustained"): how much of a hit's gate is added to the
 * time of the body's DECAY (kick.h's kick_longer), 0 to 200 % in steps of 2 %, 100 % at power-on. Each takes the bank's LFOs and the envelopes, its whole range each way. Its sequencer hits it
 * (kickseq.h: eleven knobs make its loop and its gates, which run on the bank's clock, and each takes the bank's LFOs and the envelopes as these do), or a hand */
enum { DRONE_KICK_CLICK, DRONE_KICK_BODY, DRONE_KICK_TEXTURE, DRONE_KICK_DRIVE, DRONE_KICK_HP, DRONE_KICK_LP, DRONE_KICK_HPQ, DRONE_KICK_LPQ, DRONE_KICK_TAIL, DRONE_KICK_NKNOB };
_Static_assert(DRONE_KICK_CLICK == KICK_CLICK && DRONE_KICK_BODY == KICK_BODY && DRONE_KICK_TEXTURE == KICK_TEXTURE, "the first three knobs are the engine's three parts, in its order");
static const param_spec_t drone_kick_spec[DRONE_KICK_NKNOB] = {
    [DRONE_KICK_CLICK] = { 127, 4, 64 }, [DRONE_KICK_BODY] = { 127, 4, 64 }, [DRONE_KICK_TEXTURE] = { 127, 4, 64 },
    [DRONE_KICK_DRIVE] = { 127, 4, 0 },                                     /* 0: clean */
    [DRONE_KICK_HP] = { 127, 4, 0 },                                        /* its high-pass: 0 none, 127 at 20 kHz (20 Hz * 1000^(value / 127)) */
    [DRONE_KICK_LP] = { 127, 4, 127 },                                      /* its low-pass, by the same law: 127 none, 0 at 20 Hz */
    [DRONE_KICK_HPQ] = { 127, 4, 0 }, [DRONE_KICK_LPQ] = { 127, 4, 0 },     /* each one's resonance, as the DJ filter's HPQ and LPQ */
    [DRONE_KICK_TAIL] = { 100, 4, 50 },                                     /* a step is 2 % of the gate; 50: all of it, 100 %. 0: the plain kick */
};
/* the engine's silence that lets the kick rest: 0.75 s, for its high-pass and its low-pass, whose states a rest clears. With much resonance at 20 Hz they ring on for up to
 * 0.5 s after the engine's end; then only their rounding is left (36 of 32767 at most of one, 60 of the two), which never goes, so its silence can not be waited for */
#define DRONE_KICK_QUIET_FRAMES 33088u
_Static_assert(DRONE_KICK_QUIET_FRAMES >= KICK_QUIET_FRAMES, "and the engine's own lines are empty by then");
#define DRONE_KICK_TOP_ONE (1u << 24)   /* drone_kick_top's gain of 1 */
#define DRONE_KICK_KNEE 24576u          /* and where it starts to bend the sound */
typedef struct {
    uint8_t knob[DRONE_KICK_NKNOB];
    knob_mod_t knob_mod[DRONE_KICK_NKNOB][KNOB_MODS];   /* the cables onto each (knob.h: a bank LFO or an envelope, three at most) */
    uint8_t seq[KICKSEQ_NVALUE];        /* its sequencer's fifteen values (KICKSEQ_STEPS .. KICKSEQ_DICE) */
    knob_mod_t seq_mod[KICKSEQ_NKNOB][KNOB_MODS];       /* the cables onto its twelve knobs */
    uint8_t hits;                       /* the hits by hand, counted on: a new count is a hit at the call's first frame. A count, not a flag: the
                                         * interrupt takes a copy of the controls each call, so a flag set and cleared between two would be missed */
    /* its channel of the mixer, as a voice's (drone_voice_controls_t's, with the level always a fader's place, 0 dB at most), and their fine parts, 1/256 of a place each (drone_kick_out_q8) */
    uint8_t level, send, send_reverb, post, muted;
    int8_t pan;
    uint8_t level_fine, send_fine, send_reverb_fine;
} drone_kick_controls_t;

typedef struct {
    drone_voice_controls_t voice[DRONE_VOICES];
    drone_kick_controls_t kick;
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t duck[DRONE_DUCK_NPARAM];    /* the duck's times and its depth, for all the voices */
    /* the DJ filter (drone_dj): all 0, it is not there */
    uint16_t dj_cut[DRONE_DJ_CUTS];     /* the low cut's place, 1/256 of a step: 0 none, 127 * 256 at 20 kHz (20 Hz * 1000^(step / 127));
                                         * the high cut's, that much below 20 kHz: 0 none, 127 * 256 at 20 Hz */
    uint8_t dj_res[DRONE_DJ_CUTS];      /* each cut's resonance, 0 .. 127 */
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    knob_mod_t bank_mod[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][KNOB_MODS];        /* the cables onto the bank's own LFOs' knobs (knob.h): [to][what] */
    knob_mod_t tempo_mod[KNOB_MODS];    /* and onto the tempo: 100 at full output is twice the tempo, -100 half */
    uint8_t env[DRONE_ENVS][DRONE_ENV_NPARAM];  /* the envelopes' values (drone_env_spec) */
    knob_mod_t env_mod[DRONE_ENVS][DRONE_ENV_NCABLED][KNOB_MODS];   /* the cables onto their knobs: [to][what] */
    uint8_t seq[DRONE_SEQS][KICKSEQ_NVALUE];    /* SEQ 1 .. 12's fifteen values each, as the kick's sequencer's (kickseq.h; at a start drone_seq_start) */
    knob_mod_t seq_mod[DRONE_SEQS][KICKSEQ_NKNOB][KNOB_MODS];      /* the cables onto their twelve knobs: [to][what] */
    uint16_t tempo;                    /* BPM: DRONE_TEMPO_LOW .. DRONE_TEMPO_HIGH */
    drone_key_t key;                    /* the global scale: the FREQ's note names are white in it (view.h); the engine does not take it */
    uint16_t master;                    /* 0..DRONE_MASTER_MAX */
    uint8_t stopped;                    /* PLAY/STOP: not 0 is STOP, the main loop sets it (drone_render: the sound is cut and all starts again at PLAY) */
    drone_knobs_t knobs[DRONE_VOICES];  /* each voice's designed knobs, when a cable moves one: its `voice` is then as before its design */
} drone_controls_t;

typedef struct {                        /* a value on its way to a new one, in 1/32768: values 0..65535 */
    int32_t now, step;
} drone_glide_t;

typedef struct {                        /* what one block keeps from a render to the next: an oscillator's, a filter's, a level's */
    uint32_t phase, phase_step;
    int32_t state[4];                   /* the filter's states, 256 times a 16-bit sample; a PD wave's shape (drone_pd_oscillator) */
    drone_glide_t cutoff, resonance;    /* the filter's two coefficients */
    drone_glide_t level;                /* a VCA's, 256 a step */
    uint8_t type, kind;                 /* what the states are of */
    uint8_t moving;                     /* it ran in the last block: its values glide from where they are */
    uint8_t back;                       /* a PD RESO wave: it plays backward now (drone_pd_reso) */
} drone_block_t;

typedef struct {                        /* the bow's tip, a frame at a time (drone_tip_step): where it is and how fast it goes */
    int32_t depth;                      /* its depth under the string's line, 1/2^24 of the top height: below 0 it is in the air */
    int32_t speed;                      /* its speed down, in 1/2^32 of the top height a frame */
    int32_t contact;                    /* what the string's contact pushes it back with now, in the same unit: 0 in the air */
    uint8_t touching;                   /* depth is 0 or more */
} drone_tip_t;

typedef struct {                        /* a BOW's own feedback loop (drone_loop_piece): what it keeps from a call to the next */
    int16_t ring[DRONE_FB_RING];        /* the string's sound, bent softly to a full sample: written only while the loop is on, clear when it comes back on */
    int32_t comb[DRONE_COMB_LINE];      /* the comb's line, within DRONE_DJ_TOP each way: cleared when the comb comes back from 0 */
    int32_t comb_delay, comb_delay_to, comb_delay_step;     /* its delay D, 1/65536 frame, gliding to its new one over a call */
    int32_t comb_gain, comb_gain_to, comb_gain_step;        /* its g, 1/32768, the same way; 0 and 0: the comb is off and does no work */
    uint32_t comb_at, comb_left;        /* where the next frame goes in the line; the frames left of the glide */
    int32_t cut[4];                     /* the low-pass's two filters' states, 16 times a sample (drone_band_cut) */
    int32_t cut_was;                    /* where the low-pass's place is on its way, 1/256 of a step; DRONE_BAND_TOP: no cut */
    drone_glide_t level;                /* FEEDBACK, 256 a step */
    uint16_t ring_at;                   /* where the call's first frame goes in the ring */
    uint8_t cut_on, cut_moving;         /* the low-pass cut in the last piece; it has run since the string's rest */
    uint8_t moving;                     /* the string has run since its rest: FEEDBACK glides from where it is */
    uint8_t on;                         /* the loop was on in the last call: back from off, it starts clear (drone_loop_back) */
    uint8_t source;                     /* what it takes: DRONE_LOOP_SELF (the string's own loop runs), or a voice from 1 (drone_loop_take); a change starts it clear */
} drone_loop_t;

typedef struct {                        /* a bowed string, as a waveguide: what the STRING oscillator of the string's voice (DRONE_STRING_VOICE) keeps */
    int16_t neck[DRONE_STRING_NECK];    /* the wave on its way from the bow to the nut and back, then to the bridge line */
    int16_t bridge[DRONE_STRING_BRIDGE];/* and from the bow to the bridge */
    int16_t allpass[DRONE_STRING_ALLPASS];  /* STRUCTURE's allpass, on the nut's reflection: its sum w, the wave a quarter of a period ago comes out of it */
    uint16_t neck_at, bridge_at, allpass_at;    /* where the next frame goes in each ring */
    int32_t low;                        /* the bridge's low-pass: its last output */
    int32_t mean;                       /* the wave's mean times 1024, which the output leaves out: the bow pushes one way, so the string has some */
    int32_t period;                     /* the string's, in 1/65536 frame; 0: the string is at rest */
    int32_t bow;                        /* the bow's speed now, of a full sample 32768: it glides over a call, as the period does */
    int32_t bridge_delay;               /* and the bridge's line's delay, 1/65536 frame: where the bow touches */
    int32_t structure, tau;             /* the allpass's gain g (1/2^24) and the part of the period that it delays the pitch by (1/2^24): they glide over a call as the period does */
    drone_tip_t tip;                    /* the bow's tip, on the arm that PRESS moves */
    int32_t arm;                        /* where PRESS holds it, 1/2^24 of the top height (drone_string_arm): it glides over a call, as the bow's speed does */
    int16_t hit_size;                   /* the hit's top, of a full sample 32768 */
    uint8_t hit_at;                     /* the frame of the hit that goes in next; DRONE_STRING_HIT: none */
    uint8_t slot;                       /* the place of the block that has the string; DRONE_SLOTS: none */
    drone_loop_t loop;                  /* its own feedback loop, into the bow's speed, or what it takes of another voice */
} drone_string_t;

typedef struct {                        /* the end of a voice, or of the kick (drone_out): what it keeps from a call to the next */
    drone_glide_t level, send, send_reverb;     /* 256 a step */
    drone_glide_t boost;                /* a GAIN's part over 0 dB, 4096 as it is (drone_boost_q12) */
    drone_glide_t left, right;          /* the pan: how much of it at each side, 32768 is all */
    uint32_t heard_q16;                 /* the mute's fade, after the level and into the sends: 0 .. DRONE_LEVEL_TOP */
} drone_out_t;

typedef struct {
    uint32_t seed;                      /* the random numbers' */
    uint32_t phase;                     /* a new value when it goes round */
    int16_t held;                       /* the value now */
} drone_noise_t;

typedef struct {                        /* what the feedback cable gives back (drone_fb_back): its time, its filter, its polarity, from a call to the next */
    int32_t time, time_to;              /* the time it is read at, 1/65536 frame (16 frames and up), and where it goes: 1/512 of the way a frame, the HOWL's, the last of it at once */
    drone_block_t filter;               /* its filter, as a filter block keeps it (drone_filter): its states and its coefficients' glides; `kind` the filter it is of */
    int32_t cutoff_q8, resonance_q8;    /* the filter's CUTOFF and RESONANCE in this call, 1/256 of a step, its cables in */
    uint8_t cut;                        /* the filter in this call: DRONE_FB_FILTER_OFF, or DRONE_FB_FILTER_OF(its kind). One that comes on, or whose kind changes, starts from rest */
    uint8_t invert;                     /* it comes back upside down in this call */
    uint8_t flip;                       /* and it was not, or the other way, in the call before: its level glides through 0 over the whole call, as the howl's (drone_chain) */
    uint8_t on;                         /* the cable is on in this call (drone_fb_on): one that was off takes its time at once, as before its knobs */
    uint8_t from, to;                   /* its ends in this call (fb[DRONE_FB_FROM], fb[DRONE_FB_TO], held to the slots): a cable whose ends moved is another cable, a style change (GROWL's from
                                         * block 1 to 0, GLASS's from 1 to 1), not a knob turn, and takes its time at once, as before its knobs: only a time that a knob or a cable moves glides */
} drone_fb_back_t;

typedef struct {
    drone_block_t block[DRONE_SLOTS];   /* a patch's blocks */
    rungler_t rungler;                  /* its own sources (DRONE_RUNGLER .. DRONE_FORMULA): each the engine of the chain's first VCO of that wave */
    metal_t metal;
    formula_t formula;
    uint8_t source_slot[DRONE_NSOURCE]; /* the place of the block that has each; DRONE_SLOTS: none */
    uint32_t lfo_phase[DRONE_LFOS];
    int32_t lfo_was[DRONE_LFOS];        /* a patch's LFOs in the block before: what their cables to each other carry */
    int16_t fb[DRONE_FB_RING];          /* a patch's feedback: the last frames from after the cable's block, in a ring */
    uint16_t fb_at;                     /* where the next frame goes in the ring */
    drone_glide_t fb_level;
    drone_fb_back_t fb_back;
    drone_glide_t fold;                 /* the wave folder's amount, 1/256 of a step */
    drone_out_t out;                    /* its level, sends, pan and mute's fade (drone_out) */
    uint32_t level_q16;                 /* the fade: 0 .. DRONE_LEVEL_TOP */
    int16_t sent[DRONE_BLOCK_FRAMES];   /* its sound after its fade, as it was last rendered; of the voice that the BOW takes, by its GAIN too (drone_taken_by_gain): what the BOW hears */
    drone_glide_t taken_level, taken_boost;     /* that GAIN on its way: 32768 is 0 dB, and its part over 0 dB, 4096 as it is */
    uint8_t taken;                      /* the BOW took it in the last call: that GAIN glides from where it is */
    int32_t band[8];                    /* its band's four filters' states, 16 times a sample: the low cut's two, the high cut's two */
    int32_t band_was[2];                /* the band's low cut and high cut at the end of the last call, 1/256 of a step */
    drone_noise_t noise;                /* the noise of its own */
    const int16_t *noise_now;           /* this call's frames of it, for its PD wave's modulator; 0: none of it goes there */
    uint8_t noise_to_was;               /* some went there in the last call: it runs one call more, in which its depth goes to 0 */
    int32_t vca_base;                   /* its VCA's level and bank LFOs at the end of the last call, 32768 all (drone_vca): they glide from there */
    int32_t vca_env_was[DRONE_ENVS];    /* and each envelope's amount onto it, 32768 all: the same */
    uint16_t vca_envs;                  /* the envelopes it took in the last call, a bit each */
    uint8_t moving;                     /* it sounded in the last block: its values glide from where they are */
} drone_voice_t;

typedef struct {
    int16_t line[DRONE_REVERB_FRAMES];  /* the eight delay lines, one after the other */
    uint16_t at[DRONE_REVERB_LINES];    /* where each line is read, then written: its oldest sample */
    int32_t dark[DRONE_REVERB_LINES];   /* each line's tone filter, 16 times a sample */
    int32_t work[(DRONE_REVERB_LINES + 1u) * DRONE_BLOCK_FRAMES];      /* a block of each line, then of what goes in */
    drone_glide_t back;                 /* RETURN, 256 a step */
    uint8_t moving;                     /* it has run: RETURN glides from where it is */
    uint8_t resting;                    /* it rested in the last call: nothing went in, and all it holds is 0 */
    uint32_t quiet;                     /* the frames its lines have been written 0 in a row, up to the longest line's length */
} drone_reverb_t;

typedef struct {
    int16_t line[DRONE_DELAY_FRAMES];   /* the last second of what went in, in a ring */
    uint32_t at;                        /* where the next frame goes */
    uint32_t length;                    /* how far back it reads now, in frames: on its way to the time's */
    int32_t dark;                       /* the tone filter, 16 times a sample */
    drone_glide_t level;                /* 256 a step */
    uint8_t moving;                     /* it has run: the length and the level go from where they are */
    uint8_t resting;                    /* it rested in the last call: nothing went in, and all it holds is 0 */
    uint32_t quiet;                     /* the frames its line has been written 0 in a row, up to its length */
} drone_delay_t;

typedef struct {
    int32_t loud_q16;                   /* how loud the sound is now: the log of its peak, falling at the release's speed */
    drone_glide_t gain;                 /* 256: as it is */
    uint8_t moving;
} drone_comp_t;
typedef struct {                        /* the end's compressor's look-ahead (drone_compress) */
    int32_t line[2u * DRONE_AHEAD];     /* the last DRONE_AHEAD frames that came in, left and right, in a ring: they go out next */
    uint32_t at;                        /* where the next value goes */
    int32_t peak;                       /* the loudest value in it */
} drone_ahead_t;
_Static_assert(!(2u * DRONE_AHEAD & (2u * DRONE_AHEAD - 1u)), "the look-ahead's ring wraps with a mask");

typedef struct {
    int32_t state[2][2][4];             /* [left, right][the low cut, the high cut]: its two filters' integrators, 16 times a sample */
    int32_t was[2];                     /* where the two cuts are now, on their way to their places: 1/256 of a step */
    uint8_t on[2];                      /* the last piece went through that cut: its states are of the sound now */
    int32_t in_was[2];                  /* how far each was from its end (where it is not there) in the last piece (DRONE_DJ_WET) */
    uint8_t moving;                     /* it has run: the cuts glide from where they were */
} drone_dj_t;

typedef struct {
    uint32_t seed, phase;
    int16_t held;                       /* the pulse now, on its way to open or closed */
    uint8_t skipped;                    /* this cycle's pulse is left out */
} drone_chop_t;

typedef struct {
    uint32_t seed, phase;
    int32_t wander, wander_to;          /* where its frequency is from its own, and where that goes: -32767 .. 32767 */
    uint8_t calls;                      /* since wander_to was new */
} drone_ring_t;

typedef struct {
    uint32_t turn;                      /* free: where it is in its cycle, before PHASE; 2^32 a cycle */
    uint32_t turns;                     /* free: its whole cycles, counted on */
    uint32_t phase;                     /* where it is in its step, with PHASE: 2^32 a step */
    uint32_t step;                      /* its step: in its loop, or with no loop counted on */
    uint32_t loop;                      /* which loop that is in; 0 with no loop */
    uint32_t loop_at;                   /* where it is in its loop, before PHASE: beats (synced) or cycles (free), 65536 each */
    int32_t height;                     /* its shape after the range and the slew, before LEVEL and OFFSET: -32767 .. 32767 */
    int32_t out;                        /* what it gives, after LEVEL and OFFSET: -32767 .. 32767 */
    int16_t held;                       /* the height at the end of the last step that played, as RANGE had it: a step that does not play holds it */
    uint8_t shape_was;                  /* its SHAPE in the call before, and 1; 0: it has not run yet */
    uint16_t soft;                      /* the frames left of a new SHAPE's soft start (DRONE_BANK_SOFT_FRAMES) */
    /* what it worked out in a call before, kept as long as what it comes from is the same (0: none yet) */
    uint32_t pattern_of;                /* its pattern's values (drone_bank_pattern_key) ... */
    uint32_t pattern;                   /* ... and its cells that are trigs, a bit each (drone_bank_pattern) */
    uint32_t rate_of;                   /* free: its RATE with the cables, in 1/256 of a step, and 1 ... */
    uint32_t rate_move;                 /* ... and its move a frame */
    /* its TRIGGER (drone_bank_trig): a trig starts its cycle again at its PHASE, at the trig's frame (Kevin's D2: "Restart its cycle at PHASE and keep running") */
    uint32_t trig_beats, trig_phase;    /* synced: the clock at its last trig, which its place is counted from (0 and 0: none, the clock's own place) */
    int32_t was;                        /* its output at the end of the call before: what a crossing of THRESH is found between, with `out` */
    uint16_t trig_next;                 /* its TRIGGER an LFO: 1 + the frame of this call where the trig is, that LFO's crossing in the call before; 0: none */
    uint8_t trigger, thresh, slope;     /* its TRIGGER, THRESH and SLOPE in the last call, with the cables: what it listens to for the next one */
    uint8_t crossed;                    /* its TRIGGER an LFO: that LFO is past THRESH, and must go back past it by DRONE_TRIG_BAND before the next trig (drone_trig_cross) */
} drone_bank_lfo_t;

typedef struct {                        /* the main loop sets `wanted`; the render fills it and clears `wanted` */
    volatile uint8_t wanted;
    uint8_t value[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];  /* each LFO's values as the engine takes them now, with what the cables add */
    int16_t out[DRONE_BANK_LFOS], height[DRONE_BANK_LFOS], held[DRONE_BANK_LFOS];
    uint32_t phase[DRONE_BANK_LFOS], step[DRONE_BANK_LFOS], loop[DRONE_BANK_LFOS], loop_at[DRONE_BANK_LFOS];
    uint32_t clock_phase;
} drone_bank_view_t;

typedef struct {                        /* an envelope (drone_env_run): where its ADSR is */
    int32_t level;                      /* 0 .. DRONE_ENV_FULL */
    int32_t slope;                      /* what the level moves a frame in the stage it is in, a straight one */
    uint32_t left;                      /* the frames left of the ATTACK, the DECAY or the RELEASE */
    uint32_t gate_left;                 /* the frames left of the trig's gate; 0: it is let go; DRONE_ENV_HELD: an LFO holds it */
    uint32_t since;                     /* the frames since its last trig, up to 2^32 - 1 */
    uint32_t trigs;                     /* its trigs since PLAY, counted on */
    int32_t from, to;                   /* a stage with a curve: the level it started at, and its end */
    uint32_t along, along_step;         /* and where it is in it, 2^32 all of it, and what that moves a frame */
    uint8_t stage;                      /* DRONE_ENV_IDLE .. DRONE_ENV_RELEASE_STAGE */
    uint8_t curve;                      /* the stage's CURVE, taken at its start: DRONE_ENV_LIN, a straight line by `slope` */
    uint8_t crossed;                    /* its TRIGGER an LFO: that LFO is past THRESH, and must go back past it by DRONE_TRIG_BAND before the next trig (drone_trig_cross) */
} drone_env_t;

typedef struct {                        /* the main loop sets `wanted`; the render fills it and clears `wanted` */
    volatile uint8_t wanted;
    uint8_t value[DRONE_ENVS][DRONE_ENV_NPARAM];        /* each envelope's values as the engine takes them now, with what the cables add */
    int16_t level[DRONE_ENVS];          /* 0 .. 32767 */
    uint8_t stage[DRONE_ENVS];
    uint32_t since[DRONE_ENVS];
    uint32_t gate_open;                 /* bit e: ENV e's gate is open (a trig's, or held by its LFO) */
} drone_env_view_t;

typedef struct {                        /* the main loop sets `wanted`; the render fills it and clears `wanted` */
    volatile uint8_t wanted;
    uint8_t value[DRONE_SEQS][KICKSEQ_NVALUE];  /* each SEQ's fifteen values as the engine has them in that call, with what the cables add */
    uint32_t count[DRONE_SEQS];         /* the step each one is in, counted from PLAY (kickseq_t's) */
} drone_seqs_view_t;

typedef struct {
    drone_bank_lfo_t lfo[DRONE_BANK_LFOS];
    uint32_t clock_phase;               /* one cycle is one beat */
    uint32_t beats;                     /* counted on: at 300 BPM it goes round in 27000 years */
    drone_bank_view_t view;
    drone_env_t env[DRONE_ENVS];        /* the envelopes, on the bank's clock */
    drone_env_view_t env_view;
    kickseq_t seq[DRONE_SEQS];          /* SEQ 1 .. 12, on the bank's clock (drone_seqs_run) */
    kickseq_budget_t seq_budget;        /* the lists' work of a call, for SEQ 1 .. 12 and the kick's together (kickseq_work) */
    drone_seqs_view_t seq_view;
    /* the sequencers' hits in this call, SEQ 1 .. 12 then the kick's (DRONE_SEQS): 1 + the hit's frame, 0 none; and its GATE in frames (kickseq_run's hold) */
    uint16_t seq_at[DRONE_SEQS + 1u];
    uint32_t seq_hold[DRONE_SEQS + 1u];
} drone_bank_t;

typedef struct {                        /* the main loop sets `wanted`; the render fills it and clears `wanted` */
    volatile uint8_t wanted;
    uint8_t value[KICKSEQ_NVALUE];      /* the sequencer's fifteen values as the engine has them in that call, with what the bank adds */
    uint32_t count;                     /* the step it is in, counted from PLAY (kickseq_t's) */
} drone_kickseq_view_t;

typedef struct {                        /* the kick (drone_kick_run): what it keeps from a call to the next */
    kick_t kick;
    kickseq_t seq;                      /* its sequencer */
    drone_kickseq_view_t seq_view;
    drone_dj_t filter;                  /* its high-pass and its low-pass: the DJ filter's two cuts, on one side */
    uint32_t top_gain;                  /* drone_kick_top: what keeps it within a full sample, up to DRONE_KICK_TOP_ONE */
    int32_t drive_was;                  /* its DRIVE at the end of the last call, 1/256 of a step (drone_kick_drive) */
    drone_out_t out;
    uint8_t hits_seen;                  /* the controls' count of the hits by hand, at the last call */
    uint8_t moving;                     /* it has run since drone_init: its values glide from where they are */
    uint8_t resting;                    /* 0: it runs; 1: silent, at rest; 2: muted, at rest: its channel starts from rest when it is heard again */
    uint32_t quiet;                     /* the frames its engine has given 0 in a row, up to DRONE_KICK_QUIET_FRAMES */
} drone_kick_t;

typedef struct {                        /* the duck's envelope (drone_duck_run): one value for all the voices, each takes its own amount of it */
    uint32_t e;                         /* 0 (no duck) .. DRONE_DUCK_FULL, at the end of the last call */
    uint32_t hold_left;                 /* the frames it stays at the bottom, in the HOLD */
    uint8_t stage;                      /* DRONE_DUCK_IDLE, _ATTACK, _HOLD or _RELEASE */
} drone_duck_t;

typedef struct {                        /* STOP (drone_stopping): where the engine is between the stop and the next PLAY */
    uint16_t fade_left;                 /* the frames of the fade left, DRONE_STOP_FRAMES at the start of a stop */
    uint8_t state;                      /* DRONE_STOP_NONE .. DRONE_STOP_CLEAN */
    uint8_t quiet_calls;                /* the whole calls of 0 given since the fade ended, up to DRONE_STOP_QUIET_CALLS */
} drone_stop_t;
enum { DRONE_STOP_NONE, DRONE_STOP_FADING, DRONE_STOP_CUT, DRONE_STOP_CLEAN };     /* playing, fading out, giving 0 but not yet put back to its start, at its start */
#define DRONE_STOP_QUIET_CALLS 2u       /* the whole calls of 0 before the reset: both halves of the device's buffer then hold 0 */

typedef struct {                        /* a HOWL (drone_howl_frame): what it keeps from a call to the next, while a voice has it */
    int16_t line[DRONE_HOWL_LINE];      /* its sound, the last frames of it */
    uint32_t at;                        /* where the next frame goes */
    int32_t length, length_to;          /* one cycle of its pitch, 1/65536 frame, and where it goes: 1/512 of the way a frame (the page's), so the pitch slides and the line is read no faster than 3 times */
    drone_glide_t mix;                  /* MIX, 32766 all of it: from 0 when it is taken */
    drone_glide_t feedback;             /* FEEDBACK, 32768 is 100 % */
    drone_glide_t second;               /* DETUNE: the second read's place in the cycle, 32768 the cycle itself */
    drone_glide_t g, damp;              /* the low-pass's two coefficients, 1/16384 */
    drone_glide_t fold;                 /* FOLD, 1/256 of a step */
    drone_glide_t level;                /* the voice's GAIN before the howl, as drone_out's level but with no duck (drone_out_howled) */
    drone_glide_t duck;                 /* and its duck, after the howl: 32768 none */
    drone_comp_t comp;                  /* its compressor, on what it gives after its line (drone_out_howled) */
    drone_glide_t tame;                 /* the gain that keeps what it gives no louder than the voice, 32768 is one, down to 90 dB under (drone_howl_tame) */
    int32_t voice_loud_q16, wet_loud_q16;   /* the log of the voice's peak into it, and of its own after the line: the compressor's log, 65536 is 6 dB */
    uint8_t tame_moving;                /* its tame gain has been found once since it was taken */
    int32_t low, band;                  /* the low-pass's two states, 16 times a sample */
    uint32_t lfo_phase;                 /* its LFO's place in its cycle, 2^32 a cycle: from 0 when it is taken */
    int32_t dc_in, dc_out;              /* the cut under 7 Hz: its sound the frame before; what it gave, 256 times a sample */
    volatile uint8_t voice;             /* the voice that has it, 0 .. DRONE_VOICES - 1; DRONE_VOICES: free. The main loop reads it (drone_howl_full) */
    uint8_t moving;                     /* it has run since it was taken: its values glide from where they are */
    uint8_t low_last, low_last_to;      /* the order it runs (1: the folder is before the low-pass) and the order its voice asks for (howl_low_last): it goes over only where its low-pass crosses 0 (drone_howl_frame) */
} drone_howl_t;

/* the sides of a call (drone_play_side): two parts of the voices' render that can run at the same time, one on each of the FM-1's two cores */
#define DRONE_SIDES 2u
#define DRONE_SIDE_FORCED 0x80u         /* side_forced: the bits under it give each one's side, a voice's at its number, the kick's at DRONE_VOICES (the tests') */
typedef struct {                        /* what one side writes in a call, and no other side: its rooms and its sums */
    int16_t bend[DRONE_BLOCK_FRAMES];           /* the disruptors together, for a voice with more than one into its pitch */
    int16_t noise_out[DRONE_BLOCK_FRAMES];      /* a voice's own noise in this call */
    int32_t one_voice[DRONE_BLOCK_FRAMES];      /* a voice's sound; side 0's is the DJ filter's room in drone_play_end */
    int32_t source_wave[DRONE_BLOCK_FRAMES];    /* a voice's own source's sound, before it is added to the voice's (drone_chain); the kick's sound after the call (drone_kick_run) */
    int32_t vca_gain[DRONE_BLOCK_FRAMES];       /* a voice's VCA in this call, each frame: 32768 is all (drone_vca) */
    metal_call_frame_t metal_call[METAL_MOST_FRAMES];   /* METAL's work in a call (metal_render) */
    int32_t mix[2u * DRONE_BLOCK_FRAMES];       /* its voices and kick together, each where its pan puts it: left, right. After the call, side 0's has both sides' (drone_play_end) */
    int32_t send[DRONE_BLOCK_FRAMES];           /* their sends to the delay together */
    int32_t send_reverb[DRONE_BLOCK_FRAMES];    /* and to the reverb; the delay's echoes join side 0's */
} drone_side_t;

typedef struct {                        /* what drone_play_start gives the sides of a call: they only read it */
    const drone_controls_t *controls;   /* the call's, and its frames: a core that runs a side finds them here, through drone_t alone (drone_play_side takes them as arguments) */
    uint32_t frames;
    int32_t knob_now[KNOB_FROM_END];    /* the sources' outputs in this call by a cable's `from` (knob.h's knob_cabled_q8): 0, the bank's outputs, then the envelopes' levels, each at the
                                         * call's end (drone_play_start) */
    uint8_t runs[DRONE_VOICES];         /* it is rendered in this call: heard, or heard through the BOW that takes it */
    uint8_t side_of[DRONE_VOICES];      /* the side that renders it (drone_sides_give) */
    uint8_t kick_side;                  /* the side that renders the kick: its sound is in that side's source_wave after the call */
    uint32_t from;                      /* the voice that the BOW takes, or DRONE_VOICES */
    uint32_t taken_voice;               /* the same, when some of it can come in: the BOW runs and its FEEDBACK is open */
    int32_t kick_hit_at;                /* the frame of the kick's hit in this call, or KICK_NO_HIT */
    uint32_t kick_hold_frames;          /* and its GATE: the length of the hold, whatever the kick's TAIL */
    drone_howl_t *voice_howl[DRONE_VOICES];     /* each voice's howl in this call, or 0 (drone_howls_give) */
    const drone_voice_controls_t *voice[DRONE_VOICES];  /* each voice's controls in this call: the controls' own, or its knobs moved (drone_t's `knobbed`, drone_knobs_run) */
} drone_call_t;

typedef struct drone {
    drone_voice_t voice[DRONE_VOICES];
    drone_string_t string;              /* the one string: voice DRONE_STRING_VOICE's (drone_voice_string) */
    drone_kick_t kick;
    drone_duck_t duck;
    drone_bank_t bank;
    drone_reverb_t reverb;
    drone_delay_t delay;
    drone_comp_t comp;
    drone_ahead_t ahead;                /* and its look-ahead */
    drone_dj_t dj;
    drone_howl_t howl[DRONE_HOWLS];     /* the two howls, which the voices take (drone_howls_give) */
    /* the render sets them, the main loop reads them and puts them back to 0: the mixer's lights */
    volatile uint8_t out_held;                  /* the sound out of the compressor would be above a full sample: its ceiling holds it there (drone_compress) */
    drone_noise_t noise;
    drone_chop_t chop;
    drone_ring_t ring;
    int16_t dis_out[DRONE_DISRUPTORS][DRONE_BLOCK_FRAMES];      /* each disruptor in this call, when a voice takes some */
    int32_t echo[DRONE_BLOCK_FRAMES];           /* out of the delay, at its level */
    int32_t wet[2u * DRONE_BLOCK_FRAMES];       /* out of the reverb: left, right */
    int32_t env_at[DRONE_ENVS][DRONE_ENV_POINTS];       /* each envelope a voice takes in this call, at its start and at each piece's end: 0 .. 32768 (drone_env_run) */
    drone_side_t side[DRONE_SIDES];             /* each side's rooms and sums (drone_play_side) */
    drone_call_t call;                          /* what the sides take of the call (drone_play_start) */
    drone_voice_controls_t knobbed[DRONE_VOICES];       /* a voice's controls with its designed knobs moved by their cables in this call (drone_knobs_run) */
    uint8_t side_forced;                        /* 0: the sides as drone_sides_give's policy has them; DRONE_SIDE_FORCED and a bit each: as the bits say (the tests'). drone_init leaves it */
    /* 0: drone_play runs side 0, then side 1. Else it calls this in their place, with the call's own values: the FM-1's, which gives one side to its second core and runs
     * the other at the same time. It must run each side one time (drone_play_side) and come back when both are done. drone_init leaves it */
    void (*sides_run)(struct drone *d, const drone_controls_t *c, uint32_t frames);
    drone_stop_t stop;
    uint32_t part_ticks[DRONE_NPART];           /* the same for the parts of the BANK and the KICK (DRONE_PART_LAP) */
    uint32_t stage_ticks[DRONE_NSTAGE];         /* the ticks of each stage of the last call (DRONE_STAGE_NOW); 0 when it is not defined, and in STOP once nothing is rendered */
    uint32_t side_ticks[DRONE_SIDES];           /* and of each side, all of it (DRONE_SIDE_TICKS) */
} drone_t;

#define DRONE_LEVEL_TOP 0x7FFF0000u
#define DRONE_STATE_TOP (1 << 26)       /* the filter's states stop here: 8 times a full sample, for the resonance */
#define DRONE_MS20_CLIP (1 << 22)       /* the MS-20's resonance path stops here: half a full sample */
#define DRONE_DRIVE 128                 /* the wave goes into a filter at half a full sample (128 of 256), so that
                                         * the resonance has room above it; drone_filter_out gives the half back */

/* the filter's coefficient for each cutoff value: 2 sin(pi f / rate) * 16384, f = 20 Hz * 2^(value / 15) */
static const uint16_t drone_cutoff_q14[128] = {
        47, 49, 51, 54, 56, 59, 62, 64, 68, 71, 74, 78, 81, 85, 89, 93,
        98, 102, 107, 112, 118, 123, 129, 135, 141, 148, 155, 163, 170, 178, 187, 195,
        205, 214, 225, 235, 246, 258, 270, 283, 296, 310, 325, 340, 356, 373, 391, 409,
        429, 449, 470, 493, 516, 540, 566, 593, 621, 650, 681, 713, 747, 782, 819, 858,
        898, 941, 985, 1032, 1080, 1132, 1185, 1241, 1300, 1361, 1425, 1493, 1563, 1637, 1715, 1796,
        1880, 1969, 2062, 2160, 2262, 2369, 2480, 2597, 2720, 2848, 2983, 3123, 3270, 3425, 3586, 3755,
        3932, 4117, 4310, 4513, 4725, 4946, 5178, 5421, 5675, 5940, 6218, 6508, 6812, 7129, 7460, 7806,
        8168, 8545, 8939, 9351, 9779, 10227, 10693, 11178, 11684, 12210, 12757, 13326, 13916, 14528, 15163, 15820
};

/* the same for a one-pole stage (the ladder, the MS-20): (1 - exp(-2 pi f / rate)) * 16384 */
static const uint16_t drone_pole_q14[128] = {
        47, 49, 51, 54, 56, 59, 61, 64, 67, 71, 74, 77, 81, 85, 89, 93,
        97, 102, 107, 112, 117, 123, 128, 135, 141, 147, 154, 162, 169, 177, 186, 194,
        203, 213, 223, 234, 244, 256, 268, 281, 294, 307, 322, 337, 353, 369, 386, 404,
        423, 443, 464, 485, 508, 532, 556, 582, 609, 637, 667, 698, 730, 764, 799, 836,
        874, 914, 956, 1000, 1046, 1094, 1143, 1195, 1250, 1307, 1366, 1427, 1492, 1559, 1629, 1702,
        1778, 1857, 1939, 2025, 2114, 2207, 2304, 2404, 2509, 2617, 2730, 2848, 2969, 3095, 3226, 3362,
        3503, 3649, 3799, 3955, 4117, 4284, 4456, 4633, 4817, 5006, 5200, 5400, 5606, 5817, 6034, 6257,
        6485, 6718, 6956, 7199, 7447, 7700, 7957, 8217, 8482, 8750, 9021, 9294, 9569, 9846, 10124, 10403,
};

/* a fader's curve: how loud for each place, as a level in 1/256 of a step (127 * 256 is all). 50 dB from the top
 * to place 1, each place 0.39 dB; place 0 is silent */
static const uint16_t drone_fader_q8[128] = {
    0, 108, 113, 118, 123, 129, 135, 141, 148, 155, 162, 169, 177, 185, 194, 203,
    212, 222, 232, 243, 255, 266, 279, 292, 305, 319, 334, 350, 366, 383, 400, 419,
    438, 459, 480, 502, 526, 550, 576, 602, 630, 659, 690, 722, 755, 790, 827, 865,
    906, 948, 992, 1037, 1086, 1136, 1189, 1244, 1301, 1362, 1425, 1491, 1560, 1632, 1708, 1787,
    1870, 1957, 2048, 2143, 2242, 2346, 2455, 2569, 2688, 2812, 2943, 3079, 3222, 3371, 3528, 3691,
    3862, 4041, 4229, 4425, 4630, 4845, 5069, 5304, 5550, 5808, 6077, 6359, 6654, 6962, 7285, 7623,
    7976, 8346, 8733, 9138, 9562, 10005, 10469, 10955, 11463, 11994, 12550, 13132, 13741, 14378, 15045, 15743,
    16473, 17237, 18036, 18872, 19747, 20663, 21621, 22624, 23673, 24770, 25919, 27121, 28378, 29694, 31071, 32512,
};

/* the phase step each sample, of 2^32 a cycle, at the FM-1's sample rate 24000000 / 544 Hz, for a pitch in 1/256
 * semitone (it stops at pitch 0 and 127) */
static uint32_t drone_step_q8(int32_t pitch_q8)
{
    static const uint32_t f3_to_f4[13] = {      /* 174.614 Hz * 2^(n / 12) * 2^32 * 544 / 24000000 */
        16999137u, 18009958u, 19080886u, 20215494u, 21417570u, 22691125u,
        24040410u, 25469927u, 26984448u, 28589026u, 30289018u, 32090097u, 33998274u,
    };
    uint32_t pitch = pitch_q8 < 0 ? 0 : pitch_q8 > 127 * 256 ? 127u * 256u : (uint32_t)pitch_q8;
    uint32_t from_f = (pitch >> 8) + 7u, octave = from_f / 12u;     /* F3 is pitch 53: 53 + 7 = 5 octaves */
    uint32_t low = f3_to_f4[from_f % 12u], high = f3_to_f4[from_f % 12u + 1u];
    uint32_t step = low + (((high - low) >> 8) * (pitch & 255u));
    return octave < 5u ? step >> (5u - octave) : step << (octave - 5u);
}

static uint32_t drone_pitch_step(uint32_t pitch, uint32_t fine)     /* fine: 0..127, half a semitone down .. up */
{
    return drone_step_q8((int32_t)(pitch * 256u + fine * 2u) - 128);
}

/* a * b / 16384 without a 64-bit product: |a| below 2^28, b 0..32768 */
static inline int32_t drone_times_q14(int32_t a, int32_t b)
{
    return (((a >> 12) * b) >> 2) + (((a & 0xFFF) * b) >> 14);
}

static inline int32_t drone_limited(int32_t value, int32_t top)
{
    return value > top ? top : value < -top ? -top : value;
}

/* a table's value at a place between two entries: the place in 1/256 of an entry, 0 .. 127 * 256 */
static int32_t drone_between(const uint16_t *table, int32_t place_q8)
{
    int32_t at = place_q8 >> 8, low = table[at], high = table[at < 127 ? at + 1 : 127];
    return low + (((high - low) * (place_q8 & 255)) >> 8);
}

/* soft distortion: a small signal as it is, a big one bent over to stop at a full sample (32767), the same up
 * and down. x - 4/27 x^3, which is flat at 1.5 times a full sample */
static inline int32_t drone_soft(int32_t x)
{
    uint32_t size = (uint32_t)(x < 0 ? -x : x), cube;
    if (size >= 49152u)
        return x < 0 ? -32767 : 32767;
    cube = (((size * size) >> 15) * size) >> 15;        /* x^3 / 32768^2: the products stay below 2^32 */
    size -= (cube * 4855u) >> 15;
    size = size > 32767u ? 32767u : size;
    return x < 0 ? -(int32_t)size : (int32_t)size;
}

/* how far a filter's state (256 times a sample) is above its softly distorted self: nothing for a small one */
static inline int32_t drone_excess(int32_t state_q8)
{
    return ((state_q8 >> 8) - drone_soft(state_q8 >> 8)) * 256;
}

/* the Wasp's distortion: soft, and the top half more than the bottom half */
static int32_t drone_uneven(int32_t x)
{
    uint32_t size = (uint32_t)(x < 0 ? -x : x);
    size = size > 65535u ? 65535u : size;
    return drone_soft((x < 0 ? -(int32_t)size : (int32_t)size) - (int32_t)((size * size) >> 17));
}

/* an LFO's value where it is in its cycle (2^32 a cycle): -32767..32767 */
static int32_t drone_lfo_wave(uint32_t wave, uint32_t phase)
{
    int32_t ramp = (int32_t)phase >> 16, size = ramp < 0 ? -ramp : ramp, value;
    if (wave == DRONE_LFO_SQUARE)
        value = ramp < 0 ? -32767 : 32767;
    else if (wave == DRONE_LFO_SAW)
        value = ramp;
    else if (wave == DRONE_LFO_TRIANGLE)
        value = ramp < 0 ? -(size < 16384 ? 2 * size : 65535 - 2 * size) : size < 16384 ? 2 * size : 65535 - 2 * size;
    else
        value = (ramp * (32768 - size)) >> 13;          /* two parabolas: close to a sine */
    return drone_limited(value, 32767);
}

static void drone_glide_to(drone_glide_t *glide, int32_t value, uint32_t frames, int at_once)
{
    if (at_once)
        glide->now = value * 32768;
    glide->step = (value * 32768 - glide->now) / (int32_t)frames;      /* * 32768, not << 15: a value can be under 0 (a howl's upside-down FEEDBACK) */
}
#define DRONE_GLIDE(glide) (((glide).now += (glide).step) >> 15)

/* What to add to a wave near a fall of its full height, to make the edge smooth (PolyBLEP): `since` is the phase
 * gone since the fall, so just below 2^32 before it. Only the sample before the fall and the one after get some. */
static inline int32_t drone_edge(uint32_t since, uint32_t step)
{
    int32_t gap;
    if (since < step) {
        gap = 32768 - (int32_t)(since / (step >> 15));
        return gap > 0 ? (gap * gap) >> 15 : 0;
    }
    if (0u - since <= step) {
        gap = 32768 - (int32_t)((0u - since) / (step >> 15));
        return gap > 0 ? -((gap * gap) >> 15) : 0;
    }
    return 0;
}

/* what an oscillator's phase step moves each frame, to be at step_to at the end of the frames */
static inline int32_t drone_step_change(const drone_block_t *v, uint32_t step_to, uint32_t frames)
{
    return ((int32_t)step_to - (int32_t)v->phase_step) / (int32_t)frames;
}
/* an oscillator's next frame, the one way every wave of a VCO goes round: its phase step one move nearer where it goes, bent by `bend` (drone_oscillator), and its phase on by
 * that step (drone_step_next: the step alone). `step`: 0, or where the frame's step goes */
static inline uint32_t drone_step_next(drone_block_t *v, int32_t step_change, const int16_t *bend, int32_t bend_depth, uint32_t i)
{
    uint32_t moved = v->phase_step += (uint32_t)step_change;
    if (bend)                                       /* 17 bits of the step times 15 bits: it stays in 32 */
        moved += (uint32_t)((int32_t)(moved >> 15) * ((bend[i] * bend_depth) >> 7));
    return moved;
}
static inline uint32_t drone_phase_next(drone_block_t *v, int32_t step_change, const int16_t *bend, int32_t bend_depth, uint32_t i, uint32_t *step)
{
    uint32_t moved = drone_step_next(v, step_change, bend, bend_depth, i);
    if (step)
        *step = moved;
    return v->phase += moved;
}

/* the wave, -32768..32767, added to what `out` has; its pitch on the way to step_to. The block's phase_step is
 * never below 2^15 (pitch 0 is 24 times that).
 * `bend`: 0, or a sound that bends the pitch a frame at a time (a disruptor), by `bend_depth` 0..128: a full sample
 * with the depth all open takes the frequency to nearly nothing or to nearly twice, never below zero */
static void drone_oscillator(drone_block_t *v, uint32_t wave, uint32_t step_to, int32_t *restrict out, uint32_t frames,
                             const int16_t *bend, int32_t bend_depth)
{
    int32_t step_change = drone_step_change(v, step_to, frames);
    uint32_t i;
    for (i = 0; i < frames; i++) {
        uint32_t step, phase = drone_phase_next(v, step_change, bend, bend_depth, i, &step);
        int32_t sample;
        if (wave == DRONE_SQUARE) {                     /* it falls at the half cycle and rises at the start */
            sample = (phase & 0x80000000u ? -32767 : 32767) + drone_edge(phase - 0x80000000u, step) - drone_edge(phase, step);
        } else if (wave == DRONE_TRIANGLE) {
            int32_t up = (int32_t)(phase >> 15);        /* 0..131071 a cycle */
            sample = up < 65536 ? up - 32768 : 98303 - up;
        } else {                                        /* the saw falls at the half cycle */
            sample = ((int32_t)phase >> 16) + drone_edge(phase - 0x80000000u, step);
        }
        out[i] += sample;
    }
}

/* ---- the phase distortion waves (Kevin, 2026-12-13: "I want to play with phase distorsion"), as Casio's CZ made them: the VCO's phase goes round as the other waves' do
 * (drone_phase_next), and is bent before it reads a cosine. How much is the VCO's third value, the PD amount 0 .. 127 (drone_pd_knee ..):
 *   PD SAW     the first part of the cycle, up to a knee d, goes through the first half of the cosine, the rest through its second half: a sine at 0, a saw as d gets short
 *   PD SQUARE  each half of the cycle goes through its half of the cosine in d and holds there: a sine at 0, a square with round edges as d gets short
 *   PD RESO    a sine r times faster than the note, faded out over each cycle (1 - phase) and started again at its start: a resonance at r times the note, 1 .. 16;
 *              or the same cycle read from its end, the voice's switch (pd_back): the sine fades in, and stops where it started
 * The shape follows the amount a frame at a time: tables over the amount, a straight line between two entries, and the amount glides in a straight line over the piece, from
 * where the last piece left it: no division a frame. A PD wave plays the VCO just after it when that one is a modulator (DRONE_MOD; Kevin, 2026-12-14: "just vco and phase
 * distorsion control, vco apply to phase, freq, distorsion", then his D2: "A second VCO, at audio rate, no LFO"): a sine that is not heard, whose frames move the PD wave's
 * phase, its frequency and its amount, each by its depth (DRONE_MOD_PHASE ..). One way for every PD wave: with no modulator it plays a still one, a sine at 0 ---- */
/* a sine, 2^32 a cycle: a table of 256 steps and a straight line between two, at most 2.5 of 32767 off (-82 dB). The LFOs' two parabolas are 1.5 % off, too far for a wave that
 * is heard on its own */
static const int16_t drone_sine_table[257] = {
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767, 32757, 32728, 32678, 32609, 32521, 32412, 32285, 32137, 31971, 31785, 31580, 31356, 31113, 30852, 30571,
    30273, 29956, 29621, 29268, 28898, 28510, 28105, 27683, 27245, 26790, 26319, 25832, 25329, 24811, 24279, 23731,
    23170, 22594, 22005, 21403, 20787, 20159, 19519, 18868, 18204, 17530, 16846, 16151, 15446, 14732, 14010, 13279,
    12539, 11793, 11039, 10278, 9512, 8739, 7962, 7179, 6393, 5602, 4808, 4011, 3212, 2410, 1608, 804,
    0, -804, -1608, -2410, -3212, -4011, -4808, -5602, -6393, -7179, -7962, -8739, -9512, -10278, -11039, -11793,
    -12539, -13279, -14010, -14732, -15446, -16151, -16846, -17530, -18204, -18868, -19519, -20159, -20787, -21403, -22005, -22594,
    -23170, -23731, -24279, -24811, -25329, -25832, -26319, -26790, -27245, -27683, -28105, -28510, -28898, -29268, -29621, -29956,
    -30273, -30571, -30852, -31113, -31356, -31580, -31785, -31971, -32137, -32285, -32412, -32521, -32609, -32678, -32728, -32757,
    -32767, -32757, -32728, -32678, -32609, -32521, -32412, -32285, -32137, -31971, -31785, -31580, -31356, -31113, -30852, -30571,
    -30273, -29956, -29621, -29268, -28898, -28510, -28105, -27683, -27245, -26790, -26319, -25832, -25329, -24811, -24279, -23731,
    -23170, -22594, -22005, -21403, -20787, -20159, -19519, -18868, -18204, -17530, -16846, -16151, -15446, -14732, -14010, -13279,
    -12539, -11793, -11039, -10278, -9512, -8739, -7962, -7179, -6393, -5602, -4808, -4011, -3212, -2410, -1608, -804,
    0
};
static inline int32_t drone_sine(uint32_t phase)
{
    int32_t at = drone_sine_table[phase >> 24], next = drone_sine_table[(phase >> 24) + 1u];
    return at + (((next - at) * (int32_t)(phase >> 8 & 0xFFFFu)) >> 16);    /* 10 bits of difference times 16 */
}
#define DRONE_PD_HALF 0x80000000u
#define DRONE_PD_SIXTH 0x2AAAAAAAu      /* PD RESO's sine stays under a sixth of the sample rate (7.4 kHz) */
#define DRONE_PD_TOP (127 * 256)        /* the amount's top, 1/256 of a step */
/* the shape's tables, each value at the amount a of its entry (DRONE_PD_TABLE: every 4 steps of the amount; the fall, which bends most near 0, every 2), a straight line between two
 * (drone_pd_at), within 0.35 % of the exact value at every 1/256 of a step (tests/drone_test.c). 788 bytes of flash. The knee and the rise are rounded up: a straight line
 * between two of them is above the curve, so the first part of PD SAW reaches the knee's half cycle and holds there (drone_pd_part); the fall is lifted so that the second part,
 * from the knee as the table has it, reaches it too: no jump is left at the knee, on either side:
 *   drone_pd_knee     PD SAW's and PD SQUARE's knee d, 2^32 a cycle: 2^31 * 2^(-6 a / 127), half the cycle at 0 (just under: it stays in 31 bits), half as long each 21 steps or so
 *                     (the sound gets brighter as a cutoff opens, an octave for the same turn), 1/128 of the cycle at 127
 *   drone_pd_rise     the first part's slope, 0.5 / d (65536 a slope of 1)
 *   drone_pd_fall     the second part's, 0.5 / (1 - d)
 *   drone_pd_ratio    PD RESO's ratio r, 2^(4 a / 127): twice as high each 32 steps or so, 1 .. 16, not held to whole numbers (65536 a ratio of 1)
 *   drone_pd_inverse  1 / (2 pi r), 2^20 a 1 (32768 after >> 5: the finer table keeps its line within 0.35 %): with sin(2 pi r), the mean that PD RESO's wave leaves (1 / k - sin(k) / k^2, k = 2 pi r), taken away so that it has no DC */
#define DRONE_PD_TABLE 32u
#define DRONE_PD_SHIFT 10u              /* 4 steps of the amount, in 1/256 of a step */
#define DRONE_PD_FALL_TABLE 64u
#define DRONE_PD_FALL_SHIFT 9u
static const uint32_t drone_pd_knee[DRONE_PD_TABLE + 1u] = {
    2147483647u, 1883832597u, 1652550536u, 1449663456u, 1271685246u, 1115557793u, 978598434u, 858453861u, 753059688u, 660604978u, 579501125u,
    508354562u, 445942811u, 391193481u, 343165841u, 301034654u, 264076001u, 231654839u, 203214091u, 178265073u, 156379097u, 137180109u,
    120338221u, 105564046u, 92603728u, 81234575u, 71261237u, 62512346u, 54837575u, 48105051u, 42199094u, 37018223u, 32473418u
};
static const uint32_t drone_pd_rise[DRONE_PD_TABLE + 1u] = {
    65536u, 74709u, 85164u, 97083u, 110671u, 126159u, 143816u, 163943u, 186888u, 213044u, 242860u,
    276850u, 315596u, 359765u, 410116u, 467513u, 532944u, 607531u, 692558u, 789485u, 899977u, 1025933u,
    1169517u, 1333196u, 1519783u, 1732483u, 1974952u, 2251356u, 2566443u, 2925629u, 3335084u, 3801844u, 4333930u
};
static const uint32_t drone_pd_fall[DRONE_PD_FALL_TABLE + 1u] = {
    65652u, 61746u, 58453u, 55699u, 53324u, 51293u, 49512u, 47964u, 46590u, 45381u, 44297u, 43333u, 42463u,
    41683u, 40974u, 40336u, 39752u, 39224u, 38740u, 38298u, 37892u, 37521u, 37179u, 36865u, 36574u, 36307u,
    36060u, 35833u, 35621u, 35426u, 35244u, 35077u, 34920u, 34776u, 34642u, 34517u, 34400u, 34292u, 34191u,
    34098u, 34011u, 33929u, 33853u, 33782u, 33715u, 33654u, 33596u, 33543u, 33493u, 33446u, 33403u, 33362u,
    33323u, 33288u, 33254u, 33223u, 33194u, 33167u, 33142u, 33118u, 33096u, 33075u, 33055u, 33037u, 33020u
};
static const uint32_t drone_pd_ratio[DRONE_PD_TABLE + 1u] = {
    65536u, 71517u, 78043u, 85164u, 92936u, 101416u, 110671u, 120769u, 131790u, 143816u, 156939u,
    171260u, 186888u, 203942u, 222552u, 242860u, 265022u, 289205u, 315596u, 344395u, 375821u, 410116u,
    447539u, 488378u, 532944u, 581576u, 634646u, 692558u, 755755u, 824720u, 899977u, 982101u, 1071720u
};
static const uint32_t drone_pd_inverse[DRONE_PD_TABLE + 1u] = {
    166886u, 152931u, 140143u, 128424u, 117685u, 107844u, 98826u, 90562u, 82989u, 76049u, 69690u,
    63862u, 58522u, 53628u, 49144u, 45034u, 41269u, 37818u, 34655u, 31757u, 29102u, 26668u,
    24438u, 22395u, 20522u, 18806u, 17233u, 15792u, 14472u, 13262u, 12153u, 11136u, 10205u
};
_Static_assert(DRONE_PD_TABLE << DRONE_PD_SHIFT > DRONE_PD_TOP && DRONE_PD_FALL_TABLE << DRONE_PD_FALL_SHIFT > DRONE_PD_TOP, "the tables go past the amount's top");
static inline uint32_t drone_pd_at(const uint32_t *table, uint32_t amount_q8, uint32_t shift)     /* a table's value at the amount, 0 .. DRONE_PD_TOP */
{
    uint32_t at = amount_q8 >> shift, part = amount_q8 & ((1u << shift) - 1u);
    return table[at] + (uint32_t)(((int64_t)(int32_t)(table[at + 1u] - table[at]) * (int32_t)part) >> shift);      /* 31 bits of difference times 10 */
}
/* `from` of `gap`, in 1/1024 of it (from under gap) */
static uint32_t drone_pd_part_of(uint32_t from, uint32_t gap)
{
    uint32_t n;
    for (n = 0; n < 32u && gap >= 1u << 22; n++)        /* 10 bits of room above: at most 10 halvings */
        gap >>= 1, from >>= 1;
    return (from << 10) / gap;
}
/* the most amount, 1/256 of a step, that keeps the wave's fast part on the frames at the phase step `step`, the nominal one (what a modulator adds to the frequency is not counted:
 * its swing is the player's): PD SAW's and PD SQUARE's knee no shorter than 4 frames, PD RESO's sine under a sixth of the sample rate. Once a piece */
static int32_t drone_pd_top(uint32_t wave, uint32_t step)
{
    int reso = wave == DRONE_PD_RESO;
    const uint32_t *table = reso ? drone_pd_ratio : drone_pd_knee;
    uint32_t limit = reso ? (DRONE_PD_SIXTH / (step >> 8)) << 8 : step >= 1u << 29 ? DRONE_PD_HALF - 1u : step * 4u, at;
    int32_t top;
    if (reso && limit < table[0])
        return 0;
    for (at = 0; at < DRONE_PD_TABLE && (reso ? table[at + 1u] <= limit : table[at + 1u] >= limit); at++)
        ;
    if (at == DRONE_PD_TABLE)
        return DRONE_PD_TOP;
    top = (int32_t)((at << DRONE_PD_SHIFT) + (reso ? drone_pd_part_of(limit - table[at], table[at + 1u] - table[at])
                                                   : drone_pd_part_of(table[at] - limit, table[at] - table[at + 1u])));
    return top < DRONE_PD_TOP ? top : DRONE_PD_TOP;
}
/* `part` of a cycle at a slope of `slope` (65536 a slope of 1), no more than half a cycle: where the two parts meet the wave holds at the top, and never jumps */
static inline uint32_t drone_pd_part(uint32_t part, uint32_t slope)
{
    uint64_t bent = ((uint64_t)part * slope) >> 16;
    return bent < DRONE_PD_HALF ? (uint32_t)bent : DRONE_PD_HALF;
}
/* a PD wave's modulator: the block of the VCO just after it, if that one is a DRONE_MOD (0: none), its phase step's target, and the voice's three depths (DRONE_MOD_PHASE ..) */
typedef struct {
    drone_block_t *block;
    uint32_t step_to;
    const uint8_t *depth;
    const int16_t *noise;               /* the voice's own noise, a frame each (0: none), and how far it moves the modulator's frequency (noise_to) */
    uint8_t noise_depth;
    uint8_t back;                       /* and what the voice asks of the PD wave itself: a PD RESO read backward (pd_back) */
    uint8_t sync;                       /* and of the two together: the modulator synced to the wave, DRONE_SYNC_... (mod_sync) */
} drone_mod_t;
/* what glides over a PD wave's piece (the PD wave's block keeps where each got to: a VCO has no filter, and its four states are free): its amount, 1/256 of a step, and its
 * modulator's three depths, PHASE's and FREQ's 32768 at 127 (the frame takes their square), PD's in 1/256 of a step of the amount */
enum { DRONE_PD_AMOUNT, DRONE_PD_TO_PHASE, DRONE_PD_TO_FREQ, DRONE_PD_TO_PD, DRONE_PD_NGLIDE };
_Static_assert(DRONE_PD_NGLIDE <= 4, "a PD wave's glides fit a block's four states");
typedef struct {                        /* a PD wave's piece, a frame at a time (drone_pd_frame) */
    drone_block_t *mod;                 /* its modulator's block, or a still one */
    int32_t glide[DRONE_PD_NGLIDE], move[DRONE_PD_NGLIDE];      /* where each is, and its move a frame */
    const int16_t *noise;               /* the voice's own noise, or 0; its depth glides as the modulator's do (the modulator's block keeps where it got to) */
    int32_t noise_glide, noise_move;
    int32_t top;                        /* the amount's top in the piece (drone_pd_top) */
    int32_t step_change, mod_step_change;
    const int16_t *bend;
    int32_t bend_depth;
    uint8_t back;                       /* the voice asks for PD RESO backward, 0 or 1 */
    int32_t pull;                       /* the sync: the most that the wave moves its modulator's phase in a frame (0: none), to sync_p turns of it for sync_q of the wave's */
    uint32_t sync_p, sync_q;
    uint32_t hard_ratio;                /* the hard sync: the modulator's step for one of the wave's, 65536 the same (drone_pd_hard) */
    uint8_t hard;                       /* the hard sync is on in this piece */
    uint8_t gliding;                    /* one of the four glides moves in this piece; in a still one (no knob turns) the frames leave them, and the two squares, as they are */
    int32_t to_phase, to_freq;          /* PHASE's and FREQ's depths squared, 32768 all: the frame's, or a still piece's */
} drone_pd_piece_t;
/* for the FM-1's speed, as metal.h's two (Kevin's D20, 2026-12-17: "Exact cuts, then one flash"; no frame changes, to the bit): the frame and each wave's loop are a part of
 * drone_pd_frames, a function of its own. Inside drone_play the loops shared the registers with all that is there, read their values from memory each frame, and called the frame */
#define DRONE_IN_LOOP METAL_IN_LOOP
#define DRONE_APART METAL_APART
enum { DRONE_SYNC_OFF, DRONE_SYNC_RATIO, DRONE_SYNC_HARD };    /* a voice's mod_sync */
/* The sync of a PD wave's modulator to the wave (the voice's mod_sync). The voice puts the modulator on the simple ratio of the wave's frequency nearest to its own pitch,
 * p turns for q of the wave's, and nowhere between two (drone_vco_step; Kevin, 2026-12-16: "ok just snap it, now in between when sync", his D13: "Ratios only: 11 places,
 * always locked"). And in each frame the wave moves its modulator's phase by -pull * sin(q * its phase - p * the wave's), so that the two turn together from the same place
 * each time, a few cycles after the switch or the ratio moved: the same sound for the same knobs. `pull` is DRONE_SYNC_PULL of the modulator's frequency: what moves the
 * modulator off its ratio by less than that (its noise) does not unlock it. It adds to the phase's speed, never to the phase: no jump.
 * The ratios: every p : q of 1 .. 4 in the modulator's two octaves each way, each up to `to`, the middle (in octaves) to the next one, 65536 a ratio of 1 */
static const struct { uint8_t p, q; uint32_t to; } drone_sync_ratio[] = {
    { 1, 4, 18919u }, { 1, 3, 26755u }, { 1, 2, 37837u }, { 2, 3, 46341u }, { 3, 4, 56756u }, { 1, 1, 75674u },
    { 4, 3, 92682u }, { 3, 2, 113512u }, { 2, 1, 160530u }, { 3, 1, 227023u }, { 4, 1, 0xFFFFFFFFu } };
#define DRONE_SYNC_RATIOS (sizeof drone_sync_ratio / sizeof drone_sync_ratio[0])
#define DRONE_SYNC_PULL 7684u           /* of 65536: 11.7 %, two semitones: it locks in some 6 turns of the modulator */
static uint32_t drone_sync_nearest(uint32_t step, uint32_t mod_step)    /* the place in drone_sync_ratio of the ratio nearest to mod_step : step */
{
    uint32_t n;
    /* the modulator's step over the wave's is past `to`: by a product, the FM-1's tools have no division of 64 bits */
    for (n = 0; n + 1u < DRONE_SYNC_RATIOS && (uint64_t)mod_step << 16 > (uint64_t)drone_sync_ratio[n].to * step; n++)
        ;
    return n;
}
static void drone_pd_sync(drone_pd_piece_t *p, uint32_t step, uint32_t mod_step)      /* the piece's pull and ratio, from the two phase steps the piece goes to */
{
    uint32_t n = drone_sync_nearest(step, mod_step);
    p->sync_p = drone_sync_ratio[n].p, p->sync_q = drone_sync_ratio[n].q;
    p->pull = (int32_t)(((uint64_t)mod_step * DRONE_SYNC_PULL) >> 16);
}
/* The hard sync (the voice's mod_sync at DRONE_SYNC_HARD; Kevin, 2026-12-16: "add 3option hard sync"): the modulator keeps its own pitch, and starts again each time the wave's
 * phase goes round (drone_pd_frame), so every cycle of the wave is moved the same way: the sound holds still at any pitch of the modulator, and its colour follows that pitch.
 * The modulator starts where it would be had it started with the cycle: the wave's phase past its start, times the ratio of their steps (16 bits of the wave's step are
 * enough for a part of one frame; a division of 32 bits, once a piece). Where it starts again it jumps: that is the hard sync's own edge */
static void drone_pd_hard(drone_pd_piece_t *p, uint32_t step, uint32_t mod_step)
{
    p->hard = 1;
    p->hard_ratio = mod_step / (step >> 16 ? step >> 16 : 1u);
}
/* the voice's noise onto the modulator's frequency in the frame `i`, by the law of the modulator's own FREQ (4 n F^2 of a step, through zero): its phase moved by that */
static DRONE_IN_LOOP void drone_pd_noise(drone_pd_piece_t *p, uint32_t i)
{
    int32_t depth = p->noise_glide += p->noise_move;
    p->mod->phase += (uint32_t)(((int64_t)(int32_t)(p->mod->phase_step >> 1) * (p->noise[i] * ((depth * depth) >> 15))) >> 27);
}
static DRONE_IN_LOOP void drone_pd_squares(drone_pd_piece_t *p)       /* P^2 and F^2 where the two glides are, 32768 all */
{
    p->to_phase = (p->glide[DRONE_PD_TO_PHASE] * p->glide[DRONE_PD_TO_PHASE]) >> 15;
    p->to_freq = (p->glide[DRONE_PD_TO_FREQ] * p->glide[DRONE_PD_TO_FREQ]) >> 15;
}
/* the frame `i`: the modulator one frame on (m, its sine), each glide one move on, and the PD wave's phase on by its step, which FREQ moves by 4 m F^2 of it (F the depth over
 * 127: under 0 the phase runs back). Gives the phase that the shape reads, PHASE's 2 m P^2 cycles from the wave's own (which it does not change), and the frame's amount in
 * `amount`, PD's m D steps from the gliding one, held to 0 .. the top. Each depth adds x m depth to its x, so that a modulator at 0 or a depth of 0 adds nothing, to the bit */
static DRONE_IN_LOOP uint32_t drone_pd_frame(drone_block_t *v, drone_pd_piece_t *p, uint32_t i, uint32_t *amount)
{
    int32_t m, moved;
    uint32_t step, was, move;
    if (p->noise)
        drone_pd_noise(p, i);
    if (p->pull)                                /* the sync (drone_pd_sync) */
        p->mod->phase -= (uint32_t)(((int64_t)p->pull * drone_sine(p->sync_q * p->mod->phase - p->sync_p * v->phase)) >> 15);
    m = drone_sine(drone_phase_next(p->mod, p->mod_step_change, p->bend, p->bend_depth, i, 0));
    if (p->gliding) {                           /* each by its name, not in a loop: a place that is not a constant keeps the loop's whole piece in memory */
        p->glide[DRONE_PD_AMOUNT] += p->move[DRONE_PD_AMOUNT], p->glide[DRONE_PD_TO_PHASE] += p->move[DRONE_PD_TO_PHASE];
        p->glide[DRONE_PD_TO_FREQ] += p->move[DRONE_PD_TO_FREQ], p->glide[DRONE_PD_TO_PD] += p->move[DRONE_PD_TO_PD];
        drone_pd_squares(p);
    }
    step = drone_step_next(v, p->step_change, p->bend, p->bend_depth, i);
    /* m F^2 is 2^30 at its top: 4 times the step is >> 28, of the step's half (in 31 bits) >> 27. Over 32 bits (4 times a step of more than a quarter cycle) it goes round */
    was = v->phase, move = step + (uint32_t)(((int64_t)(int32_t)(step >> 1) * (m * p->to_freq)) >> 27);
    v->phase += move;
    if (p->hard && ((int32_t)move < 0 ? v->phase > was : v->phase < was)) {   /* the hard sync: the wave's phase went round, up or down; the modulator starts again from there */
        p->mod->phase = (uint32_t)(((int64_t)(int32_t)v->phase * p->hard_ratio) >> 16);
        m = drone_sine(p->mod->phase);
    }
    moved = p->glide[DRONE_PD_AMOUNT] + ((m * p->glide[DRONE_PD_TO_PD]) >> 15);
    *amount = (uint32_t)(moved < 0 ? 0 : moved > p->top ? p->top : moved);
    return v->phase + (uint32_t)(m * p->to_phase) * 8u; /* 2^30 * 8: 2 cycles; the wrap of 32 bits is the phase's */
}
/* the three PD waves' frames, each from the phase and the amount that drone_pd_frame gives */
static DRONE_IN_LOOP void drone_pd_saw(drone_block_t *v, drone_pd_piece_t *p, int32_t *restrict out, uint32_t frames)
{
    uint32_t i, amount;
    for (i = 0; i < frames; i++) {
        uint32_t phase = drone_pd_frame(v, p, i, &amount), knee = drone_pd_at(drone_pd_knee, amount, DRONE_PD_SHIFT), bent;
        /* the second part from the cycle's end back: it is a whole cycle exactly when the phase goes round, whatever the slope */
        bent = phase < knee ? drone_pd_part(phase, drone_pd_at(drone_pd_rise, amount, DRONE_PD_SHIFT))
                            : 0u - drone_pd_part(0u - phase, drone_pd_at(drone_pd_fall, amount, DRONE_PD_FALL_SHIFT));
        out[i] += drone_sine(bent - DRONE_PD_HALF / 2u);       /* -cos */
    }
}
static DRONE_IN_LOOP void drone_pd_square(drone_block_t *v, drone_pd_piece_t *p, int32_t *restrict out, uint32_t frames)
{
    uint32_t i, amount;
    for (i = 0; i < frames; i++) {
        uint32_t phase = drone_pd_frame(v, p, i, &amount), rise = drone_pd_at(drone_pd_rise, amount, DRONE_PD_SHIFT);
        out[i] += drone_sine((phase & DRONE_PD_HALF) + drone_pd_part(phase & (DRONE_PD_HALF - 1u), rise) - DRONE_PD_HALF / 2u);
    }
}
/* PD RESO backward (p->back, the voice's switch): the phase is read from the cycle's end, so the sine fades in and stops where it started. Where the phase goes round the two
 * ways are at the same value (no sine: the mean alone), so the block goes over there and nowhere else (v->back: the way it plays): no jump, whenever the switch moves. A turn
 * of the phase between two calls is not seen: the next one is */
static DRONE_IN_LOOP void drone_pd_reso(drone_block_t *v, drone_pd_piece_t *p, int32_t *restrict out, uint32_t frames)
{
    uint32_t i, amount, last = 0, flip = v->back ? 0xFFFFFFFFu : 0u;
    int waits = v->back != p->back;
    for (i = 0; i < frames; i++) {
        uint32_t phase = drone_pd_frame(v, p, i, &amount), ratio = drone_pd_at(drone_pd_ratio, amount, DRONE_PD_SHIFT);
        if (waits && i && ((int32_t)(phase - last) < 0) != (phase < last))      /* it went round, up or down */
            v->back = p->back, flip = ~flip, waits = 0;
        last = phase;
        phase ^= flip;
        int32_t inverse = (int32_t)(drone_pd_at(drone_pd_inverse, amount, DRONE_PD_SHIFT) >> 5), sine = drone_sine(ratio << 16);     /* 32768 a 1; sin(2 pi r) */
        int32_t mean = ((inverse - ((((sine * inverse) >> 15) * inverse) >> 15)) * 32767) >> 15;
        uint32_t formant = (uint32_t)(((uint64_t)phase * ratio) >> 16);    /* r times the phase, past its whole cycles */
        int32_t fade = (int32_t)((0xFFFFFFFFu - phase) >> 16);             /* 1 - phase: 0 when the phase goes round, where the sine starts again */
        out[i] += ((drone_sine(formant) * fade) >> 16) - mean;  /* the fade and the sine from the same phase, the mean at the same ratio: under a full sample (0.974 at most) */
    }
}
/* a piece's frames of the PD wave `wave`, on its own copies of the piece and of the two blocks: nothing else writes to them, so the loop keeps them in its registers. The
 * blocks then take what the frames moved: each phase and its step, and the way a PD RESO plays */
static DRONE_APART void drone_pd_frames(drone_block_t *block, const drone_pd_piece_t *piece, uint32_t wave, int32_t *restrict out, uint32_t frames)
{
    drone_pd_piece_t p = *piece;
    drone_block_t v = *block, mod = *piece->mod;
    p.mod = &mod;
    if (wave == DRONE_PD_RESO)
        drone_pd_reso(&v, &p, out, frames);
    else if (wave == DRONE_PD_SQUARE)
        drone_pd_square(&v, &p, out, frames);
    else
        drone_pd_saw(&v, &p, out, frames);
    block->phase = v.phase, block->phase_step = v.phase_step, block->back = v.back;
    piece->mod->phase = mod.phase, piece->mod->phase_step = mod.phase_step;
}
/* the noise's depth over a piece of `frames`, 32768 at 127: from where the modulator's block has it (a VCO has no filter, and its four states are free), at once when that is `fresh` */
static void drone_pd_noise_glide(drone_pd_piece_t *p, uint32_t depth, int fresh, uint32_t frames)
{
    int32_t to = p->noise ? (int32_t)(depth & 127u) * 32768 / 127 : 0;
    p->noise_glide = fresh ? to : p->mod->state[0];
    p->noise_move = (to - p->noise_glide) / (int32_t)frames;
    p->mod->state[0] = to;
}
/* where the four glides go in this piece: the amount, held to the top; the three depths (0 with no modulator) */
static void drone_pd_targets(int32_t amount_q8, int32_t top, const uint8_t *depth, int32_t *to)
{
    to[DRONE_PD_AMOUNT] = amount_q8 < 0 ? 0 : amount_q8 > top ? top : amount_q8;
    to[DRONE_PD_TO_PHASE] = depth ? (int32_t)(depth[DRONE_MOD_PHASE] & 127u) * 32768 / 127 : 0;
    to[DRONE_PD_TO_FREQ] = depth ? (int32_t)(depth[DRONE_MOD_FREQ] & 127u) * 32768 / 127 : 0;
    to[DRONE_PD_TO_PD] = depth ? (int32_t)(depth[DRONE_MOD_PD] & 127u) * 256 : 0;
}
/* a PD wave, a full sample at most, added to what `out` has; its pitch on the way to step_to as drone_oscillator's, its amount on the way to `amount_q8` (the VCO's DRONE_VCO_PD,
 * 1/256 of a step). `at_once`: the VCO did not play this wave in the piece before (new, from rest, or another wave): its amount is there from the first frame. `mod`: its
 * modulator, which it plays (its phase, its step's glide and bend as a VCO's), the depths at once too when that block was not a moving modulator in the piece before */
static void drone_pd_oscillator(drone_block_t *v, uint32_t wave, uint32_t step_to, int32_t amount_q8, int at_once, drone_mod_t mod, int32_t *restrict out, uint32_t frames,
                                const int16_t *bend, int32_t bend_depth)
{
    drone_block_t still = { 0 };       /* no modulator: a sine that stays at 0 */
    drone_pd_piece_t p = { .mod = mod.block ? mod.block : &still, .bend = bend, .bend_depth = bend_depth, .noise = mod.noise, .back = mod.back & 1u };
    int mod_fresh = at_once || !mod.block || !mod.block->moving || mod.block->type != DRONE_BLOCK_VCO || mod.block->kind != DRONE_MOD;
    int32_t to[DRONE_PD_NGLIDE];
    uint32_t k;
    p.top = drone_pd_top(wave, step_to > v->phase_step ? step_to : v->phase_step);
    if (at_once)
        v->back = p.back;
    if (mod.block && mod.sync == DRONE_SYNC_RATIO)
        drone_pd_sync(&p, step_to, mod.step_to);
    else if (mod.block && mod.sync == DRONE_SYNC_HARD)
        drone_pd_hard(&p, step_to, mod.step_to);
    drone_pd_targets(amount_q8, p.top, mod.block ? mod.depth : 0, to);
    if (mod_fresh)
        p.mod->phase_step = mod.step_to;
    for (k = 0; k < DRONE_PD_NGLIDE; k++) {
        if (k == DRONE_PD_AMOUNT ? at_once : mod_fresh)
            v->state[k] = to[k];
        p.glide[k] = v->state[k];
        p.move[k] = (to[k] - v->state[k]) / (int32_t)frames;
        p.gliding |= p.move[k] != 0;
        v->state[k] = to[k];            /* where the glide goes, not the rounding of its moves: the next piece starts from there */
    }
    drone_pd_squares(&p);
    drone_pd_noise_glide(&p, mod.noise_depth, mod_fresh, frames);
    p.step_change = drone_step_change(v, step_to, frames);
    p.mod_step_change = drone_step_change(p.mod, mod.step_to, frames);
    drone_pd_frames(v, &p, wave, out, frames);
}
static inline int drone_wave_is_pd(uint32_t wave)       /* PD SAW, PD SQUARE or PD RESO */
{
    return wave >= DRONE_PD_SAW && wave <= DRONE_PD_RESO;
}
/* the pitch of the VCO at place `s`, 1/256 of a semitone: its PITCH as the cables move it (`values`) and its FINE */
static inline int32_t drone_vco_pitch_q8(const drone_block_controls_t *blocks, int32_t (*values)[DRONE_BLOCK_NPARAM], uint32_t s)
{
    return values[s][DRONE_VCO_PITCH] + ((int32_t)(blocks[s].param[DRONE_VCO_FINE] & 127) - 64) * 2;
}
/* the phase step of the VCO at place `s`: its pitch's. A modulator after a VCO, with the voice's sync on a ratio (`sync`, mod_sync at DRONE_SYNC_RATIO), is on the simple ratio of that VCO's step nearest
 * to its own pitch, to the step, and nowhere else (drone_sync_ratio): 11 places in its four octaves */
static uint32_t drone_vco_step(const drone_block_controls_t *blocks, int32_t (*values)[DRONE_BLOCK_NPARAM], uint32_t s, uint32_t sync)
{
    uint32_t own = drone_step_q8(drone_vco_pitch_q8(blocks, values, s)), wave, n;
    if (sync != DRONE_SYNC_RATIO || !s || blocks[s].kind != DRONE_MOD || blocks[s - 1u].type != DRONE_BLOCK_VCO)
        return own;
    wave = drone_step_q8(drone_vco_pitch_q8(blocks, values, s - 1u));
    n = drone_sync_nearest(wave, own);
    return wave / drone_sync_ratio[n].q * drone_sync_ratio[n].p + wave % drone_sync_ratio[n].q * drone_sync_ratio[n].p / drone_sync_ratio[n].q;
}
/* the modulator of the VCO at place `s`: the VCO after it when that is a DRONE_MOD, at its own pitch (drone_vco_step), with the voice's depths */
static drone_mod_t drone_mod_of(drone_voice_t *v, const drone_block_controls_t *blocks, int32_t (*values)[DRONE_BLOCK_NPARAM], uint32_t s, const uint8_t *depth, uint32_t sync)
{
    drone_mod_t mod = { .depth = depth, .sync = (uint8_t)sync };
    if (s + 1u < DRONE_SLOTS && blocks[s + 1u].type == DRONE_BLOCK_VCO && blocks[s + 1u].kind == DRONE_MOD) {
        mod.block = &v->block[s + 1u];
        mod.step_to = drone_vco_step(blocks, values, s + 1u, sync);
    }
    return mod;
}
/* a VCO's own wave (not a STRING, not a source) into `out`: a PD wave, with its amount at once when `fresh`, playing its modulator `mod`; one of the three plain ones; or, a
 * modulator, nothing: the sound goes through it, and the PD wave before it plays it */
static void drone_vco_wave(drone_block_t *v, uint32_t wave, uint32_t step_to, int32_t amount_q8, int fresh, drone_mod_t mod, int32_t *restrict out, uint32_t frames,
                           const int16_t *bend, int32_t bend_depth)
{
    if (drone_wave_is_pd(wave))
        drone_pd_oscillator(v, wave, step_to, amount_q8, fresh, mod, out, frames, bend, bend_depth);
    else if (wave != DRONE_MOD)
        drone_oscillator(v, wave, step_to, out, frames, bend, bend_depth);
}

/* ---- the string: a bowed string as a waveguide (as STK's Bowed), a loop of two delay lines. The bow pushes the string
 * at its own speed (SPEED); how hard it grips is the bow table's friction (a higher PRESS keeps it up longer as the string slips).
 * It touches the string a part of the way from the bridge (POINT). The wave goes from the bow down the neck, comes back
 * inverted at the nut into the bridge line, and from the bridge, inverted and with its highs cut by a one-pole low-pass
 * (BRIGHT), back to the bow. A round loses a part (RING). The string sounds by itself and keeps going; what comes in only
 * pushes it, and its own sound is what goes on ---- */
#define DRONE_STRING_OFF 655            /* a bow slower than this (0.02 of a full sample) comes off the string: its push goes down to nothing with it */
#define DRONE_STRING_DRIVE 7            /* what comes in is added to the bow's push, divided by 2^this. A full-level voice taken at FEEDBACK 127, a saw at the string's own pitch
                                         * or an octave or a fifth from it, with RING at its start, keeps the lines (16 bits) under their top for six seconds; 6 and less do not (at the string's own pitch) */
#define DRONE_STRING_OUT 240            /* the bridge line's wave times this / 256 is the voice's: with SPEED 127 and the others at their start the wave is under
                                         * a full sample before drone_soft, at every pitch (31600 at the worst, pitch 45); a bow nearer the bridge or pressed harder (PRESS up: a smaller slope) goes over it */

/* the friction, 16384 for none lost .. 0, for a slip velocity of |v| * PRESS's slope / 32768 of 0 .. 4 in 16 steps:
 * (|v| + 0.75) ^ -4, at most 1 */
static const uint16_t drone_string_friction[65] = {
    16384, 16384, 16384, 16384, 16384, 12856, 10228, 8239, 6711, 5521, 4584, 3837, 3236, 2749, 2350, 2020, 1747,
    1518, 1326, 1163, 1024, 905, 803, 716, 639, 573, 515, 464, 419, 380, 345, 314, 286, 262, 240, 220, 202, 186,
    172, 159, 147, 136, 126, 117, 109, 102, 95, 89, 83, 78, 73, 68, 64, 60, 57, 53, 50, 47, 45, 42, 40, 38, 36, 34, 32,
};

/* The values' maps, 128 steps each; the screen reads some of them (view.h) */
/* PRESS: the friction's slope in 1/256, 6 .. 2 .. 0.4, geometric on each half, so that 64 is exactly 2. A smaller slope keeps the
 * friction up as the string slips: the bow grips more, as a heavier bow (STK's Bowed: slope = 5 - 4 pressure), so the knob up is a heavier bow */
static const uint16_t drone_string_slope_q8[128] = {
    1536, 1510, 1484, 1459, 1434, 1410, 1386, 1362, 1339, 1316, 1294, 1272, 1250, 1229, 1208, 1187,
    1167, 1147, 1128, 1109, 1090, 1071, 1053, 1035, 1017, 1000, 983, 966, 950, 934, 918, 902,
    887, 872, 857, 842, 828, 814, 800, 786, 773, 760, 747, 734, 722, 709, 697, 685,
    674, 662, 651, 640, 629, 618, 608, 598, 587, 577, 568, 558, 548, 539, 530, 521,
    512, 499, 486, 474, 462, 451, 439, 428, 417, 407, 397, 387, 377, 367, 358, 349,
    340, 332, 323, 315, 307, 299, 292, 285, 277, 270, 264, 257, 250, 244, 238, 232,
    226, 220, 215, 209, 204, 199, 194, 189, 184, 180, 175, 171, 166, 162, 158, 154,
    150, 146, 143, 139, 136, 132, 129, 126, 122, 119, 116, 113, 111, 108, 105, 102,
};
/* POINT: how far from the bridge the bow touches, of the string, in 1/65536: 0.40 .. 1/8 .. 0.03, geometric on each half, so that 64 is exactly 1/8 */
static const uint16_t drone_string_point_q16[128] = {
    26214, 25742, 25279, 24823, 24376, 23937, 23506, 23083, 22667, 22259, 21858, 21464, 21078, 20698, 20325, 19959,
    19600, 19247, 18900, 18560, 18226, 17897, 17575, 17258, 16948, 16642, 16343, 16048, 15759, 15475, 15197, 14923,
    14654, 14390, 14131, 13877, 13627, 13381, 13140, 12904, 12671, 12443, 12219, 11999, 11783, 11571, 11362, 11158,
    10957, 10759, 10566, 10375, 10188, 10005, 9825, 9648, 9474, 9303, 9136, 8971, 8810, 8651, 8495, 8342,
    8192, 8009, 7829, 7654, 7482, 7315, 7151, 6991, 6834, 6681, 6531, 6385, 6242, 6102, 5966, 5832,
    5701, 5574, 5449, 5327, 5208, 5091, 4977, 4865, 4756, 4650, 4546, 4444, 4344, 4247, 4152, 4059,
    3968, 3879, 3792, 3707, 3624, 3543, 3464, 3386, 3310, 3236, 3164, 3093, 3024, 2956, 2890, 2825,
    2762, 2700, 2639, 2580, 2522, 2466, 2411, 2357, 2304, 2252, 2202, 2153, 2104, 2057, 2011, 1966,
};
/* RING: the time of a fall of 60 dB, in ms: 0.3 s * (20 / 0.3) ^ (step / 127) */
static const uint16_t drone_string_ring_ms[128] = {
    300, 310, 321, 331, 342, 354, 366, 378, 391, 404, 418, 432, 446, 461, 477, 493,
    509, 526, 544, 562, 581, 601, 621, 642, 663, 686, 709, 733, 757, 783, 809, 836,
    864, 893, 923, 954, 987, 1020, 1054, 1089, 1126, 1164, 1203, 1244, 1285, 1329, 1373, 1419,
    1467, 1516, 1567, 1620, 1675, 1731, 1789, 1849, 1911, 1976, 2042, 2111, 2182, 2255, 2331, 2409,
    2490, 2574, 2661, 2750, 2843, 2938, 3037, 3139, 3245, 3354, 3466, 3583, 3703, 3828, 3957, 4090,
    4227, 4369, 4516, 4668, 4825, 4987, 5155, 5328, 5507, 5692, 5884, 6082, 6286, 6497, 6716, 6942,
    7175, 7416, 7666, 7923, 8190, 8465, 8750, 9044, 9348, 9662, 9987, 10323, 10670, 11029, 11399, 11783,
    12179, 12588, 13012, 13449, 13901, 14369, 14852, 15351, 15867, 16401, 16952, 17522, 18111, 18720, 19349, 20000,
};
/* BRIGHT: the bridge low-pass's pole, in 1/32768: 1 - e^(-2 pi f / rate), f = 500 Hz * 24 ^ (step / 127), 500 Hz .. 12 kHz */
static const uint16_t drone_string_pole_q15[128] = {
    2252, 2307, 2364, 2421, 2480, 2541, 2602, 2665, 2730, 2796, 2864, 2933, 3004, 3076, 3150, 3226,
    3304, 3383, 3464, 3547, 3632, 3718, 3807, 3897, 3990, 4084, 4181, 4279, 4380, 4483, 4589, 4696,
    4806, 4918, 5033, 5149, 5269, 5391, 5515, 5642, 5772, 5904, 6039, 6176, 6317, 6460, 6606, 6755,
    6906, 7061, 7219, 7379, 7543, 7710, 7879, 8052, 8228, 8407, 8590, 8775, 8964, 9156, 9351, 9550,
    9752, 9957, 10165, 10377, 10592, 10810, 11032, 11257, 11485, 11716, 11951, 12189, 12430, 12674, 12922, 13173,
    13426, 13683, 13942, 14205, 14470, 14739, 15010, 15283, 15559, 15838, 16119, 16402, 16687, 16975, 17264, 17555,
    17848, 18143, 18439, 18736, 19034, 19334, 19634, 19934, 20236, 20537, 20839, 21140, 21442, 21743, 22043, 22342,
    22640, 22937, 23233, 23526, 23818, 24107, 24395, 24679, 24961, 25240, 25515, 25787, 26055, 26319, 26580, 26836,
};
/* STRUCTURE: the allpass's delay at the pitch, as a part of the period, in 1/65536. The allpass is w = x + g w[L], y = w[L] - g w, with
 * L a quarter of the period, so that at the pitch w L is exactly a quarter turn and the delay depends on g alone: -arg((-g - j) / (1 + g j)) / (2 pi),
 * which is 1/4 for g = 0 (the allpass is a plain delay of L) and the neck's line is shorter by it, so that the pitch stays. Made by a script (Python,
 * cmath) for the places 0 .. 127 of the knob, g = (place - 64) / 64 * 0.6: -0.6 .. 0 .. +0.59 */
static const uint16_t drone_string_structure_tau_q16[128] = {
    5110, 5255, 5400, 5547, 5695, 5844, 5995, 6146, 6299, 6453, 6608, 6764, 6922, 7080, 7240, 7401,
    7563, 7726, 7890, 8056, 8223, 8390, 8559, 8729, 8900, 9072, 9245, 9419, 9594, 9770, 9947, 10125,
    10304, 10484, 10665, 10846, 11029, 11212, 11396, 11581, 11767, 11954, 12141, 12329, 12518, 12707, 12897, 13087,
    13278, 13470, 13662, 13854, 14047, 14240, 14434, 14628, 14822, 15017, 15212, 15407, 15602, 15797, 15993, 16188,
    16384, 16580, 16775, 16971, 17166, 17361, 17556, 17751, 17946, 18140, 18334, 18528, 18721, 18914, 19106, 19298,
    19490, 19681, 19871, 20061, 20250, 20439, 20627, 20814, 21001, 21187, 21372, 21556, 21739, 21922, 22103, 22284,
    22464, 22643, 22821, 22998, 23174, 23349, 23523, 23696, 23868, 24039, 24209, 24378, 24545, 24712, 24878, 25042,
    25205, 25367, 25528, 25688, 25846, 26004, 26160, 26315, 26469, 26622, 26773, 26924, 27073, 27221, 27368, 27513,
};
/* and the second partial that the allpass makes, as a multiple of the pitch, in 1/4096: for the screen. Made by the same script: the loop's phase,
 * w (D - delay at the pitch) + the allpass's lag at w = 2 pi n, solved for the second root (x = w / the pitch's w, the lag unwrapped from 0); the bridge's
 * low-pass is left out (its delay is the same for every partial, and the neck's line does not hold it). At 98 Hz this agrees with a float model of the
 * whole string to 1 %: g +0.3 2.22, +0.6 2.53, -0.3 1.86, -0.6 1.82 */
static const uint16_t drone_string_structure_second_q12[128] = {
    7422, 7422, 7422, 7423, 7424, 7426, 7427, 7430, 7432, 7435, 7439, 7442, 7446, 7451, 7456, 7461,
    7467, 7473, 7479, 7486, 7493, 7500, 7508, 7517, 7525, 7534, 7544, 7554, 7564, 7574, 7585, 7597,
    7608, 7621, 7633, 7646, 7659, 7673, 7687, 7702, 7717, 7732, 7748, 7764, 7780, 7797, 7814, 7832,
    7850, 7868, 7887, 7907, 7926, 7946, 7967, 7987, 8009, 8030, 8052, 8074, 8097, 8120, 8144, 8168,
    8192, 8217, 8242, 8267, 8293, 8319, 8345, 8372, 8399, 8427, 8455, 8483, 8512, 8541, 8570, 8599,
    8629, 8660, 8690, 8721, 8752, 8784, 8816, 8848, 8880, 8913, 8946, 8980, 9013, 9047, 9081, 9116,
    9150, 9185, 9221, 9256, 9292, 9328, 9364, 9401, 9437, 9474, 9512, 9549, 9587, 9624, 9662, 9701,
    9739, 9778, 9817, 9856, 9895, 9934, 9974, 10014, 10054, 10094, 10134, 10175, 10215, 10256, 10297, 10338,
};
/* the global scale: the steps in semitones from each note to the next, from the root, for each SCALE (the harmonic minor has its seventh up a half step, the melodic minor its
 * way up has its sixth and seventh up) */
static const uint8_t drone_scale_step[DRONE_NSCALE][7] = {
    { 2, 2, 1, 2, 2, 2, 1 }, { 2, 1, 2, 2, 1, 3, 1 }, { 2, 1, 2, 2, 2, 2, 1 },
};
/* the seven notes of the key in rising order, in semitones from C. The first is the ROOT, and the MODE says at which step of the scale the way up from it starts: ROOT C, MAJOR,
 * MODE 2 is C dorian (C D Eb F G A Bb). So a mode changes the notes, and the ROOT stays the first one */
static void drone_scale_notes(const drone_key_t *key, int32_t *note)
{
    const uint8_t *step = drone_scale_step[key->scale < DRONE_NSCALE ? key->scale : DRONE_NSCALE - 1u];     /* a value past its list's end is the end, as the panel and the screen take it */
    uint32_t mode = key->mode < 1u ? 0u : key->mode > 7u ? 6u : key->mode - 1u, n;
    int32_t at = key->root < 11u ? key->root : 11u;
    for (n = 0; n < 7u; n++) {
        note[n] = at;
        at += step[(mode + n) % 7u];
    }
}
/* and the delay that low-pass puts in the loop, which the neck's line leaves out so that the string stays in tune, in 1/4096 frame.
 * Measured, not (1 - pole) / pole: a string has more than its first harmonic, so at 500 Hz it is 11.3 frames and not 13.5. How: a
 * floating-point model of this loop (STK's Bowed, the same lines and low-pass), at pitches 36 .. 72, found the delay that puts the period
 * right (by the wave's autocorrelation) for the steps 0, 8, ... 120 and 127: 11.28, 9.26, 7.49, 6.06, 4.94, 3.94, 3.18, 2.54, 1.98,
 * 1.55, 1.19, 0.90, 0.68, 0.51, 0.36, 0.25 and 0.17 frames (the mean over the pitches; it falls a little with the pitch, and the string
 * has a dip near pitch 54 at the darkest end: 0.25 % there). Between the steps: a straight line in the logarithm. Around the start
 * (steps 64 .. 96) 0.03 frame was taken off, so that a string at BRIGHT 79 is in tune within 0.05 % at every pitch from 30 to 78 */
static const uint16_t drone_string_loop_q12[128] = {
    46191, 45068, 43971, 42900, 41855, 40834, 39838, 38866, 37916, 36930, 35968, 35031, 34118, 33227, 32360, 31514,
    30690, 29891, 29113, 28354, 27614, 26893, 26190, 25505, 24837, 24212, 23603, 23008, 22427, 21861, 21308, 20768,
    20242, 19680, 19133, 18600, 18081, 17576, 17085, 16606, 16140, 15716, 15303, 14899, 14506, 14123, 13749, 13384,
    13028, 12672, 12326, 11988, 11658, 11337, 11024, 10719, 10422, 10107, 9800, 9502, 9212, 8930, 8656, 8389,
    8130, 7886, 7648, 7417, 7193, 6974, 6761, 6553, 6351, 6147, 5949, 5756, 5569, 5387, 5210, 5037,
    4870, 4708, 4551, 4398, 4249, 4104, 3964, 3827, 3694, 3572, 3454, 3339, 3226, 3117, 3010, 2906,
    2805, 2709, 2616, 2525, 2436, 2349, 2265, 2183, 2102, 2018, 1935, 1855, 1777, 1701, 1627, 1555,
    1485, 1420, 1356, 1294, 1234, 1175, 1118, 1062, 1008, 958, 909, 861, 815, 770, 725, 682,
};

/* ---- the bow's body (the design is Bow Craft's Draft 5, in fixed point). PRESS puts the bow's arm: below 32 on the knob it is in the
 * air, at a height of the top one (value 0: all of it, 31: 1/32), from 32 on it is on the string, a force from 0 to 1 (a half at 64). The bow's tip
 * is a mass on a soft spring to the arm (the bow stick, 3.5 Hz) and, when it is under the string's line, on a stiff one-sided spring (the
 * string and the hair, 150 Hz) with a damper that BOUNCE sets: the arm goes down and the tip lands, it jumps up again, each time lower, and lifts when the arm lifts.
 * The unit of force is the PRESS force: at rest the tip presses with exactly the arm's force. One frame, semi-implicit Euler: the stiffest spring
 * turns 0.02 radian a frame, so it is stable at the engine's rate. The formats, with the biggest value each can take (the clamp keeps the depth to it):
 *   arm and depth  q24, the top height 1:  -1 .. 1 for the arm, -2 .. 1/8 for the depth, so a difference of them (3 at most) is 1.6e6 after its shift
 *   speed          q32, in height a frame: the fastest a tip goes (a drop from the top, 38 heights a second) is 3.7e6 of 2^31
 *   contact        q32: 0.1168 a depth step, 2^21 of depth is 2.5e5; with the damper at most 4e5, and its force (61.4 a step) 1.6e7 (a force of 245)
 * Every product is 32 bits. ---- */
#define DRONE_TIP_STICK 1067            /* (arm - depth) >> 5, times this, over 2^19: the stick spring's push on the speed a frame (3.5 Hz) */
#define DRONE_TIP_STICK_DAMP 21         /* the speed times this, over 2^18: the stick's own damper, 0.08 of critical */
#define DRONE_TIP_CONTACT 7657          /* (depth >> 3) times this, over 2^13: the contact spring's push (150 Hz) */
#define DRONE_TIP_BED 9129              /* where the tip rests on an arm of 1: 1/1829 of it (the two springs' share), q24 */
#define DRONE_TIP_FORCE 3932            /* the contact's push times this, over 2^6: the force in q16, 1 is 65536 */
#define DRONE_TIP_DEPTH_TOP (1 << 21)   /* the depth under the line, never more than this (a drop from the top goes to a 50th of it) */
#define DRONE_TIP_DEPTH_BOTTOM (-(2 << 24))
#define DRONE_TIP_BAND 5                /* the force times this, over 2^6, is how much of the bow's push is there: all of it from 1/20 of a force (3277 of 65536) */
#define DRONE_TIP_HIT 21                /* the speed of a landing times this, over 2^13, is the hit's top: 250 a height a second, as the page */
#define DRONE_TIP_HIT_TOP 12000         /* and the hit's top is no more than this (37 % of a full sample in each line; the hardest drop tried gives 8900) */

/* the damper's coefficient of the contact, 2 * zeta * 2 pi 150 Hz / rate, in q16, for BOUNCE 0 .. 127 (0 .. 100 %): the zeta of a bounce that gives back
 * 0.7 * BOUNCE of the speed (e = exp(-pi zeta / sqrt(1 - zeta^2))), and 1 (critical: the bow lands dead) with none */
static const uint16_t drone_string_bounce_damp[128] = {
    2800, 2397, 2297, 2223, 2161, 2108, 2059, 2015, 1974, 1935, 1899, 1864, 1831, 1800, 1770, 1740,
    1712, 1685, 1659, 1633, 1609, 1585, 1561, 1538, 1516, 1494, 1473, 1452, 1431, 1411, 1392, 1373,
    1354, 1335, 1317, 1299, 1282, 1264, 1247, 1231, 1214, 1198, 1182, 1167, 1151, 1136, 1121, 1106,
    1091, 1077, 1063, 1049, 1035, 1021, 1008, 994, 981, 968, 955, 943, 930, 918, 906, 893,
    881, 870, 858, 846, 835, 824, 812, 801, 790, 779, 769, 758, 747, 737, 727, 716,
    706, 696, 686, 676, 667, 657, 647, 638, 628, 619, 610, 601, 592, 583, 574, 565,
    556, 547, 539, 530, 522, 513, 505, 497, 488, 480, 472, 464, 456, 448, 440, 433,
    425, 417, 410, 402, 395, 387, 380, 373, 365, 358, 351, 344, 337, 330, 323, 316,
};
/* the hit when the bow lands: a half sine of 1 ms in q15, which goes into both lines at the bow */
static const uint16_t drone_string_hit[DRONE_STRING_HIT] = {
    1170, 3503, 5818, 8103, 10348, 12539, 14667, 16720, 18688, 20560, 22328,
    23982, 25514, 26915, 28180, 29301, 30273, 31090, 31749, 32246, 32579, 32746,
    32746, 32579, 32246, 31749, 31090, 30273, 29301, 28180, 26915, 25514, 23982,
    22328, 20560, 18688, 16720, 14667, 12539, 10348, 8103, 5818, 3503, 1170,
};

/* PRESS's place (1/256 of a step, 0 .. 127 * 256) as the arm, q24: -1 .. 0 in the air (0 at 32, the top at 0), then the force 0 .. 1/2 up to 64 and 1/2 .. 1 up to 127,
 * each in a straight line. The screen reads it too */
static int32_t drone_string_arm(int32_t place_q8)
{
    if (place_q8 < 32 * 256)
        return -((32 * 256 - place_q8) << 11);
    if (place_q8 <= 64 * 256)
        return (place_q8 - 32 * 256) << 10;
    return (1 << 23) + (((place_q8 - 64 * 256) << 15) / 63);
}

/* the tip rests on the arm: in the air at its height, on the string with the force the arm has. A string from rest starts it so, and it makes no hit */
static void drone_tip_rest(drone_tip_t *tip, int32_t arm)
{
    tip->speed = 0;
    tip->touching = arm >= 0;
    tip->depth = arm >= 0 ? ((arm >> 7) * DRONE_TIP_BED) >> 17 : arm;
    tip->contact = arm >= 0 ? ((tip->depth >> 3) * DRONE_TIP_CONTACT) >> 13 : 0;
}

/* the tip one frame on, the arm at `arm` (q24). `damp`: the contact's damper (drone_string_bounce_damp). Gives the speed of a landing, in
 * the speed's unit, when it arrives on the string this frame, or -1. The damper is not cut at 0 in the dynamics (a cut makes BOUNCE 0 leave and land again);
 * the force that reads `contact` is */
static int32_t drone_tip_step(drone_tip_t *tip, int32_t arm, int32_t damp)
{
    int32_t landed = -1;
    tip->speed += ((((arm - tip->depth) >> 5) * DRONE_TIP_STICK) >> 19) - ((tip->speed * DRONE_TIP_STICK_DAMP) >> 18) - tip->contact;
    tip->depth += (tip->speed + 128) >> 8;
    tip->depth = tip->depth > DRONE_TIP_DEPTH_TOP ? DRONE_TIP_DEPTH_TOP : tip->depth < DRONE_TIP_DEPTH_BOTTOM ? DRONE_TIP_DEPTH_BOTTOM : tip->depth;
    if (tip->depth >= 0) {
        tip->contact = (((tip->depth >> 3) * DRONE_TIP_CONTACT) >> 13) + (((tip->speed >> 4) * damp) >> 12);
        if (!tip->touching)
            landed = tip->speed > 0 ? tip->speed : 0;
        tip->touching = 1;
    } else {
        tip->contact = 0;
        tip->touching = 0;
    }
    return landed;
}

/* the friction's slope for a force (q16) of the bow on the string: the table's place is the force times 128 (a half is the table's 64: 512, the slope that PRESS 64
 * always had), and past 127 the table's end. No force is 6.0 (the bow is not gripping then: see the gate) */
static int32_t drone_string_slope(int32_t force)
{
    return drone_between(drone_string_slope_q8, force > 127 * 512 ? 127 * 256 : force >> 1);
}

/* the force of the bow on the string, q16 (1 is the force of PRESS at 127): the contact's push, or 0 when it is in the air or the damper has the upper hand */
static int32_t drone_tip_force(const drone_tip_t *tip)
{
    return tip->contact > 0 ? (tip->contact * DRONE_TIP_FORCE) >> 6 : 0;
}

/* the string's period for a phase step, in 1/65536 frame: the pitch folded by octaves into the room the lines have */
static int32_t drone_string_period(uint32_t step)
{
    uint32_t period = 0xFFFFFFFFu / ((step >> 8) | 1u);    /* 2^32 / step, 1/256 frame */
    while (period > DRONE_STRING_MAX)
        period >>= 1;
    while (period < DRONE_STRING_MIN)
        period <<= 1;
    return (int32_t)(period << 8);
}

/* the sample that went into the ring `delay` (1/65536 frame, 2 frames and more) frames ago, between its two nearest */
static inline int32_t drone_string_read(const int16_t *ring, uint32_t size, uint32_t at, uint32_t delay)
{
    uint32_t newer = at + size - (delay >> 16), older;
    if (newer >= size)
        newer -= size;
    older = newer ? newer - 1u : size - 1u;
    return ring[newer] + (((ring[older] - ring[newer]) * (int32_t)((delay >> 8) & 255u)) >> 8);
}

static inline int32_t drone_string_saturated(int32_t value)
{
    return value > 32767 ? 32767 : value < -32768 ? -32768 : value;
}

/* a part of the period, `part` / 65536, in 1/65536 frame: in two halves, so that no product is 64 bits */
static inline int32_t drone_string_part(int32_t period, uint32_t part)
{
    return (int32_t)(((uint32_t)period >> 16) * part + ((((uint32_t)period & 0xFFFFu) * part) >> 16));
}

/* the neck line's delay, 1/65536 frame: the period less the bridge line's (`bridge_delay`), the low-pass's (`loop`) and the allpass's at the pitch
 * (`structure_delay`), so that the string stays in tune. Two frames at least (the line is read between two): a high pitch with a dark bridge, or an
 * allpass that delays much, has no more room, and is not in tune */
static inline int32_t drone_string_neck(int32_t period, int32_t bridge_delay, int32_t loop, int32_t structure_delay)
{
    int32_t neck = period - bridge_delay - loop - structure_delay;
    return neck < 2 << 16 ? 2 << 16 : neck;
}

/* the bow's speed for SPEED's place (1/256 of a step), of a full sample (32768): 0 at the bottom, an eighth at 64, a quarter at
 * the top, a straight line each side */
static int32_t drone_string_speed(int32_t place_q8)
{
    return place_q8 <= 64 * 256 ? place_q8 >> 2 : 4096 + (place_q8 - 64 * 256) * 16 / 63;
}

/* what the string's bridge low-pass takes from the sound at the string's pitch in a round, in 1/65536 bit: 0.5 log2(1 + (1 - a) (w / a)^2) at w = 2 pi / `period` (1/65536
 * frame), `pole` its a (1/32768). This runs once a call: it divides */
static uint32_t drone_string_takes(int32_t period, int32_t pole)
{
    uint32_t omega = 1686629713u / ((uint32_t)period >> 4);         /* 2 pi / period, 1/65536 radian a frame */
    uint32_t ratio = (omega << 15) / (uint32_t)pole, r2, q;
    ratio = ratio > 4u << 16 ? 4u << 16 : ratio;                     /* w / a, 1/65536: past 4 the string has no pitch left to tune */
    r2 = ((ratio >> 4) * (ratio >> 4)) >> 12;                        /* its square, 1/4096 */
    q = ((uint32_t)(32768 - pole) * r2) >> 11;                       /* (1 - a) (w / a)^2, 1/65536 */
    q = q > 65535u ? 65535u : q;
    return (47274u * (q - (q * q >> 17))) >> 16;                     /* 0.5 log2(1 + q) = (q - q q / 2) / (2 ln 2), in 1/65536 bit */
}
/* what a round must lose for the sound to fall 60 dB in `ring_ms`, in 1/65536 bit: 3 log2(10) bits of a round at 1 ms */
static uint32_t drone_string_loses(int32_t period, int32_t ring_ms)
{
    return (((uint32_t)period >> 12) * 925u + (uint32_t)ring_ms / 2u) / (uint32_t)ring_ms;
}
static int32_t drone_string_halved(uint32_t bits)       /* 2^-bits, 1/65536 (never all of it: 65535), for bits in 1/65536 bit */
{
    uint32_t f = bits & 0xFFFFu;                                     /* 2^-f for f in 0 .. 1: 1 - 0.6931 f + 0.1931 f f */
    f = 65536u - ((f * 45426u) >> 16) + (((f * f >> 16) * 12655u) >> 16);
    f = bits >> 16 > 15u ? 0u : f >> (bits >> 16);
    return (int32_t)(f > 65535u ? 65535u : f);
}

/* what a round of the string keeps, in 1/65536 (never all of it: 65535), for the sound to fall 60 dB in `ring_ms`. `period`:
 * the string's, 1/65536 frame; `pole`: the bridge's low-pass's, 1/32768. That low-pass takes some of the string's pitch
 * itself (drone_string_takes), and a round keeps that much more to make up for
 * it, so that RING's time is the same at every pitch; when it takes more than the RING time allows (a high pitch, a dark
 * bridge) the round keeps nearly all, and the fall is as long as the low-pass makes it. A round never keeps more than all,
 * so the string cannot grow. This runs once a call: it divides */
static int32_t drone_string_loss(int32_t period, int32_t ring_ms, int32_t pole)
{
    uint32_t takes = drone_string_takes(period, pole), bits = drone_string_loses(period, ring_ms);
    return bits <= takes ? 65535 : drone_string_halved(bits - takes);
}
/* a BOW's own feedback loop: further down, after the DJ filter, whose low-pass it takes */
static void drone_loop_call(drone_loop_t *loop, const int32_t *loop_q8, uint32_t frames);
static void drone_loop_back(drone_loop_t *loop);
static void drone_loop_piece(drone_loop_t *loop, int32_t *back, uint32_t at, uint32_t frames, int32_t cut_q8, uint32_t resonance);

/* the string's wave, in place of what `out` has; what is in `out` pushes the string. Its pitch goes on its way to
 * step_to over the call, as the other waves': the period glides in a straight line, the bow's speed, the bow's arm and the bow's place on
 * the string with it, and STRUCTURE's gain and delay. The other values (BOUNCE, RING, BRIGHT) are as they are for the call; a bank LFO moves them in steps
 * of a call. `value_q8`: the seven values in 1/256 of a step (drone_string_values).
 * `bend` and `bend_depth` as in drone_oscillator: the step times (1 + x) is the period over (1 + x), here the period
 * times 1 - x + x * x, a frame at a time (a second-order series: no division in the loop), and kept inside the room.
 * STRUCTURE's allpass is on the nut's reflection (the bridge's line, and so POINT, is as it was; at 64 the allpass is a plain delay and the sound is as it was): a quarter
 * of the period long, in whole frames (a read between two is a low-pass in the loop), so that at the pitch it delays by a part of the period that only its gain g sets
 * (drone_string_structure_tau_q16), which the neck's line leaves out, with what L is short of a quarter of the period. Its other partials, which see the allpass's gain and its
 * delay at their own frequency, come out of tune. L is a quarter of the period at the end of the call, so it steps by a frame only between calls; g and the delay glide.
 * Per frame it takes 2 multiplies for the allpass and 2 for the delay's part: all 32-bit, and no table read.
 * The bow's tip is on the arm that PRESS holds, a frame at a time (drone_tip_step): its force on the string is the friction's slope and
 * how much of the bow's push is there (it is none in the air, and all of it from a small force), and a landing makes a hit on the string.
 * `loop_q8`: its own feedback loop's five values in 1/256 of a step (DRONE_LOOP_...). With FEEDBACK above 0, the string's sound goes back into the bow's speed, 32 frames
 * late, a piece at a time (drone_loop_piece): the whole speed grips and slips, so a still bow on the string can keep it going. With FEEDBACK 0 the loop does no work,
 * and none when the loop takes another voice (its `source` not DRONE_LOOP_SELF): drone_loop_take has put that sound in `out` */
static void drone_string(drone_string_t *s, uint32_t step_to, int32_t *out, uint32_t frames,
                         const int16_t *bend, int32_t bend_depth, const int32_t *value_q8, const int32_t *loop_q8)
{
    int32_t to = drone_string_period(step_to), change, bow_to = drone_string_speed(value_q8[DRONE_STRING_SPEED]), bow_change, bridge_change;
    int32_t pole = drone_between(drone_string_pole_q15, value_q8[DRONE_STRING_BRIGHT]);
    int32_t loop = drone_between(drone_string_loop_q12, value_q8[DRONE_STRING_BRIGHT]) * 16;
    int32_t loss = drone_string_loss(to, drone_between(drone_string_ring_ms, value_q8[DRONE_STRING_RING]), pole);
    int32_t damp = drone_between(drone_string_bounce_damp, value_q8[DRONE_STRING_BOUNCE]);
    int32_t arm_to = drone_string_arm(value_q8[DRONE_STRING_PRESS]), arm_change;
    int32_t point = drone_between(drone_string_point_q16, value_q8[DRONE_STRING_POINT]);
    /* STRUCTURE: the allpass's gain g = (place - 64) / 64 * 0.6 and the part of the period that it delays the pitch by, both in 1/2^24 (the table's 1/65536 times 256) */
    int32_t structure_to = (value_q8[DRONE_STRING_STRUCTURE] - 64 * 256) * 3072 / 5, structure_change;
    int32_t tau_to = drone_between(drone_string_structure_tau_q16, value_q8[DRONE_STRING_STRUCTURE]) << 8, tau_change;
    int32_t allpass_frames = to >> 18;                  /* L: a quarter of the period, whole frames (the rest of it goes to the neck's line, which is read between two) */
    /* the bridge line's delay at the end of the call: the period times POINT, in two parts so that no product is 64 bits */
    int32_t bridge_to = (to >> 16) * point + ((((to & 0xFFFF) * point) >> 16));
    uint32_t i;
    drone_loop_t *bow_loop = &s->loop;
    int own_loop = bow_loop->source == DRONE_LOOP_SELF, loop_on = own_loop && loop_q8[DRONE_LOOP_FEEDBACK] > 0;
    uint32_t resonance = (uint32_t)(loop_q8[DRONE_LOOP_RESONANCE] + 128) >> 8;        /* the low-pass takes whole steps */
    int32_t loop_back[DRONE_FB_PIECE];  /* what comes back through the loop in this piece of the call */
    bridge_to = bridge_to < 2 << 16 ? 2 << 16 : bridge_to;
    if (!s->period) {                                   /* from rest: at its pitch, its bow, its arm and its place at once, the tip still on the arm: no hit */
        s->period = to;
        s->bow = bow_to;
        s->bridge_delay = bridge_to;
        s->arm = arm_to;
        s->structure = structure_to;
        s->tau = tau_to;
        drone_tip_rest(&s->tip, arm_to);
    }
    change = (to - s->period) / (int32_t)frames;
    bow_change = (bow_to - s->bow) / (int32_t)frames;
    bridge_change = (bridge_to - s->bridge_delay) / (int32_t)frames;
    arm_change = (arm_to - s->arm) / (int32_t)frames;
    structure_change = (structure_to - s->structure) / (int32_t)frames;
    tau_change = (tau_to - s->tau) / (int32_t)frames;
    if (own_loop) {
        if (loop_on && !bow_loop->on)
            drone_loop_back(bow_loop);
        bow_loop->on = (uint8_t)loop_on;
        if (loop_on)
            drone_loop_call(bow_loop, loop_q8, frames);
        else                                            /* the comb off: its line is cleared when it comes back */
            bow_loop->comb_gain = bow_loop->comb_gain_to = 0, bow_loop->comb_left = 0;
    }
    for (i = 0; i < frames; i++) {
        int32_t period = s->period += change, neck_delay, bridge_out, neck_out, bridge_refl, nut_refl, diff, slip, push, sample, landed, force, gate, hit = 0;
        int32_t gain, back, sum, allpass_delay, speed_now, speed_size;
        uint32_t table, part;
        if (bend) {
            int32_t x = (bend[i] * bend_depth) >> 7;    /* 15 bits */
            period += ((period >> 14) * (((x * x) >> 15) - x)) >> 1;
            period = period < (int32_t)(DRONE_STRING_MIN << 8) ? (int32_t)(DRONE_STRING_MIN << 8)
                     : period > (int32_t)(DRONE_STRING_MAX << 8) ? (int32_t)(DRONE_STRING_MAX << 8) : period;
        }
        s->bow += bow_change;
        s->bridge_delay += bridge_change;
        s->arm += arm_change;
        s->structure += structure_change;
        s->tau += tau_change;
        landed = drone_tip_step(&s->tip, s->arm, damp);
        if (landed >= 0) {                              /* a hit on the string, as big as the landing's speed */
            landed = (landed * DRONE_TIP_HIT) >> 13;
            s->hit_size = (int16_t)(landed > DRONE_TIP_HIT_TOP ? DRONE_TIP_HIT_TOP : landed);
            s->hit_at = 0;
        }
        if (s->hit_at < DRONE_STRING_HIT)
            hit = (s->hit_size * (int32_t)drone_string_hit[s->hit_at++]) >> 15;
        force = drone_tip_force(&s->tip);
        gate = (force * DRONE_TIP_BAND) >> 6;           /* the bow pushes only while it presses, and by how much: all of it from a small force */
        /* what the allpass delays the pitch by: tau of the period, less what L is short of a quarter of the period (exact at g = 0, where the allpass is a plain delay of L) */
        allpass_delay = drone_string_part(period, (uint32_t)s->tau >> 8) - ((period >> 2) - (allpass_frames << 16));
        neck_delay = drone_string_neck(period, s->bridge_delay, loop, allpass_delay);
        bridge_out = drone_string_read(s->bridge, DRONE_STRING_BRIDGE, s->bridge_at, (uint32_t)s->bridge_delay);
        neck_out = drone_string_read(s->neck, DRONE_STRING_NECK, s->neck_at, (uint32_t)neck_delay);
        s->low += ((((bridge_out * loss + 32768) >> 16) - s->low) * pole + 16384) >> 15;      /* to the nearest: a long RING loses no more than it should */
        bridge_refl = -s->low;
        /* STRUCTURE's allpass, on the nut's reflection (so the bow's place from the bridge is the string's own): w = x + g w[L], y = w[L] - g w, with L a quarter of
         * the period in whole frames: no read between two, which would be a low-pass in the loop (g: 1/65536) */
        gain = s->structure >> 8;
        back = s->allpass[s->allpass_at >= (uint32_t)allpass_frames ? s->allpass_at - (uint32_t)allpass_frames : s->allpass_at + DRONE_STRING_ALLPASS - (uint32_t)allpass_frames];
        sum = drone_string_saturated(neck_out + ((gain * back + 32768) >> 16));
        s->allpass[s->allpass_at] = (int16_t)sum;
        s->allpass_at = s->allpass_at + 1u == DRONE_STRING_ALLPASS ? 0u : s->allpass_at + 1u;
        nut_refl = ((gain * sum + 32768) >> 16) - back;         /* -y: the nut turns the wave over */
        speed_now = s->bow;                             /* the bow's speed, and what comes back through the loop: the whole speed grips and slips */
        if (loop_on) {
            if (!(i & (DRONE_FB_PIECE - 1u)))
                drone_loop_piece(bow_loop, loop_back, i, frames - i < DRONE_FB_PIECE ? frames - i : DRONE_FB_PIECE, loop_q8[DRONE_LOOP_CUTOFF], resonance);
            speed_now += drone_limited(loop_back[i & (DRONE_FB_PIECE - 1u)] >> 2, DRONE_LOOP_RANGE);   /* a full sample back is the bow's top speed */
        }
        diff = speed_now - (bridge_refl + nut_refl);    /* the bow's speed less the string's */
        diff = diff > 65535 ? 65535 : diff < -65535 ? -65535 : diff;
        slip = ((diff < 0 ? -diff : diff) * drone_string_slope(force)) >> 8;    /* 19 bits */
        table = (uint32_t)slip >> 11;                   /* the table's place, in sixteenths */
        if (table >= 64u) {
            part = 0;
            table = 64u;
        } else {
            part = ((uint32_t)slip >> 3) & 255u;
        }
        push = (int32_t)drone_string_friction[table];
        if (part)
            push += (((int32_t)drone_string_friction[table + 1u] - push) * (int32_t)part) >> 8;
        push = (diff * push) >> 14;
        speed_size = speed_now < 0 ? -speed_now : speed_now;
        if (speed_size < DRONE_STRING_OFF)              /* it comes off the string: 25 / 16384 is 1 / 655. A speed the other way keeps its sign in the push */
            push = (push * speed_size * 25) >> 14;
        if (gate < 256)
            push = (push * gate) >> 8;
        push += hit + (drone_limited(out[i], 32767) >> DRONE_STRING_DRIVE);
        s->neck[s->neck_at] = (int16_t)drone_string_saturated(bridge_refl + push);
        s->bridge[s->bridge_at] = (int16_t)drone_string_saturated(nut_refl + push);
        s->neck_at = s->neck_at + 1u == DRONE_STRING_NECK ? 0u : s->neck_at + 1u;
        s->bridge_at = s->bridge_at + 1u == DRONE_STRING_BRIDGE ? 0u : s->bridge_at + 1u;
        sample = (bridge_out * DRONE_STRING_OUT) >> 8;
        s->mean += sample - (s->mean >> 10);
        sample -= s->mean >> 10;
        out[i] = drone_soft(sample);                    /* a bow fast, near the neck, goes over a full sample: bent, not wrapped */
        if (loop_on)                                    /* bent softly to a full sample again, as the feedback cable's, so a loop does not grow */
            bow_loop->ring[(bow_loop->ring_at + i) % DRONE_FB_RING] = (int16_t)drone_soft(out[i]);
    }
    bow_loop->ring_at = (uint16_t)((bow_loop->ring_at + frames) % DRONE_FB_RING);
    bow_loop->moving = 1;
}

/* ---- the filters: each takes a block of the wave and leaves what it lets through, -32767..32767.
 * The block's cutoff is the coefficient of one stage; its resonance is the filter's own (see drone_filter) ---- */

/* a filter's output state (256 times a sample, at DRONE_DRIVE) back to a full sample, softly: a resonance above that is
 * bent, not cut. No limit first: drone_soft is flat from 1.5 full samples, which a limit at one full sample doubled is past already */
static inline int32_t drone_filter_out(int32_t state_q8)
{
    return drone_soft((state_q8 >> 8) * (256 / DRONE_DRIVE));
}

/* four one-pole stages in a row; the last one's output, times up to 4.2, is taken from the input */
static void drone_ladder(drone_block_t *v, int32_t *restrict wave, uint32_t frames)
{
    int32_t *stage = v->state;
    uint32_t i;
    for (i = 0; i < frames; i++) {
        int32_t pole = DRONE_GLIDE(v->cutoff), back_quarter = DRONE_GLIDE(v->resonance);
        int32_t in = drone_soft(((wave[i] * DRONE_DRIVE) >> 8) - (drone_times_q14(stage[3], back_quarter) >> 6)) * 256;
        stage[0] += drone_times_q14(in - stage[0], pole);
        stage[1] += drone_times_q14(stage[0] - stage[1], pole);
        stage[2] += drone_times_q14(stage[1] - stage[2], pole);
        stage[3] += drone_times_q14(stage[2] - stage[3], pole);
        wave[i] = drone_filter_out(stage[3]);
    }
}

/* two one-pole stages; what is between them, times up to 2.1 and cut off flat, goes back to the input */
static void drone_ms20(drone_block_t *v, int32_t *restrict wave, uint32_t frames)
{
    int32_t *stage = v->state;
    uint32_t i;
    for (i = 0; i < frames; i++) {
        int32_t pole = DRONE_GLIDE(v->cutoff), back_half = DRONE_GLIDE(v->resonance);
        int32_t back = drone_limited(2 * drone_times_q14(stage[0] - stage[1], back_half), DRONE_MS20_CLIP);
        stage[0] += drone_times_q14(wave[i] * DRONE_DRIVE - stage[0] + back, pole);
        stage[1] += drone_times_q14(stage[0] - stage[1], pole);
        wave[i] = drone_filter_out(stage[1]);
    }
}

/* a state-variable filter (low is the output, band feeds the resonance); each of its two stages gives way softly
 * when it is loud, which also keeps its resonance near a full sample */
static void drone_polivoks(drone_block_t *v, int32_t *restrict wave, uint32_t frames)
{
    int32_t *low = &v->state[0], *band = &v->state[1];
    uint32_t i;
    for (i = 0; i < frames; i++) {
        int32_t cutoff = DRONE_GLIDE(v->cutoff), damping = DRONE_GLIDE(v->resonance), high;
        *low = drone_limited(*low + drone_times_q14(*band - drone_excess(*low), cutoff), DRONE_STATE_TOP);
        high = wave[i] * DRONE_DRIVE - *low - drone_times_q14(*band, damping);
        *band = drone_limited(*band + drone_times_q14(high - drone_excess(*band), cutoff), DRONE_STATE_TOP);
        wave[i] = drone_filter_out(*low);
    }
}

/* a state-variable filter with the uneven distortion where the input and the two stages meet. The distortion
 * moves the output off zero, so the third state follows that slowly (3 Hz) and it is taken away */
static void drone_wasp(drone_block_t *v, int32_t *restrict wave, uint32_t frames)
{
    int32_t *low = &v->state[0], *band = &v->state[1], *off_zero = &v->state[2];
    uint32_t i;
    for (i = 0; i < frames; i++) {
        int32_t cutoff = DRONE_GLIDE(v->cutoff), damping = DRONE_GLIDE(v->resonance), high;
        *low = drone_limited(*low + drone_times_q14(*band, cutoff), DRONE_STATE_TOP);
        high = drone_uneven((wave[i] * DRONE_DRIVE - *low - drone_times_q14(*band, damping)) >> 8) * 256;
        *band = drone_limited(*band + drone_times_q14(high, cutoff), DRONE_STATE_TOP);
        *off_zero += (*low - *off_zero) >> 11;
        wave[i] = drone_filter_out(*low - *off_zero);
    }
}

/* The reverb: eight delay lines of different lengths (prime numbers of frames, 32 ms .. 98 ms). What comes out
 * of the lines is mixed, each into all (a Hadamard matrix: sums and differences only, and it keeps the loudness),
 * and goes back in a little quieter: that is the decay. A low-pass filter on each line makes the highs go first.
 * Everything in the loop rounds toward zero, so a tail ends in true silence. */
static const uint16_t drone_reverb_length[DRONE_REVERB_LINES] = { 1423, 1871, 2269, 2647, 3067, 3491, 3907, 4337 };
static const uint16_t drone_reverb_start[DRONE_REVERB_LINES] = { 0, 1423, 3294, 5563, 8210, 11277, 14768, 18675 };
_Static_assert(18675 + 4337 == DRONE_REVERB_FRAMES, "the lines fill the memory");
/* what goes back, for each decay value: 8192 / sqrt(8) (the mixing's own gain) times 10^(-3 d / t), where d is
 * the lines' mean length, 65.2 ms, and t = 0.3 s * 100^(value / 127) is the time down to a thousandth */
static const uint16_t drone_reverb_back_q13[128] = {
    645, 681, 717, 753, 790, 828, 866, 904, 942, 980, 1019, 1058, 1096, 1135, 1173, 1212,
    1250, 1288, 1326, 1363, 1400, 1437, 1473, 1509, 1544, 1579, 1614, 1648, 1681, 1714, 1746, 1778,
    1809, 1840, 1870, 1899, 1928, 1956, 1984, 2011, 2037, 2063, 2088, 2112, 2136, 2159, 2182, 2204,
    2226, 2247, 2267, 2287, 2306, 2325, 2343, 2361, 2378, 2395, 2411, 2427, 2442, 2457, 2472, 2486,
    2499, 2512, 2525, 2538, 2550, 2561, 2572, 2583, 2594, 2604, 2614, 2623, 2633, 2642, 2650, 2659,
    2667, 2675, 2682, 2690, 2697, 2704, 2710, 2717, 2723, 2729, 2735, 2740, 2746, 2751, 2756, 2761,
    2766, 2770, 2774, 2779, 2783, 2787, 2791, 2794, 2798, 2801, 2805, 2808, 2811, 2814, 2817, 2820,
    2822, 2825, 2827, 2830, 2832, 2834, 2837, 2839, 2841, 2843, 2845, 2846, 2848, 2850, 2852, 2853,
};

/* value / 2^bits, rounded toward zero. Not written as a division: the compiler makes a hardware divide of one,
 * and 27 of them a frame cost 7 % of the processor's time (measured on the FM-1: V0.7 against V0.8) */
static inline int32_t drone_toward_zero(int32_t value, uint32_t bits)
{
    return (value + ((value >> 31) & ((1 << bits) - 1))) >> bits;
}
#define DRONE_SUM_AND_DIFFERENCE(a, b) do { int32_t sum = (a) + (b); (b) = (a) - (b); (a) = sum; } while (0)

/* in: the sends' sum; wet: left, right, each -65534..65534. It does a whole block of one line at a time, in
 * small loops, to cost less than frame by frame; the result is the same, as a block is shorter than the shortest
 * line, so nothing a block writes is read in that block.
 * It rests, and its wet is 0, when nothing goes in and all it holds is 0: its lines written 0 for the longest line's length, and each tone
 * filter where a 0 leaves it (a few 1/16 of a sample at most, which puts out 0, and stays: the rounding toward 0 stops there). A call would
 * then only move the places it reads, so they move by the block, and the sound after a rest is the same to the sample */
_Static_assert(DRONE_BLOCK_FRAMES < 1423, "a block is shorter than the shortest line");
static void drone_reverb(drone_reverb_t *r, const uint8_t *param, const int32_t *in, int32_t *wet, uint32_t frames)
{
    int32_t back = drone_reverb_back_q13[param[DRONE_REVERB_DECAY] & 127u];
    int32_t tone = 32 + (param[DRONE_REVERB_TONE] & 127) * 224 / 127;   /* of 256: the filter open at the top */
    int32_t *feed = r->work + DRONE_REVERB_LINES * DRONE_BLOCK_FRAMES, sent = 0, written = 0;
    uint32_t i, k, longest = drone_reverb_length[DRONE_REVERB_LINES - 1u];
    for (i = 0; i < frames; i++) {
        feed[i] = drone_soft(in[i]) >> 2;       /* a quarter: a long decay piles the sound up */
        sent |= feed[i];
        wet[2u * i] = wet[2u * i + 1u] = 0;
    }
    r->resting = !sent && r->quiet >= longest;
    for (k = 0; r->resting && k < DRONE_REVERB_LINES; k++)
        r->resting = !drone_toward_zero(-r->dark[k] * tone, 8);
    if (r->resting) {
        for (k = 0; k < DRONE_REVERB_LINES; k++) {
            uint32_t at = r->at[k] + frames;
            r->at[k] = (uint16_t)(at >= drone_reverb_length[k] ? at - drone_reverb_length[k] : at);
        }
        return;
    }
    for (k = 0; k < DRONE_REVERB_LINES; k++) {  /* out of each line: to the left or the right, and through its tone filter */
        const int16_t *begin = r->line + drone_reverb_start[k], *end = begin + drone_reverb_length[k], *from = begin + r->at[k];
        int32_t dark = r->dark[k], down = k & 2u ? -1 : 0, *x = r->work + k * DRONE_BLOCK_FRAMES, *side = wet + (k & 1u);
        for (i = 0; i < frames; from = from == end ? begin : from) {    /* up to the line's end, then from its start: once at most, a block is shorter than a line */
            uint32_t stop = (uint32_t)(end - from) < frames - i ? i + (uint32_t)(end - from) : frames;
            for (; i < stop; i++) {
                int32_t sample = *from++;
                side[2u * i] += (sample ^ down) - down;     /* lines 2, 3, 6 and 7 upside down */
                dark += drone_toward_zero((sample * 16 - dark) * tone, 8);
                x[i] = drone_toward_zero(dark, 4);
            }
        }
        r->dark[k] = dark;
    }
    for (i = 0; i < frames; i++) {              /* each into all: sums and differences */
        int32_t *x = r->work + i;
        int32_t x0 = x[0], x1 = x[DRONE_BLOCK_FRAMES], x2 = x[2u * DRONE_BLOCK_FRAMES], x3 = x[3u * DRONE_BLOCK_FRAMES];
        int32_t x4 = x[4u * DRONE_BLOCK_FRAMES], x5 = x[5u * DRONE_BLOCK_FRAMES], x6 = x[6u * DRONE_BLOCK_FRAMES];
        int32_t x7 = x[7u * DRONE_BLOCK_FRAMES];
        DRONE_SUM_AND_DIFFERENCE(x0, x1);
        DRONE_SUM_AND_DIFFERENCE(x2, x3);
        DRONE_SUM_AND_DIFFERENCE(x4, x5);
        DRONE_SUM_AND_DIFFERENCE(x6, x7);
        DRONE_SUM_AND_DIFFERENCE(x0, x2);
        DRONE_SUM_AND_DIFFERENCE(x1, x3);
        DRONE_SUM_AND_DIFFERENCE(x4, x6);
        DRONE_SUM_AND_DIFFERENCE(x5, x7);
        DRONE_SUM_AND_DIFFERENCE(x0, x4);
        DRONE_SUM_AND_DIFFERENCE(x1, x5);
        DRONE_SUM_AND_DIFFERENCE(x2, x6);
        DRONE_SUM_AND_DIFFERENCE(x3, x7);
        x[0] = x0, x[DRONE_BLOCK_FRAMES] = x1, x[2u * DRONE_BLOCK_FRAMES] = x2, x[3u * DRONE_BLOCK_FRAMES] = x3;
        x[4u * DRONE_BLOCK_FRAMES] = x4, x[5u * DRONE_BLOCK_FRAMES] = x5, x[6u * DRONE_BLOCK_FRAMES] = x6;
        x[7u * DRONE_BLOCK_FRAMES] = x7;
        wet[2u * i] >>= 1;
        wet[2u * i + 1u] >>= 1;
    }
    for (k = 0; k < DRONE_REVERB_LINES; k++) {  /* back into each line, a little quieter, with what goes in */
        int16_t *begin = r->line + drone_reverb_start[k], *end = begin + drone_reverb_length[k], *to = begin + r->at[k];
        const int32_t *x = r->work + k * DRONE_BLOCK_FRAMES;
        for (i = 0; i < frames; to = to == end ? begin : to) {      /* up to the line's end, then from its start, as above */
            uint32_t stop = (uint32_t)(end - to) < frames - i ? i + (uint32_t)(end - to) : frames;
            for (; i < stop; i++) {             /* 8 samples' sum times 2896: below 2^31 */
                int32_t sample = drone_limited(feed[i] + drone_toward_zero(x[i] * back, 13), 32767);
                *to++ = (int16_t)sample;
                written |= sample;
            }
        }
        r->at[k] = (uint16_t)(to - begin);
    }
    r->quiet = written ? 0u : r->quiet < longest ? r->quiet + frames : longest;
}

/* ---- the delay: one line, a second long. What comes out of it goes through the tone filter, is heard at the delay's
 * level, and goes back in by the repeats. A new time is not a jump: the place it reads from moves there, a frame
 * every two frames, so the echoes bend down or up for a moment, as a tape's ---- */
static uint32_t drone_delay_length(uint32_t time)       /* in frames: 44 .. 43773, the square of the knob */
{
    time = time > 255u ? 255u : time;
    return 44u + ((time * time * 44073u) >> 16);
}
_Static_assert(44u + ((255u * 255u * 44073u) >> 16) < DRONE_DELAY_FRAMES, "the longest time is in the line");

/* in: the sends' sum; echo: what is heard of the delay, -32767..32767. It rests, and its echo is 0, when nothing goes in and all it holds is
 * 0: its line written 0 for its whole length, and its tone filter where a 0 leaves it (as the reverb's). A call would then only move its
 * places, so they move by the block, as frame by frame, with its level's glide */
static void drone_delay(drone_delay_t *d, const uint8_t *param, const int32_t *in, int32_t *echo, uint32_t frames)
{
    uint32_t to = drone_delay_length(param[DRONE_DELAY_TIME]), at = d->at, length = d->moving ? d->length : to, i;
    int32_t repeats = param[DRONE_DELAY_REPEATS] & 127, dark = d->dark, sent = 0, written = 0;
    int32_t tone = 32 + (param[DRONE_DELAY_TONE] & 127) * 224 / 127;    /* of 256: the filter open at the top */
    repeats += repeats >> 5;                    /* of 128: 130 at the top */
    drone_glide_to(&d->level, (int32_t)(param[DRONE_DELAY_LEVEL] & 127u) * 256, frames, !d->moving);
    for (i = 0; i < frames; i++)
        sent |= in[i];
    d->resting = !sent && d->quiet >= DRONE_DELAY_FRAMES && !drone_toward_zero(-dark * tone, 8);
    if (d->resting) {
        uint32_t move = frames >> 1;            /* the length takes a step at each odd frame */
        length = length < to ? (to - length > move ? length + move : to) : (length - to > move ? length - move : to);
        at += frames;
        at = at >= DRONE_DELAY_FRAMES ? at - DRONE_DELAY_FRAMES : at;
        d->level.now += d->level.step * (int32_t)frames;
        for (i = 0; i < frames; i++)
            echo[i] = 0;
    } else
        for (i = 0; i < frames; i++) {
            int32_t heard, sample;
            if (length != to && (i & 1u))
                length += length < to ? 1u : 0u - 1u;
            dark += drone_toward_zero((d->line[at >= length ? at - length : at + DRONE_DELAY_FRAMES - length] * 16 - dark) * tone, 8);
            heard = drone_toward_zero(dark, 4);
            sample = drone_soft(drone_soft(in[i]) + drone_toward_zero(heard * repeats, 7));
            d->line[at] = (int16_t)sample;
            written |= sample;
            if (++at == DRONE_DELAY_FRAMES)
                at = 0;
            echo[i] = drone_toward_zero(heard * DRONE_GLIDE(d->level), 15);
        }
    d->quiet = written ? 0u : d->quiet < DRONE_DELAY_FRAMES ? d->quiet + frames : DRONE_DELAY_FRAMES;
    d->at = at;
    d->length = length;
    d->dark = dark;
    d->moving = 1;
}

/* ---- the compressor: above the threshold, the sound gets quieter by the ratio's part of what it is above (in dB);
 * then the gain makes all of it louder. It works in logs: 4096 is twice as loud (6 dB) ---- */
/* log2(x) * 4096, x from 1 to 2^19: the place of the top bit, and a curve for what is after it (0.5 % near) */
static int32_t drone_log_q12(uint32_t x)
{
    int32_t top = 0, part;
    x = x < 1u ? 1u : x > 0x7FFFFu ? 0x7FFFFu : x;
    while (x >> (top + 1))
        top++;
    part = (int32_t)((x << 12) >> top) - 4096;
    return top * 4096 + part + ((((part * (4096 - part)) >> 12) * 1408) >> 12);
}
/* 2^(log / 4096), the way back; 8 * 4096 gives 256 to the bit: the gain of one */
static int32_t drone_exp_q12(int32_t log)
{
    int32_t whole, part, value;
    log = log < 0 ? 0 : log > (20 << 12) ? 20 << 12 : log;
    whole = log >> 12;
    part = log & 4095;
    value = 4096 + part - ((((part * (4096 - part)) >> 12) * 1408) >> 12);
    return whole >= 12 ? value << (whole - 12) : value >> (12 - whole);
}
/* the release: the time for the gain to come back up 20 dB, in ms, for each value: 20 * 100^(value / 127) */
static const uint16_t drone_release_ms[128] = {
    20, 21, 22, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34,
    36, 37, 38, 40, 41, 43, 44, 46, 48, 50, 51, 53, 55, 57, 59, 62,
    64, 66, 69, 71, 74, 77, 79, 82, 85, 88, 92, 95, 99, 102, 106, 110,
    114, 118, 123, 127, 132, 137, 142, 147, 152, 158, 164, 170, 176, 183, 189, 196,
    204, 211, 219, 227, 235, 244, 253, 263, 272, 282, 293, 303, 315, 326, 338, 351,
    364, 377, 391, 406, 421, 436, 452, 469, 486, 504, 523, 542, 562, 583, 604, 627,
    650, 674, 699, 725, 751, 779, 808, 838, 869, 901, 934, 968, 1004, 1041, 1080, 1120,
    1161, 1204, 1248, 1294, 1342, 1392, 1443, 1496, 1552, 1609, 1668, 1730, 1794, 1860, 1929, 2000,
};

/* the compressor's four values for a call, as it uses them (the end's, and a howl's) */
typedef struct {
    int32_t threshold;                  /* the log of a full sample's peak is 15 * 4096 */
    int32_t ratio, louder;              /* 16383 at the top */
    int32_t fall;                       /* how fast the loudness falls, a piece */
} drone_comp_law_t;
static drone_comp_law_t drone_comp_law(const uint8_t *param)
{
    drone_comp_law_t law;
    law.threshold = (15 << 12) - (127 - (param[DRONE_COMP_THRESHOLD] & 127)) * 256;
    law.ratio = (param[DRONE_COMP_RATIO] & 127) * 129;
    law.louder = (param[DRONE_COMP_GAIN] & 127) * 129;
    /* 20 dB in a log of 65536 for each 6 dB is 217700; a piece is 0.7253 ms */
    law.fall = (int32_t)(157900u * DRONE_COMP_PIECE / 32u / drone_release_ms[param[DRONE_COMP_RELEASE] & 127u]);
    return law;
}
/* a piece's loudest frame, `peak`, into how loud the sound is now: what the RATIO takes away of it, in the log (0: nothing) */
static int32_t drone_comp_above(drone_comp_t *k, const drone_comp_law_t *law, int32_t peak)
{
    int32_t loud = drone_log_q12((uint32_t)peak) << 4, above;
    k->loud_q16 = loud > k->loud_q16 - law->fall ? loud : k->loud_q16 - law->fall;
    above = (k->loud_q16 >> 4) - law->threshold;
    return above > 0 ? (above * law->ratio) >> 14 : 0;          /* 19 * 4096 * 16383: below 2^31 */
}
/* a piece's loudest frame, `peak`: where the gain goes along the piece. RATIO 0 and GAIN 0 give 256 to the bit, the gain of one */
static void drone_comp_follow(drone_comp_t *k, const drone_comp_law_t *law, int32_t peak, uint32_t piece)
{
    drone_glide_to(&k->gain, drone_exp_q12((8 << 12) + law->louder - drone_comp_above(k, law, peak)), piece, !k->moving);
    k->moving = 1;
}
/* the end of the chain. out: the voices, the kick and the effects together, left and right, as their sum is (DRONE_DJ_TOP at most each way); then the same through the
 * compressor and at the master's level: the 24-bit range. It never clips (Kevin, 2026-12-08: "the sum must not clip at the mixer"): the sound goes out DRONE_AHEAD
 * frames after it came in (`a`, 0.7 ms), and a piece at a time the gain goes to what the loudest frame still to go out needs, so it is there before that frame is: a
 * limiter (RATIO at its top) holds its threshold from the first frame of a hit. And a ceiling: what would still go out above a full sample (a sum above it with no
 * RATIO, the GAIN) is taken away in the log too, so it comes back at the RELEASE's speed as the rest does: a gain, where the sound was cut flat. RATIO 0 and GAIN 0
 * with a sum within a full sample: the sound as it came, to the bit. Returns not 0 when the ceiling held a piece */
static int drone_compress(drone_comp_t *k, drone_ahead_t *a, const uint8_t *param, int32_t *out, uint32_t frames, int32_t master)
{
    int held = 0;
    drone_comp_law_t law = drone_comp_law(param);
    uint32_t at, i;
    for (at = 0; at < frames; at += DRONE_COMP_PIECE) {
        uint32_t piece = frames - at < DRONE_COMP_PIECE ? frames - at : DRONE_COMP_PIECE;
        int32_t *sound = out + 2u * at, peak = a->peak, log, over, gain;       /* the line's loudest: some of it goes out in this piece */
        for (i = 0; i < 2u * piece; i++) {      /* the piece into the line, and what the line held out of it */
            int32_t came = drone_limited(sound[i], DRONE_DJ_TOP);      /* six full samples and the effects stay under it */
            sound[i] = a->line[a->at];
            a->line[a->at] = came;
            a->at = (a->at + 1u) & (2u * DRONE_AHEAD - 1u);
        }
        for (i = 0, a->peak = 0; i < 2u * DRONE_AHEAD; i++) {
            int32_t size = a->line[i] < 0 ? -a->line[i] : a->line[i];
            a->peak = size > a->peak ? size : a->peak;
        }
        peak = a->peak > peak ? a->peak : peak; /* the loudest of what goes out now and of what goes out next: the gain is right for both all along the piece */
        log = law.louder - drone_comp_above(k, &law, peak);
        over = (k->loud_q16 >> 4) + log - (15 << 12);
        if (over > 0) {                         /* the ceiling */
            log -= over;
            held = 1;
        }
        gain = drone_exp_q12((8 << 12) + log);
        if (peak * gain > 32767 << 8)           /* the log's last bit: 2^18 times 2^12 at most */
            gain = (32767 << 8) / peak;
        drone_glide_to(&k->gain, gain, piece, !k->moving);
        k->moving = 1;
        for (i = 0; i < piece; i++) {           /* a sum of 2^18 times a gain of 2^12: below 2^31 */
            int32_t now = DRONE_GLIDE(k->gain);
            sound[2u * i] = drone_limited((sound[2u * i] * now) >> 8, 32767) * master;
            sound[2u * i + 1u] = drone_limited((sound[2u * i + 1u] * now) >> 8, 32767) * master;
        }
    }
    return held;
}

/* ---- the noise ---- */
/* the next value: a random one kept in `bits` + 1 bits (0: two heights, a full sample up or down; 11: 4096 heights),
 * or silence in its place, the more often the higher `dust` is (0: never, 127: nearly always) */
static int32_t drone_noise_value(uint32_t *seed, uint32_t bits, uint32_t dust)
{
    /* 65534 * 16 / (the heights less one): the heights go from a full sample down to a full sample up */
    static const uint32_t apart_q4[12] = { 1048544, 349514, 149792, 69902, 33824, 16643, 8256, 4111, 2051, 1024, 512, 256 };
    uint32_t random;
    bits = bits > 11u ? 11u : bits;
    random = *seed = *seed * 1664525u + 1013904223u;
    if ((random >> 8 & 127u) < (dust & 127u))
        return 0;
    return (int32_t)(((random >> (31u - bits)) * apart_q4[bits]) >> 4) - 32767;
}

/* how far the noise's phase goes each frame for a RATE, of 2^32 for a new value: all of it at the top, half of it
 * 8 steps below */
static uint32_t drone_noise_step(uint32_t rate)
{
    static const uint32_t part[8] = {           /* 2^32 / 2^(n / 8) */
        0xFFFFFFFFu, 3938502376u, 3611622603u, 3311871711u, 3037000500u, 2784941738u, 2553802834u, 2341847524u,
    };
    uint32_t down = 127u - (rate > 127u ? 127u : rate);
    return (part[down % 8u] >> (down / 8u)) + (down % 8u ? 0u : down / 8u ? 1u : 0u);
}

static void drone_noise(drone_noise_t *noise, const uint8_t *param, int16_t *out, uint32_t frames)
{
    uint32_t step = drone_noise_step(param[DRONE_NOISE_RATE]), i;
    for (i = 0; i < frames; i++) {
        uint32_t before = noise->phase;
        noise->phase += step;
        if (noise->phase < before || step == 0xFFFFFFFFu)
            noise->held = (int16_t)drone_noise_value(&noise->seed, param[DRONE_NOISE_BITS], param[DRONE_NOISE_DUST]);
        out[i] = noise->held;
    }
}

/* ---- the pulse ---- */
static uint32_t drone_chop_step(uint32_t rate)          /* the phase a frame: a pitch's step, five octaves down */
{
    return drone_step_q8((int32_t)(rate > 127u ? 127u : rate) * 256) >> 5;
}

static void drone_chop(drone_chop_t *chop, const uint8_t *param, int16_t *out, uint32_t frames)
{
    uint32_t step = drone_chop_step(param[DRONE_CHOP_RATE]), open = ((param[DRONE_CHOP_WIDTH] & 127u) + 1u) * 0x1FFFFFFu, i;
    for (i = 0; i < frames; i++) {
        uint32_t before = chop->phase;
        int32_t to;
        chop->phase += step;
        if (chop->phase < before) {             /* a new cycle: is its pulse left out? */
            chop->seed = chop->seed * 1664525u + 1013904223u;
            chop->skipped = (chop->seed >> 8 & 127u) < (param[DRONE_CHOP_SKIP] & 127u);
        }
        to = !chop->skipped && chop->phase < open ? 32767 : 0;
        chop->held = (int16_t)(to > chop->held + DRONE_CHOP_EDGE ? chop->held + DRONE_CHOP_EDGE
                             : to < chop->held - DRONE_CHOP_EDGE ? chop->held - DRONE_CHOP_EDGE : to);
        out[i] = chop->held;
    }
}

/* ---- the ring's sine ---- */
/* a sine's value made `fold` (0 .. 127) higher, up to four times, and what is above a full sample folded back down */
static int32_t drone_ring_fold(int32_t sine, uint32_t fold)
{
    int32_t value = (sine * (int32_t)(128u + (fold & 127u) * 3u)) >> 7;
    while (value > 32767 || value < -32767)
        value = value > 0 ? 65534 - value : -65534 - value;
    return value;
}

static void drone_ring(drone_ring_t *ring, const uint8_t *param, int16_t *out, uint32_t frames)
{
    uint32_t step, fold = param[DRONE_RING_FOLD], i;
    if (!ring->calls--) {                       /* a new place to wander to, five times a second */
        ring->seed = ring->seed * 1664525u + 1013904223u;
        ring->wander_to = (int32_t)(ring->seed >> 16) - 32768;
        ring->calls = 31;
    }
    ring->wander += (ring->wander_to - ring->wander) >> 4;
    step = drone_step_q8((int32_t)(param[DRONE_RING_FREQ] & 127u) * 256
                         + ((((ring->wander * (int32_t)(param[DRONE_RING_DRIFT] & 127u)) >> 7) * (DRONE_RING_REACH * 256)) >> 15));
    for (i = 0; i < frames; i++)
        out[i] = (int16_t)drone_ring_fold(drone_lfo_wave(DRONE_LFO_SINE, ring->phase += step), fold);
}

/* a disruptor's value for a voice's cutoff in this call: the pulse's mean, so that a short one is not missed; the
 * others' first value */
static int32_t drone_dis_now(uint32_t dis, const int16_t *out, uint32_t frames)
{
    int32_t sum = 0;
    uint32_t i;
    if (dis != DRONE_DIS_CHOP)
        return out[0];
    for (i = 0; i < frames; i++)
        sum += out[i];
    return sum / (int32_t)frames;
}

static void drone_block_rest(drone_block_t *b)      /* the next start is from rest */
{
    b->state[0] = b->state[1] = b->state[2] = b->state[3] = 0;
    b->moving = 0;
}

/* the string of voice `n`: the engine's one string for DRONE_STRING_VOICE, 0 (none) for the others */
static drone_string_t *drone_voice_string(drone_t *d, uint32_t n)
{
    return n == DRONE_STRING_VOICE ? &d->string : 0;
}

/* the place of the chain's first STRING oscillator, which has the string on the string's voice, or DRONE_SLOTS */
static uint32_t drone_string_slot(const drone_block_controls_t *blocks)
{
    uint32_t s;
    for (s = 0; s < DRONE_SLOTS; s++)
        if (blocks[s].type == DRONE_BLOCK_VCO && blocks[s].kind == DRONE_STRING)
            return s;
    return DRONE_SLOTS;
}

static void drone_string_rest(drone_string_t *string, uint32_t slot)     /* the string is still, and the block `slot` has it */
{
    uint32_t n;
    for (n = 0; n < DRONE_STRING_NECK; n++)
        string->neck[n] = 0;
    for (n = 0; n < DRONE_STRING_BRIDGE; n++)
        string->bridge[n] = 0;
    for (n = 0; n < DRONE_STRING_ALLPASS; n++)
        string->allpass[n] = 0;
    string->neck_at = string->bridge_at = string->allpass_at = 0;
    string->low = string->mean = string->period = string->bow = string->bridge_delay = string->arm = string->structure = string->tau = 0;
    string->tip = (drone_tip_t){ 0 };
    string->hit_size = 0;
    string->hit_at = DRONE_STRING_HIT;
    string->slot = (uint8_t)slot;
    for (n = 0; n < DRONE_FB_RING; n++)         /* the loop: its ring clear, the comb off (its line is cleared when it comes back), no cut, FEEDBACK from where it is next */
        string->loop.ring[n] = 0;
    for (n = 0; n < 4u; n++)
        string->loop.cut[n] = 0;
    string->loop.comb_gain = string->loop.comb_gain_to = 0;
    string->loop.comb_left = 0;
    string->loop.cut_was = 127 * 256;           /* DRONE_BAND_TOP */
    string->loop.cut_on = string->loop.cut_moving = string->loop.moving = string->loop.on = 0;
}

/* a wave that is a voice's own source (DRONE_RUNGLER .. DRONE_FORMULA), not a wave the VCO makes itself */
static inline int drone_wave_is_source(uint32_t wave)
{
    return wave >= DRONE_RUNGLER && wave <= DRONE_FORMULA;
}
/* the place of the chain's first VCO of the source `wave` (DRONE_RUNGLER ..), which has the voice's engine of it, or DRONE_SLOTS */
static uint32_t drone_source_slot(const drone_block_controls_t *blocks, uint32_t wave)
{
    uint32_t s;
    for (s = 0; s < DRONE_SLOTS; s++)
        if (blocks[s].type == DRONE_BLOCK_VCO && blocks[s].kind == wave)
            return s;
    return DRONE_SLOTS;
}

static void drone_source_rest(drone_voice_t *v, uint32_t source, uint32_t slot)     /* source `source` (0: RUNGLER ..) is silent, and the block `slot` has it */
{
    if (DRONE_RUNGLER + source == DRONE_RUNGLER)
        rungler_rest(&v->rungler);
    else if (DRONE_RUNGLER + source == DRONE_METAL)
        metal_rest(&v->metal);
    else
        formula_rest(&v->formula);
    v->source_slot[source] = (uint8_t)slot;
}

/* `string`: 0, or the voice's string (drone_voice_string) */
static void drone_voice_rest(drone_voice_t *v, drone_string_t *string)
{
    uint32_t s;
    if (string)                                 /* its lines are cleared when a block takes them again: this runs every call of a silent voice */
        string->slot = DRONE_SLOTS;
    for (s = 0; s < DRONE_NSOURCE; s++)         /* the same for its sources */
        v->source_slot[s] = DRONE_SLOTS;
    for (s = 0; s < DRONE_SLOTS; s++)
        drone_block_rest(&v->block[s]);
    for (s = 0; s < DRONE_FB_RING; s++)
        v->fb[s] = 0;
    drone_block_rest(&v->fb_back.filter);       /* its time and coefficients are set at once in its next call (`moving` 0) */
    v->fb_back.cut = v->fb_back.on = 0;
    for (s = 0; s < DRONE_BLOCK_FRAMES; s++)
        v->sent[s] = 0;
    for (s = 0; s < 8u; s++)
        v->band[s] = 0;
    v->moving = v->taken = 0;
}

static void drone_reverb_clear(drone_reverb_t *r)    /* no tail left in it */
{
    uint32_t n;
    for (n = 0; n < DRONE_REVERB_FRAMES; n++)
        r->line[n] = 0;
    for (n = 0; n < DRONE_REVERB_LINES; n++)
        r->at[n] = 0, r->dark[n] = 0;
    r->quiet = drone_reverb_length[DRONE_REVERB_LINES - 1u];
    r->resting = 0;
}

_Static_assert(sizeof(drone_bank_t) % 4u == 0u, "the bank is cleared a 32-bit word at a time (drone_init)");
static void drone_init(drone_t *d)
{
    uint32_t n, l;
    for (n = 0; n < DRONE_VOICES; n++) {
        for (l = 0; l < DRONE_SLOTS; l++)
            d->voice[n].block[l].phase = 0, d->voice[n].block[l].type = DRONE_BLOCK_NONE;
        d->voice[n].level_q16 = 0;
        d->voice[n].noise = (drone_noise_t){ .seed = n + 1u };
        for (l = 0; l < DRONE_LFOS; l++)
            d->voice[n].lfo_phase[l] = 0, d->voice[n].lfo_was[l] = 0;
        drone_voice_rest(&d->voice[n], drone_voice_string(d, n));
        for (l = 0; l < DRONE_NSOURCE; l++)
            drone_source_rest(&d->voice[n], l, DRONE_SLOTS);
    }
    drone_string_rest(&d->string, DRONE_SLOTS);
    d->string.loop.source = DRONE_LOOP_SELF;
    drone_reverb_clear(&d->reverb);
    d->reverb.moving = 0;
    for (n = 0; n < DRONE_DELAY_FRAMES; n++)
        d->delay.line[n] = 0;
    d->delay.at = 0;
    d->delay.dark = 0;
    d->delay.moving = 0;
    d->delay.resting = 0;
    d->delay.quiet = DRONE_DELAY_FRAMES;         /* its line all 0: nothing in it can sound */
    d->comp.loud_q16 = 0;
    d->comp.moving = 0;
    d->ahead = (drone_ahead_t){ .at = 0 };
    d->dj = (drone_dj_t){ .moving = 0 };
    for (n = 0; n < DRONE_HOWLS; n++)           /* free: a voice that takes one clears it (drone_howl_take) */
        d->howl[n].voice = DRONE_VOICES;
    d->duck = (drone_duck_t){ .stage = DRONE_DUCK_IDLE };
    d->out_held = 0;
    d->noise.seed = 1u;
    d->noise.phase = 0;
    d->noise.held = 0;
    d->chop = (drone_chop_t){ .seed = 2u };
    d->ring = (drone_ring_t){ .seed = 3u };
    kick_zero_words(&d->bank, sizeof d->bank);  /* in place: `d->bank = (drone_bank_t){ 0 }` builds the bank (15 KB with its twelve SEQs' two lists each) on the stack first, and STOP's call runs this
                                                 * on the audio interrupt's 8 KB (app/app.ld's _sstack) */
    kick_rest(&d->kick.kick);
    d->kick.filter = (drone_dj_t){ .moving = 0 };
    d->kick.top_gain = DRONE_KICK_TOP_ONE;
    d->kick.drive_was = 0;
    d->kick.moving = 0;
    d->kick.resting = 0;
    d->kick.quiet = DRONE_KICK_QUIET_FRAMES;          /* no hit since kick_rest: nothing in it can sound */
    kickseq_rest(&d->kick.seq);                 /* PLAY starts on its first step: a hit at the first frame */
    d->kick.seq_view.wanted = 0;
    d->stop = (drone_stop_t){ .state = DRONE_STOP_NONE };
}

static uint32_t drone_voices_sounding(const drone_t *d)    /* the voices that ran in the last render: on, or still fading out; a voice at rest has its fade at 0 */
{
    uint32_t n, count = 0;
    for (n = 0; n < DRONE_VOICES; n++)
        count += d->voice[n].level_q16 != 0;
    return count;
}
/* the voice that voice `n`'s loop takes (its SOURCE, 1 .. DRONE_VOICES), or DRONE_VOICES: none, as it takes its own sound (SELF, its own number, or past the last voice)
 * or has no string: it is not the string's voice (DRONE_STRING_VOICE), or that one has no STRING oscillator */
static uint32_t drone_loop_voice(const drone_voice_controls_t *controls, uint32_t n)
{
    uint32_t source = controls->loop_source;
    return n == DRONE_STRING_VOICE && source && source <= DRONE_VOICES && source != n + 1u && drone_string_slot(controls->block) < DRONE_SLOTS
           ? source - 1u : DRONE_VOICES;
}
/* its FEEDBACK can let some in: it is above 0, or a cable moves it, which can open it in any call: the voice it takes is kept running, also while it is at 0 */
static int drone_loop_opens(const drone_voice_controls_t *controls)
{
    return (controls->loop[DRONE_LOOP_FEEDBACK] & 127u) || !knob_still(controls->banked_mod[DRONE_BANKED_LOOP + DRONE_LOOP_FEEDBACK]);
}
/* after the last render, with the controls `c` it had: a bit for each voice on that rested (muted, and the BOW, heard, does not take it). One that ran has its fade above 0 */
static uint32_t drone_voices_resting(const drone_t *d, const drone_controls_t *c)
{
    uint32_t n, resting = 0;
    for (n = 0; n < DRONE_VOICES; n++)
        resting |= (uint32_t)(c->voice[n].on && !d->voice[n].level_q16) << n;
    return resting;
}

/* a parameter with what the LFOs add, in 1/256 of its step, kept in its range */
static int32_t drone_moved_q8(const param_spec_t *spec, uint32_t value, int32_t moved_q8)
{
    int32_t now = (int32_t)value * 256 + moved_q8;
    return now < 0 ? 0 : now > spec->top * 256 ? spec->top * 256 : now;
}

/* a filter over a block of the wave: its cutoff and resonance in 1/256 of a step, on their way there */
static void drone_filter(drone_block_t *b, uint32_t filter, int32_t cutoff_q8, int32_t resonance_q8, int32_t *wave,
                         uint32_t frames, int at_once)
{
    if (filter == DRONE_LADDER || filter == DRONE_MS20) {
        /* a quarter of the ladder's way back, 0..1.05, or half of the MS-20's: both sing by themselves at the top */
        drone_glide_to(&b->cutoff, drone_between(drone_pole_q14, cutoff_q8), frames, at_once);
        drone_glide_to(&b->resonance, (resonance_q8 * 135) >> 8, frames, at_once);
    } else {
        /* the damping: 1.41 (flat) down to 0.02 (the Polivoks: it sings) or 0.13 (the Wasp: a peak only) */
        drone_glide_to(&b->cutoff, drone_between(drone_cutoff_q14, cutoff_q8), frames, at_once);
        drone_glide_to(&b->resonance, 23170 - ((resonance_q8 * (filter == DRONE_POLIVOKS ? 180 : 166)) >> 8), frames, at_once);
    }
    if (filter == DRONE_LADDER)
        drone_ladder(b, wave, frames);
    else if (filter == DRONE_MS20)
        drone_ms20(b, wave, frames);
    else if (filter == DRONE_POLIVOKS)
        drone_polivoks(b, wave, frames);
    else
        drone_wasp(b, wave, frames);
}

/* what the LFOs (each -32767 .. 32767 now) add to a value through their cables, in 1/256 of the value's step */
static int32_t drone_cabled_q8(const int32_t *lfo_now, const int8_t *amount, int32_t reach)
{
    int32_t moved = 0;
    uint32_t l;
    for (l = 0; l < DRONE_LFOS; l++)
        if (amount[l])
            moved += ((lfo_now[l] * drone_limited(amount[l], DRONE_AMOUNT_TOP) / DRONE_AMOUNT_TOP) * reach) >> 7;
    return moved;
}

/* ---- the bank ---- */
_Static_assert(DRONE_AMOUNT_TOP == KNOB_AMOUNT_TOP, "a cable's amount is an amount of the engine's");
/* what the cables add to one thing of a voice (DRONE_BANKED_...), in 1/256 of a step (knob.h's knob_cabled_q8; `knob_now`: the sources' outputs), kept
 * between the voice's limits for it when it has them, so that the bank goes no further than the knob could */
static int32_t drone_banked_q8(const drone_voice_controls_t *controls, const int32_t *knob_now, uint32_t what, int32_t reach)
{
    int32_t moved = knob_cabled_q8(controls->banked_mod[what], knob_now, reach);
    int32_t low = controls->bank_low[what] * 256, high = controls->bank_high[what] * 256;
    return low == high ? moved : moved < low ? low : moved > high ? high : moved;
}

/* ---- the band at the end of every voice (V0.40): a low cut (HP) and a high cut (LP), each of four poles (24 dB an
 * octave): two state-variable filters of two poles with the trapezoid's integrators, which stay stable up to the top,
 * one after the other, together a Butterworth's: flat, no peak, 3 dB down at the cut; POSITION
 * moves the two together. The band's width is LP less HP. A cut at its end (HP 0, LP 127) is not there; with both, the voice goes through as it was, to the bit.
 * Each comes in and goes out over a call (DRONE_DJ_WET); LP's filters then start with the states of a sound that stands where the sound is, as the DJ filter's.
 * HP goes no higher than LP. POSITION moves a band-pass alone, and no cut to its end (drone_band_shift_of). Their places glide along the call, 32 frames a step ---- */
#define DRONE_BAND_TOP (127 * 256)
#define DRONE_BAND_PIECE 32u
/* 1 / Q of the two filters of a cut, times 65536: Q 0.54 then Q 1.31 (2 cos(pi/8), 2 cos(3 pi/8)). The low Q first:
 * it is already down at the cut where the other one rises */
static const int32_t drone_band_k[2] = { 121095, 50159 };
static const param_spec_t drone_band_spec = { 127, 4, 0 };
/* tan(pi f / rate) * 65536 for each step: f = 20 Hz * 1000^(step / 127), 20 Hz .. 20 kHz */
static const int32_t drone_band_g[128] = {
    93, 99, 104, 110, 116, 123, 129, 137, 144, 152, 161, 170,
    179, 189, 200, 211, 223, 235, 248, 262, 277, 292, 309, 326,
    344, 364, 384, 405, 428, 452, 477, 504, 532, 562, 593, 626,
    661, 698, 737, 779, 822, 868, 917, 968, 1022, 1079, 1139, 1203,
    1270, 1341, 1417, 1496, 1579, 1668, 1761, 1859, 1963, 2073, 2189, 2312,
    2441, 2578, 2722, 2874, 3035, 3205, 3384, 3574, 3774, 3986, 4209, 4445,
    4694, 4958, 5236, 5530, 5841, 6169, 6516, 6883, 7271, 7681, 8114, 8573,
    9058, 9572, 10115, 10690, 11299, 11944, 12628, 13352, 14121, 14937, 15803, 16723,
    17701, 18742, 19851, 21034, 22296, 23645, 25088, 26636, 28299, 30089, 32020, 34108,
    36374, 38842, 41539, 44500, 47768, 51396, 55451, 60019, 65214, 71186, 78142, 86371,
    96295, 108549, 124142, 144776, 173569, 216916, 290338, 443809,
};
static int32_t drone_band_g_at(int32_t at_q8)  /* between two steps: on the line from one to the next */
{
    int32_t step = at_q8 >> 8, part = at_q8 & 255;
    return step >= 127 ? drone_band_g[127] : drone_band_g[step] + (((drone_band_g[step + 1] - drone_band_g[step]) * part) >> 8);
}
/* one cut over `frames` of the wave: `high` the low cut (the filter's high-pass output), or the high cut (its low-pass
 * one). `g` its place (drone_band_g), times 65536; `k` its 1 / Q (drone_band_k); `state` its two integrators */
static void drone_band_cut(int32_t *state, int32_t g, int32_t k, int high, int32_t *wave, uint32_t frames)
{
    /* 1 / (1 + k g + g g), times 65536; the firmware has no 64-bit division: den is 65536 .. 3.9 million */
    uint32_t den = (uint32_t)(65536 + (((int64_t)k * g) >> 16) + (((int64_t)g * g) >> 16));
    int32_t inv = (int32_t)(0xFFFFFFFFu / den), kg = k + g;
    uint32_t i;
    for (i = 0; i < frames; i++) {
        int32_t hp = (int32_t)((((int64_t)wave[i] * 16 - (((int64_t)kg * state[0]) >> 16) - state[1]) * inv) >> 16);
        /* to the nearest: cut off, each of the two would be half a unit down every frame, and a low cut's or a high
         * cut's output would stand off zero by 1 / g of that (2 % of a full sample at 20 Hz) */
        int32_t v1 = (int32_t)(((int64_t)g * hp + 32768) >> 16), bp = v1 + state[0];
        int32_t v2 = (int32_t)(((int64_t)g * bp + 32768) >> 16), lp = v2 + state[1];
        state[0] = bp + v1;
        state[1] = lp + v2;
        wave[i] = (high ? hp : lp) / 16;
    }
}
/* a piece (32 frames at most) through a cut that comes in over the first step of its way (DRONE_DJ_WET): `filters` of its filters, each with its `k`, at `place`. `from`
 * and `to`: how far the cut was from its end in the piece before and how far it is now, 1/256 of a step. Farther than a step in both it is the filters alone */
static void drone_cut_piece(int32_t *state, int32_t place, const int32_t *k, uint32_t filters, int high, int32_t from, int32_t to, int32_t *wave, uint32_t frames)
{
    int32_t dry[DRONE_BAND_PIECE], cut, wet, move;
    uint32_t i;
    int near;
    from = from < DRONE_DJ_WET ? from : DRONE_DJ_WET;
    to = to < DRONE_DJ_WET ? to : DRONE_DJ_WET;
    near = from + to < 2 * DRONE_DJ_WET;
    for (i = 0; near && i < frames; i++)
        dry[i] = wave[i];
    for (i = 0; i < filters; i++)
        drone_band_cut(state + 2u * i, drone_band_g_at(place), k[i], high, wave, frames);
    if (!near)
        return;
    wet = from * 256;
    move = (to - from) * 256 / (int32_t)frames;
    for (i = 0; i < frames; i++) {
        wet += move;
        cut = drone_limited(wave[i], DRONE_DJ_TOP) - dry[i];       /* 2^19 at most: times `wet` (1/65536) in two products */
        wave[i] = dry[i] + ((cut * (wet >> 8)) >> 8) + ((cut * (wet & 255)) >> 16);
    }
}
/* a band-pass: both cuts on by hand, HP above 0 and LP below 127 (their knobs, 0 .. 127). POSITION moves the band then alone (Kevin, 2026-12-10:
 * "the pos knob become active only when i have a band pass"): with no cut or one, it would turn a cut on or move the one there */
static int drone_band_pass(uint32_t low, uint32_t high)
{
    return low > 0u && high < 127u;
}
/* POSITION's shift, 1/256 of a step, LFOs in, as it moves the band of hand places `low` and `high`: none with no band-pass, else no farther
 * than HP at 1 and LP at 126, so that it never takes a cut to its end and turns it off. From the hand places, not the moved ones: an LFO on HP
 * or LP does not make POSITION jump */
static int32_t drone_band_shift_of(int32_t shift, uint32_t low, uint32_t high)
{
    int32_t least = (1 - (int32_t)low) * 256, most = (126 - (int32_t)high) * 256;
    if (!drone_band_pass(low, high))
        return 0;
    return shift < least ? least : shift > most ? most : shift;
}
/* the places of the two cuts, in 1/256 of a step: `low` and `high` (HP and LP) both moved by `shift` (POSITION);
 * the high cut between the ends, the low cut no higher than it. cut[0] 0: no low cut; cut[1] DRONE_BAND_TOP: no high
 * cut. The screen's graph of the band (view.h) takes them from here too */
static void drone_band_places(int32_t low, int32_t high, int32_t shift, int32_t *cut)
{
    high += shift;
    low += shift;
    cut[1] = high < 0 ? 0 : high > DRONE_BAND_TOP ? DRONE_BAND_TOP : high;
    cut[0] = low < 0 ? 0 : low > cut[1] ? cut[1] : low;
}
static void drone_band(drone_voice_t *v, const drone_voice_controls_t *c, const int32_t *knob_now, int32_t *wave, uint32_t frames)
{
    int32_t shift = drone_moved_q8(&drone_band_spec, (uint32_t)(64 + drone_limited(c->band_shift, 64)),
                                   drone_banked_q8(c, knob_now, DRONE_BANKED_BAND_SHIFT, drone_banked_reach[DRONE_BANKED_BAND_SHIFT])) - 64 * 256;
    int32_t high = drone_moved_q8(&drone_band_spec, 127u - (c->band_high_less & 127u),
                                  drone_banked_q8(c, knob_now, DRONE_BANKED_BAND_HIGH, drone_banked_reach[DRONE_BANKED_BAND_HIGH]));
    int32_t low = drone_moved_q8(&drone_band_spec, c->band_low & 127u,
                                 drone_banked_q8(c, knob_now, DRONE_BANKED_BAND_LOW, drone_banked_reach[DRONE_BANKED_BAND_LOW]));
    int32_t now[2], *was = v->band_was, k, in_start[2], in_end[2], in_was[2];
    uint32_t at, n;
    int high_starts;
    drone_band_places(low, high, drone_band_shift_of(shift, c->band_low & 127u, 127u - (c->band_high_less & 127u)), now);
    for (n = 0; n < 2u; n++) {
        int32_t from, to;
        if (!v->moving)                         /* from rest: no glide from where it was */
            was[n] = now[n];
        /* how much of the cut's first step it is in (DRONE_DJ_WET): along the whole call, also when it goes many steps in it, so that it comes in and goes out as slowly as it can */
        from = n ? DRONE_BAND_TOP - was[1] : was[0];
        to = n ? DRONE_BAND_TOP - now[1] : now[0];
        in_start[n] = in_was[n] = from < DRONE_DJ_WET ? from : DRONE_DJ_WET;
        in_end[n] = to < DRONE_DJ_WET ? to : DRONE_DJ_WET;
    }
    high_starts = !in_start[1];                 /* the high cut was not there */
    for (at = 0; at < frames; at += DRONE_BAND_PIECE) {
        uint32_t piece = frames - at < DRONE_BAND_PIECE ? frames - at : DRONE_BAND_PIECE;
        int32_t on[2], in[2];
        for (k = 0; k < 2; k++) {
            on[k] = was[k] + (now[k] - was[k]) * (int32_t)(at + piece) / (int32_t)frames;     /* 32512 * 256 at most */
            in[k] = in_start[k] + (in_end[k] - in_start[k]) * (int32_t)(at + piece) / (int32_t)frames;
        }
        for (k = 0; k < 2; k++) {               /* each cut's two filters */
            if (on[0] | in_was[0])              /* a cut once more in the piece where it goes out */
                drone_cut_piece(&v->band[2 * k], on[0], &drone_band_k[k], 1, 1, in_was[0], in[0], wave + at, piece);
            if (on[1] < DRONE_BAND_TOP || in_was[1]) {
                if (high_starts && !at)         /* a high cut's output is then the sound itself */
                    v->band[5 + 2 * k] = wave[0] * 16;
                drone_cut_piece(&v->band[4 + 2 * k], on[1], &drone_band_k[k], 1, 0, in_was[1], in[1], wave + at, piece);
            }
        }
        in_was[0] = in[0];
        in_was[1] = in[1];
    }
    for (n = 0; n < 2u; n++)                    /* a cut that is not there starts again from rest */
        if (n ? now[1] == DRONE_BAND_TOP : !now[0])
            for (k = 0; k < 4; k++)
                v->band[4u * n + (uint32_t)k] = 0;
    for (k = 0; k < 2; k++)
        was[k] = now[k];
}

/* ---- the DJ filter (V0.40), after the effects and before the compressor: a low cut (a high-pass) and a high cut (a
 * low-pass), each with its own frequency, 20 Hz .. 20 kHz, and its own resonance; for the left and for the right. The
 * panel has one knob for the two (drone_dj_of_knobs): in its middle no cut, down from there the high cut, up the low cut. Each
 * cut has four poles (24 dB an octave): two of the band's filters (drone_band_cut), one after the other. With no
 * resonance they are a Butterworth's: flat, 3 dB down at the cut. The resonance makes the two of them ring together,
 * each a little: a peak of up to 22 dB at the cut that is wider than one filter's of that height. A cut at its end
 * is not there; with both, the sound goes through as it was, to the bit (each comes in over its first step: DRONE_DJ_WET). A cut's place goes to a new one softly, 32
 * frames a step: 1/64 of the way left each step (most of it in 50 ms), so a knob's clicks make one smooth sweep. A cut that comes in starts with the states of a sound that stands where the sound is now: no click ---- */
/* 1 / Q of a cut's filter `k` (drone_band_k), times 65536, for its resonance: a half of it every 61 steps, so the two
 * together are up to 17.8 times as loud at the cut as with none */
static int32_t drone_dj_k(uint32_t k, uint32_t resonance)
{
    return (int32_t)((uint32_t)drone_band_k[k] * 256u / (uint32_t)drone_exp_q12((8 << 12) + (int32_t)(resonance & 127u) * 67));
}
/* the two cuts' places as drone_band_g_at takes them, from the controls: cut[0] 0: no low cut; cut[1] DRONE_BAND_TOP: no
 * high cut. Each has its own: the low cut can be above the high cut */
static void drone_dj_places(const volatile uint16_t *dj_cut, int32_t *cut)
{
    cut[0] = dj_cut[DRONE_DJ_HIGH] > DRONE_BAND_TOP ? DRONE_BAND_TOP : dj_cut[DRONE_DJ_HIGH];
    cut[1] = DRONE_BAND_TOP - (dj_cut[DRONE_DJ_LOW] > DRONE_BAND_TOP ? DRONE_BAND_TOP : dj_cut[DRONE_DJ_LOW]);
}
/* the panel's three knobs as the engine's controls: FILTER's turn from its middle is the high cut's way down from 20 kHz
 * (to the left) or the low cut's way up from 20 Hz (to the right), all the 127 steps over the knob's 64 */
static void drone_dj_of_knobs(const uint8_t *knob, volatile uint16_t *dj_cut, volatile uint8_t *dj_res)
{
    int32_t turn = (int32_t)(knob[DRONE_DJ_KNOB_FILTER] > 2 * DRONE_DJ_MIDDLE ? 2 * DRONE_DJ_MIDDLE : knob[DRONE_DJ_KNOB_FILTER]) - DRONE_DJ_MIDDLE;
    dj_cut[DRONE_DJ_HIGH] = (uint16_t)(turn > 0 ? turn * DRONE_BAND_TOP / DRONE_DJ_MIDDLE : 0);
    dj_cut[DRONE_DJ_LOW] = (uint16_t)(turn < 0 ? -turn * DRONE_BAND_TOP / DRONE_DJ_MIDDLE : 0);
    dj_res[DRONE_DJ_HIGH] = knob[DRONE_DJ_KNOB_HIGH_RES] & 127u;
    dj_res[DRONE_DJ_LOW] = knob[DRONE_DJ_KNOB_LOW_RES] & 127u;
}
/* a call's start: the two cuts' places from the controls (`now`) and each one's two filters' 1 / Q (`k`); from rest the cuts are there at once.
 * Gives 0 when the filter is not there: no cut, and none on its way out */
static int drone_dj_start(drone_dj_t *f, const uint16_t *dj_cut, const uint8_t *dj_res, int32_t *now, int32_t (*k)[2])
{
    uint32_t n, j;
    drone_dj_places(dj_cut, now);
    for (n = 0; n < 2u; n++) {
        if (!f->moving)
            f->was[n] = now[n];
        for (j = 0; j < 2u; j++)
            k[n][j] = drone_dj_k(j, dj_res[n]);
    }
    f->moving = 1;
    return now[0] || f->was[0] || now[1] != DRONE_BAND_TOP || f->was[1] != DRONE_BAND_TOP;
}
/* a piece's places: 1/64 of the way to `now`, and one at least: it gets there */
static void drone_dj_step(drone_dj_t *f, const int32_t *now, int32_t *place)
{
    uint32_t n;
    for (n = 0; n < 2u; n++) {
        int32_t left = now[n] - f->was[n];
        f->was[n] += left / 64 ? left / 64 : (left > 0) - (left < 0);
        place[n] = f->was[n];
    }
}
/* one side's piece (32 frames at most) through the low cut, then the high cut, at `place`: `state` that side's [cut][4], `on` the cuts there in the piece before, `in_was` how
 * far each then was from its end. Each comes in over the first step of its way (DRONE_DJ_WET) */
static void drone_dj_piece(int32_t (*state)[4], const uint8_t *on, const int32_t *in_was, const int32_t *place, int32_t (*k)[2], int32_t *wave, uint32_t frames)
{
    uint32_t n, i, j;
    for (n = 0; n < 2u; n++) {                  /* each one's two filters */
        int32_t from = in_was[n], to = n ? DRONE_BAND_TOP - place[1] : place[0];
        if (!(from | to))                       /* a cut once more in the piece where it goes out */
            continue;
        if (!on[n])                             /* a low cut's output is then the sound itself; a high cut's, from rest, too */
            for (j = 0; j < 4u; j++)
                state[n][j] = n && (j & 1u) ? drone_limited(wave[0], DRONE_DJ_TOP) * 16 : 0;
        drone_cut_piece(state[n], place[n], k[n], 2, !n, from, to, wave, frames);
    }
    for (i = 0; i < frames; i++)
        wave[i] = drone_limited(wave[i], DRONE_DJ_TOP);
}
static void drone_dj_on(drone_dj_t *f, const int32_t *place)   /* after a piece: the cuts it went through */
{
    f->in_was[0] = place[0];
    f->in_was[1] = DRONE_BAND_TOP - place[1];
    f->on[0] = f->in_was[0] != 0;
    f->on[1] = f->in_was[1] != 0;
}
/* out: left and right, one after the other; `side`: room for a piece of one of them */
static void drone_dj(drone_dj_t *f, const uint16_t *dj_cut, const uint8_t *dj_res, int32_t *out, int32_t *side, uint32_t frames)
{
    int32_t now[2], k[2][2];
    uint32_t at, s, i;
    if (!drone_dj_start(f, dj_cut, dj_res, now, k))     /* not there */
        return;
    for (at = 0; at < frames; at += DRONE_BAND_PIECE) {
        uint32_t piece = frames - at < DRONE_BAND_PIECE ? frames - at : DRONE_BAND_PIECE;
        int32_t place[2];
        drone_dj_step(f, now, place);
        for (s = 0; s < 2u; s++) {
            for (i = 0; i < piece; i++)
                side[i] = out[2u * (at + i) + s];
            drone_dj_piece(f->state[s], f->on, f->in_was, place, k, side, piece);
            for (i = 0; i < piece; i++)
                out[2u * (at + i) + s] = side[i];
        }
        drone_dj_on(f, place);
    }
}

/* ---- a BOW's own feedback loop (drone_string's `loop_q8`): the string's sound, bent softly to a full sample, comes back 32 frames late (a piece at a time: a piece gets
 * what the pieces before it left, as the feedback cable's) through FEEDBACK's level (`(back * level) >> 14`, 64 as loud as it came), then a comb filter (COMB, COMB FREQ),
 * then a low-pass of four poles (CUTOFF, RESONANCE: the DJ filter's high cut, drone_band_cut), and into the bow's speed. The same samples as the Bow Craft page's
 * makeBowCore, makeBowComb and makeBowFilter (tests/drone_test.c pins them) ---- */
/* COMB FREQ: the comb's delay for each step, 1/65536 frame: RATE / (20 Hz * 250^(step / 127)), to the nearest, the page's delayOf. 20 Hz .. 5 kHz */
static const int32_t drone_comb_delay[128] = {
    144564706, 138414268, 132525497, 126887262, 121488902, 116320213, 111371424, 106633179, 102096520, 97752871,
    93594020, 89612106, 85799601, 82149297, 78654293, 75307983, 72104040, 69036407, 66099285, 63287122,
    60594601, 58016632, 55548341, 53185063, 50922329, 48755862, 46681567, 44695521, 42793971, 40973322,
    39230131, 37561103, 35963083, 34433051, 32968113, 31565500, 30222560, 28936755, 27705655, 26526930,
    25398355, 24317793, 23283204, 22292631, 21344201, 20436122, 19566677, 18734222, 17937183, 17174054,
    16443392, 15743815, 15074002, 14432686, 13818654, 13230746, 12667850, 12128902, 11612883, 11118819,
    10645774, 10192854, 9759204, 9344003, 8946467, 8565844, 8201414, 7852489, 7518408, 7198541,
    6892282, 6599053, 6318300, 6049491, 5792118, 5545695, 5309756, 5083855, 4867565, 4660476,
    4462198, 4272356, 4090591, 3916559, 3749930, 3590391, 3437640, 3291387, 3151357, 3017284,
    2888915, 2766007, 2648329, 2535657, 2427778, 2324490, 2225595, 2130908, 2040250, 1953448,
    1870340, 1790767, 1714580, 1641634, 1571791, 1504920, 1440894, 1379592, 1320898, 1264701,
    1210895, 1159378, 1110053, 1062826, 1017608, 974315, 932863, 893175, 855175, 818792,
    783957, 750604, 718670, 688094, 658820, 630790, 603954, 578259,
};
static int32_t drone_comb_delay_at(int32_t at_q8)       /* between two steps: on the line from one to the next (two steps apart by 6.2 million at most: times 255, under 2^31) */
{
    int32_t step = at_q8 >> 8, part = at_q8 & 255;
    return step >= 127 ? drone_comb_delay[127] : drone_comb_delay[step] + (((drone_comb_delay[step + 1] - drone_comb_delay[step]) * part) >> 8);
}
static int32_t drone_comb_gain_of(int32_t at_q8)        /* COMB: g in 1/32768, to the nearest, 0 .. DRONE_COMB_GAIN_TOP */
{
    return (at_q8 * DRONE_COMB_GAIN_TOP + 127 * 128) / (127 * 256);
}
/* g times what the line gives, over 32768, to the floor, as a 64-bit product would give it, in two 32-bit ones: the line's value is under 2^18 each way, so its part above
 * 15 bits is -8 .. 8 and has no fraction; g times the 15 bits below stays under 2^30 */
static inline int32_t drone_comb_times(int32_t gain, int32_t heard)
{
    return gain * (heard >> 15) + ((gain * (heard & 0x7FFF)) >> 15);
}
/* D and g go to their new values over `frames` (0: at once). A comb that was off (g 0) starts with its line clear and at its new D */
static void drone_comb_glide(drone_loop_t *loop, int32_t delay, int32_t gain, uint32_t frames)
{
    uint32_t n;
    if (!loop->comb_gain && gain > 0) {
        for (n = 0; n < DRONE_COMB_LINE; n++)
            loop->comb[n] = 0;
        loop->comb_delay = delay;
    }
    loop->comb_delay_to = delay;
    loop->comb_gain_to = gain;
    loop->comb_left = frames;
    if (frames) {
        loop->comb_delay_step = (delay - loop->comb_delay) / (int32_t)frames;
        loop->comb_gain_step = (gain - loop->comb_gain) / (int32_t)frames;
    } else {
        loop->comb_delay = delay;
        loop->comb_gain = gain;
    }
}
/* the comb in place on `wave`: y = x + g y[n - D], the line read between two frames to 1/256, what goes in stopped at DRONE_DJ_TOP each way. It rings at RATE / D and its
 * multiples: peaks of 1 / (1 - g). At g 0 (and none to come) it does no work. 3 multiplies a frame, all 32 bits */
static void drone_comb_run(drone_loop_t *loop, int32_t *wave, uint32_t frames)
{
    uint32_t i;
    if (!loop->comb_gain && !loop->comb_gain_to)
        return;
    for (i = 0; i < frames; i++) {
        uint32_t lag, newer, older;
        int32_t heard, y;
        if (loop->comb_left) {
            loop->comb_delay += loop->comb_delay_step;
            loop->comb_gain += loop->comb_gain_step;
            if (!--loop->comb_left) {           /* it lands: the steps were cut toward zero */
                loop->comb_delay = loop->comb_delay_to;
                loop->comb_gain = loop->comb_gain_to;
            }
        }
        lag = (uint32_t)loop->comb_delay >> 16;
        newer = loop->comb_at >= lag ? loop->comb_at - lag : loop->comb_at + DRONE_COMB_LINE - lag;
        older = newer ? newer - 1u : DRONE_COMB_LINE - 1u;
        heard = loop->comb[newer] + (((loop->comb[older] - loop->comb[newer]) * (int32_t)((uint32_t)loop->comb_delay >> 8 & 255u)) >> 8);
        y = drone_limited(wave[i] + drone_comb_times(loop->comb_gain, heard), DRONE_DJ_TOP);
        loop->comb[loop->comb_at] = y;
        loop->comb_at = loop->comb_at + 1u == DRONE_COMB_LINE ? 0u : loop->comb_at + 1u;
        wave[i] = y;
    }
}
/* the low-pass on one piece (32 frames at most), the DJ filter's high cut (drone_dj) for one side: its place goes 1/64 of the way to `now` (1/256 of a step, DRONE_BAND_TOP no
 * cut), a cut that comes in starts with the states of a sound that stands where the sound is, and what comes out stops at DRONE_DJ_TOP */
static void drone_loop_cut(drone_loop_t *loop, int32_t *wave, uint32_t frames, int32_t now, uint32_t resonance)
{
    int32_t left;
    uint32_t i, j;
    if (!loop->cut_moving)
        loop->cut_was = now;
    loop->cut_moving = 1;
    if (now == DRONE_BAND_TOP && loop->cut_was == DRONE_BAND_TOP)      /* not there */
        return;
    left = now - loop->cut_was;
    loop->cut_was += left / 64 ? left / 64 : (left > 0) - (left < 0);
    if (loop->cut_was != DRONE_BAND_TOP) {
        if (!loop->cut_on) {
            loop->cut[0] = loop->cut[2] = 0;
            loop->cut[1] = loop->cut[3] = drone_limited(wave[0], DRONE_DJ_TOP) * 16;
        }
        for (j = 0; j < 2u; j++)
            drone_band_cut(loop->cut + 2u * j, drone_band_g_at(loop->cut_was), drone_dj_k(j, resonance), 0, wave, frames);
    }
    for (i = 0; i < frames; i++)
        wave[i] = drone_limited(wave[i], DRONE_DJ_TOP);
    loop->cut_on = loop->cut_was != DRONE_BAND_TOP;
}
/* the loop comes back on (FEEDBACK from 0): its ring is not written while it is off, so it starts with the ring clear, and the low-pass starts again as a cut that comes in
 * (its states from the sound, drone_loop_cut); the comb, off with it, clears its line itself (drone_comb_glide). What they held before would come back as a click. (The Bow
 * Craft page keeps them: from rest, the two give the same samples) */
static void drone_loop_back(drone_loop_t *loop)
{
    uint32_t n;
    for (n = 0; n < DRONE_FB_RING; n++)
        loop->ring[n] = 0;
    loop->cut_on = 0;
}
/* a call with the loop on: FEEDBACK glides to its new level over the call (at once after a rest), and the comb's D and g */
static void drone_loop_call(drone_loop_t *loop, const int32_t *loop_q8, uint32_t frames)
{
    drone_glide_to(&loop->level, loop_q8[DRONE_LOOP_FEEDBACK], frames, !loop->moving);
    drone_comb_glide(loop, drone_comb_delay_at(loop_q8[DRONE_LOOP_COMB_FREQ]), drone_comb_gain_of(loop_q8[DRONE_LOOP_COMB]), frames);
}
/* what comes back for the piece of the call that starts at frame `at` (`frames` of it, 32 at most) into `back`: what the string left 32 frames before each frame, through
 * the level, the comb and the low-pass. Its own function, called once a piece: the low-pass's 64-bit products stay out of the string's frame loop (bsp/docs/CPU.md) */
static void drone_loop_piece(drone_loop_t *loop, int32_t *back, uint32_t at, uint32_t frames, int32_t cut_q8, uint32_t resonance)
{
    uint32_t j;
    for (j = 0; j < frames; j++)                /* 32767 times 127 * 256, over 2^14: 65023 at most */
        back[j] = (loop->ring[(loop->ring_at + at + j + DRONE_FB_RING - DRONE_FB_PIECE) % DRONE_FB_RING] * DRONE_GLIDE(loop->level)) >> 14;
    drone_comb_run(loop, back, frames);
    drone_loop_cut(loop, back, frames, cut_q8, resonance);
}

static uint32_t drone_bank_whole(int32_t value_q8)     /* a value in 1/256 of a step, 0 or more, to the nearest step */
{
    return (uint32_t)(value_q8 + 128) >> 8;
}

/* the loop takes `source` (DRONE_LOOP_SELF, or a voice from 1): when that is not what it took, it starts clear, as when FEEDBACK comes back from 0: its ring and its
 * low-pass (drone_loop_back), and the comb off, which clears its line when it comes back. What they held of the other sound would come back as a click */
static void drone_loop_select(drone_loop_t *loop, uint32_t source)
{
    if (loop->source == source)
        return;
    drone_loop_back(loop);
    loop->comb_gain = loop->comb_gain_to = 0;
    loop->comb_left = 0;
    loop->on = 0;
    loop->source = (uint8_t)source;
}
/* the BOW that takes another voice: `taken`, that voice's sound (this call's: every other voice is before the string's), times FEEDBACK in whole steps,
 * `(x * feedback) >> 7` (no glide), then the loop's comb and low-pass, a piece at a time as drone_loop_piece's, added to `wave`, what pushes the string. FEEDBACK 0 lets
 * nothing in and turns the comb off, as the string's own loop does; back from 0 it starts clear. COMB 0 and CUTOFF 127: the filters do no work, the sound goes in as it is */
static void drone_loop_take(drone_loop_t *loop, const int16_t *taken, const int32_t *loop_q8, int32_t *wave, uint32_t frames)
{
    int32_t feedback = (int32_t)drone_bank_whole(loop_q8[DRONE_LOOP_FEEDBACK]), piece[DRONE_FB_PIECE];
    uint32_t resonance = drone_bank_whole(loop_q8[DRONE_LOOP_RESONANCE]), at, size, j;
    int on = feedback > 0;
    if (on && !loop->on)
        drone_loop_back(loop);
    loop->on = (uint8_t)on;
    if (!on) {                                  /* the comb off: its line is cleared when it comes back */
        loop->comb_gain = loop->comb_gain_to = 0;
        loop->comb_left = 0;
        return;
    }
    drone_comb_glide(loop, drone_comb_delay_at(loop_q8[DRONE_LOOP_COMB_FREQ]), drone_comb_gain_of(loop_q8[DRONE_LOOP_COMB]), frames);
    for (at = 0; at < frames; at += size) {
        size = frames - at < DRONE_FB_PIECE ? frames - at : DRONE_FB_PIECE;
        for (j = 0; j < size; j++)              /* 32767 times 127, over 128 */
            piece[j] = (taken[at + j] * feedback) >> 7;
        drone_comb_run(loop, piece, size);
        drone_loop_cut(loop, piece, size, loop_q8[DRONE_LOOP_CUTOFF], resonance);
        for (j = 0; j < size; j++)
            wave[at + j] += piece[j];
    }
}

/* A random number, 0 .. 65535, for one LFO, one step (or one cell of its pattern) and one use: a hash of the three,
 * so it is always the same, a loop plays the same again, and the screen can know it before it comes */
static uint32_t drone_bank_random(uint32_t lfo, uint32_t index, uint32_t use)
{
    uint32_t x = (lfo + 1u) * 0x9E3779B9u ^ index * 0x85EBCA6Bu ^ use * 0xC2B2AE35u;
    x ^= x >> 16;                               /* a 32-bit mix: every bit in moves about half the bits out */
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x >> 16;
}

/* ---- a bank LFO's pattern and loop. `value`: its values as the engine takes them now (drone_bank_view_t's) ---- */
static uint32_t drone_bank_cells(const uint8_t *value)     /* its pattern's cells, its steps and its pads; 0: no pattern */
{
    return value[DRONE_BANK_STEPS] ? (uint32_t)value[DRONE_BANK_STEPS] + value[DRONE_BANK_PAD] : 0u;
}

/* a Euclidean trig: cell i of the STEPS is one when ((i - SHIFT) mod STEPS) * TRIGS mod STEPS < TRIGS */
static int drone_bank_euclid(const uint8_t *value, uint32_t cell)
{
    uint32_t steps = value[DRONE_BANK_STEPS], trigs = value[DRONE_BANK_TRIGS];
    trigs = trigs < 1u ? 1u : trigs > steps ? steps : trigs;
    return cell < steps && (cell + steps - value[DRONE_BANK_SHIFT] % steps) % steps * trigs % steps < trigs;
}

/* a cell of the pattern: DRONE_BANK_TRIG, or DRONE_BANK_RANDOM_TRIG when it is one of the RAND first empty cells
 * (pads too) in the LFO's own random order of them, or DRONE_BANK_EMPTY */
static uint32_t drone_bank_cell(uint32_t lfo, const uint8_t *value, uint32_t cell)
{
    uint32_t cells = drone_bank_cells(value), mine, other, before = 0;
    if (cell >= cells)
        return DRONE_BANK_EMPTY;
    if (drone_bank_euclid(value, cell))
        return DRONE_BANK_TRIG;
    mine = drone_bank_random(lfo, cell, DRONE_BANK_USE_ORDER);
    for (other = 0; other < cells; other++) {   /* the empty cells before it in the order; the same number: the first cell first */
        uint32_t theirs = drone_bank_random(lfo, other, DRONE_BANK_USE_ORDER);
        before += other != cell && !drone_bank_euclid(value, other) && (theirs < mine || (theirs == mine && other < cell));
    }
    return before < value[DRONE_BANK_RAND] ? DRONE_BANK_RANDOM_TRIG : DRONE_BANK_EMPTY;
}

/* the steps of its loop: LOOP cycles (free), or as many as its ratio makes of LOOP beats, the last one cut short
 * when they are not whole (synced). 0: no loop */
static uint32_t drone_bank_loop_steps(const uint8_t *value)
{
    uint32_t loop = value[DRONE_BANK_LOOP], per = drone_bank_beats[value[DRONE_BANK_RATIO]];
    if (!loop || !value[DRONE_BANK_SYNC])
        return loop;
    return (loop * drone_bank_times[value[DRONE_BANK_RATIO]] + per - 1u) / per;
}

static void drone_bank_step_after(const uint8_t *value, uint32_t *step, uint32_t *loop)  /* the next step: a loop starts again */
{
    uint32_t steps = drone_bank_loop_steps(value);
    if (++*step >= steps && steps) {
        *step = 0;
        ++*loop;
    }
}

/* step `step` of loop `loop`, whose pattern's cell is a trig (or that has no pattern), plays: its chance is below PROB, and its loop is awake.
 * PROB 100 and more never fails (65535 * 100 is below 100 << 16): no random number for it */
static int drone_bank_plays_cell(uint32_t lfo, const uint8_t *value, uint32_t step, uint32_t loop)
{
    uint32_t nap = value[DRONE_BANK_NAP], wake = value[DRONE_BANK_WAKE] ? value[DRONE_BANK_WAKE] : 1u;
    if (value[DRONE_BANK_PROB] < 100u && drone_bank_random(lfo, step, DRONE_BANK_USE_CHANCE) * 100u >= (uint32_t)value[DRONE_BANK_PROB] << 16)
        return 0;
    return !value[DRONE_BANK_LOOP] || !nap || (loop + value[DRONE_BANK_LSHIFT]) % (wake + nap) < wake;
}

/* step `step` of loop `loop` plays: its pattern's cell is a trig, its chance is below PROB, and its loop is awake */
static int drone_bank_plays(uint32_t lfo, const uint8_t *value, uint32_t step, uint32_t loop)
{
    uint32_t cells = drone_bank_cells(value);
    if (cells && drone_bank_cell(lfo, value, step % cells) == DRONE_BANK_EMPTY)
        return 0;
    return drone_bank_plays_cell(lfo, value, step, loop);
}

/* the engine's pattern, worked out when its values change (drone_bank_lfo_t's `pattern`): bit i is 1 when cell i is not DRONE_BANK_EMPTY, as
 * drone_bank_cell has it. Each cell's random number once, not once for each other cell: an empty cell is a trig when fewer than RAND other
 * empty cells come before it in the order, the number then the cell (`order`: the two in one, the number above the cell's five bits) */
#define DRONE_BANK_CELLS 32u            /* the most cells it holds: STEPS and PAD at their tops are 24 */
static uint32_t drone_bank_pattern(uint32_t lfo, const uint8_t *value)
{
    uint32_t cells = drone_bank_cells(value), order[DRONE_BANK_CELLS], euclid = 0, random_trigs = 0, i, j, before;
    for (i = 0; i < cells; i++) {
        if (drone_bank_euclid(value, i))
            euclid |= 1u << i;
        else
            order[i] = drone_bank_random(lfo, i, DRONE_BANK_USE_ORDER) << 5 | i;
    }
    for (i = 0; i < cells; i++) {
        if (euclid >> i & 1u)
            continue;
        for (j = 0, before = 0; j < cells; j++)
            before += !(euclid >> j & 1u) && order[j] < order[i];
        random_trigs |= (uint32_t)(before < value[DRONE_BANK_RAND]) << i;
    }
    return euclid | random_trigs;
}
/* what the pattern comes from: STEPS, TRIGS, PAD, RAND and SHIFT, six bits each (the engine's values are each 16 at most); not 0, STEPS is 1 or more */
static uint32_t drone_bank_pattern_key(const uint8_t *value)
{
    return (uint32_t)value[DRONE_BANK_STEPS] | (uint32_t)value[DRONE_BANK_TRIGS] << 6 | (uint32_t)value[DRONE_BANK_PAD] << 12
           | (uint32_t)value[DRONE_BANK_RAND] << 18 | (uint32_t)value[DRONE_BANK_SHIFT] << 24;
}
/* drone_bank_plays in the engine: the cell from the pattern it keeps (drone_bank_lfo), the same answer */
static int drone_bank_plays_kept(const drone_bank_lfo_t *kept, uint32_t lfo, const uint8_t *value, uint32_t step, uint32_t loop)
{
    uint32_t cells = drone_bank_cells(value);
    if (cells && !(kept->pattern >> (step % cells) & 1u))
        return 0;
    return drone_bank_plays_cell(lfo, value, step, loop);
}

/* ---- the shapes ---- */
#define DRONE_BANK_SOFT 2621u           /* the SOFT shapes' rise, and SOFT_GATE's fall: 4 % of a step, of 65536 */
static uint32_t drone_bank_rise(uint32_t at)    /* at 0 .. 65535 of the step: 0 .. 32767 over the first 4 %, then 32767 */
{
    return at < DRONE_BANK_SOFT ? at * 32767u / DRONE_BANK_SOFT : 32767u;
}
static int32_t drone_bank_spread(uint32_t random, uint32_t width)    /* RANDOM's height: the middle and up to 2 WIDTH % each way */
{
    int32_t height = 16384 + ((int32_t)(random >> 1) - 16384) * 2 * (int32_t)width / 100;
    return height < 0 ? 0 : height > 32767 ? 32767 : height;
}

/* A shape's height, 0 .. 32767, `phase` along its step (2^32 a step), for a WIDTH 0 .. 100 (each shape's own);
 * `random_now`, `random_next`: this step's random number and the next step's. The screen draws with it, so it
 * draws what the engine plays.
 *   GATE         up for WIDTH % of the step              RATCHET2/4  4 or 8 places, WIDTH % of them with a pulse
 *   SOFT_GATE    a gate with a rise and a fall of 4 %    TRIANGLE    its top at WIDTH: 0 a ramp down, 100 a ramp up
 *   TRAPEZOID    WIDTH: its flat top's length            SINE, HUMP  a raised cosine, half a sine: the top at WIDTH
 *   EXP          falls as exp(-x / (0.03 + 0.4 WIDTH))   LOG         1 - (x / T)^3, T = 0.25 + 0.75 WIDTH, then 0
 *   SOFT_...     the envelope, with a rise of 4 %        RANDOM      a height each step, the middle +- 2 WIDTH %
 *   SOFT_RANDOM  this step's height (RANDOM's at 50) to the next one's: WIDTH 0 a line, 100 a cosine's ease */
static int32_t drone_bank_shape(uint32_t shape, uint32_t phase, uint32_t width, uint32_t random_now, uint32_t random_next)
{
    uint32_t at = phase >> 16, wide, edge, lean, slots, height;
    width = width > 100u ? 100u : width;
    wide = (width * 671089u) >> 10;             /* the WIDTH as a place in the step, 0 .. 65536: width * 65536 / 100, to the unit for 0 .. 100, no divide */
    switch (shape) {
    case DRONE_BANK_GATE:
        return at < wide ? 32767 : 0;
    case DRONE_BANK_RATCHET2:
    case DRONE_BANK_RATCHET4:                   /* a pulse up for the first half of its place */
        slots = shape == DRONE_BANK_RATCHET2 ? 4u : 8u;
        return (at * slots >> 16) < (width * slots + 50u) / 100u && (at * slots & 0xFFFFu) < 32768u ? 32767 : 0;
    case DRONE_BANK_SOFT_GATE:
        if (at < wide)
            return (int32_t)drone_bank_rise(at);
        return wide && at - wide < DRONE_BANK_SOFT ? 32767 - (int32_t)((at - wide) * 32767u / DRONE_BANK_SOFT) : 0;
    case DRONE_BANK_TRIANGLE:
        return at < wide ? (int32_t)(at * 32767u / wide) : 32767 - (int32_t)((at - wide) * 32767u / (65536u - wide));
    case DRONE_BANK_TRAPEZOID:                  /* a rise and a fall of (1 - WIDTH) / 2 each */
        edge = (65536u - wide) / 2u;
        return !edge ? 32767 : at < edge ? (int32_t)(at * 32767u / edge) : at > 65536u - edge ? (int32_t)((65536u - at) * 32767u / edge) : 32767;
    case DRONE_BANK_SINE:
    case DRONE_BANK_HUMP:                       /* the first half of the way up to WIDTH, the second half after it */
        lean = at < wide ? at * 32768u / wide : 32768u + (at - wide) * 32768u / (65536u - wide);
        if (shape == DRONE_BANK_SINE)           /* 0.5 - 0.5 cos: a sine a quarter cycle on */
            return (32767 - drone_lfo_wave(DRONE_LFO_SINE, (lean + 16384u) << 16)) >> 1;
        return drone_lfo_wave(DRONE_LFO_SINE, lean << 15);
    case DRONE_BANK_EXP:
    case DRONE_BANK_SOFT_EXP: {                 /* exp(-x / tau) is 2^-(x / tau * log2 e): 5909 is log2 e * 4096 */
        uint32_t fall = at * 5909u / (1966u + wide * 2u / 5u);
        height = fall >= 15u << 12 ? 0u : (uint32_t)drone_exp_q12((15 << 12) - (int32_t)fall);
        height = height > 32767u ? 32767u : height;
        break;
    }
    case DRONE_BANK_LOG:
    case DRONE_BANK_SOFT_LOG: {
        uint32_t end = 16384u + wide * 3u / 4u, part = at * 32767u / end;
        height = at < end ? 32767u - ((((part * part) >> 15) * part) >> 15) : 0u;
        break;
    }
    case DRONE_BANK_RANDOM:
        return drone_bank_spread(random_now, width);
    default: {                                  /* SOFT_RANDOM: from RANDOM's at 50 (the number itself) to the next one */
        int32_t from = (int32_t)(random_now >> 1), to = (int32_t)(random_next >> 1);
        int32_t ease = (32767 - drone_lfo_wave(DRONE_LFO_SINE, ((at >> 1) + 16384u) << 16)) >> 1;     /* 0.5 - 0.5 cos(pi x) */
        int32_t way = ((int32_t)(at >> 1) * (100 - (int32_t)width) + ease * (int32_t)width) / 100;
        return from + (((to - from) * way) >> 15);
    }
    }
    return shape == DRONE_BANK_SOFT_EXP || shape == DRONE_BANK_SOFT_LOG ? (int32_t)((height * drone_bank_rise(at)) >> 15) : (int32_t)height;
}

/* a step's height `phase` along it, before the slew: -32767 .. 32767 both ways, 0 .. 32767 up only (RANGE). A step
 * that does not play (its pattern, its chance, its nap), for every shape: the height `held`, the one the last step
 * that played had at its end (drone_bank_held_after), so the output does not jump when a step is left out */
static int32_t drone_bank_played(uint32_t lfo, const uint8_t *value, uint32_t step, uint32_t loop, uint32_t phase)     /* a step that plays */
{
    uint32_t shape = value[DRONE_BANK_SHAPE], next = step, next_loop = loop, random_now = 0, random_next = 0;
    int32_t height;
    if (shape >= DRONE_BANK_RANDOM) {           /* the random numbers only for the shapes that take them: RANDOM this step's, the others (drone_bank_shape's default) the next one's too */
        random_now = drone_bank_random(lfo, step, DRONE_BANK_USE_HEIGHT);
        if (shape != DRONE_BANK_RANDOM) {
            drone_bank_step_after(value, &next, &next_loop);
            random_next = drone_bank_random(lfo, next, DRONE_BANK_USE_HEIGHT);
        }
    }
    height = drone_bank_shape(shape, phase, value[DRONE_BANK_WIDTH], random_now, random_next);
    return value[DRONE_BANK_RANGE] ? height : 2 * height - 32767;
}
static int32_t drone_bank_height(uint32_t lfo, const uint8_t *value, uint32_t step, uint32_t loop, uint32_t phase, int32_t held)
{
    return drone_bank_plays(lfo, value, step, loop) ? drone_bank_played(lfo, value, step, loop, phase) : held;
}

/* the height that a step that does not play holds, for the step after this one: this one's at its end if it plays,
 * or the one it held */
static int32_t drone_bank_held_after(uint32_t lfo, const uint8_t *value, uint32_t step, uint32_t loop, int32_t held)
{
    return drone_bank_plays(lfo, value, step, loop) ? drone_bank_played(lfo, value, step, loop, 0xFFFFFFFFu) : held;
}

/* the output: the height times LEVEL %, and OFFSET - 100 % of a full output, kept in a full output */
static int32_t drone_bank_out(int32_t height, const uint8_t *value)
{
    int32_t level = value[DRONE_BANK_LEVEL], offset = value[DRONE_BANK_OFFSET];     /* LEVEL 100 and OFFSET 100 (none) need no divide */
    return drone_limited((level == 100 ? height : height * level / 100)
                         + (offset == (int32_t)DRONE_BANK_OFFSET_ZERO ? 0 : (offset - (int32_t)DRONE_BANK_OFFSET_ZERO) * 32767 / 100), 32767);
}

/* SLEW: the most the height can move in a call that goes `step` along its cycle, so that a full swing (65536) takes
 * 127 / SLEW cycles; SLEW 0: no limit */
static int32_t drone_bank_slew_limit(uint32_t step, uint32_t slew)
{
    uint32_t most;
    if (!slew)
        return 65534;
    most = (step >> 16) * 127u / (slew > 127u ? 127u : slew);
    return most ? (int32_t)most : 1;
}

/* a synced LFO's phase: the clock's beats and phase through its ratio; `cycle`: which of its cycles that is. Its
 * `times` cycles take `per` beats: `round` is where the clock is in those beats, of 2^32 (exact with one beat, or
 * but for a few units of 2^32), and the cycles go round `times` times in it */
static uint32_t drone_bank_locked(uint32_t beats, uint32_t clock_phase, uint32_t ratio, uint32_t *cycle)
{
    uint32_t per = drone_bank_beats[ratio], times = drone_bank_times[ratio], round, whole;
    if (per == 1u) {                            /* in one beat: the clock's own, with no divide */
        round = clock_phase;
        whole = beats;
    } else {
        round = beats % per * (0xFFFFFFFFu / per) + clock_phase / per;
        whole = beats / per;
    }
    *cycle = whole * times + (((round >> 16) * times + (((round & 0xFFFFu) * times) >> 16)) >> 16);
    return round * times;
}

/* the clock: the tempo, with what its cables do to it (an exponent: 256 is as it is; `bank_was`: the sources' outputs as drone_bank_run has them), as a phase a call. A beat
 * a frame at 1 BPM is 2^32 * 544 / (60 * 24000000) = 1622.52 of the phase */
static uint32_t drone_clock_step(const drone_controls_t *c, const int32_t *bank_was, uint32_t frames)
{
    uint32_t tempo = c->tempo < DRONE_TEMPO_LOW ? DRONE_TEMPO_LOW : c->tempo > DRONE_TEMPO_HIGH ? DRONE_TEMPO_HIGH : c->tempo;
    uint32_t beat_step = tempo * 1622u + ((tempo * 133u) >> 8);
    int32_t moved;
    if (knob_still(c->tempo_mod))               /* the exponent at 256 to the bit: the tempo as it is */
        return beat_step * frames;
    moved = drone_limited(knob_cabled_q8(c->tempo_mod, bank_was, 128), 32767);
    return ((beat_step * (uint32_t)drone_exp_q12((8 << 12) + (moved >> 3))) >> 8) * frames;      /* 128 .. 511 */
}

/* a bank LFO's values for this call: its knobs, each kept in its range, with what their cables add (`was`: the sources' outputs as drone_bank_run has them), to the
 * nearest whole value. Returns its RATE with the cables in 1/256 of a step, for its speed */
static int32_t drone_bank_values(uint8_t *value, const uint8_t *knob, const knob_mod_t (*mod)[KNOB_MODS], const int32_t *was)
{
    int32_t rate_q8;
    uint32_t p, k;
    for (p = 0; p < DRONE_BANK_NPARAM; p++)
        value[p] = (uint8_t)(knob[p] > drone_bank_spec[p].top ? drone_bank_spec[p].top : knob[p]);
    value[DRONE_BANK_PHASE] = (uint8_t)(knob[DRONE_BANK_PHASE] & 127u);    /* it goes round */
    rate_q8 = value[DRONE_BANK_RATE] * 256;
    for (k = 0; k < DRONE_BANK_NCABLED; k++) {
        uint32_t param = drone_bank_cabled_param[k];
        int32_t moved_q8;
        if (knob_still(mod[k]))                 /* no cable onto it: the value as it is (in its range, so the bound and the rounding keep it) */
            continue;
        moved_q8 = drone_moved_q8(&drone_bank_spec[param], value[param], knob_cabled_q8(mod[k], was, drone_bank_cable_reach[k]));
        rate_q8 = param == DRONE_BANK_RATE ? moved_q8 : rate_q8;
        value[param] = (uint8_t)drone_bank_whole(moved_q8);
    }
    value[DRONE_BANK_TRIGS] = value[DRONE_BANK_TRIGS] ? value[DRONE_BANK_TRIGS] : 1u;
    value[DRONE_BANK_WAKE] = value[DRONE_BANK_WAKE] ? value[DRONE_BANK_WAKE] : 1u;
    return rate_q8;
}

/* ---- the triggers (Kevin, 2026-12-18): an LFO as a TRIGGER ---- */
/* THRESH (0 .. 200) as an output, -32767 .. 32767 */
static int32_t drone_trig_thresh(uint32_t thresh)
{
    return ((int32_t)(thresh > 200u ? 200u : thresh) - (int32_t)DRONE_THRESH_ZERO) * 32767 / 100;
}
/* the frame of the call where a straight line from `before` (the output at the call's start) to `now` (at its end, after `frames` frames) gets past `line`: the first frame whose end
 * has it there (frame i ends 1 + i frames along). `up`: at or above it, else below it. 0 when `before` is already there; `now` is */
static uint32_t drone_trig_frame(int32_t before, int32_t now, int32_t line, int up, uint32_t frames)
{
    uint32_t way, gap;
    if (up ? before >= line : before < line)
        return 0;
    if (up) {                                   /* ceil((line - before) * frames / (now - before)) frames along */
        way = (uint32_t)(line - before) * frames, gap = (uint32_t)(now - before);
        return (way + gap - 1u) / gap - 1u;
    }
    way = (uint32_t)(before - line) * frames, gap = (uint32_t)(before - now);     /* past (before - line) * frames / (before - now) frames along */
    return way / gap < frames ? way / gap : frames - 1u;
}
/* A crossing of THRESH (`thresh`, an output) by an LFO in a call, for one that listens to it, its SLOPE (`slope`, DRONE_SLOPE_...) and its state (`crossed`: kept by the listener). The LFO
 * goes in a straight line from `before` to `now` over the call's `frames`. RISE: it trigs where it goes up to THRESH, and it is past it (`crossed`) until it goes back below THRESH less
 * DRONE_TRIG_BAND: then the gate it held lets go, and it can trig again (a Schmitt trigger: a wave that shakes by less than the band around THRESH trigs once). FALL is RISE upside down.
 * Returns DRONE_CROSS_ON (a trig) or DRONE_CROSS_OFF (it went back, the gate lets go), with its frame in *at (0 .. frames - 1), or DRONE_CROSS_NONE. One a call at most: a line
 * crosses one way */
enum { DRONE_CROSS_NONE, DRONE_CROSS_ON, DRONE_CROSS_OFF };
static uint32_t drone_trig_cross(int32_t before, int32_t now, int32_t thresh, uint32_t slope, uint8_t *crossed, uint32_t frames, uint32_t *at)
{
    int32_t line;
    if (slope == DRONE_SLOPE_FALL) {            /* upside down: going down past THRESH is going up past -THRESH */
        before = -before, now = -now, thresh = -thresh;
    }
    line = *crossed ? thresh - DRONE_TRIG_BAND : thresh;
    if (*crossed ? now >= line : now < line)
        return DRONE_CROSS_NONE;
    *crossed = (uint8_t)!*crossed;
    *at = drone_trig_frame(before, now, line, *crossed, frames);
    return *crossed ? DRONE_CROSS_ON : DRONE_CROSS_OFF;
}
/* the hit of a sequencer in this call, the TRIGGER `source` (DRONE_TRIG_SEQ ..): its frame, or DRONE_ENV_NO_TRIG, and its GATE in frames (*hold) */
static uint32_t drone_trig_hit(const drone_bank_t *bank, uint32_t source, uint32_t *hold)
{
    uint32_t s = source - DRONE_TRIG_SEQ;
    *hold = bank->seq_hold[s];
    return bank->seq_at[s] ? bank->seq_at[s] - 1u : DRONE_ENV_NO_TRIG;
}

/* Where a bank LFO is at the end of this call, with its values `value` (number `n`, for its random numbers): its step, its loop and where it is in its step
 * (`step`, `loop`, `phase`: the caller keeps them), its pattern kept (drone_bank_plays_kept); returns how far it went along its cycle in the call (2^32 a step).
 * A synced LFO counts its loop in the clock's beats, a free one in its own cycles; at a loop's end it starts again at its first step, also in the middle
 * of a cycle. PHASE comes after the loop: it moves the steps against the loop's start. A trig `trig_at` frames into the call (DRONE_ENV_NO_TRIG: none) starts it again there, as
 * PLAY does, and it goes on at its rate: a free one from its first cycle; a synced one counts the clock from the trig's place (drone_bank_since), until the next trig or PLAY */
static uint32_t drone_bank_place(drone_bank_lfo_t *lfo, uint32_t n, const drone_bank_t *bank, const uint8_t *value, int32_t rate_q8, uint32_t clock_step,
                                 uint32_t frames, uint32_t trig_at, uint32_t *step_now, uint32_t *loop_now, uint32_t *phase_now)
{
    uint32_t loop_length = value[DRONE_BANK_LOOP], on = (uint32_t)value[DRONE_BANK_PHASE] << 25, steps, step, loop, phase, move;
    if (trig_at < frames) {                     /* the clock where the trig is: the call's end less the clock's move after it */
        uint32_t after = frames - trig_at, back = clock_step / frames * after + clock_step % frames * after / frames;
        lfo->trig_phase = bank->clock_phase - back;
        lfo->trig_beats = bank->beats - (bank->clock_phase < back);
    }
    if (value[DRONE_BANK_SYNC]) {               /* locked: its place from the clock's since its last trig, never its own */
        uint32_t ratio = value[DRONE_BANK_RATIO], per = drone_bank_beats[ratio], clock_phase = bank->clock_phase - lfo->trig_phase;
        uint32_t beats = bank->beats - lfo->trig_beats - (bank->clock_phase < lfo->trig_phase), beat = loop_length ? beats % loop_length : beats;
        loop = loop_length ? beats / loop_length : 0u;
        phase = drone_bank_locked(beat, clock_phase, ratio, &step);
        move = (per == 1u ? clock_step : clock_step / per) * drone_bank_times[ratio];
        lfo->turn = phase;                      /* free again, it goes on from here */
        lfo->loop_at = loop_length ? (beat << 16) + (clock_phase >> 16) : 0u;
    } else {                                    /* free: its own rate */
        if (lfo->rate_of != (uint32_t)rate_q8 + 1u) {     /* its move a frame, worked out again only when its rate changes */
            lfo->rate_of = (uint32_t)rate_q8 + 1u;
            lfo->rate_move = drone_step_q8(rate_q8) >> 9;
        }
        move = lfo->rate_move * frames;
        if (trig_at < frames) {                 /* its first cycle from the trig */
            lfo->turns = 0;
            lfo->turn = lfo->rate_move * (frames - trig_at);
        } else {
            lfo->turns += lfo->turn + move < lfo->turn;
            lfo->turn += move;
        }
        phase = lfo->turn;
        loop = loop_length ? lfo->turns / loop_length : 0u;
        step = loop_length ? lfo->turns % loop_length : lfo->turns;
        lfo->loop_at = loop_length ? (step << 16) + (phase >> 16) : 0u;
    }
    step += phase + on < phase;
    phase += on;
    steps = drone_bank_loop_steps(value);
    if (steps && step >= steps) {               /* PHASE took it past the loop's last step */
        step -= steps;
        loop++;
    }
    if (value[DRONE_BANK_STEPS] && lfo->pattern_of != drone_bank_pattern_key(value)) {     /* a pattern, and its values changed: its cells again */
        lfo->pattern_of = drone_bank_pattern_key(value);
        lfo->pattern = drone_bank_pattern(n, value);
    }
    *step_now = step;
    *loop_now = loop;
    *phase_now = phase;
    return move;
}

/* the frame of this call where LFO n's TRIGGER trigs it, or DRONE_ENV_NO_TRIG: a sequencer's hit in this call (drone_seqs_run has run); an LFO's crossing of the call before, at the same
 * frame of this one (drone_bank_listen), so an LFO onto itself, or two onto each other, take what was before and make no loop in a call */
static uint32_t drone_bank_trig(drone_bank_t *bank, uint32_t n, const uint8_t *value, uint32_t frames)
{
    drone_bank_lfo_t *lfo = &bank->lfo[n];
    uint32_t source = value[DRONE_BANK_TRIGGER], at = DRONE_ENV_NO_TRIG, hold;
    if (source >= DRONE_TRIG_SEQ)
        at = drone_trig_hit(bank, source, &hold);
    else if (source >= DRONE_TRIG_LFO && lfo->trig_next)
        at = lfo->trig_next - 1u < frames ? lfo->trig_next - 1u : frames - 1u;
    lfo->trig_next = 0;
    return at;
}

/* One bank LFO for this call: where it is (drone_bank_place), its height on its way to its shape's, and its
 * output. `was`: the sources' outputs of the call before, for the cables onto it (drone_bank_lfos) */
static void drone_bank_lfo(drone_bank_t *bank, uint32_t n, const drone_controls_t *c, const int32_t *was, uint32_t clock_step,
                           uint32_t frames)
{
    drone_bank_lfo_t *lfo = &bank->lfo[n];
    uint8_t value[DRONE_BANK_NPARAM];
    int32_t rate_q8 = drone_bank_values(value, c->bank[n], c->bank_mod[n], was), most;
    uint32_t step, loop, phase, move = drone_bank_place(lfo, n, bank, value, rate_q8, clock_step, frames, drone_bank_trig(bank, n, value, frames), &step, &loop, &phase), p;
    if (step != lfo->step || loop != lfo->loop)     /* a new step: what a random shape holds from the one before (drone_bank_held_after) */
        lfo->held = (int16_t)(drone_bank_plays_kept(lfo, n, value, lfo->step, lfo->loop) ? drone_bank_played(n, value, lfo->step, lfo->loop, 0xFFFFFFFFu) : lfo->held);
    lfo->phase = phase;
    lfo->step = step;
    lfo->loop = loop;
    most = drone_bank_slew_limit(move, value[DRONE_BANK_SLEW]);
    if (lfo->shape_was && lfo->shape_was != value[DRONE_BANK_SHAPE] + 1u)      /* another shape: its height is somewhere else */
        lfo->soft = DRONE_BANK_SOFT_FRAMES;
    lfo->shape_was = (uint8_t)(value[DRONE_BANK_SHAPE] + 1u);
    if (lfo->soft) {                            /* a full swing in DRONE_BANK_SOFT_FRAMES: 65534 * 256 / 882 is below 2^31 */
        int32_t soft = (int32_t)(65534u * (frames > DRONE_BLOCK_FRAMES ? DRONE_BLOCK_FRAMES : frames) / DRONE_BANK_SOFT_FRAMES);
        most = soft < most ? soft : most;
        lfo->soft = (uint16_t)(lfo->soft > frames ? lfo->soft - frames : 0u);
    }
    lfo->height += drone_limited((drone_bank_plays_kept(lfo, n, value, step, loop) ? drone_bank_played(n, value, step, loop, phase) : lfo->held) - lfo->height, most);
    lfo->was = lfo->out;
    lfo->out = drone_bank_out(lfo->height, value);
    lfo->trigger = value[DRONE_BANK_TRIGGER], lfo->thresh = value[DRONE_BANK_THRESH], lfo->slope = value[DRONE_BANK_SLOPE];
    if (bank->view.wanted) {
        for (p = 0; p < DRONE_BANK_NPARAM; p++)
            bank->view.value[n][p] = value[p];
        bank->view.out[n] = (int16_t)lfo->out;
        bank->view.height[n] = (int16_t)lfo->height;
        bank->view.held[n] = lfo->held;
        bank->view.phase[n] = phase;
        bank->view.step[n] = step;
        bank->view.loop[n] = loop;
        bank->view.loop_at[n] = lfo->loop_at;
    }
}

/* after the LFOs of a call: each LFO whose TRIGGER is an LFO finds that one's crossing in this call, for its trig in the next (drone_bank_trig) */
static void drone_bank_listen(drone_bank_t *bank, uint32_t frames)
{
    uint32_t n, at;
    for (n = 0; n < DRONE_BANK_LFOS; n++) {
        drone_bank_lfo_t *lfo = &bank->lfo[n];
        const drone_bank_lfo_t *source;
        if (lfo->trigger < DRONE_TRIG_LFO || lfo->trigger >= DRONE_TRIG_SEQ)
            continue;
        source = &bank->lfo[lfo->trigger - DRONE_TRIG_LFO];
        if (drone_trig_cross(source->was, source->out, drone_trig_thresh(lfo->thresh), lfo->slope, &lfo->crossed, frames, &at) == DRONE_CROSS_ON)
            lfo->trig_next = (uint16_t)(at + 1u);
    }
}

/* the sources' outputs at the end of the call before (`was`, by a cable's `from`: 0, the bank's twelve, the envelopes' twelve levels), and the clock, one time a render call, first of all:
 * returns its move in the call. The cables onto the tempo, the sequencers' knobs and the bank's own knobs take them (drone_seqs_run, drone_bank_lfos): no cable makes a loop inside a call,
 * an LFO onto its own RATE, or an envelope onto the LFO that its own TRIGGER follows, takes the call before's */
static uint32_t drone_clock_run(drone_bank_t *bank, const drone_controls_t *c, int32_t *was, uint32_t frames)
{
    uint32_t clock_before = bank->clock_phase, clock_step, n;
    was[0] = 0;
    for (n = 0; n < DRONE_BANK_LFOS; n++)
        was[KNOB_FROM_LFO + n] = bank->lfo[n].out;
    for (n = 0; n < DRONE_ENVS; n++)
        was[KNOB_FROM_ENV + n] = bank->env[n].level >> 9;
    clock_step = drone_clock_step(c, was, frames);
    bank->clock_phase += clock_step;
    if (bank->clock_phase < clock_before)       /* a beat: never more than one a call (600 BPM is 0.06 of a beat) */
        bank->beats++;
    return clock_step;
}
/* the bank's LFOs, one time a render call, after the clock and the sequencers (their TRIGGERs take this call's hits) and before the voices, which take their outputs in the same call */
static void drone_bank_lfos(drone_bank_t *bank, const drone_controls_t *c, const int32_t *was, uint32_t clock_step, uint32_t frames)
{
    uint32_t n;
    for (n = 0; n < DRONE_BANK_LFOS; n++)
        drone_bank_lfo(bank, n, c, was, clock_step, frames);
    drone_bank_listen(bank, frames);
    if (bank->view.wanted) {
        bank->view.clock_phase = bank->clock_phase;
        bank->view.wanted = 0;
    }
}
/* the clock and the LFOs (drone_clock_run, drone_bank_lfos) with no sequencer: the STOP's picture's, and the tests'. Returns the clock's move */
static uint32_t drone_bank_run(drone_bank_t *bank, const drone_controls_t *c, uint32_t frames)
{
    int32_t was[KNOB_FROM_END];
    uint32_t clock_step = drone_clock_run(bank, c, was, frames);
    drone_bank_lfos(bank, c, was, clock_step, frames);
    return clock_step;
}

/* the main loop asks for a picture of the bank: the next call fills drone_bank_view_t */
static void drone_bank_ask(drone_bank_view_t *view)
{
    view->wanted = 1;
}

/* ---- the envelopes (see DRONE_ENVS) ---- */
/* an envelope's values for this call: its knobs, each kept in its range, with what their cables add (`knob_now`: the sources' outputs as drone_env_run has them), to the nearest
 * whole value */
static void drone_env_values(uint8_t *value, const uint8_t *knob, const knob_mod_t (*mod)[KNOB_MODS], const int32_t *knob_now)
{
    uint32_t p;
    for (p = 0; p < DRONE_ENV_NPARAM; p++) {
        value[p] = (uint8_t)(knob[p] > drone_env_spec[p].top ? drone_env_spec[p].top : knob[p]);
        if (!knob_still(mod[p]))                /* a cable onto it: what it adds */
            value[p] = (uint8_t)drone_bank_whole(drone_moved_q8(&drone_env_spec[p], value[p], knob_cabled_q8(mod[p], knob_now, drone_env_cable_reach[p])));
    }
}
static int32_t drone_env_sustain(const uint8_t *value)     /* the SUSTAIN's level, 0 .. DRONE_ENV_FULL */
{
    return value[DRONE_ENV_SUSTAIN] >= 100u ? DRONE_ENV_FULL : (int32_t)value[DRONE_ENV_SUSTAIN] * (DRONE_ENV_FULL / 100);
}
/* the curves' strongest way along a stage: (e^(6 x) - 1) / (e^6 - 1), 32768 all of it, at x = i / 32 */
static const uint16_t drone_env_exp_q15[33] = {
    0, 17, 37, 61, 91, 127, 169, 221, 283, 359, 450, 559, 691, 850, 1043, 1274, 1554, 1891, 2298, 2789, 3381, 4095, 4956, 5995, 7248, 8760, 10583, 12783, 15436, 18636,
    22496, 27152, 32768,
};
/* how far along a stage the level is, 0 .. 32768 of its way, at `x_q16` of its time (0 .. 65536), for its CURVE (0 .. 127) and its way (`rising`: up, to the top). LIN (64) is x. Above
 * it, EXP: the level an exponential of time, so the way is slow then fast up, fast then slow down; below it, LOG, the mirror. Between LIN and an end, that share of the strongest curve
 * (drone_env_exp_q15) and the rest of x: a sum of two ways that never go back, so it never goes back, and it is 0 at 0 and all of it at the stage's end. The screen draws with it */
static uint32_t drone_env_curve_q15(uint32_t curve, int rising, uint32_t x_q16)
{
    uint32_t share, convex, at, x = x_q16 >= 65536u ? 32768u : x_q16 >> 1, toward;
    curve = curve > 127u ? 127u : curve;
    if (curve == DRONE_ENV_LIN)
        return x;
    share = curve > DRONE_ENV_LIN ? (curve - DRONE_ENV_LIN) * 32768u / (127u - DRONE_ENV_LIN) : (DRONE_ENV_LIN - curve) * 32768u / DRONE_ENV_LIN;
    convex = (curve > DRONE_ENV_LIN) == (rising != 0);  /* slow, then fast: EXP up, LOG down */
    at = convex ? x_q16 : 65536u - (x_q16 > 65536u ? 65536u : x_q16);
    toward = at >= 65536u ? 32768u : drone_env_exp_q15[at >> 11] + (((uint32_t)(drone_env_exp_q15[(at >> 11) + 1u] - drone_env_exp_q15[at >> 11]) * (at & 2047u)) >> 11);
    toward = convex ? toward : 32768u - toward;
    return ((32768u - share) * x + share * toward) >> 15;
}
/* `way` of the level's change (-2^24 .. 2^24) times `part` / 32768, toward 0, in two products under 32 bits */
static int32_t drone_env_part(int32_t way, uint32_t part)
{
    uint32_t size = (uint32_t)(way < 0 ? -way : way), done = (size >> 15) * part + (((size & 32767u) * part) >> 15);
    return way < 0 ? -(int32_t)done : (int32_t)done;
}
/* a stage that goes from where the level is to `to` in `frames` (44 or more: drone_env_frames), by its CURVE: a straight line, a slope a frame (DRONE_ENV_LIN), or a curve, the level
 * worked out from where it is along (drone_env_curved). The divides: one at the stage's start */
static void drone_env_stage(drone_env_t *env, uint32_t stage, int32_t to, uint32_t frames, uint32_t curve)
{
    env->stage = (uint8_t)stage;
    env->left = frames;
    env->curve = (uint8_t)(curve > 127u ? 127u : curve);
    if (env->curve == DRONE_ENV_LIN) {
        env->slope = (to - env->level) / (int32_t)frames;
        return;
    }
    env->slope = 0;
    env->from = env->level;
    env->to = to;
    env->along = 0;
    env->along_step = 0xFFFFFFFFu / frames;
}
static void drone_env_curved(drone_env_t *env, uint32_t frames)     /* a curved stage `frames` on, `frames` within its frames left: its level */
{
    env->along += env->along_step * frames;     /* at most its whole stage: 2^32 - 1 */
    env->level = env->from + drone_env_part(env->to - env->from, drone_env_curve_q15(env->curve, env->to > env->from, env->along >> 16));
}
/* a trig: the ATTACK from where the level is, and a gate of `gate` frames (DRONE_ENV_HELD: until its LFO lets it go) */
static void drone_env_trig(drone_env_t *env, const uint8_t *value, uint32_t gate)
{
    drone_env_stage(env, DRONE_ENV_ATTACK_STAGE, DRONE_ENV_FULL, drone_env_frames[value[DRONE_ENV_ATTACK] & 127u], value[DRONE_ENV_ATTACK_CURVE]);
    env->gate_left = gate;
    env->since = 0;
    env->trigs++;
}
/* the stage after a stage that ends (its frames all gone), at its exact end */
static void drone_env_next(drone_env_t *env, const uint8_t *value)
{
    if (env->stage == DRONE_ENV_ATTACK_STAGE) {
        env->level = DRONE_ENV_FULL;
        if (env->gate_left)
            drone_env_stage(env, DRONE_ENV_DECAY_STAGE, drone_env_sustain(value), drone_env_frames[value[DRONE_ENV_DECAY] & 127u], value[DRONE_ENV_DECAY_CURVE]);
        else
            drone_env_stage(env, DRONE_ENV_RELEASE_STAGE, 0, drone_env_frames[value[DRONE_ENV_RELEASE] & 127u], value[DRONE_ENV_RELEASE_CURVE]);
    } else if (env->stage == DRONE_ENV_DECAY_STAGE) {
        env->level = drone_env_sustain(value);
        env->stage = DRONE_ENV_SUSTAIN_STAGE;
        env->slope = 0;
    } else if (env->stage == DRONE_ENV_RELEASE_STAGE) {
        env->level = 0;
        env->stage = DRONE_ENV_IDLE;
        env->slope = 0;
    }
}
/* the envelope `frames` frames on: a stage that ends in them goes on into the next with the frames left. The gate runs from the trig in every stage (one an LFO holds does not run);
 * it lets go in the DECAY or the SUSTAIN, or at the ATTACK's end when it is over by then. The SUSTAIN follows its knob */
static void drone_env_advance(drone_env_t *env, const uint8_t *value, uint32_t frames)
{
    env->since = env->since + frames < env->since ? 0xFFFFFFFFu : env->since + frames;
    while (frames && env->stage != DRONE_ENV_IDLE) {
        int gated = env->stage == DRONE_ENV_DECAY_STAGE || env->stage == DRONE_ENV_SUSTAIN_STAGE;
        uint32_t n = frames;
        if (env->stage == DRONE_ENV_SUSTAIN_STAGE)
            env->level = drone_env_sustain(value);
        else if (env->left < n)
            n = env->left;
        if (gated && env->gate_left < n)
            n = env->gate_left;
        if (env->curve == DRONE_ENV_LIN || env->stage == DRONE_ENV_SUSTAIN_STAGE)
            env->level += env->slope * (int32_t)n;      /* a slope of DRONE_ENV_FULL / 44 at most, times 256 frames: under 2^31 */
        else
            drone_env_curved(env, n);
        if (env->gate_left != DRONE_ENV_HELD)
            env->gate_left -= env->gate_left < n ? env->gate_left : n;
        env->left -= env->stage == DRONE_ENV_SUSTAIN_STAGE ? 0u : n;
        frames -= n;
        if (gated && !env->gate_left)           /* let go */
            drone_env_stage(env, DRONE_ENV_RELEASE_STAGE, 0, drone_env_frames[value[DRONE_ENV_RELEASE] & 127u], value[DRONE_ENV_RELEASE_CURVE]);
        else if (!env->left)
            drone_env_next(env, value);
    }
}
/* frames `from` to `to` of the call, with a trig at frame `at` when it is in them (DRONE_ENV_NO_TRIG: none) and a gate of `gate` frames; `gate` DRONE_ENV_LET_GO: no trig, the gate
 * lets go at that frame */
static void drone_env_span(drone_env_t *env, const uint8_t *value, uint32_t from, uint32_t to, uint32_t at, uint32_t gate)
{
    if (at >= from && at < to) {
        drone_env_advance(env, value, at - from);
        if (gate == DRONE_ENV_LET_GO)
            env->gate_left = 0;
        else
            drone_env_trig(env, value, gate);
        from = at;
    }
    drone_env_advance(env, value, to - from);
}
/* what trigs envelope `env` in this call, from its TRIGGER (drone_bank_t's sequencers' hits and LFOs, which have run): the frame (*at, DRONE_ENV_NO_TRIG: none) and the gate (*gate: a
 * trig's frames, DRONE_ENV_HELD, or DRONE_ENV_LET_GO). A gate that an LFO held lets go at once when its TRIGGER is no LFO, or its GATE is TRIG, now */
static void drone_env_event(const drone_bank_t *bank, drone_env_t *env, const uint8_t *value, uint32_t frames, uint32_t *at, uint32_t *gate)
{
    uint32_t source = value[DRONE_ENV_TRIGGER], open = value[DRONE_ENV_GATE] == DRONE_GATE_OPEN, lfo = source >= DRONE_TRIG_LFO && source < DRONE_TRIG_SEQ;
    *at = DRONE_ENV_NO_TRIG;
    *gate = 0;
    if (env->gate_left == DRONE_ENV_HELD && !(lfo && open))
        env->gate_left = 0;
    if (source >= DRONE_TRIG_SEQ) {
        *at = drone_trig_hit(bank, source, gate);
        *gate = open ? *gate : 0u;
    } else if (lfo) {
        const drone_bank_lfo_t *from = &bank->lfo[source - DRONE_TRIG_LFO];
        uint32_t cross = drone_trig_cross(from->was, from->out, drone_trig_thresh(value[DRONE_ENV_THRESH]), value[DRONE_ENV_SLOPE], &env->crossed, frames, at);
        *gate = cross == DRONE_CROSS_ON ? (open ? DRONE_ENV_HELD : 0u) : DRONE_ENV_LET_GO;
        *at = cross == DRONE_CROSS_NONE ? DRONE_ENV_NO_TRIG : *at;
    }
}
static void drone_env_show(drone_env_view_t *view, uint32_t e, const drone_env_t *env, const uint8_t *value)     /* envelope e into the main loop's picture */
{
    uint32_t p;
    for (p = 0; p < DRONE_ENV_NPARAM; p++)
        view->value[e][p] = value[p];
    view->level[e] = (int16_t)(env->level >> 9 > 32767 ? 32767 : env->level >> 9);
    view->stage[e] = env->stage;
    view->since[e] = env->since;
    if (env->gate_left && env->stage != DRONE_ENV_IDLE && env->stage != DRONE_ENV_RELEASE_STAGE)
        view->gate_open |= 1u << e;
    else
        view->gate_open &= ~(1u << e);
}
/* The envelopes for this call, after the sequencers and the bank (`knob_now` the sources' outputs for the cables: this call's of the bank, and the envelopes' levels of the call before,
 * as they are before this call moves them: an envelope onto its own knob, or onto another's, takes that level, never one that this loop has moved). Each one's TRIGGER trigs it, at its
 * frame (drone_env_event). Bit e of `used`: a voice that sounds takes envelope e: it goes on a piece at a time, and drone_t's `env_at` has its level at each piece's end; one that no
 * voice takes goes on the whole call at once (its level at the call's end is the same). Divides: only at a crossing and at a stage's start */
static void drone_env_run(drone_t *d, const drone_controls_t *c, const int32_t *knob_now, uint32_t used, uint32_t frames)
{
    drone_bank_t *bank = &d->bank;
    uint32_t e, p;
    for (e = 0; e < DRONE_ENVS; e++) {
        drone_env_t *env = &bank->env[e];
        uint8_t value[DRONE_ENV_NPARAM];
        uint32_t at, gate;
        drone_env_values(value, c->env[e], c->env_mod[e], knob_now);
        drone_env_event(bank, env, value, frames, &at, &gate);
        if (used >> e & 1u) {
            d->env_at[e][0] = env->level >> 9;
            for (p = 0; p * DRONE_ENV_PIECE < frames; p++) {
                drone_env_span(env, value, p * DRONE_ENV_PIECE, frames - p * DRONE_ENV_PIECE < DRONE_ENV_PIECE ? frames : (p + 1u) * DRONE_ENV_PIECE, at, gate);
                d->env_at[e][p + 1u] = env->level >> 9;
            }
        } else {
            drone_env_span(env, value, 0, frames, at, gate);
        }
        if (bank->env_view.wanted)
            drone_env_show(&bank->env_view, e, env, value);
    }
    bank->env_view.wanted = 0;
}
/* the envelopes a VCA's cables take (`mod`, its three), a bit each: a cable from an envelope with an amount */
static uint32_t drone_vca_envs(const knob_mod_t mod[KNOB_MODS])
{
    uint32_t n, envs = 0;
    for (n = 0; n < KNOB_MODS; n++)
        if (mod[n].from >= KNOB_FROM_ENV && mod[n].from < KNOB_FROM_END && mod[n].amount)
            envs |= 1u << (mod[n].from - KNOB_FROM_ENV);
    return envs;
}
/* the envelopes a voice that sounds takes in this call, a bit each: with an amount now, or one that glides out (drone_vca) */
static uint32_t drone_envs_used(const drone_t *d, const drone_controls_t *c)
{
    uint32_t n, used = 0;
    for (n = 0; n < DRONE_VOICES; n++) {
        if (!c->voice[n].on && !d->voice[n].level_q16)
            continue;
        used |= d->voice[n].vca_envs | drone_vca_envs(c->voice[n].vca_mod);
    }
    return used;
}
/* the main loop asks for a picture of the envelopes: the next call fills drone_env_view_t */
static void drone_env_ask(drone_env_view_t *view)
{
    view->wanted = 1;
}
/* and of the SEQs: the next call fills drone_seqs_view_t */
static void drone_seqs_ask(drone_seqs_view_t *view)
{
    view->wanted = 1;
}

/* ---- the VCA (see DRONE_VCA_TOP) ---- */
static inline int32_t drone_vca_amount(int32_t amount)  /* an amount, -100 .. 100, as a part of all in 1/32768 */
{
    return drone_limited(amount, DRONE_AMOUNT_TOP) * 5243 / 16;
}
/* A voice's VCA in this call: 0 when it is all of it (100 %) at every point of the call, so the voice's samples are as with no VCA, to the bit; else its gain at each frame in
 * its side's vca_gain, 32768 all. Its level with its cables from the bank's LFOs (`knob_now`, this call's outputs) and each envelope's amount glide over the call from where they were (a knob
 * or an amount that jumps makes no click); the envelopes are each at their level at the call's start and at each piece's end (drone_env_run). The sum is held within 0 .. 100 % at each of those
 * points, and the gain goes from point to point in a straight line. The divides: one a call, and one a piece for a piece shorter than DRONE_ENV_PIECE */
static const int32_t *drone_vca(const drone_t *d, drone_side_t *side, drone_voice_t *v, const drone_voice_controls_t *c, const int32_t *knob_now, uint32_t frames)
{
    int32_t base, from, point[DRONE_ENV_POINTS], amount_from[DRONE_ENVS], amount_to[DRONE_ENVS], part;
    uint8_t taken[DRONE_ENVS];
    uint32_t e, l, p, k, pieces = (frames + DRONE_ENV_PIECE - 1u) / DRONE_ENV_PIECE, envs = 0, wanted = drone_vca_envs(c->vca_mod), gliding = v->moving ? v->vca_envs : 0u;
    int lfos = 0, unity = 1;
    for (l = 0; l < KNOB_MODS; l++)
        lfos |= c->vca_mod[l].from >= KNOB_FROM_LFO && c->vca_mod[l].from < KNOB_FROM_ENV && c->vca_mod[l].amount;
    v->vca_envs = (uint16_t)wanted;
    if (!c->vca_less && !lfos && !wanted && !gliding && (!v->moving || v->vca_base == 32768)) {     /* none, and all of it at the last call's end: as with no VCA. Else it glides back to all first */
        v->vca_base = 32768;
        return 0;
    }
    base = ((int32_t)(DRONE_VCA_TOP - (c->vca_less < DRONE_VCA_TOP ? c->vca_less : DRONE_VCA_TOP)) * 5243) >> 4;      /* 100 % is 32768 */
    for (l = 0; lfos && l < KNOB_MODS; l++)
        if (c->vca_mod[l].from >= KNOB_FROM_LFO && c->vca_mod[l].from < KNOB_FROM_ENV && c->vca_mod[l].amount)
            base += (knob_now[c->vca_mod[l].from] * drone_vca_amount(c->vca_mod[l].amount)) >> 15;
    base = drone_limited(base, 65536);          /* twice all at most each way: (base - from) * 256 stays under 2^31 */
    from = v->moving ? v->vca_base : base;
    v->vca_base = base;
    for (e = 0; e < DRONE_ENVS; e++)            /* each envelope it takes now or took in the last call, its amount on its way */
        if ((wanted | gliding) >> e & 1u) {
            taken[envs] = (uint8_t)e;
            amount_to[envs] = drone_vca_amount(knob_mod_amount(c->vca_mod, KNOB_FROM_ENV + e));
            amount_from[envs] = gliding >> e & 1u ? v->vca_env_was[e] : v->moving ? 0 : amount_to[envs];        /* new: from 0, or as it is from rest */
            v->vca_env_was[e] = amount_to[envs++];
        }
    part = (int32_t)(65536u / pieces);         /* a piece, in 1/65536 of the call */
    for (p = 0; p <= pieces; p++) {
        int32_t way = p == pieces ? 256 : (int32_t)p * part >> 8, g = from + (((base - from) * way) >> 8);       /* 0 .. 256 of the way */
        for (k = 0; k < envs; k++)
            g += (d->env_at[taken[k]][p] * (amount_from[k] + (((amount_to[k] - amount_from[k]) * way) >> 8))) >> 15;
        point[p] = g < 0 ? 0 : g > 32768 ? 32768 : g;
        unity &= point[p] == 32768;
    }
    if (unity)
        return 0;
    for (p = 0; p < pieces; p++) {              /* each frame, from point to point: the piece's last frame is at its point */
        uint32_t at = p * DRONE_ENV_PIECE, length = frames - at < DRONE_ENV_PIECE ? frames - at : DRONE_ENV_PIECE, i;
        int32_t now = point[p] * 1024, step = length == DRONE_ENV_PIECE ? (point[p + 1u] - point[p]) * 32 : (point[p + 1u] - point[p]) * 1024 / (int32_t)length;
        for (i = 0; i < length; i++)
            side->vca_gain[at + i] = (now += step) >> 10;
    }
    return side->vca_gain;
}

/* what the bank adds to each value of a voice's blocks, in 1/256 of the value's step: its pitch onto every
 * oscillator, its routes onto their values; [DRONE_SLOTS][0] onto the feedback cable's level */
static void drone_bank_voice(const drone_voice_controls_t *controls, const int32_t *knob_now,
                             int32_t banked_q8[DRONE_SLOTS + 1u][DRONE_BLOCK_NPARAM])
{
    int32_t pitch_q8 = drone_banked_q8(controls, knob_now, DRONE_BANKED_PITCH, drone_banked_reach[DRONE_BANKED_PITCH]);
    uint32_t s, p, r;
    for (s = 0; s <= DRONE_SLOTS; s++)
        for (p = 0; p < DRONE_BLOCK_NPARAM; p++)
            banked_q8[s][p] = s < DRONE_SLOTS && p == DRONE_VCO_PITCH && controls->block[s].type == DRONE_BLOCK_VCO ? pitch_q8 : 0;
    for (r = 0; r < DRONE_BANK_ROUTES; r++) {
        const drone_bank_route_t *route = &controls->bank_route[r];
        if (route->reach && route->block <= DRONE_SLOTS && route->param < DRONE_BLOCK_NPARAM)
            banked_q8[route->block][route->block == DRONE_SLOTS ? 0u : route->param] +=
                drone_banked_q8(controls, knob_now, DRONE_BANKED_ROUTE + r, drone_limited(route->reach, DRONE_BANK_ROUTE_REACH));
    }
}

/* the string's seven values (DRONE_STRING_...) in 1/256 of a step: where the voice's knobs put them, with what the bank adds,
 * which is kept between the voice's limits for each */
static void drone_string_values(const drone_voice_controls_t *controls, const int32_t *knob_now, int32_t *value_q8)
{
    uint32_t k;
    for (k = 0; k < DRONE_STRING_NCTL; k++)
        value_q8[k] = drone_moved_q8(&drone_string_spec[k], controls->string[k],
                                     drone_banked_q8(controls, knob_now, DRONE_BANKED_STRING + k, drone_banked_reach[DRONE_BANKED_STRING + k]));
}

/* the string's own loop's five values (DRONE_LOOP_...) in 1/256 of a step: where the voice's controls put them, and what the bank adds (DRONE_BANKED_LOOP), within each knob's ends */
static void drone_loop_values(const drone_voice_controls_t *controls, const int32_t *knob_now, int32_t *loop_q8)
{
    uint32_t k;
    for (k = 0; k < DRONE_LOOP_NCTL; k++)
        loop_q8[k] = drone_moved_q8(&drone_loop_spec[k], controls->loop[k],
                                    drone_banked_q8(controls, knob_now, DRONE_BANKED_LOOP + k, drone_banked_reach[DRONE_BANKED_LOOP + k]));
}

/* the source's four values (RUNGLER's, METAL's or FORMULA's) in 1/256 of a step: where the voice's controls put them, and what the bank adds (DRONE_BANKED_SOURCE), within each knob's ends */
static void drone_source_values(const drone_voice_controls_t *controls, const int32_t *knob_now, int32_t *source_q8)
{
    uint32_t k;
    for (k = 0; k < DRONE_SOURCE_NCTL; k++)
        source_q8[k] = drone_moved_q8(&drone_source_spec[k], controls->source[k],
                                      drone_banked_q8(controls, knob_now, DRONE_BANKED_SOURCE + k, drone_banked_reach[DRONE_BANKED_SOURCE + k]));
}

/* FORMULA's clock: 64 steps of its counter t a cycle of the VCO's pitch (a note of 125 Hz: 8000 a second), held at the most formula.h takes, a step each frame */
static uint32_t drone_formula_clock(uint32_t step)
{
    return step > 0xFFFFFFFFu >> 6 ? 0xFFFFFFFFu : step << 6;
}

/* `frames` of the voice's source of the wave `wave` (DRONE_RUNGLER ..) into its side's source_wave, at the phase step `step`, with its four values 0 .. 127 */
static void drone_source_render(drone_voice_t *v, uint32_t wave, uint32_t step, const uint8_t *value, drone_side_t *side, uint32_t frames)
{
    if (wave == DRONE_RUNGLER)
        rungler_render(&v->rungler, step, value, side->source_wave, frames);
    else if (wave == DRONE_METAL)
        metal_render(&v->metal, side->metal_call, step, value, side->source_wave, frames);
    else
        formula_render(&v->formula, drone_formula_clock(step), value, side->source_wave, frames);
}

/* the voice's four source values, 0 .. 127 (drone_source_values, to the nearest step: the engines take whole steps), for a source or for a modulator's three depths
 * (DRONE_MOD_PHASE ..); with neither in the chain, 0: they are worked out only when something takes them */
static void drone_voice_sources(const drone_voice_controls_t *controls, const int32_t *knob_now, uint8_t *source)
{
    int32_t source_q8[DRONE_SOURCE_NCTL];
    uint32_t k;
    for (k = 0; k < DRONE_NSOURCE && drone_source_slot(controls->block, DRONE_RUNGLER + k) == DRONE_SLOTS; k++)
        ;
    if (k == DRONE_NSOURCE && drone_source_slot(controls->block, DRONE_MOD) == DRONE_SLOTS) {
        for (k = 0; k < DRONE_SOURCE_NCTL; k++)
            source[k] = 0;
        return;
    }
    drone_source_values(controls, knob_now, source_q8);
    for (k = 0; k < DRONE_SOURCE_NCTL; k++)
        source[k] = (uint8_t)drone_bank_whole(source_q8[k]);
}

static int drone_fb_on(const drone_voice_controls_t *c)     /* the feedback cable has a level, or an LFO or the bank that gives it one */
{
    uint32_t l, r, on = c->fb[DRONE_FB_LEVEL];
    for (l = 0; l < DRONE_LFOS; l++)
        on |= (uint32_t)(c->fb_amount[l] != 0);
    for (r = 0; r < DRONE_BANK_ROUTES; r++)
        on |= (uint32_t)(c->bank_route[r].block == DRONE_SLOTS && c->bank_route[r].reach && !knob_still(c->banked_mod[DRONE_BANKED_ROUTE + r]));
    return on != 0;
}

/* ---- the wave folder ----
 * The wave goes up to 8.9 times higher (16 steps are once more), and what goes over a full sample (about the top of the two saws after the filter, so that it folds from the first steps at the same level) is folded back, as often as it needs. The first
 * 8 steps mix it in, so that it comes in with no jump */
#define DRONE_FOLD_TOP 32768
static inline int32_t drone_folded(int32_t sample, int32_t amount)     /* a sample through the folder at `amount`, 1/256 of a step (a voice's, and a howl's) */
{
    int32_t in = amount < 2048 ? amount : 2048;
    int32_t x = drone_limited(sample, 1 << 18);         /* 18 bits times 12 */
    int32_t at = (((x * (256 + (amount >> 4))) >> 8) + DRONE_FOLD_TOP) & (4 * DRONE_FOLD_TOP - 1);
    int32_t folded = at < 2 * DRONE_FOLD_TOP ? at - DRONE_FOLD_TOP : 3 * DRONE_FOLD_TOP - at;
    return x + (((folded - x) * in) >> 11);
}
static void drone_fold(drone_voice_t *v, uint32_t fold, int32_t *wave, uint32_t frames)
{
    uint32_t i;
    drone_glide_to(&v->fold, (int32_t)(fold & 127u) * 256, frames, !v->moving);
    if (!(fold & 127u) && !(v->fold.now >> 15))
        return;
    for (i = 0; i < frames; i++)
        wave[i] = drone_folded(wave[i], DRONE_GLIDE(v->fold));
}

/* the HOWL's low-pass (drone_howl_frame): two poles with a resonance, a state-variable filter run two times a frame. `sound` and the two states are 16 times a sample; `g` its coefficient
 * (drone_howl_g_q8) and `damp` its resonance's (drone_howl_damp), 1/16384. What it gives is its low state */
static inline int32_t drone_two_pole(int32_t *low, int32_t *band, int32_t sound, int32_t g, int32_t damp)
{
    uint32_t twice;
    for (twice = 0; twice < 2u; twice++) {      /* states of 100 full samples at most, under drone_times_q14's 2^28 */
        *low += drone_times_q14(*band, g);
        *band += drone_times_q14(sound - *low - drone_times_q14(*band, damp), g);
    }
    return *low;
}
/* that low-pass's damping for a RESONANCE in 1/256 of a step (0 .. 127 * 256), 1/16384: 1.414 (no peak) .. 0.05 */
static int32_t drone_howl_damp(int32_t resonance_q8)
{
    return 23170 - ((176 * resonance_q8) >> 8);
}
/* what the feedback cable gives back over a piece, added into `wave` before the cable's second block: the ring as it was `time` ago (drone_fb_back_t: read between two frames, the time on its way
 * to its place), through its filter when it has one (drone_filter, as a voice's filter block, on the piece; held to a full sample after it), by the level's glide (under 0 upside down: a flip
 * glides through 0). The time still on a whole frame and FILTER OFF: the plain read of before the cable's knobs, to the bit, and nothing more a frame. A piece is DRONE_FB_PIECE frames at most */
static void drone_fb_back(drone_voice_t *v, int32_t *wave, uint32_t frames)
{
    drone_fb_back_t *b = &v->fb_back;
    int32_t back[DRONE_FB_PIECE];
    uint32_t i;
    if (!b->cut && b->time == b->time_to && !(b->time & 0xFFFF)) {
        uint32_t from = v->fb_at + DRONE_FB_RING - ((uint32_t)b->time >> 16);
        for (i = 0; i < frames; i++)            /* 127 * 256 of 16384: twice */
            wave[i] += (v->fb[(from + i) % DRONE_FB_RING] * DRONE_GLIDE(v->fb_level)) >> 14;
        return;
    }
    for (i = 0; i < frames && i < DRONE_FB_PIECE; i++) {
        int32_t gap = b->time_to - b->time;
        b->time += gap / 512 ? gap / 512 : gap;     /* the last 1/128 frame at once: it lands on its place */
        back[i] = drone_string_read(v->fb, DRONE_FB_RING, (v->fb_at + i) % DRONE_FB_RING, (uint32_t)b->time);
    }
    if (b->cut) {                               /* its filter's states from where they are: a block's (drone_chain_piece), its kind the one of this call */
        drone_filter(&b->filter, b->cut - DRONE_FB_FILTER_OF(0u), b->cutoff_q8, b->resonance_q8, back, i, !b->filter.moving);
        b->filter.moving = 1;
    }
    for (i = 0; i < frames && i < DRONE_FB_PIECE; i++)      /* held to a full sample: a full sample times 32512 (LEVEL 127), either way, is under 2^31 */
        wave[i] += (drone_limited(back[i], 32767) * DRONE_GLIDE(v->fb_level)) >> 14;
}

/* a patch over a piece of sound: each block in its turn, the sound starting silent. A block that is new in its place
 * starts from rest. `values`: each block's values, in 1/256 of a step, with the filters' cutoffs moved by the disruptors, and
 * [DRONE_SLOTS][0] the feedback cable's level (drone_chain). With the feedback on (`fb_on`), the piece is not longer than the cable's
 * time: before the cable's second block it gets what was after the first one that time ago. A STRING oscillator plays `string` when it has it (its `slot`);
 * with no string (0: not the string's voice) it lets the sound through. `noise`: the voice's own, for its PD wave's modulator, or 0. The rest is drone_chain's */
static void drone_chain_piece(drone_voice_t *v, drone_string_t *string, const drone_voice_controls_t *controls, int32_t (*values)[DRONE_BLOCK_NPARAM], uint32_t fb_on,
                              int32_t *wave, uint32_t frames, const int16_t *bend, int32_t bend_depth,
                              const int32_t *string_q8, const int32_t *loop_q8, const uint8_t *source, drone_side_t *side, const int16_t *noise)
{
    const drone_block_controls_t *blocks = controls->block;
    uint32_t s, i;
    uint32_t fb_from = controls->fb[DRONE_FB_FROM] < DRONE_SLOTS ? controls->fb[DRONE_FB_FROM] : DRONE_SLOTS - 1u;
    uint32_t fb_to = controls->fb[DRONE_FB_TO] < DRONE_SLOTS ? controls->fb[DRONE_FB_TO] : DRONE_SLOTS - 1u;
    if (fb_on)
        drone_glide_to(&v->fb_level, values[DRONE_SLOTS][0], frames, !v->moving);
    for (s = 0; s < DRONE_SLOTS; s++) {
        drone_mod_t mod;
        drone_block_t *b = &v->block[s];
        const int32_t *value_q8 = values[s];
        uint32_t type = blocks[s].type < DRONE_NBLOCK ? blocks[s].type : DRONE_BLOCK_NONE;
        uint32_t kind = blocks[s].kind <= drone_block_kind_spec[type].top ? blocks[s].kind : 0u;
        int at_once, kind_changed = b->kind != kind;
        if (fb_on && s == fb_to)
            drone_fb_back(v, wave, frames);
        if (b->type != type || (type == DRONE_BLOCK_VCF && b->kind != kind))
            drone_block_rest(b);
        b->type = (uint8_t)type;
        b->kind = (uint8_t)kind;
        at_once = !b->moving;
        if (type == DRONE_BLOCK_VCO) {
            uint32_t step = drone_vco_step(blocks, values, s, controls->mod_sync);    /* a modulator's: as the PD wave before it plays it */
            if (at_once)
                b->phase_step = step;
            if (kind == DRONE_STRING) {         /* a second one lets the sound through, and one on a voice with no string */
                if (string && s == string->slot)
                    drone_string(string, step, wave, frames, bend, bend_depth, string_q8, loop_q8);
                b->phase_step = step;           /* so that a wave after it starts at the pitch */
            } else if (drone_wave_is_source(kind)) {    /* a source: added as an oscillator's wave; a second one of the same lets the sound through */
                if (s == v->source_slot[kind - DRONE_RUNGLER]) {
                    drone_source_render(v, kind, step, source, side, frames);
                    for (i = 0; i < frames; i++)
                        wave[i] += side->source_wave[i];
                }
                b->phase_step = step;
            } else {
                mod = drone_mod_of(v, blocks, values, s, source, controls->mod_sync);
                mod.noise = noise, mod.noise_depth = controls->noise_to, mod.back = controls->pd_back;
                drone_vco_wave(b, kind, step, value_q8[DRONE_VCO_PD], at_once || kind_changed, mod, wave, frames, bend, bend_depth);
            }
        } else if (type == DRONE_BLOCK_VCF) {
            drone_filter(b, kind, value_q8[DRONE_VCF_CUTOFF], value_q8[DRONE_VCF_RESONANCE], wave, frames, at_once);
        } else if (type == DRONE_BLOCK_VCA) {
            drone_fold(v, controls->fold, wave, frames);
            drone_glide_to(&b->level, value_q8[DRONE_VCA_LEVEL], frames, at_once);
            for (i = 0; i < frames; i++)        /* 127 * 256 is nearly all; 12 bits of it, so that 6 full samples fit */
                wave[i] = (wave[i] * (DRONE_GLIDE(b->level) >> 3)) >> 12;
        }                               /* an FX block lets the sound through */
        b->moving = type != DRONE_BLOCK_NONE;
        if (fb_on && s == fb_from)              /* bent softly to a full sample, so a loop does not grow */
            for (i = 0; i < frames; i++)
                v->fb[(v->fb_at + i) % DRONE_FB_RING] = (int16_t)drone_soft(wave[i]);
    }
    v->fb_at = (uint16_t)((v->fb_at + frames) % DRONE_FB_RING);
}

/* a voice's own noise in this call, into `out`: as the disruptor's into its sound (`wave`), and to its PD wave's modulator (`noise_now`), by `noise_to`. With neither up it does not run */
static void drone_own_noise(drone_voice_t *v, const drone_voice_controls_t *controls, int16_t *out, int32_t *wave, uint32_t frames)
{
    int32_t into_sound = controls->noise & 127;
    int to_modulator = (controls->noise_to & 127) != 0;
    uint32_t i;
    v->noise_now = to_modulator || v->noise_to_was ? out : 0;
    v->noise_to_was = (uint8_t)to_modulator;
    if (!into_sound && !v->noise_now)
        return;
    drone_noise(&v->noise, controls->noise_own, out, frames);
    for (i = 0; i < frames && into_sound; i++)
        wave[i] += (out[i] * into_sound) >> 7;
}
/* a patch over `frames` of sound, a piece at a time (drone_chain_piece): with the feedback on, pieces no longer than the cable's time.
 * Its values are worked out once, as they are the same for every piece.
 * `cutoff_q8`: what the disruptors add to every filter's cutoff, in 1/256 of a step.
 * `bend`: 0, or a disruptor's sound (or several, in one), which bends the oscillators' pitch by `bend_depth`.
 * `string`: 0, or the voice's string (drone_voice_string): a voice with none has no string to rest and takes no voice, at no cost.
 * `taken`: 0, or the sound of the voice that its string's loop takes (drone_loop_take): it pushes the string, from before the chain's first block.
 * `banked_q8`: what the bank adds to each block's values and to the feedback's level (drone_bank_voice).
 * `string_q8`: the string's nine values, in 1/256 of a step (drone_string_values); `loop_q8`: its own loop's five (drone_loop_values).
 * `source`: its source's four values, 0 .. 127 (drone_source_values, to the nearest step); `side`: the room of the side that renders it, for a source's sound.
 * With six oscillators and the feedback the sum is 8 full samples: every product here has room for that */
static void drone_chain(drone_voice_t *v, drone_string_t *string, const drone_voice_controls_t *controls, const int32_t *lfo_now, int32_t *wave, uint32_t frames,
                        int32_t cutoff_q8,
                        const int16_t *bend, int32_t bend_depth, const int16_t *taken, int32_t (*banked_q8)[DRONE_BLOCK_NPARAM], const int32_t *string_q8,
                        const int32_t *loop_q8, const uint8_t *source, drone_side_t *side)
{
    const drone_block_controls_t *blocks = controls->block;
    int32_t values[DRONE_SLOTS + 1u][DRONE_BLOCK_NPARAM];
    /* the cable's shortest time in this call, whole frames (drone_fb_values: its time goes from where it is to its place): what a piece reads is all from before it */
    int32_t time_least = v->fb_back.time < v->fb_back.time_to ? v->fb_back.time : v->fb_back.time_to, level_from = v->fb_level.now >> 15, level_to;
    uint32_t s, p, at, fb_on = v->fb_back.on, time = (uint32_t)time_least >> 16;
    uint32_t piece = !fb_on ? frames : time < DRONE_FB_PIECE ? time : DRONE_FB_PIECE;
    if (string) {
        uint32_t string_slot = drone_string_slot(blocks);
        if (string->slot != string_slot)                /* a string that is new, or moved along the chain: from rest */
            drone_string_rest(string, string_slot);
        if (taken)                                      /* after the rest: it starts from a clear loop */
            drone_loop_take(&string->loop, taken, loop_q8, wave, frames);
    }
    for (s = 0; s < DRONE_NSOURCE; s++)                 /* and each source */
        if (v->source_slot[s] != drone_source_slot(blocks, DRONE_RUNGLER + s))
            drone_source_rest(v, s, drone_source_slot(blocks, DRONE_RUNGLER + s));
    for (s = 0; s < DRONE_SLOTS; s++) {                 /* each value where its knob and its cables put it */
        uint32_t type = blocks[s].type < DRONE_NBLOCK ? blocks[s].type : DRONE_BLOCK_NONE;
        const param_spec_t *spec = drone_block_spec[type];
        for (p = 0; p < DRONE_BLOCK_NPARAM; p++)
            values[s][p] = drone_moved_q8(&spec[p], blocks[s].param[p], drone_cabled_q8(lfo_now, blocks[s].amount[p], drone_block_reach[type][p])
                                                                        + banked_q8[s][p]);
        if (type == DRONE_BLOCK_VCF)
            values[s][DRONE_VCF_CUTOFF] = drone_moved_q8(&spec[DRONE_VCF_CUTOFF], 0, values[s][DRONE_VCF_CUTOFF] + cutoff_q8);
    }
    values[DRONE_SLOTS][0] = drone_moved_q8(&drone_fb_spec[DRONE_FB_LEVEL], controls->fb[DRONE_FB_LEVEL],
                                            drone_cabled_q8(lfo_now, controls->fb_amount, 127) + banked_q8[DRONE_SLOTS][0]);
    if (v->fb_back.invert)                      /* upside down: the level's glide goes through 0 to it */
        values[DRONE_SLOTS][0] = -values[DRONE_SLOTS][0];
    level_to = values[DRONE_SLOTS][0];
    for (at = 0; at < frames; at += piece) {
        uint32_t size = frames - at < piece ? frames - at : piece;
        if (v->fb_back.flip)                    /* a flip: each piece's level on the straight way from where it was to its place at the call's end, as the howl's (two levels, 65024 at most, times 256) */
            values[DRONE_SLOTS][0] = level_from + (level_to - level_from) * (int32_t)(at + size) / (int32_t)frames;
        drone_chain_piece(v, string, controls, values, fb_on, wave + at, size, bend ? bend + at : 0, bend_depth,
                          string_q8, loop_q8, source, side, v->noise_now ? v->noise_now + at : 0);
    }
}

/* what the FADE (0 .. 127) moves a fade by each frame, of DRONE_LEVEL_TOP: 6 s .. 5 ms for the whole fade */
static uint32_t drone_fade_step(uint32_t fade)
{
    uint32_t slow = 127u - (fade & 127u);
    return 8000u + slow * slow * slow * 5u;
}
/* a GAIN's part over 0 dB (`level_q8` above DRONE_FADER_UNITY), as a gain in 1/4096: 0.39 dB a place, as under it (50 dB / 127 is 268 / 256 of 1/4096 octave for 1/256 of
 * a place). 4096 up to 0 dB, 65152 at DRONE_FADER_TOP: a full sample times it stays under 2^31, and so does its glide */
static int32_t drone_boost_q12(int32_t level_q8)
{
    int32_t over = level_q8 - (int32_t)DRONE_FADER_UNITY * 256;
    return over > 0 ? drone_exp_q12((12 << 12) + ((over * 268) >> 8)) : 4096;
}
/* a sample by a boost of more than 1, bent softly to a full sample (drone_soft). At a gain of 1 that would not be the sound at 0 dB (a full sample
 * is 1.4 dB down in it), so the bent sound comes in little by little, all of it from a gain of 1 1/8 (1 dB, 3 places): a full sample is never above one on the way */
static inline int32_t drone_boosted(int32_t sample, int32_t boost_q12)
{
    int32_t loud = (sample * boost_q12) >> 12, bent = drone_soft(loud);
    return boost_q12 < 4096 + 512 ? loud + (((bent - loud) * (boost_q12 - 4096)) >> 9) : bent;
}
/* the end of a voice and of the kick, after its own fade: `sample` (a full sample at most) into the mix by the level (a
 * fader's place with `level_log`: above DRONE_FADER_UNITY a boost, before the level and the pan), at the side its pan says (-64 .. 64), and into the delay and the reverb by its two sends, from
 * before the level and the boost or after them (`post`; all in 1/256 of a step); `muted`, the three fade to nothing by `fade_step` a frame (drone_fade_step),
 * and back. From rest (`from_rest`) there is nothing to fade or glide: the mute and the values are as they are set */
static int32_t drone_ducked(int32_t gain, int32_t duck_q8);
static int32_t drone_level_gain(int32_t level_q8, int level_log)       /* a level's gain, 127 * 256 at 0 dB; what a GAIN has over 0 dB is its boost (drone_boost_q12) */
{
    int32_t top_q8 = (int32_t)DRONE_FADER_UNITY * 256;
    return level_log ? drone_between(drone_fader_q8, level_q8 < top_q8 ? level_q8 : top_q8) : level_q8;
}
static void drone_out_glides(drone_out_t *o, int32_t level_q8, int level_log, int32_t send_q8, int32_t send_reverb_q8, int32_t pan, int muted,
                             int from_rest, int32_t duck_q8, int post, uint32_t frames)
{
    int32_t level = drone_level_gain(level_q8, level_log);
    pan = drone_limited(pan, 64);
    if (from_rest)
        o->heard_q16 = muted ? 0 : DRONE_LEVEL_TOP;
    /* a duck (0: none) pulls the level down, and the sends with it when they come from before the level: from after it they take the ducked level */
    drone_glide_to(&o->level, drone_ducked(level, duck_q8), frames, from_rest);
    drone_glide_to(&o->boost, drone_boost_q12(level_q8), frames, from_rest);        /* a linear level has none: it stops at 127 */
    drone_glide_to(&o->send, post ? send_q8 : drone_ducked(send_q8, duck_q8), frames, from_rest);
    drone_glide_to(&o->send_reverb, post ? send_reverb_q8 : drone_ducked(send_reverb_q8, duck_q8), frames, from_rest);
    /* in the centre both sides have all of it; to one side, the other side goes down to nothing */
    drone_glide_to(&o->left, pan <= 0 ? 32768 : (64 - pan) * 512, frames, from_rest);
    drone_glide_to(&o->right, pan >= 0 ? 32768 : (64 + pan) * 512, frames, from_rest);
}
static void drone_out(drone_side_t *side, drone_out_t *o, const int32_t *sample, int32_t level_q8, int level_log, int32_t send_q8, int32_t send_reverb_q8,
                      int32_t pan, int muted, int post, uint32_t fade_step, int from_rest, int32_t duck_q8, const int32_t *vca, uint32_t frames)
{
    drone_out_t g;                              /* its glides and fade in a copy: the stores to the mix do not make it read them again */
    uint32_t i;
    int boosted;
    drone_out_glides(o, level_q8, level_log, send_q8, send_reverb_q8, pan, muted, from_rest, duck_q8, post, frames);
    g = *o;
    boosted = g.boost.step || g.boost.now >> 15 != 4096;
    if (!boosted && !muted && g.heard_q16 == DRONE_LEVEL_TOP && !(g.level.step | g.left.step | g.right.step | g.send.step | g.send_reverb.step)) {
        /* heard, and every glide where it goes: the same products, with nothing that moves; with a VCA, its gain a frame first (a PRE send takes it too) */
        int32_t level = g.level.now >> 15, left = g.left.now >> 15, right = g.right.now >> 15, send = g.send.now >> 15, send_reverb = g.send_reverb.now >> 15;
        if (vca) {
            for (i = 0; i < frames; i++) {
                int32_t in = (sample[i] * vca[i]) >> 15, heard = (in * level) >> 15, sent = post ? heard : in;
                side->mix[2u * i] += (heard * left) >> 15;
                side->mix[2u * i + 1u] += (heard * right) >> 15;
                side->send[i] += (sent * send) >> 15;
                side->send_reverb[i] += (sent * send_reverb) >> 15;
            }
            return;
        }
        for (i = 0; i < frames; i++) {
            int32_t heard = (sample[i] * level) >> 15, sent = post ? heard : sample[i];
            side->mix[2u * i] += (heard * left) >> 15;
            side->mix[2u * i + 1u] += (heard * right) >> 15;
            side->send[i] += (sent * send) >> 15;
            side->send_reverb[i] += (sent * send_reverb) >> 15;
        }
        return;
    }
    for (i = 0; i < frames; i++) {
        int32_t heard, sent, unmuted;
        if (muted)
            g.heard_q16 = g.heard_q16 > fade_step ? g.heard_q16 - fade_step : 0;
        else
            g.heard_q16 = DRONE_LEVEL_TOP - g.heard_q16 > fade_step ? g.heard_q16 + fade_step : DRONE_LEVEL_TOP;
        unmuted = g.heard_q16 == DRONE_LEVEL_TOP ? sample[i] : (sample[i] * (int32_t)(g.heard_q16 >> 16)) >> 15;     /* not muted: as it was */
        heard = boosted ? drone_boosted(unmuted, DRONE_GLIDE(g.boost)) : unmuted;
        heard = (heard * DRONE_GLIDE(g.level)) >> 15;              /* 127 * 256 is nearly all */
        if (vca) {                              /* after the GAIN, before the pan and the sends: a PRE send takes the VCA too */
            heard = (heard * vca[i]) >> 15;
            unmuted = (unmuted * vca[i]) >> 15;
        }
        side->mix[2u * i] += (heard * DRONE_GLIDE(g.left)) >> 15;
        side->mix[2u * i + 1u] += (heard * DRONE_GLIDE(g.right)) >> 15;
        sent = post ? heard : unmuted;
        side->send[i] += (sent * DRONE_GLIDE(g.send)) >> 15;
        side->send_reverb[i] += (sent * DRONE_GLIDE(g.send_reverb)) >> 15;
    }
    *o = g;
}
/* drone_out of a call of silence: it adds nothing to the mix or the sends, but its glides and its mute's fade move as frame by frame */
static void drone_out_silent(drone_out_t *o, int32_t level_q8, int level_log, int32_t send_q8, int32_t send_reverb_q8, int32_t pan, int muted,
                             uint32_t fade_step, int from_rest, uint32_t frames)
{
    uint32_t move = fade_step * frames;         /* 10249915 * 256 at most: under 2^32 */
    drone_out_glides(o, level_q8, level_log, send_q8, send_reverb_q8, pan, muted, from_rest, 0, 0, frames);      /* the kick is never ducked, and never over 0 dB */
    o->level.now += o->level.step * (int32_t)frames;
    o->send.now += o->send.step * (int32_t)frames;
    o->send_reverb.now += o->send_reverb.step * (int32_t)frames;
    o->left.now += o->left.step * (int32_t)frames;
    o->right.now += o->right.step * (int32_t)frames;
    if (muted)
        o->heard_q16 = o->heard_q16 > move ? o->heard_q16 - move : 0;
    else
        o->heard_q16 = DRONE_LEVEL_TOP - o->heard_q16 > move ? o->heard_q16 + move : DRONE_LEVEL_TOP;
}
/* ---- the HOWL: a feedback effect on a voice, after its GAIN (Kevin's design on the Voice Test page, 2026-12-05) ----
 * What the voice gives, by its GAIN, and what the howl gave one cycle of its pitch ago (read between two frames of its line; with DETUNE above 0, the mean of that and a
 * second read up to 50 cents higher) go through a low-pass of two poles with its resonance (a state-variable filter, run two times a frame: CUTOFF on the filters' law,
 * RESONANCE), the wave folder (drone_folded, FOLD), a soft limit x / (1 + |x|) and a cut of what is under 7 Hz: that is the howl's sound, and what its line keeps. MIX
 * adds what it gives over the whole voice (heard = voice + howl * MIX), and what it gives is kept no louder than the voice (drone_howl_tame), so a loop that sings by itself at the
 * soft limit does not bury the voice, and a silent voice gives a silent howl; the line itself is not tamed, so the loop sings as it did. FOLD and RESONANCE are inside the loop: their gain makes it louder and lets it sing by itself under 100 % of FEEDBACK (Kevin, 2026-12-05:
 * with FOLD outside and RESONANCE held, "mix 100% on feedback = no sound": he wants them in). It is after the voice's GAIN and before its mute, its duck, its pan and its sends (drone_out_howled), so the sends take it and the GAIN
 * says how hard the voice pushes it; a BOW that takes the voice hears it without the howl (`sent` is before it). A PRE send takes the voice before its GAIN, with the howl
 * added by MIX, so that MIX 0 sends what a voice with no howl sends. Its pitch is the voice's FREQ (its first oscillator's
 * pitch and fine tuning as the knob sets them: no LFO moves it) and PITCH. Over 100 % of FEEDBACK it sings with no end, as loud as the voice (never louder); under, it is
 * a tuned echo. Its values glide over a call, from where they are; MIX 0 and glided out: no howl at all, the voice's samples are as with none.
 * The engine has two (DRONE_HOWLS). A voice with its MIX above 0 takes a free one, OP1 first, and it starts clear; the voice keeps it until its MIX is 0 and glided out,
 * or it rests. A voice that finds both taken has none (drone_howl_full): it sounds as with MIX 0 */
/* the low-pass's coefficient for a CUTOFF, two times a frame: 2 sin(pi f / (2 * rate)) * 16384. It is the one of the filters' table an octave down (15 steps), and under
 * 40 Hz, where that table has none, half of it at the same place (the sine of so small an angle is the angle) */
static int32_t drone_howl_g(uint32_t cutoff)
{
    cutoff &= 127u;
    return cutoff >= 15u ? drone_cutoff_q14[cutoff - 15u] : (drone_cutoff_q14[cutoff] + 1) >> 1;
}
/* the coefficient for a CUTOFF in 1/256 of a step (0 .. 127 * 256): between the two steps' coefficients, so that the LFO moves it smoothly, not by steps of 80 cents */
static int32_t drone_howl_g_q8(int32_t cutoff_q8)
{
    int32_t step = cutoff_q8 >> 8, below = drone_howl_g((uint32_t)step), above = drone_howl_g(step < 127 ? (uint32_t)step + 1u : 127u);
    return below + (((above - below) * (cutoff_q8 & 255)) >> 8);
}
/* the feedback cable's knobs at 0 (FILTER OFF) with no cable on them: its time on a whole frame, no filter, + (drone_fb_values) */
static int drone_fb_plain(const drone_voice_controls_t *c)
{
    uint32_t k, still = !(c->fb_fine & (DRONE_FB_FINE - 1u)) && !c->fb_filter && !(c->fb_invert & 1u);
    for (k = 0; k < DRONE_FB_NKNOB && still; k++)
        still = (uint32_t)knob_still(c->banked_mod[DRONE_BANKED_FB + k]);
    return (int)still;
}
/* one of the cable's byte knobs in this call, 1/256 of a step: where the controls put it and its cables move it, held to its ends */
static int32_t drone_fb_knob_q8(const drone_voice_controls_t *c, const int32_t *knob_now, uint32_t k, uint32_t value)
{
    const param_spec_t *spec = &drone_fb_knob_spec[k];
    return drone_moved_q8(spec, value > spec->top ? spec->top : value, drone_banked_q8(c, knob_now, DRONE_BANKED_FB + k, drone_fb_knob_reach[k]));
}
/* the feedback cable for a call (drone_fb_back): on or not (drone_fb_on: drone_chain takes it from here), and its knobs, each where the voice's controls put it and its cables move it
 * (DRONE_BANKED_FB: its whole range each way at 100), held to its ends: the time's place, 1/65536 frame (the whole frames and the fine part as one number); the filter, to the nearest of its list
 * (one that comes on, or whose kind changes, starts from rest: drone_block_rest, as a block whose kind changes), its CUTOFF and RESONANCE; the polarity, upside down in the upper half of its
 * range. The time is at its place at once in a voice's first call, when the cable was off in the call before (a voice that becomes a GLASS from a style with no cable) and when its ends moved
 * (GROWL to GLASS and back): as before the knobs. A cable that is off, or whose knobs are at 0 with no cable on them, costs these tests and no more */
static void drone_fb_values(drone_voice_t *v, const drone_voice_controls_t *c, const int32_t *knob_now)
{
    drone_fb_back_t *b = &v->fb_back;
    uint32_t from = c->fb[DRONE_FB_FROM] < DRONE_SLOTS ? c->fb[DRONE_FB_FROM] : DRONE_SLOTS - 1u, to = c->fb[DRONE_FB_TO] < DRONE_SLOTS ? c->fb[DRONE_FB_TO] : DRONE_SLOTS - 1u, cut, invert;
    int32_t time_q8 = (int32_t)(c->fb[DRONE_FB_TIME] * DRONE_FB_FINE) * 256;
    int on = drone_fb_on(c), at_once = !v->moving || !b->on || from != b->from || to != b->to, plain = !on || drone_fb_plain(c);
    b->on = (uint8_t)on;
    b->from = (uint8_t)from, b->to = (uint8_t)to;
    if (!plain) {
        time_q8 += (int32_t)(c->fb_fine & (DRONE_FB_FINE - 1u)) * 256 + drone_banked_q8(c, knob_now, DRONE_BANKED_FB + DRONE_FB_KNOB_TIME, drone_fb_knob_reach[DRONE_FB_KNOB_TIME]);
        time_q8 = time_q8 < 0 ? 0 : time_q8 > (int32_t)DRONE_FB_TIME_TOP * 256 ? (int32_t)DRONE_FB_TIME_TOP * 256 : time_q8;
    }
    b->time_to = (int32_t)(DRONE_FB_FRAMES(0u) << 16) + time_q8 * (int32_t)(65536u / DRONE_FB_FINE / 256u);    /* 1/4096 frame a step of time_q8: under 2^25 */
    if (at_once)
        b->time = b->time_to;
    cut = plain ? DRONE_FB_FILTER_OFF : drone_bank_whole(drone_fb_knob_q8(c, knob_now, DRONE_FB_KNOB_FILTER, c->fb_filter));
    invert = plain ? 0u : drone_bank_whole(drone_fb_knob_q8(c, knob_now, DRONE_FB_KNOB_POLARITY, c->fb_invert & 1u));
    if (cut != b->cut)                          /* on from OFF, or another kind: from rest */
        drone_block_rest(&b->filter);
    if (cut) {
        b->cutoff_q8 = drone_fb_knob_q8(c, knob_now, DRONE_FB_KNOB_CUTOFF, c->fb_cutoff);
        b->resonance_q8 = drone_fb_knob_q8(c, knob_now, DRONE_FB_KNOB_RESONANCE, c->fb_resonance);
    }
    b->flip = (uint8_t)(invert != b->invert && !at_once);
    b->cut = (uint8_t)cut, b->invert = (uint8_t)invert;
}
/* where the howl's LFO puts its CUTOFF in this call, 1/256 of a step: CUTOFF and the triangle by AMOUNT, held to the knob's ends; then the LFO goes on by a call */
static int32_t drone_howl_cutoff_q8(drone_howl_t *h, const drone_voice_controls_t *c, uint32_t frames)
{
    int32_t amount = c->howl_lfo[DRONE_HOWL_LFO_AMOUNT] & 127u, triangle = drone_lfo_wave(DRONE_LFO_TRIANGLE, h->lfo_phase);
    int32_t cutoff_q8 = (int32_t)(c->howl[DRONE_HOWL_CUTOFF] & 127u) * 256 + (((triangle >> 7) * amount * (DRONE_HOWL_LFO_REACH * 2)) >> 8);   /* 256 * 127 * 30: under 2^20 */
    h->lfo_phase += (drone_step_q8((int32_t)(c->howl_lfo[DRONE_HOWL_LFO_SPEED] & 127u) * 256) >> 9) * frames;      /* the bank LFOs' speed */
    return cutoff_q8 < 0 ? 0 : cutoff_q8 > 127 * 256 ? 127 * 256 : cutoff_q8;
}
/* one cycle of the howl's pitch, 1/65536 frame: the voice's FREQ (its first block's pitch and fine tuning) and PITCH (whole semitones, and 1/128 of one in howl_fine: 2 in 1/256), from 2 frames to the line's longest */
static int32_t drone_howl_length(const drone_voice_controls_t *c)
{
    const uint8_t *first = c->block[0].param;
    int32_t pitch_q8 = first[DRONE_VCO_PITCH] * 256 + ((int32_t)(first[DRONE_VCO_FINE] & 127) - 64) * 2 + ((int32_t)c->howl[DRONE_HOWL_PITCH] - DRONE_HOWL_PITCH_MIDDLE) * 256
                      + (int32_t)(c->howl_fine & 127u) * 2;
    uint32_t period = 0xFFFFFFFFu / ((drone_step_q8(pitch_q8) >> 8) | 1u);    /* 2^32 / step, 1/256 frame */
    period = period > (DRONE_HOWL_LINE - 2u) << 8 ? (DRONE_HOWL_LINE - 2u) << 8 : period < 2u << 8 ? 2u << 8 : period;
    return (int32_t)(period << 8);
}
/* the soft limit, x / (1 + |x|) with 32768 for 1: never a full sample. 2^30 / (32768 + |x|) is what it takes off one; one divide a frame */
static inline int32_t drone_howl_limit(int32_t x)
{
    int32_t size = 32768 - (int32_t)((1u << 30) / (32768u + (uint32_t)(x < 0 ? -x : x)));
    return x < 0 ? -size : size;
}
static int drone_howl_has(const drone_t *d, uint32_t voice)     /* the voice has a howl now */
{
    uint32_t k;
    for (k = 0; k < DRONE_HOWLS; k++)
        if (d->howl[k].voice == voice)
            return 1;
    return 0;
}
static drone_howl_t *drone_howl_of(drone_t *d, uint32_t voice)     /* the voice's howl, or 0 */
{
    uint32_t k;
    for (k = 0; k < DRONE_HOWLS; k++)
        if (d->howl[k].voice == voice)
            return &d->howl[k];
    return 0;
}
/* the voice has no howl, and other voices have both: with its MIX up it has none (the screen says so) */
static int drone_howl_full(const drone_t *d, uint32_t voice)
{
    uint32_t k;
    for (k = 0; k < DRONE_HOWLS; k++)
        if (d->howl[k].voice == voice || d->howl[k].voice >= DRONE_VOICES)
            return 0;
    return 1;
}
static void drone_howl_take(drone_howl_t *h, uint32_t voice)   /* the voice takes the howl: clear, its MIX from 0, its other values set at once in its first call */
{
    uint32_t i;
    for (i = 0; i < DRONE_HOWL_LINE; i++)
        h->line[i] = 0;
    h->at = 0;
    h->low = h->band = h->dc_in = h->dc_out = 0;
    h->lfo_phase = 0;
    h->comp = (drone_comp_t){ 0 };
    h->tame = (drone_glide_t){ 0, 0 };
    h->voice_loud_q16 = h->wet_loud_q16 = 0;
    h->tame_moving = 0;
    h->mix = (drone_glide_t){ 0, 0 };
    h->moving = 0;
    h->voice = (uint8_t)voice;
}
/* before the voices of a call: a howl goes back when its voice does not run in it (it rests) or has its MIX at 0 and glided out; then each voice that runs with its MIX up and
 * has none takes a free one, OP1 first */
static void drone_howls_give(drone_t *d, const uint8_t *runs)
{
    const drone_voice_controls_t *const *voice = d->call.voice;     /* each voice's controls in this call, its knobs moved (a design's knob moves its MIX) */
    uint32_t k, n;
    for (k = 0; k < DRONE_HOWLS; k++) {
        drone_howl_t *h = &d->howl[k];
        if (h->voice < DRONE_VOICES && (!runs[h->voice] || (!(voice[h->voice]->howl[DRONE_HOWL_MIX] & 127u) && !(h->mix.now >> 15))))
            h->voice = DRONE_VOICES;
    }
    for (n = 0; n < DRONE_VOICES; n++)
        for (k = 0; k < DRONE_HOWLS && runs[n] && (voice[n]->howl[DRONE_HOWL_MIX] & 127u) && !drone_howl_has(d, n); k++)
            if (d->howl[k].voice >= DRONE_VOICES)
                drone_howl_take(&d->howl[k], n);
}
/* the howl's values for a call, each on its way from where it is (set at once in its first call, but MIX, which comes in from 0) */
static void drone_howl_values(drone_howl_t *h, const drone_voice_controls_t *c, uint32_t frames)
{
    const uint8_t *value = c->howl;
    int32_t length = drone_howl_length(c), at_once = !h->moving, feedback;
    int32_t detune = (int32_t)(value[DRONE_HOWL_DETUNE] & 127u) * 7631 >> 10;        /* a: DETUNE's cents (50 at 127) times ln 2 / 1200, 1/32768 */
    if (at_once)
        h->length = length;
    h->length_to = length;
    drone_glide_to(&h->mix, (int32_t)(value[DRONE_HOWL_MIX] & 127u) * 258, frames, 0);
    feedback = (int32_t)(value[DRONE_HOWL_FEEDBACK] & 127u) * 5243 >> 4;      /* 100 is 32768 */
    drone_glide_to(&h->feedback, c->howl_invert & 1u ? -feedback : feedback, frames, at_once);      /* upside down, a flip glides through 0 over the call: no click */
    drone_glide_to(&h->second, 32768 - detune + ((detune * detune) >> 16), frames, at_once);                     /* 2^-(cents / 1200): 1 - a + a^2 / 2 */
    drone_glide_to(&h->g, drone_howl_g_q8(drone_howl_cutoff_q8(h, c, frames)), frames, at_once);     /* with no AMOUNT, CUTOFF's own coefficient */
    drone_glide_to(&h->damp, drone_howl_damp((int32_t)(value[DRONE_HOWL_RESONANCE] & 127u) * 256), frames, at_once);    /* 1.414 (no peak) .. 0.05 */
    drone_glide_to(&h->fold, (int32_t)(value[DRONE_HOWL_FOLD] & 127u) * 256, frames, at_once);
    h->low_last_to = c->howl_low_last & 1u;
    if (at_once)
        h->low_last = h->low_last_to;           /* a howl just taken starts in its order */
    h->moving = 1;
}
/* a frame of the howl: `in`, the voice's sound by its GAIN (a full sample at most), in; the howl's sound, a full sample at most, out. `two`: DETUNE is above 0, the second read is in */
static inline int32_t drone_howl_frame(drone_howl_t *h, int32_t in, int two)
{
    int32_t length = h->length += (h->length_to - h->length) >> 9, second = DRONE_GLIDE(h->second), g = DRONE_GLIDE(h->g), damp = DRONE_GLIDE(h->damp), fold = DRONE_GLIDE(h->fold);
    int32_t was = drone_string_read(h->line, DRONE_HOWL_LINE, h->at, (uint32_t)length), sound, wet, pass, low_was = h->low;
    if (two) {                                  /* the second read, `second` of the cycle: higher */
        int32_t back = (length >> 15) * second + (((length & 32767) * second) >> 15);
        was = (was + drone_string_read(h->line, DRONE_HOWL_LINE, h->at, (uint32_t)(back < 2 << 16 ? 2 << 16 : back))) >> 1;
    }
    sound = in + ((DRONE_GLIDE(h->feedback) * was) >> 15);
    if (fold && h->low_last)                    /* the folder first, on the sum itself (drone_folded holds it to 2^18: 16 times that is under the low-pass's limits) */
        sound = drone_folded(sound, fold);
    sound *= 16;                                /* 41616 at 127 % times a full sample: under 2^31 */
    sound = drone_two_pole(&h->low, &h->band, sound, g, damp) / 16;    /* the low-pass, with its resonance */
    if (fold && !h->low_last)
        sound = drone_folded(sound, fold);
    sound = drone_howl_limit(sound);
    pass = (sound - h->dc_in) * 256 + h->dc_out - drone_toward_zero(h->dc_out, 10);   /* nothing under 7 Hz stays in it: a pole at 1 - 1/1024 */
    h->dc_in = sound;
    h->dc_out = pass;
    wet = drone_limited(pass >> 8, 32767);      /* the cut can go a little over the soft limit's full sample: kept at one, in the line and out */
    h->line[h->at] = (int16_t)wet;
    h->at = h->at + 1u < DRONE_HOWL_LINE ? h->at + 1u : 0u;
    /* the order changes where the low-pass gives 0 (it changed sign, or it is 0), with a folder in the loop: there both orders give 0, and a switch in the middle of a wave is a step of a good part of a full sample. With no folder, no step */
    if (h->low_last != h->low_last_to && (!fold || !h->low || (low_was ^ h->low) < 0))
        h->low_last = h->low_last_to;
    return wet;
}
/* how fast the howl's and the voice's loudness fall, a piece: 20 dB in 150 ms (the compressor's law, drone_comp_law). They go up at once */
#define DRONE_HOWL_TAME_FALL ((int32_t)(157900u * DRONE_COMP_PIECE / 32u / 150u))
/* where the howl's gain goes along a piece: the voice's loudness over the howl's (never over 1), from the loudest frame of each. A voice with no sound gives none, and so does a howl
 * 48 dB over it. Found once a piece, from logs: no divide a frame */
static void drone_howl_tame(drone_howl_t *h, int32_t voice_peak, int32_t wet_peak, uint32_t piece)
{
    int32_t voice_loud = drone_log_q12((uint32_t)voice_peak) << 4, wet_loud = drone_log_q12((uint32_t)wet_peak) << 4, under;
    h->voice_loud_q16 = voice_loud > h->voice_loud_q16 - DRONE_HOWL_TAME_FALL ? voice_loud : h->voice_loud_q16 - DRONE_HOWL_TAME_FALL;
    h->wet_loud_q16 = wet_loud > h->wet_loud_q16 - DRONE_HOWL_TAME_FALL ? wet_loud : h->wet_loud_q16 - DRONE_HOWL_TAME_FALL;
    under = (h->voice_loud_q16 - h->wet_loud_q16) >> 4;         /* the log of the gain, in 1/4096 of 6 dB */
    under = under > 0 ? 0 : under;
    /* in 1/32768, so a loop far over a quiet voice (57 dB on Kevin's OP1) is brought down to it, not cut to silence: 0 only for a silent voice or 90 dB under */
    drone_glide_to(&h->tame, h->voice_loud_q16 > 0 && under > -(15 << 12) ? drone_exp_q12((15 << 12) + under) : 0, piece, !h->tame_moving);
    h->tame_moving = 1;
}
/* drone_out for a voice that has a howl: its GAIN (drone_out's boost, then the level with no duck: the howl's own glide), the howl kept no louder than the voice (drone_howl_tame),
 * then through its compressor (howl_comp, the master's law: what the line keeps goes through neither, so the loop sings as with none; Macro Craft's for now, the FM-1 has it at 0: as with none, to the bit), added over the voice by MIX, then the mute's fade, the duck
 * (the howl's glide, 32768 none), the pan and the two sends. A POST send takes that; a PRE send the voice before its GAIN, with the howl added by MIX, its mute and its duck as
 * drone_out has them. drone_out's own glides move as there, so that the voice goes on from where they are when it gives the howl back */
static void drone_out_howled(drone_side_t *side, drone_out_t *o, drone_howl_t *h, const drone_voice_controls_t *c, const int32_t *sample, int32_t level_q8, int32_t send_q8,
                             int32_t send_reverb_q8, uint32_t fade_step, int from_rest, int32_t duck_q8, const int32_t *vca, uint32_t frames)
{
    drone_out_t g;
    drone_comp_law_t law = drone_comp_law(c->howl_comp);
    uint32_t at, i;
    int boosted, two = (c->howl[DRONE_HOWL_DETUNE] & 127u) != 0, muted = c->muted, post = c->post, at_once = from_rest || !h->moving;
    drone_out_glides(o, level_q8, c->level_log, send_q8, send_reverb_q8, c->pan, muted, from_rest, duck_q8, post, frames);
    drone_glide_to(&h->level, drone_level_gain(level_q8, c->level_log), frames, at_once);
    drone_glide_to(&h->duck, drone_ducked(32768, duck_q8), frames, at_once);
    drone_howl_values(h, c, frames);
    g = *o;
    boosted = g.boost.step || g.boost.now >> 15 != 4096;
    for (at = 0; at < frames; at += DRONE_COMP_PIECE) {         /* a piece at a time: the howl, then its compressor by the piece's loudest frame, then the rest */
        uint32_t piece = frames - at < DRONE_COMP_PIECE ? frames - at : DRONE_COMP_PIECE;
        int32_t gained[DRONE_COMP_PIECE], wet[DRONE_COMP_PIECE], peak = 0, voice_peak = 0;
        for (i = 0; i < piece; i++) {
            int32_t voice_abs;
            gained[i] = ((boosted ? drone_boosted(sample[at + i], DRONE_GLIDE(g.boost)) : sample[at + i]) * DRONE_GLIDE(h->level)) >> 15;
            wet[i] = drone_howl_frame(h, gained[i], two);
            peak = (wet[i] < 0 ? -wet[i] : wet[i]) > peak ? (wet[i] < 0 ? -wet[i] : wet[i]) : peak;
            voice_abs = gained[i] < 0 ? -gained[i] : gained[i];
            voice_peak = voice_abs > voice_peak ? voice_abs : voice_peak;
        }
        drone_howl_tame(h, voice_peak, peak, piece);        /* after the line, so the loop is as with none: only what it gives is kept under the voice */
        drone_comp_follow(&h->comp, &law, (peak * ((h->tame.now + h->tame.step * (int32_t)piece) >> 15)) >> 15, piece);   /* before MIX, so MIX 0 is the voice whatever the gain */
        for (i = 0; i < piece; i++) {
            int32_t tamed = (wet[i] * DRONE_GLIDE(h->tame)) >> 15, squeezed = drone_limited((tamed * DRONE_GLIDE(h->comp.gain)) >> 8, 32767), mix = DRONE_GLIDE(h->mix);  /* a gain of 2^12 at most: below 2^28 */
            int32_t heard = gained[i] + ((squeezed * mix) >> 15), sent = post ? 0 : sample[at + i] + ((squeezed * mix) >> 15);
            if (vca) {                          /* the VCA after the howl (D26): two full samples at most times 32768 stay under 2^31 */
                heard = (heard * vca[at + i]) >> 15;
                sent = (sent * vca[at + i]) >> 15;
            }
            if (muted)
                g.heard_q16 = g.heard_q16 > fade_step ? g.heard_q16 - fade_step : 0;
            else
                g.heard_q16 = DRONE_LEVEL_TOP - g.heard_q16 > fade_step ? g.heard_q16 + fade_step : DRONE_LEVEL_TOP;
            if (g.heard_q16 != DRONE_LEVEL_TOP) {
                heard = (heard * (int32_t)(g.heard_q16 >> 16)) >> 15;
                sent = (sent * (int32_t)(g.heard_q16 >> 16)) >> 15;
            }
            heard = (heard * DRONE_GLIDE(h->duck)) >> 15;
            sent = post ? heard : sent;
            side->mix[2u * (at + i)] += (heard * DRONE_GLIDE(g.left)) >> 15;
            side->mix[2u * (at + i) + 1u] += (heard * DRONE_GLIDE(g.right)) >> 15;
            side->send[at + i] += (sent * DRONE_GLIDE(g.send)) >> 15;
            side->send_reverb[at + i] += (sent * DRONE_GLIDE(g.send_reverb)) >> 15;
        }
    }
    g.level.now += g.level.step * (int32_t)frames;      /* drone_out's level, with its duck: not heard here, on its way as there */
    *o = g;
}

/* the end of every voice: `wave` through the fade, as an on and off at the FADE's rate (in place: `wave` is the voice's after it), then drone_out
 * by its level, sends, pan and mute. The wave's filters have bent it already: here it is only cut off at a full
 * sample, so a patch with oscillators that add up to more wants a level or a filter after them. `string`: 0, or the voice's string, which rests with it.
 * `howl`: 0, or the voice's howl (drone_out_howled) */
static void drone_voice_out(drone_side_t *side, drone_voice_t *v, drone_string_t *string, drone_howl_t *howl, const drone_voice_controls_t *controls, int32_t *wave,
                            int32_t level_q8, int32_t send_q8, int32_t send_reverb_q8, int32_t duck_q8, const int32_t *vca, uint32_t frames)
{
    uint32_t fade_step = drone_fade_step(controls->param[DRONE_FADE]), i, level_q16 = v->level_q16;   /* in a copy, as `on`: the stores to the wave do not make it read them again */
    int32_t on = controls->on;
    for (i = 0; i < frames; i++) {
        int32_t sample;
        if (on)
            level_q16 = DRONE_LEVEL_TOP - level_q16 > fade_step ? level_q16 + fade_step : DRONE_LEVEL_TOP;
        else
            level_q16 = level_q16 > fade_step ? level_q16 - fade_step : 0;
        sample = (drone_limited(wave[i], 32767) * (int32_t)(level_q16 >> 16)) >> 15;
        v->sent[i] = (int16_t)sample;               /* the BOW that takes it hears it muted or not, while it runs */
        wave[i] = sample;
    }
    v->level_q16 = level_q16;
    /* a voice at rest (`moving` 0) has its fade at 0 too: it rests when that gets there (drone_voice_rest) */
    if (howl)
        drone_out_howled(side, &v->out, howl, controls, wave, level_q8, send_q8, send_reverb_q8, fade_step, !v->moving, duck_q8, vca, frames);
    else
        drone_out(side, &v->out, wave, level_q8, controls->level_log, send_q8, send_reverb_q8, controls->pan, controls->muted, controls->post, fade_step, !v->moving, duck_q8, vca, frames);
    v->moving = 1;
    if (!v->level_q16)                          /* faded out */
        drone_voice_rest(v, string);
}

/* what the BOW takes of a voice, its `sent`, by that voice's GAIN: the level and the boost that the mix gets, with no mute, duck or pan. At 0 dB it is the sound as it
 * came, to the bit. The voice is before the string's in the call, so the BOW hears this call's */
static void drone_taken_by_gain(drone_voice_t *v, int32_t level_q8, int level_log, uint32_t frames)
{
    uint32_t i;
    int boosted;
    drone_glide_to(&v->taken_level, drone_level_gain(level_q8, level_log) * 128 / 127, frames, !v->taken);
    drone_glide_to(&v->taken_boost, drone_boost_q12(level_q8), frames, !v->taken);
    boosted = v->taken_boost.step || v->taken_boost.now >> 15 != 4096;
    for (i = 0; i < frames; i++) {
        int32_t sample = boosted ? drone_boosted(v->sent[i], DRONE_GLIDE(v->taken_boost)) : v->sent[i];
        v->sent[i] = (int16_t)((sample * DRONE_GLIDE(v->taken_level)) >> 15);
    }
}

/* ---- the kick (OP6), once a call after the voices: hit, its engine, its high-pass and its low-pass, its DRIVE and its top, then into the mix as a voice ---- */
/* a sequencer's fifteen values now (`seq`, its knobs: the kick's or a SEQ's): each of the twelve knobs with what its cables add (`mod`; `knob_now`: the sources' outputs of the call before,
 * drone_clock_run's `was`), the whole range each way, within the knob's ends, to the nearest whole value (STEPS 1 or more: a loop has a step); LENGTH, PER and the DICE as they are,
 * in their range. PHASE (the gate curve's turn) takes its cables as any knob: its sum is held in 0 .. 127, it does not go round as the knob does (drone_moved_q8) */
static void drone_seq_values(const uint8_t *seq, const knob_mod_t (*mod)[KNOB_MODS], const int32_t *knob_now, uint8_t *value)
{
    uint32_t k;
    for (k = 0; k < KICKSEQ_NVALUE; k++)
        value[k] = (uint8_t)kickseq_value(seq, k);
    for (k = 0; k < KICKSEQ_NKNOB; k++)
        value[k] = (uint8_t)drone_bank_whole(drone_moved_q8(&kickseq_spec[k], value[k], knob_cabled_q8(mod[k], knob_now, kickseq_spec[k].top)));
    value[KICKSEQ_STEPS] = value[KICKSEQ_STEPS] ? value[KICKSEQ_STEPS] : 1u;
}
static void drone_kickseq_values(const drone_kick_controls_t *c, const int32_t *knob_now, uint8_t *value)     /* the kick's */
{
    drone_seq_values(c->seq, c->seq_mod, knob_now, value);
}
static void drone_kickseq_ask(drone_kickseq_view_t *view)       /* the main loop asks for the sequencer's step and values: the next call gives them */
{
    view->wanted = 1;
}
/* its nine values now, in 1/256 of a step: each knob with what its cables add (`knob_now`, this call's), the whole range each way, within the knob's ends */
static void drone_kick_values(const drone_kick_controls_t *c, const int32_t *knob_now, int32_t *value_q8)
{
    uint32_t k;
    for (k = 0; k < DRONE_KICK_NKNOB; k++)
        value_q8[k] = drone_moved_q8(&drone_kick_spec[k], c->knob[k] > drone_kick_spec[k].top ? drone_kick_spec[k].top : c->knob[k],
                                     knob_cabled_q8(c->knob_mod[k], knob_now, drone_kick_spec[k].top));
}
/* the high-pass, then the low-pass, the DJ filter's (drone_dj) on one side: at HP 0 and LP 127 there is no cut, and the sound goes through as it is. Both come in softly
 * (DRONE_DJ_WET): an LFO takes them through their ends */
static void drone_kick_filter(drone_dj_t *f, const uint16_t *dj_cut, const uint8_t *dj_res, int32_t *wave, uint32_t frames)
{
    int32_t now[2], k[2][2], place[2];
    uint32_t at;
    if (!drone_dj_start(f, dj_cut, dj_res, now, k))
        return;
    for (at = 0; at < frames; at += DRONE_BAND_PIECE) {
        uint32_t piece = frames - at < DRONE_BAND_PIECE ? frames - at : DRONE_BAND_PIECE;
        drone_dj_step(f, now, place);
        drone_dj_piece(f->state[0], f->on, f->in_was, place, k, wave + at, piece);
        drone_dj_on(f, place);
    }
}
/* LPQ as the low-pass takes it: none at LP's open end, all of it from 24 steps below (5.4 kHz), a straight line between. A resonance near 20 kHz is no sound of its own: it rings
 * at each hit, a click. `place_q8` is where LP goes, `was_q8` where it is on its way there: the one nearer the open end says */
#define DRONE_KICK_LPQ_IN (24 * 256)
static uint32_t drone_kick_lpq(uint32_t resonance, int32_t place_q8, int32_t was_q8)
{
    int32_t in = DRONE_BAND_TOP - (place_q8 > was_q8 ? place_q8 : was_q8);
    return in < DRONE_KICK_LPQ_IN ? resonance * (uint32_t)in / DRONE_KICK_LPQ_IN : resonance;
}
/* drone_kick_filter of a silence with its states at 0: they stay at 0, and only the cuts' places move, as frame by frame */
static void drone_kick_filter_silent(drone_dj_t *f, const uint16_t *dj_cut, const uint8_t *dj_res, uint32_t frames)
{
    int32_t now[2], k[2][2], place[2];
    uint32_t at;
    if (!drone_dj_start(f, dj_cut, dj_res, now, k))
        return;
    for (at = 0; at < frames; at += DRONE_BAND_PIECE) {
        drone_dj_step(f, now, place);
        drone_dj_on(f, place);
    }
}
/* DRIVE (0 .. 127 in 1/256 of a step): 0 leaves the sound as it is. Up from there, the sound times a gain of 1 to 16 (24 dB, the same dB a
 * step) into the engine's soft bound (drone_soft: flat at a full sample), mixed with the sound as it was by DRIVE's part, so a small DRIVE is a
 * little of it. The bent sound is made as loud as a half sample comes out of it (16384 / drone_soft(16384 * gain)): a kick hit near a full sample
 * comes out with its peak 6 dB down at the top, flat and as loud. A gain and a make-up a call, no division a frame */
typedef struct { int32_t gain_q8, make_up_q15, mix; } drone_kick_drive_t;
static drone_kick_drive_t drone_kick_drive_at(int32_t drive_q8)
{
    drone_kick_drive_t d;
    d.gain_q8 = drone_exp_q12((8 << 12) + drive_q8 * 16384 / (127 * 256));   /* 2^(4 drive / 127), 256 a gain of 1: 256 .. 4096 */
    d.make_up_q15 = (16384 << 15) / drone_soft((16384 * d.gain_q8) >> 8);
    d.mix = (drive_q8 * 128 + 127 * 128) / (127 * 256);                        /* 0 .. 128 of the bent sound */
    return d;
}
static inline int32_t drone_kick_driven(const drone_kick_drive_t *d, int32_t x)      /* the sound within DRONE_DJ_TOP, the gain 4096 at most: 2^30 */
{
    int32_t bent = (drone_soft((x * d->gain_q8) >> 8) * d->make_up_q15) >> 15;
    return x + (((bent - x) * d->mix) >> 7);
}
static void drone_kick_drive(int32_t was_q8, int32_t drive_q8, int32_t *wave, uint32_t frames)
{
    drone_kick_drive_t from, to;
    uint32_t i;
    if (drive_q8 <= 0 && was_q8 <= 0)
        return;
    to = drone_kick_drive_at(drive_q8);
    if (was_q8 == drive_q8) {
        for (i = 0; i < frames; i++)
            wave[i] = drone_kick_driven(&to, wave[i]);
        return;
    }
    from = drone_kick_drive_at(was_q8);         /* it moved (an LFO can move it all the way in a call): from the one to the other over the call, the last frame all `to` */
    for (i = 0; i < frames; i++) {
        int32_t a = drone_kick_driven(&from, wave[i]), b = drone_kick_driven(&to, wave[i]);
        wave[i] = a + (((b - a) * (int32_t)((i + 1u) * (65536u / frames) >> 8)) >> 8);
    }
    wave[frames - 1u] = drone_kick_driven(&to, wave[frames - 1u]);
}
/* the kick's top, after its filters and DRIVE: a resonance or DRIVE can make it up to 18 dB louder than a full sample. Over a full sample its gain goes down at once to
 * what keeps it there, and comes back by 1/8192 of the way a frame (0.2 s): the first swing that is too loud is held at the top, the next ones have their own shape. Under
 * it a knee: from 24576 up the sound is bent, slope 1 to slope 0 at a full sample (28673), so that neither the top nor the gain's start is a corner. A kick under the knee is
 * left as it is, to the bit. (Cut flat at a full sample, as it was, a deep kick clicked loudly.) A division only in a frame that is too loud */
static void drone_kick_top(uint32_t *top_gain, int32_t *wave, uint32_t frames)
{
    uint32_t i, gain = *top_gain;
    for (i = 0; i < frames; i++) {
        uint32_t size = (uint32_t)(wave[i] < 0 ? -wave[i] : wave[i]), full = size, over;
        if (gain < DRONE_KICK_TOP_ONE) {
            gain += ((DRONE_KICK_TOP_ONE - gain) >> 13) + 1u;
            size = (uint32_t)drone_comb_times((int32_t)(gain >> 9), (int32_t)full);     /* 2^18 at most, in two products */
        }
        if (size <= DRONE_KICK_KNEE) {
            if (size != full)
                wave[i] = wave[i] < 0 ? -(int32_t)size : (int32_t)size;
            continue;
        }
        if (size > 32767u) {
            gain = ((32767u << 16) / full) << 8;
            size = 32767u;
        }
        over = size - DRONE_KICK_KNEE;
        size -= (over * over) >> 14;
        wave[i] = wave[i] < 0 ? -(int32_t)size : (int32_t)size;
    }
    *top_gain = gain;
}
/* the frame of the kick's hit in this call, or KICK_NO_HIT, and its GATE (`hold`, frames): by hand (a new count) at the first frame, with the GATE as it is now
 * (kickseq_gate_frames), or by its sequencer on the bank's clock (drone_clock_run has run), which runs every call, after SEQ 1 .. 12 and under the same budget (drone_seqs_run),
 * with its values of this call (`value`: drone_kickseq_values, its knobs' cables with the sources of the call before). It runs before the bank's LFOs and the envelopes, which
 * it can trig, and before the voices, as the duck starts at the hit; drone_kick_run gets the frame. Muted or not, a hit is found. The main loop's view of the sequencer is given
 * here when asked */
static int32_t drone_kick_hit(drone_t *d, const drone_kick_controls_t *c, const uint8_t *value, uint32_t frames, uint32_t *hold)
{
    drone_kick_t *k = &d->kick;
    int32_t hit_at;
    uint32_t n;
    hit_at = kickseq_run(&k->seq, &d->bank.seq_budget, value, d->bank.beats, d->bank.clock_phase, frames, hold);
    if (!k->moving)                             /* the count the controls start with is no hit */
        k->hits_seen = c->hits;
    if (c->hits != k->hits_seen) {              /* by hand: at once. One hit a call: the sequencer's in the same call is left out */
        hit_at = 0;
        *hold = kickseq_gate_frames(&k->seq, value);
    }
    k->hits_seen = c->hits;
    if (k->seq_view.wanted) {
        for (n = 0; n < KICKSEQ_NVALUE; n++)
            k->seq_view.value[n] = value[n];
        k->seq_view.count = k->seq.count;
        k->seq_view.wanted = 0;
    }
    return hit_at;
}
/* the frames of 0 at the end of `wave`, with the `quiet` ones before it when it is all 0, up to DRONE_KICK_QUIET_FRAMES */
static uint32_t drone_kick_quiet(uint32_t quiet, const int32_t *wave, uint32_t frames)
{
    uint32_t n = 0;
    while (n < frames && !wave[frames - 1u - n])
        n++;
    n = n < frames ? n : quiet + frames;
    return n < DRONE_KICK_QUIET_FRAMES ? n : DRONE_KICK_QUIET_FRAMES;
}
/* the frames that TAIL lengthens a hit's body DECAY by, of its GATE `hold` frames. `tail_q8` is TAIL in 1/256 of a step, 0 .. 100 steps (25600); / 50 of it is the part of the gate in 1/256, 0 .. 512, 256 at
 * 100 % (the gate itself), 512 at 200 %. 32 bits only (a 64-bit product is wrong on this processor), and a gate is up to 8.5 million frames (32 steps of 1/4 at 10 BPM), so the gate's top
 * 24 bits and its low byte are multiplied apart: the product / 256 to the frame, rounded down. 0: no frame, the plain kick, to the sample */
static uint32_t drone_kick_tail(uint32_t hold, int32_t tail_q8)
{
    uint32_t part = (uint32_t)tail_q8 / 50u;
    return (hold >> 8) * part + (((hold & 255u) * part) >> 8);
}
/* the kick's level or a send of its channel, in 1/256 of a place: its whole place (its low seven bits, as ever) and its fine part, no further than 127 * 256 (0 dB, a send's top): with the fine
 * part 0 the place * 256 of before (T-032 part 1) */
static int32_t drone_kick_out_q8(uint32_t whole, uint32_t fine)
{
    int32_t q8 = (int32_t)(whole & 127u) * 256 + (int32_t)(fine & 255u);
    return q8 > 127 * 256 ? 127 * 256 : q8;
}
/* the kick for a call: a hit (drone_kick_hit) at its frame, its body's DECAY longer by TAIL's part of `hold` frames, its GATE (kick_longer, drone_kick_tail); its engine with its three MOD LEVELs, its high-pass and its low-pass, its DRIVE and its top (drone_kick_top), then drone_out by its channel: its own mute's fade is a voice's
 * at the start (it has no FADE), into its side's sums (`side`, drone_play_side). Its side's source_wave holds the kick's sound after the call (d->call.kick_side): its voices are done with it.
 * It rests, and costs little (kick_idle, the filter's and the channel's glides), when nothing needs it: muted, once its mute's fade is at 0 (a
 * muted kick from rest starts there); its hits are then dropped, not kept for later, and do not draw. Or silent: no hit in the call, no voice
 * left, and its engine at 0 for DRONE_KICK_QUIET_FRAMES; a hit wakes it at its frame, within 2 of the same hit with no rest (kick_hush) */
static void drone_kick_run(drone_t *d, drone_side_t *side, const drone_kick_controls_t *c, const int32_t *knob_now, int32_t hit_at, uint32_t hold, uint32_t frames,
                           uint32_t *stage_last)
{
    drone_kick_t *k = &d->kick;
    int32_t value_q8[DRONE_KICK_NKNOB], *wave = side->source_wave;
    uint16_t dj_cut[DRONE_DJ_CUTS];
    uint8_t dj_res[DRONE_DJ_CUTS];
    uint32_t i, fade_step = drone_fade_step(drone_param_spec[DRONE_FADE].start);
    int muted = c->muted && (!k->moving || !k->out.heard_q16), from_rest = !k->moving || k->resting == 2;
    drone_kick_values(c, knob_now, value_q8);
    dj_cut[DRONE_DJ_HIGH] = (uint16_t)value_q8[DRONE_KICK_HP];      /* 127 * 256 is DRONE_BAND_TOP */
    dj_res[DRONE_DJ_HIGH] = (uint8_t)drone_bank_whole(value_q8[DRONE_KICK_HPQ]);
    dj_cut[DRONE_DJ_LOW] = (uint16_t)(DRONE_BAND_TOP - value_q8[DRONE_KICK_LP]);    /* how far it is below its open end */
    dj_res[DRONE_DJ_LOW] = (uint8_t)drone_kick_lpq(drone_bank_whole(value_q8[DRONE_KICK_LPQ]), value_q8[DRONE_KICK_LP], k->filter.was[1]);
    DRONE_PART_LAP(d, DRONE_PART_KICK_VALUES, *stage_last);
    if (muted || (hit_at == KICK_NO_HIT && k->quiet >= DRONE_KICK_QUIET_FRAMES && !kick_playing(&k->kick))) {    /* muted: its hit is dropped */
        if (k->resting != (muted ? 2u : 1u)) {  /* what still holds sound goes to 0: the engine's, the filter's; muted, all of it */
            kick_hush(&k->kick);
            for (i = 0; i < 4u; i++)
                k->filter.state[0][0][i] = k->filter.state[0][1][i] = 0;
            k->quiet = DRONE_KICK_QUIET_FRAMES;
        }
        k->resting = muted ? 2u : 1u;
        k->top_gain = DRONE_KICK_TOP_ONE;
        k->drive_was = value_q8[DRONE_KICK_DRIVE];
        kick_idle(&k->kick, value_q8, wave, frames);
    } else {
        k->resting = 0;
        if (hit_at != KICK_NO_HIT)              /* each hit that plays takes its own GATE and the TAIL of this call, and keeps them for that note (a cable on TAIL that moves in the note changes the next hit, not this one): a dropped hit leaves none for the next */
            kick_longer(&k->kick, drone_kick_tail(hold, value_q8[DRONE_KICK_TAIL]));
        kick_render(&k->kick, value_q8, hit_at, wave, frames);
    }
    DRONE_PART_LAP(d, DRONE_PART_KICK_ENGINE, *stage_last);
    DRONE_PART_TAKEN(d, k->kick.take_ticks);
    if (!k->resting)                            /* at rest it is silent, and its quiet is full */
        k->quiet = drone_kick_quiet(k->quiet, wave, frames);
    DRONE_PART_LAP(d, DRONE_PART_KICK_SCAN, *stage_last);
    if (k->resting) {
        drone_kick_filter_silent(&k->filter, dj_cut, dj_res, frames);
        DRONE_PART_LAP(d, DRONE_PART_KICK_FILTER, *stage_last);
        DRONE_PART_LAP(d, DRONE_PART_KICK_DRIVE, *stage_last);
        if (!muted)
            drone_out_silent(&k->out, drone_kick_out_q8(c->level, c->level_fine), 1, drone_kick_out_q8(c->send, c->send_fine),
                             drone_kick_out_q8(c->send_reverb, c->send_reverb_fine), c->pan, c->muted, fade_step, from_rest, frames);
        k->moving = 1;
        DRONE_PART_LAP(d, DRONE_PART_KICK_OUT, *stage_last);
        return;
    }
    drone_kick_filter(&k->filter, dj_cut, dj_res, wave, frames);
    DRONE_PART_LAP(d, DRONE_PART_KICK_FILTER, *stage_last);
    drone_kick_drive(k->moving ? k->drive_was : value_q8[DRONE_KICK_DRIVE], value_q8[DRONE_KICK_DRIVE], wave, frames);
    k->drive_was = value_q8[DRONE_KICK_DRIVE];
    drone_kick_top(&k->top_gain, wave, frames);
    DRONE_PART_LAP(d, DRONE_PART_KICK_DRIVE, *stage_last);
    drone_out(side, &k->out, wave, drone_kick_out_q8(c->level, c->level_fine), 1, drone_kick_out_q8(c->send, c->send_fine),
              drone_kick_out_q8(c->send_reverb, c->send_reverb_fine), c->pan, c->muted, c->post, fade_step, from_rest, 0, 0, frames);    /* never ducked, no VCA */
    k->moving = 1;
    DRONE_PART_LAP(d, DRONE_PART_KICK_OUT, *stage_last);
}

/* the kick rested in the last render: muted, or silent (drone_kick_run) */
static int drone_kick_resting(const drone_t *d)
{
    return d->kick.resting != 0;
}

/* the end of the chain's delay and reverb rested in the last render (drone_delay, drone_reverb): bit 0 the delay, bit 1 the reverb */
static uint32_t drone_ends_resting(const drone_t *d)
{
    return (uint32_t)d->delay.resting | (uint32_t)d->reverb.resting << 1;
}

/* a gain pulled down by a duck of `duck_q8` fader places (1/256 each, 0.39 dB a place, drone_fader_q8's law): the same dB at any level. 0: as it is */
static int32_t drone_ducked(int32_t gain, int32_t duck_q8)
{
    return duck_q8 ? gain * drone_between(drone_fader_q8, 127 * 256 - duck_q8) / drone_fader_q8[127] : gain;
}
/* the duck's envelope over one call: a hit (`hit`, taken as at the call's first frame) starts the attack from where the envelope is, a straight
 * line to DRONE_DUCK_FULL over the ATTACK; it stays there for the HOLD, then goes back to 0 over the RELEASE (the compressor's times) in a
 * straight line. The frames left when a stage ends go on into the next. One value for the call, at its end: the channels' glides make the way.
 * With no depth or no voice that takes some it is idle at 0 (a hit then is dropped), so an off duck costs two tests a call and changes nothing.
 * The divides are one a call at most, and only while it moves */
static void drone_duck_run(drone_t *d, const drone_controls_t *c, int hit, uint32_t frames)
{
    drone_duck_t *k = &d->duck;
    uint32_t attack = drone_duck_attack_ms(c->duck[DRONE_DUCK_ATTACK]) * DRONE_DUCK_RATE / 1000u;
    uint32_t release = drone_release_ms[c->duck[DRONE_DUCK_RELEASE] & 127u] * DRONE_DUCK_RATE / 1000u, left = frames, n, used;
    int on = 0;
    for (n = 0; n < DRONE_VOICES; n++)
        on |= (c->voice[n].duck & 127u) != 0;
    if (!on || !(c->duck[DRONE_DUCK_DEPTH] & 127u)) {
        *k = (drone_duck_t){ .stage = DRONE_DUCK_IDLE };
        return;
    }
    if (hit)
        k->stage = DRONE_DUCK_ATTACK_STAGE;
    if (k->stage == DRONE_DUCK_ATTACK_STAGE) {
        used = (((DRONE_DUCK_FULL - k->e) >> 8) * attack) >> 14;       /* the frames to the bottom: (FULL - e) / FULL * attack */
        if (used <= left) {
            left -= used;
            k->e = DRONE_DUCK_FULL;
            k->stage = DRONE_DUCK_HOLD_STAGE;
            k->hold_left = drone_duck_hold_ms(c->duck[DRONE_DUCK_HOLD]) * DRONE_DUCK_RATE / 1000u;
        } else {
            k->e += (left << 22) / attack;
            k->e = k->e > DRONE_DUCK_FULL ? DRONE_DUCK_FULL : k->e;
            left = 0;
        }
    }
    if (k->stage == DRONE_DUCK_HOLD_STAGE && left) {
        used = k->hold_left < left ? k->hold_left : left;
        k->hold_left -= used;
        left -= used;
        if (!k->hold_left)
            k->stage = DRONE_DUCK_RELEASE_STAGE;
    }
    if (k->stage == DRONE_DUCK_RELEASE_STAGE && left) {
        used = ((k->e >> 8) * release) >> 14;
        if (used <= left) {
            k->e = 0;
            k->stage = DRONE_DUCK_IDLE;
        } else {
            k->e -= (left << 22) / release < k->e ? (left << 22) / release : k->e;
        }
    }
}
/* how far a voice is pulled down at the end of this call, in 1/256 of a fader place: its own amount by DEPTH, of 127 and 127, by the envelope */
static int32_t drone_duck_places_q8(const drone_t *d, const drone_controls_t *c, uint32_t amount)
{
    return (int32_t)(((((amount & 127u) * (c->duck[DRONE_DUCK_DEPTH] & 127u)) * (d->duck.e >> 6)) >> 8) / 127u);
}

/* which voices run in this call (d->call.runs) and the voice that the BOW takes (`from`, `taken_voice`). Heard: it sounds, and it is not muted or its mute's fade is still
 * going down (from rest a muted voice's starts at 0) */
static void drone_runs(drone_t *d)
{
    drone_call_t *call = &d->call;
    const drone_voice_controls_t *const *voice = call->voice;
    uint32_t n;
    for (n = 0; n < DRONE_VOICES; n++)
        call->runs[n] = (voice[n]->on || d->voice[n].level_q16)
                        && !(voice[n]->muted && (!d->voice[n].moving || !d->voice[n].out.heard_q16));
    /* a muted voice runs only when the BOW (the string's voice, DRONE_STRING_VOICE) runs and takes it: its SOURCE, with FEEDBACK above 0 or a bank LFO on it, while
     * that voice sounds. The others rest: they cost nothing */
    call->from = drone_loop_voice(voice[DRONE_STRING_VOICE], DRONE_STRING_VOICE);
    call->taken_voice = DRONE_VOICES;
    if (call->runs[DRONE_STRING_VOICE] && call->from < DRONE_VOICES && drone_loop_opens(voice[DRONE_STRING_VOICE])
        && (voice[call->from]->on || d->voice[call->from].level_q16)) {
        call->runs[call->from] = 1;
        call->taken_voice = call->from;
    }
}
/* the side that renders each voice and the kick in this call (d->call.side_of, kick_side). The BOW reads the sound of the voice it takes (its `sent`, also while that voice
 * does not run and rests), so the two are on one side, where that voice comes first, its number being lower. With side_forced, the side its bits give each one; else the
 * policy: each voice's and the kick's cost is its stage's ticks in the call before, and 1, and the heaviest goes first onto the side that has less, the BOW and the voice it
 * takes as one. The policy only moves the load: the samples are the same on any side. With no clock (DRONE_STAGE_NOW not defined) the costs are all 1, and the voices go in
 * turn: OP1, OP3 and OP5 on side 0, OP2, OP4 and the kick on side 1 */
static void drone_sides_give(drone_t *d)
{
    drone_call_t *call = &d->call;
    uint32_t cost[DRONE_VOICES + 1u], side_of[DRONE_VOICES + 1u], load[DRONE_SIDES] = { 0, 0 }, placed = 0, u, k;
    if (d->side_forced) {
        for (u = 0; u <= DRONE_VOICES; u++)
            side_of[u] = (uint32_t)d->side_forced >> u & 1u;
    } else {
        for (u = 0; u <= DRONE_VOICES; u++)     /* the kick's stage comes after OP5's */
            cost[u] = d->stage_ticks[DRONE_STAGE_OP1 + u] + 1u;
        if (call->from < DRONE_VOICES) {
            cost[DRONE_STRING_VOICE] += cost[call->from];
            cost[call->from] = 0;
        }
        for (k = 0; k <= DRONE_VOICES; k++) {
            uint32_t heaviest = DRONE_VOICES + 1u;
            for (u = 0; u <= DRONE_VOICES; u++)
                if (!(placed >> u & 1u) && (heaviest > DRONE_VOICES || cost[u] > cost[heaviest]))
                    heaviest = u;
            side_of[heaviest] = load[1] < load[0];
            load[side_of[heaviest]] += cost[heaviest];
            placed |= 1u << heaviest;
        }
    }
    if (call->from < DRONE_VOICES)
        side_of[call->from] = side_of[DRONE_STRING_VOICE];
    for (u = 0; u < DRONE_VOICES; u++)
        call->side_of[u] = (uint8_t)side_of[u];
    call->kick_side = (uint8_t)side_of[DRONE_VOICES];
}
/* each voice's controls in this call (d->call.voice): the controls' own, or, for a voice whose designed knobs have cables (c->knobs), its own copy of them with the targets its cabled knobs reach
 * applied again at the knobs' places that the cables move (design.h's design_apply_reached), the bank's outputs and the envelopes as this call has them. Before all that reads a voice's
 * controls (which voices run, the howls, the disruptors, the sides): a design moves its howl's MIX too */
static void design_apply_reached(const design_t *design, const uint8_t *place, const knob_mod_t (*mod)[KNOB_MODS], uint32_t freq, const int32_t *now, uint32_t reached,
                                 const drone_voice_controls_t *unmoved, drone_voice_controls_t *controls);
static void drone_knobs_run(drone_t *d, const drone_controls_t *c)
{
    drone_call_t *call = &d->call;
    uint32_t n;
    for (n = 0; n < DRONE_VOICES; n++) {
        const drone_knobs_t *knobs = &c->knobs[n];
        call->voice[n] = &c->voice[n];
        if (!knobs->design || !knobs->place || !knobs->mod || !knobs->unmoved)
            continue;
        d->knobbed[n] = c->voice[n];
        design_apply_reached(knobs->design, knobs->place, knobs->mod, knobs->freq, call->knob_now, knobs->reached, knobs->unmoved, &d->knobbed[n]);
        call->voice[n] = &d->knobbed[n];
    }
}
/* the sequencers' hits in this call, after the clock (`was`: the sources' outputs of the call before, for the cables onto their knobs): SEQ 1 .. 12, each the kick's law (kickseq_run) on
 * its own values, and the kick's own (drone_kick_hit: its hand hits too, at the first frame), each into drone_bank_t's seq_at and seq_hold for the TRIGGERs of the call. The thirteen's
 * values first, for the worker (kickseq_work), which fills their spare lists within the call's budget before they run under what it leaves. The main loop's picture of the SEQs is
 * given here when asked */
static void drone_seqs_run(drone_t *d, const drone_controls_t *c, const int32_t *was, uint32_t frames)
{
    drone_bank_t *bank = &d->bank;
    drone_call_t *call = &d->call;
    uint8_t value[DRONE_SEQS + 1u][KICKSEQ_NVALUE];     /* SEQ 1 .. 12's, then the kick's */
    kickseq_t *seq[DRONE_SEQS + 1u];
    uint32_t s, k;
    for (s = 0; s < DRONE_SEQS; s++) {
        drone_seq_values(c->seq[s], c->seq_mod[s], was, value[s]);
        seq[s] = &bank->seq[s];
    }
    drone_kickseq_values(&c->kick, was, value[DRONE_SEQS]);
    seq[DRONE_SEQS] = &d->kick.seq;
    kickseq_work(&bank->seq_budget, seq, value[0], DRONE_SEQS + 1u);
    for (s = 0; s < DRONE_SEQS; s++) {
        int32_t at;
        bank->seq_hold[s] = 0;
        at = kickseq_run(&bank->seq[s], &bank->seq_budget, value[s], bank->beats, bank->clock_phase, frames, &bank->seq_hold[s]);
        bank->seq_at[s] = (uint16_t)(at == KICKSEQ_NO_HIT ? 0 : at + 1);
        if (!bank->seq_view.wanted)
            continue;
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            bank->seq_view.value[s][k] = value[s][k];
        bank->seq_view.count[s] = bank->seq[s].count;
    }
    bank->seq_view.wanted = 0;
    call->kick_hold_frames = 0;
    call->kick_hit_at = drone_kick_hit(d, &c->kick, value[DRONE_SEQS], frames, &call->kick_hold_frames);     /* before the voices, as the duck starts at it; the kick runs after them */
    bank->seq_at[DRONE_SEQS] = (uint16_t)(call->kick_hit_at == KICK_NO_HIT ? 0 : call->kick_hit_at + 1);
    bank->seq_hold[DRONE_SEQS] = call->kick_hold_frames;
}
/* the bank's part of a call, in this order: the clock (from the sources of the call before), the sequencers (drone_seqs_run), the bank's LFOs (their TRIGGERs take the sequencers' hits of
 * this call), the envelopes (theirs take the sequencers' and the LFOs'), then the sources' outputs of this call for all that takes them after (call->knob_now): the voices, their designed
 * knobs, the kick. Always, the voices silent too: the screen follows them. Its parts' laps: SEQ, LFOS, ENVS */
static void drone_play_bank(drone_t *d, const drone_controls_t *c, uint32_t frames, uint32_t *stage_last)
{
    drone_call_t *call = &d->call;
    int32_t was[KNOB_FROM_END];
    uint32_t l, clock_step = drone_clock_run(&d->bank, c, was, frames);
    drone_seqs_run(d, c, was, frames);
    DRONE_PART_LAP(d, DRONE_PART_BANK_SEQ, *stage_last);
    drone_bank_lfos(&d->bank, c, was, clock_step, frames);
    call->knob_now[0] = 0;                      /* a cable from no source */
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        call->knob_now[KNOB_FROM_LFO + l] = d->bank.lfo[l].out;
    for (l = 0; l < DRONE_ENVS; l++)            /* the envelopes' levels of the call before, for the cables onto the envelopes (drone_env_run) */
        call->knob_now[KNOB_FROM_ENV + l] = d->bank.env[l].level >> 9;
    DRONE_PART_LAP(d, DRONE_PART_BANK_LFOS, *stage_last);
    drone_env_run(d, c, call->knob_now, drone_envs_used(d, c), frames);
    for (l = 0; l < DRONE_ENVS; l++)            /* and this call's, at its end, for all that takes them after: the voices, their designed knobs, the kick */
        call->knob_now[KNOB_FROM_ENV + l] = d->bank.env[l].level >> 9;
    DRONE_PART_LAP(d, DRONE_PART_BANK_ENVS, *stage_last);
}
/* the start of a call: all that the voices take as it is (the sides' sums cleared, the bank's part: drone_play_bank, the duck, the voices' designed knobs, which voices run, the howls, the
 * disruptors) and the sides (drone_sides_give), into d->call. The BANK stage */
static void drone_play_start(drone_t *d, const drone_controls_t *c, uint32_t frames)
{
    drone_call_t *call = &d->call;
    uint32_t i, n, l, stage_last = DRONE_STAGE_NOW();     /* the clock at the end of the stage before (DRONE_STAGE_LAP) */
    call->controls = c;
    call->frames = frames;
    for (n = 0; n < DRONE_SIDES; n++)
        for (i = 0; i < frames; i++)
            d->side[n].mix[2u * i] = d->side[n].mix[2u * i + 1u] = d->side[n].send[i] = d->side[n].send_reverb[i] = 0;
    DRONE_PART_LAP(d, DRONE_PART_BANK_CLEAR, stage_last);
    drone_play_bank(d, c, frames, &stage_last);
    drone_duck_run(d, c, call->kick_hit_at != KICK_NO_HIT, frames);
    DRONE_PART_LAP(d, DRONE_PART_BANK_DUCK, stage_last);
    drone_knobs_run(d, c);
    drone_runs(d);
    drone_howls_give(d, call->runs);
    for (n = 0; n < DRONE_VOICES; n++)
        call->voice_howl[n] = drone_howl_of(d, n);
    for (l = 0; l < DRONE_DISRUPTORS; l++)      /* a disruptor runs only for a voice that takes some and runs */
        for (n = 0; n < DRONE_VOICES; n++)
            if ((call->voice[n]->dis[l] & 127u) && call->runs[n]) {
                if (l == DRONE_DIS_NOISE)
                    drone_noise(&d->noise, c->dis[l], d->dis_out[l], frames);
                else if (l == DRONE_DIS_CHOP)
                    drone_chop(&d->chop, c->dis[l], d->dis_out[l], frames);
                else
                    drone_ring(&d->ring, c->dis[l], d->dis_out[l], frames);
                break;
            }
    drone_sides_give(d);
    DRONE_PART_LAP(d, DRONE_PART_BANK_PRE, stage_last);
    DRONE_STAGE_OF_PARTS(d, DRONE_STAGE_BANK, DRONE_PART_BANK_CLEAR, DRONE_PART_BANK_PRE);
}
/* a voice's disruptors before its chain, where it takes each: into its sound (NOISE: added to `wave`), its pitch (`bend` and `bend_depth`: one as it is, more than one
 * together in its side's `bend`, kept in a sample's range) or its filters' cutoffs (what it gives, in 1/256 of a step) */
static int32_t drone_voice_dis_in(const drone_t *d, drone_side_t *side, const drone_voice_controls_t *controls, int32_t *wave, uint32_t frames,
                                  const int16_t **bend, int32_t *bend_depth)
{
    int32_t cutoff_q8 = 0, benders = 0;
    uint32_t i, k;
    for (k = 0; k < DRONE_DISRUPTORS; k++) {    /* its amount of each disruptor, where it takes it */
        int32_t amount = controls->dis[k] & 127, to = controls->dis_to[k];
        if (!amount)
            continue;
        if (to == DRONE_TO_PITCH) {
            if (!benders++)
                *bend = d->dis_out[k], *bend_depth = amount;
        } else if (to == DRONE_TO_CUTOFF) {
            cutoff_q8 += (((drone_dis_now(k, d->dis_out[k], frames) * amount) >> 7) * (DRONE_DIS_CUTOFF_REACH * 256)) >> 15;
        } else if (k == DRONE_DIS_NOISE) {
            for (i = 0; i < frames; i++)
                wave[i] += (d->dis_out[k][i] * amount) >> 7;
        }
    }
    if (benders > 1) {
        for (i = 0; i < frames; i++) {
            int32_t sum = 0;
            for (k = 0; k < DRONE_DISRUPTORS; k++)
                if ((controls->dis[k] & 127) && controls->dis_to[k] == DRONE_TO_PITCH)
                    sum += (d->dis_out[k][i] * (controls->dis[k] & 127)) >> 7;
            side->bend[i] = (int16_t)drone_limited(sum, 32767);
        }
        *bend = side->bend;
        *bend_depth = 128;
    }
    return cutoff_q8;
}
/* a voice's three LFOs now (`lfo_now`), each with its speed and depth and what the LFOs' cables add (they carry the block before) and the bank; then they move one time a block */
static void drone_voice_lfos(drone_voice_t *v, const drone_voice_controls_t *controls, const int32_t *knob_now, int32_t *lfo_now, uint32_t frames)
{
    int32_t lfo_depth_q8 = drone_banked_q8(controls, knob_now, DRONE_BANKED_LFO_DEPTH, drone_banked_reach[DRONE_BANKED_LFO_DEPTH]);
    int32_t lfo_speed_q8 = drone_banked_q8(controls, knob_now, DRONE_BANKED_LFO_SPEED, drone_banked_reach[DRONE_BANKED_LFO_SPEED]);
    uint32_t l;
    for (l = 0; l < DRONE_LFOS; l++) {
        const uint8_t *lfo = controls->lfo[l];
        int32_t speed_q8 = drone_moved_q8(&drone_lfo_spec[DRONE_LFO_SPEED], lfo[DRONE_LFO_SPEED],
                                          drone_cabled_q8(v->lfo_was, controls->lfo_amount[l][DRONE_LFO_TO_SPEED],
                                                          drone_lfo_cable_reach[DRONE_LFO_TO_SPEED]) + lfo_speed_q8);
        int32_t depth_q8 = drone_moved_q8(&drone_lfo_spec[DRONE_LFO_DEPTH], lfo[DRONE_LFO_DEPTH],
                                          drone_cabled_q8(v->lfo_was, controls->lfo_amount[l][DRONE_LFO_TO_DEPTH],
                                                          drone_lfo_cable_reach[DRONE_LFO_TO_DEPTH]) + lfo_depth_q8);
        lfo_now[l] = drone_lfo_wave(lfo[DRONE_LFO_WAVE], v->lfo_phase[l]);
        if (depth_q8 < 127 * 256)
            lfo_now[l] = (lfo_now[l] * (depth_q8 >> 1)) >> 14;
        v->lfo_phase[l] += (drone_step_q8(speed_q8) >> 9) * frames;
    }
    for (l = 0; l < DRONE_LFOS; l++)
        v->lfo_was[l] = lfo_now[l];
}
/* a voice's disruptors into its sound, after its chain: the pulse cuts it, the sine multiplies it */
static void drone_voice_dis_out(const drone_t *d, const drone_voice_controls_t *controls, int32_t *wave, uint32_t frames)
{
    uint32_t i, k;
    for (k = DRONE_DIS_CHOP; k < DRONE_DISRUPTORS; k++) {
        int32_t amount = controls->dis[k] & 127;
        const int16_t *source = d->dis_out[k];
        if (!amount || controls->dis_to[k] == DRONE_TO_PITCH || controls->dis_to[k] == DRONE_TO_CUTOFF)
            continue;
        for (i = 0; i < frames; i++) {          /* a gain in 12 bits, as a level's: the sum of six oscillators has room */
            int32_t gain = k == DRONE_DIS_CHOP ? 4096 - (((32767 - source[i]) * amount) >> 10)
                                               : (128 - amount) * 32 + ((source[i] * amount) >> 10);
            wave[i] = (wave[i] * gain) >> 12;
        }
    }
}
/* a voice's end: its GAIN and sends with what its LFOs and the bank add, through drone_voice_out (its howl, its VCA) into its side's sums; the voice that the BOW takes keeps
 * its sound by its GAIN, for the BOW (drone_taken_by_gain) */
static void drone_voice_end(drone_t *d, drone_side_t *side, const drone_controls_t *c, uint32_t n, const int32_t *lfo_now, int32_t *wave, uint32_t frames)
{
    const drone_call_t *call = &d->call;
    const drone_voice_controls_t *controls = call->voice[n];   /* its knobs moved (drone_knobs_run) */
    drone_voice_t *v = &d->voice[n];
    param_spec_t level_spec = drone_param_spec[DRONE_LEVEL];
    int32_t level_q8;
    if (controls->level_log)                    /* a GAIN goes over 0 dB by its knob, and an LFO takes it no further */
        level_spec.top = (uint8_t)drone_fader_room(controls->param[DRONE_LEVEL]);
    level_q8 = drone_moved_q8(&level_spec, controls->param[DRONE_LEVEL], controls->level_fine     /* the fine part first, then the cables: the sum is held */
                              + drone_cabled_q8(lfo_now, controls->out_amount[DRONE_OUT_LEVEL], DRONE_OUT_REACH)
                              + drone_banked_q8(controls, call->knob_now, DRONE_BANKED_LEVEL, drone_banked_reach[DRONE_BANKED_LEVEL]));
    drone_voice_out(side, v, drone_voice_string(d, n), call->voice_howl[n], controls, wave, level_q8,
                    drone_moved_q8(&drone_send_spec, controls->send,
                                   controls->send_fine + drone_cabled_q8(lfo_now, controls->out_amount[DRONE_OUT_SEND], DRONE_OUT_REACH)),
                    drone_moved_q8(&drone_send_spec, controls->send_reverb,     /* an LFO's cable to the send moves the two */
                                   controls->send_reverb_fine + drone_cabled_q8(lfo_now, controls->out_amount[DRONE_OUT_SEND], DRONE_OUT_REACH)),
                    drone_duck_places_q8(d, c, controls->duck), drone_vca(d, side, v, controls, call->knob_now, frames), frames);
    if (n == call->taken_voice)
        drone_taken_by_gain(v, level_q8, controls->level_log, frames);
    v->taken = n == call->taken_voice && v->moving;     /* not one that has just faded out: it rests */
}
/* voice `n` in this call, `frames` of it, on the side `side`: its LFOs move one time a block, the glides make that smooth. It writes its own state (its voice, its howl, the string
 * for the BOW) and its side's rooms and sums alone */
static void drone_play_voice(drone_t *d, drone_side_t *side, const drone_controls_t *c, uint32_t n, uint32_t frames)
{
    const drone_call_t *call = &d->call;
    drone_voice_t *v = &d->voice[n];
    drone_string_t *string = drone_voice_string(d, n);
    const drone_voice_controls_t *controls = call->voice[n];   /* its knobs moved (drone_knobs_run) */
    const int32_t *knob_now = call->knob_now;
    int32_t lfo_now[DRONE_LFOS], *wave = side->one_voice, banked_q8[DRONE_SLOTS + 1u][DRONE_BLOCK_NPARAM], string_q8[DRONE_STRING_NCTL], loop_q8[DRONE_LOOP_NCTL];
    int32_t cutoff_q8, bend_depth = 0;          /* what the disruptors add to its filters' cutoffs, and how far they bend its pitch */
    uint8_t source[DRONE_SOURCE_NCTL];
    const int16_t *bend = 0;                    /* what bends its pitch: a disruptor, or more than one in one bend */
    const int16_t *taken = 0;                   /* what its string's loop takes of another voice (its SOURCE): its sound, this call's, as that voice is before it on its side */
    uint32_t from = call->from, i;
    if (!call->runs[n]) {                       /* silent, or muted and the BOW, heard, does not take it: it costs nothing */
        if (v->moving || v->level_q16) {       /* muted: it rests once, as a voice that is off, its fade at 0 too: it comes back as a voice turned on, from nothing */
            drone_voice_rest(v, string);
            v->level_q16 = 0;
        }
        return;
    }
    drone_bank_voice(controls, knob_now, banked_q8);
    if (string && drone_string_slot(controls->block) < DRONE_SLOTS) {     /* only the string takes them, and another voice's sound */
        drone_string_values(controls, knob_now, string_q8);
        drone_loop_values(controls, knob_now, loop_q8);
        drone_loop_select(&string->loop, from < DRONE_VOICES ? from + 1u : DRONE_LOOP_SELF);
        taken = from < DRONE_VOICES ? d->voice[from].sent : 0;
    }
    drone_voice_sources(controls, knob_now, source);
    for (i = 0; i < frames; i++)
        wave[i] = 0;
    drone_own_noise(v, controls, side->noise_out, wave, frames);
    cutoff_q8 = drone_voice_dis_in(d, side, controls, wave, frames, &bend, &bend_depth);
    drone_voice_lfos(v, controls, knob_now, lfo_now, frames);
    drone_fb_values(v, controls, knob_now);     /* before the chain, which takes the cable's being on from it */
    drone_chain(v, string, controls, lfo_now, wave, frames,
                cutoff_q8, bend, bend_depth, taken, banked_q8, string_q8, loop_q8, source, side);
    drone_voice_dis_out(d, controls, wave, frames);
    drone_band(v, controls, knob_now, wave, frames);       /* last: the band */
    drone_voice_end(d, side, c, n, lfo_now, wave, frames);
}
/* one side of a call (0 or 1, `which`): each voice that drone_sides_give gave it, in their order, then the kick if it has it, into its own room and sums
 * (d->side[which]). It reads what drone_play_start gave (d->call) and writes nothing the other side reads or writes: two cores can run the two at the same time.
 * `c` and `frames` are the call's (d->call has them too). They are arguments, not read from d->call, for the FM-1's speed: where every call gives the same
 * constants (&controls, DRONE_BLOCK_FRAMES), the compiler builds the frame loops for them, as it did for drone_play before the sides; read from memory, it can not.
 * A voice's stage is its time, and the side's ticks its whole time, from its own clock reads */
static void drone_play_side(drone_t *d, const drone_controls_t *c, uint32_t which, uint32_t frames)
{
    const drone_call_t *call = &d->call;
    drone_side_t *side = &d->side[which];
    uint32_t n, stage_last = DRONE_STAGE_NOW(), side_from = stage_last;
    for (n = 0; n < DRONE_VOICES; n++)
        if (call->side_of[n] == which) {
            drone_play_voice(d, side, c, n, frames);
            DRONE_STAGE_LAP(d, DRONE_STAGE_OP1 + n, stage_last);
        }
    if (call->kick_side == which) {             /* after its voices, into the same sums */
        drone_kick_run(d, side, &c->kick, call->knob_now, call->kick_hit_at, call->kick_hold_frames, frames, &stage_last);
        DRONE_STAGE_OF_PARTS(d, DRONE_STAGE_KICK, DRONE_PART_KICK_VALUES, DRONE_PART_KICK_OUT);
    }
    DRONE_SIDE_TICKS(d, which, side_from, stage_last);
}
/* the end of a call, once both sides are done: side 1's sums into side 0's (the voices and the kick together, as one side gives them: whole numbers added, in any order
 * the same), then the delay, the reverb, the output's sum, the DJ filter and the compressor. The sides' add is in the DELAY stage */
static void drone_play_end(drone_t *d, const drone_controls_t *c, int32_t *out, uint32_t frames)
{
    drone_side_t *sum = &d->side[0];
    const drone_side_t *other = &d->side[1];
    uint32_t i, stage_last = DRONE_STAGE_NOW();
    int32_t master = c->master > DRONE_MASTER_MAX ? (int32_t)DRONE_MASTER_MAX : (int32_t)c->master;
    for (i = 0; i < frames; i++) {
        sum->mix[2u * i] += other->mix[2u * i];
        sum->mix[2u * i + 1u] += other->mix[2u * i + 1u];
        sum->send[i] += other->send[i];
        sum->send_reverb[i] += other->send_reverb[i];
    }
    drone_delay(&d->delay, c->delay, sum->send, d->echo, frames);
    DRONE_STAGE_LAP(d, DRONE_STAGE_DELAY, stage_last);
    for (i = 0; i < frames; i++)                /* the delay first, the reverb second: the sends and their echoes go in */
        sum->send_reverb[i] += d->echo[i];
    drone_reverb(&d->reverb, c->reverb, sum->send_reverb, d->wet, frames);
    drone_glide_to(&d->reverb.back, (int32_t)c->reverb[DRONE_REVERB_RETURN] * 256, frames, !d->reverb.moving);
    d->reverb.moving = 1;
    DRONE_STAGE_LAP(d, DRONE_STAGE_REVERB, stage_last);     /* the echoes' sum into its send and its return's glide are the reverb's */
    for (i = 0; i < frames; i++) {
        /* the voices and the kick together as their sum is, above a full sample too: the compressor's ceiling brings it back (drone_compress); no bend here */
        int32_t back = DRONE_GLIDE(d->reverb.back);
        out[2u * i] = sum->mix[2u * i] + d->echo[i] + ((d->wet[2u * i] * back) >> 15);
        out[2u * i + 1u] = sum->mix[2u * i + 1u] + d->echo[i] + ((d->wet[2u * i + 1u] * back) >> 15);
    }
    drone_dj(&d->dj, c->dj_cut, c->dj_res, out, sum->one_voice, frames);
    if (drone_compress(&d->comp, &d->ahead, c->comp, out, frames, master))
        d->out_held = 1;
    DRONE_STAGE_LAP(d, DRONE_STAGE_END, stage_last);
}
/* a whole call: the start, the two sides, the end. On one core side 0, then side 1; with a runner (sides_run) the two at the same time on two cores: the same samples */
static void drone_play(drone_t *d, const drone_controls_t *c, int32_t *out, uint32_t frames)
{
    drone_play_start(d, c, frames);
    if (d->sides_run) {
        d->sides_run(d, c, frames);
    } else {
        drone_play_side(d, c, 0, frames);
        drone_play_side(d, c, 1, frames);
    }
    drone_play_end(d, c, out, frames);
}

/* the bank's picture while the engine is stopped and at its start (drone_stopping) */
static void drone_stop_bank_picture(drone_bank_t *bank, const drone_controls_t *c)
{
    uint32_t n;
    drone_bank_run(bank, c, 1);                 /* one frame from its start fills the picture: the knobs as they are now, each LFO where PHASE puts it */
    for (n = 0; n < DRONE_BANK_LFOS; n++)       /* and back to its start: PLAY finds what drone_init left */
        bank->lfo[n] = (drone_bank_lfo_t){ 0 };
    bank->clock_phase = bank->beats = 0;
}
/* the same for the envelopes: one frame from their start, with no cable moving them (the bank and the envelopes are at their start), and back to it */
static void drone_stop_env_picture(drone_t *d, const drone_controls_t *c)
{
    static const int32_t none[KNOB_FROM_END];
    uint32_t n;
    drone_env_run(d, c, none, 0, 1);
    for (n = 0; n < DRONE_ENVS; n++)
        d->bank.env[n] = (drone_env_t){ .level = 0 };
}

/* and the SEQs': each on its first step, its values as the knobs are */
static void drone_stop_seqs_picture(drone_seqs_view_t *view, const drone_controls_t *c)
{
    uint32_t s, k;
    for (s = 0; s < DRONE_SEQS; s++) {
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            view->value[s][k] = (uint8_t)kickseq_value(c->seq[s], k);
        view->value[s][KICKSEQ_STEPS] = (uint8_t)kickseq_steps(c->seq[s]);
        view->count[s] = 0;
    }
    view->wanted = 0;
}

/* no time in any stage, part or side (DRONE_STAGE_NOW) */
static void drone_ticks_clear(drone_t *d)
{
    uint32_t i;
    for (i = 0; i < DRONE_NSTAGE; i++)
        d->stage_ticks[i] = 0;
    for (i = 0; i < DRONE_NPART; i++)
        d->part_ticks[i] = 0;
    for (i = 0; i < DRONE_SIDES; i++)
        d->side_ticks[i] = 0;
}

/* STOP and PLAY. STOP (`c->stopped`) goes on rendering as before for DRONE_STOP_FRAMES frames, the sound times a straight line from full down to 0 (the
 * last frame of it is 0, the first is not changed; the line is a shift of the frame count, no divide). After it every call gives 0 and runs nothing: no
 * voice, kick, bank or effect, so the load is near 0. Once it is at its start, the pictures the main loop asks for are given: the kick sequencer's (its first step), and the
 * bank's (drone_stop_bank_picture: the LFO page draws its wave from it, and a knob turned in STOP must show).
 * The engine is put back to its start with drone_init once, in the call after DRONE_STOP_QUIET_CALLS whole calls of 0, and that call gives its 0 first:
 * drone_init clears about 250 KB and can take longer than a call, and an audio half that is late plays the old half again, so both halves must hold 0
 * by then. PLAY is then a new start, the same as a new engine to the sample, and the kick's hand hits counted while stopped are no hit. A PLAY before
 * the reset is done does it at once in its call, and plays from the start: two quick presses are a restart from the first beat */
static void drone_stopping(drone_t *d, const drone_controls_t *c, int32_t *out, uint32_t frames)
{
    drone_stop_t *s = &d->stop;
    uint32_t i;
    if (!c->stopped) {
        if (s->state != DRONE_STOP_CLEAN)
            drone_init(d);
        s->state = DRONE_STOP_NONE;
        drone_play(d, c, out, frames);
        return;
    }
    if (s->state == DRONE_STOP_NONE) {
        s->state = DRONE_STOP_FADING;
        s->fade_left = DRONE_STOP_FRAMES;
    }
    if (s->state == DRONE_STOP_FADING) {
        uint32_t fading = frames < s->fade_left ? frames : s->fade_left;
        drone_play(d, c, out, frames);
        for (i = 0; i < fading; i++) {          /* a gain of 256 .. 0 (q8): a 16-bit sample times 256 times 256 is below 2^31 */
            int32_t gain = (int32_t)(((s->fade_left - i - 1u) * 257u) >> 9);
            out[2u * i] = (out[2u * i] * gain) >> 8;
            out[2u * i + 1u] = (out[2u * i + 1u] * gain) >> 8;
        }
        for (i = fading; i < frames; i++)
            out[2u * i] = out[2u * i + 1u] = 0;
        s->fade_left = (uint16_t)(s->fade_left - fading);
        if (!s->fade_left) {
            s->state = DRONE_STOP_CUT;
            s->quiet_calls = 0;
        }
        return;
    }
    for (i = 0; i < 2u * frames; i++)
        out[i] = 0;
    drone_ticks_clear(d);                       /* nothing is rendered: no time went to any stage */
    if (s->state == DRONE_STOP_CUT) {
        if (s->quiet_calls < DRONE_STOP_QUIET_CALLS) {
            s->quiet_calls++;
        } else {
            drone_init(d);
            s->state = DRONE_STOP_CLEAN;
        }
    } else {                                    /* at its start: the pictures the main loop asks for */
        if (d->bank.view.wanted)
            drone_stop_bank_picture(&d->bank, c);
        if (d->bank.env_view.wanted)
            drone_stop_env_picture(d, c);
        if (d->kick.seq_view.wanted) {          /* the sequencer on its first step, its values as the knobs are: the bank is at its start */
            uint32_t n;
            for (n = 0; n < KICKSEQ_NVALUE; n++)
                d->kick.seq_view.value[n] = (uint8_t)kickseq_value(c->kick.seq, n);
            d->kick.seq_view.value[KICKSEQ_STEPS] = (uint8_t)kickseq_steps(c->kick.seq);
            d->kick.seq_view.count = 0;
            d->kick.seq_view.wanted = 0;
        }
        if (d->bank.seq_view.wanted)
            drone_stop_seqs_picture(&d->bank.seq_view, c);
    }
}

/* the audio interrupt's call: `frames` (1 .. DRONE_BLOCK_FRAMES) frames of the instrument into `out`. Playing costs one test more than drone_play */
static void drone_render(drone_t *d, const drone_controls_t *c, int32_t *out, uint32_t frames)
{
    if (!c->stopped && d->stop.state == DRONE_STOP_NONE)
        drone_play(d, c, out, frames);
    else
        drone_stopping(d, c, out, frames);
}

#include "design.h"                     /* the designed voices' knobs (drone_knobs_run): after all of this file, as design.h takes its controls */

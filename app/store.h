/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The saved values: what the SAVE button writes into the flash and a start reads back, so that the instrument
 * starts as it was saved. All the values the player sets are in it: each voice's style, frequency, knobs, disruptor
 * amounts and bank amounts, the mixer, the end of the chain, the disruptors, the bank's LFOs with their cables, and
 * the tempo, and which voices are muted (and a BOW's RING and BRIGHT, with their LFO amounts: layout 5; its BOUNCE: layout 6; its STRUCTURE: layout 7; its SYMPA and CHORD: layout 8; the global key, and TUNE in the place of CHORD: layout 9;
 * its loop, FEEDBACK, COMB, COMB FREQ, CUTOFF and RESONANCE: layout 10; the four SOURCE knobs of RUNGLER, METAL and FORMULA: layout 11; the kick, its knobs, its TRIG,
 * their amounts, its channel of the mixer and its mute: layout 12; five voices, OP4 and OP5 with OP1 to OP3, written packed: layout 13; the duck, each voice's amount and its four values: layout 14; the kick's sequencer, its fifteen values and the
 * LFOs' amounts onto its twelve knobs, in the place of its TRIG: layout 15; a BOW's SOURCE, in the place of the link's kind: layout 16; the BOW is OP5's alone: layout 17, the same bytes as 16, see store_styles_by_rule; the kick has a high-pass and no low-pass: layout 18, the same bytes as 17, see store_kick_from_filter; the kick has both cuts, a knob each, and every place of its record is a knob: layout 19, the same bytes as 18, see store_kick_from_18; a FLOOR's SPEED and GRIT are its MOV and its new GRIT: layout 20, the same bytes as 19, see store_floor_from_before; each style's memory of OP1 to OP4, its knobs, its GAIN and the LFO amounts onto them
 * that it keeps while the voice has another style (style.h: style_memory_t), at the values' end: layout 21; each voice's HOWL, its seven values, after them: layout 22; the fine part of each howl's PITCH, 1/128 semitone, after those: layout 23; each voice's four loop macros, a FLOOR's FBK, PTCH, GRIT and FLD, after
 * those: layout 24; the twelve envelopes' values and the LFOs' amounts onto them, then each voice's VCA, its level and the LFOs' and the envelopes' amounts onto it, after those: layout 25; each voice's designed knobs, its 64 places (design.h), after those, and the loop
 * macros' bytes 0, read no more (a design does what they did): layout 26; each voice's designed knobs' cables, three a knob (knob.h), after those: layout 27; the sequencers' new law
 * (seqlaw.h), the same bytes as 29, see store_values_from_29: layout 30). Not in it: the open page, the MASTER
 * knob (it has its own place).
 * The flash has two slots, the two sectors of the board's autosave area (bsp/docs/FLASH.md). A save goes into the
 * slot that does not hold the newest record, so a save that the power cuts leaves the one before it whole. A record
 * is taken only when its check is right: erased flash, a write cut short or a record of another layout are left, and
 * the instrument starts with its own values. A record of before is taken too: of V0.38 (layout 1, its voices with no
 * band), of layout 2 (no DJ filter; a synced LFO's RATIO was one of twelve), of layout 3 (no mutes), of layout 4 (no RING
 * and BRIGHT), of layout 5 (no BOUNCE), of layout 6 (no STRUCTURE), of layout 7 (no SYMPA, no CHORD), of layout 8 (no key; its CHORD is dropped), of layout 9 (no loop) and
 * of layout 10 (no SOURCE knobs), of layout 11 (no kick: it is at its start, not muted) of layout 12 (three voices: OP4 and OP5 are as at a start, muted), of layout 13 (no duck)
 * of layout 14 (no sequencer: a bank LFO hit the kick, its TRIG) of layout 15 (the voices' link: see store_link_to_source) and of layout 16 (a BOW on any voice: see store_styles_by_rule). Of layouts 12 to 18 the kick's cuts are
 * made from what the record has (store_kick_from_18, store_kick_from_filter): a layout 18's low-pass is open; a layout 12 to 17's FILTER is its HP or its LP, by the side it was on, and its rumble is dropped. A voice's level above 188 is held to 188 (DRONE_FADER_TOP) in a record of every layout.
 * Of layouts 1 to 19 each FLOOR has its MOV and its GRIT at 0 with no LFO on them (store_floor_from_before). Of layouts 1 to 20 every style's memory is all zeros (store_memories_at_start): no
 * style has values of its own yet, so a first turn keeps the values in hand as before, and the patch sounds as it did. Of layouts 1 to 21 every voice's howl is at its start (store_howls_at_start):
 * MIX 0, no howl, so the patch sounds as it did. Of layouts 1 to 22 every voice's fine PITCH is 0 (store_howl_fines_at_start): PITCH is its whole semitones, as it was. Of layouts 1 to 23 every voice's
 * loop macros are 0 (store_howl_macros_at_start): on a FLOOR, whose howl they set, the loop is off (MIX 0), and the player dials it again (Kevin, D20); on any other style they do nothing. Of layouts 1 to 24
 * every envelope is at its start, with no LFO on it, and every voice's VCA at 100 % with no amount onto it (store_envs_at_start): the patch sounds as it did. Of layouts 1 to 25 every voice's
 * designed knobs are at 0 (store_designs_at_start: a FLOOR, designed now, is dialed again), and a memory of FLOOR keeps its SPEED and GRIT from their start of now (store_floor_memories_from_25).
 * Of layouts 1 to 26 every designed knob has no cable (store_cables_at_start): the patch sounds as it did.
 * store_values_take gives its values, with each voice's band open, the DJ filter in its middle, each LFO's
 * ratio the one it was, all the voices muted, each voice's RING and BRIGHT at their start with no LFO on them, and its BOUNCE, its STRUCTURE, its loop and its four
 * SOURCE knobs at their start with no LFO on them, the key at C major, mode 1, the duck off (every voice's amount 0) with its four values at their start, and the kick's
 * sequencer at its start (store_seq_from_before) with no LFO on it, its HITS 4 when a TRIG LFO hit the kick and 0 when none did. SYMPA and TUNE have no knob since layout 10: a record of before has them at their start (SYMPA 0: the sympathetic
 * strings off) with no LFO on them, whatever it saved.
 * A BOW's PRESS (its TONE) of layout 5 is taken as it is, with no change: layout 5 was never released, and PRESS's meaning (the air below its middle) came after it.
 * store_values_at_start then makes the values a start takes: see it.
 * A record stays below byte 0xF00 of its sector: the update loader looks for its own records above that.
 *
 * Layout 27's record (store_record_t; layouts 13 to 26 are the same but for the last bytes of the values, the designed knobs' cables, the designed knobs, the envelopes and the VCAs, the loop macros, the fines of the howls' PITCH, the howls, and before them the styles' memories, the duck's and the sequencer's: they are at the values' end, so a record
 * of any of them is a prefix of them (STORE_VALUES_V13, STORE_VALUES_V14, STORE_VALUES_V20, STORE_VALUES_V21, STORE_VALUES_V22, STORE_VALUES_V23, STORE_VALUES_V24, STORE_VALUES_V25, STORE_VALUES_V26); layouts 16 to 20 have the same bytes, and layout 15 too, with the link's kind where the SOURCE is now) is all of that room: the header as before (magic, check, layout, count), then the values packed, then zeros to the room's end; the
 * check is of all of it. Five voices' values and their styles' memories are 18 KB, more than the room, but most of them are 0 (the LFO amounts and the memories above all), so they are packed by one rule
 * (store_pack): a byte that is not 0 is itself; a 0 byte is followed by a count, 1 .. 255, and the two stand for that many zeros. The packed values end where the values
 * are whole; a stream that ends before, or that says more than they hold, is no record. A save whose values do not pack into the room fails as a failed write
 * does (nothing is written, SAVE's light says it): only values with very many bytes that are not 0 can, more than STORE_NONZERO_FIT of them (36 memories with all their knobs and many LFO amounts set). */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "style.h"
#include "mixer.h"

#define STORE_SLOTS 2u
#define STORE_SLOT_AT(slot) (0xE5000u + (slot) * 0x1000u)      /* the flash offset of a slot */
#define STORE_SLOT_ROOM 0xF00u
#define STORE_MAGIC 0x4E445242u         /* "BRDN" */
#define STORE_KICK_KNOBS 8u             /* the places the record keeps for the kick's knobs and amounts: a knob each */
#define STORE_KICK_FILTER_PLACE 4u      /* layouts 12 to 17's FILTER, 0 .. 128, the middle 64: the high-pass HP's place since layout 18 */
#define STORE_KICK_RUMBLE_PLACE 3u      /* layouts 12 to 17's rumble: the low-pass LP's place since layout 19 */
_Static_assert(STORE_KICK_KNOBS == DRONE_KICK_TAIL && DRONE_KICK_NKNOB == STORE_KICK_KNOBS + 1u, "a place for each of the kick's knobs but TAIL (the ninth, layout 31), which has a field of its own");
/* a place of the record and a knob of the kick (DRONE_KICK_..), TAIL apart (kick_tail's field): CLICK, BODY and TEXTURE keep places 0 to 2, DRIVE place 7, HP the old FILTER's (4), LP the old rumble's (3),
 * HPQ and LPQ the places they had (6 and 5) */
static const int8_t store_kick_place[STORE_KICK_KNOBS] = {
    [DRONE_KICK_CLICK] = 0, [DRONE_KICK_BODY] = 1, [DRONE_KICK_TEXTURE] = 2, [DRONE_KICK_DRIVE] = 7,
    [DRONE_KICK_HP] = STORE_KICK_FILTER_PLACE, [DRONE_KICK_LP] = STORE_KICK_RUMBLE_PLACE, [DRONE_KICK_HPQ] = 6, [DRONE_KICK_LPQ] = 5,
};
static uint32_t store_kick_place_of(uint32_t knob)
{
    return (uint32_t)store_kick_place[knob];
}
/* ---- the bank's and the envelopes' values as layouts 1 to 28 had them (a bank LFO with no TRIGGER: DRONE_BANK_LSHIFT was its last value, DRONE_BANK_TO_RAND its last cable; an envelope
 * with its own sequencer): each record of those layouts keeps them so, and layout 29 keeps them so in its first part (store_values_t) ---- */
#define STORE_BANK_V28 20u              /* a bank LFO's values: RATE .. LSHIFT (drone.h's DRONE_BANK_...) */
#define STORE_BANK_CABLED_V28 16u       /* and its cables: DRONE_BANK_TO_RATE .. DRONE_BANK_TO_RAND */
_Static_assert(STORE_BANK_V28 == DRONE_BANK_LSHIFT + 1u && STORE_BANK_CABLED_V28 == DRONE_BANK_TO_RAND + 1u, "a bank LFO's values and cables of layout 28 are the first of now's");
#define STORE_BANK_TRIG (DRONE_BANK_NPARAM - STORE_BANK_V28)    /* its values since layout 29: TRIGGER, THRESH, SLOPE */
_Static_assert(DRONE_BANK_NCABLED - STORE_BANK_CABLED_V28 == STORE_BANK_TRIG, "a cable onto each of the three");
/* an envelope of layouts 25 to 28: its values in these places, each as its difference from its start (store_env_v28_start), and the cables onto the sixteen from ATTACK on (cable k onto place
 * STORE_V28_ATTACK + k) */
enum { STORE_V28_RATE, STORE_V28_RATIO, STORE_V28_SYNC, STORE_V28_ATTACK, STORE_V28_DECAY, STORE_V28_SUSTAIN, STORE_V28_RELEASE, STORE_V28_PROB, STORE_V28_STEPS, STORE_V28_TRIGS,
       STORE_V28_SHIFT, STORE_V28_LOOP, STORE_V28_NAP, STORE_V28_WAKE, STORE_V28_LSHIFT, STORE_V28_GATE, STORE_V28_PHASE, STORE_V28_PAD, STORE_V28_RAND, STORE_ENV_V28 };
#define STORE_ENV_CABLED_V28 16u
static const uint8_t store_env_v28_start[STORE_ENV_V28] = {
    [STORE_V28_RATE] = 40, [STORE_V28_RATIO] = 13, [STORE_V28_SYNC] = 1, [STORE_V28_ATTACK] = 34, [STORE_V28_DECAY] = 73, [STORE_V28_SUSTAIN] = 60, [STORE_V28_RELEASE] = 79,
    [STORE_V28_PROB] = 100, [STORE_V28_TRIGS] = 4, [STORE_V28_WAKE] = 1, [STORE_V28_GATE] = 50,
};
/* ---- a sequencer's fifteen values as layouts 15 to 29 had them (the law before seqlaw.h: the kick's sequencer of 2026-12-02, SEQ 1 .. 12 its copies): each record of those layouts
 * keeps them so, in these places, the kick's as they are and SEQ n's as their difference from these starts (store_seq_v29_start); store_values_from_29 makes them layout 30's ---- */
enum { STORE_V29_HITS, STORE_V29_BREAK, STORE_V29_ROLL, STORE_V29_GATE, STORE_V29_VARY, STORE_V29_PROB, STORE_V29_JITTER, STORE_V29_SWING,
       STORE_V29_STEPS, STORE_V29_SHIFT, STORE_V29_CURVE, STORE_V29_SPREAD, STORE_V29_NKNOB,
       STORE_V29_DIVISION = STORE_V29_NKNOB, STORE_V29_EVERY, STORE_V29_DICE, STORE_V29_NVALUE };
#define STORE_V29_STEPS_TOP 16u
#define STORE_V29_DIVISIONS 6u          /* the same six step lengths as LENGTH's (kickseq_per_beat) */
#define STORE_V29_GATE_STEP 16u         /* its GATE: so many places a step, a straight line */
/* each value's top, what a click moved it and the kick's start (its sequencer's at power-on) */
static const param_spec_t store_seq_v29_spec[STORE_V29_NVALUE] = {
    [STORE_V29_HITS] = { STORE_V29_STEPS_TOP, 1, 0 }, [STORE_V29_BREAK] = { 127, 4, 0 }, [STORE_V29_ROLL] = { 127, 4, 0 }, [STORE_V29_GATE] = { 127, 4, 0 },
    [STORE_V29_VARY] = { 127, 4, 0 }, [STORE_V29_PROB] = { 127, 4, 127 }, [STORE_V29_JITTER] = { 127, 4, 0 }, [STORE_V29_SWING] = { 127, 4, 0 },
    [STORE_V29_STEPS] = { STORE_V29_STEPS_TOP, 1, STORE_V29_STEPS_TOP }, [STORE_V29_SHIFT] = { STORE_V29_STEPS_TOP - 1u, 1, 0 },
    [STORE_V29_CURVE] = { 127, 4, 64 }, [STORE_V29_SPREAD] = { 127, 4, 0 },
    [STORE_V29_DIVISION] = { STORE_V29_DIVISIONS - 1u, 1, 3 }, [STORE_V29_EVERY] = { 4, 1, 1 }, [STORE_V29_DICE] = { 127, 1, 0 },
};
_Static_assert(STORE_V29_NVALUE == KICKSEQ_NVALUE && STORE_V29_NKNOB == KICKSEQ_NKNOB && STORE_V29_DIVISIONS == KICKSEQ_LENGTHS,
               "the same fifteen bytes and twelve knobs' cables a sequencer, and the same six step lengths");
static uint32_t store_seq_v29_start(uint32_t k)        /* SEQ n's start of layout 29: the kick's, but HITS 4 and GATE 32 (two steps) */
{
    return k == STORE_V29_HITS ? 4u : k == STORE_V29_GATE ? 32u : store_seq_v29_spec[k].start;
}

/* ---- layouts 13 to 27 (taken by store_values_take, then made a layout 28 set by store_values_from_27) ----
 * a play voice as the record has it: play_voice_t but its howl, which is at the values' end (layout 22), so that the voices of layouts 11 to 21 are as they were, byte for byte; its LFO
 * amounts in rows of twelve, as play_voice_t had them until layout 28 */
typedef struct {
    uint8_t bow_source;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_NKNOB];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_NBANKED][DRONE_BANK_LFOS];
} store_play_v27_t;
typedef struct {                        /* a style's memory as style_memory_t was until layout 28: the amounts in rows of twelve */
    uint8_t knob[PLAY_NKNOB];
    uint8_t gain;
    int8_t bank_amount[PLAY_NBANKED][DRONE_BANK_LFOS];
} store_memory_v27_t;
#define STORE_LOOP_MACROS_GONE 4u       /* a FLOOR's four loop macros, layouts 24 and 25 */
typedef struct {
    store_play_v27_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];        /* these: as drone_controls_t has them */
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];                /* the DJ filter's knobs (drone_dj_knob_spec). Layout 2 ended before it */
    uint8_t muted;                             /* bit n: voice n is muted. Layout 3 ended before it */
    uint8_t root, scale, mode;                 /* the global key (drone_key_t). Layout 8 ended before it */
    /* the kick: as drone_controls_t's `kick` has them (its knobs, its amounts), and its channel. Layout 11 ended before it; its mute is bit
     * MIXER_KICK of `muted` */
    uint8_t kick[STORE_KICK_KNOBS];
    uint8_t kick_hit_lfo;                      /* layouts 12 to 14: the bank LFO that hit the kick (its TRIG: 0 none, 1 .. 12), which store_seq_from_before reads. 0 from layout 15 */
    int8_t kick_amount[STORE_KICK_KNOBS][DRONE_BANK_LFOS];
    mixer_channel_t kick_mixer;
    /* the duck (layout 14): each voice's amount (0 OFF .. 127: drone_duck_db), beside the channels (the kick's has none: mixer_channel_t is in every older layout), and its four values.
     * They are the values' last bytes: the values of layout 13 are all before them (STORE_VALUES_V13) */
    uint8_t duck_amount[DRONE_VOICES];
    uint8_t duck[DRONE_DUCK_NPARAM];
    /* the kick's sequencer (layout 15): its fifteen values and the bank's amounts onto its twelve knobs, as drone_controls_t's `kick` has them. They are the values' last
     * bytes: the values of layout 14 are all before them (STORE_VALUES_V14) */
    uint8_t kick_seq[KICKSEQ_NVALUE];
    int8_t kick_seq_amount[KICKSEQ_NKNOB][DRONE_BANK_LFOS];
    /* each style's memory of OP1 to OP4 (layout 21; OP5 is the BOW and has none), as the instrument keeps it (play_style_set): a style never left is all zeros (no values of its own). They are the values'
     * last bytes: the values of layouts 15 to 20 are all before them (STORE_VALUES_V20) */
    store_memory_v27_t style_memory[DRONE_STRING_VOICE][STYLE_NSTYLE];
    /* each voice's howl (layout 22), each value kept as its difference from its start (the value XOR drone_howl_spec's start), so that a howl at its start is all zeros and packs into almost
     * nothing. They are the values' bytes before the last: the values of layout 21 are all before them (STORE_VALUES_V21) */
    uint8_t howl[DRONE_VOICES][DRONE_HOWL_NPARAM];
    /* each voice's fine PITCH (layout 23): the part of a semitone above its howl's whole semitones, 1/128 of one, as it is (0 is the howl's PITCH as it was), 0 when its PITCH is at its top. They are
     * the values' bytes before the last: the values of layout 22 are all before them (STORE_VALUES_V22) */
    uint8_t howl_fine[DRONE_VOICES];
    /* each voice's loop macros of layouts 24 and 25: a FLOOR's FBK, PTCH, GRIT and FLD, which a design does now (layout 26). Their place stays, so that the bytes after them are where those layouts
     * have them; a load does not read them, and a save writes 0. The values of layout 23 are all before them (STORE_VALUES_V23) */
    uint16_t loop_macro_gone[DRONE_VOICES][STORE_LOOP_MACROS_GONE];
    /* the envelopes (layout 25): each one's values as their difference from their start (a value XOR drone_env_spec's start: an envelope at its start is all zeros), and the bank's amounts onto
     * their sixteen knobs, as drone_controls_t has them; then each voice's VCA: its level as play_voice_t has it (100 less it: 0 is 100 %), the LFOs' and the envelopes' amounts onto it. They are the
     * values' last bytes: the values of layout 24 are all before them (STORE_VALUES_V24) */
    uint8_t env[DRONE_ENVS][STORE_ENV_V28];
    int8_t env_amount[DRONE_ENVS][STORE_ENV_CABLED_V28][DRONE_BANK_LFOS];
    uint8_t vca_less[DRONE_VOICES];
    int8_t vca_bank[DRONE_VOICES][DRONE_BANK_LFOS];
    int8_t vca_env[DRONE_VOICES][DRONE_ENVS];
    /* each voice's designed knobs (layout 26): its 64 places, 0 .. 127, as play_voice_t has them (0 at a start: all zeros pack into almost nothing). They are the values' last bytes: the values
     * of layout 25 are all before them (STORE_VALUES_V25) */
    uint8_t design_place[DRONE_VOICES][DESIGN_SLOTS];
    /* each voice's designed knobs' cables (layout 27): three a knob, as play_voice_t has them (none: { 0, 0 }, so a voice with no cable packs into almost nothing). They are the values' last
     * bytes: the values of layout 26 are all before them (STORE_VALUES_V26) */
    knob_mod_t design_mod[DRONE_VOICES][DESIGN_SLOTS][KNOB_MODS];
} store_values_v27_t;
#define STORE_LAYOUT 33u                /* a change to store_values_t, or to what one of its values means: the next
                                         * number, and a record of the old layout is left, or taken by store_values_take.
                                         * The mixer's selection (Kevin, 2026-12-22: "every time I want to change, I always have to redo the four I want") is layout 33: one byte at the values' end, the mask of
                                         * the strips the four knobs hold with no channel open, as its difference from its start (the mask XOR MIXER_PICK_START: 0 at its start). A layout 32 save (or older) has none,
                                         * and loads the start selection, OP1, OP2, OP3 and the kick; a stored mask that is no selection (store_pick_load) loads it too. A firmware of before does not read a layout 33
                                         * save: it is no record there (store_size).
                                         * Layout 33 is the mixer's SQUARE curve too (T-032 part 1; Kevin, 2026-12-22, his D1 "Yes": a curve with more control, "saved sends converted to the same loudness", D6
                                         * "SQUARE", D7 "Sends and LEVEL"): the same bytes, but a level's and a send's place mean another gain (mixer.h). A layout 32 save (or older) has each voice's level, the
                                         * kick's, each GAIN a style keeps and every send in the places of before, and loads them as the nearest places of the same loudness (store_mixer_from_32): within half a
                                         * place of the curve, under 0.2 dB from -30 dB up, up to 3 dB at the bottom, where a place of the curve is wider. A level over 0 dB stays as it was.
                                         * GLASS's feedback cable (Kevin, 2026-12-21: "remove the howl loop, but keep add a phase adjuster to the loop, so i can fine tune it. and the filter and the
                                         * polarity") is layout 32: each voice's cable's TIME, CUTOFF, RESONANCE, POLARITY and FILTER (each XOR its start) and their cables, at the values' end. A layout 31 save
                                         * (or older) has none, and loads with the five at their start, no cable: the cable as GLASS had it. A GLASS voice no longer plays its HOWL (its values stay the
                                         * voice's, heard on another style). A firmware of before it does not read a layout 32 save: it is no record there (store_size).
                                         * The kick's TAIL (Kevin, 2026-12-21) is layout 31: two new fields at the values' end (kick_tail and its three cables). A layout 30 (or 29) save has none, and loads with TAIL
                                         * at its start, 100 % of the gate (50), no cable. A firmware of before TAIL does not read a layout 31 save: it is no record there (store_size).
                                         * PHASE (the sequencers' byte 7, the gate curve's turn: Kevin, 2026-12-20) does not make a layout: the byte was free, so every layout 30
                                         * record has 0 there (no knob and no cable could reach it), and PHASE 0 is the curve as it was: each save plays as before. The firmware
                                         * of before PHASE reads a save with a PHASE and ignores it (the top of that byte there is 0).
                                         * STEPS and HITS stop at 64 (Kevin, 2026-12-20: "Limit seq length at 64") and that is no layout either: the bytes are the same, and a saved STEPS or
                                         * HITS above 64 (saved by an earlier build) is kept as it is and plays as 64 (seqlaw_value holds each value at its top). A layout 29 record's STEPS and
                                         * HITS were 16 at most: they come out inside it, and the cables onto them are scaled to the 64 steps of the new travel (store_seq_cables_from_29) */
/* ---- layout 28 (Kevin's plan of 2026-12-17, step 2: every knob's twelve LFO amounts are its three cables, knob.h), the first part of store_values_t, then layout 29's ----
 * The same values as layout 27, in the same order, each row of twelve amounts (a voice's, a style memory's, the VCA's two, the kick's, its sequencer's, the bank's, the tempo's, the
 * envelopes') as its knob's three cables, two bytes each: the source, then the amount. A play voice is play_voice_t up to its howl, byte for byte */
typedef struct {
    uint8_t bow_source;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_NKNOB];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    knob_mod_t banked_mod[PLAY_NBANKED][KNOB_MODS];
} store_play_t;
_Static_assert(sizeof(store_play_t) == offsetof(play_voice_t, howl) && offsetof(store_play_t, freq) == offsetof(play_voice_t, freq)
               && offsetof(store_play_t, knob) == offsetof(play_voice_t, knob) && offsetof(store_play_t, dis) == offsetof(play_voice_t, dis)
               && offsetof(store_play_t, dis_to) == offsetof(play_voice_t, dis_to) && offsetof(store_play_t, banked_mod) == offsetof(play_voice_t, banked_mod),
               "a saved play voice is play_voice_t up to its howl, byte for byte");
typedef struct {
    store_play_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    knob_mod_t bank_mod[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][KNOB_MODS];
    knob_mod_t tempo_mod[KNOB_MODS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
    uint8_t root, scale, mode;
    uint8_t kick[STORE_KICK_KNOBS];
    uint8_t kick_hit_lfo;                      /* layouts 12 to 14's TRIG (store_seq_from_before reads it); 0 since layout 15 */
    knob_mod_t kick_mod[STORE_KICK_KNOBS][KNOB_MODS];
    mixer_channel_t kick_mixer;
    uint8_t duck_amount[DRONE_VOICES];
    uint8_t duck[DRONE_DUCK_NPARAM];
    uint8_t kick_seq[KICKSEQ_NVALUE];
    knob_mod_t kick_seq_mod[KICKSEQ_NKNOB][KNOB_MODS];
    style_memory_t style_memory[DRONE_STRING_VOICE][STYLE_NSTYLE];
    uint8_t howl[DRONE_VOICES][DRONE_HOWL_NPARAM];
    uint8_t howl_fine[DRONE_VOICES];
    uint16_t loop_macro_gone[DRONE_VOICES][STORE_LOOP_MACROS_GONE];    /* layouts 24 and 25's; 0 since */
    uint8_t env_v28[DRONE_ENVS][STORE_ENV_V28];                         /* layouts 25 to 28's envelopes, with their sequencer: store_values_from_28 reads them; a save of layout 29 writes 0 */
    knob_mod_t env_mod_v28[DRONE_ENVS][STORE_ENV_CABLED_V28][KNOB_MODS];
    uint8_t vca_less[DRONE_VOICES];
    knob_mod_t vca_mod[DRONE_VOICES][KNOB_MODS];
    uint8_t design_place[DRONE_VOICES][DESIGN_SLOTS];
    knob_mod_t design_mod[DRONE_VOICES][DESIGN_SLOTS][KNOB_MODS];
    /* layout 29 (Kevin, 2026-12-18: the envelopes' sequencers become SEQ 1 .. 12, and the envelopes and the bank's LFOs have a TRIGGER), after all of layout 28's, so that a record of layout 28 is
     * the start of one of this layout (STORE_VALUES_V28). Each value as its difference from its start (a value XOR its start: values at their start are all zeros): each bank LFO's TRIGGER,
     * THRESH and SLOPE (bank_trig, DRONE_BANK_TRIGGER on) and their cables, the envelopes' eleven values (drone_env_start) and their cables, SEQ 1 .. 12's fifteen (drone_seq_start) and the
     * cables onto their twelve knobs */
    uint8_t bank_trig[DRONE_BANK_LFOS][STORE_BANK_TRIG];
    knob_mod_t bank_trig_mod[DRONE_BANK_LFOS][STORE_BANK_TRIG][KNOB_MODS];
    uint8_t env[DRONE_ENVS][DRONE_ENV_NPARAM];
    knob_mod_t env_mod[DRONE_ENVS][DRONE_ENV_NCABLED][KNOB_MODS];
    uint8_t seq[DRONE_SEQS][KICKSEQ_NVALUE];
    knob_mod_t seq_mod[DRONE_SEQS][KICKSEQ_NKNOB][KNOB_MODS];
    /* layout 31 (Kevin, 2026-12-21: the kick's TAIL), after all of layout 30's, so that a record of layout 29 or 30 is the start of one of this layout (STORE_VALUES_V30): the kick's TAIL as its
     * difference from its start (the value XOR drone_kick_spec's start, 50: at its start it is 0, as the SEQs' and the envelopes' values) and its three cables */
    uint8_t kick_tail;
    knob_mod_t kick_tail_mod[KNOB_MODS];
    /* layout 32 (Kevin, 2026-12-21: GLASS's feedback cable), after all of layout 31's, so that a record of layout 31 is the start of one of this layout (STORE_VALUES_V31): each voice's cable's
     * five knobs (play_voice_t's fb_time ..; FILTER since Macro Craft's Draft 49), each as its difference from its start (the value XOR its start: at their start they are 0), and their cables */
    uint16_t fb_time[DRONE_VOICES];
    uint8_t fb_cutoff[DRONE_VOICES], fb_resonance[DRONE_VOICES], fb_polarity[DRONE_VOICES], fb_filter[DRONE_VOICES];
    knob_mod_t fb_mod[DRONE_VOICES][DRONE_FB_NKNOB][KNOB_MODS];
    /* layout 33 (Kevin, 2026-12-22: the mixer's selection), after all of layout 32's, so that a record of layout 32 is the start of one of this layout (STORE_VALUES_V32): the mask of the strips the
     * four knobs hold with no channel open, as its difference from its start (mixer.h's MIXER_PICK_START; 0: the start one) */
    uint8_t mixer_pick;
} store_values_t;
/* layout 32's values: all of these before the selection, 15944 bytes with no padding at their end (the byte after them is the selection's, and the struct's one byte of padding is the
 * last): store_values_take sets every byte after them to 0, the selection at its start */
#define STORE_VALUES_V32 offsetof(store_values_t, mixer_pick)
_Static_assert(STORE_VALUES_V32 == 15944u && STORE_VALUES_V32 == offsetof(store_values_t, fb_mod) + sizeof ((store_values_t *)0)->fb_mod,
               "layout 32's record is the 15944 bytes it was written with, its fb_mod the last");
/* layout 31's values: all of these before the cable's five, 15764 bytes with no padding at their end: store_values_take sets every byte after them to 0, the five at their start */
#define STORE_VALUES_V31 offsetof(store_values_t, fb_time)
_Static_assert(STORE_VALUES_V31 == 15764u && STORE_VALUES_V31 == offsetof(store_values_t, kick_tail_mod) + sizeof ((store_values_t *)0)->kick_tail_mod,
               "layout 31's record is the 15764 bytes it was written with, its kick_tail_mod the last");
/* layouts 29 and 30's values: all of these before TAIL's cables (layout 30 has the bytes of layout 29: what the sequencers' mean changed), with the one byte of padding their struct had at its
 * end (its size was even, for TEMPO): TAIL's byte now. 15758 bytes; store_values_first sets TAIL to its start and every byte after them to 0 */
#define STORE_VALUES_V30 offsetof(store_values_t, kick_tail_mod)
_Static_assert(STORE_VALUES_V30 == 15758u && offsetof(store_values_t, kick_tail) == STORE_VALUES_V30 - 1u, "layout 30's record is the 15758 bytes it was written with, its last byte (padding) TAIL's now");
/* layout 28's values: all of these before layout 29's, with the one byte of padding its struct had at its end (its size was even, for TEMPO) */
#define STORE_VALUES_V28 ((offsetof(store_values_t, bank_trig) + 1u) & ~1u)
/* layout 13's values: all of these before the duck, with the one byte of padding the struct had at its end (its size was even, for TEMPO): it is the duck's first byte now,
 * and store_values_take sets the duck after it */
#define STORE_VALUES_V13 ((offsetof(store_values_v27_t, duck_amount) + 1u) & ~1u)
/* layout 14's values: all of these before the sequencer, with its one byte of padding at the end in the same way */
#define STORE_VALUES_V14 ((offsetof(store_values_v27_t, kick_seq) + 1u) & ~1u)
/* layouts 15 to 20's values: all of these before the styles' memories, with the one byte of padding at the end in the same way (its first byte now: store_values_take empties the memories) */
#define STORE_VALUES_V20 ((offsetof(store_values_v27_t, style_memory) + 1u) & ~1u)
/* layout 21's values: all of these before the howls, with the one byte of padding at the end in the same way (its first byte now: store_values_take puts the howls at their start) */
#define STORE_VALUES_V21 ((offsetof(store_values_v27_t, howl) + 1u) & ~1u)
/* layout 22's values: all of these before the fines, with the one byte of padding at the end in the same way (the first fine's place now: store_values_take sets the fines to 0) */
#define STORE_VALUES_V22 ((offsetof(store_values_v27_t, howl_fine) + 1u) & ~1u)
/* layout 23's values: all of these before the loop macros, with the one byte of padding at the end in the same way (the first place's low byte now: store_values_take sets the places to 0) */
#define STORE_VALUES_V23 ((offsetof(store_values_v27_t, loop_macro_gone) + 1u) & ~1u)
/* layout 24's values: all of these before the envelopes (the loop macros end on an even byte: no padding) */
#define STORE_VALUES_V24 ((offsetof(store_values_v27_t, env) + 1u) & ~1u)
/* layout 25's values: all of these before the designed knobs, with the one byte of padding at the end in the same way (the first place now: store_values_take sets the places to 0) */
#define STORE_VALUES_V25 ((offsetof(store_values_v27_t, design_place) + 1u) & ~1u)
/* layout 26's values: all of these before the cables, with the one byte of padding at the end in the same way (the first cable's source now: store_values_take empties the cables) */
#define STORE_VALUES_V26 ((offsetof(store_values_v27_t, design_mod) + 1u) & ~1u)
/* layout 27's values: all of them */
#define STORE_VALUES_V27 sizeof(store_values_v27_t)
_Static_assert(sizeof(knob_mod_t) == 2u && offsetof(knob_mod_t, amount) == 1u, "a cable is two bytes in the record: its source, then its amount");
_Static_assert(DRONE_VOICES <= MIXER_KICK && MIXER_KICK < 8, "the mutes are a byte: the voices', then the kick's");

/* layout 12: three voices, OP1 to OP3, and their channels; all after them is as now (store_take_after_voices). Layouts 1 to 11 had three voices too */
#define STORE_V12_VOICES 3u
typedef struct {
    store_play_v27_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
    uint8_t root, scale, mode;
    uint8_t kick[STORE_KICK_KNOBS];
    uint8_t kick_hit_lfo;
    int8_t kick_amount[STORE_KICK_KNOBS][DRONE_BANK_LFOS];
    mixer_channel_t kick_mixer;
} store_values_v12_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v12_t values;
} store_record_v12_t;
_Static_assert(offsetof(store_values_v12_t, reverb) == offsetof(store_values_v12_t, mixer) + STORE_V12_VOICES * sizeof(mixer_channel_t)
               && sizeof(store_values_v12_t) - offsetof(store_values_v12_t, reverb) == STORE_VALUES_V13 - offsetof(store_values_v27_t, reverb)
               && offsetof(store_values_v12_t, tempo) - offsetof(store_values_v12_t, reverb) == offsetof(store_values_v27_t, tempo) - offsetof(store_values_v27_t, reverb)
               && offsetof(store_values_v12_t, kick_mixer) - offsetof(store_values_v12_t, reverb) == offsetof(store_values_v27_t, kick_mixer) - offsetof(store_values_v27_t, reverb),
               "after the voices' channels, layout 12's values are as now, byte for byte");
#define STORE_VALUES_V11 offsetof(store_values_v12_t, kick)    /* layout 11's values: all of layout 12's before the kick */

/* layout 10: a play voice had 20 knobs and 22 amounts (no SOURCE knobs); all after the voices is as now */
typedef struct {
    uint8_t old_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_RESONANCE + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_RESONANCE + 1][DRONE_BANK_LFOS];
} store_play_v10_t;
typedef struct {
    store_play_v10_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
    uint8_t root, scale, mode;
} store_values_v10_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v10_t values;
} store_record_v10_t;
_Static_assert(offsetof(store_values_v10_t, mode) - offsetof(store_values_v10_t, mixer) == offsetof(store_values_v12_t, mode) - offsetof(store_values_v12_t, mixer),
               "all after the voices, up to the kick, is as layout 10 has it");

/* layouts 8 and 9: a play voice had 15 knobs and 17 amounts (no loop); layout 9's values are all after the voices as now */
typedef struct {
    uint8_t old_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_SYMPA + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_SYMPA + 1][DRONE_BANK_LFOS];
} store_play_v9_t;
typedef struct {
    store_play_v9_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
    uint8_t root, scale, mode;
} store_values_v9_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v9_t values;
} store_record_v9_t;
_Static_assert(offsetof(store_values_v9_t, mode) - offsetof(store_values_v9_t, mixer) == offsetof(store_values_v12_t, mode) - offsetof(store_values_v12_t, mixer)
               && offsetof(store_values_v9_t, root) - offsetof(store_values_v9_t, mixer) == offsetof(store_values_v12_t, root) - offsetof(store_values_v12_t, mixer),
               "all after the voices, up to the kick, is as layout 9 has it");
#define STORE_VALUES_V8 offsetof(store_values_v9_t, root)   /* layout 8's values: all of layout 9's before the key */

/* layout 8: all as layout 9, but for the key (a voice's TUNE was its CHORD: 0 .. 7) */
typedef struct {
    store_play_v9_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
} store_values_v8_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v8_t values;
} store_record_v8_t;
_Static_assert(offsetof(store_values_v8_t, muted) + 1u == STORE_VALUES_V8 && offsetof(store_values_v8_t, mixer) == offsetof(store_values_v9_t, mixer),
               "all before the key is as layout 8 has it");

/* layouts 2, 3 and 4: a play voice had 9 knobs and 11 amounts (no RING, no BRIGHT); all after the voices is as the layout has it */
typedef struct {
    uint8_t old_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_LP + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_LP + 1][DRONE_BANK_LFOS];
} store_play_v4_t;
typedef struct {                               /* layouts 2 to 4's values: store_values_v27_t with those voices */
    store_play_v4_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];                /* layout 2 ended before it */
    uint8_t muted;                             /* layout 3 ended before it */
} store_values_v4_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v4_t values;
} store_record_v4_t;
_Static_assert(sizeof(store_values_v4_t) - offsetof(store_values_v4_t, mixer) == sizeof(store_values_v8_t) - offsetof(store_values_v8_t, mixer)
               && offsetof(store_values_v4_t, dj) - offsetof(store_values_v4_t, mixer) == offsetof(store_values_v8_t, dj) - offsetof(store_values_v8_t, mixer)
               && offsetof(store_values_v4_t, muted) - offsetof(store_values_v4_t, mixer) == offsetof(store_values_v8_t, muted) - offsetof(store_values_v8_t, mixer),
               "all after the voices is as layout 4 has it");
/* layout 5: a play voice had 11 knobs and 13 amounts (no BOUNCE); all after the voices is as layout 4 has it */
typedef struct {
    uint8_t old_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_BRIGHT + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_BRIGHT + 1][DRONE_BANK_LFOS];
} store_play_v5_t;
typedef struct {
    store_play_v5_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
} store_values_v5_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v5_t values;
} store_record_v5_t;
_Static_assert(sizeof(store_values_v5_t) - offsetof(store_values_v5_t, mixer) == sizeof(store_values_v8_t) - offsetof(store_values_v8_t, mixer),
               "all after the voices is as layout 5 has it");
/* layout 6: a play voice had 12 knobs and 14 amounts (no STRUCTURE); all after the voices is as layout 5 has it */
typedef struct {
    uint8_t old_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_BOUNCE + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_BOUNCE + 1][DRONE_BANK_LFOS];
} store_play_v6_t;
typedef struct {
    store_play_v6_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
} store_values_v6_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v6_t values;
} store_record_v6_t;
_Static_assert(sizeof(store_values_v6_t) - offsetof(store_values_v6_t, mixer) == sizeof(store_values_v8_t) - offsetof(store_values_v8_t, mixer),
               "all after the voices is as layout 6 has it");
/* layout 7: a play voice had 13 knobs and 15 amounts (no SYMPA, no CHORD); all after the voices is as layout 6 has it */
typedef struct {
    uint8_t old_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_STRUCTURE + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_STRUCTURE + 1][DRONE_BANK_LFOS];
} store_play_v7_t;
typedef struct {
    store_play_v7_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
} store_values_v7_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v7_t values;
} store_record_v7_t;
_Static_assert(sizeof(store_values_v7_t) - offsetof(store_values_v7_t, mixer) == sizeof(store_values_v8_t) - offsetof(store_values_v8_t, mixer),
               "all after the voices is as layout 7 has it");
#define STORE_VALUES_V2 offsetof(store_values_v4_t, dj)     /* layout 2's values: all of these before the DJ filter */
#define STORE_VALUES_V3 offsetof(store_values_v4_t, muted)  /* layout 3's: all of these before the mutes */
#define STORE_VALUES_V4 sizeof(store_values_v4_t)           /* layout 4's: all */

/* a slot as the flash has it: a record of this layout, or of layouts 13 to 22, fills it (its values packed, then zeros), one of an older layout is shorter */
#define STORE_PACKED_ROOM (STORE_SLOT_ROOM - 16u)     /* after the header's four words */
typedef struct {
    uint32_t magic, check;              /* the check is of all that follows it */
    uint32_t layout, count;             /* the count: one more at each save, so the highest is the newest */
    uint8_t values[STORE_PACKED_ROOM];  /* this layout's: packed (store_pack), then zeros; an older layout's: as it has them (store_values_v12_t ...) */
} store_record_t;
_Static_assert(sizeof(store_record_t) == STORE_SLOT_ROOM && sizeof(store_record_v12_t) <= STORE_SLOT_ROOM, "a record fits in a slot");
/* the most bytes `nonzero` bytes that are not 0 can pack into: each one alone between two runs of zeros (a run is 2 bytes), and the zeros left in the last run, 2 bytes
 * each 255. With no more than STORE_NONZERO_FIT bytes that are not 0, the values always fit; one more each alone does not */
#define STORE_PACKED_WORST(nonzero) ((nonzero) + 2u * ((nonzero) + (sizeof(store_values_t) - 2u * (nonzero) + 254u) / 255u))
#define STORE_NONZERO_FIT 1239u
_Static_assert(STORE_PACKED_WORST(STORE_NONZERO_FIT) <= STORE_PACKED_ROOM && STORE_PACKED_WORST(STORE_NONZERO_FIT + 1u) > STORE_PACKED_ROOM,
               "STORE_NONZERO_FIT bytes that are not 0 always fit, and no more");

/* layout 1, V0.38's: a play voice had 6 knobs and 8 amounts (no band); all after the voices is as now */
typedef struct {
    uint8_t old_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_OWN + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_OWN + 1][DRONE_BANK_LFOS];
} store_play_v1_t;
typedef struct {
    store_play_v1_t play[STORE_V12_VOICES];
    mixer_channel_t mixer[STORE_V12_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][STORE_BANK_V28];
    int8_t bank_amount[DRONE_BANK_LFOS][STORE_BANK_CABLED_V28][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
} store_values_v1_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v1_t values;
} store_record_v1_t;
_Static_assert(sizeof(store_values_v1_t) - offsetof(store_values_v1_t, mixer) == STORE_VALUES_V2 - offsetof(store_values_v4_t, mixer),
               "all after the voices, up to the DJ filter, is as layout 1 has it");
/* layout 2's record: the header and its values, 3068 bytes */
#define STORE_RECORD_V2 ((offsetof(store_record_t, values) + STORE_VALUES_V2 + 3u) & ~3u)
/* layout 3's record, and layout 4's: the header and their values */
#define STORE_RECORD_V3 ((offsetof(store_record_t, values) + STORE_VALUES_V3 + 3u) & ~3u)
#define STORE_RECORD_V4 ((offsetof(store_record_t, values) + STORE_VALUES_V4 + 3u) & ~3u)
/* layout 11's record: the header and its values, 3656 bytes */
#define STORE_RECORD_V11 ((offsetof(store_record_v12_t, values) + STORE_VALUES_V11 + 3u) & ~3u)

/* CRC-32 (0xEDB88320) of a record of `size` bytes: of its layout, its count and its values */
static uint32_t store_crc(const void *record, uint32_t size)
{
    const uint8_t *byte = (const uint8_t *)record + 2u * sizeof(uint32_t), *end = (const uint8_t *)record + size;
    uint32_t crc = 0xFFFFFFFFu, bit;
    for (; byte < end; byte++)
        for (crc ^= *byte, bit = 0; bit < 8u; bit++)
            crc = crc >> 1 ^ (crc & 1u ? 0xEDB88320u : 0u);
    return ~crc;
}
static uint32_t store_size(uint32_t layout)     /* a record's bytes in a layout; 0: a layout not known */
{
    return layout == STORE_LAYOUT || layout == 32u || layout == 31u || layout == 30u || layout == 29u || layout == 28u || layout == 27u || layout == 26u || layout == 25u || layout == 24u || layout == 23u || layout == 22u || layout == 21u || layout == 20u || layout == 19u || layout == 18u || layout == 17u || layout == 16u || layout == 15u || layout == 14u || layout == 13u ? sizeof(store_record_t) : layout == 12u ? sizeof(store_record_v12_t) : layout == 11u ? STORE_RECORD_V11 : layout == 10u ? sizeof(store_record_v10_t) : layout == 9u ? sizeof(store_record_v9_t) : layout == 8u ? sizeof(store_record_v8_t) : layout == 7u ? sizeof(store_record_v7_t) : layout == 6u ? sizeof(store_record_v6_t) : layout == 5u ? sizeof(store_record_v5_t) : layout == 4u ? STORE_RECORD_V4 : layout == 3u ? STORE_RECORD_V3 : layout == 2u ? STORE_RECORD_V2 : layout == 1u ? sizeof(store_record_v1_t) : 0u;
}
/* `size` bytes of `values` packed into `packed` (of `room` bytes): a byte that is not 0 is itself; a run of 0 bytes is a 0 and its count, 1 .. 255, a run longer than
 * that is cut in pieces of 255. The packed bytes' count, or 0: they do not fit in the room */
static uint32_t store_pack(const void *values, uint32_t size, uint8_t *packed, uint32_t room)
{
    const uint8_t *byte = values;
    uint32_t at = 0, i = 0, run;
    while (i < size) {
        if (byte[i]) {
            if (at >= room)
                return 0;
            packed[at++] = byte[i++];
            continue;
        }
        for (run = 0; i < size && !byte[i] && run < 255u; i++)
            run++;
        if (at + 2u > room)
            return 0;
        packed[at++] = 0;
        packed[at++] = (uint8_t)run;
    }
    return at;
}
/* the packed bytes back into `size` bytes of `values` (none: `values` 0, a check only). 1: they are whole, the values exactly, within the room; 0: they end before,
 * a run goes past the values' end, or a run's count is 0. It never reads past the room nor writes past the values */
static int store_unpack(const uint8_t *packed, uint32_t room, void *values, uint32_t size)
{
    uint8_t *byte = values;
    uint32_t at = 0, i = 0, run;
    while (i < size) {
        if (at >= room)
            return 0;
        if (packed[at]) {
            if (byte)
                byte[i] = packed[at];
            i++;
            at++;
            continue;
        }
        if (at + 1u >= room)
            return 0;
        run = packed[at + 1u];
        if (!run || run > size - i)
            return 0;
        for (; run; run--, i++)
            if (byte)
                byte[i] = 0;
        at += 2u;
    }
    return 1;
}

/* make the record, with `values` packed in it, the save number `count`. 0: the values do not pack into the room, and the record is no saved one (nothing to write) */
static int store_seal(store_record_t *record, const store_values_t *values, uint32_t count)
{
    uint32_t size = store_pack(values, sizeof *values, record->values, sizeof record->values), i;
    if (!size) {
        record->magic = 0;
        return 0;
    }
    for (i = size; i < sizeof record->values; i++)
        record->values[i] = 0;
    record->magic = STORE_MAGIC;
    record->layout = STORE_LAYOUT;
    record->count = count;
    record->check = store_crc(record, sizeof *record);
    return 1;
}

static int store_valid(const store_record_t *record)    /* of this layout or of layout 13 to 32 (its values whole when unpacked), or of layout 1 to 12 */
{
    uint32_t size = store_size(record->layout);
    return record->magic == STORE_MAGIC && size && record->check == store_crc(record, size)
           && (record->layout != STORE_LAYOUT || store_unpack(record->values, sizeof record->values, 0, sizeof(store_values_t)))
           && (record->layout != 32u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V32))
           && (record->layout != 31u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V31))
           && ((record->layout != 30u && record->layout != 29u) || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V30))
           && (record->layout != 28u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V28))
           && (record->layout != 27u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V27))
           && (record->layout != 26u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V26))
           && (record->layout != 25u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V25))
           && (record->layout != 24u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V24))
           && (record->layout != 23u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V23))
           && (record->layout != 22u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V22))
           && (record->layout != 21u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V21))
           && (record->layout < 15u || record->layout > 20u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V20))
           && (record->layout != 14u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V14))
           && (record->layout != 13u || store_unpack(record->values, sizeof record->values, 0, STORE_VALUES_V13));
}

static void store_bytes(void *to, const void *from, uint32_t count)
{
    uint8_t *t = to;
    const uint8_t *f = from;
    while (count--)
        *t++ = *f++;
}
/* what follows the three voices in a record of layout 12 or before (`after`: their channels, then the rest, `size` bytes in all): the three channels, then the rest
 * where it is now, from the reverb on (it is as it was, byte for byte: store_values_v12_t) */
static void store_take_after_voices(store_values_v27_t *values, const uint8_t *after, uint32_t size)
{
    store_bytes(values->mixer, after, sizeof(mixer_channel_t) * STORE_V12_VOICES);
    store_bytes(values->reverb, after + sizeof(mixer_channel_t) * STORE_V12_VOICES, size - sizeof(mixer_channel_t) * STORE_V12_VOICES);
}
/* what layouts 1 and 2 did not have, after their values are in: the DJ filter's knobs at their start, and each bank
 * LFO's RATIO, then one of twelve, at the same ratio's place in the list now; and all of them the mutes */
static void store_values_from_before(store_values_v27_t *values)
{
    uint32_t n;
    for (n = 0; n < DRONE_DJ_NKNOB; n++)
        values->dj[n] = drone_dj_knob_spec[n].start;
    for (n = 0; n < DRONE_BANK_LFOS; n++)
        values->bank[n][DRONE_BANK_RATIO] = drone_bank_ratio_of_12[values->bank[n][DRONE_BANK_RATIO] < 12u ? values->bank[n][DRONE_BANK_RATIO] : 11u];
    values->muted = MIXER_MUTED_FRESH;           /* no mutes in it: as a first start */
}
/* a voice of an older layout, from its fields (`knobs` and `amounts` of them: layout 1 had 6 and 8, layouts 2 to 4 have 9 and 11, layout 5 has 11 and 13, layout 6 has 12 and 14, layout 7 has 13 and 15,
 * layouts 8 and 9 have 15 and 17, layout 10 has 20 and 22): the knobs it did not have at their start (the band open, RING, BRIGHT, BOUNCE, STRUCTURE, SYMPA, TUNE, the loop and the
 * SOURCE knobs at their start), and no LFO on what it did not have */
static void store_play_take(store_play_v27_t *play, uint8_t old_kind, int8_t style_push, uint16_t freq, const uint8_t *knob, uint32_t knobs,
                            const uint8_t *dis, const uint8_t *dis_to, const int8_t (*amount)[DRONE_BANK_LFOS], uint32_t amounts)
{
    uint32_t k, l;
    play->bow_source = old_kind;                /* still the link's kind: store_link_to_source makes the source of it */
    play->style_push = style_push;
    play->freq = freq;
    for (k = 0; k < PLAY_NKNOB; k++)
        play->knob[k] = k < knobs ? knob[k] : (uint8_t)play_knob_spec[k].start;
    store_bytes(play->dis, dis, sizeof play->dis);
    store_bytes(play->dis_to, dis_to, sizeof play->dis_to);
    for (k = 0; k < PLAY_NBANKED; k++)
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            play->bank_amount[k][l] = k < amounts ? amount[k][l] : 0;
}
/* voice `v` as a start makes it (play_voice_start), as the record has it: all but its howl */
static void store_play_start(store_play_t *saved, uint32_t v)
{
    play_voice_t start;
    play_voice_start(&start, v);
    store_bytes(saved, &start, sizeof *saved);
}
/* the values of a valid record of an older layout into `values`: of layout 1, each voice as it was, its band open (its knobs at their start) with no LFO on it; of layouts
 * 1 to 4, RING and BRIGHT at their start with no LFO on them; of layouts 1 to 5, BOUNCE at its start with no LFO on it; of layouts 1 to 6, STRUCTURE at its start with no
 * LFO on it; of layouts 1 to 7, SYMPA and TUNE at their start with no LFO on them; of layouts 1 to 8, the global key at C major, mode 1; of layouts 1 to 9, the loop at its
 * start with no LFO on it; of layouts 1 to 10, the four SOURCE knobs at their start with no LFO on them */
static void store_values_take_old(const store_record_t *record, store_values_v27_t *values)
{
    const uint8_t *from = record->values;
    uint32_t v, size;
    if (record->layout == 11u) {                /* all but the kick */
        store_bytes(values->play, from, sizeof(store_play_v27_t) * STORE_V12_VOICES);
        store_take_after_voices(values, from + offsetof(store_values_v12_t, mixer), STORE_VALUES_V11 - offsetof(store_values_v12_t, mixer));
        return;
    }
    values->root = 0;                           /* layouts 1 to 8 had no key */
    values->scale = DRONE_SCALE_MAJOR;
    values->mode = 1;
    if (record->layout == 10u) {
        for (v = 0; v < STORE_V12_VOICES; v++) {
            store_play_v10_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.old_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_take_after_voices(values, from + offsetof(store_values_v10_t, mixer), offsetof(store_values_v10_t, mode) + 1u - offsetof(store_values_v10_t, mixer));
        return;
    }
    if (record->layout == 9u || record->layout == 8u) {
        for (v = 0; v < STORE_V12_VOICES; v++) {
            store_play_v9_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.old_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        size = record->layout == 9u ? offsetof(store_values_v9_t, mode) + 1u : STORE_VALUES_V8;
        store_take_after_voices(values, from + offsetof(store_values_v9_t, mixer), size - offsetof(store_values_v9_t, mixer));
        return;
    }
    if (record->layout == 1u) {
        for (v = 0; v < STORE_V12_VOICES; v++) {
            store_play_v1_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.old_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_take_after_voices(values, from + offsetof(store_values_v1_t, mixer), STORE_VALUES_V2 - offsetof(store_values_v4_t, mixer));
        store_values_from_before(values);
        return;
    }
    if (record->layout == 7u) {
        for (v = 0; v < STORE_V12_VOICES; v++) {
            store_play_v7_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.old_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_take_after_voices(values, from + offsetof(store_values_v7_t, mixer), sizeof(store_values_v7_t) - offsetof(store_values_v7_t, mixer));
        return;
    }
    if (record->layout == 6u) {
        for (v = 0; v < STORE_V12_VOICES; v++) {
            store_play_v6_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.old_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_take_after_voices(values, from + offsetof(store_values_v6_t, mixer), sizeof(store_values_v6_t) - offsetof(store_values_v6_t, mixer));
        return;
    }
    if (record->layout == 5u) {
        for (v = 0; v < STORE_V12_VOICES; v++) {
            store_play_v5_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.old_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_take_after_voices(values, from + offsetof(store_values_v5_t, mixer), sizeof(store_values_v5_t) - offsetof(store_values_v5_t, mixer));
        return;
    }
    for (v = 0; v < STORE_V12_VOICES; v++) {
        store_play_v4_t old;
        store_bytes(&old, from + v * sizeof old, sizeof old);
        store_play_take(&values->play[v], old.old_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                        old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
    }
    size = record->layout == 4u ? STORE_VALUES_V4 : record->layout == 3u ? STORE_VALUES_V3 : STORE_VALUES_V2;
    store_take_after_voices(values, from + offsetof(store_values_v4_t, mixer), size - offsetof(store_values_v4_t, mixer));
    if (record->layout == 3u)
        values->muted = MIXER_MUTED_FRESH;       /* no mutes in it: as a first start */
    else if (record->layout == 2u)
        store_values_from_before(values);
}
/* the kick of a record of layout 18: its places for LP and LPQ held 0 (the rumble's and the old resonance's, dropped), so LP is open (127) and LPQ 0, with no LFO on either */
/* a knob with no cable */
static void store_uncabled(knob_mod_t mod[KNOB_MODS])
{
    uint32_t n;
    for (n = 0; n < KNOB_MODS; n++)
        mod[n] = (knob_mod_t){ 0, 0 };
}
static void store_kick_from_18(store_values_t *values)
{
    values->kick[store_kick_place_of(DRONE_KICK_LP)] = (uint8_t)drone_kick_spec[DRONE_KICK_LP].start;
    values->kick[store_kick_place_of(DRONE_KICK_LPQ)] = 0;
    store_uncabled(values->kick_mod[store_kick_place_of(DRONE_KICK_LP)]);
    store_uncabled(values->kick_mod[store_kick_place_of(DRONE_KICK_LPQ)]);
}
/* the kick of a record of layout 12 to 17, whose place 4 is FILTER (0 .. 128, the middle 64: low-pass to the left, high-pass to the right), its place 3 the rumble: HP and LP are made from
 * FILTER. From the middle to the right HP is twice the turn, at most 127, and LP is open (127); to the left LP is 127 less twice the turn, at least 0, and HP is 0. FILTER's cables (its
 * LFO amounts, three of them: store_values_from_27), their amounts doubled (the knob had half the travel for each cut) and held within -100 .. 100, go to the cut that its value is on: HP's from
 * the middle to the right, LP's from the middle to the left, so in the middle both have them (each takes its own side of the LFO, as the one knob did); the other cut has none. The rumble's
 * value and cables are dropped. HPQ and LPQ stay as they are */
static void store_kick_from_filter(store_values_t *values)
{
    uint32_t hp = store_kick_place_of(DRONE_KICK_HP), lp = store_kick_place_of(DRONE_KICK_LP), f = values->kick[hp], n;
    uint32_t right = f > 64u ? f - 64u : 0u, left = f < 64u ? 64u - f : 0u;
    values->kick[hp] = (uint8_t)(right * 2u > 127u ? 127u : right * 2u);
    values->kick[lp] = (uint8_t)(left * 2u > 127u ? 0u : 127u - left * 2u);
    for (n = 0; n < KNOB_MODS; n++) {
        int32_t doubled = 2 * values->kick_mod[hp][n].amount;
        knob_mod_t cable = { values->kick_mod[hp][n].from, (int8_t)(doubled < -100 ? -100 : doubled > 100 ? 100 : doubled) };
        values->kick_mod[hp][n] = f < 64u || !cable.amount ? (knob_mod_t){ 0, 0 } : cable;
        values->kick_mod[lp][n] = f > 64u || !cable.amount ? (knob_mod_t){ 0, 0 } : cable;
    }
}
/* the kick of a record of before layout 12, which had none: at its start (each knob's, no LFO hits it, no LFO on it), its channel as a voice's at the start, not muted */
static void store_kick_at_start(store_values_t *values)
{
    uint32_t k;
    for (k = 0; k < STORE_KICK_KNOBS; k++) {
        values->kick[store_kick_place_of(k)] = drone_kick_spec[k].start;
        store_uncabled(values->kick_mod[store_kick_place_of(k)]);
    }
    values->kick_tail = 0;                      /* TAIL at its start (a difference from it: 0), no cable */
    store_uncabled(values->kick_tail_mod);
    values->kick_hit_lfo = 0;
    values->kick_mixer = mixer_channel_new();
    values->muted &= ~MIXER_KICK_MUTED;
}
/* the kick's knobs and their cables between the record and the instrument (`knob`: DRONE_KICK_NKNOB bytes, `mod`: that many knobs' three cables; the instrument's are volatile):
 * a save puts each on its place, and TAIL, the last, as its difference from its start (kick_tail); a load takes each place's onto its knob, TAIL held within its top (a flash that is not ours) */
static void store_kick_save(store_values_t *values, const volatile uint8_t *knob, const volatile knob_mod_t (*mod)[KNOB_MODS])
{
    uint32_t k, n;
    for (k = 0; k < STORE_KICK_KNOBS; k++) {
        values->kick[store_kick_place_of(k)] = knob[k];
        for (n = 0; n < KNOB_MODS; n++)
            values->kick_mod[store_kick_place_of(k)][n] = (knob_mod_t){ mod[k][n].from, mod[k][n].amount };
    }
    values->kick_tail = (uint8_t)(knob[DRONE_KICK_TAIL] ^ drone_kick_spec[DRONE_KICK_TAIL].start);
    for (n = 0; n < KNOB_MODS; n++)
        values->kick_tail_mod[n] = (knob_mod_t){ mod[DRONE_KICK_TAIL][n].from, mod[DRONE_KICK_TAIL][n].amount };
}
static void store_kick_load(const store_values_t *values, volatile uint8_t *knob, volatile knob_mod_t (*mod)[KNOB_MODS])
{
    uint32_t k, n, tail = values->kick_tail ^ drone_kick_spec[DRONE_KICK_TAIL].start;
    for (k = 0; k < STORE_KICK_KNOBS; k++) {
        knob[k] = values->kick[store_kick_place_of(k)];
        for (n = 0; n < KNOB_MODS; n++) {
            mod[k][n].from = values->kick_mod[store_kick_place_of(k)][n].from;
            mod[k][n].amount = values->kick_mod[store_kick_place_of(k)][n].amount;
        }
    }
    knob[DRONE_KICK_TAIL] = (uint8_t)(tail > drone_kick_spec[DRONE_KICK_TAIL].top ? drone_kick_spec[DRONE_KICK_TAIL].top : tail);
    for (n = 0; n < KNOB_MODS; n++) {
        mod[DRONE_KICK_TAIL][n].from = values->kick_tail_mod[n].from;
        mod[DRONE_KICK_TAIL][n].amount = values->kick_tail_mod[n].amount;
    }
}
/* the levels and sends of a record of layout 32 or older (T-032 part 1), each voice's channel, the kick's and each style's GAIN it keeps, as the nearest places of the SQUARE curve at the same
 * loudness (mixer_level_place, mixer_send_place): a level was the fader's place (0.39 dB each), a send a straight gain. A style's GAIN was kept as its difference from the level's start of then
 * (STORE_LEVEL_START_V32, 96), and is kept as its difference from the start of now; a memory never left stays all zeros. Called on the record's own values alone, before any of an older layout's
 * steps puts a new channel at its start (store_values_from_15): a start is in the curve's places already */
#define STORE_LEVEL_START_V32 96u
static void store_channel_from_32(mixer_channel_t *channel, int kick)
{
    channel->value[MIXER_LEVEL] = (uint8_t)mixer_level_place(kick ? channel->value[MIXER_LEVEL] & 127u : channel->value[MIXER_LEVEL]);
    channel->value[MIXER_SEND_DELAY] = (uint8_t)mixer_send_place(channel->value[MIXER_SEND_DELAY]);
    channel->value[MIXER_SEND_REVERB] = (uint8_t)mixer_send_place(channel->value[MIXER_SEND_REVERB]);
}
static void store_mixer_from_32(store_values_t *values)
{
    uint32_t v, s;
    for (v = 0; v < DRONE_VOICES; v++)
        store_channel_from_32(&values->mixer[v], 0);
    store_channel_from_32(&values->kick_mixer, 1);
    for (v = 0; v < DRONE_STRING_VOICE; v++)
        for (s = 0; s < STYLE_NSTYLE; s++) {
            style_memory_t *kept = &values->style_memory[v][s];
            if (kept->knob[PLAY_STYLE] == STYLE_MEMORY_KEPT)
                kept->gain = (uint8_t)(mixer_level_place(mixer_fader_held(kept->gain ^ STORE_LEVEL_START_V32)) ^ mixer_spec[MIXER_LEVEL].start);
        }
}
/* the mixer's selection between the record and the instrument: a save puts its mask XOR its start (0 at its start, as every older layout's bytes after theirs); a load takes it back, and a
 * mask that is no selection (mixer_pick_valid: a flash that is not ours) is the start one */
static void store_pick_save(store_values_t *values, uint32_t pick)
{
    values->mixer_pick = (uint8_t)(pick ^ MIXER_PICK_START);
}
static uint32_t store_pick_load(const store_values_t *values)
{
    uint32_t pick = values->mixer_pick ^ MIXER_PICK_START;
    return mixer_pick_valid(pick) ? pick : MIXER_PICK_START;
}
/* a voice between the record and the instrument: a save puts all of it but its howl as it is (store_play_t), and its howl, each value as its difference from its start (so a howl at its start
 * is zeros), and its fine PITCH, its VCA and its cables, its designed knobs and their cables as they are (the gone loop macros 0), its feedback cable's five as their differences from their start
 * and their cables (store_fb_save); a load takes them back, each howl value within its top (a flash that is not ours), the fine within 127, and 0 with PITCH at its top,
 * the VCA's level within its range (0 %: a level past it), each designed knob within 127, the cable's five each within its top (its cables are whole: store_values_take, store_knobs_taken) */
static void store_fb_save(store_values_t *values, uint32_t v, const play_voice_t *play)
{
    values->fb_time[v] = (uint16_t)(play->fb_time ^ PLAY_FB_TIME_START);
    values->fb_cutoff[v] = (uint8_t)(play->fb_cutoff ^ drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].start);
    values->fb_resonance[v] = (uint8_t)(play->fb_resonance ^ drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE].start);
    values->fb_polarity[v] = (uint8_t)(play->fb_polarity ^ drone_fb_knob_spec[DRONE_FB_KNOB_POLARITY].start);
    values->fb_filter[v] = (uint8_t)(play->fb_filter ^ drone_fb_knob_spec[DRONE_FB_KNOB_FILTER].start);
    store_bytes(values->fb_mod[v], play->fb_mod, sizeof values->fb_mod[v]);
}
static void store_fb_load(const store_values_t *values, uint32_t v, play_voice_t *play)
{
    uint32_t time = values->fb_time[v] ^ PLAY_FB_TIME_START;
    play->fb_time = (uint16_t)(time < DRONE_FB_TIME_TOP ? time : DRONE_FB_TIME_TOP);
    play->fb_cutoff = (uint8_t)param_turned(&drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF], values->fb_cutoff[v] ^ drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].start, 0);
    play->fb_resonance = (uint8_t)param_turned(&drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE], values->fb_resonance[v] ^ drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE].start, 0);
    play->fb_polarity = (uint8_t)param_turned(&drone_fb_knob_spec[DRONE_FB_KNOB_POLARITY], values->fb_polarity[v] ^ drone_fb_knob_spec[DRONE_FB_KNOB_POLARITY].start, 0);
    play->fb_filter = (uint8_t)param_turned(&drone_fb_knob_spec[DRONE_FB_KNOB_FILTER], values->fb_filter[v] ^ drone_fb_knob_spec[DRONE_FB_KNOB_FILTER].start, 0);
    store_bytes(play->fb_mod, values->fb_mod[v], sizeof play->fb_mod);
}
static void store_voice_save(store_values_t *values, uint32_t v, const play_voice_t *play)
{
    uint32_t k;
    store_bytes(&values->play[v], play, sizeof values->play[v]);
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        values->howl[v][k] = (uint8_t)(play->howl[k] ^ drone_howl_spec[k].start);
    values->howl_fine[v] = play->howl_fine;
    for (k = 0; k < STORE_LOOP_MACROS_GONE; k++)
        values->loop_macro_gone[v][k] = 0;
    values->vca_less[v] = play->vca_less;
    store_bytes(values->vca_mod[v], play->vca_mod, sizeof values->vca_mod[v]);
    store_bytes(values->design_place[v], play->design_place, sizeof values->design_place[v]);
    store_bytes(values->design_mod[v], play->design_mod, sizeof values->design_mod[v]);
    store_fb_save(values, v, play);
}
static void store_voice_load(const store_values_t *values, uint32_t v, play_voice_t *play)
{
    uint32_t k;
    store_bytes(play, &values->play[v], sizeof values->play[v]);
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        play->howl[k] = (uint8_t)param_turned(&drone_howl_spec[k], values->howl[v][k] ^ drone_howl_spec[k].start, 0);
    play->howl_fine = values->howl_fine[v];
    play_howl_pitch_set(play, play_howl_pitch(play));      /* its low seven bits, and none at PITCH's top */
    play->vca_less = (uint8_t)(values->vca_less[v] < DRONE_VCA_TOP ? values->vca_less[v] : DRONE_VCA_TOP);
    store_bytes(play->vca_mod, values->vca_mod[v], sizeof play->vca_mod);
    for (k = 0; k < DESIGN_SLOTS; k++)
        play->design_place[k] = values->design_place[v][k] < 127u ? values->design_place[v][k] : 127u;
    store_bytes(play->design_mod, values->design_mod[v], sizeof play->design_mod);
    store_fb_load(values, v, play);
}
/* the envelopes' values between the record and the instrument (`knob`, drone_controls_t's `env`): each as its difference from its start (drone_env_start); a load takes each back within its
 * top. A save writes layout 28's envelopes' places 0: no layout reads them in a record of this one */
static void store_envs_save(store_values_t *values, const volatile uint8_t (*knob)[DRONE_ENV_NPARAM])
{
    uint32_t e, k;
    for (e = 0; e < DRONE_ENVS; e++)
        for (k = 0; k < DRONE_ENV_NPARAM; k++)
            values->env[e][k] = (uint8_t)(knob[e][k] ^ drone_env_start(e, k));
    for (k = 0; k < sizeof values->env_v28; k++)
        (&values->env_v28[0][0])[k] = 0;
    for (k = 0; k < DRONE_ENVS * STORE_ENV_CABLED_V28 * KNOB_MODS; k++)
        (&values->env_mod_v28[0][0][0])[k] = (knob_mod_t){ 0, 0 };
}
static void store_envs_load(const store_values_t *values, volatile uint8_t (*knob)[DRONE_ENV_NPARAM])
{
    uint32_t e, k;
    for (e = 0; e < DRONE_ENVS; e++)
        for (k = 0; k < DRONE_ENV_NPARAM; k++)
            knob[e][k] = (uint8_t)param_turned(&drone_env_spec[k], values->env[e][k] ^ drone_env_start(e, k), 0);
}
/* SEQ 1 .. 12's values the same way (`knob`, drone_controls_t's `seq`; their start drone_seq_start) */
static void store_seqs_save(store_values_t *values, const volatile uint8_t (*knob)[KICKSEQ_NVALUE])
{
    uint32_t s, k;
    for (s = 0; s < DRONE_SEQS; s++)
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            values->seq[s][k] = (uint8_t)(knob[s][k] ^ drone_seq_start(k));
}
static void store_seqs_load(const store_values_t *values, volatile uint8_t (*knob)[KICKSEQ_NVALUE])
{
    uint32_t s, k;
    for (s = 0; s < DRONE_SEQS; s++)
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            knob[s][k] = (uint8_t)param_turned(&kickseq_spec[k], values->seq[s][k] ^ drone_seq_start(k), 0);
}
/* the bank's LFOs between the record and the instrument (`knob`, `mod`: drone_controls_t's `bank`, `bank_mod`): layout 28's values and cables as they are, the TRIGGER's three after them
 * (bank_trig, bank_trig_mod), each value as its difference from its start; a load takes those back within their tops */
static void store_bank_save(store_values_t *values, const volatile uint8_t (*knob)[DRONE_BANK_NPARAM], const volatile knob_mod_t (*mod)[DRONE_BANK_NCABLED][KNOB_MODS])
{
    uint32_t l, k, n;
    for (l = 0; l < DRONE_BANK_LFOS; l++) {
        for (k = 0; k < DRONE_BANK_NPARAM; k++)
            if (k < STORE_BANK_V28)
                values->bank[l][k] = knob[l][k];
            else
                values->bank_trig[l][k - STORE_BANK_V28] = (uint8_t)(knob[l][k] ^ drone_bank_spec[k].start);
        for (k = 0; k < DRONE_BANK_NCABLED; k++)
            for (n = 0; n < KNOB_MODS; n++)
                *(k < STORE_BANK_CABLED_V28 ? &values->bank_mod[l][k][n] : &values->bank_trig_mod[l][k - STORE_BANK_CABLED_V28][n]) = (knob_mod_t){ mod[l][k][n].from, mod[l][k][n].amount };
    }
}
static void store_bank_load(const store_values_t *values, volatile uint8_t (*knob)[DRONE_BANK_NPARAM], volatile knob_mod_t (*mod)[DRONE_BANK_NCABLED][KNOB_MODS])
{
    uint32_t l, k, n;
    for (l = 0; l < DRONE_BANK_LFOS; l++) {
        for (k = 0; k < DRONE_BANK_NPARAM; k++)
            knob[l][k] = k < STORE_BANK_V28 ? values->bank[l][k] : (uint8_t)param_turned(&drone_bank_spec[k], values->bank_trig[l][k - STORE_BANK_V28] ^ drone_bank_spec[k].start, 0);
        for (k = 0; k < DRONE_BANK_NCABLED; k++)
            for (n = 0; n < KNOB_MODS; n++) {
                const knob_mod_t *cable = k < STORE_BANK_CABLED_V28 ? &values->bank_mod[l][k][n] : &values->bank_trig_mod[l][k - STORE_BANK_CABLED_V28][n];
                mod[l][k][n].from = cable->from;
                mod[l][k][n].amount = cable->amount;
            }
    }
}
/* the duck of a record of before layout 14, which had none: every voice's amount 0 (OFF), its four values at their start */
static void store_duck_at_start(store_values_t *values)
{
    uint32_t n;
    for (n = 0; n < DRONE_VOICES; n++)
        values->duck_amount[n] = 0;
    for (n = 0; n < DRONE_DUCK_NPARAM; n++)
        values->duck[n] = drone_duck_spec[n].start;
}
/* the kick's sequencer of a record of before layout 15, which had none (after all its other values are in), as layout 15 has it (its places and law: STORE_V29_...;
 * store_values_from_29 makes it layout 30's): each value at its power-on start, no LFO on any, and HITS 4 (four on the floor) when a bank LFO hit the kick (its TRIG,
 * 1 .. 12), so that a kick that played still plays; HITS 0 (silent) when none did. The byte that held the TRIG is 0 after it, as layout 15 has it */
static void store_seq_from_before(store_values_t *values)
{
    uint32_t n;
    for (n = 0; n < STORE_V29_NVALUE; n++)
        values->kick_seq[n] = store_seq_v29_spec[n].start;
    for (n = 0; n < STORE_V29_NKNOB; n++)
        store_uncabled(values->kick_seq_mod[n]);
    values->kick_seq[STORE_V29_HITS] = values->kick_hit_lfo >= 1u && values->kick_hit_lfo <= DRONE_BANK_LFOS ? 4u : 0u;
    values->kick_hit_lfo = 0;
}
/* the link's kind byte of a play voice in a layout before 16: FOLLOW 0, THROUGH 1, FM 2. THROUGH is the only kind that lives on, as a BOW's SOURCE */
#define STORE_V15_THROUGH 1u
/* the voices' link of a record of layout 15 or before, once it is a layout 15 voice (every older step done): the link goes, and stays only as a BOW's SOURCE. A voice whose saved style is BOW,
 * whose link's kind (the byte `bow_source` holds until now) was THROUGH, and that had its LINK above 0 or an LFO on it, takes the voice before it as its SOURCE (voice n takes OP n: the first
 * voice takes OP5): its FEEDBACK is its LINK knob's value, and the LFO amounts on its FEEDBACK are the ones on its LINK. Every other voice has SOURCE SELF and its FEEDBACK as saved. Then, on all of
 * them, LINK and OWN are at their start with no LFO on them: no knob holds them. */
static void store_link_to_source(store_values_t *values)
{
    uint32_t v, n;
    for (v = 0; v < DRONE_VOICES; v++) {
        store_play_t *play = &values->play[v];
        uint32_t open = play->knob[PLAY_LINK] > 0 || !knob_still(play->banked_mod[PLAY_BANKED_LINK]);
        if (play->knob[PLAY_STYLE] == STYLE_BOW && play->bow_source == STORE_V15_THROUGH && open) {
            play->bow_source = (uint8_t)(v ? v : DRONE_VOICES);
            play->knob[PLAY_FEEDBACK] = play->knob[PLAY_LINK];
            for (n = 0; n < KNOB_MODS; n++)
                play->banked_mod[PLAY_BANKED_FEEDBACK][n] = play->banked_mod[PLAY_BANKED_LINK][n];
        } else {
            play->bow_source = DRONE_LOOP_SELF;
        }
        play->knob[PLAY_LINK] = (uint8_t)play_knob_spec[PLAY_LINK].start;
        play->knob[PLAY_OWN] = (uint8_t)play_knob_spec[PLAY_OWN].start;
        store_uncabled(play->banked_mod[PLAY_BANKED_LINK]);
        store_uncabled(play->banked_mod[PLAY_BANKED_OWN]);
    }
}
/* the swap of two voices' feedback cable's five and their cables (store_voices_swap) */
static void store_fb_swap(store_values_t *values, uint32_t a, uint32_t b)
{
    uint16_t time = values->fb_time[a];
    uint8_t cutoff = values->fb_cutoff[a], resonance = values->fb_resonance[a], polarity = values->fb_polarity[a], filter = values->fb_filter[a];
    knob_mod_t mod[DRONE_FB_NKNOB][KNOB_MODS];
    values->fb_time[a] = values->fb_time[b], values->fb_time[b] = time;
    values->fb_cutoff[a] = values->fb_cutoff[b], values->fb_cutoff[b] = cutoff;
    values->fb_resonance[a] = values->fb_resonance[b], values->fb_resonance[b] = resonance;
    values->fb_polarity[a] = values->fb_polarity[b], values->fb_polarity[b] = polarity;
    values->fb_filter[a] = values->fb_filter[b], values->fb_filter[b] = filter;
    store_bytes(mod, values->fb_mod[a], sizeof mod);
    store_bytes(values->fb_mod[a], values->fb_mod[b], sizeof mod);
    store_bytes(values->fb_mod[b], mod, sizeof mod);
}
/* the swap of two voices, `a` and `b` (0 .. DRONE_VOICES - 1): everything a voice has by its number: its play values, its howl, its fine PITCH, its VCA, its designed knobs and their cables, its
 * feedback cable's five and their cables, its channel, its mute, its duck amount; and each voice's SOURCE that names one of the two (1-based: OP n is n) names the other, so that the numbers follow
 * the voices */
static void store_voices_swap(store_values_t *values, uint32_t a, uint32_t b)
{
    store_play_t play = values->play[a];
    mixer_channel_t channel = values->mixer[a];
    uint8_t duck_amount = values->duck_amount[a], howl[DRONE_HOWL_NPARAM], fine, vca_less = values->vca_less[a];
    knob_mod_t vca_mod[KNOB_MODS];
    uint8_t design_place[DESIGN_SLOTS];
    knob_mod_t design_mod[DESIGN_SLOTS][KNOB_MODS];
    uint32_t v, was_a = values->muted >> a & 1u, was_b = values->muted >> b & 1u;
    values->play[a] = values->play[b];
    values->play[b] = play;
    store_bytes(howl, values->howl[a], sizeof howl);
    store_bytes(values->howl[a], values->howl[b], sizeof howl);
    store_bytes(values->howl[b], howl, sizeof howl);
    fine = values->howl_fine[a];
    values->howl_fine[a] = values->howl_fine[b];
    values->howl_fine[b] = fine;
    store_bytes(design_place, values->design_place[a], sizeof design_place);
    store_bytes(values->design_place[a], values->design_place[b], sizeof design_place);
    store_bytes(values->design_place[b], design_place, sizeof design_place);
    store_bytes(design_mod, values->design_mod[a], sizeof design_mod);
    store_bytes(values->design_mod[a], values->design_mod[b], sizeof design_mod);
    store_bytes(values->design_mod[b], design_mod, sizeof design_mod);
    values->vca_less[a] = values->vca_less[b];
    values->vca_less[b] = vca_less;
    store_bytes(vca_mod, values->vca_mod[a], sizeof vca_mod);
    store_bytes(values->vca_mod[a], values->vca_mod[b], sizeof vca_mod);
    store_bytes(values->vca_mod[b], vca_mod, sizeof vca_mod);
    store_fb_swap(values, a, b);
    values->mixer[a] = values->mixer[b];
    values->mixer[b] = channel;
    values->duck_amount[a] = values->duck_amount[b];
    values->duck_amount[b] = duck_amount;
    values->muted = (uint8_t)((values->muted & ~(1u << a | 1u << b)) | was_b << a | was_a << b);
    for (v = 0; v < DRONE_VOICES; v++) {
        uint8_t *source = &values->play[v].bow_source;
        *source = (uint8_t)(*source == a + 1u ? b + 1u : *source == b + 1u ? a + 1u : *source);
    }
}
/* the style rule (style.h: style_allowed), for the values of every layout, once they are a layout 16 set (every older step done, store_link_to_source too). In this order:
 * (a) if OP5's style is not BOW (`had_op5` 0: the record had no OP5, its values are the ones a start makes) and a voice of OP1 to OP4 has the style BOW, the first such voice swaps places with OP5
 * (store_voices_swap); (b) every voice of OP1 to OP4 whose style is BOW is a FLOOR, its other values as they are; (c) OP5, if its style is not BOW, is a BOW, its other values as they are;
 * (d) OP5 has no LFO amount onto its STYLE and no push; OP1 to OP4 have the SOURCE SELF. A set that follows the rule is left as it is */
static void store_styles_by_rule(store_values_t *values, int had_op5)
{
    uint32_t v, first = DRONE_STRING_VOICE;
    for (v = 0; v < DRONE_STRING_VOICE && first == DRONE_STRING_VOICE; v++)
        if (values->play[v].knob[PLAY_STYLE] == STYLE_BOW)
            first = v;
    if (first < DRONE_STRING_VOICE && (!had_op5 || values->play[DRONE_STRING_VOICE].knob[PLAY_STYLE] != STYLE_BOW))
        store_voices_swap(values, first, DRONE_STRING_VOICE);
    for (v = 0; v < DRONE_STRING_VOICE; v++) {
        if (values->play[v].knob[PLAY_STYLE] == STYLE_BOW)
            values->play[v].knob[PLAY_STYLE] = STYLE_FLOOR;
        values->play[v].bow_source = DRONE_LOOP_SELF;
    }
    values->play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
    values->play[DRONE_STRING_VOICE].style_push = 0;
    store_uncabled(values->play[DRONE_STRING_VOICE].banked_mod[PLAY_BANKED_STYLE]);
}
/* the FLOORs of a record of layout 19 or before, after the style rule (a voice that it made a FLOOR is one): the places of SPEED and GRIT (MOV and GRIT in layouts 20 to 25) meant other things, so both
 * are at their start with no LFO on them. All else of the voice stays, and a voice of another style is left as it is */
static void store_floor_from_before(store_values_t *values)
{
    uint32_t v;
    for (v = 0; v < DRONE_VOICES; v++) {
        store_play_t *play = &values->play[v];
        if (play->knob[PLAY_STYLE] != STYLE_FLOOR)
            continue;
        play->knob[PLAY_SPEED] = (uint8_t)play_knob_spec[PLAY_SPEED].start;
        play->knob[PLAY_GRIT] = (uint8_t)play_knob_spec[PLAY_GRIT].start;
        store_uncabled(play->banked_mod[PLAY_BANKED_SPEED]);
        store_uncabled(play->banked_mod[PLAY_BANKED_GRIT]);
    }
}
/* the values of layouts 1 to 12 after store_values_take has their own: OP4 and OP5, which they did not have, as at a start (play_voice_start), their channels new, muted;
 * and SYMPA and TUNE at their start with no LFO on them (no knob holds them since layout 10; layout 8's TUNE was its CHORD) */
static void store_voices_from_before(store_values_t *values)
{
    uint32_t v;
    for (v = STORE_V12_VOICES; v < DRONE_VOICES; v++) {
        store_play_start(&values->play[v], v);
        values->mixer[v] = mixer_channel_new();
        values->muted |= (uint8_t)(1u << v);
    }
    for (v = 0; v < DRONE_VOICES; v++) {
        values->play[v].knob[PLAY_SYMPA] = (uint8_t)play_knob_spec[PLAY_SYMPA].start;
        values->play[v].knob[PLAY_TUNE] = (uint8_t)play_knob_spec[PLAY_TUNE].start;
        store_uncabled(values->play[v].banked_mod[PLAY_BANKED_SYMPA]);
        store_uncabled(values->play[v].banked_mod[PLAY_BANKED_TUNE]);
    }
}
/* every style's memory of OP1 to OP4 all zeros: no style has values of its own yet, for a record of before layout 21, which had none (the voice's own values are the style's it has). All
 * after them too (the howls, store_howls_at_start), so that the values are all of them set, as a record of this layout sets them */
static void store_memories_at_start(store_values_t *values)
{
    uint8_t *byte = (uint8_t *)values;
    uint32_t n;
    for (n = offsetof(store_values_t, style_memory); n < sizeof *values; n++)
        byte[n] = 0;
}
/* every voice's howl at its start (as it is kept: all zeros), for a record of before layout 22, which had none: MIX 0, no howl, so the patch sounds as it did. The values' padding after them too */
static void store_howls_at_start(store_values_t *values)
{
    uint8_t *byte = (uint8_t *)values;
    uint32_t n;
    for (n = offsetof(store_values_t, howl); n < sizeof *values; n++)
        byte[n] = 0;
}
/* every voice's fine PITCH at 0, for a record of before layout 23, which had none: PITCH is its whole semitones, as it was. The values' padding after them too */
static void store_howl_fines_at_start(store_values_t *values)
{
    uint8_t *byte = (uint8_t *)values;
    uint32_t n;
    for (n = offsetof(store_values_t, howl_fine); n < sizeof *values; n++)
        byte[n] = 0;
}
/* every envelope at its start with no LFO on it, and every voice's VCA at 100 % with no amount onto it (as they are kept: all zeros), for a record of before layout 25, which had none: the patch sounds as it did */
static void store_envs_at_start(store_values_t *values)
{
    uint8_t *byte = (uint8_t *)values;
    uint32_t n;
    for (n = offsetof(store_values_t, env_v28); n < sizeof *values; n++)
        byte[n] = 0;
}
/* every voice's designed knobs at 0, for a record of before layout 26, which had none: a FLOOR, which is designed now, has its knobs at 0 and the player dials it again, as with its loop
 * macros in layout 24 (Kevin, D20) */
static void store_designs_at_start(store_values_t *values)
{
    uint8_t *byte = (uint8_t *)values;
    uint32_t n;
    for (n = offsetof(store_values_t, design_place); n < sizeof *values; n++)
        byte[n] = 0;
}
/* every voice's designed knobs with no cable, for a record of before layout 27, which had none: the patch sounds as it did */
static void store_cables_at_start(store_values_t *values)
{
    uint8_t *byte = (uint8_t *)values;
    uint32_t n;
    for (n = offsetof(store_values_t, design_mod); n < sizeof *values; n++)
        byte[n] = 0;
}
/* the memories of FLOOR of a record of before layout 26: a memory keeps a knob as its difference from its start (style_memory_keep), and FLOOR's SPEED and GRIT (its MOV and GRIT) started at 0;
 * they start in their middle now, as on every style, so each kept value is kept again from that start: it comes back as it was kept */
static void store_floor_memories_from_25(store_values_t *values)
{
    uint32_t v;
    for (v = 0; v < DRONE_STRING_VOICE; v++) {
        style_memory_t *kept = &values->style_memory[v][STYLE_FLOOR];
        if (kept->knob[PLAY_STYLE] != STYLE_MEMORY_KEPT)
            continue;
        kept->knob[PLAY_SPEED] ^= (uint8_t)play_knob_spec[PLAY_SPEED].start;
        kept->knob[PLAY_GRIT] ^= (uint8_t)play_knob_spec[PLAY_GRIT].start;
    }
}
/* the loop macros' places at 0, for a record of before layout 24, which had none (no layout reads them now). The values' padding after them too */
static void store_howl_macros_at_start(store_values_t *values)
{
    uint8_t *byte = (uint8_t *)values;
    uint32_t n;
    for (n = offsetof(store_values_t, loop_macro_gone); n < sizeof *values; n++)
        byte[n] = 0;
}
/* ---- a record of layout 27 or older into this layout's values (store_values_take) ---- */
/* where the values are taken: a record of layout 27 or older is taken as its layout has it (`before`), then made a layout 28 set in the same place (store_values_from_27), so that the two need no
 * more RAM than the older one alone */
typedef union {
    store_values_v27_t before;
    store_values_t values;
} store_room_t;
/* the values of a valid record of layout 27 or older, as they are in it, into `before`: of layouts 13 to 27 their values unpacked, as far as each layout goes (layouts 15 to 20 to the memories);
 * of layout 12 its three voices and all the rest as they are; of an older one, store_values_take_old */
static void store_values_take_27(const store_record_t *record, store_values_v27_t *before)
{
    uint32_t layout = record->layout;
    uint32_t size = layout == 27u ? STORE_VALUES_V27 : layout == 26u ? STORE_VALUES_V26 : layout == 25u ? STORE_VALUES_V25 : layout == 24u ? STORE_VALUES_V24 : layout == 23u ? STORE_VALUES_V23
                  : layout == 22u ? STORE_VALUES_V22 : layout == 21u ? STORE_VALUES_V21 : layout >= 15u ? STORE_VALUES_V20 : layout == 14u ? STORE_VALUES_V14 : STORE_VALUES_V13;
    if (layout >= 13u) {
        store_unpack(record->values, sizeof record->values, before, size);
    } else if (layout == 12u) {
        store_bytes(before->play, record->values, sizeof(store_play_v27_t) * STORE_V12_VOICES);
        store_take_after_voices(before, record->values + offsetof(store_values_v12_t, mixer), sizeof(store_values_v12_t) - offsetof(store_values_v12_t, mixer));
    } else {
        store_values_take_old(record, before);
    }
}
/* bytes of the room from one place to another as low or lower: a byte at a time from the first, which the overlap of the two allows */
static void store_move(store_room_t *room, uint32_t to, uint32_t from, uint32_t count)
{
    uint8_t *byte = (uint8_t *)room;
    uint32_t n;
    for (n = 0; n < count; n++)
        byte[to + n] = byte[from + n];
}
/* `knobs` rows of twelve amounts (the record's at `from`) as each knob's three cables (at `to`, as low or lower: knob.h's knob_mods_of_amounts), a knob at a time: each row is read before
 * its cables are written, and a knob's cables end before the next row starts */
static void store_rows_to_cables(store_room_t *room, uint32_t to, uint32_t from, uint32_t knobs)
{
    uint8_t *byte = (uint8_t *)room;
    int8_t row[DRONE_BANK_LFOS];
    knob_mod_t mod[KNOB_MODS];
    uint32_t k;
    for (k = 0; k < knobs; k++) {
        store_bytes(row, byte + from + k * sizeof row, sizeof row);
        knob_mods_of_amounts(mod, row, 0);
        store_bytes(byte + to + k * sizeof mod, mod, sizeof mod);
    }
}
#define STORE_FROM_27(field) offsetof(store_values_t, field), offsetof(store_values_v27_t, field)
#define STORE_MOVE_27(field) store_move(room, STORE_FROM_27(field), sizeof room->values.field)
/* a voice's play values and a style's memory: all as they are but their rows, each the cables of its knob */
static void store_plays_from_27(store_room_t *room)
{
    uint8_t *byte = (uint8_t *)room;
    store_play_v27_t old;
    uint32_t v, k;
    for (v = 0; v < DRONE_VOICES; v++) {
        store_bytes(&old, byte + offsetof(store_values_v27_t, play) + v * sizeof old, sizeof old);
        store_bytes(&room->values.play[v], &old, offsetof(store_play_t, banked_mod));
        for (k = 0; k < PLAY_NBANKED; k++)
            knob_mods_of_amounts(room->values.play[v].banked_mod[k], old.bank_amount[k], 0);
    }
    _Static_assert(offsetof(store_play_t, banked_mod) == offsetof(store_play_v27_t, bank_amount), "a play voice is the same before its rows");
}
static void store_memories_from_27(store_room_t *room)
{
    uint8_t *byte = (uint8_t *)room;
    store_memory_v27_t old;
    style_memory_t now;
    uint32_t m, k;
    for (m = 0; m < DRONE_STRING_VOICE * STYLE_NSTYLE; m++) {
        store_bytes(&old, byte + offsetof(store_values_v27_t, style_memory) + m * sizeof old, sizeof old);
        store_bytes(now.knob, old.knob, sizeof now.knob);
        now.gain = old.gain;
        for (k = 0; k < PLAY_NBANKED; k++)
            knob_mods_of_amounts(now.banked_mod[k], old.bank_amount[k], 0);
        store_bytes(byte + offsetof(store_values_t, style_memory) + m * sizeof now, &now, sizeof now);
    }
}
/* the VCAs: each voice's two rows, the LFOs' and the envelopes', as its three cables. All ten rows are read before the first voice's cables are written */
static void store_vcas_from_27(store_room_t *room)
{
    int8_t lfo[DRONE_VOICES][DRONE_BANK_LFOS], env[DRONE_VOICES][DRONE_ENVS];
    knob_mod_t mod[KNOB_MODS];
    uint32_t v;
    store_bytes(lfo, (uint8_t *)room + offsetof(store_values_v27_t, vca_bank), sizeof lfo);
    store_bytes(env, (uint8_t *)room + offsetof(store_values_v27_t, vca_env), sizeof env);
    for (v = 0; v < DRONE_VOICES; v++) {
        knob_mods_of_amounts(mod, lfo[v], env[v]);
        store_bytes((uint8_t *)room + offsetof(store_values_t, vca_mod) + v * sizeof mod, mod, sizeof mod);
    }
}
/* a layout 27 set (`room`'s `before`, as store_values_take_27 left it) as a layout 28 set, in the same place: every value as it is, each row of amounts its knob's three cables (the three
 * largest, store_rows_to_cables). Each value of layout 28 is as low in the room as layout 27's or lower (the asserts below), so a front to back walk never writes over a value it has not read */
static void store_values_from_27(store_room_t *room)
{
    uint32_t n;
    store_plays_from_27(room);
    STORE_MOVE_27(mixer), STORE_MOVE_27(reverb), STORE_MOVE_27(delay), STORE_MOVE_27(comp), STORE_MOVE_27(dis), STORE_MOVE_27(bank);
    store_rows_to_cables(room, offsetof(store_values_t, bank_mod), offsetof(store_values_v27_t, bank_amount), DRONE_BANK_LFOS * STORE_BANK_CABLED_V28);
    store_rows_to_cables(room, offsetof(store_values_t, tempo_mod), offsetof(store_values_v27_t, tempo_amount), 1u);
    STORE_MOVE_27(tempo), STORE_MOVE_27(dj), STORE_MOVE_27(muted), STORE_MOVE_27(root), STORE_MOVE_27(scale), STORE_MOVE_27(mode), STORE_MOVE_27(kick), STORE_MOVE_27(kick_hit_lfo);
    store_rows_to_cables(room, offsetof(store_values_t, kick_mod), offsetof(store_values_v27_t, kick_amount), STORE_KICK_KNOBS);
    STORE_MOVE_27(kick_mixer), STORE_MOVE_27(duck_amount), STORE_MOVE_27(duck), STORE_MOVE_27(kick_seq);
    store_rows_to_cables(room, offsetof(store_values_t, kick_seq_mod), offsetof(store_values_v27_t, kick_seq_amount), KICKSEQ_NKNOB);
    store_memories_from_27(room);
    STORE_MOVE_27(howl), STORE_MOVE_27(howl_fine), STORE_MOVE_27(loop_macro_gone);
    store_move(room, offsetof(store_values_t, env_v28), offsetof(store_values_v27_t, env), sizeof room->values.env_v28);
    store_rows_to_cables(room, offsetof(store_values_t, env_mod_v28), offsetof(store_values_v27_t, env_amount), DRONE_ENVS * STORE_ENV_CABLED_V28);
    STORE_MOVE_27(vca_less);
    store_vcas_from_27(room);
    STORE_MOVE_27(design_place), STORE_MOVE_27(design_mod);
    for (n = offsetof(store_values_t, design_mod) + sizeof room->values.design_mod; n < sizeof room->values; n++)
        ((uint8_t *)room)[n] = 0;               /* the struct's padding at its end, and layout 29's values: zeros (store_values_from_28 makes those) */
}
#define STORE_LOWER(field) (offsetof(store_values_t, field) <= offsetof(store_values_v27_t, field))
_Static_assert(STORE_LOWER(play) && STORE_LOWER(mixer) && STORE_LOWER(reverb) && STORE_LOWER(delay) && STORE_LOWER(comp) && STORE_LOWER(dis) && STORE_LOWER(bank)
               && offsetof(store_values_t, bank_mod) <= offsetof(store_values_v27_t, bank_amount) && offsetof(store_values_t, tempo_mod) <= offsetof(store_values_v27_t, tempo_amount)
               && STORE_LOWER(tempo) && STORE_LOWER(dj) && STORE_LOWER(muted) && STORE_LOWER(root) && STORE_LOWER(scale) && STORE_LOWER(mode) && STORE_LOWER(kick)
               && STORE_LOWER(kick_hit_lfo) && offsetof(store_values_t, kick_mod) <= offsetof(store_values_v27_t, kick_amount) && STORE_LOWER(kick_mixer) && STORE_LOWER(duck_amount)
               && STORE_LOWER(duck) && STORE_LOWER(kick_seq) && offsetof(store_values_t, kick_seq_mod) <= offsetof(store_values_v27_t, kick_seq_amount) && STORE_LOWER(style_memory)
               && STORE_LOWER(howl) && STORE_LOWER(howl_fine) && STORE_LOWER(loop_macro_gone) && offsetof(store_values_t, env_v28) <= offsetof(store_values_v27_t, env)
               && offsetof(store_values_t, env_mod_v28) <= offsetof(store_values_v27_t, env_amount)
               && STORE_LOWER(vca_less) && offsetof(store_values_t, vca_mod) <= offsetof(store_values_v27_t, vca_bank) && STORE_LOWER(design_place) && STORE_LOWER(design_mod)
               && sizeof(style_memory_t) <= sizeof(store_memory_v27_t) && sizeof(store_play_t) <= sizeof(store_play_v27_t),
               "each value of layout 28 is as low as layout 27's or lower, and as long or shorter: store_values_from_27 walks the room front to back");
#define STORE_SAME_27(field) (sizeof(((store_values_t *)0)->field) == sizeof(((store_values_v27_t *)0)->field))
_Static_assert(STORE_SAME_27(mixer) && STORE_SAME_27(bank) && STORE_SAME_27(tempo) && STORE_SAME_27(kick) && STORE_SAME_27(kick_mixer) && STORE_SAME_27(duck) && STORE_SAME_27(kick_seq)
               && STORE_SAME_27(howl) && STORE_SAME_27(loop_macro_gone) && sizeof(((store_values_t *)0)->env_v28) == sizeof(((store_values_v27_t *)0)->env)
               && STORE_SAME_27(design_place) && STORE_SAME_27(design_mod),
               "the values that are not rows are the same in the two layouts");

/* a knob's cables as a record has them, as the instrument takes them: each from one of the 24 sources with an amount, held within -100 .. 100, and not a source an earlier cable of the
 * knob has; any other is none, { 0, 0 } (a flash that is not ours: the panel and the engine never find two cables of one source on a knob) */
static void store_knobs_taken(knob_mod_t (*mod)[KNOB_MODS], uint32_t knobs)
{
    uint32_t k, n;
    for (k = 0; k < knobs; k++)
        for (n = 0; n < KNOB_MODS; n++) {
            knob_mod_t *cable = &mod[k][n];
            int32_t amount = cable->amount > KNOB_AMOUNT_TOP ? KNOB_AMOUNT_TOP : cable->amount < -KNOB_AMOUNT_TOP ? -KNOB_AMOUNT_TOP : cable->amount;
            int twice = (n > 0 && mod[k][0].from == cable->from) || (n > 1 && mod[k][1].from == cable->from);
            *cable = knob_mod_on(cable) && !twice ? (knob_mod_t){ cable->from, (int8_t)amount } : (knob_mod_t){ 0, 0 };
        }
}
/* every cable of the values whole (store_knobs_taken) */
static void store_cables_taken(store_values_t *values)
{
    uint32_t v;
    for (v = 0; v < DRONE_VOICES; v++) {
        store_knobs_taken(values->play[v].banked_mod, PLAY_NBANKED);
        store_knobs_taken(&values->vca_mod[v], 1u);
        store_knobs_taken(values->design_mod[v], DESIGN_SLOTS);
    }
    for (v = 0; v < DRONE_STRING_VOICE * STYLE_NSTYLE; v++)
        store_knobs_taken(values->style_memory[v / STYLE_NSTYLE][v % STYLE_NSTYLE].banked_mod, PLAY_NBANKED);
    store_knobs_taken(values->bank_mod[0], DRONE_BANK_LFOS * STORE_BANK_CABLED_V28);
    store_knobs_taken(values->bank_trig_mod[0], DRONE_BANK_LFOS * STORE_BANK_TRIG);
    store_knobs_taken(&values->tempo_mod, 1u);
    store_knobs_taken(values->kick_mod, STORE_KICK_KNOBS);
    store_knobs_taken(values->kick_seq_mod, KICKSEQ_NKNOB);
    store_knobs_taken(values->env_mod[0], DRONE_ENVS * DRONE_ENV_NCABLED);
    store_knobs_taken(values->seq_mod[0], DRONE_SEQS * KICKSEQ_NKNOB);
    store_knobs_taken(&values->kick_tail_mod, 1u);
    for (v = 0; v < DRONE_VOICES; v++)
        store_knobs_taken(values->fb_mod[v], DRONE_FB_NKNOB);
}
/* what a record of before layout 16 did not have, after store_values_from_27 (each a layout 15 set, every older step done before it): of layouts 1 to 13 the duck at its start, of layouts 1 to 11
 * the kick at its start, of layouts 1 to 12 store_voices_from_before, of layouts 1 to 14 the sequencer (store_seq_from_before), and of all of them store_link_to_source */
static void store_values_from_15(uint32_t layout, store_values_t *values)
{
    if (layout <= 13u)
        store_duck_at_start(values);
    if (layout <= 11u)
        store_kick_at_start(values);
    if (layout <= 12u)
        store_voices_from_before(values);
    if (layout <= 14u)
        store_seq_from_before(values);
    store_link_to_source(values);
}
/* what a record of before layout 27 did not have, after the style rule: of every one before 20, store_floor_from_before; before 21, store_memories_at_start; before 22,
 * store_howls_at_start; before 23, store_howl_fines_at_start; before 24, store_howl_macros_at_start; before 25, store_envs_at_start; before 26, store_designs_at_start and
 * store_floor_memories_from_25; before 27, store_cables_at_start */
static void store_values_after_19(uint32_t layout, store_values_t *values)
{
    if (layout < 20u)                           /* a FLOOR with a SPEED and the old GRIT */
        store_floor_from_before(values);
    if (layout < 21u)                           /* no memories: the padding byte of layouts 15 to 20 is the first one's, and an older layout left all of them */
        store_memories_at_start(values);
    if (layout < 22u)                           /* no howls: the padding byte of layout 21 is the first one's */
        store_howls_at_start(values);
    if (layout < 23u)                           /* no fine PITCH: the padding byte of layout 22 is the first one's */
        store_howl_fines_at_start(values);
    if (layout < 24u)                           /* no loop macros: the padding byte of layout 23 is the first one's */
        store_howl_macros_at_start(values);
    if (layout < 25u)                           /* no envelopes, no VCA */
        store_envs_at_start(values);
    if (layout < 26u) {                         /* no designed knobs, and FLOOR's SPEED and GRIT kept from a start of 0 */
        store_designs_at_start(values);
        store_floor_memories_from_25(values);
    }
    if (layout < 27u)                           /* no cables on the designed knobs */
        store_cables_at_start(values);
}
/* ---- a record of layout 28 or older into layout 29 (store_values_from_28): ENV n's sequencer becomes SEQ n, its TRIGGER SEQ n ---- */
/* the synced ratio nearest a free RATE's step at `tempo` (BPM): the old step's move a frame (2^32 a step) against the clock's (2^32 a beat), the nearest by their quotient, to 1/64 */
static uint32_t store_ratio_of_rate(uint32_t rate, uint32_t tempo)
{
    uint32_t move = drone_step_q8((int32_t)(rate > 127u ? 127u : rate) * 256) >> 9, r, best = 0, best_far = 0xFFFFFFFFu;
    uint32_t beat;
    tempo = tempo < DRONE_TEMPO_LOW ? DRONE_TEMPO_LOW : tempo > DRONE_TEMPO_HIGH ? DRONE_TEMPO_HIGH : tempo;
    beat = tempo * 1622u + ((tempo * 133u) >> 8);
    for (r = 0; r < DRONE_BANK_RATIOS; r++) {    /* ratio r's step is beats / times beats: its length over the old one's is beats * move / (times * beat) */
        uint32_t step = drone_bank_beats[r] * move, want = drone_bank_times[r] * beat;
        uint32_t big = step > want ? step : want, small = step > want ? want : step, far = big / (small >> 6 ? small >> 6 : 1u);
        if (far < best_far)
            best = r, best_far = far;
    }
    return best;
}
/* the DIVISION whose loop of 16 steps is nearest a loop of `beats` / `per` beats, by their quotient */
static uint32_t store_division_nearest(uint32_t beats, uint32_t per)
{
    uint32_t d, best = 0, best_far = 0xFFFFFFFFu;
    for (d = 0; d < STORE_V29_DIVISIONS; d++) {  /* its loop is 16 / per_beat beats */
        uint32_t loop = STORE_V29_STEPS_TOP * per, old = kickseq_per_beat[d] * beats;
        uint32_t far = (loop > old ? loop : old) * 64u / (loop > old ? old : loop);
        if (far < best_far)
            best = d, best_far = far;
    }
    return best;
}
/* where its trigs are: its SHIFT cells later (a pattern's), and its PHASE / 128 of a step earlier, as steps of the SEQ (`m` / `per` of them a step of the old one), to the nearest, in its loop */
static uint32_t store_seq_shift(uint32_t shift, uint32_t phase, uint32_t m, uint32_t per, uint32_t steps)
{
    uint32_t unit = 128u * per, later = shift * m * 128u + steps * unit * 4u - phase * m;      /* in 1/(128 per) of a step, 4 loops on so it is never below 0 */
    return (later + unit / 2u) / unit % steps;
}
/* ENV n's sequencer of layout 28 (`old`: its nineteen values as they are, STORE_V28_...) as SEQ n of layout 29, as close as the kick's law of then goes; `seq`: its fifteen values
 * (STORE_V29_...: store_values_from_29 makes them layout 30's). Its step of L beats (synced:
 * its RATIO; free: the ratio nearest its RATE at `tempo`) is m steps of the finest DIVISION that makes m whole and STEPS m times its STEPS (1 with no pattern) at most 16; with none, STEPS 16
 * at the DIVISION whose loop is nearest its loop. HITS its TRIGS (1 with no pattern), SHIFT (store_seq_shift), GATE its GATE % of a step, PROB its PROB. LOOP, NAP, WAKE, L SHIFT, PAD and
 * RAND go: the kick's law has none of them */
static void store_seq_of_env(const uint8_t *old, uint32_t tempo, uint8_t *seq)
{
    uint32_t ratio = old[STORE_V28_SYNC] ? (old[STORE_V28_RATIO] < DRONE_BANK_RATIOS ? old[STORE_V28_RATIO] : DRONE_BANK_RATIOS - 1u) : store_ratio_of_rate(old[STORE_V28_RATE], tempo);
    uint32_t beats = drone_bank_beats[ratio], times = drone_bank_times[ratio], cells = old[STORE_V28_STEPS] < STORE_V29_STEPS_TOP ? old[STORE_V28_STEPS] : STORE_V29_STEPS_TOP;
    uint32_t of = cells ? cells : 1u, d, m = 0, per = 1, k, gate = old[STORE_V28_GATE] < 100u ? old[STORE_V28_GATE] : 100u, trigs = old[STORE_V28_TRIGS];
    for (k = 0; k < STORE_V29_NVALUE; k++)
        seq[k] = (uint8_t)store_seq_v29_spec[k].start;
    for (d = STORE_V29_DIVISIONS; d-- > 0u && !m;)        /* the finest first: m steps of it a step */
        if (kickseq_per_beat[d] * beats % times == 0u && kickseq_per_beat[d] * beats / times * of <= STORE_V29_STEPS_TOP)
            seq[STORE_V29_DIVISION] = (uint8_t)d, m = kickseq_per_beat[d] * beats / times;
    if (!m) {                                   /* none fits: 16 steps, m = 16 / its STEPS of them a step */
        seq[STORE_V29_DIVISION] = (uint8_t)store_division_nearest(beats * of, times);
        m = STORE_V29_STEPS_TOP, per = of;
    }
    seq[STORE_V29_STEPS] = (uint8_t)(m * of / per);
    seq[STORE_V29_HITS] = (uint8_t)(!cells ? 1u : !trigs ? 1u : trigs < cells ? trigs : cells);
    seq[STORE_V29_SHIFT] = (uint8_t)store_seq_shift(cells ? old[STORE_V28_SHIFT] % cells : 0u, old[STORE_V28_PHASE] & 127u, m, per, seq[STORE_V29_STEPS]);
    gate = (gate * m * STORE_V29_GATE_STEP + 50u * per) / (100u * per);
    seq[STORE_V29_GATE] = (uint8_t)(gate < 127u ? gate : 127u);
    seq[STORE_V29_PROB] = (uint8_t)(((old[STORE_V28_PROB] < 100u ? old[STORE_V28_PROB] : 100u) * 127u + 50u) / 100u);
}
/* the cables onto an old sequencer's knobs that SEQ n's knobs of the same meaning take: its PROB, STEPS, TRIGS (HITS), SHIFT and GATE; the others go */
static const uint8_t store_seq_cable_v28[][2] = {
    { STORE_V28_PROB, STORE_V29_PROB }, { STORE_V28_STEPS, STORE_V29_STEPS }, { STORE_V28_TRIGS, STORE_V29_HITS }, { STORE_V28_SHIFT, STORE_V29_SHIFT }, { STORE_V28_GATE, STORE_V29_GATE },
};
/* a layout 28 set (every older step done) as a layout 29 set: each envelope's ADSR and its cables as they were, its curves LIN, THRESH 0 %, SLOPE RISE, GATE OPEN and its TRIGGER SEQ n
 * (its start: zeros); its sequencer as SEQ n (store_seq_of_env, as layout 29 keeps it: its difference from store_seq_v29_start) with the cables of the same meaning; every LFO's
 * TRIGGER OFF, with no cable (zeros). Layout 28's places stay as they were */
static void store_values_from_28(store_values_t *values)
{
    uint32_t e, k, n;
    for (e = 0; e < DRONE_ENVS; e++) {
        uint8_t old[STORE_ENV_V28], seq[STORE_V29_NVALUE];
        for (k = 0; k < STORE_ENV_V28; k++)
            old[k] = (uint8_t)(values->env_v28[e][k] ^ store_env_v28_start[k]);
        store_seq_of_env(old, values->tempo, seq);
        for (k = 0; k < STORE_V29_NVALUE; k++)
            values->seq[e][k] = (uint8_t)(seq[k] ^ store_seq_v29_start(k));
        for (k = 0; k < DRONE_ENV_NPARAM; k++) {
            values->env[e][k] = k <= DRONE_ENV_RELEASE ? (uint8_t)(old[STORE_V28_ATTACK + k] ^ drone_env_start(e, k)) : 0u;
            for (n = 0; n < KNOB_MODS; n++)
                values->env_mod[e][k][n] = k <= DRONE_ENV_RELEASE ? values->env_mod_v28[e][k][n] : (knob_mod_t){ 0, 0 };
        }
        for (k = 0; k < STORE_V29_NKNOB; k++)
            store_uncabled(values->seq_mod[e][k]);
        for (k = 0; k < sizeof store_seq_cable_v28 / sizeof store_seq_cable_v28[0]; k++)
            for (n = 0; n < KNOB_MODS; n++)
                values->seq_mod[e][store_seq_cable_v28[k][1]][n] = values->env_mod_v28[e][store_seq_cable_v28[k][0] - STORE_V28_ATTACK][n];
    }
    for (k = 0; k < DRONE_BANK_LFOS * STORE_BANK_TRIG; k++) {
        (&values->bank_trig[0][0])[k] = 0;
        store_uncabled(values->bank_trig_mod[k / STORE_BANK_TRIG][k % STORE_BANK_TRIG]);
    }
}
_Static_assert(DRONE_ENV_ATTACK == 0 && DRONE_ENV_RELEASE == 3 && STORE_V28_RELEASE == STORE_V28_ATTACK + 3, "the ADSR in the same order, from layout 28's ATTACK on");

/* ---- a record of layout 29 or older into layout 30 (store_values_from_29): the sequencers' new law (seqlaw.h; Kevin's D5 and D6 of 2026-12-19: "Remove them for now") ---- */
/* an old GATE (16 places a step, a straight line) as the place of the same length on the new GATE (1/64 step x 2^((place - 1) / 14)): 0 OFF stays 0, else 1 + round(14 log2(4 old)),
 * 127 at most (the web demo's gateExp, local/seq_branches/page.html; tests/store_test.c works it out again) */
static const uint8_t store_gate_v29[128] = {
    0, 29, 43, 51, 57, 62, 65, 68, 71, 73, 76, 77, 79, 81, 82, 84, 85, 86, 87, 88, 90, 90, 91, 92, 93, 94, 95, 96, 96, 97, 98, 98,
    99, 100, 100, 101, 101, 102, 102, 103, 104, 104, 104, 105, 105, 106, 106, 107, 107, 108, 108, 108, 109, 109, 110, 110, 110, 111, 111, 111, 112, 112, 112, 113,
    113, 113, 114, 114, 114, 115, 115, 115, 115, 116, 116, 116, 116, 117, 117, 117, 118, 118, 118, 118, 118, 119, 119, 119, 119, 120, 120, 120, 120, 121, 121, 121,
    121, 121, 122, 122, 122, 122, 122, 123, 123, 123, 123, 123, 124, 124, 124, 124, 124, 124, 125, 125, 125, 125, 125, 126, 126, 126, 126, 126, 126, 127, 127, 127,
};
#define STORE_GRID_16 1u                /* GRID's place of 16 points a loop (seqlaw_grid_count) */
/* a sequencer of layout 29 (`old`: its fifteen values as they are, STORE_V29_...) as layout 30's (`seq`): STEPS, HITS and the DICE as they were, ROT its SHIFT, LENGTH its DIVISION,
 * GATE the same length (store_gate_v29); REST 0, CURVE LIN, BRANCHES 1, a flat gate curve (SHAPE FLAT, CYCLES 1, DEPTH 0, PER BAR: each hit has GATE's length), and GRID 16 when
 * STEPS is 16 (one point a step: LIN puts hit k of h at k / h of the zone, off the steps, and 16 is the only GRID an old STEPS can equal; another STEPS has no GRID). BREAK, ROLL,
 * VARY, PROB, JITTER, SWING, SPREAD and EVERY go, and PHASE is 0 (the byte was free: the gate curve as it was). Each old value is first held within its old top */
static void store_seq_from_29(const uint8_t *old, uint8_t *seq)
{
    uint32_t k, was[STORE_V29_NVALUE];
    for (k = 0; k < STORE_V29_NVALUE; k++)
        was[k] = old[k] > store_seq_v29_spec[k].top ? store_seq_v29_spec[k].top : old[k];
    for (k = 0; k < KICKSEQ_NVALUE; k++)
        seq[k] = 0;
    seq[KICKSEQ_STEPS] = (uint8_t)was[STORE_V29_STEPS];
    seq[KICKSEQ_HITS] = (uint8_t)was[STORE_V29_HITS];
    seq[KICKSEQ_ROT] = (uint8_t)was[STORE_V29_SHIFT];
    seq[KICKSEQ_CURVE] = (uint8_t)SEQLAW_LIN;
    seq[KICKSEQ_GRID] = (uint8_t)(was[STORE_V29_STEPS] == STORE_V29_STEPS_TOP ? STORE_GRID_16 : 0u);
    seq[KICKSEQ_CYCLES] = (uint8_t)kickseq_spec[KICKSEQ_CYCLES].start;
    seq[KICKSEQ_GATE] = store_gate_v29[was[STORE_V29_GATE]];
    seq[KICKSEQ_LENGTH] = (uint8_t)was[STORE_V29_DIVISION];
    seq[KICKSEQ_DICE] = (uint8_t)was[STORE_V29_DICE];
}
/* a cable's amount onto a knob whose travel goes from `old_top` steps to `new_top`: so that it moves about as many steps, amount x old_top / new_top, to the nearest (a half away from
 * 0), and never 0 when it was not */
static int8_t store_amount_scaled(int32_t amount, uint32_t old_top, uint32_t new_top)
{
    uint32_t size = (uint32_t)(amount < 0 ? -amount : amount), scaled = (size * old_top * 2u + new_top) / (2u * new_top);
    scaled = size && !scaled ? 1u : scaled;
    return (int8_t)(amount < 0 ? -(int32_t)scaled : (int32_t)scaled);
}
/* the cables onto a sequencer's knobs of layout 29 (`mod`, in place) as layout 30's: onto HITS, STEPS, SHIFT (now ROT) and GATE they stay, the counts' amounts scaled to their longer
 * travels (store_amount_scaled; GATE's as they were, though its law is now by octaves); every other cable goes. All twelve are read before one is written */
static const uint8_t store_seq_cable_v29[][4] = {     /* the old knob, the new one, the old top, the new top */
    { STORE_V29_HITS, KICKSEQ_HITS, STORE_V29_STEPS_TOP, KICKSEQ_HITS_TOP }, { STORE_V29_STEPS, KICKSEQ_STEPS, STORE_V29_STEPS_TOP, KICKSEQ_STEPS_TOP },
    { STORE_V29_SHIFT, KICKSEQ_ROT, STORE_V29_STEPS_TOP - 1u, 127 }, { STORE_V29_GATE, KICKSEQ_GATE, 1, 1 },
};
static void store_seq_cables_from_29(knob_mod_t (*mod)[KNOB_MODS])
{
    knob_mod_t old[KICKSEQ_NKNOB][KNOB_MODS];
    uint32_t k, n;
    store_bytes(old, mod, sizeof old);
    for (k = 0; k < KICKSEQ_NKNOB; k++)
        store_uncabled(mod[k]);
    for (k = 0; k < sizeof store_seq_cable_v29 / sizeof store_seq_cable_v29[0]; k++)
        for (n = 0; n < KNOB_MODS; n++) {
            const knob_mod_t *cable = &old[store_seq_cable_v29[k][0]][n];
            mod[store_seq_cable_v29[k][1]][n] = (knob_mod_t){ cable->from, store_amount_scaled(cable->amount, store_seq_cable_v29[k][2], store_seq_cable_v29[k][3]) };
        }
}
/* a layout 29 set (every older step done) as a layout 30 set: the kick's sequencer (as it is) and SEQ 1 .. 12 (each value as its difference from its start: layout 29's,
 * store_seq_v29_start, then layout 30's, drone_seq_start) by store_seq_from_29, and the cables onto their knobs by store_seq_cables_from_29 */
static void store_values_from_29(store_values_t *values)
{
    uint8_t old[STORE_V29_NVALUE], seq[KICKSEQ_NVALUE];
    uint32_t s, k;
    store_seq_from_29(values->kick_seq, seq);
    store_bytes(values->kick_seq, seq, sizeof seq);
    store_seq_cables_from_29(values->kick_seq_mod);
    for (s = 0; s < DRONE_SEQS; s++) {
        for (k = 0; k < STORE_V29_NVALUE; k++)
            old[k] = (uint8_t)(values->seq[s][k] ^ store_seq_v29_start(k));
        store_seq_from_29(old, seq);
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            values->seq[s][k] = (uint8_t)(seq[k] ^ drone_seq_start(k));
        store_seq_cables_from_29(values->seq_mod[s]);
    }
}
/* the first `size` bytes of a record's values (those of an older layout that this layout's are the start of) unpacked, and every byte after them 0: what the layouts since have, at its start (a
 * room that held other values before has none of them left) */
static void store_values_first(const store_record_t *record, store_values_t *values, uint32_t size)
{
    uint32_t n;
    for (n = size; n < sizeof *values; n++)
        ((uint8_t *)values)[n] = 0;
    store_unpack(record->values, sizeof record->values, values, size);
}
/* the values of a valid record into `room` (not in the record): of this layout unpacked; of layout 27 or older as it has them (store_values_take_27), then made a layout 28 set
 * (store_values_from_27). Then of every one before 33, store_mixer_from_32; of every one before 16, store_values_from_15; of layouts 12 to 17, the kick's FILTER as HP and LP (store_kick_from_filter), of layout 18 LP open (store_kick_from_18); of
 * every one, a voice's level held within the fader, then store_styles_by_rule (of a layout before 13 with no OP5 of its own: it is a start's); of every one before 20, store_floor_from_before; of every
 * one before 21, store_memories_at_start; of every one before 22, store_howls_at_start; of every one before 23, store_howl_fines_at_start; of every one before 24, store_howl_macros_at_start; of every
 * one before 25, store_envs_at_start; of every one before 26, store_designs_at_start and store_floor_memories_from_25; of every one before 27, store_cables_at_start; of every one before 29,
 * store_values_from_28; of every one before 30, store_values_from_29 (layout 29's bytes are this layout's); of every one, each cable whole (store_cables_taken). The values are `room`'s
 * `values` after it */
static void store_values_take(const store_record_t *record, store_room_t *room)
{
    store_values_t *values = &room->values;
    uint32_t v, layout = record->layout;
    if (layout == STORE_LAYOUT) {
        store_unpack(record->values, sizeof record->values, values, sizeof *values);
    } else if (layout == 32u) {                 /* layout 32's values are the first part of this layout's: the selection at its start */
        store_values_first(record, values, STORE_VALUES_V32);
    } else if (layout == 31u) {                 /* layout 31's values are the first part of this layout's: its TAIL as it saved it */
        store_values_first(record, values, STORE_VALUES_V31);
    } else if (layout == 30u || layout == 29u) {        /* layout 29's and 30's values are the first part of this layout's (what the sequencers' mean changed in 30: store_values_from_29) */
        store_values_first(record, values, STORE_VALUES_V30);
        values->kick_tail = 0;                  /* TAIL's byte is the old struct's padding, which a record of layout 30 has in its last byte: 0 as the rest of TAIL (50, no cable) */
    } else if (layout == 28u) {                 /* layout 28's values are the first part of this layout's */
        store_values_first(record, values, STORE_VALUES_V28);
    } else {
        store_values_take_27(record, &room->before);
        store_values_from_27(room);
    }
    if (layout < STORE_LAYOUT)                  /* the mixer's places of before as the SQUARE curve's: before any step below puts a channel at its start */
        store_mixer_from_32(values);
    if (layout < 16u)
        store_values_from_15(layout, values);
    if (layout == 18u)                          /* a kick with no low-pass */
        store_kick_from_18(values);
    else if (layout >= 12u && layout < 18u)     /* a kick with a FILTER: the older ones have the kick at its start */
        store_kick_from_filter(values);
    for (v = 0; v < DRONE_VOICES; v++)          /* a voice's level is within the fader, whatever the record says */
        values->mixer[v].value[MIXER_LEVEL] = (uint8_t)mixer_fader_held(values->mixer[v].value[MIXER_LEVEL]);
    store_styles_by_rule(values, layout >= 13u);
    store_values_after_19(layout, values);
    if (layout < 29u)                           /* the envelopes' sequencers as SEQ 1 .. 12 */
        store_values_from_28(values);
    if (layout < 30u)                           /* the sequencers' new law */
        store_values_from_29(values);
    store_cables_taken(values);
}

/* what a start takes of the values, after store_values_take: the DJ filter's FILTER in its middle (the filter off; the
 * resonances stay as saved), and the mutes as saved, every voice muted too (mixer_muted_at_start) */
static void store_values_at_start(store_values_t *values)
{
    values->dj[DRONE_DJ_KNOB_FILTER] = DRONE_DJ_MIDDLE;
    values->muted = (uint8_t)mixer_muted_at_start(values->muted);
}

/* the slot of the record saved last, or -1: no slot has a saved record */
static int32_t store_newest(const store_record_t record[STORE_SLOTS])
{
    int32_t newest = -1;
    uint32_t slot;
    for (slot = 0; slot < STORE_SLOTS; slot++)
        if (store_valid(&record[slot]) && (newest < 0 || record[slot].count > record[newest].count))
            newest = (int32_t)slot;
    return newest;
}

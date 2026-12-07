/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* A style: a patch (drone.h) made in advance, for a voice that is played and not built. The one who plays chooses
 * the style with a knob, STYLE, and has a free frequency and a few knobs, the same on every style:
 *   TONE   dark to bright        GRIT   clean to rough        SPEED  the speed of the style's LFOs
 * and at its end, the band (the engine's drone_band): HP the low cut, LP the high cut (its width is LP less
 * HP), POSITION moves the two. At power-on it is open: HP 0, LP at the top, POSITION in the middle.
 * The voice's level, pan and sends are the mixer's (mixer.h): a style leaves them at 0.
 * BOW is the style of OP5 and of no other voice (DRONE_STRING_VOICE: the engine plays a string only there): OP5's STYLE is always BOW, with no push from an LFO and no LFO amount onto STYLE,
 * and the STYLE of OP1 to OP4 is never BOW, by the knob or by a push (style_allowed). STYLE_BOW keeps its number, 6, so that a saved style keeps its meaning; the other nine are the stops of the
 * STYLE knob in order, BOW skipped (style_stop, style_turned, style_now).
 * (BOW is not as the others: it is a bowed string, and its knobs are the bow's and the string's: TONE is the bow's PRESS,
 * GRIT is its POINT, SPEED is the bow's speed, and nine more that no other style has: BOUNCE,
 * RING and BRIGHT, in the second and the third layer, and in a fourth layer STRUCTURE. They are the engine's string values, the knob's value as it is (drone.h: DRONE_STRING_...).
 * The fourth layer also has FEEDBACK, and a fifth the rest of the string's loop: COMB, COMB FREQ, CUTOFF and RESONANCE (drone.h: DRONE_LOOP_...), the knob's value as it is.
 * The loop takes a sound back: the string's own (SOURCE SELF) goes back into the bow's speed; another voice's, OP1 to OP4 (`bow_source`, on its ALGORITHM) pushes the string. A BOW takes one of the
 * two, never both. FEEDBACK is how much, for both.
 * SYMPA and TUNE (the two sympathetic strings) have no knob since the loop came, and the engine has no such strings any more (drone.h: their places stay).
 * LINK and OWN, the voices' link, have no knob since layout 16: the link stays only as a BOW's SOURCE.)
 * RUNGLER, METAL and FORMULA (on the screen RUNG, METAL and FORM) are each a sound engine of its own (drone.h: a voice's source), then a low-pass and a level: TONE, GRIT, SPEED and LINK do what they do on
 * FLOOR (TONE opens the low-pass, GRIT its resonance, SPEED the one LFO that moves its cutoff a little). RUNGLER is two oscillators and a shift register that drive each
 * other (a Benjolin's rungler), METAL a piece of metal hit by dust (a string, a bar or a bell), FORMULA one formula of a counter t (bytebeat), its clock 64 steps a cycle of
 * the FREQ. They have a fourth layer, four knobs the three share, SOURCE1 to SOURCE4, the engine's four values as the knob is (drone.h: DRONE_SOURCE_...):
 * RUNGLER's RATE (B's clock), RUNG (how far the rung bends the two), LOOP (how often the register keeps its own bit) and XOR (its TONE: A's triangle to the squares'
 * exclusive-or); METAL's SHAPE, RING, DUST (hits a second) and HIT (soft to hard); FORMULA's FORM (which of 16), A, B and LOOP (its length in steps of t, or endless).
 * FLOOR is not as the others: its three knobs are macros (drone.h: drone_link_t), as Kevin designed them in Macro Craft. KNOB1 is the voice's FREQ, the one knob and the same value everywhere, and its HP, its cutoff
 * and its GAIN go with it: they are added to the HP and the GAIN that the voice has. MOV (PLAY_SPEED's place) is how much it moves: the second oscillator's detune, the two LFOs' speeds, how far they go, and how far LFO 1
 * bends the speed of LFO 2. GRIT (PLAY_GRIT) is the resonance, a wave folder and a noise of its own. Each starts at 0 (play_knob_start). It has no TONE: PLAY_TONE does nothing on it.
 * A FLOOR's HOWL is four macros too, its loop (Kevin's D14, D15, D18 to D20, 2026-12-06): FBK, PTCH, GRIT and FLD (`howl_macro`) set its seven values by links (style_floor_howl_links), in the place of the
 * seven knobs every other style has. style_patch works them out (no LFO moves them, so once is enough): the voice's own seven stay as they are, for a style that is not FLOOR.
 * A style says what TONE and GRIT move in its patch (its routes). A knob at 64 leaves the patch as the style has it.
 * The bank's LFOs (drone.h) move a voice through cables of its own, onto each value that a knob of the play page
 * holds: its FREQ (an octave each way), TONE, GRIT and SPEED (as if the knob went its whole range each way),
 * GAIN (its level, the mixer's), and the band's HP, POSITION and LP (their whole range each way), and a BOW's BOUNCE, RING, BRIGHT, STRUCTURE and its loop's five,
 * and the four SOURCE knobs of RUNGLER, METAL and FORMULA. They move its STYLE too (the whole list each way),
 * but not in the engine: a style is a whole patch, so the main loop gives the engine the patch of the style the
 * voice has now (style_pushed, style_now). OP5, the BOW, has no amount onto its STYLE.
 * Each style of OP1 to OP4 keeps its own values (style_memory_t, play_style_set): when the STYLE knob leaves a style, the voice's knobs, its GAIN and the LFO amounts onto them stay in that
 * style's memory, and the ones of the style it comes to come back, so that a player who goes back finds the style as it was. Its FREQ, the amounts onto FREQ (the pitch) and onto STYLE,
 * its SOURCE, its disruptors and its HOWL (a feedback effect after its GAIN, drone.h: seven values of its own, `howl`) are the voice's, whatever the style. An LFO that pushes the style does not: the voice plays the pushed style with the values in hand.
 * style_patch() makes the engine's controls for a voice from its style, its frequency and its knobs. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "drone.h"
#include "mixer.h"                      /* a voice's GAIN, which each style keeps (play_style_set), is its channel's level */

enum { STYLE_FLOOR, STYLE_REED, STYLE_GLASS, STYLE_GROWL, STYLE_TIDE, STYLE_PULSE, STYLE_BOW, STYLE_RUNGLER, STYLE_METAL, STYLE_FORMULA, STYLE_NSTYLE };
enum { PLAY_TONE, PLAY_STYLE, PLAY_GRIT, PLAY_LINK, PLAY_SPEED, PLAY_OWN, PLAY_HP, PLAY_POS, PLAY_LP, PLAY_RING, PLAY_BRIGHT, PLAY_BOUNCE, PLAY_STRUCTURE, PLAY_TUNE, PLAY_SYMPA,
       PLAY_FEEDBACK, PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE, PLAY_SOURCE1, PLAY_SOURCE2, PLAY_SOURCE3, PLAY_SOURCE4, PLAY_NKNOB };
#define PLAY_KNOB_MIDDLE 64
static const param_spec_t play_knob_spec[PLAY_NKNOB] = {
    [PLAY_TONE] = { 127, 4, PLAY_KNOB_MIDDLE }, [PLAY_GRIT] = { 127, 4, PLAY_KNOB_MIDDLE },
    [PLAY_STYLE] = { STYLE_NSTYLE - 1, 1, STYLE_FLOOR },        /* a choice: a style a click */
    [PLAY_LINK] = { 127, 4, 0 }, [PLAY_SPEED] = { 127, 4, PLAY_KNOB_MIDDLE },     /* LINK and OWN: no knob since layout 16, the saved places stay; the store puts them at these */
    [PLAY_OWN] = { 127, 4, 127 },
    [PLAY_HP] = { 127, 4, 0 }, [PLAY_POS] = { 127, 4, PLAY_KNOB_MIDDLE }, [PLAY_LP] = { 127, 4, 127 },
    [PLAY_RING] = { 127, 4, DRONE_STRING_RING_START }, [PLAY_BRIGHT] = { 127, 4, DRONE_STRING_BRIGHT_START },    /* a BOW's, as the engine starts them */
    [PLAY_BOUNCE] = { 127, 4, DRONE_STRING_BOUNCE_START },
    [PLAY_STRUCTURE] = { 127, 4, PLAY_KNOB_MIDDLE },    /* a BOW's: 64 is a string in tune */
    [PLAY_TUNE] = { 127, 4, 64 },                       /* a BOW's until its loop came: no knob any more (64 is a fifth and an octave) */
    [PLAY_SYMPA] = { 127, 4, 0 },                       /* a BOW's until its loop came: no knob any more, the two sympathetic strings off (style_patch) */
    /* a BOW's own loop, as the engine starts it (drone_loop_spec): FEEDBACK 0 (off), COMB 0, COMB FREQ 184 Hz, CUTOFF 127 (no cut), RESONANCE 0 */
    [PLAY_FEEDBACK] = { 127, 4, 0 }, [PLAY_COMB] = { 127, 4, 0 }, [PLAY_COMB_FREQ] = { 127, 4, 51 }, [PLAY_CUTOFF] = { 127, 4, 127 }, [PLAY_RESONANCE] = { 127, 4, 0 },
    /* RUNGLER's, METAL's and FORMULA's four, as the engine starts them (drone_source_spec) */
    [PLAY_SOURCE1] = { 127, 4, DRONE_SOURCE1_START }, [PLAY_SOURCE2] = { 127, 4, DRONE_SOURCE2_START }, [PLAY_SOURCE3] = { 127, 4, DRONE_SOURCE3_START },
    [PLAY_SOURCE4] = { 127, 4, DRONE_SOURCE4_START },
};
/* the frequency of a voice's first oscillator, in 1/128 of a semitone from the engine's pitch 0 (8.2 Hz): no notes,
 * any value. Its other oscillators stay as far from the first one as the style has them */
#define PLAY_FREQ_TOP (127u * 128u)
#define PLAY_SPEED_REACH 24             /* SPEED at an end: the LFOs four times slower or faster */
enum { PLAY_BANKED_FREQ, PLAY_BANKED_TONE, PLAY_BANKED_STYLE, PLAY_BANKED_GRIT, PLAY_BANKED_LINK, PLAY_BANKED_SPEED, PLAY_BANKED_GAIN, PLAY_BANKED_OWN,
       PLAY_BANKED_HP, PLAY_BANKED_POS, PLAY_BANKED_LP, PLAY_BANKED_RING, PLAY_BANKED_BRIGHT, PLAY_BANKED_BOUNCE, PLAY_BANKED_STRUCTURE, PLAY_BANKED_TUNE, PLAY_BANKED_SYMPA,
       PLAY_BANKED_FEEDBACK, PLAY_BANKED_COMB, PLAY_BANKED_COMB_FREQ, PLAY_BANKED_CUTOFF, PLAY_BANKED_RESONANCE,
       PLAY_BANKED_SOURCE1, PLAY_BANKED_SOURCE2, PLAY_BANKED_SOURCE3, PLAY_BANKED_SOURCE4, PLAY_NBANKED };  /* what the bank moves */

/* a FLOOR's loop macros, the places of `howl_macro`: FBK, GRIT and FLD 0 .. 127, as a knob; PTCH 0 .. PLAY_HOWL_PTCH_TOP, in 1/128 semitone over the voice's FREQ, turned as FREQ is (no step of a semitone) */
enum { PLAY_HOWL_FBK, PLAY_HOWL_PTCH, PLAY_HOWL_GRIT, PLAY_HOWL_FLD, PLAY_NHOWL_MACRO };
#define PLAY_HOWL_PTCH_TOP (17u * 128u)         /* +17 semitones */
static const uint16_t play_howl_macro_top[PLAY_NHOWL_MACRO] = { 127, PLAY_HOWL_PTCH_TOP, 127, 127 };

typedef struct {
    uint8_t bow_source;                 /* a BOW's SOURCE: what its loop takes, DRONE_LOOP_SELF or a voice, 1 .. DRONE_VOICES (OP1 .. OP5) */
    int8_t style_push;                  /* what the bank's LFOs add to its STYLE knob now, in styles (style_pushed) */
    uint16_t freq;
    uint8_t knob[PLAY_NKNOB];           /* PLAY_STYLE: the style it is set on, STYLE_... */
    uint8_t dis[DRONE_DISRUPTORS];      /* how much of each disruptor it takes */
    uint8_t dis_to[DRONE_DISRUPTORS];   /* DRONE_TO_...: where it takes it */
    int8_t bank_amount[PLAY_NBANKED][DRONE_BANK_LFOS];      /* the bank's cables onto it, -100 .. 100; 0: none */
    uint8_t howl[DRONE_HOWL_NPARAM];    /* its HOWL (drone.h: DRONE_HOWL_...), whatever the style; no LFO moves them. Last: the saved record has them apart (store.h) */
    uint8_t howl_fine;                  /* its howl's PITCH above the whole semitones of `howl`, 1/128 semitone (0 .. 127; 0 at PITCH's top): the saved record has it apart too, after the howls */
    uint16_t howl_macro[PLAY_NHOWL_MACRO];      /* its loop macros, heard on a FLOOR alone (PLAY_HOWL_...), whatever the style; no LFO moves them. The saved record has them apart too, after the fines */
    uint8_t vca_less;                   /* its VCA's level (drone.h: after its HOWL), 0 .. DRONE_VCA_TOP %, as DRONE_VCA_TOP less it: 0 is 100 %, as at a start (play_vca), whatever
                                         * the style. The saved record has it apart too */
    int8_t vca_bank[DRONE_BANK_LFOS];   /* the bank LFOs' amounts onto it, -100 .. 100: the voice's, not a style's (no PLAY_BANKED_ place) */
    int8_t vca_env[DRONE_ENVS];         /* the envelopes' amounts onto it, -100 .. 100 */
} play_voice_t;
/* the pitch of a voice's howl in 1/128 semitone, 0 .. DRONE_HOWL_PITCH_TOP (3072 is the voice's FREQ): its whole semitones and the part of one above them (a fine past 127, or a whole PITCH past its top, is held to its range); and the voice's howl set to a pitch */
static uint32_t play_howl_pitch(const play_voice_t *play)
{
    uint32_t whole = play->howl[DRONE_HOWL_PITCH] > drone_howl_spec[DRONE_HOWL_PITCH].top ? drone_howl_spec[DRONE_HOWL_PITCH].top : play->howl[DRONE_HOWL_PITCH];
    return whole * 128u + (whole < drone_howl_spec[DRONE_HOWL_PITCH].top ? play->howl_fine & 127u : 0u);
}
/* a voice's VCA level, 0 .. DRONE_VCA_TOP %: one past it (a record not ours) is 0 % */
static uint32_t play_vca(const play_voice_t *play)
{
    return play->vca_less < DRONE_VCA_TOP ? DRONE_VCA_TOP - play->vca_less : 0u;
}
static void play_howl_pitch_set(play_voice_t *play, uint32_t pitch)
{
    pitch = pitch > DRONE_HOWL_PITCH_TOP ? DRONE_HOWL_PITCH_TOP : pitch;
    play->howl[DRONE_HOWL_PITCH] = (uint8_t)(pitch / 128u);
    play->howl_fine = (uint8_t)(pitch % 128u);
}

/* each voice's frequency at a start: 92, 159, 228, 292 and 360 Hz, about 67 Hz apart, so no chord: no two of them a unison, an octave, a fifth or a fourth
 * apart (40 cents and more off), nor a third or a sixth (20 cents and more off). OP4's and OP5's go on from the first three's (V0.20's), as far apart in hertz */
static const uint16_t play_freq_at_start[] = { 5376, 6577, 7377, 7923, 8387 };
_Static_assert(sizeof play_freq_at_start / sizeof play_freq_at_start[0] == DRONE_VOICES, "a frequency for each voice");
/* a style whose knobs are macros: FLOOR. Its KNOB1 is the voice's FREQ, PLAY_SPEED is its MOV, and it has no TONE */
static int style_macros(uint32_t style)
{
    return style == STYLE_FLOOR;
}
/* where a knob starts on a voice of this style: MOV and GRIT, as macros, at 0 */
static uint8_t play_knob_start(uint32_t style, uint32_t knob)
{
    return (uint8_t)(style_macros(style) && (knob == PLAY_SPEED || knob == PLAY_GRIT) ? 0 : play_knob_spec[knob].start);
}
/* voice `v` as the instrument starts it with nothing saved (and as a record of fewer voices gives the ones it did not have): its own style (the v-th, FLOOR to GROWL; OP5 the BOW), its own
 * frequency, its knobs at their start, its SOURCE SELF, no disruptor, no LFO on it, its howl at its start (MIX 0: none), its VCA at 100 % with no amount onto it */
static void play_voice_start(play_voice_t *play, uint32_t v)
{
    uint32_t k;
    *play = (play_voice_t){ .freq = play_freq_at_start[v % DRONE_VOICES] };
    play->knob[PLAY_STYLE] = (uint8_t)(v == DRONE_STRING_VOICE ? STYLE_BOW : v % STYLE_NSTYLE);
    for (k = 0; k < PLAY_NKNOB; k++)
        if (k != PLAY_STYLE)
            play->knob[k] = play_knob_start(play->knob[PLAY_STYLE], k);
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        play->howl[k] = drone_howl_spec[k].start;
}

/* what a style of a voice keeps while the voice has another: its knobs, its GAIN and the LFO amounts onto them. Each is kept as its difference from the style's start (a knob XOR
 * play_knob_start, the GAIN XOR the level's start, an amount as it is: its start is 0), so that a style never left is all zeros, and the save packs it into almost nothing (store.h).
 * The STYLE knob's place says that the style was left once and has its values here (STYLE_MEMORY_KEPT); 0: it has none, and a turn to it keeps the values in hand */
#define STYLE_MEMORY_KEPT 1u
typedef struct {
    uint8_t knob[PLAY_NKNOB];           /* PLAY_STYLE's place: STYLE_MEMORY_KEPT, or 0 */
    uint8_t gain;
    int8_t bank_amount[PLAY_NBANKED][DRONE_BANK_LFOS];     /* PLAY_BANKED_FREQ's and PLAY_BANKED_STYLE's rows: 0, they are the voice's */
} style_memory_t;
static int style_memory_row(uint32_t banked)    /* an amount that the style keeps: not the pitch's (it is the voice's FREQ), not the STYLE's */
{
    return banked != PLAY_BANKED_FREQ && banked != PLAY_BANKED_STYLE;
}
/* the voice's values into the memory of the style its knob is on (`memory`: the voice's, a style each; 0: OP5, which has none). Its knob's, not the one an LFO pushes it to: the
 * values the player set are that style's */
static void style_memory_keep(const play_voice_t *play, uint32_t gain, style_memory_t *memory)
{
    uint32_t style = play->knob[PLAY_STYLE], k, l;
    style_memory_t *kept;
    if (!memory || style >= STYLE_NSTYLE)
        return;
    kept = &memory[style];
    for (k = 0; k < PLAY_NKNOB; k++)
        kept->knob[k] = (uint8_t)(k == PLAY_STYLE ? STYLE_MEMORY_KEPT : play->knob[k] ^ play_knob_start(style, k));
    kept->gain = (uint8_t)(gain ^ mixer_spec[MIXER_LEVEL].start);
    for (k = 0; k < PLAY_NBANKED; k++)
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            kept->bank_amount[k][l] = style_memory_row(k) ? play->bank_amount[k][l] : 0;
}
/* the STYLE knob set on `style`, as the play page's ALGORITHM and the serial port's S set it: the values of the style it leaves go into its memory, and the ones of `style` come back
 * (a style never left: the values in hand stay, so that its first turn sounds as a turn did before, with no jump of the level: Kevin, D42), the GAIN within the fader. The memory of the style it comes to is then emptied: its values are the voice's now, and the save
 * is smaller. The same style, a style that does not exist, or OP5 (`memory` 0): only the knob, as before */
static void play_style_set(play_voice_t *play, uint8_t *gain, style_memory_t *memory, uint32_t style)
{
    style_memory_t *back;
    uint32_t k, l;
    if (!memory || style == play->knob[PLAY_STYLE] || style >= STYLE_NSTYLE) {
        play->knob[PLAY_STYLE] = (uint8_t)style;
        return;
    }
    style_memory_keep(play, *gain, memory);
    back = &memory[style];
    play->knob[PLAY_STYLE] = (uint8_t)style;
    if (back->knob[PLAY_STYLE] != STYLE_MEMORY_KEPT)
        return;
    for (k = 0; k < PLAY_NKNOB; k++)
        if (k != PLAY_STYLE)
            play->knob[k] = (uint8_t)(back->knob[k] ^ play_knob_start(style, k));
    *gain = (uint8_t)mixer_fader_held(back->gain ^ mixer_spec[MIXER_LEVEL].start);
    for (k = 0; k < PLAY_NBANKED; k++)
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            if (style_memory_row(k))
                play->bank_amount[k][l] = back->bank_amount[k][l];
    *back = (style_memory_t){ .gain = 0 };
}

#define STYLE_ROUTES 3u
#define STYLE_TO_FB DRONE_SLOTS         /* a route's block: not a block, the feedback cable's level */
typedef struct {                        /* a knob to a value: at an end of the knob the value is `reach` from the style's own */
    uint8_t knob, block, param;
    int8_t reach;                       /* 0: no route */
} style_route_t;
typedef struct {
    const char *name;
    drone_voice_controls_t patch;       /* the first block is an oscillator */
    style_route_t route[STYLE_ROUTES];
} style_t;
_Static_assert(STYLE_ROUTES == DRONE_BANK_ROUTES && STYLE_TO_FB == DRONE_SLOTS, "each route of a style is a route of the bank's cables");

#define STYLE_LFO(speed, wave, depth) { [DRONE_LFO_SPEED] = (speed), [DRONE_LFO_WAVE] = (wave), [DRONE_LFO_DEPTH] = (depth) }
/* a block: its type, its kind, its values, then its cables from the LFOs if it has any */
#define STYLE_BLOCK(block_type, block_kind, ...) { .type = (block_type), .kind = (block_kind), .param = __VA_ARGS__ }
#define STYLE_FADE { [DRONE_FADE] = 96 }
#define STYLE_SOURCE(wave, level) {                                                                                     \
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, (wave), { 42, 64 } ),                                                    \
                   STYLE_BLOCK(DRONE_BLOCK_VCF, DRONE_LADDER, { STYLE_SOURCE_CUTOFF, 0 }, { [DRONE_VCF_CUTOFF] = { 12 } } ), \
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { (level) } ) },                                                      \
        .lfo = { STYLE_LFO(30, DRONE_LFO_SINE, 64) },                                                                   \
        .param = STYLE_FADE,                                                                                            \
    }
#define STYLE_SOURCE_CUTOFF 112         /* 3.5 kHz */
/* FLOOR's links, the values of Kevin's design in Macro Craft (2026-12-04). FREQ's 0 is the lowest frequency and its top STYLE_MACRO_FREQ_TOP, 440 Hz; above that they stay at their end */
#define STYLE_MACRO_FREQ_TOP 8834
#define STYLE_LINK(macro, kind, curve, top, left, right, ...) { macro, kind, curve, top, left, right, (uint16_t)offsetof(drone_voice_controls_t, __VA_ARGS__) }
static const drone_link_t style_floor_links[] = {
    STYLE_LINK(DRONE_MACRO_FREQ, DRONE_LINK_ADD,    1, 127, 0, 39, band_low),                               /* none .. 170 Hz */
    STYLE_LINK(DRONE_MACRO_FREQ, DRONE_LINK_SET,    0, 127, 88, 60, block[2].param[DRONE_VCF_CUTOFF]),      /* 1.2 kHz .. 320 Hz */
    STYLE_LINK(DRONE_MACRO_FREQ, DRONE_LINK_ADD_ON, 0, DRONE_FADER_TOP, 119 - 127, 136 - 127, param[DRONE_LEVEL]),      /* -3 .. +4 dB of the GAIN that it has */
    STYLE_LINK(DRONE_MACRO_MOV, DRONE_LINK_FINE, 0, 0, 64 - 72, 105 - 72, block[1].param[DRONE_VCO_PITCH]),             /* 0 .. 32 cents over the first, in the patch 6 */
    STYLE_LINK(DRONE_MACRO_MOV, DRONE_LINK_SET, 0, 0, 90, 117, lfo[1][DRONE_LFO_SPEED]),                    /* 0.3 s .. 72 ms */
    STYLE_LINK(DRONE_MACRO_MOV, DRONE_LINK_SET, 0, 0, 1, 15, block[3].amount[DRONE_VCA_LEVEL][0]),        /* +0 .. +7 % */
    STYLE_LINK(DRONE_MACRO_MOV, DRONE_LINK_SET, 0, 0, 0, 55, block[1].amount[DRONE_VCO_PITCH][1]),          /* 0 .. 330 cents */
    STYLE_LINK(DRONE_MACRO_MOV, DRONE_LINK_SET, 0, 0, 40, 108, lfo[0][DRONE_LFO_SPEED]),                    /* 6.2 s .. 0.1 s */
    STYLE_LINK(DRONE_MACRO_MOV, DRONE_LINK_SET, 0, 0, 0, -100, lfo_amount[1][DRONE_LFO_TO_SPEED][0]),       /* LFO 1 at its top: LFO 2 as it is .. half as fast */
    STYLE_LINK(DRONE_MACRO_GRIT, DRONE_LINK_SET, 1, 0, 0, 14, block[2].param[DRONE_VCF_RESONANCE]),
    STYLE_LINK(DRONE_MACRO_GRIT, DRONE_LINK_SET, 0, 0, 0, 77, fold),                                        /* off .. 5.8 times higher, folded back */
    STYLE_LINK(DRONE_MACRO_GRIT, DRONE_LINK_SET, 1, 0, 0, 65, noise),
    STYLE_LINK(DRONE_MACRO_GRIT, DRONE_LINK_SET, 1, 0, 11, 4, noise_own[DRONE_NOISE_BITS]),                 /* 12 .. 5 bits */
    STYLE_LINK(DRONE_MACRO_GRIT, DRONE_LINK_SET, 0, 0, 127, 87, noise_own[DRONE_NOISE_DUST]),
    STYLE_LINK(DRONE_MACRO_GRIT, DRONE_LINK_SET, 1, 0, 0, 55, noise_own[DRONE_NOISE_RATE]),                 /* 0.7 .. 86 values a second */
    /* the loop's GRIT onto the voice's RESONANCE (Kevin, D37: as his design, not the loop's), added to GRIT's as Macro Craft adds two links on one value: its rest, 20, plus
     * each link's move from it, so this one goes -20 .. +107, early, and the sum is held within 0 .. 127 */
    STYLE_LINK(DRONE_MACRO_LOOP_GRIT, DRONE_LINK_ADD, DRONE_LINK_EARLY, 127, -20, 107, block[2].param[DRONE_VCF_RESONANCE]),
};
/* FLOOR's loop: the links of its four loop macros (PLAY_HOWL_..., `macro` is their place) onto its howl, Kevin's design in Macro Craft (D14, 2026-12-06). DETUNE takes two: PTCH's, then FLD's added to it */
static const drone_link_t style_floor_howl_links[] = {
    STYLE_LINK(PLAY_HOWL_FBK, DRONE_LINK_SET, DRONE_LINK_EVEN, 0, 0, 127, howl[DRONE_HOWL_FEEDBACK]),        /* 0 .. 127 % */
    STYLE_LINK(PLAY_HOWL_FBK, DRONE_LINK_SET, DRONE_LINK_EARLY, 0, 0, 127, howl[DRONE_HOWL_MIX]),           /* none .. all of it */
    STYLE_LINK(PLAY_HOWL_PTCH, DRONE_LINK_HOWL_PITCH, DRONE_LINK_EVEN, 0, DRONE_HOWL_PITCH_MIDDLE * 128, DRONE_HOWL_PITCH_MIDDLE * 128 + PLAY_HOWL_PTCH_TOP, howl[DRONE_HOWL_PITCH]),   /* 0 .. +17 semitones */
    STYLE_LINK(PLAY_HOWL_PTCH, DRONE_LINK_SET, DRONE_LINK_EVEN, 0, 92, 0, howl[DRONE_HOWL_DETUNE]),
    STYLE_LINK(PLAY_HOWL_GRIT, DRONE_LINK_SET, DRONE_LINK_EVEN, 0, 56, 107, howl[DRONE_HOWL_CUTOFF]),
    STYLE_LINK(PLAY_HOWL_GRIT, DRONE_LINK_SET, DRONE_LINK_EVEN, 0, 0, 0, howl[DRONE_HOWL_RESONANCE]),      /* the loop's own RESONANCE stays 0: GRIT moves the voice's (D37, style_floor_links) */
    STYLE_LINK(PLAY_HOWL_FLD, DRONE_LINK_SET, DRONE_LINK_EVEN, 0, 0, 127, howl[DRONE_HOWL_FOLD]),
    STYLE_LINK(PLAY_HOWL_FLD, DRONE_LINK_ADD, DRONE_LINK_EVEN, 127, 0, 78, howl[DRONE_HOWL_DETUNE]),
};
static const style_t style_list[STYLE_NSTYLE] = {
    [STYLE_FLOOR] = { "FLOOR", {                /* two saws a little apart, slow: a deep, wide drone */
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_SAW, { 42, 64 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_SAW, { 42, 72 }, { [DRONE_VCO_PITCH] = { 0, 4 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCF, DRONE_LADDER, { 70, 20 }, { [DRONE_VCF_CUTOFF] = { 30 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { 80 } ) },
        .lfo = { STYLE_LFO(30, DRONE_LFO_SINE, 64), STYLE_LFO(22, DRONE_LFO_TRIANGLE, 64) },
        .param = STYLE_FADE,
        .link = style_floor_links, .links = sizeof style_floor_links / sizeof style_floor_links[0],
    }, { { 0 } } },                             /* no route: its knobs are macros */
    [STYLE_REED] = { "REED", {                  /* a square near the MS-20's resonance, with vibrato: nasal, it sings */
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_SQUARE, { 42, 64 }, { [DRONE_VCO_PITCH] = { 3 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCF, DRONE_MS20, { 84, 80 }, { [DRONE_VCF_CUTOFF] = { 0, 15 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { 110 } ) },
        .lfo = { STYLE_LFO(100, DRONE_LFO_SINE, 64), STYLE_LFO(36, DRONE_LFO_TRIANGLE, 64) },
        .param = STYLE_FADE,
    }, { { PLAY_TONE, 1, DRONE_VCF_CUTOFF, 36 }, { PLAY_GRIT, 1, DRONE_VCF_RESONANCE, 47 } } },
    [STYLE_GLASS] = { "GLASS", {                /* a triangle with a short cable round the Wasp: thin, it rings as metal */
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_TRIANGLE, { 42, 64 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCF, DRONE_WASP, { 100, 90 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { 110 } ) },
        .lfo = { STYLE_LFO(50, DRONE_LFO_SINE, 64) },
        .fb = { [DRONE_FB_FROM] = 1, [DRONE_FB_TO] = 1, [DRONE_FB_LEVEL] = 50, [DRONE_FB_TIME] = 16 },
        .fb_amount = { 20 },
        .param = STYLE_FADE,
    }, { { PLAY_TONE, 1, DRONE_VCF_CUTOFF, 27 }, { PLAY_GRIT, STYLE_TO_FB, 0, 50 }, { PLAY_GRIT, 1, DRONE_VCF_RESONANCE, 20 } } },
    [STYLE_GROWL] = { "GROWL", {                /* a saw, the Polivoks and a loud cable, one LFO moves another: rough, not stable */
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_SAW, { 42, 64 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCF, DRONE_POLIVOKS, { 60, 100 }, { [DRONE_VCF_CUTOFF] = { 25 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { 90 } ) },
        .lfo = { STYLE_LFO(70, DRONE_LFO_SAW, 64), STYLE_LFO(45, DRONE_LFO_TRIANGLE, 64), STYLE_LFO(80, DRONE_LFO_SQUARE, 64) },
        .lfo_amount = { [0] = { [DRONE_LFO_TO_SPEED] = { 0, 60 } } },
        .fb = { [DRONE_FB_FROM] = 1, [DRONE_FB_TO] = 0, [DRONE_FB_LEVEL] = 70, [DRONE_FB_TIME] = 120 },
        .fb_amount = { 0, 0, 10 },
        .param = STYLE_FADE,
    }, { { PLAY_TONE, 1, DRONE_VCF_CUTOFF, 40 }, { PLAY_GRIT, STYLE_TO_FB, 0, 57 }, { PLAY_GRIT, 1, DRONE_VCF_RESONANCE, 27 } } },
    [STYLE_TIDE] = { "TIDE", {                  /* a saw and a triangle an octave above, a level that a slow LFO moves: swells */
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_SAW, { 42, 64 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_TRIANGLE, { 54, 70 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCF, DRONE_LADDER, { 80, 10 }, { [DRONE_VCF_CUTOFF] = { 0, 25 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { 64 }, { [DRONE_VCA_LEVEL] = { 100 } } ) },
        .lfo = { STYLE_LFO(28, DRONE_LFO_SINE, 64), STYLE_LFO(20, DRONE_LFO_TRIANGLE, 64) },
        .out_amount = { [DRONE_OUT_SEND] = { 40 } },
        .param = STYLE_FADE,
    }, { { PLAY_TONE, 2, DRONE_VCF_CUTOFF, 40 }, { PLAY_GRIT, 2, DRONE_VCF_RESONANCE, 50 } } },
    [STYLE_PULSE] = { "PULSE", {                /* a square that a square LFO opens and closes: a rhythm */
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_SQUARE, { 42, 64 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCF, DRONE_LADDER, { 75, 60 }, { [DRONE_VCF_CUTOFF] = { 0, 30 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { 64 }, { [DRONE_VCA_LEVEL] = { 100 } } ) },
        .lfo = { STYLE_LFO(96, DRONE_LFO_SQUARE, 64), STYLE_LFO(60, DRONE_LFO_SAW, 64) },
        .param = STYLE_FADE,
    }, { { PLAY_TONE, 1, DRONE_VCF_CUTOFF, 40 }, { PLAY_GRIT, 1, DRONE_VCF_RESONANCE, 60 } } },
    /* a bowed string (the engine's physical model) and a level, nothing else: no filter, no reverb, no feedback, no LFO. Its knobs
     * are the bow's and the string's (see the top): no route, the knobs are the string's values themselves (style_patch) */
    [STYLE_BOW] = { "BOW", {
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_STRING, { 42, 64 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { 127 } ) },
        .param = STYLE_FADE,
    }, { { 0 } } },
    /* RUNGLER, METAL and FORMULA, called RUNG, METAL and FORM: a name has five letters at most, so that the top line has room for it, a space and a
     * frequency of 8 characters ("159.1 HZ"). A voice's own source (drone.h), a ladder a little closed, so that TONE has room up and down and the source's highs are softened, then a level. One slow LFO
     * moves the cutoff a little, so that SPEED has the job it has on FLOOR. Each one's level makes the three about as loud as each other at their start */
    [STYLE_RUNGLER] = { "RUNG", STYLE_SOURCE(DRONE_RUNGLER, 70), { { PLAY_TONE, 1, DRONE_VCF_CUTOFF, 40 }, { PLAY_GRIT, 1, DRONE_VCF_RESONANCE, 60 } } },
    [STYLE_METAL] = { "METAL", STYLE_SOURCE(DRONE_METAL, 127), { { PLAY_TONE, 1, DRONE_VCF_CUTOFF, 40 }, { PLAY_GRIT, 1, DRONE_VCF_RESONANCE, 60 } } },
    [STYLE_FORMULA] = { "FORM", STYLE_SOURCE(DRONE_FORMULA, 90), { { PLAY_TONE, 1, DRONE_VCF_CUTOFF, 40 }, { PLAY_GRIT, 1, DRONE_VCF_RESONANCE, 60 } } },
};

static int32_t style_kept(int32_t value, int32_t top)
{
    return value < 0 ? 0 : value > top ? top : value;
}

/* an oscillator's place in the free scale: its pitch and its fine tuning as one number, 1/128 of a semitone */
static int32_t style_vco_freq(const drone_block_controls_t *vco)
{
    return vco->param[DRONE_VCO_PITCH] * 128 + vco->param[DRONE_VCO_FINE] - 64;
}

/* the frequency in tenths of a hertz: the engine's phase step is 2^32 * 544 / 24000000 a hertz */
static uint32_t style_freq_hz10(uint32_t freq)
{
    return (drone_step_q8((int32_t)freq * 2) + 4867u) / 9735u;
}

/* the STYLE knob's stops: the nine styles that are not BOW, in the list's order (FLOOR .. PULSE, then RUNG, METAL, FORM). A style past the list is the last stop. A BOW has no stop (it is 6, as RUNG's) */
#define STYLE_NSTOPS (STYLE_NSTYLE - 1)
static int32_t style_stop(uint32_t style)
{
    return style_kept(style > STYLE_BOW ? (int32_t)style - 1 : (int32_t)style, STYLE_NSTOPS - 1);
}
static uint32_t style_at_stop(int32_t stop)
{
    int32_t kept = style_kept(stop, STYLE_NSTOPS - 1);
    return (uint32_t)(kept >= STYLE_BOW ? kept + 1 : kept);
}
/* the STYLE knob after `clicks` (a click a stop; it stops at both ends). A BOW stays a BOW: it is OP5's, and no knob turns it */
static uint32_t style_turned(uint32_t style, int32_t clicks)
{
    return style == STYLE_BOW ? (uint32_t)STYLE_BOW : style_at_stop(style_stop(style) + clicks);
}
/* the style a voice may have: OP5, the engine's string voice, BOW only; OP1 to OP4 any but BOW. The rule that every place a style is made or changed keeps */
static int style_allowed(uint32_t voice, uint32_t style)
{
    return voice < DRONE_VOICES && style < STYLE_NSTYLE && (voice == DRONE_STRING_VOICE) == (style == STYLE_BOW);
}
/* the serial port's S command: the style a test may set on a voice. Not OP5 (it is a BOW, and stays one), and not BOW on any other */
static int style_settable(uint32_t voice, uint32_t style)
{
    return voice != DRONE_STRING_VOICE && style_allowed(voice, style);
}
/* the style a voice has now: a STYLE knob on BOW is a BOW (OP5's, with no push: it has no amount onto STYLE); any other is the stop the knob is on and what the bank's LFOs add, in stops, and it
 * stops at the list's ends: BOW is skipped, so a voice that is not OP5 is never a BOW */
static uint32_t style_now(const play_voice_t *play)
{
    return play->knob[PLAY_STYLE] == STYLE_BOW ? (uint32_t)STYLE_BOW : style_at_stop(style_stop(play->knob[PLAY_STYLE]) + play->style_push);
}
/* a style with a source of its own (RUNGLER, METAL, FORMULA): the four SOURCE knobs are its */
static int style_source(uint32_t style)
{
    return style == STYLE_RUNGLER || style == STYLE_METAL || style == STYLE_FORMULA;
}
/* how many choices a knob has, when its 0 .. 127 value is a choice from a list (panel_zone_turned goes one choice a click), else 0: FORMULA's four SOURCE knobs
 * (FORM, A, B, LOOP) are 16 each (formula_zone); RUNGLER's and METAL's are continuous */
static uint32_t style_knob_zones(uint32_t style, uint32_t knob)
{
    return style == STYLE_FORMULA && knob >= PLAY_SOURCE1 && knob <= PLAY_SOURCE4 ? FORMULA_ZONES : 0u;
}
/* what the bank's LFOs add to a voice's STYLE through their amounts, to the nearest stop: at 100, an LFO at its top
 * is the whole list of nine up (eight stops), as a knob that an LFO moves goes its whole range. `out`: each LFO's output, -32767 .. 32767 */
static int32_t style_pushed(const play_voice_t *play, const int16_t out[DRONE_BANK_LFOS])
{
    int32_t bank_now[DRONE_BANK_LFOS];
    uint32_t l;
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        bank_now[l] = out[l];
    return (drone_bank_cabled_q8(bank_now, play->bank_amount[PLAY_BANKED_STYLE], STYLE_NSTOPS - 1) + 128) >> 8;
}

/* the bank moves a knob's value no further than the knob's own ends. The room the knob has left down and up from
 * where it is, in the value's steps, for a value that is `reach` from the style's own at an end of the knob */
static void style_knob_room(drone_voice_controls_t *patch, uint32_t banked, int32_t reach, uint32_t knob_at)
{
    int32_t at = ((int32_t)(knob_at & 127u) - PLAY_KNOB_MIDDLE) * reach / PLAY_KNOB_MIDDLE;
    int32_t bottom = -reach, top = (127 - PLAY_KNOB_MIDDLE) * reach / PLAY_KNOB_MIDDLE;
    patch->bank_low[banked] = (int16_t)((bottom < top ? bottom : top) - at);
    patch->bank_high[banked] = (int16_t)((bottom < top ? top : bottom) - at);
}

/* where a voice's loop macro `n` (PLAY_HOWL_...) is, 0 .. DRONE_MACRO_TOP, for its links: its place over its top, to the nearest (a place past its top is the top) */
static int32_t style_howl_macro_at(const play_voice_t *play, uint32_t n)
{
    uint32_t top = play_howl_macro_top[n], place = play->howl_macro[n] < top ? play->howl_macro[n] : top;
    return (int32_t)((place * 2u * DRONE_MACRO_TOP + top) / (2u * top));
}
/* where a frequency puts a style's FREQ macro: 0 at the lowest, its top at STYLE_MACRO_FREQ_TOP (440 Hz) and above */
static int32_t style_macro_freq(uint32_t freq)
{
    return freq < STYLE_MACRO_FREQ_TOP ? (int32_t)(freq * DRONE_MACRO_TOP / STYLE_MACRO_FREQ_TOP) : DRONE_MACRO_TOP;
}
/* a value of the voice that its knob sets, `value`, as the engine has it on a style whose FREQ adds to it (FLOOR's HP and GAIN: a link of kind ADD or ADD_ON on
 * the controls' byte at `at`, as drone_linked adds it): the screen shows this, the real value (Kevin, D37). On any other style, or any other value, `value` as it is */
static int32_t style_freq_added(uint32_t style, uint32_t freq, size_t at, int32_t value)
{
    const drone_voice_controls_t *patch = &style_list[style < STYLE_NSTYLE ? style : STYLE_FLOOR].patch;
    uint32_t n;
    for (n = 0; style < STYLE_NSTYLE && n < patch->links; n++) {
        const drone_link_t *link = &patch->link[n];
        int32_t sum;
        if (link->macro != DRONE_MACRO_FREQ || link->at != at || (link->kind != DRONE_LINK_ADD && link->kind != DRONE_LINK_ADD_ON)
            || (!value && link->kind == DRONE_LINK_ADD_ON))     /* ADD_ON: a value that is 0 stays 0 */
            continue;
        sum = value + drone_link_value(link, style_macro_freq(freq));
        value = sum < 0 ? 0 : sum > link->top ? link->top : sum;
    }
    return value;
}

/* the knob and the bank's amount that each of a string's values (DRONE_STRING_...) is: PRESS is TONE, POINT is GRIT, and SPEED is
 * SPEED (a BOW has no LFO of its own, so its SPEED moves only the bow's speed), then BOUNCE, RING, BRIGHT, STRUCTURE, TUNE and SYMPA */
static const uint8_t style_string_knob[DRONE_STRING_NCTL] = { PLAY_TONE, PLAY_SPEED, PLAY_GRIT, PLAY_BOUNCE, PLAY_RING, PLAY_BRIGHT, PLAY_STRUCTURE, PLAY_TUNE, PLAY_SYMPA };
static const uint8_t style_string_banked[DRONE_STRING_NCTL] = { PLAY_BANKED_TONE, PLAY_BANKED_SPEED, PLAY_BANKED_GRIT, PLAY_BANKED_BOUNCE, PLAY_BANKED_RING, PLAY_BANKED_BRIGHT,
                                                               PLAY_BANKED_STRUCTURE, PLAY_BANKED_TUNE, PLAY_BANKED_SYMPA };

/* the knob and the bank's amount that each of a BOW's own loop's values (DRONE_LOOP_...) is */
static const uint8_t style_loop_knob[DRONE_LOOP_NCTL] = { PLAY_FEEDBACK, PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE };
static const uint8_t style_loop_banked[DRONE_LOOP_NCTL] = { PLAY_BANKED_FEEDBACK, PLAY_BANKED_COMB, PLAY_BANKED_COMB_FREQ, PLAY_BANKED_CUTOFF, PLAY_BANKED_RESONANCE };

/* the engine's controls for a voice: the patch of the style it has now, at its frequency, moved by its knobs. The
 * style's LFOs go as deep as the style has them. The patch is off. The string's values are the knobs' own, for any
 * style (a patch with no string leaves them be), but SYMPA: it has no knob, so the sympathetic strings are off whatever a voice saved before holds.
 * The loop's five and its SOURCE are the knobs' own on a BOW (a source past the last voice is SELF); on another style the loop is off (FEEDBACK 0, SOURCE SELF: no voice is kept running for a loop that is not there). The source's four are the SOURCE knobs' own on RUNGLER, METAL
 * and FORMULA, 0 on another style. The bank moves each over the knob's whole range and no further */
static void style_patch(const play_voice_t *play, drone_voice_controls_t *patch)
{
    const style_t *style = &style_list[style_now(play)];
    int32_t first = style_vco_freq(&style->patch.block[0]);
    uint32_t s, l, r;
    *patch = style->patch;
    for (l = 0; l < DRONE_BANK_LFOS; l++) {
        patch->bank_amount[DRONE_BANKED_PITCH][l] = play->bank_amount[PLAY_BANKED_FREQ][l];
        patch->bank_amount[DRONE_BANKED_LFO_SPEED][l] = play->bank_amount[PLAY_BANKED_SPEED][l];
        patch->bank_amount[DRONE_BANKED_LEVEL][l] = play->bank_amount[PLAY_BANKED_GAIN][l];
        patch->bank_amount[DRONE_BANKED_BAND_LOW][l] = play->bank_amount[PLAY_BANKED_HP][l];
        patch->bank_amount[DRONE_BANKED_BAND_SHIFT][l] = play->bank_amount[PLAY_BANKED_POS][l];
        patch->bank_amount[DRONE_BANKED_BAND_HIGH][l] = play->bank_amount[PLAY_BANKED_LP][l];
    }
    for (s = 0; s < DRONE_SLOTS; s++)
        if (patch->block[s].type == DRONE_BLOCK_VCO) {
            int32_t freq = style_kept((play->freq > PLAY_FREQ_TOP ? (int32_t)PLAY_FREQ_TOP : (int32_t)play->freq)
                                      + style_vco_freq(&patch->block[s]) - first + 64, 127 * 128 + 127);
            patch->block[s].param[DRONE_VCO_PITCH] = (uint8_t)(freq / 128);
            patch->block[s].param[DRONE_VCO_FINE] = (uint8_t)(freq % 128);
        }
    for (r = 0; r < STYLE_ROUTES; r++) {
        const style_route_t *route = &style->route[r];
        int32_t moved = ((int32_t)(play->knob[route->knob % PLAY_NKNOB] & 127) - PLAY_KNOB_MIDDLE) * route->reach / PLAY_KNOB_MIDDLE;
        uint8_t *value = route->block == STYLE_TO_FB ? &patch->fb[DRONE_FB_LEVEL]
                       : &patch->block[route->block % DRONE_SLOTS].param[route->param % DRONE_BLOCK_NPARAM];
        uint32_t knob = route->knob % PLAY_NKNOB;
        /* the bank: as the knob going its whole range (127 steps) each way, and no further than the knob's ends */
        const int8_t *banked = knob == PLAY_TONE ? play->bank_amount[PLAY_BANKED_TONE] : knob == PLAY_GRIT ? play->bank_amount[PLAY_BANKED_GRIT] : 0;
        *value = (uint8_t)style_kept(*value + moved, 127);
        patch->bank_route[r] = (drone_bank_route_t){ .block = route->block, .param = route->param,
                                                     .reach = (int16_t)(banked ? route->reach * 127 / PLAY_KNOB_MIDDLE : 0) };
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            patch->bank_amount[DRONE_BANKED_ROUTE + r][l] = banked ? banked[l] : 0;
        style_knob_room(patch, DRONE_BANKED_ROUTE + r, route->reach, play->knob[knob]);
    }
    for (r = 0; r < DRONE_STRING_NCTL; r++) {
        if (r == DRONE_STRING_SYMPA)            /* the style's: 0, no amount */
            continue;
        patch->string[r] = play->knob[style_string_knob[r]] & 127u;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            patch->bank_amount[DRONE_BANKED_STRING + r][l] = play->bank_amount[style_string_banked[r]][l];
        style_knob_room(patch, DRONE_BANKED_STRING + r, PLAY_KNOB_MIDDLE, play->knob[style_string_knob[r]]);
    }
    if (style_now(play) == STYLE_BOW && play->bow_source <= DRONE_VOICES)
        patch->loop_source = play->bow_source;
    for (r = 0; r < DRONE_LOOP_NCTL && style_now(play) == STYLE_BOW; r++) {     /* another style's: all 0, no amount */
        patch->loop[r] = play->knob[style_loop_knob[r]] & 127u;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            patch->bank_amount[DRONE_BANKED_LOOP + r][l] = play->bank_amount[style_loop_banked[r]][l];
        style_knob_room(patch, DRONE_BANKED_LOOP + r, PLAY_KNOB_MIDDLE, play->knob[style_loop_knob[r]]);
    }
    for (r = 0; r < DRONE_SOURCE_NCTL && style_source(style_now(play)); r++) {     /* another style's: all 0, no amount */
        patch->source[r] = play->knob[PLAY_SOURCE1 + r] & 127u;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            patch->bank_amount[DRONE_BANKED_SOURCE + r][l] = play->bank_amount[PLAY_BANKED_SOURCE1 + r][l];
        style_knob_room(patch, DRONE_BANKED_SOURCE + r, PLAY_KNOB_MIDDLE, play->knob[PLAY_SOURCE1 + r]);
    }
    if (patch->links) {                         /* its knobs are macros: the engine moves the values (drone_linked), with the bank's amounts onto MOV and GRIT in the places of the routes */
        patch->macro[DRONE_MACRO_FREQ] = (uint16_t)style_macro_freq(play->freq);
        patch->macro[DRONE_MACRO_MOV] = (uint16_t)((play->knob[PLAY_SPEED] & 127u) * 256u);
        patch->macro[DRONE_MACRO_GRIT] = (uint16_t)((play->knob[PLAY_GRIT] & 127u) * 256u);
        patch->macro[DRONE_MACRO_LOOP_GRIT] = (uint16_t)style_howl_macro_at(play, PLAY_HOWL_GRIT);
        for (l = 0; l < DRONE_BANK_LFOS; l++) {
            patch->bank_amount[DRONE_BANKED_ROUTE + DRONE_MACRO_MOV - 1][l] = play->bank_amount[PLAY_BANKED_SPEED][l];
            patch->bank_amount[DRONE_BANKED_ROUTE + DRONE_MACRO_GRIT - 1][l] = play->bank_amount[PLAY_BANKED_GRIT][l];
            patch->bank_amount[DRONE_BANKED_LFO_SPEED][l] = 0;
        }
    }
    style_knob_room(patch, DRONE_BANKED_LFO_SPEED, PLAY_SPEED_REACH, play->knob[PLAY_SPEED]);
    for (l = 0; l < DRONE_LFOS && !patch->links; l++)
        patch->lfo[l][DRONE_LFO_SPEED] = (uint8_t)style_kept(patch->lfo[l][DRONE_LFO_SPEED] + ((int32_t)(play->knob[PLAY_SPEED] & 127) - PLAY_KNOB_MIDDLE)
                                                             * PLAY_SPEED_REACH / PLAY_KNOB_MIDDLE, 127);
    patch->band_low = play->knob[PLAY_HP] & 127u;
    patch->band_shift = (int8_t)((int32_t)(play->knob[PLAY_POS] & 127u) - PLAY_KNOB_MIDDLE);
    patch->band_high_less = 127u - (play->knob[PLAY_LP] & 127u);
    for (s = 0; s < DRONE_DISRUPTORS; s++) {
        patch->dis[s] = play->dis[s] & 127u;
        patch->dis_to[s] = play->dis_to[s] < DRONE_NTO ? play->dis_to[s] : DRONE_TO_SOUND;
    }
    for (s = 0; s < DRONE_HOWL_NPARAM; s++)     /* the voice's, on any style */
        patch->howl[s] = play->howl[s] > drone_howl_spec[s].top ? drone_howl_spec[s].top : play->howl[s];
    patch->howl_fine = (uint8_t)(play_howl_pitch(play) % 128u);     /* with the pitch at its top, 0 */
    for (s = 0; s < sizeof style_floor_howl_links / sizeof style_floor_howl_links[0] && style_macros(style_now(play)); s++)  /* a FLOOR's: its loop macros' */
        drone_link_apply(patch, &style_floor_howl_links[s], style_howl_macro_at(play, style_floor_howl_links[s].macro));
    patch->vca_less = (uint8_t)(DRONE_VCA_TOP - play_vca(play));      /* the voice's, on any style */
    for (s = 0; s < DRONE_BANK_LFOS; s++)
        patch->vca_bank[s] = play->vca_bank[s];
    for (s = 0; s < DRONE_ENVS; s++)
        patch->vca_env[s] = play->vca_env[s];
    patch->on = 0;
}

/* EDIT, RANDOM VOICE: a voice at random. Its TONE, STYLE (one of the nine that are not BOW), GRIT and SPEED each get any value of the knob, and the
 * bank's amounts onto each of the four are made again: none, one or two LFOs, each with any amount (play_random_lfo). OP5, the BOW, keeps its STYLE, with no amount onto it.
 * What makes the voice's pitch and loudness stays: its frequency, its SOURCE, its band, its
 * disruptors, its howl, and the amounts onto its FREQ, GAIN and band. The bank's LFOs are not a voice's: they stay too.
 * `seed`: the random numbers', kept between calls */
#define PLAY_RANDOM_LFOS 2u
static uint32_t play_random(uint32_t *seed, uint32_t below)     /* 0 .. below - 1; below: 65536 at most */
{
    *seed = *seed * 1664525u + 1013904223u;
    return ((*seed >> 16) * below) >> 16;
}
/* the four values random makes: a knob, and what the bank moves of it */
static const uint8_t play_random_value[][2] = { { PLAY_TONE, PLAY_BANKED_TONE }, { PLAY_STYLE, PLAY_BANKED_STYLE }, { PLAY_GRIT, PLAY_BANKED_GRIT },
                                                { PLAY_SPEED, PLAY_BANKED_SPEED } };
static void play_random_amount(play_voice_t *play, uint32_t *seed, uint32_t r)    /* the bank's amounts onto the random value r */
{
    int8_t *amount = play->bank_amount[play_random_value[r][1]];
    uint32_t l;
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        amount[l] = 0;
    if (play_random_value[r][0] == PLAY_STYLE && play->knob[PLAY_STYLE] == STYLE_BOW)      /* a BOW (OP5) keeps its STYLE: no amount onto it */
        return;
    for (l = play_random(seed, PLAY_RANDOM_LFOS + 1u); l; l--)
        amount[play_random(seed, DRONE_BANK_LFOS)] = (int8_t)((int32_t)play_random(seed, 201u) - 100);
}
/* a BOW (OP5) keeps BOW and draws the other three: PRESS, SPEED and POINT (TONE, SPEED, GRIT); any other voice draws its STYLE among the nine that are not BOW */
static void play_randomize(play_voice_t *play, uint32_t *seed)
{
    uint32_t r;
    for (r = 0; r < sizeof play_random_value / sizeof play_random_value[0]; r++) {
        uint32_t knob = play_random_value[r][0];
        if (knob == PLAY_STYLE && play->knob[PLAY_STYLE] == STYLE_BOW) {
            play_random_amount(play, seed, r);      /* none: it puts right an amount that a record broke the rule with */
            continue;
        }
        play->knob[knob] = (uint8_t)(knob == PLAY_STYLE ? style_at_stop((int32_t)play_random(seed, STYLE_NSTOPS)) : play_random(seed, play_knob_spec[knob].top + 1u));
        play_random_amount(play, seed, r);
    }
}
/* EDIT, RANDOM LFO: only the bank's amounts onto those four values are made again, as play_randomize does (a BOW's none onto its STYLE); the knobs stay */
static void play_random_lfo(play_voice_t *play, uint32_t *seed)
{
    uint32_t r;
    for (r = 0; r < sizeof play_random_value / sizeof play_random_value[0]; r++)
        play_random_amount(play, seed, r);
}
/* EDIT, RESET LFO: every amount of the bank onto the voice goes to 0 (the FREQ's, GAIN's, band's and VCA's too), and
 * the push the bank gave its STYLE. The envelopes' amounts onto the VCA stay: they are not the bank's */
static void play_reset_lfo(play_voice_t *play)
{
    uint32_t k, l;
    for (k = 0; k < PLAY_NBANKED; k++)
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            play->bank_amount[k][l] = 0;
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        play->vca_bank[l] = 0;
    play->style_push = 0;
}
/* EDIT, SET VOICE: the knobs at their power-on values, the STYLE as it is. Its frequency, its SOURCE, its
 * disruptors, its howl and its bank amounts stay */
static void play_set_voice(play_voice_t *play)
{
    uint32_t k;
    for (k = 0; k < PLAY_NKNOB; k++)
        if (k != PLAY_STYLE)
            play->knob[k] = play_knob_start(style_now(play), k);
}

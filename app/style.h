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
 * A designed style (design.h; today FLOOR, REED and GLASS, Kevin's) has the knobs Kevin made in Macro Craft, his voice designer, and no others: on its play page only the keys and knobs of his design, and the
 * VCA on white key 10 (Kevin's D5, 2026-12-07: "Keep key 7 (VCA) on every voice until Macro Craft has a VCA"; the VCA is on white key 10 since the three fixed keys of 2026-12-08). Its sound is what Macro Craft plays: the values the page does not show are at their
 * start (style_heard: its knobs, its band, its howl, the LFO amounts onto them), the voice's own stay as they are for another style, and the design moves the controls after the mixer
 * (play_voice_patch: design_apply with the voice's `design_place`). Its knobs take the bank's LFOs and the envelopes, three cables a knob (knob.h, `design_mod`; Kevin, 2026-12-17): for a
 * voice with a cable in use the engine moves the knobs and applies again the values they reach each call (play_voice_controls, drone.h's drone_knobs_run). Every other knob takes them the same
 * way, three cables a knob (`banked_mod`, `vca_mod`: step 2 of his plan, the same day).
 * A style that has no design is played as before (Kevin, 2026-12-07: "don't change other not yet crafted").
 * A style says what TONE and GRIT move in its patch (its routes). A knob at 64 leaves the patch as the style has it.
 * REED (made again on 2026-12-13, two oscillators since 2026-12-14) is a phase distortion oscillator (drone.h: PD RESO, Kevin 2026-12-15: "this voice is only reso") and a second VCO that is not heard and moves it at audio
 * rate (DRONE_MOD: its phase, its frequency, its PD amount, by three depths that are the voice's `source` places, Macro Craft's to set): its TONE moves the PD oscillator's amount,
 * the resonance's place from near the note to high above it, and its GRIT and SPEED (it has no LFO) move nothing yet: Kevin crafts them in Macro Craft, where it also has a noise
 * with its sample rate, up to 10 kHz, onto the frequency of the second oscillator (`noise_to`, `noise_own`), off until a design moves it, and a switch that reads the PD RESO wave
 * backward (`pd_back`, Kevin 2026-12-16), forward until a design moves it, and a switch that syncs the second oscillator to the first by a soft pull (`mod_sync`, the same
 * day; drone.h's drone_pd_sync; the second is then on the nearest of 11 simple ratios of the first's frequency, always locked; or a hard sync, the second at its own pitch and started again with each cycle of the first), off until a design moves it.
 * The bank's LFOs and the envelopes (drone.h) move a voice through cables of its own, three on each value that a knob of the play page
 * holds (knob.h: any mix of the two): its FREQ (an octave each way), TONE, GRIT and SPEED (as if the knob went its whole range each way),
 * GAIN (its level, the mixer's), and the band's HP, POSITION and LP (their whole range each way), and a BOW's BOUNCE, RING, BRIGHT, STRUCTURE and its loop's five,
 * and the four SOURCE knobs of RUNGLER, METAL and FORMULA. They move its STYLE too (the whole list each way),
 * but not in the engine: a style is a whole patch, so the main loop gives the engine the patch of the style the
 * voice has now (style_pushed, style_now). OP5, the BOW, has no amount onto its STYLE.
 * Each style of OP1 to OP4 keeps its own values (style_memory_t, play_style_set): when the STYLE knob leaves a style, the voice's knobs, its GAIN and the LFO amounts onto them stay in that
 * style's memory, and the ones of the style it comes to come back, so that a player who goes back finds the style as it was. Its FREQ, the amounts onto FREQ (the pitch) and onto STYLE,
 * its SOURCE, its disruptors, its HOWL (a feedback effect after its GAIN, drone.h: seven values of its own, `howl`), its feedback cable's knobs (`fb_time` ..) and its designed knobs (`design_place`) are the voice's, whatever the style (a REED and a GLASS have no HOWL: the voice keeps its values, not heard, style_has_howl; the cable's five are heard on GLASS alone, style_has_fb_knobs). An LFO that pushes the style does not: the voice plays the pushed style with the values in hand.
 * style_patch() makes the engine's controls for a voice from its style, its frequency and its knobs. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "drone.h"
#include "mixer.h"                      /* a voice's GAIN, which each style keeps (play_style_set), is its channel's level */
#include "design_table.h"               /* the designed styles: Kevin's designs, made from Macro Craft's export */

enum { STYLE_FLOOR, STYLE_REED, STYLE_GLASS, STYLE_GROWL, STYLE_TIDE, STYLE_PULSE, STYLE_BOW, STYLE_RUNGLER, STYLE_METAL, STYLE_FORMULA, STYLE_NSTYLE };
_Static_assert(DESIGN_STYLES == STYLE_NSTYLE, "a place in the designs for each style");
/* a style's design (design.h), or 0: it has none, and is played as before */
static const design_t *style_design(uint32_t style)
{
    return style < STYLE_NSTYLE ? design_of_style[style] : 0;
}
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

typedef struct {
    uint8_t bow_source;                 /* a BOW's SOURCE: what its loop takes, DRONE_LOOP_SELF or a voice, 1 .. DRONE_VOICES (OP1 .. OP5) */
    int8_t style_push;                  /* what the bank's LFOs add to its STYLE knob now, in styles (style_pushed) */
    uint16_t freq;
    uint8_t knob[PLAY_NKNOB];           /* PLAY_STYLE: the style it is set on, STYLE_... */
    uint8_t dis[DRONE_DISRUPTORS];      /* how much of each disruptor it takes */
    uint8_t dis_to[DRONE_DISRUPTORS];   /* DRONE_TO_...: where it takes it */
    knob_mod_t banked_mod[PLAY_NBANKED][KNOB_MODS];     /* the cables onto each (knob.h: a bank LFO or an envelope, three at most); none: { 0, 0 } */
    uint8_t howl[DRONE_HOWL_NPARAM];    /* its HOWL (drone.h: DRONE_HOWL_...), whatever the style; no LFO moves them. Last: the saved record has them apart (store.h) */
    uint8_t howl_fine;                  /* its howl's PITCH above the whole semitones of `howl`, 1/128 semitone (0 .. 127; 0 at PITCH's top): the saved record has it apart too, after the howls */
    uint8_t vca_less;                   /* its VCA's level (drone.h: after its HOWL), 0 .. DRONE_VCA_TOP %, as DRONE_VCA_TOP less it: 0 is 100 %, as at a start (play_vca), whatever
                                         * the style. The saved record has it apart too */
    knob_mod_t vca_mod[KNOB_MODS];      /* the cables onto it, a bank LFO or an envelope, three at most: the voice's, not a style's (no PLAY_BANKED_ place) */
    uint8_t design_place[DESIGN_SLOTS]; /* where each designed knob is (design.h: a slot, key * 4 + knob), 0 .. 127, 0 at a start; heard on a designed style alone, whatever the style.
                                         * The saved record has them apart too, at the values' end */
    knob_mod_t design_mod[DESIGN_SLOTS][KNOB_MODS];     /* each designed knob's three cables (knob.h: an LFO of the bank or an envelope, by an amount), none at a start; the voice's, as its
                                                         * places, and heard where they are: on a designed style's knob that is not its FREQ. The saved record has them after the places */
    /* its feedback cable's knobs (Kevin, 2026-12-21: "keep add a phase adjuster to the loop, so i can fine tune it. and the filter and the polarity"; drone.h's DRONE_FB_KNOB_...): the voice's,
     * whatever the style, as its howl and its VCA, heard on GLASS alone (style_fb_knobs). The saved record has them at the values' end */
    uint16_t fb_time;                   /* TIME, 1/16 frame over the cable's first 16 frames, 0 .. DRONE_FB_TIME_TOP: its whole frames are fb_time / 16 (0 .. 255) */
    uint8_t fb_cutoff;                  /* CUTOFF of the filter on what comes back, 0 .. 127, the filters' law; heard with a FILTER alone */
    uint8_t fb_resonance;               /* its RESONANCE, 0 .. 127 */
    uint8_t fb_polarity;                /* POLARITY: 0 +, 1 - INVERTED */
    knob_mod_t fb_mod[DRONE_FB_NKNOB][KNOB_MODS];       /* the cables onto each (DRONE_FB_KNOB_...): the voice's, not a style's (no PLAY_BANKED_ place), none at a start */
    uint8_t fb_filter;                  /* FILTER (after Macro Craft's Draft 49, Kevin: "let me set the feedback filter form wasp, to latter"): DRONE_FB_FILTER_OFF, or DRONE_FB_FILTER_OF(DRONE_LADDER ..) */
} play_voice_t;
#define PLAY_FB_TIME_START (16u * DRONE_FB_FINE)        /* TIME at a start: 16 whole frames over the first 16, GLASS's own 0.7 ms */
/* the cable's TIME held to its top (a record not ours), and the starts of its knobs: TIME 256, FILTER OFF, CUTOFF 100 (2 kHz), RESONANCE 0, POLARITY + */
static uint32_t play_fb_time(const play_voice_t *play)
{
    return play->fb_time > DRONE_FB_TIME_TOP ? DRONE_FB_TIME_TOP : play->fb_time;
}
static void play_fb_start(play_voice_t *play)
{
    uint32_t k, n;
    play->fb_time = (uint16_t)PLAY_FB_TIME_START;
    play->fb_cutoff = (uint8_t)drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].start;
    play->fb_resonance = (uint8_t)drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE].start;
    play->fb_polarity = (uint8_t)drone_fb_knob_spec[DRONE_FB_KNOB_POLARITY].start;
    play->fb_filter = (uint8_t)drone_fb_knob_spec[DRONE_FB_KNOB_FILTER].start;
    for (k = 0; k < DRONE_FB_NKNOB; k++)
        for (n = 0; n < KNOB_MODS; n++)
            play->fb_mod[k][n] = (knob_mod_t){ 0, 0 };
}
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
/* voice `v` as the instrument starts it with nothing saved (and as a record of fewer voices gives the ones it did not have): its own style (the v-th, FLOOR to GROWL; OP5 the BOW), its own
 * frequency, its knobs at their start, its SOURCE SELF, no disruptor, no LFO on it, its howl at its start (MIX 0: none), its VCA at 100 % with no amount onto it, its feedback cable's knobs at
 * their start with no cable */
static void play_voice_start(play_voice_t *play, uint32_t v)
{
    uint32_t k;
    *play = (play_voice_t){ .freq = play_freq_at_start[v % DRONE_VOICES] };
    play->knob[PLAY_STYLE] = (uint8_t)(v == DRONE_STRING_VOICE ? STYLE_BOW : v % STYLE_NSTYLE);
    for (k = 0; k < PLAY_NKNOB; k++)
        if (k != PLAY_STYLE)
            play->knob[k] = (uint8_t)play_knob_spec[k].start;
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        play->howl[k] = drone_howl_spec[k].start;
    play_fb_start(play);
}

/* what a style of a voice keeps while the voice has another: its knobs, its GAIN and the cables onto them. Each is kept as its difference from the style's start (a knob XOR
 * its start (play_knob_spec; until layout 26 a FLOOR's SPEED and GRIT started at 0: store_floor_memories_from_25), the GAIN XOR the level's start, a cable as it is: none is { 0, 0 }), so that a style never left is all zeros, and the save packs it into almost nothing (store.h).
 * The STYLE knob's place says that the style was left once and has its values here (STYLE_MEMORY_KEPT); 0: it has none, and a turn to it keeps the values in hand */
#define STYLE_MEMORY_KEPT 1u
typedef struct {
    uint8_t knob[PLAY_NKNOB];           /* PLAY_STYLE's place: STYLE_MEMORY_KEPT, or 0 */
    uint8_t gain;
    knob_mod_t banked_mod[PLAY_NBANKED][KNOB_MODS];     /* PLAY_BANKED_FREQ's and PLAY_BANKED_STYLE's cables: none, they are the voice's */
} style_memory_t;
static int style_memory_row(uint32_t banked)    /* cables that the style keeps: not the pitch's (it is the voice's FREQ), not the STYLE's */
{
    return banked != PLAY_BANKED_FREQ && banked != PLAY_BANKED_STYLE;
}
/* the voice's values into the memory of the style its knob is on (`memory`: the voice's, a style each; 0: OP5, which has none). Its knob's, not the one an LFO pushes it to: the
 * values the player set are that style's */
static void style_memory_keep(const play_voice_t *play, uint32_t gain, style_memory_t *memory)
{
    uint32_t style = play->knob[PLAY_STYLE], k, n;
    style_memory_t *kept;
    if (!memory || style >= STYLE_NSTYLE)
        return;
    kept = &memory[style];
    for (k = 0; k < PLAY_NKNOB; k++)
        kept->knob[k] = (uint8_t)(k == PLAY_STYLE ? STYLE_MEMORY_KEPT : play->knob[k] ^ play_knob_spec[k].start);
    kept->gain = (uint8_t)(gain ^ mixer_spec[MIXER_LEVEL].start);
    for (k = 0; k < PLAY_NBANKED; k++)
        for (n = 0; n < KNOB_MODS; n++)
            kept->banked_mod[k][n] = style_memory_row(k) ? play->banked_mod[k][n] : (knob_mod_t){ 0, 0 };
}
/* the STYLE knob set on `style`, as the play page's ALGORITHM and the serial port's S set it: the values of the style it leaves go into its memory, and the ones of `style` come back
 * (a style never left: the values in hand stay, so that its first turn sounds as a turn did before, with no jump of the level: Kevin, D42), the GAIN within the fader. The memory of the style it comes to is then emptied: its values are the voice's now, and the save
 * is smaller. The same style, a style that does not exist, or OP5 (`memory` 0): only the knob, as before */
static void play_style_set(play_voice_t *play, uint8_t *gain, style_memory_t *memory, uint32_t style)
{
    style_memory_t *back;
    uint32_t k, n;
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
            play->knob[k] = (uint8_t)(back->knob[k] ^ play_knob_spec[k].start);
    *gain = (uint8_t)mixer_fader_held(back->gain ^ mixer_spec[MIXER_LEVEL].start);
    for (k = 0; k < PLAY_NBANKED; k++)
        for (n = 0; n < KNOB_MODS && style_memory_row(k); n++)
            play->banked_mod[k][n] = back->banked_mod[k][n];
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
static const style_t style_list[STYLE_NSTYLE] = {
    [STYLE_FLOOR] = { "FLOOR", {                /* two saws a little apart, slow: a deep, wide drone */
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_SAW, { 42, 64 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_SAW, { 42, 72 }, { [DRONE_VCO_PITCH] = { 0, 4 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCF, DRONE_LADDER, { 70, 20 }, { [DRONE_VCF_CUTOFF] = { 30 } } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCA, 0, { 80 } ) },
        .lfo = { STYLE_LFO(30, DRONE_LFO_SINE, 64), STYLE_LFO(22, DRONE_LFO_TRIANGLE, 64) },
        .param = STYLE_FADE,
    }, { { 0 } } },                             /* no route: its knobs are its design's (style_design) */
    /* REED made again from nothing (Kevin, 2026-12-13: "Will redo REED voice from scratch. I want to play with phase distorsion"), then two oscillators and nothing else
     * (2026-12-14: "just vco and phase distorsion control, vco apply to phase, freq, distorsion", then his D2: "A second VCO, at audio rate, no LFO"): a PD SAW, since
     * 2026-12-15 a PD RESO ("this voice is only reso"; drone.h's phase distortion: a sine 8.6 times the note, faded over each cycle), and a modulator after it that is not heard (DRONE_MOD), 3 cents above it (in its pitch's fine part, 68: it has no detune of its own, Kevin 2026-12-16: "remove vco detune, not useful"), which moves its PD amount (`source`: the depths, DRONE_MOD_...), so
     * that the sound breathes slowly with no LFO. No VCA, no filter, no feedback, no LFO. TONE moves the PD amount (the sine 2.7 to 14 times the note); GRIT and SPEED move nothing on REED
     * (it has no LFO) until Kevin crafts them */
    [STYLE_REED] = { "REED", {
        .block = { STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_PD_RESO, { 42, 64, 64 } ),
                   STYLE_BLOCK(DRONE_BLOCK_VCO, DRONE_MOD, { 42, 68 } ) },
        .source = { [DRONE_MOD_PHASE] = 0, [DRONE_MOD_FREQ] = 0, [DRONE_MOD_PD] = 40 },
        .param = STYLE_FADE,
    }, { { 0 } } },                             /* no route since 2026-12-16: its knobs are its design's (style_design; Kevin: "REED is pretty much crafted already", tools/designs/reed.json) */
    /* GLASS's knobs are its design's since 2026-12-21 (style_design; tools/designs/glass.json): a designed voice hears TONE and GRIT at their middle and with no cable (style_heard), so its
     * routes move nothing there; they stay for a GLASS with no design, the code its raw layers (its cable's five on white keys 3 and 4) and the tests' 6aa3319 pins play */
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
/* a style whose voice has its HOWL, the feedback loop (drone.h): every one but REED (Kevin, 2026-12-15: "remove the feedback loop on the reed voice"), two oscillators and nothing else, and GLASS
 * (Kevin, 2026-12-21: "remove the howl loop", his D2: "GLASS alone"), whose own feedback cable has five knobs instead (style_has_fb_knobs) */
static int style_has_howl(uint32_t style)
{
    return style != STYLE_REED && style != STYLE_GLASS;
}
/* a style whose feedback cable's TIME, FILTER, CUTOFF, RESONANCE and POLARITY are the voice's five (play_voice_t's fb_time ..): GLASS alone, the one style whose cable rings on its own (Kevin, 2026-12-21) */
static int style_has_fb_knobs(uint32_t style)
{
    return style == STYLE_GLASS;
}
/* the top of a style's own noise's RATE, and where it starts: every frame, but a REED's 10 kHz (Kevin, 2026-12-15: "max rate 10k") */
#define STYLE_REED_RATE_TOP 110u
static uint32_t style_noise_rate_top(uint32_t style)
{
    return style == STYLE_REED ? STYLE_REED_RATE_TOP : drone_dis_spec[DRONE_DIS_NOISE][DRONE_NOISE_RATE].top;
}
/* how many choices a knob has, when its 0 .. 127 value is a choice from a list (panel_zone_turned goes one choice a click), else 0: FORMULA's four SOURCE knobs
 * (FORM, A, B, LOOP) are 16 each (formula_zone); RUNGLER's and METAL's are continuous */
static uint32_t style_knob_zones(uint32_t style, uint32_t knob)
{
    return style == STYLE_FORMULA && knob >= PLAY_SOURCE1 && knob <= PLAY_SOURCE4 ? FORMULA_ZONES : 0u;
}
/* what the cables onto a voice's STYLE add, to the nearest stop: at 100, an LFO at its top is the whole list of nine up (eight stops), as a knob that an LFO moves goes its whole range;
 * an envelope at its top the same, one way. `now`: the sources' outputs by a cable's `from` (knob.h's knob_cabled_q8), as the main loop has them from the engine's pictures */
static int32_t style_pushed(const play_voice_t *play, const int32_t *now)
{
    return (knob_cabled_q8(play->banked_mod[PLAY_BANKED_STYLE], now, STYLE_NSTOPS - 1) + 128) >> 8;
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

/* a knob's cables onto a value of the engine's controls: `from` its three as they are, or none (0) */
static void style_cables(knob_mod_t to[KNOB_MODS], const knob_mod_t *from)
{
    uint32_t n;
    for (n = 0; n < KNOB_MODS; n++)
        to[n] = from ? from[n] : (knob_mod_t){ 0, 0 };
}

/* the knob and the bank's amount that each of a string's values (DRONE_STRING_...) is: PRESS is TONE, POINT is GRIT, and SPEED is
 * SPEED (a BOW has no LFO of its own, so its SPEED moves only the bow's speed), then BOUNCE, RING, BRIGHT, STRUCTURE, TUNE and SYMPA */
static const uint8_t style_string_knob[DRONE_STRING_NCTL] = { PLAY_TONE, PLAY_SPEED, PLAY_GRIT, PLAY_BOUNCE, PLAY_RING, PLAY_BRIGHT, PLAY_STRUCTURE, PLAY_TUNE, PLAY_SYMPA };
static const uint8_t style_string_banked[DRONE_STRING_NCTL] = { PLAY_BANKED_TONE, PLAY_BANKED_SPEED, PLAY_BANKED_GRIT, PLAY_BANKED_BOUNCE, PLAY_BANKED_RING, PLAY_BANKED_BRIGHT,
                                                               PLAY_BANKED_STRUCTURE, PLAY_BANKED_TUNE, PLAY_BANKED_SYMPA };

/* the knob and the bank's amount that each of a BOW's own loop's values (DRONE_LOOP_...) is */
static const uint8_t style_loop_knob[DRONE_LOOP_NCTL] = { PLAY_FEEDBACK, PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE };
static const uint8_t style_loop_banked[DRONE_LOOP_NCTL] = { PLAY_BANKED_FEEDBACK, PLAY_BANKED_COMB, PLAY_BANKED_COMB_FREQ, PLAY_BANKED_CUTOFF, PLAY_BANKED_RESONANCE };

/* the voice's feedback cable's knobs into the patch, on a style that has them (style_has_fb_knobs): TIME in the place of the style's own time, as its whole frames and its fine part, FILTER,
 * CUTOFF, RESONANCE and POLARITY, each held to its top, and their cables, their whole range each way (drone.h's drone_fb_values). Another style's patch has its own time and none of them */
static void style_fb_knobs(const play_voice_t *play, drone_voice_controls_t *patch)
{
    uint32_t time = play_fb_time(play), k;
    patch->fb[DRONE_FB_TIME] = (uint8_t)(time / DRONE_FB_FINE);
    patch->fb_fine = (uint8_t)(time % DRONE_FB_FINE);
    patch->fb_filter = (uint8_t)(play->fb_filter < drone_fb_knob_spec[DRONE_FB_KNOB_FILTER].top ? play->fb_filter : drone_fb_knob_spec[DRONE_FB_KNOB_FILTER].top);
    patch->fb_cutoff = (uint8_t)(play->fb_cutoff < 127u ? play->fb_cutoff : 127u);
    patch->fb_resonance = (uint8_t)(play->fb_resonance < 127u ? play->fb_resonance : 127u);
    patch->fb_invert = (uint8_t)(play->fb_polarity != 0);
    for (k = 0; k < DRONE_FB_NKNOB; k++)
        style_cables(patch->banked_mod[DRONE_BANKED_FB + k], play->fb_mod[k]);
}

/* what a voice of a designed style is heard with (Kevin, 2026-12-07: "if not done in craft, it's not showing in the fm1 app"): Macro Craft plays its design on the style's own patch, so what the
 * play page does not show is at its start: its knobs (its STYLE as it is), its howl at its start (MIX 0: its loop is its design's alone, as Macro Craft plays it: Kevin's D16, 2026-12-08), its feedback
 * cable's five (a GLASS's), and no cable onto them. Its FREQ, the amounts onto its FREQ and its STYLE (PRESETS and ALGORITHM still hold them), its disruptors, and the three fixed keys of every voice (Kevin, 2026-12-08: "100%
 * the same across all voices"), its GAIN's amounts (the GAIN is the mixer's), its band (HP, POSITION, LP) with the amounts onto it and its VCA, are the voice's: the design's GAIN, LOW and HIGH
 * move from the player's own. The voice itself is not changed: another style finds its values */
static int style_heard_kept(uint32_t knob)     /* a knob of the band: the voice's own on a designed style */
{
    return knob == PLAY_STYLE || knob == PLAY_HP || knob == PLAY_POS || knob == PLAY_LP;
}
static void style_heard(const play_voice_t *play, play_voice_t *heard)
{
    uint32_t k, n;
    *heard = *play;
    for (k = 0; k < PLAY_NKNOB; k++)
        if (!style_heard_kept(k))
            heard->knob[k] = (uint8_t)play_knob_spec[k].start;
    for (k = 0; k < PLAY_NBANKED; k++)
        for (n = 0; n < KNOB_MODS && k != PLAY_BANKED_FREQ && k != PLAY_BANKED_STYLE && k != PLAY_BANKED_GAIN && !(k >= PLAY_BANKED_HP && k <= PLAY_BANKED_LP); n++)
            heard->banked_mod[k][n] = (knob_mod_t){ 0, 0 };
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        heard->howl[k] = drone_howl_spec[k].start;
    heard->howl_fine = 0;
    play_fb_start(heard);                       /* the feedback cable's knobs (GLASS's): at their start, no cable; the design moves the cable after */
}

/* the engine's controls for a voice: the patch of the style it has now, at its frequency, moved by its knobs. The
 * style's LFOs go as deep as the style has them. The patch is off. The string's values are the knobs' own, for any
 * style (a patch with no string leaves them be), but SYMPA: it has no knob, so the sympathetic strings are off whatever a voice saved before holds.
 * The loop's five and its SOURCE are the knobs' own on a BOW (a source past the last voice is SELF); on another style the loop is off (FEEDBACK 0, SOURCE SELF: no voice is kept running for a loop that is not there). The source's four are the SOURCE knobs' own on RUNGLER, METAL
 * and FORMULA, 0 on another style. The bank moves each over the knob's whole range and no further.
 * `design`: the style's (style_design), or 0: on a designed style the voice is heard as style_heard has it, and its design's moves come after the mixer (main.c's play_apply) */
static void style_patch_with(const play_voice_t *voice, const design_t *design, drone_voice_controls_t *patch)
{
    play_voice_t heard;
    const play_voice_t *play = design ? (style_heard(voice, &heard), &heard) : voice;
    const style_t *style = &style_list[style_now(play)];
    int32_t first = style_vco_freq(&style->patch.block[0]);
    uint32_t s, l, r;
    /* POSITION and the LFOs onto it go to the engine on a band-pass by hand alone (Kevin, 2026-12-10), the screen's rule: a design that moves HP
     * in the sound (FLOOR's FREQ onto LOW) does not wake a POSITION the screen shows off */
    int band_pass = drone_band_pass(play->knob[PLAY_HP] & 127u, play->knob[PLAY_LP] & 127u);
    *patch = style->patch;
    style_cables(patch->banked_mod[DRONE_BANKED_PITCH], play->banked_mod[PLAY_BANKED_FREQ]);
    style_cables(patch->banked_mod[DRONE_BANKED_LFO_SPEED], play->banked_mod[PLAY_BANKED_SPEED]);
    style_cables(patch->banked_mod[DRONE_BANKED_LEVEL], play->banked_mod[PLAY_BANKED_GAIN]);
    style_cables(patch->banked_mod[DRONE_BANKED_BAND_LOW], play->banked_mod[PLAY_BANKED_HP]);
    style_cables(patch->banked_mod[DRONE_BANKED_BAND_SHIFT], band_pass ? play->banked_mod[PLAY_BANKED_POS] : 0);
    style_cables(patch->banked_mod[DRONE_BANKED_BAND_HIGH], play->banked_mod[PLAY_BANKED_LP]);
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
        const knob_mod_t *banked = knob == PLAY_TONE ? play->banked_mod[PLAY_BANKED_TONE] : knob == PLAY_GRIT ? play->banked_mod[PLAY_BANKED_GRIT] : 0;
        *value = (uint8_t)style_kept(*value + moved, 127);
        patch->bank_route[r] = (drone_bank_route_t){ .block = route->block, .param = route->param,
                                                     .reach = (int16_t)(banked ? route->reach * 127 / PLAY_KNOB_MIDDLE : 0) };
        style_cables(patch->banked_mod[DRONE_BANKED_ROUTE + r], banked);
        style_knob_room(patch, DRONE_BANKED_ROUTE + r, route->reach, play->knob[knob]);
    }
    for (r = 0; r < DRONE_STRING_NCTL; r++) {
        if (r == DRONE_STRING_SYMPA)            /* the style's: 0, no amount */
            continue;
        patch->string[r] = play->knob[style_string_knob[r]] & 127u;
        style_cables(patch->banked_mod[DRONE_BANKED_STRING + r], play->banked_mod[style_string_banked[r]]);
        style_knob_room(patch, DRONE_BANKED_STRING + r, PLAY_KNOB_MIDDLE, play->knob[style_string_knob[r]]);
    }
    if (style_now(play) == STYLE_BOW && play->bow_source <= DRONE_VOICES)
        patch->loop_source = play->bow_source;
    for (r = 0; r < DRONE_LOOP_NCTL && style_now(play) == STYLE_BOW; r++) {     /* another style's: all 0, no amount */
        patch->loop[r] = play->knob[style_loop_knob[r]] & 127u;
        style_cables(patch->banked_mod[DRONE_BANKED_LOOP + r], play->banked_mod[style_loop_banked[r]]);
        style_knob_room(patch, DRONE_BANKED_LOOP + r, PLAY_KNOB_MIDDLE, play->knob[style_loop_knob[r]]);
    }
    for (r = 0; r < DRONE_SOURCE_NCTL && style_source(style_now(play)); r++) {     /* another style's: all 0, no amount */
        patch->source[r] = play->knob[PLAY_SOURCE1 + r] & 127u;
        style_cables(patch->banked_mod[DRONE_BANKED_SOURCE + r], play->banked_mod[PLAY_BANKED_SOURCE1 + r]);
        style_knob_room(patch, DRONE_BANKED_SOURCE + r, PLAY_KNOB_MIDDLE, play->knob[PLAY_SOURCE1 + r]);
    }
    style_knob_room(patch, DRONE_BANKED_LFO_SPEED, PLAY_SPEED_REACH, play->knob[PLAY_SPEED]);
    for (l = 0; l < DRONE_LFOS; l++)
        patch->lfo[l][DRONE_LFO_SPEED] = (uint8_t)style_kept(patch->lfo[l][DRONE_LFO_SPEED] + ((int32_t)(play->knob[PLAY_SPEED] & 127) - PLAY_KNOB_MIDDLE)
                                                             * PLAY_SPEED_REACH / PLAY_KNOB_MIDDLE, 127);
    patch->band_low = play->knob[PLAY_HP] & 127u;
    patch->band_shift = band_pass ? (int8_t)((int32_t)(play->knob[PLAY_POS] & 127u) - PLAY_KNOB_MIDDLE) : 0;
    patch->band_high_less = 127u - (play->knob[PLAY_LP] & 127u);
    for (s = 0; s < DRONE_DISRUPTORS; s++) {
        patch->dis[s] = play->dis[s] & 127u;
        patch->dis_to[s] = play->dis_to[s] < DRONE_NTO ? play->dis_to[s] : DRONE_TO_SOUND;
    }
    for (s = 0; s < DRONE_HOWL_NPARAM; s++)     /* the voice's, on any style but REED, which has none: at its start (MIX 0); the voice keeps its values for another style */
        patch->howl[s] = !style_has_howl(style_now(play)) ? drone_howl_spec[s].start : play->howl[s] > drone_howl_spec[s].top ? drone_howl_spec[s].top : play->howl[s];
    patch->howl_fine = style_has_howl(style_now(play)) ? (uint8_t)(play_howl_pitch(play) % 128u) : 0;     /* with the pitch at its top, 0 */
    patch->vca_less = (uint8_t)(DRONE_VCA_TOP - play_vca(play));      /* the voice's, on any style */
    style_cables(patch->vca_mod, play->vca_mod);
    if (style_has_fb_knobs(style_now(play)))
        style_fb_knobs(play, patch);
    for (s = 0; s < DRONE_DIS_NPARAM && design; s++)    /* a designed style: the values its design may move start where Macro Craft's page has them (no knob of the voice holds them) */
        patch->noise_own[s] = (uint8_t)(s == DRONE_NOISE_RATE ? style_noise_rate_top(style_now(play)) : drone_dis_spec[DRONE_DIS_NOISE][s].start);
    for (s = 0; s < DRONE_HOWL_LFO_NPARAM && design; s++)       /* AMOUNT 0: none */
        patch->howl_lfo[s] = (uint8_t)drone_howl_lfo_spec[s].start;
    for (s = 0; s < DRONE_COMP_NPARAM && design; s++)   /* RATIO 0, GAIN 0: none */
        patch->howl_comp[s] = (uint8_t)drone_comp_spec[s].start;
    patch->on = 0;
}
static void style_patch(const play_voice_t *play, drone_voice_controls_t *patch)
{
    style_patch_with(play, style_design(style_now(play)), patch);
}
/* a voice into the engine's controls, the one path for it (main.c's play_apply, and local/voice_test/engine.c's FM-1 path, which the proof that the FM-1 plays what Macro Craft plays runs): the patch
 * of its style (style_patch), its channel of the mixer with its DUCK and its mute (mixer_apply: the GAIN is the mixer's), then on a designed style its design's moves (design_apply, after the GAIN); the voice on */
/* the same before the design: the patch of its style and its channel; the voice on. What the engine takes of a voice whose designed knobs have cables, and applies the design on itself */
static void play_voice_unmoved(const play_voice_t *play, const mixer_channel_t *channel, uint32_t duck, int muted, drone_voice_controls_t *patch)
{
    style_patch(play, patch);
    mixer_apply(channel, duck, muted, patch);
    patch->on = 1;
}
static void play_voice_patch(const play_voice_t *play, const mixer_channel_t *channel, uint32_t duck, int muted, drone_voice_controls_t *patch)
{
    const design_t *design = style_design(style_now(play));
    play_voice_unmoved(play, channel, duck, muted, patch);
    if (design)
        design_apply(design, play->design_place, play->freq, patch);
}
/* a cable in use on a knob of the voice's style's design (not its FREQ, which has its own amounts): the engine moves that knob each call (drone.h's drone_knobs_run) */
static int play_voice_cabled(const play_voice_t *play)
{
    const design_t *design = style_design(style_now(play));
    uint32_t s;
    for (s = 0; design && s < DESIGN_SLOTS; s++)
        if ((design->designed >> s & 1u) && s != design->freq_slot && !knob_uncabled(play->design_mod[s]))
            return 1;
    return 0;
}
/* what main.c's play_apply gives the engine for a voice: play_voice_patch's controls, always; with a cable on a designed knob also its knobs: its design, its places, its cables, its controls
 * before the design (play_voice_unmoved, into `unmoved`, which the knobs point at: the caller keeps them there), the targets its cabled knobs reach (design_reached) and its FREQ, which the
 * engine moves and applies again each call. With all its cables at 0 the engine's controls are play_voice_patch's, to the bit */
static void play_voice_controls(const play_voice_t *play, const mixer_channel_t *channel, uint32_t duck, int muted, drone_voice_controls_t *patch, drone_voice_controls_t *unmoved,
                                drone_knobs_t *knobs)
{
    const design_t *design = style_design(style_now(play));
    *knobs = (drone_knobs_t){ 0, 0, 0, 0, 0, 0 };
    play_voice_patch(play, channel, duck, muted, patch);
    if (!play_voice_cabled(play))
        return;
    play_voice_unmoved(play, channel, duck, muted, unmoved);
    *knobs = (drone_knobs_t){ design, play->design_place, play->design_mod, unmoved, design_reached(design, play->design_mod), play->freq };
}
/* the sources of the cables of a voice (knob.h's knob_sources): bit KNOB_FROM_LFO + l the bank's LFO l, KNOB_FROM_ENV + e envelope e. Its knobs', its VCA's and its feedback cable's knobs',
 * and its designed knobs' that it is heard with (play_voice_cabled's) */
static uint32_t play_voice_sources(const play_voice_t *play)
{
    const design_t *design = style_design(style_now(play));
    uint32_t s, sources = knob_sources(play->vca_mod);
    for (s = 0; s < PLAY_NBANKED; s++)
        sources |= knob_sources(play->banked_mod[s]);
    for (s = 0; s < DRONE_FB_NKNOB; s++)
        sources |= knob_sources(play->fb_mod[s]);
    for (s = 0; design && s < DESIGN_SLOTS; s++)
        if ((design->designed >> s & 1u) && s != design->freq_slot)
            sources |= knob_sources(play->design_mod[s]);
    return sources;
}

/* EDIT, RANDOM VOICE: a voice at random. Its TONE, STYLE (one of the nine that are not BOW), GRIT and SPEED each get any value of the knob, and the
 * bank's cables onto each of the four are made again: none, one or two LFOs, each with any amount (play_random_lfo); an envelope's cable on one of them stays. OP5, the BOW, keeps its STYLE, with no amount onto it.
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
/* the bank's cables onto the random value r, made again: its envelopes' stay. Each new one's amount is drawn before its LFO, as when they were a row of twelve amounts (the same voices from
 * the same seed); one that finds the knob full (two envelopes and a first LFO there) is refused, its numbers drawn */
static void play_random_amount(play_voice_t *play, uint32_t *seed, uint32_t r)
{
    knob_mod_t *mod = play->banked_mod[play_random_value[r][1]];
    uint32_t l;
    for (l = 0; l < KNOB_MODS; l++)
        if (mod[l].from < KNOB_FROM_ENV)
            mod[l] = (knob_mod_t){ 0, 0 };
    if (play_random_value[r][0] == PLAY_STYLE && play->knob[PLAY_STYLE] == STYLE_BOW)      /* a BOW (OP5) keeps its STYLE: no amount onto it */
        return;
    for (l = play_random(seed, PLAY_RANDOM_LFOS + 1u); l; l--) {
        int32_t amount = (int32_t)play_random(seed, 201u) - 100;
        if (!knob_mod_set(mod, KNOB_FROM_LFO + play_random(seed, DRONE_BANK_LFOS), amount))
            continue;                           /* the knob is full: this one is refused, as the panel refuses it */
    }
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
/* a knob's cables from the bank's LFOs gone (and one from no source); its envelopes' stay */
static void play_lfos_off(knob_mod_t mod[KNOB_MODS])
{
    uint32_t n;
    for (n = 0; n < KNOB_MODS; n++)
        if (mod[n].from < KNOB_FROM_ENV)
            mod[n] = (knob_mod_t){ 0, 0 };
}
/* EDIT, RESET LFO: every cable from the bank's LFOs onto the voice goes (the FREQ's, GAIN's, band's and VCA's too, its feedback cable's knobs' and its designed knobs'), and
 * the push the bank gave its STYLE. The envelopes' cables stay: they are not the bank's */
static void play_reset_lfo(play_voice_t *play)
{
    uint32_t k;
    for (k = 0; k < PLAY_NBANKED; k++)
        play_lfos_off(play->banked_mod[k]);
    play_lfos_off(play->vca_mod);
    for (k = 0; k < DRONE_FB_NKNOB; k++)
        play_lfos_off(play->fb_mod[k]);
    for (k = 0; k < DESIGN_SLOTS; k++)
        play_lfos_off(play->design_mod[k]);
    play->style_push = 0;
}
/* EDIT, SET VOICE: the knobs at their power-on values, the designed knobs too (at 0, with no cable) and the feedback cable's knobs (with no cable), the STYLE as it is. Its frequency, its SOURCE, its
 * disruptors, its howl and its bank amounts stay */
static void play_set_voice(play_voice_t *play)
{
    uint32_t k, n;
    play_fb_start(play);
    for (k = 0; k < PLAY_NKNOB; k++)
        if (k != PLAY_STYLE)
            play->knob[k] = (uint8_t)play_knob_spec[k].start;
    for (k = 0; k < DESIGN_SLOTS; k++) {
        play->design_place[k] = 0;
        for (n = 0; n < KNOB_MODS; n++)
            play->design_mod[k][n] = (knob_mod_t){ 0, 0 };
    }
}

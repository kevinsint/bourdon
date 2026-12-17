/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* A designed voice: a style whose knobs Kevin designed in Macro Craft (local/macro_craft, his voice designer; Kevin's D3, 2026-12-07: "it really become a voice designer").
 * Macro Craft's buttons 1 to 16 are the white keys 1 to 16, each with four knobs, KNOB1 to KNOB4: a slot is key * 4 + knob (0 .. 63). A designed knob moves many values of
 * the voice's controls, each by a link, from its place 0 (the knob at 0) to its top, by a curve. The links come from his design, exported as JSON (tools/designs/<style>.json),
 * made into app/design_table.h by tools/design_to_c.js: no hand-made values here.
 * What it does is what Macro Craft plays (its macro.js, program() and together()): each link's move from the page's rest value, at the knob's place, all the moves of one
 * value put together by its Together mode, then the rest's own move from the style's value and those moves added to the value the controls have (the style's own value, or the player's own for GAIN, LOW, HIGH and the howl), rounded once
 * to the nearest whole step (a half goes up, as Math.round) and held within the value's range. A move is in the value's own units: a byte, an LFO amount, the GAIN, the howl's PITCH.
 * The bank's LFOs, the envelopes and the sequencers are not a part of a design (Kevin, 2026-12-07: "lfo, env, seq are out of scope"): they move the voice after it, as on any style. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "drone.h"

#define DESIGN_KEYS 16u
#define DESIGN_KNOBS 4u
#define DESIGN_SLOTS (DESIGN_KEYS * DESIGN_KNOBS)       /* slot = key * DESIGN_KNOBS + knob: white key 1 is key 0, KNOB1 is knob 0 */
#define DESIGN_STYLES 10u                               /* style.h's STYLE_NSTYLE (style.h checks it) */
#define DESIGN_PLACE_TOP (127 * 256)                    /* a knob's place in a link, 1/256 of a step: a knob's place p (0 .. 127) is p * 256 */
#define DESIGN_NO_SLOT 255u

/* a value that links move (a target): where it is in drone_voice_controls_t, its kind, how its links go together, its range */
enum { DESIGN_U8,                       /* a byte, low .. high */
       DESIGN_S8,                       /* a signed byte (an LFO's amount), low .. high */
       DESIGN_LEVEL,                    /* the GAIN (param[DRONE_LEVEL]), as U8, and a GAIN that is 0 (OFF) stays 0 */
       DESIGN_HOWL_PITCH,               /* the howl's PITCH in 1/128 semitone, 0 .. DRONE_HOWL_PITCH_TOP: howl[DRONE_HOWL_PITCH] (whole semitones) and howl_fine (the part of one); `at` is howl[DRONE_HOWL_PITCH]'s */
       DESIGN_U8_LESS,                  /* a byte that is `high` less the value Macro Craft moves (the high cut's band_high_less is 127 less the knob): the move is the knob's, not the byte's */
       DESIGN_OSC_PITCH, DESIGN_OSC_FINE };   /* an oscillator's pitch and fine tuning, the two bytes from `at` (style_patch makes them from the voice's FREQ, and the style's own offset of the oscillator: the pair is one
                                         * number, 128 * pitch + fine, held to 0 .. 127 * 128 + 127). A move of the style's own Pitch (in semitones: 128 steps each) or Detune (1 step) is added to that
                                         * number. Their `low` and `high` hold the MOVE (the value's range less its rest), as the controls' bytes are not the style's own values */
_Static_assert(DRONE_VCO_FINE == DRONE_VCO_PITCH + 1, "an oscillator's fine tuning is the byte after its pitch");
enum { DESIGN_ADD, DESIGN_STRONGEST, DESIGN_AVERAGE };  /* Together: Macro Craft's Add Up, Strongest Wins (the move furthest from 0; a tie keeps the first), Average. Its Last Turned Wins: refused by the converter */
enum { DESIGN_EVEN, DESIGN_LATE, DESIGN_EARLY };        /* a link's curve over the knob's place x, 0 .. 1: x, x^2, 1 - (1 - x)^2 */
typedef struct {
    uint16_t at;                        /* offsetof(drone_voice_controls_t, ...) */
    uint8_t kind, mode;
    int16_t low, high;
    int16_t rest;                       /* the design's rest (Macro Craft's Make It the Rest) as its move from the style's own value, in the target's units; 0: the style's own. A target may have
                                         * a rest and no link: the value is then the rest */
    int16_t home;                       /* a byte's own value in the style (design_switch_state: what a switch's moves start from); 0 for the other kinds */
} design_target_t;
typedef struct {
    uint8_t slot, target, curve;        /* target: its place in the design's `target` list */
    int16_t left, right;                /* the move from Macro Craft's rest value with the knob at 0 and at its top, in the target's units */
} design_link_t;
typedef struct {
    const char *key_name[DESIGN_KEYS];          /* Macro Craft's button names; "" none */
    const char *knob_name[DESIGN_SLOTS];        /* its knob names, upper case as the FM-1 writes them; "" none */
    uint64_t designed;                          /* bit `slot`: a designed knob (it has a link or a name): it takes that knob's place on its key */
    uint64_t switched;                          /* bit `slot`: a switch (Kevin, 2026-12-11: "when a button has only two values, rotate left value 1, rotate right value 2, no percent"; 2026-12-16: "don'T use
                                                 * percentage when it's discreet values for the knobs"): a designed knob, not the FREQ's, whose links all move a discrete value, a byte of 2 to 8 places. The
                                                 * converter decides it; the panel turns it a value a click (design_stepped), the screen says the value's name, never a percent */
    uint8_t freq_slot;                          /* the knob that is the voice's FREQ (DESIGN_NO_SLOT: none): FREQ goes from freq_left at its place 0 to freq_right at its top, even. */
    int16_t freq_left, freq_right;              /* the voice's FREQ (play_voice_t's freq, 1/128 semitone) is that knob's place: its other links follow it, continuous */
    const design_target_t *target;
    uint8_t targets;
    const design_link_t *link;
    uint8_t links;
} design_t;

/* The controls of a voice with its designed knobs at their places: `place` the voice's 64 places (0 .. 127; the freq_slot's is not read), `freq` its FREQ. Every target's
 * value in `controls` (as style_patch and mixer_apply made it) has its links' moves added, put together by its mode. Run after mixer_apply (the GAIN is the mixer's).
 * It is Macro Craft's own arithmetic (macro.js: place(), together(), and the runner's Math.round) in whole numbers: the moves of one target are kept as a fraction of
 * DESIGN_PLACE_TOP squared (and the AVERAGE's count), and rounded once. No float, and no 64-bit divide (the FM-1 has no helper for it): design_div_down divides by hand. */
#define DESIGN_ONE ((int64_t)DESIGN_PLACE_TOP * DESIGN_PLACE_TOP)      /* a curve's 1, as a link's fraction: the place over DESIGN_PLACE_TOP, twice */

static int32_t design_held(int32_t value, int32_t low, int32_t high)
{
    return value < low ? low : value > high ? high : value;
}
/* n / d, down (toward minus infinity), d > 0: the bits one at a time */
static int64_t design_div_down(int64_t n, uint64_t d)
{
    uint64_t rest = 0, quotient = 0, top = n < 0 ? (uint64_t)0 - (uint64_t)n : (uint64_t)n;
    int bit;
    for (bit = 63; bit >= 0; bit--) {
        rest = rest << 1 | (top >> bit & 1u);
        if (rest >= d) {
            rest -= d;
            quotient |= (uint64_t)1 << bit;
        }
    }
    return n < 0 ? -(int64_t)quotient - (rest != 0) : (int64_t)quotient;
}
/* where the FREQ knob is, 0 .. DESIGN_PLACE_TOP: `freq` along freq_left .. freq_right, to the nearest 1/256 of a step of the knob */
static int32_t design_freq_place(const design_t *design, uint32_t freq)
{
    uint32_t span = (uint32_t)(design->freq_right - design->freq_left), along = freq < (uint32_t)design->freq_left ? 0u : freq - (uint32_t)design->freq_left;
    along = along > span ? span : along;
    return (int32_t)((along * (uint32_t)DESIGN_PLACE_TOP * 2u + span) / (2u * span));
}
/* a link's move from its rest at the knob's place `at` (0 .. DESIGN_PLACE_TOP), as DESIGN_ONE-ths: left + (right - left) * the curve. Each product is two 32-bit numbers into 64 (the FM-1 has the
 * multiply for that, and no helper for a wider one) */
static int64_t design_link_move(const design_link_t *link, int32_t at)
{
    int32_t top = DESIGN_PLACE_TOP;
    int32_t curve = link->curve == DESIGN_LATE ? at * at : link->curve == DESIGN_EARLY ? at * (2 * top - at) : at * top;       /* 0 .. DESIGN_ONE: 30 bits */
    return (int64_t)link->left * (int32_t)DESIGN_ONE + (int64_t)((int32_t)link->right - link->left) * curve;
}
/* what a target is moved by: its rest's move, then its links' moves from the rest, all put together by its mode, to the nearest whole step (a half goes up, as Math.round; the rest is whole) */
static int32_t design_target_move(const design_t *design, uint32_t target, const uint8_t *place, int32_t freq_at)
{
    int64_t sum = 0, strongest = 0, one;
    uint64_t size;
    uint32_t n, count = 0;
    for (n = 0; n < design->links; n++) {
        const design_link_t *link = &design->link[n];
        if (link->target != target)
            continue;
        one = design_link_move(link, link->slot == design->freq_slot ? freq_at : (place[link->slot] > 127 ? 127 : place[link->slot]) * 256);
        sum += one;
        count++;
        if ((one < 0 ? -one : one) > (strongest < 0 ? -strongest : strongest))     /* a tie keeps the first */
            strongest = one;
    }
    if (design->target[target].mode == DESIGN_STRONGEST)
        sum = strongest, count = 1;
    else if (design->target[target].mode == DESIGN_ADD || !count)        /* no link: no move but the rest's */
        count = 1;
    size = (uint64_t)(uint32_t)DESIGN_ONE * count;
    return design->target[target].rest + (int32_t)design_div_down(2 * sum + (int64_t)size, 2 * size);
}
static int design_is_switch(const design_t *design, uint32_t slot)
{
    return design && slot < DESIGN_SLOTS && (design->switched >> slot & 1u);
}
/* the target of a switch's first link (its place in the design's `target` list), or -1 */
static int32_t design_switch_target(const design_t *design, uint32_t slot)
{
    uint32_t n;
    for (n = 0; n < design->links; n++)
        if (design->link[n].slot == slot)
            return design->link[n].target;
    return -1;
}
/* a switch's value, 0 (its first) .. its last: what design_apply makes of the first link's target at these places (the move is from the style's own value, the target's `home`).
 * Places that are not a stop (a record from before the switch) are the value they gave: left 0, right 1, even: 0 to 63 the first, 64 to 127 the second */
static uint32_t design_switch_state(const design_t *design, uint32_t slot, const uint8_t *place, uint32_t freq)
{
    int32_t index = design_switch_target(design, slot);
    const design_target_t *target = &design->target[index < 0 ? 0 : index];
    int32_t move;
    if (index < 0)
        return 0;
    move = design_target_move(design, (uint32_t)index, place, design->freq_slot != DESIGN_NO_SLOT ? design_freq_place(design, freq) : 0);
    return (uint32_t)(design_held(target->home + move, target->low, target->high) - target->low);
}
/* a switch's steps: the values its first link goes over, less one; 1 at least (a switch of two places: 1) */
static uint32_t design_steps(const design_t *design, uint32_t slot)
{
    uint32_t n;
    for (n = 0; n < design->links; n++)
        if (design->link[n].slot == slot) {
            int32_t over = design->link[n].right - design->link[n].left;
            return over > 0 ? (uint32_t)over : over < 0 ? (uint32_t)-over : 1u;
        }
    return 1u;
}
/* a switch's place after `clicks`: its stops are even over the knob, one for each value (0 and 127 for two, 0, 64 and 127 for three); from the stop nearest to `place` it goes
 * a stop a click, and holds at the ends. With no click: the stop nearest to the place */
static uint8_t design_stepped(const design_t *design, uint32_t slot, uint32_t place, int32_t clicks)
{
    int32_t steps = (int32_t)design_steps(design, slot), at = ((int32_t)(place > 127u ? 127u : place) * steps * 2 + 127) / 254 + clicks;
    at = at < 0 ? 0 : at > steps ? steps : at;
    return (uint8_t)((at * 254 + steps) / (2 * steps));
}
static void design_apply_howl_pitch(const design_target_t *target, int32_t move, drone_voice_controls_t *controls)
{
    uint8_t *whole = (uint8_t *)controls + target->at;
    int32_t pitch = design_held(*whole * 128 + (controls->howl_fine & 127) + move, target->low, target->high);
    *whole = (uint8_t)(pitch / 128);
    controls->howl_fine = (uint8_t)(pitch % 128);
}
static void design_apply_oscillator(const design_target_t *target, int32_t move, drone_voice_controls_t *controls)
{
    uint8_t *pitch = (uint8_t *)controls + target->at;
    int32_t both = pitch[0] * 128 + (pitch[1] & 127);
    move = design_held(move, target->low, target->high) * (target->kind == DESIGN_OSC_PITCH ? 128 : 1);
    both = design_held(both + move, 0, 127 * 128 + 127);
    pitch[0] = (uint8_t)(both / 128);
    pitch[1] = (uint8_t)(both % 128);
}
static void design_apply(const design_t *design, const uint8_t *place, uint32_t freq, drone_voice_controls_t *controls)
{
    int32_t freq_at = design && design->freq_slot != DESIGN_NO_SLOT ? design_freq_place(design, freq) : 0;
    uint32_t n;
    for (n = 0; design && n < design->targets; n++) {
        const design_target_t *target = &design->target[n];
        uint8_t *byte = (uint8_t *)controls + target->at;
        int32_t move = design_target_move(design, n, place, freq_at), now;
        if (target->kind == DESIGN_HOWL_PITCH)
            design_apply_howl_pitch(target, move, controls);
        else if (target->kind == DESIGN_OSC_PITCH || target->kind == DESIGN_OSC_FINE)
            design_apply_oscillator(target, move, controls);
        else if (target->kind == DESIGN_U8_LESS)
            *byte = (uint8_t)(target->high - design_held(target->high - *byte + move, target->low, target->high));
        else {
            now = target->kind == DESIGN_S8 ? (int8_t)*byte : *byte;
            if (target->kind == DESIGN_LEVEL && now == 0)       /* a GAIN that is OFF stays OFF */
                continue;
            *byte = (uint8_t)design_held(now + move, target->low, target->high);
        }
    }
}

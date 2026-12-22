/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* A designed voice: a style whose knobs Kevin designed in Macro Craft (local/macro_craft, his voice designer; Kevin's D3, 2026-12-07: "it really become a voice designer").
 * Macro Craft's buttons 1 to 16 are the white keys 1 to 16, each with four knobs, KNOB1 to KNOB4: a slot is key * 4 + knob (0 .. 63). A designed knob moves many values of
 * the voice's controls, each by a link, from its place 0 (the knob at 0) to its top, by a curve. The links come from his design, exported as JSON (tools/designs/<style>.json),
 * made into app/design_table.h by tools/design_to_c.js: no hand-made values here.
 * What it does is what Macro Craft plays (its macro.js, program() and together()): each link's move from the page's rest value, at the knob's place, all the moves of one
 * value put together by its Together mode, then the rest's own move from the style's value and those moves added to the value the controls have (the style's own value, or the player's own for GAIN, LOW, HIGH and the howl), rounded once
 * to the nearest whole step (a half goes up, as Math.round) and held within the value's range. A move is in the value's own units: a byte, an LFO amount, the GAIN, the howl's PITCH.
 * The bank's LFOs and the envelopes are not a part of a design: they move its knobs (knob.h; Kevin, 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value
 * and other feature like the lfo and the envelope"), three cables a knob, each call in the engine (drone.h's drone_play_start: design_apply_moved), and the design follows the knob's moved place.
 * drone.h includes this file at its end, and has design_t's name (it plays the design): either one can be included first. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "drone.h"
#include "knob.h"

#define DESIGN_KEYS 16u
#define DESIGN_KNOBS 4u
#define DESIGN_SLOTS (DESIGN_KEYS * DESIGN_KNOBS)       /* slot = key * DESIGN_KNOBS + knob: white key 1 is key 0, KNOB1 is knob 0 */
#define DESIGN_STYLES 10u                               /* style.h's STYLE_NSTYLE (style.h checks it) */
#define DESIGN_PLACE_TOP (127 * 256)                    /* a knob's place in a link, 1/256 of a step: a knob's place p (0 .. 127) is p * 256 */
#define DESIGN_NO_SLOT 255u

/* a value that links move (a target): where it is in drone_voice_controls_t, its kind, how its links go together, its range */
enum { DESIGN_U8,                       /* a byte, low .. high */
       DESIGN_S8,                       /* a signed byte (an LFO's amount), low .. high */
       DESIGN_LEVEL,                    /* the GAIN (param[DRONE_LEVEL]), as U8, and a GAIN that is 0 (OFF: its place and its fine part, level_fine, 0) stays 0. The fine part stays as it is:
                                         * the move is in the fader's whole places, as it always was (the SQUARE curve's places 1 to 7 are fine parts of place 0, T-032 part 1) */
       DESIGN_HOWL_PITCH,               /* the howl's PITCH in 1/128 semitone, 0 .. DRONE_HOWL_PITCH_TOP: howl[DRONE_HOWL_PITCH] (whole semitones) and howl_fine (the part of one); `at` is howl[DRONE_HOWL_PITCH]'s */
       DESIGN_U8_LESS,                  /* a byte that is `high` less the value Macro Craft moves (the high cut's band_high_less is 127 less the knob): the move is the knob's, not the byte's */
       DESIGN_OSC_PITCH, DESIGN_OSC_FINE,    /* an oscillator's pitch and fine tuning, the two bytes from `at` (style_patch makes them from the voice's FREQ, and the style's own offset of the oscillator: the pair is one
                                         * number, 128 * pitch + fine, held to 0 .. 127 * 128 + 127). A move of the style's own Pitch (in semitones: 128 steps each) or Detune (1 step) is added to that
                                         * number. Their `low` and `high` hold the MOVE (the value's range less its rest), as the controls' bytes are not the style's own values */
       DESIGN_FB_TIME };                /* GLASS's feedback cable's TIME in 1/16 frame, 0 .. DRONE_FB_TIME_TOP (Kevin, 2026-12-21): fb[DRONE_FB_TIME] (`at`, its whole frames) and fb_fine (the
                                         * 1/16 above them), as one number, 16 * whole + fine, held to low .. high, as the howl's PITCH and howl_fine */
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
struct design {                                 /* design_t (drone.h has the name) */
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
};

/* The controls of a voice with its designed knobs at their places: `place` the voice's 64 places (0 .. 127; the freq_slot's is not read), `freq` its FREQ. Every target's
 * value in `controls` (as style_patch and mixer_apply made it) has its links' moves added, put together by its mode. Run after mixer_apply (the GAIN is the mixer's).
 * It is Macro Craft's own arithmetic (macro.js: place(), together(), and the runner's Math.round) in whole numbers: the moves of one target are kept as a fraction of
 * DESIGN_PLACE_TOP squared (and the AVERAGE's count), and rounded once. No float, and no 64-bit divide (the FM-1 has no helper for it): design_div_down divides by hand.
 * The places go in as fine places, 1/256 of a step (design_apply_fine): a knob that its cables move (design_apply_moved) is between two whole places */
#define DESIGN_ONE ((int64_t)DESIGN_PLACE_TOP * DESIGN_PLACE_TOP)      /* a curve's 1, as a link's fraction: the place over DESIGN_PLACE_TOP, twice */
/* a 32 x 32 -> 64-bit product in a function of its own: the engine runs the design each call (design_apply_moved), and felucca-bsp's docs/CPU.md saw such products inlined among 16-bit
 * loads (a link's `left` and `right`) leave a register a bit off on the FM-1; out of line, the product is whole before the next load */
__attribute__((noinline)) static int64_t design_product(int32_t a, int32_t b)
{
    return (int64_t)a * b;
}

static int32_t design_held(int32_t value, int32_t low, int32_t high)
{
    return value < low ? low : value > high ? high : value;
}
/* n / d, down (toward minus infinity), d > 0: by hand, a bit of the quotient at a time, from its highest. The design's quotients are a move, a few bits (a byte's, a pitch's 1/128
 * semitones): a dozen turns of the loops where all 64 bits took 64 (the engine runs it each call for a cabled knob, Kevin's D7: "Cut it now"). Each 64-bit step is a shift, a compare or a
 * subtraction: no 64-bit divide or multiply (the FM-1 has no helper for them) */
static int64_t design_div_down(int64_t n, uint64_t d)
{
    uint64_t rest = n < 0 ? (uint64_t)0 - (uint64_t)n : (uint64_t)n, step = d, bit = 1, quotient = 0;
    uint32_t shifts;
    for (shifts = 0; shifts < 63u && step <= rest >> 1; shifts++)     /* the largest d * 2^k that is not above the numerator: no shift past the top bit */
        step <<= 1, bit <<= 1;
    for (; bit; step >>= 1, bit >>= 1)
        if (rest >= step) {
            rest -= step;
            quotient |= bit;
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
    return design_product(link->left, (int32_t)DESIGN_ONE) + design_product((int32_t)link->right - link->left, curve);
}
/* what a target is moved by: its rest's move, then its links' moves from the rest, all put together by its mode, to the nearest whole step (a half goes up, as Math.round; the rest is whole).
 * `at`: each slot's place, 0 .. DESIGN_PLACE_TOP (the freq_slot's is `freq_at`) */
static int32_t design_target_move(const design_t *design, uint32_t target, const uint16_t *at, int32_t freq_at)
{
    int64_t sum = 0, strongest = 0, one;
    uint64_t size;
    uint32_t n, count = 0;
    for (n = 0; n < design->links; n++) {
        const design_link_t *link = &design->link[n];
        if (link->target != target)
            continue;
        one = design_link_move(link, link->slot == design->freq_slot ? freq_at : at[link->slot % DESIGN_SLOTS]);
        sum += one;
        count++;
        if ((one < 0 ? -one : one) > (strongest < 0 ? -strongest : strongest))     /* a tie keeps the first */
            strongest = one;
    }
    if (design->target[target].mode == DESIGN_STRONGEST)
        sum = strongest, count = 1;
    else if (design->target[target].mode == DESIGN_ADD || !count)        /* no link: no move but the rest's */
        count = 1;
    size = (uint64_t)design_product((int32_t)DESIGN_ONE, (int32_t)count);
    return design->target[target].rest + (int32_t)design_div_down(2 * sum + (int64_t)size, 2 * size);
}
/* the whole places 0 .. 127 (past 127: 127) as places in 1/256 of a step */
static void design_places_fine(const uint8_t *place, uint16_t at[DESIGN_SLOTS])
{
    uint32_t s;
    for (s = 0; s < DESIGN_SLOTS; s++)
        at[s] = (uint16_t)((place[s] > 127u ? 127u : place[s]) * 256u);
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
    uint16_t at[DESIGN_SLOTS];
    int32_t move;
    if (index < 0)
        return 0;
    design_places_fine(place, at);
    move = design_target_move(design, (uint32_t)index, at, design->freq_slot != DESIGN_NO_SLOT ? design_freq_place(design, freq) : 0);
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
static void design_apply_fb_time(const design_target_t *target, int32_t move, drone_voice_controls_t *controls)
{
    uint8_t *whole = (uint8_t *)controls + target->at;
    int32_t time = design_held(*whole * (int32_t)DRONE_FB_FINE + (controls->fb_fine & (DRONE_FB_FINE - 1u)) + move, target->low, target->high);
    *whole = (uint8_t)(time / (int32_t)DRONE_FB_FINE);
    controls->fb_fine = (uint8_t)(time % (int32_t)DRONE_FB_FINE);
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
/* design_apply at places in 1/256 of a step, `at` (0 .. DESIGN_PLACE_TOP): the same controls as design_apply at at / 256 when each is a whole place */
/* target n of the design moved in `controls`, the knobs at `at`, the FREQ knob at `freq_at` */
static void design_apply_target(const design_t *design, uint32_t n, const uint16_t at[DESIGN_SLOTS], int32_t freq_at, drone_voice_controls_t *controls)
{
    const design_target_t *target = &design->target[n];
    uint8_t *byte = (uint8_t *)controls + target->at;
    int32_t move = design_target_move(design, n, at, freq_at), now;
    if (target->kind == DESIGN_HOWL_PITCH)
        design_apply_howl_pitch(target, move, controls);
    else if (target->kind == DESIGN_FB_TIME)
        design_apply_fb_time(target, move, controls);
    else if (target->kind == DESIGN_OSC_PITCH || target->kind == DESIGN_OSC_FINE)
        design_apply_oscillator(target, move, controls);
    else if (target->kind == DESIGN_U8_LESS)
        *byte = (uint8_t)(target->high - design_held(target->high - *byte + move, target->low, target->high));
    else {
        now = target->kind == DESIGN_S8 ? (int8_t)*byte : *byte;
        if (target->kind != DESIGN_LEVEL || now != 0 || controls->level_fine)      /* a GAIN that is OFF stays OFF */
            *byte = (uint8_t)design_held(now + move, target->low, target->high);
    }
}
static void design_apply_fine(const design_t *design, const uint16_t at[DESIGN_SLOTS], uint32_t freq, drone_voice_controls_t *controls)
{
    int32_t freq_at = design && design->freq_slot != DESIGN_NO_SLOT ? design_freq_place(design, freq) : 0;
    uint32_t n;
    for (n = 0; design && n < design->targets; n++)
        design_apply_target(design, n, at, freq_at, controls);
}
static void design_apply(const design_t *design, const uint8_t *place, uint32_t freq, drone_voice_controls_t *controls)
{
    uint16_t at[DESIGN_SLOTS];
    design_places_fine(place, at);
    design_apply_fine(design, at, freq, controls);
}

/* ---- the designed knobs moved by their cables (knob.h) ---- */
/* a switch's place in 1/256 of a step on its nearest stop (design_stepped's stops: one for each value, even over the knob) */
static uint16_t design_stop_fine(const design_t *design, uint32_t slot, int32_t at)
{
    int32_t steps = (int32_t)design_steps(design, slot), stop = (at * steps * 2 + DESIGN_PLACE_TOP) / (2 * DESIGN_PLACE_TOP);
    return (uint16_t)((stop * 254 + steps) / (2 * steps) * 256);
}
/* each knob's place moved by its cables (`mod`: three a slot; `now` the sources' outputs, as knob_moved_q8 takes them): a knob with no cable stays at its place, as
 * design_apply has it; a switch with one goes over its stops, the nearest to where its cables have it (the FREQ knob's place is the voice's FREQ: its cables are not read) */
static void design_moved_places(const design_t *design, const uint8_t *place, const knob_mod_t (*mod)[KNOB_MODS], const int32_t *now, uint16_t at[DESIGN_SLOTS])
{
    uint32_t s;
    design_places_fine(place, at);
    for (s = 0; s < DESIGN_SLOTS; s++) {
        if (knob_uncabled(mod[s]) || s == design->freq_slot)
            continue;
        at[s] = (uint16_t)knob_moved_q8(at[s], 127, mod[s], now);
        if (design_is_switch(design, s))
            at[s] = design_stop_fine(design, s, at[s]);
    }
}
/* the controls of a voice whose designed knobs its cables move: `controls` as before its design (style_patch and mixer_apply), its places, its cables and its FREQ, and the sources' outputs
 * of this call (`now`: knob_cabled_q8's). With no cable: design_apply's controls, to the bit. All of the design, each time: the reference that design_apply_reached, the engine's, is held to */
static void design_apply_moved(const design_t *design, const uint8_t *place, const knob_mod_t (*mod)[KNOB_MODS], uint32_t freq, const int32_t *now, drone_voice_controls_t *controls)
{
    uint16_t at[DESIGN_SLOTS];
    if (!design)
        return;
    design_moved_places(design, place, mod, now, at);
    design_apply_fine(design, at, freq, controls);
}

/* ---- what the engine applies again each call (Kevin's D7, 2026-12-17: "Cut it now"): the values a cabled knob's links reach, not the whole design ---- */
/* the bytes of the controls a target writes (its `at`; an oscillator's pair the next one too, the howl's PITCH howl_fine, the cable's TIME fb_fine): their count, 1 or 2 */
static uint32_t design_target_bytes(const design_target_t *target, uint32_t byte[2])
{
    byte[0] = target->at;
    byte[1] = target->kind == DESIGN_HOWL_PITCH ? (uint32_t)offsetof(drone_voice_controls_t, howl_fine) : target->kind == DESIGN_FB_TIME ? (uint32_t)offsetof(drone_voice_controls_t, fb_fine)
            : target->at + 1u;
    return target->kind == DESIGN_HOWL_PITCH || target->kind == DESIGN_OSC_PITCH || target->kind == DESIGN_OSC_FINE || target->kind == DESIGN_FB_TIME ? 2u : 1u;
}
static int design_targets_share(const design_target_t *a, const design_target_t *b)      /* the two write a byte in common */
{
    uint32_t in_a[2], in_b[2], count_a = design_target_bytes(a, in_a), count_b = design_target_bytes(b, in_b), i, j;
    for (i = 0; i < count_a; i++)
        for (j = 0; j < count_b; j++)
            if (in_a[i] == in_b[j])
                return 1;
    return 0;
}
#define DESIGN_REACHED_BITS 32u         /* a target past them is always applied again: a set of 32 bits says the others (Kevin's FLOOR has 26 targets, his REED 7), and keeps the controls small */
static int design_is_reached(uint32_t reached, uint32_t n)
{
    return n >= DESIGN_REACHED_BITS || (reached >> n & 1u);
}
/* the targets the engine applies again for these cables: each one a link of a cabled knob (not the FREQ knob) reaches, the Together mode's other links with it (design_target_move takes all
 * of a target's links), and each one that writes a byte with one of them, again and again until no more (so the bytes it writes are no other target's, and the order of the targets on a
 * byte stays the design's). Bit n: target n (a target from DESIGN_REACHED_BITS on is always). The main loop's, when a cable changes (style.h's play_voice_controls) */
static uint32_t design_reached(const design_t *design, const knob_mod_t (*mod)[KNOB_MODS])
{
    uint32_t reached = 0;
    uint32_t n, k, rounds, grown = 1;
    for (n = 0; design && n < design->links; n++) {
        const design_link_t *link = &design->link[n];
        if (link->slot < DESIGN_SLOTS && link->slot != design->freq_slot && !knob_uncabled(mod[link->slot]) && link->target < DESIGN_REACHED_BITS)
            reached |= 1u << link->target;
    }
    for (rounds = 0; design && grown && rounds <= design->targets; rounds++)
        for (n = 0, grown = 0; n < design->targets && n < DESIGN_REACHED_BITS; n++)
            for (k = 0; k < design->targets && !design_is_reached(reached, n); k++)
                if (k != n && design_is_reached(reached, k) && design_targets_share(&design->target[n], &design->target[k]))
                    reached |= 1u << n, grown = 1;
    return reached;
}
/* the engine's step for a voice whose knobs have cables: `controls` are its whole controls (play_voice_patch's, its knobs at their places); each reached target's bytes go back to what they
 * were before the design (`unmoved`), and the reached targets are applied again, in their order, the knobs where their cables have them. The other targets reach no cabled knob and share
 * no byte with a reached one: their values are the same at the moved places. So the controls are design_apply_moved's, to the bit (tests/design_test.c, tests/style_test.c) */
static void design_apply_reached(const design_t *design, const uint8_t *place, const knob_mod_t (*mod)[KNOB_MODS], uint32_t freq, const int32_t *now, uint32_t reached,
                                 const drone_voice_controls_t *unmoved, drone_voice_controls_t *controls)
{
    uint16_t at[DESIGN_SLOTS];
    uint32_t n, b, count, byte[2];
    int32_t freq_at;
    if (!design)
        return;
    freq_at = design->freq_slot != DESIGN_NO_SLOT ? design_freq_place(design, freq) : 0;
    design_moved_places(design, place, mod, now, at);
    for (n = 0; n < design->targets; n++)
        for (b = 0, count = design_is_reached(reached, n) ? design_target_bytes(&design->target[n], byte) : 0u; b < count; b++)
            ((uint8_t *)controls)[byte[b]] = ((const uint8_t *)unmoved)[byte[b]];
    for (n = 0; n < design->targets; n++)
        if (design_is_reached(reached, n))
            design_apply_target(design, n, at, freq_at, controls);
}

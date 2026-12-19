/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The KICK's sequencer: a loop of 1 to 16 steps that twelve knobs make. No step is set by hand. It runs on the bank's clock, so PLAY starts
 * it on its first step, and it gives drone.h the frame of each hit and how long the kick's body holds (the GATE: kick.h's kick_hold).
 *
 * The law, the same for the engine and for the screen (every function here is a pure function of the values, but kickseq_run and the loop it keeps, kickseq_step_kept):
 *   HITS    0 .. 16 hits in the loop, as far from each other as possible: hit k of h is on step k * STEPS / h (4 of 16: four on the floor)
 *   BREAK   0 .. 127: the hits leave those places, one hit after the other: the loop's last hit first (from BREAK 1), then the others in
 *           the DICE's order, the first hit only from 97 up. A hit goes early or late (the DICE says which, early 5 times in 8) by up to
 *           its own most, 1 .. the gap less 1 steps (the DICE's), one step as soon as its turn has come. A place that is taken sends it one
 *           step on, the way it goes
 *   ROLL    0 .. 127: a hit becomes 2, 3, 4, 6 or 8 hits over the way to the next hit, two steps at most; the loop's last hit first,
 *           then the others in the DICE's order; at 127 every hit is 8
 *   GATE    0 .. 127, 16 a step: how long the body holds before it falls; 0: the kick with no gate
 *   VARY    0 .. 127: what a variation loop changes: up to a third of the steps are turned over (a hit comes, a hit goes; never the
 *           first step), most of them near the loop's end, and ROLL is VARY / 2 higher. EVERY: which loops are variations, the last of
 *           each 8, 4, 2 or 1 loops; the variations are KICKSEQ_LOOPS (8), one after the other, then again; or (EVERY's last choice) every
 *           loop is a new variation that never comes back
 *   PROB    0 .. 127: the chance that a step's hit (with its roll) plays; 127: always. Drawn again for each pass
 *   JITTER  0 .. 127: each step's hit is early or late by up to JITTER / 127 of half a step, drawn again for each pass
 *   SWING   0 .. 127: each second step (1, 3, 5 .. from 0) is late by SWING / 127 of half a step: 50 % .. 75 %
 *   STEPS   1 .. 16: the loop's length. SHIFT 0 .. 15: the loop turned so many steps later
 *   CURVE   0 .. 127: where a roll's hits are in its way: 64 evenly, below it they slow down (close at the start), above it they speed up
 *   SPREAD  0 .. 127: each step has its own gate, GATE times 2^(-2 .. 2 of SPREAD / 127), the DICE's for that step
 *   DIVISION  a step's length: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 of a bar of four beats (kickseq_per_beat steps a beat)
 *   DICE    0 .. 127 (the screen says 1 .. 128): every choice above that is "the DICE's" comes from it and from nothing else, so the
 *           same values always give the same loop
 * A float prototype of the law, which made the sound Kevin said Go to, is local/kickseq/seq_proto.h (git-ignored). */
#ifndef KICKSEQ_H
#define KICKSEQ_H

#include <stdint.h>
#include "params.h"

enum { KICKSEQ_HITS, KICKSEQ_BREAK, KICKSEQ_ROLL, KICKSEQ_GATE,         /* layer 1 */
       KICKSEQ_VARY, KICKSEQ_PROB, KICKSEQ_JITTER, KICKSEQ_SWING,       /* layer 2 */
       KICKSEQ_STEPS, KICKSEQ_SHIFT, KICKSEQ_CURVE, KICKSEQ_SPREAD,     /* layer 3 */
       KICKSEQ_NKNOB,                                                   /* the twelve that a knob holds and an LFO can move */
       KICKSEQ_DIVISION = KICKSEQ_NKNOB, KICKSEQ_EVERY, KICKSEQ_DICE, KICKSEQ_NVALUE };

#define KICKSEQ_STEPS_TOP 16u
#define KICKSEQ_DIVISIONS 6u
#define KICKSEQ_EVERIES 5u
#define KICKSEQ_LOOPS 8u                /* the variations that come back, one after the other */
#define KICKSEQ_GATE_STEP 16u           /* GATE: so many of the knob's places are one step */
#define KICKSEQ_ROLL_TOP 8u             /* the most hits a step starts */
#define KICKSEQ_NO_HIT (-1)

/* each value's top, what a click moves it, and its value at power-on. At power-on HITS is 0: the kick is silent until HITS is turned
 * (as its TRIG was OFF). STEPS is 1 or more: a 0 is taken as 1 */
static const param_spec_t kickseq_spec[KICKSEQ_NVALUE] = {
    [KICKSEQ_HITS] = { KICKSEQ_STEPS_TOP, 1, 0 }, [KICKSEQ_BREAK] = { 127, 4, 0 }, [KICKSEQ_ROLL] = { 127, 4, 0 }, [KICKSEQ_GATE] = { 127, 4, 0 },
    [KICKSEQ_VARY] = { 127, 4, 0 }, [KICKSEQ_PROB] = { 127, 4, 127 }, [KICKSEQ_JITTER] = { 127, 4, 0 }, [KICKSEQ_SWING] = { 127, 4, 0 },
    [KICKSEQ_STEPS] = { KICKSEQ_STEPS_TOP, 1, KICKSEQ_STEPS_TOP }, [KICKSEQ_SHIFT] = { KICKSEQ_STEPS_TOP - 1u, 1, 0 },
    [KICKSEQ_CURVE] = { 127, 4, 64 }, [KICKSEQ_SPREAD] = { 127, 4, 0 },
    [KICKSEQ_DIVISION] = { KICKSEQ_DIVISIONS - 1u, 1, 3 },             /* 1/16 */
    [KICKSEQ_EVERY] = { KICKSEQ_EVERIES - 1u, 1, 1 },                  /* every 4 loops */
    [KICKSEQ_DICE] = { 127, 1, 0 },
};
static const uint8_t kickseq_per_beat[KICKSEQ_DIVISIONS] = { 1, 2, 3, 4, 6, 8 };       /* DIVISION: steps a beat (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32) */
static const uint8_t kickseq_every[KICKSEQ_EVERIES] = { 8, 4, 2, 1, 0 };               /* EVERY: so many loops; 0: every loop, a new variation each time */

/* a hit that a step starts: when, from the step's own start in 1/65536 of a step (below 0: before it, JITTER; never below -32768, and
 * under 3 steps), and its gate in 1/256 of a step */
typedef struct { int32_t at_q16; uint32_t gate_q8; } kickseq_hit_t;

static uint32_t kickseq_value(const uint8_t *value, uint32_t which)     /* a value kept in its range */
{
    return value[which] > kickseq_spec[which].top ? kickseq_spec[which].top : value[which];
}
static uint32_t kickseq_steps(const uint8_t *value)     /* the loop's length, 1 .. 16 */
{
    uint32_t steps = kickseq_value(value, KICKSEQ_STEPS);
    return steps ? steps : 1u;
}

/* every choice "the DICE's": 0 .. 65535, the same for the same three. `use` tells what the number is for, `i` which one of its kind */
enum { KICKSEQ_USE_SIGN, KICKSEQ_USE_FAR, KICKSEQ_USE_ORDER, KICKSEQ_USE_FLIP, KICKSEQ_USE_ROLL, KICKSEQ_USE_GATE, KICKSEQ_USE_CHANCE,
       KICKSEQ_USE_JITTER };
static uint32_t kickseq_random(uint32_t dice, uint32_t use, uint32_t i)
{
    uint32_t x = (dice + 1u) * 0x9E3779B1u ^ (use + 1u) * 0x85EBCA6Bu ^ (i + 1u) * 0xC2B2AE35u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return x >> 16;
}

/* loop `loop` (counted from PLAY, from 0) is a variation: VARY is not 0, and it is the last of its EVERY loops */
static int kickseq_varies(const uint8_t *value, uint32_t loop)
{
    uint32_t every = kickseq_every[kickseq_value(value, KICKSEQ_EVERY)];
    every = every ? every : 1u;
    return kickseq_value(value, KICKSEQ_VARY) && loop % every == every - 1u;
}
/* which variation a loop is: one of the 8 that come back, or (EVERY's last choice) the loop's own number, new each time */
static uint32_t kickseq_which(const uint8_t *value, uint32_t loop)
{
    uint32_t every = kickseq_every[kickseq_value(value, KICKSEQ_EVERY)];
    return every ? loop / every % KICKSEQ_LOOPS : loop;
}

/* who moves first among the h hits (1 or more), with BREAK above 0: the loop's last hit (rank 0), then the others in the DICE's order (ranks 1 .. h - 2: the lower number first, a tie
 * the lower hit first), then the first hit (rank h). first[k]: the k-th to move; rank[i]: hit i's. The middle ones sorted once, by their number and their place together (the number
 * above its four bits) */
static void kickseq_order(uint32_t dice, uint32_t h, uint8_t *first, uint8_t *rank)
{
    uint32_t key[KICKSEQ_STEPS_TOP], i, j;
    for (i = 1; i + 1u < h; i++) {              /* insertion: at most 14, in order of their number then of their place */
        uint32_t mine = kickseq_random(dice, KICKSEQ_USE_ORDER, i) << 4 | i;
        for (j = i - 1u; j > 0 && key[j - 1u] > mine; j--)
            key[j] = key[j - 1u];
        key[j] = mine;
    }
    for (i = 1; i + 1u < h; i++)
        first[i] = (uint8_t)(key[i - 1u] & 15u), rank[key[i - 1u] & 15u] = (uint8_t)i;
    first[0] = (uint8_t)(h - 1u), rank[h - 1u] = 0;     /* the last hit first (h 1: it is the first hit too) */
    first[h - 1u] = 0, rank[0] = (uint8_t)h;
}
/* how far hit i of h (its `rank`) is moved, in steps, early (-) or late: none until BREAK passes the step of its turn (the first hit's 96) */
static int32_t kickseq_moved(uint32_t dice, uint32_t i, uint32_t rank, uint32_t n, uint32_t h, uint32_t brk)
{
    uint32_t gap = n / h, far = gap > 1 ? gap - 1 : 1, start = !i ? 96u : rank * 96u / h;
    int32_t way, most;
    if (brk <= start)
        return 0;
    way = kickseq_random(dice, KICKSEQ_USE_SIGN, i) % 8u < 5u ? -1 : 1;
    most = 1 + (int32_t)(kickseq_random(dice, KICKSEQ_USE_FAR, i) % far);
    return way * ((most * (int32_t)(brk - start) + (int32_t)(127u - start) - 1) / (int32_t)(127u - start));
}
/* the base loop: HITS hits as far from each other as possible, then BREAK moves them off those places, one hit after the other: the ones that stay take their places first, then
 * the moved ones by who moves first (kickseq_order), a place that is taken sending the hit one step on, the way it goes. With BREAK 0 none moves */
static void kickseq_base(const uint8_t *value, uint8_t *cell)
{
    uint32_t n = kickseq_steps(value), h = kickseq_value(value, KICKSEQ_HITS), brk = kickseq_value(value, KICKSEQ_BREAK);
    uint32_t dice = kickseq_value(value, KICKSEQ_DICE), i, k;
    uint8_t first[KICKSEQ_STEPS_TOP], rank[KICKSEQ_STEPS_TOP];
    int32_t moved[KICKSEQ_STEPS_TOP];
    for (i = 0; i < KICKSEQ_STEPS_TOP; i++)
        cell[i] = 0;
    h = h > n ? n : h;
    if (!h)
        return;
    if (!brk) {                                 /* none moves: each on its place */
        for (i = 0; i < h; i++)
            cell[i * n / h] = 1;
        return;
    }
    kickseq_order(dice, h, first, rank);
    for (i = 0; i < h; i++) {
        moved[i] = kickseq_moved(dice, i, rank[i], n, h, brk);
        if (!moved[i])
            cell[i * n / h] = 1;
    }
    for (k = 0; k < h; k++) {                   /* the moved ones, by who moves first */
        uint32_t at;
        i = first[k];
        if (!moved[i])
            continue;
        at = (i * n / h + (uint32_t)(moved[i] + 16 * (int32_t)n)) % n;
        while (cell[at])
            at = (at + (moved[i] < 0 ? n - 1u : 1u)) % n;
        cell[at] = 1;
    }
}

/* the loop as it plays in loop `loop`: cell[0 .. 15], 1 where a step has a hit (before PROB), 0 elsewhere and from STEPS on */
static void kickseq_loop_cells(const uint8_t *value, uint32_t loop, uint8_t *base, uint8_t *cell)     /* the same from the base loop (kickseq_base; it is turned over) */
{
    uint32_t n = kickseq_steps(value), shift = kickseq_value(value, KICKSEQ_SHIFT) % n, i;
    if (kickseq_varies(value, loop)) {  /* VARY turns over up to a third of the steps, most of them near the loop's end */
        uint32_t which = kickseq_which(value, loop), dice = kickseq_value(value, KICKSEQ_DICE), f, flips = (kickseq_value(value, KICKSEQ_VARY) * n + 380u) / 381u;
        for (f = 0; f < flips; f++) {
            uint32_t a = kickseq_random(dice, KICKSEQ_USE_FLIP, which * 64u + f * 2u), b = kickseq_random(dice, KICKSEQ_USE_FLIP, which * 64u + f * 2u + 1u);
            uint32_t back = (a * b >> 16) * n >> 16;            /* 0 most often: the last step */
            if (back < n - 1u)
                base[n - 1u - back] ^= 1u;                      /* never the first step */
        }
    }
    for (i = 0; i < KICKSEQ_STEPS_TOP; i++)
        cell[i] = i < n ? base[(i + n - shift) % n] : 0;
}
static void kickseq_cells(const uint8_t *value, uint32_t loop, uint8_t *cell)
{
    uint8_t base[KICKSEQ_STEPS_TOP];
    kickseq_base(value, base);
    kickseq_loop_cells(value, loop, base, cell);
}

/* GATE as it is with no SPREAD, in 1/256 of a step: a hit by hand's, and the value line's */
static uint32_t kickseq_gate_q8(const uint8_t *value)
{
    return kickseq_value(value, KICKSEQ_GATE) * 256u / KICKSEQ_GATE_STEP;
}
/* 2^(k / 16) in 1/65536, k = 0 .. 16: between two of them a straight line is within 0.01 % */
static const uint32_t kickseq_pow2_table[17] = { 65536, 68438, 71468, 74632, 77936, 81386, 84990, 88752, 92682, 96785, 101070, 105545, 110218,
                                                 115098, 120194, 125515, 131072 };
/* `gate_q8` times 2^e, e in 1/32768 of an octave, -2 .. 2, within 2 % (and never less for a greater e) */
static uint32_t kickseq_gate_times_pow2(uint32_t gate_q8, int32_t e)
{
    int32_t whole = e >> 15;                    /* toward minus infinity, so the rest below is 0 .. 32767 */
    uint32_t rest = (uint32_t)e & 32767u, at = rest >> 11, along = rest & 2047u, line;
    line = kickseq_pow2_table[at] + (((kickseq_pow2_table[at + 1u] - kickseq_pow2_table[at]) * along) >> 11);
    line = whole < 0 ? line >> -whole : line << whole;
    return (gate_q8 * line) >> 16;
}
/* the most SPREAD moves a gate, in 1/32768 of an octave: 2 octaves at 127 */
static int32_t kickseq_spread_q15(const uint8_t *value)
{
    return (int32_t)(2u * kickseq_value(value, KICKSEQ_SPREAD) * 32768u / 127u);
}
/* the shortest and the longest gate SPREAD can give a step, in 1/256 of a step: both GATE's with SPREAD 0 */
static void kickseq_gate_range(const uint8_t *value, uint32_t *low_q8, uint32_t *high_q8)
{
    *low_q8 = kickseq_gate_times_pow2(kickseq_gate_q8(value), -kickseq_spread_q15(value));
    *high_q8 = kickseq_gate_times_pow2(kickseq_gate_q8(value), kickseq_spread_q15(value));
}
/* the most JITTER moves a hit each way, in 1/65536 of a step: 0 .. 32768 */
static uint32_t kickseq_jitter_q16(const uint8_t *value)
{
    return kickseq_value(value, KICKSEQ_JITTER) * 32768u / 127u;
}
/* SWING as the screen says it: 50 .. 75 % */
static uint32_t kickseq_swing_percent(const uint8_t *value)
{
    return 50u + (kickseq_value(value, KICKSEQ_SWING) * 25u + 63u) / 127u;
}

/* how many hits the step at `place` starts with ROLL: 1, 2, 3, 4, 6 or 8. The loop's last hit rolls first, then the others in the
 * DICE's order; a hit that rolls later needs more ROLL (in a variation, VARY / 2 more) to roll at all */
static uint32_t kickseq_roll_count(const uint8_t *value, uint32_t loop, const uint8_t *cell, uint32_t place)
{
    static const uint8_t dense[6] = { 1, 2, 3, 4, 6, 8 };
    uint32_t n = kickseq_steps(value), dice = kickseq_value(value, KICKSEQ_DICE), j, total = 0, seen = 0, rank = 0, start, at, mine;
    int32_t roll = (int32_t)kickseq_value(value, KICKSEQ_ROLL) + (kickseq_varies(value, loop) ? (int32_t)kickseq_value(value, KICKSEQ_VARY) / 2 : 0);
    for (j = 0; j < n; j++) {
        total += cell[j];
        seen += cell[j] && j <= place;
    }
    mine = kickseq_random(dice, KICKSEQ_USE_ROLL, place);
    for (j = 0; j < n && seen != total; j++)
        if (cell[j] && j != place) {
            uint32_t theirs = kickseq_random(dice, KICKSEQ_USE_ROLL, j);
            rank += theirs < mine || (theirs == mine && j < place);
        }
    rank = seen == total ? 0 : rank ? rank : 1u;
    start = rank * 96u / total;
    if (roll <= (int32_t)start)
        return 1u;
    at = 1u + (uint32_t)(roll - (int32_t)start) * 5u / (127u - start);
    return dense[at > 5u ? 5u : at];
}

/* hit j of d over a way of `span` steps, in 1/65536 of a step: j / d of the way, CURVE bending it (u + c u (1 - u), c = -1 .. 1) */
static int32_t kickseq_roll_at(const uint8_t *value, uint32_t j, uint32_t d, uint32_t span)
{
    uint32_t u = j * 65536u / d;
    int32_t bend = ((int32_t)((u * (65536u - u)) >> 16) * ((int32_t)kickseq_value(value, KICKSEQ_CURVE) - 64)) / 64;
    return (int32_t)(span * (uint32_t)((int32_t)u + bend));
}

/* the hits that step number `count` starts (counted from PLAY, from 0: its loop is count / STEPS, its place count % STEPS), in the order
 * of their times, KICKSEQ_ROLL_TOP at most; returns how many. None when its cell is empty or PROB leaves it out in this pass. With ROLL,
 * JITTER and SWING at 0 a step with a hit starts one hit, at 0 */
static int kickseq_plays(const uint8_t *value, uint32_t count)     /* PROB lets step number `count`'s hit play in this pass */
{
    uint32_t prob = kickseq_value(value, KICKSEQ_PROB);
    return prob >= 127u || kickseq_random(kickseq_value(value, KICKSEQ_DICE), KICKSEQ_USE_CHANCE, count) * 127u < prob << 16;
}
/* the hits of step number `count`, a step of the loop `cell` with a hit that plays and starts `d` hits (kickseq_roll_count): when, from its own start, and their gate */
static uint32_t kickseq_hits_at(const uint8_t *value, uint32_t count, const uint8_t *cell, uint32_t d, kickseq_hit_t *hit)
{
    uint32_t n = kickseq_steps(value), place = count % n, dice = kickseq_value(value, KICKSEQ_DICE), j, gap = 1u, gate_q8;
    int32_t late;
    while (gap < n && !cell[(place + gap) % n])
        gap++;
    late = (int32_t)((place & 1u) ? kickseq_value(value, KICKSEQ_SWING) * 32768u / 127u : 0u);
    late += ((int32_t)kickseq_jitter_q16(value) * ((int32_t)kickseq_random(dice, KICKSEQ_USE_JITTER, count) - 32768)) >> 15;
    gate_q8 = kickseq_gate_times_pow2(kickseq_gate_q8(value), (int32_t)kickseq_value(value, KICKSEQ_SPREAD) * 2
                                      * ((int32_t)kickseq_random(dice, KICKSEQ_USE_GATE, place) - 32768) / 127);
    for (j = 0; j < d; j++) {
        hit[j].at_q16 = late + kickseq_roll_at(value, j, d, gap < 2u ? gap : 2u);
        hit[j].gate_q8 = gate_q8;
    }
    return d;
}
static uint32_t kickseq_step_hits(const uint8_t *value, uint32_t count, kickseq_hit_t *hit)
{
    uint32_t n = kickseq_steps(value), loop = count / n, place = count % n;
    uint8_t cell[KICKSEQ_STEPS_TOP];
    kickseq_cells(value, loop, cell);
    if (!cell[place] || !kickseq_plays(value, count))
        return 0;
    return kickseq_hits_at(value, count, cell, kickseq_roll_count(value, loop, cell, place), hit);
}

/* what kickseq_run keeps of the loop from a step to the next (Kevin's D12, 2026-12-18: "Yes, fix it now": twelve SEQs that each worked out their loop again at each step took
 * thirty times a call's usual bank in the call where they all entered a step): the base loop, the loop's cells and each place's roll count, worked out again only when a value
 * they come from has changed (`base_of`, `loop_of`, `which`: those values, each in its bits, and 1; 0: none yet). The same results as kickseq_step_hits, to the bit: it is these
 * same functions, called when their values change */
typedef struct {
    uint32_t base_of;                   /* STEPS, HITS, BREAK and the DICE, as `base` came from them */
    uint32_t loop_of;                   /* VARY, SHIFT and ROLL and whether the loop is a variation, with base_of: as `cell` and `roll` came from them ... */
    uint32_t which;                     /* ... and which variation it is (kickseq_which), 0 when it is none */
    uint16_t rolled;                    /* the places whose roll count is in `roll`, a bit each */
    uint8_t base[KICKSEQ_STEPS_TOP], cell[KICKSEQ_STEPS_TOP], roll[KICKSEQ_STEPS_TOP];
} kickseq_kept_t;
_Static_assert(KICKSEQ_STEPS_TOP <= 16u, "a place's bit in `rolled`");
static void kickseq_keep_loop(kickseq_kept_t *kept, const uint8_t *value, uint32_t loop)     /* the base and the cells of loop `loop`, kept or worked out again */
{
    uint32_t base_of = 1u | kickseq_steps(value) << 1 | kickseq_value(value, KICKSEQ_HITS) << 6 | kickseq_value(value, KICKSEQ_BREAK) << 11
                       | kickseq_value(value, KICKSEQ_DICE) << 18;
    uint32_t varies = (uint32_t)kickseq_varies(value, loop), which = varies ? kickseq_which(value, loop) : 0u;
    uint32_t loop_of = 1u | kickseq_value(value, KICKSEQ_VARY) << 1 | kickseq_value(value, KICKSEQ_SHIFT) << 8 | kickseq_value(value, KICKSEQ_ROLL) << 12 | varies << 19;
    if (kept->base_of != base_of) {
        kickseq_base(value, kept->base);
        kept->base_of = base_of;
        kept->loop_of = 0;
    }
    if (kept->loop_of != loop_of || kept->which != which) {
        uint8_t base[KICKSEQ_STEPS_TOP];
        uint32_t i;
        for (i = 0; i < KICKSEQ_STEPS_TOP; i++)
            base[i] = kept->base[i];
        kickseq_loop_cells(value, loop, base, kept->cell);
        kept->loop_of = loop_of;
        kept->which = which;
        kept->rolled = 0;
    }
}
/* kickseq_step_hits, with the loop kept (`kept`) */
static uint32_t kickseq_step_kept(kickseq_kept_t *kept, const uint8_t *value, uint32_t count, kickseq_hit_t *hit)
{
    uint32_t n = kickseq_steps(value), loop = count / n, place = count % n;
    kickseq_keep_loop(kept, value, loop);
    if (!kept->cell[place] || !kickseq_plays(value, count))
        return 0;
    if (!(kept->rolled >> place & 1u)) {
        kept->roll[place] = (uint8_t)kickseq_roll_count(value, loop, kept->cell, place);
        kept->rolled = (uint16_t)(kept->rolled | 1u << place);
    }
    return kickseq_hits_at(value, count, kept->cell, kept->roll[place], hit);
}

/* a hit that waits for its time: due, in 1/65536 of a step from the clock at the last call's end, and its gate */
typedef struct { uint32_t due, gate_q8; } kickseq_wait_t;
#define KICKSEQ_WAITING 24u             /* room for 3 steps of 8 hits */
#define KICKSEQ_JUMP 0x40000u           /* a clock that moves 4 steps or more in a call (or back) has been set: it starts nothing */

/* what the sequencer keeps from a call to the next. `count` and `frames_a_step` are for the screen and the glue: the step it is in now,
 * counted from PLAY, and a step's length in frames at the clock's speed in the last call (0 before the first call) */
typedef struct {
    uint32_t count;
    uint32_t frames_a_step;
    uint32_t beats, clock_phase;                /* the clock at the last call's end */
    uint32_t early;                             /* 1 + the step whose early hits are in the queue already, 0: none */
    kickseq_kept_t kept;                        /* its loop, from a step to the next (kickseq_step_kept) */
    uint8_t moving;                             /* 0 from kickseq_rest: the clock was at 0 at this call's start */
    uint8_t per;                                /* the steps a beat of the last call */
    uint8_t waiting;                            /* hits in wait[] */
    kickseq_wait_t wait[KICKSEQ_WAITING];
} kickseq_t;

static void kickseq_rest(kickseq_t *seq)        /* at a start, and at STOP's reset: PLAY then starts on the first step */
{
    uint32_t k;
    seq->count = seq->frames_a_step = seq->beats = seq->clock_phase = seq->early = 0;
    seq->moving = seq->per = seq->waiting = 0;
    seq->kept = (kickseq_kept_t){ 0 };
    for (k = 0; k < KICKSEQ_WAITING; k++)
        seq->wait[k].due = seq->wait[k].gate_q8 = 0;
}

/* where a clock is in steps of `per` a beat: the whole steps, and the part of the next in 1/65536 */
static void kickseq_where(uint32_t per, uint32_t beats, uint32_t clock_phase, uint32_t *step, uint32_t *q16)
{
    uint32_t over = ((clock_phase >> 16) * per + (((clock_phase & 0xFFFFu) * per) >> 16)) >> 16;      /* whole steps in this beat */
    *step = beats * per + over;
    *q16 = (clock_phase * per) >> 16;
}

/* a gate of `gate_q8` (1/256 of a step) in frames, when a step is `frames_a_step` long: no 64-bit product */
static uint32_t kickseq_frames(uint32_t gate_q8, uint32_t frames_a_step)
{
    return (gate_q8 >> 8) * frames_a_step + (((gate_q8 & 255u) * frames_a_step) >> 8);
}

/* a new DIVISION: what waits keeps its time (and its gate's), so its steps are counted again */
static void kickseq_rescale(kickseq_t *seq, uint32_t per)
{
    uint32_t k;
    for (k = 0; k < seq->waiting; k++) {
        seq->wait[k].due = seq->wait[k].due * per / seq->per;
        seq->wait[k].gate_q8 = seq->wait[k].gate_q8 * per / seq->per;
    }
}

/* put `n` hits in the queue: their times from the start of the call, `offset` for the step's start, and `shift` taken off each time */
static void kickseq_put(kickseq_t *seq, const kickseq_hit_t *hit, uint32_t n, int32_t shift, uint32_t offset)
{
    uint32_t j;
    for (j = 0; j < n && seq->waiting < KICKSEQ_WAITING; j++, seq->waiting++) {
        seq->wait[seq->waiting].due = offset + (uint32_t)(hit[j].at_q16 - shift);
        seq->wait[seq->waiting].gate_q8 = hit[j].gate_q8;
    }
}

/* the clock goes over the start of step `step`, `offset` into the call: its hits wait for their times, but those of a step that is
 * early (its first hit before its start: JITTER) were put in when the step before began, and the step after, if it is early, goes in now.
 * `fresh`: the first step after a rest, which starts with its first hit */
static void kickseq_enter(kickseq_t *seq, const uint8_t *value, uint32_t step, uint32_t offset, int fresh)
{
    kickseq_hit_t hit[KICKSEQ_ROLL_TOP];
    uint32_t n;
    if (seq->early == step + 1u) {
        seq->early = 0;
    } else if ((n = kickseq_step_kept(&seq->kept, value, step, hit)) != 0) {
        /* early now, though it was not before: it starts at its own start, its hits as far from each other as they were */
        kickseq_put(seq, hit, n, fresh || hit[0].at_q16 < 0 ? hit[0].at_q16 : 0, offset);
    }
    if (!kickseq_value(value, KICKSEQ_JITTER))  /* only JITTER makes a step early: with none, the next step is not worked out here */
        return;
    n = kickseq_step_kept(&seq->kept, value, step + 1u, hit);
    if (n && hit[0].at_q16 < 0) {
        kickseq_put(seq, hit, n, 0, offset + 65536u);
        seq->early = step + 2u;
    }
}

/* the time of the call's frames: the waiting hit that is due first, if it is due in the call, goes out (its frame; its gate in *gate_q8);
 * every other time moves on by the call, and those that were due in it wait for the next call's frame 0 */
static int32_t kickseq_fire(kickseq_t *seq, uint32_t moved, uint32_t frames, uint32_t *gate_q8)
{
    uint32_t k, first = KICKSEQ_WAITING, due = 0;
    int32_t at = KICKSEQ_NO_HIT;
    for (k = 0; k < seq->waiting; k++)
        if (seq->wait[k].due < moved && (first == KICKSEQ_WAITING || seq->wait[k].due < seq->wait[first].due))
            first = k;
    if (first < KICKSEQ_WAITING) {
        due = seq->wait[first].due;
        at = (int32_t)(due * frames / moved);
        *gate_q8 = seq->wait[first].gate_q8;
        for (k = first; k + 1u < seq->waiting; k++)
            seq->wait[k] = seq->wait[k + 1u];
        seq->waiting--;
    }
    for (k = 0; k < seq->waiting; k++)
        seq->wait[k].due = seq->wait[k].due > moved ? seq->wait[k].due - moved : 0;
    return at;
}

/* One call of `frames` frames (256 at most). `beats` and `clock_phase` (2^32 a beat): the bank's clock at this call's END (drone_bank_run
 * has run). `value`: the fifteen values as they are in this call, the twelve knobs with what the bank adds, whole numbers. Returns the
 * frame of this call (0 .. frames - 1) where the kick is hit, or KICKSEQ_NO_HIT, and for a hit writes *hold: how long its body holds, in
 * frames. One hit a call at most: a second one that falls in the same call is at the next call's first frame. After kickseq_rest the
 * clock is taken to have been at 0 at the call's start, so the first step's hit (JITTER or not) is at frame 0. A step's hit, with JITTER
 * and SWING at 0, is at the frame where the clock goes over the step's start, within one frame. A new DIVISION moves no hit that waits */
static int32_t kickseq_run(kickseq_t *seq, const uint8_t *value, uint32_t beats, uint32_t clock_phase, uint32_t frames, uint32_t *hold)
{
    uint32_t per = kickseq_per_beat[kickseq_value(value, KICKSEQ_DIVISION)];
    uint32_t step, q16, last_step = 0, last_q16 = 0, moved, gate_q8 = 0;
    int32_t hit_at = KICKSEQ_NO_HIT;
    kickseq_where(per, beats, clock_phase, &step, &q16);
    if (seq->moving) {
        kickseq_where(per, seq->beats, seq->clock_phase, &last_step, &last_q16);      /* the clock before, in this DIVISION's steps */
        if (seq->per != per) {
            kickseq_rescale(seq, per);
            seq->early = seq->early ? last_step + 2u : 0u;
        }
    }
    moved = ((step - last_step) << 16) + q16 - last_q16;
    moved = moved < KICKSEQ_JUMP ? moved : 0;
    if (moved)
        seq->frames_a_step = (frames << 16) / moved;
    if (!seq->moving)
        kickseq_enter(seq, value, 0u, 0u, 1);
    if (moved) {
        uint32_t entered;
        for (entered = last_step + 1u; entered <= step; entered++)
            kickseq_enter(seq, value, entered, ((entered - last_step) << 16) - last_q16, 0);
    }
    if (seq->waiting && moved) {
        hit_at = kickseq_fire(seq, moved, frames, &gate_q8);
        if (hit_at != KICKSEQ_NO_HIT)
            *hold = kickseq_frames(gate_q8, seq->frames_a_step);
    }
    seq->count = step;
    seq->beats = beats;
    seq->clock_phase = clock_phase;
    seq->per = (uint8_t)per;
    seq->moving = 1;
    return hit_at;
}

/* a hit by hand's hold, in frames: GATE at the clock's speed now */
static uint32_t kickseq_gate_frames(const kickseq_t *seq, const uint8_t *value)
{
    return kickseq_frames(kickseq_gate_q8(value), seq->frames_a_step);
}

#endif

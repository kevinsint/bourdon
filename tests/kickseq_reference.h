/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* app/kickseq.h as it was before its loop was kept from step to step (e9a0703, Kevin's D12 of 2026-12-18: "Yes, fix it now"), every name with kickseq_ref_ / KICKSEQ_REF_:
 * the law of layouts 15 to 29, which layout 30 (seqlaw.h) replaced. Not the engine's: a frozen copy, which tests/store_test.c reads (the frozen places and starts of layout 29, and Kevin's
 * patterns' hits old against new) and tests/seqlaw_test.c too (its random numbers, the demo's) */
#ifndef KICKSEQ_REFERENCE_H
#define KICKSEQ_REFERENCE_H

#include <stdint.h>
#include "params.h"

enum { KICKSEQ_REF_HITS, KICKSEQ_REF_BREAK, KICKSEQ_REF_ROLL, KICKSEQ_REF_GATE,         /* layer 1 */
       KICKSEQ_REF_VARY, KICKSEQ_REF_PROB, KICKSEQ_REF_JITTER, KICKSEQ_REF_SWING,       /* layer 2 */
       KICKSEQ_REF_STEPS, KICKSEQ_REF_SHIFT, KICKSEQ_REF_CURVE, KICKSEQ_REF_SPREAD,     /* layer 3 */
       KICKSEQ_REF_NKNOB,                                                   /* the twelve that a knob holds and an LFO can move */
       KICKSEQ_REF_DIVISION = KICKSEQ_REF_NKNOB, KICKSEQ_REF_EVERY, KICKSEQ_REF_DICE, KICKSEQ_REF_NVALUE };

#define KICKSEQ_REF_STEPS_TOP 16u
#define KICKSEQ_REF_DIVISIONS 6u
#define KICKSEQ_REF_EVERIES 5u
#define KICKSEQ_REF_LOOPS 8u                /* the variations that come back, one after the other */
#define KICKSEQ_REF_GATE_STEP 16u           /* GATE: so many of the knob's places are one step */
#define KICKSEQ_REF_ROLL_TOP 8u             /* the most hits a step starts */
#define KICKSEQ_REF_NO_HIT (-1)

/* each value's top, what a click moves it, and its value at power-on. At power-on HITS is 0: the kick is silent until HITS is turned
 * (as its TRIG was OFF). STEPS is 1 or more: a 0 is taken as 1 */
static const param_spec_t kickseq_ref_spec[KICKSEQ_REF_NVALUE] = {
    [KICKSEQ_REF_HITS] = { KICKSEQ_REF_STEPS_TOP, 1, 0 }, [KICKSEQ_REF_BREAK] = { 127, 4, 0 }, [KICKSEQ_REF_ROLL] = { 127, 4, 0 }, [KICKSEQ_REF_GATE] = { 127, 4, 0 },
    [KICKSEQ_REF_VARY] = { 127, 4, 0 }, [KICKSEQ_REF_PROB] = { 127, 4, 127 }, [KICKSEQ_REF_JITTER] = { 127, 4, 0 }, [KICKSEQ_REF_SWING] = { 127, 4, 0 },
    [KICKSEQ_REF_STEPS] = { KICKSEQ_REF_STEPS_TOP, 1, KICKSEQ_REF_STEPS_TOP }, [KICKSEQ_REF_SHIFT] = { KICKSEQ_REF_STEPS_TOP - 1u, 1, 0 },
    [KICKSEQ_REF_CURVE] = { 127, 4, 64 }, [KICKSEQ_REF_SPREAD] = { 127, 4, 0 },
    [KICKSEQ_REF_DIVISION] = { KICKSEQ_REF_DIVISIONS - 1u, 1, 3 },             /* 1/16 */
    [KICKSEQ_REF_EVERY] = { KICKSEQ_REF_EVERIES - 1u, 1, 1 },                  /* every 4 loops */
    [KICKSEQ_REF_DICE] = { 127, 1, 0 },
};
static const uint8_t kickseq_ref_per_beat[KICKSEQ_REF_DIVISIONS] = { 1, 2, 3, 4, 6, 8 };       /* DIVISION: steps a beat (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32) */
static const uint8_t kickseq_ref_every[KICKSEQ_REF_EVERIES] = { 8, 4, 2, 1, 0 };               /* EVERY: so many loops; 0: every loop, a new variation each time */

/* a hit that a step starts: when, from the step's own start in 1/65536 of a step (below 0: before it, JITTER; never below -32768, and
 * under 3 steps), and its gate in 1/256 of a step */
typedef struct { int32_t at_q16; uint32_t gate_q8; } kickseq_ref_hit_t;

static uint32_t kickseq_ref_value(const uint8_t *value, uint32_t which)     /* a value kept in its range */
{
    return value[which] > kickseq_ref_spec[which].top ? kickseq_ref_spec[which].top : value[which];
}
static uint32_t kickseq_ref_steps(const uint8_t *value)     /* the loop's length, 1 .. 16 */
{
    uint32_t steps = kickseq_ref_value(value, KICKSEQ_REF_STEPS);
    return steps ? steps : 1u;
}

/* every choice "the DICE's": 0 .. 65535, the same for the same three. `use` tells what the number is for, `i` which one of its kind */
enum { KICKSEQ_REF_USE_SIGN, KICKSEQ_REF_USE_FAR, KICKSEQ_REF_USE_ORDER, KICKSEQ_REF_USE_FLIP, KICKSEQ_REF_USE_ROLL, KICKSEQ_REF_USE_GATE, KICKSEQ_REF_USE_CHANCE,
       KICKSEQ_REF_USE_JITTER };
static uint32_t kickseq_ref_random(uint32_t dice, uint32_t use, uint32_t i)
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
static int kickseq_ref_varies(const uint8_t *value, uint32_t loop)
{
    uint32_t every = kickseq_ref_every[kickseq_ref_value(value, KICKSEQ_REF_EVERY)];
    every = every ? every : 1u;
    return kickseq_ref_value(value, KICKSEQ_REF_VARY) && loop % every == every - 1u;
}
/* which variation a loop is: one of the 8 that come back, or (EVERY's last choice) the loop's own number, new each time */
static uint32_t kickseq_ref_which(const uint8_t *value, uint32_t loop)
{
    uint32_t every = kickseq_ref_every[kickseq_ref_value(value, KICKSEQ_REF_EVERY)];
    return every ? loop / every % KICKSEQ_REF_LOOPS : loop;
}

/* the base loop: HITS hits as far from each other as possible, then BREAK moves them off those places, one hit after the other */
static void kickseq_ref_base(const uint8_t *value, uint8_t *cell)
{
    uint32_t n = kickseq_ref_steps(value), h = kickseq_ref_value(value, KICKSEQ_REF_HITS), brk = kickseq_ref_value(value, KICKSEQ_REF_BREAK);
    uint32_t dice = kickseq_ref_value(value, KICKSEQ_REF_DICE), i, j, rank[KICKSEQ_REF_STEPS_TOP], order[KICKSEQ_REF_STEPS_TOP];
    int32_t moved[KICKSEQ_REF_STEPS_TOP];
    for (i = 0; i < KICKSEQ_REF_STEPS_TOP; i++)
        cell[i] = 0;
    h = h > n ? n : h;
    for (i = 0; i < h; i++)             /* the DICE's number for each hit, once: the order is a compare of two of them */
        order[i] = kickseq_ref_random(dice, KICKSEQ_REF_USE_ORDER, i);
    for (i = 0; i < h; i++) {           /* who moves first: the last hit, then the DICE's order, then the first hit */
        rank[i] = 0;
        for (j = 1; j + 1 < h; j++)
            rank[i] += i && i + 1 < h && (order[j] < order[i] || (order[j] == order[i] && j < i));
        rank[i] = !i ? h : i + 1 == h ? 0 : 1 + rank[i];
    }
    for (i = 0; i < h; i++) {           /* how far each one is moved now, in steps, early (-) or late */
        uint32_t gap = n / h, far = gap > 1 ? gap - 1 : 1, start = !i ? 96u : rank[i] * 96u / h;
        int32_t way = kickseq_ref_random(dice, KICKSEQ_REF_USE_SIGN, i) % 8u < 5u ? -1 : 1;
        int32_t most = 1 + (int32_t)(kickseq_ref_random(dice, KICKSEQ_REF_USE_FAR, i) % far);
        moved[i] = brk > start ? way * ((most * (int32_t)(brk - start) + (int32_t)(127u - start) - 1) / (int32_t)(127u - start)) : 0;
        if (!moved[i])
            cell[i * n / h] = 1;        /* the hits that stay take their places first */
    }
    for (j = 0; j <= h; j++)            /* then the moved ones, by who moves first: a place that is taken sends the hit one step on */
        for (i = 0; i < h; i++) {
            uint32_t at = (i * n / h + (uint32_t)(moved[i] + 16 * (int32_t)n)) % n;
            if (!moved[i] || rank[i] != j)
                continue;
            while (cell[at])
                at = (at + (moved[i] < 0 ? n - 1u : 1u)) % n;
            cell[at] = 1;
        }
}

/* the loop as it plays in loop `loop`: cell[0 .. 15], 1 where a step has a hit (before PROB), 0 elsewhere and from STEPS on */
static void kickseq_ref_cells(const uint8_t *value, uint32_t loop, uint8_t *cell)
{
    uint32_t n = kickseq_ref_steps(value), shift = kickseq_ref_value(value, KICKSEQ_REF_SHIFT) % n, i;
    uint8_t base[KICKSEQ_REF_STEPS_TOP];
    kickseq_ref_base(value, base);
    if (kickseq_ref_varies(value, loop)) {  /* VARY turns over up to a third of the steps, most of them near the loop's end */
        uint32_t which = kickseq_ref_which(value, loop), dice = kickseq_ref_value(value, KICKSEQ_REF_DICE), f, flips = (kickseq_ref_value(value, KICKSEQ_REF_VARY) * n + 380u) / 381u;
        for (f = 0; f < flips; f++) {
            uint32_t a = kickseq_ref_random(dice, KICKSEQ_REF_USE_FLIP, which * 64u + f * 2u), b = kickseq_ref_random(dice, KICKSEQ_REF_USE_FLIP, which * 64u + f * 2u + 1u);
            uint32_t back = (a * b >> 16) * n >> 16;            /* 0 most often: the last step */
            if (back < n - 1u)
                base[n - 1u - back] ^= 1u;                      /* never the first step */
        }
    }
    for (i = 0; i < KICKSEQ_REF_STEPS_TOP; i++)
        cell[i] = i < n ? base[(i + n - shift) % n] : 0;
}

/* GATE as it is with no SPREAD, in 1/256 of a step: a hit by hand's, and the value line's */
static uint32_t kickseq_ref_gate_q8(const uint8_t *value)
{
    return kickseq_ref_value(value, KICKSEQ_REF_GATE) * 256u / KICKSEQ_REF_GATE_STEP;
}
/* 2^(k / 16) in 1/65536, k = 0 .. 16: between two of them a straight line is within 0.01 % */
static const uint32_t kickseq_ref_pow2_table[17] = { 65536, 68438, 71468, 74632, 77936, 81386, 84990, 88752, 92682, 96785, 101070, 105545, 110218,
                                                 115098, 120194, 125515, 131072 };
/* `gate_q8` times 2^e, e in 1/32768 of an octave, -2 .. 2, within 2 % (and never less for a greater e) */
static uint32_t kickseq_ref_gate_times_pow2(uint32_t gate_q8, int32_t e)
{
    int32_t whole = e >> 15;                    /* toward minus infinity, so the rest below is 0 .. 32767 */
    uint32_t rest = (uint32_t)e & 32767u, at = rest >> 11, along = rest & 2047u, line;
    line = kickseq_ref_pow2_table[at] + (((kickseq_ref_pow2_table[at + 1u] - kickseq_ref_pow2_table[at]) * along) >> 11);
    line = whole < 0 ? line >> -whole : line << whole;
    return (gate_q8 * line) >> 16;
}
/* the most SPREAD moves a gate, in 1/32768 of an octave: 2 octaves at 127 */
static int32_t kickseq_ref_spread_q15(const uint8_t *value)
{
    return (int32_t)(2u * kickseq_ref_value(value, KICKSEQ_REF_SPREAD) * 32768u / 127u);
}
/* the shortest and the longest gate SPREAD can give a step, in 1/256 of a step: both GATE's with SPREAD 0 */
static void kickseq_ref_gate_range(const uint8_t *value, uint32_t *low_q8, uint32_t *high_q8)
{
    *low_q8 = kickseq_ref_gate_times_pow2(kickseq_ref_gate_q8(value), -kickseq_ref_spread_q15(value));
    *high_q8 = kickseq_ref_gate_times_pow2(kickseq_ref_gate_q8(value), kickseq_ref_spread_q15(value));
}
/* the most JITTER moves a hit each way, in 1/65536 of a step: 0 .. 32768 */
static uint32_t kickseq_ref_jitter_q16(const uint8_t *value)
{
    return kickseq_ref_value(value, KICKSEQ_REF_JITTER) * 32768u / 127u;
}
/* SWING as the screen says it: 50 .. 75 % */
static uint32_t kickseq_ref_swing_percent(const uint8_t *value)
{
    return 50u + (kickseq_ref_value(value, KICKSEQ_REF_SWING) * 25u + 63u) / 127u;
}

/* how many hits the step at `place` starts with ROLL: 1, 2, 3, 4, 6 or 8. The loop's last hit rolls first, then the others in the
 * DICE's order; a hit that rolls later needs more ROLL (in a variation, VARY / 2 more) to roll at all */
static uint32_t kickseq_ref_roll_count(const uint8_t *value, uint32_t loop, const uint8_t *cell, uint32_t place)
{
    static const uint8_t dense[6] = { 1, 2, 3, 4, 6, 8 };
    uint32_t n = kickseq_ref_steps(value), dice = kickseq_ref_value(value, KICKSEQ_REF_DICE), j, total = 0, seen = 0, rank = 0, start, at, mine;
    int32_t roll = (int32_t)kickseq_ref_value(value, KICKSEQ_REF_ROLL) + (kickseq_ref_varies(value, loop) ? (int32_t)kickseq_ref_value(value, KICKSEQ_REF_VARY) / 2 : 0);
    for (j = 0; j < n; j++) {
        total += cell[j];
        seen += cell[j] && j <= place;
    }
    mine = kickseq_ref_random(dice, KICKSEQ_REF_USE_ROLL, place);
    for (j = 0; j < n && seen != total; j++)
        if (cell[j] && j != place) {
            uint32_t theirs = kickseq_ref_random(dice, KICKSEQ_REF_USE_ROLL, j);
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
static int32_t kickseq_ref_roll_at(const uint8_t *value, uint32_t j, uint32_t d, uint32_t span)
{
    uint32_t u = j * 65536u / d;
    int32_t bend = ((int32_t)((u * (65536u - u)) >> 16) * ((int32_t)kickseq_ref_value(value, KICKSEQ_REF_CURVE) - 64)) / 64;
    return (int32_t)(span * (uint32_t)((int32_t)u + bend));
}

/* the hits that step number `count` starts (counted from PLAY, from 0: its loop is count / STEPS, its place count % STEPS), in the order
 * of their times, KICKSEQ_REF_ROLL_TOP at most; returns how many. None when its cell is empty or PROB leaves it out in this pass. With ROLL,
 * JITTER and SWING at 0 a step with a hit starts one hit, at 0 */
static uint32_t kickseq_ref_step_hits(const uint8_t *value, uint32_t count, kickseq_ref_hit_t *hit)
{
    uint32_t n = kickseq_ref_steps(value), loop = count / n, place = count % n, dice = kickseq_ref_value(value, KICKSEQ_REF_DICE), prob = kickseq_ref_value(value, KICKSEQ_REF_PROB);
    uint32_t d, j, gap = 1u, gate_q8;
    int32_t late;
    uint8_t cell[KICKSEQ_REF_STEPS_TOP];
    kickseq_ref_cells(value, loop, cell);
    if (!cell[place])
        return 0;
    if (prob < 127u && kickseq_ref_random(dice, KICKSEQ_REF_USE_CHANCE, count) * 127u >= prob << 16)
        return 0;
    d = kickseq_ref_roll_count(value, loop, cell, place);
    while (gap < n && !cell[(place + gap) % n])
        gap++;
    late = (int32_t)((place & 1u) ? kickseq_ref_value(value, KICKSEQ_REF_SWING) * 32768u / 127u : 0u);
    late += ((int32_t)kickseq_ref_jitter_q16(value) * ((int32_t)kickseq_ref_random(dice, KICKSEQ_REF_USE_JITTER, count) - 32768)) >> 15;
    gate_q8 = kickseq_ref_gate_times_pow2(kickseq_ref_gate_q8(value), (int32_t)kickseq_ref_value(value, KICKSEQ_REF_SPREAD) * 2
                                      * ((int32_t)kickseq_ref_random(dice, KICKSEQ_REF_USE_GATE, place) - 32768) / 127);
    for (j = 0; j < d; j++) {
        hit[j].at_q16 = late + kickseq_ref_roll_at(value, j, d, gap < 2u ? gap : 2u);
        hit[j].gate_q8 = gate_q8;
    }
    return d;
}

/* a hit that waits for its time: due, in 1/65536 of a step from the clock at the last call's end, and its gate */
typedef struct { uint32_t due, gate_q8; } kickseq_ref_wait_t;
#define KICKSEQ_REF_WAITING 24u             /* room for 3 steps of 8 hits */
#define KICKSEQ_REF_JUMP 0x40000u           /* a clock that moves 4 steps or more in a call (or back) has been set: it starts nothing */

/* what the sequencer keeps from a call to the next. `count` and `frames_a_step` are for the screen and the glue: the step it is in now,
 * counted from PLAY, and a step's length in frames at the clock's speed in the last call (0 before the first call) */
typedef struct {
    uint32_t count;
    uint32_t frames_a_step;
    uint32_t beats, clock_phase;                /* the clock at the last call's end */
    uint32_t early;                             /* 1 + the step whose early hits are in the queue already, 0: none */
    uint8_t moving;                             /* 0 from kickseq_ref_rest: the clock was at 0 at this call's start */
    uint8_t per;                                /* the steps a beat of the last call */
    uint8_t waiting;                            /* hits in wait[] */
    kickseq_ref_wait_t wait[KICKSEQ_REF_WAITING];
} kickseq_ref_t;

static void kickseq_ref_rest(kickseq_ref_t *seq)        /* at a start, and at STOP's reset: PLAY then starts on the first step */
{
    uint32_t k;
    seq->count = seq->frames_a_step = seq->beats = seq->clock_phase = seq->early = 0;
    seq->moving = seq->per = seq->waiting = 0;
    for (k = 0; k < KICKSEQ_REF_WAITING; k++)
        seq->wait[k].due = seq->wait[k].gate_q8 = 0;
}

/* where a clock is in steps of `per` a beat: the whole steps, and the part of the next in 1/65536 */
static void kickseq_ref_where(uint32_t per, uint32_t beats, uint32_t clock_phase, uint32_t *step, uint32_t *q16)
{
    uint32_t over = ((clock_phase >> 16) * per + (((clock_phase & 0xFFFFu) * per) >> 16)) >> 16;      /* whole steps in this beat */
    *step = beats * per + over;
    *q16 = (clock_phase * per) >> 16;
}

/* a gate of `gate_q8` (1/256 of a step) in frames, when a step is `frames_a_step` long: no 64-bit product */
static uint32_t kickseq_ref_frames(uint32_t gate_q8, uint32_t frames_a_step)
{
    return (gate_q8 >> 8) * frames_a_step + (((gate_q8 & 255u) * frames_a_step) >> 8);
}

/* a new DIVISION: what waits keeps its time (and its gate's), so its steps are counted again */
static void kickseq_ref_rescale(kickseq_ref_t *seq, uint32_t per)
{
    uint32_t k;
    for (k = 0; k < seq->waiting; k++) {
        seq->wait[k].due = seq->wait[k].due * per / seq->per;
        seq->wait[k].gate_q8 = seq->wait[k].gate_q8 * per / seq->per;
    }
}

/* put `n` hits in the queue: their times from the start of the call, `offset` for the step's start, and `shift` taken off each time */
static void kickseq_ref_put(kickseq_ref_t *seq, const kickseq_ref_hit_t *hit, uint32_t n, int32_t shift, uint32_t offset)
{
    uint32_t j;
    for (j = 0; j < n && seq->waiting < KICKSEQ_REF_WAITING; j++, seq->waiting++) {
        seq->wait[seq->waiting].due = offset + (uint32_t)(hit[j].at_q16 - shift);
        seq->wait[seq->waiting].gate_q8 = hit[j].gate_q8;
    }
}

/* the clock goes over the start of step `step`, `offset` into the call: its hits wait for their times, but those of a step that is
 * early (its first hit before its start: JITTER) were put in when the step before began, and the step after, if it is early, goes in now.
 * `fresh`: the first step after a rest, which starts with its first hit */
static void kickseq_ref_enter(kickseq_ref_t *seq, const uint8_t *value, uint32_t step, uint32_t offset, int fresh)
{
    kickseq_ref_hit_t hit[KICKSEQ_REF_ROLL_TOP];
    uint32_t n;
    if (seq->early == step + 1u) {
        seq->early = 0;
    } else if ((n = kickseq_ref_step_hits(value, step, hit)) != 0) {
        /* early now, though it was not before: it starts at its own start, its hits as far from each other as they were */
        kickseq_ref_put(seq, hit, n, fresh || hit[0].at_q16 < 0 ? hit[0].at_q16 : 0, offset);
    }
    if (!kickseq_ref_value(value, KICKSEQ_REF_JITTER))  /* only JITTER makes a step early: with none, the next step is not worked out here */
        return;
    n = kickseq_ref_step_hits(value, step + 1u, hit);
    if (n && hit[0].at_q16 < 0) {
        kickseq_ref_put(seq, hit, n, 0, offset + 65536u);
        seq->early = step + 2u;
    }
}

/* the time of the call's frames: the waiting hit that is due first, if it is due in the call, goes out (its frame; its gate in *gate_q8);
 * every other time moves on by the call, and those that were due in it wait for the next call's frame 0 */
static int32_t kickseq_ref_fire(kickseq_ref_t *seq, uint32_t moved, uint32_t frames, uint32_t *gate_q8)
{
    uint32_t k, first = KICKSEQ_REF_WAITING, due = 0;
    int32_t at = KICKSEQ_REF_NO_HIT;
    for (k = 0; k < seq->waiting; k++)
        if (seq->wait[k].due < moved && (first == KICKSEQ_REF_WAITING || seq->wait[k].due < seq->wait[first].due))
            first = k;
    if (first < KICKSEQ_REF_WAITING) {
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
 * frame of this call (0 .. frames - 1) where the kick is hit, or KICKSEQ_REF_NO_HIT, and for a hit writes *hold: how long its body holds, in
 * frames. One hit a call at most: a second one that falls in the same call is at the next call's first frame. After kickseq_ref_rest the
 * clock is taken to have been at 0 at the call's start, so the first step's hit (JITTER or not) is at frame 0. A step's hit, with JITTER
 * and SWING at 0, is at the frame where the clock goes over the step's start, within one frame. A new DIVISION moves no hit that waits */
static int32_t kickseq_ref_run(kickseq_ref_t *seq, const uint8_t *value, uint32_t beats, uint32_t clock_phase, uint32_t frames, uint32_t *hold)
{
    uint32_t per = kickseq_ref_per_beat[kickseq_ref_value(value, KICKSEQ_REF_DIVISION)];
    uint32_t step, q16, last_step = 0, last_q16 = 0, moved, gate_q8 = 0;
    int32_t hit_at = KICKSEQ_REF_NO_HIT;
    kickseq_ref_where(per, beats, clock_phase, &step, &q16);
    if (seq->moving) {
        kickseq_ref_where(per, seq->beats, seq->clock_phase, &last_step, &last_q16);      /* the clock before, in this DIVISION's steps */
        if (seq->per != per) {
            kickseq_ref_rescale(seq, per);
            seq->early = seq->early ? last_step + 2u : 0u;
        }
    }
    moved = ((step - last_step) << 16) + q16 - last_q16;
    moved = moved < KICKSEQ_REF_JUMP ? moved : 0;
    if (moved)
        seq->frames_a_step = (frames << 16) / moved;
    if (!seq->moving)
        kickseq_ref_enter(seq, value, 0u, 0u, 1);
    if (moved) {
        uint32_t entered;
        for (entered = last_step + 1u; entered <= step; entered++)
            kickseq_ref_enter(seq, value, entered, ((entered - last_step) << 16) - last_q16, 0);
    }
    if (seq->waiting && moved) {
        hit_at = kickseq_ref_fire(seq, moved, frames, &gate_q8);
        if (hit_at != KICKSEQ_REF_NO_HIT)
            *hold = kickseq_ref_frames(gate_q8, seq->frames_a_step);
    }
    seq->count = step;
    seq->beats = beats;
    seq->clock_phase = clock_phase;
    seq->per = (uint8_t)per;
    seq->moving = 1;
    return hit_at;
}

/* a hit by hand's hold, in frames: GATE at the clock's speed now */
static uint32_t kickseq_ref_gate_frames(const kickseq_ref_t *seq, const uint8_t *value)
{
    return kickseq_ref_frames(kickseq_ref_gate_q8(value), seq->frames_a_step);
}

#endif

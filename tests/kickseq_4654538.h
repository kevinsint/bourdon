/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* app/kickseq.h as it was at 4654538, before the loop work was spread under a cap (local/specs/seq_branches_spread.md), every name with kickseq_was_ / KICKSEQ_WAS_:
 * each sequencer works out its loop at the step entry that needs it, or ahead for a hold, with no cap. Not the engine's: a frozen copy, which tests/kickseq_cap_test.c plays
 * side by side with the engine to prove the same hits, frames and holds. Its own comments below are 4654538's */
/* The sequencers' run: the KICK's own and SEQ 1 .. 12 (drone.h), each on the bank's clock with its fifteen values. PLAY starts a sequencer on its first step, and it gives
 * drone.h the frame of each hit and how long it holds (its gate: the kick's body, kick.h's kick_hold; an envelope with GATE OPEN).
 * The law, where a loop's hits fall and how long each one's gate is, is app/seqlaw.h's (the web demo Kevin approved on 2026-12-19, "Sequencer branches" Draft 9): this file
 * plays it. The values' places, tops and starts are the law's (SEQLAW_...), under the names the engine, the store and the pages use:
 *   STEPS HITS ROT REST (layer 1), CURVE GRID BRANCHES and a free place (layer 2), SHAPE CYCLES GATE DEPTH (layer 3): the twelve a knob holds and a cable can move; then
 *   LENGTH (a step's length), PER (the gate curve's turns a BAR or a LOOP) and the DICE.
 * How it plays the law (local/specs/seq_branches_port.md, section 3):
 *   - each sequencer keeps the hits of the loop it plays (seqlaw_loop), and works them out again at a step's entry only when the values the loop comes from, or its branch,
 *     differ from the kept ones: a value that moves in a step takes effect at the next step's entry. Loop n (n = the step since PLAY / STEPS, at its first step) plays branch
 *     n % BRANCHES
 *   - one hit a call at most, and no queue: a later hit in the same call is dropped (hits closer than a call, 5.8 ms, fuse)
 *   - a hit's hold: its gate (worked out when it plays: the gate curve at its time), cut by the next hit that plays (for the last of a loop, the next loop's first)
 *   - the gate curve PER BAR runs from PLAY: its place comes from the steps since PLAY, so it does not jump when STEPS changes
 * A hit by hand (the kick's) holds GATE's own length (seqlaw_gate_length, no curve). */
#ifndef KICKSEQ_WAS_H
#define KICKSEQ_WAS_H

#include <stdint.h>
#include "seqlaw.h"

enum { KICKSEQ_WAS_STEPS = SEQLAW_STEPS, KICKSEQ_WAS_HITS = SEQLAW_HITS, KICKSEQ_WAS_ROT = SEQLAW_ROT, KICKSEQ_WAS_REST = SEQLAW_REST,                /* layer 1 */
       KICKSEQ_WAS_CURVE = SEQLAW_CURVE, KICKSEQ_WAS_GRID = SEQLAW_GRID, KICKSEQ_WAS_BRANCHES = SEQLAW_BRANCHES, KICKSEQ_WAS_PHASE = SEQLAW_PHASE,    /* layer 2 (the law's byte 7 is PHASE now; the reference plays it as the law does) */
       KICKSEQ_WAS_SHAPE = SEQLAW_SHAPE, KICKSEQ_WAS_CYCLES = SEQLAW_CYCLES, KICKSEQ_WAS_GATE = SEQLAW_GATE, KICKSEQ_WAS_DEPTH = SEQLAW_DEPTH,      /* layer 3 */
       KICKSEQ_WAS_NKNOB = SEQLAW_NKNOB,            /* the twelve places a knob holds and a cable can move */
       KICKSEQ_WAS_LENGTH = SEQLAW_LENGTH, KICKSEQ_WAS_PER = SEQLAW_PER, KICKSEQ_WAS_DICE = SEQLAW_DICE, KICKSEQ_WAS_NVALUE = SEQLAW_NVALUE };

#define KICKSEQ_WAS_STEPS_TOP SEQLAW_STEPS_TOP
#define KICKSEQ_WAS_HITS_TOP SEQLAW_HITS_TOP        /* the most hits a loop has */
#define KICKSEQ_WAS_GRIDS SEQLAW_GRIDS
#define KICKSEQ_WAS_SHAPES SEQLAW_SHAPES
#define KICKSEQ_WAS_CYCLES_N SEQLAW_CYCLES_N
#define KICKSEQ_WAS_LENGTHS SEQLAW_DIVISIONS        /* LENGTH's six step lengths */
#define KICKSEQ_WAS_NO_HIT (-1)
#define KICKSEQ_WAS_JUMP 0x40000u                   /* a clock that moves 4 steps or more in a call (or back) has been set: it starts nothing */
#define KICKSEQ_WAS_BAR_SPANS 384u                  /* every span of the gate curve PER BAR divides it: 1, 2 or 4 bars of 4 beats of LENGTH's 1 .. 8 steps (seqlaw_place) */
/* each value's top, what a click moves it and its value at power-on, and LENGTH's steps a beat: the law's tables. At power-on HITS is 0: the kick is silent until HITS is turned */
#define kickseq_was_spec seqlaw_spec
#define kickseq_was_per_beat seqlaw_per_beat

static uint32_t kickseq_was_value(const uint8_t *value, uint32_t which)     /* a value kept in its range */
{
    return seqlaw_value(value, which);
}
static uint32_t kickseq_was_steps(const uint8_t *value)     /* the loop's length, 1 .. 128 */
{
    return seqlaw_steps(value);
}

/* the values a loop's hits come from (seqlaw_loop reads these and no other, and BRANCHES only as the branch it gives, which the kept loop keeps beside them): the kept loop is worked out
 * again when one of them, or its branch, differs */
static const uint8_t kickseq_was_loop_of[] = { KICKSEQ_WAS_STEPS, KICKSEQ_WAS_HITS, KICKSEQ_WAS_ROT, KICKSEQ_WAS_REST, KICKSEQ_WAS_CURVE, KICKSEQ_WAS_GRID, KICKSEQ_WAS_DICE };
#define KICKSEQ_WAS_LOOP_OF (sizeof kickseq_was_loop_of)

/* what the sequencer keeps from a call to the next. `count` and `frames_a_step` are for the screen and the glue: the step it is in now, counted from PLAY, and a step's length
 * in frames at the clock's speed in the last call (0 before the first call) */
typedef struct {
    uint32_t count;
    uint32_t frames_a_step;
    uint32_t beats, clock_phase;                /* the clock at the last call's end */
    uint32_t start;                             /* the step, counted from PLAY, where the kept loop starts: its hits' times count from it */
    int32_t t[KICKSEQ_WAS_HITS_TOP];                /* the kept loop's hits (seqlaw_loop): their times from its start, 1/65536 of a step, in order */
    uint8_t loop_of[KICKSEQ_WAS_LOOP_OF];           /* the values they came from (kickseq_was_loop_of's) */
    uint8_t branch;                             /* and their branch */
    uint8_t hits;                               /* how many in t */
    uint8_t next;                               /* the first of them not played or passed yet */
    uint8_t kept;                               /* 0 from kickseq_was_rest: no loop is kept yet */
    uint8_t ahead;                              /* 1: the kept loop is the next one, worked out before its first step for a hold (kickseq_was_hold_of) */
    uint8_t moving;                             /* 0 from kickseq_was_rest: the clock was at 0 at this call's start */
    uint8_t per;                                /* the steps a beat of the last call */
} kickseq_was_t;
_Static_assert(KICKSEQ_WAS_HITS_TOP <= 255u, "a hit's number in a byte");

static void kickseq_was_rest(kickseq_was_t *seq)        /* at a start, and at STOP's reset: PLAY then starts on the first step */
{
    seq->count = seq->frames_a_step = seq->beats = seq->clock_phase = seq->start = 0;
    seq->branch = seq->hits = seq->next = seq->kept = seq->ahead = seq->moving = seq->per = 0;
}

/* where a clock is in steps of `per` a beat: the whole steps, and the part of the next in 1/65536 */
static void kickseq_was_where(uint32_t per, uint32_t beats, uint32_t clock_phase, uint32_t *step, uint32_t *q16)
{
    uint32_t over = ((clock_phase >> 16) * per + (((clock_phase & 0xFFFFu) * per) >> 16)) >> 16;      /* whole steps in this beat */
    *step = beats * per + over;
    *q16 = (clock_phase * per) >> 16;
}

/* the kept loop's hits are of these values and this branch */
static int kickseq_was_same(const kickseq_was_t *seq, const uint8_t *value, uint32_t branch)
{
    uint32_t k;
    if (!seq->kept || seq->branch != branch)
        return 0;
    for (k = 0; k < KICKSEQ_WAS_LOOP_OF; k++)
        if (seq->loop_of[k] != value[kickseq_was_loop_of[k]])
            return 0;
    return 1;
}
/* loop `loop`'s hits, worked out straight into the kept list (it is the size of seqlaw_loop's), and what they came from */
static void kickseq_was_keep(kickseq_was_t *seq, const uint8_t *value, uint32_t loop)
{
    uint32_t k;
    seq->hits = (uint8_t)seqlaw_loop(value, loop, seq->t);
    for (k = 0; k < KICKSEQ_WAS_LOOP_OF; k++)
        seq->loop_of[k] = value[kickseq_was_loop_of[k]];
    seq->branch = (uint8_t)(loop % seqlaw_branches(value));
    seq->kept = 1;
}
/* the first of the kept hits at `at` (1/65536 of a step from the loop's start) or after: they are in order, so it halves the list, 8 turns at most */
static uint32_t kickseq_was_from(const kickseq_was_t *seq, int32_t at)
{
    uint32_t low = 0, high = seq->hits, mid;
    while (low < high) {
        mid = (low + high) / 2u;
        if (seq->t[mid] < at)
            low = mid + 1u;
        else
            high = mid;
    }
    return low;
}

/* the clock goes over the start of step `step` (counted from PLAY): its loop is step / STEPS, its place step % STEPS. The kept loop stays when its values and its branch are
 * the same, else it is worked out again; the next hit to play is then the first of this step's. A loop worked out ahead (kickseq_was_hold_of) stays through the steps left
 * before it while the values are the same: the loop before has no hit left in them */
static void kickseq_was_enter(kickseq_was_t *seq, const uint8_t *value, uint32_t step)
{
    uint32_t steps = kickseq_was_steps(value), loop = step / steps, place = step % steps;
    if (seq->ahead && step < seq->start && kickseq_was_same(seq, value, seq->branch))
        return;
    seq->ahead = 0;
    if (!kickseq_was_same(seq, value, loop % seqlaw_branches(value)))
        kickseq_was_keep(seq, value, loop);
    seq->start = step - place;
    seq->next = (uint8_t)kickseq_was_from(seq, (int32_t)(place << 16));
}
/* the kept loop is lost (a new LENGTH, a clock that jumped): no hit plays until the next step's entry */
static void kickseq_was_lose(kickseq_was_t *seq)
{
    seq->next = seq->hits;
    seq->ahead = 0;
}

/* a hit that played in this call: its time from the call's start (1/65536 of a step; -1: none yet), and where it is: its time in its loop and its loop's first step */
typedef struct { int32_t at, t; uint32_t start; } kickseq_was_played_t;
/* kept hit `i`'s time from this call's start (the clock at its start: step `from`, `from_q16` into the next), 1/65536 of a step */
static int32_t kickseq_was_at(const kickseq_was_t *seq, uint32_t i, uint32_t from, uint32_t from_q16)
{
    return (int32_t)((seq->start - from) << 16) + seq->t[i] - (int32_t)from_q16;
}
/* the kept hits before `until` (from the call's start): the call's first plays, the others are passed (dropped). Each turn passes one: 128 turns at most */
static void kickseq_was_pass(kickseq_was_t *seq, uint32_t from, uint32_t from_q16, int32_t until, kickseq_was_played_t *played)
{
    while (seq->next < seq->hits) {
        int32_t at = kickseq_was_at(seq, seq->next, from, from_q16);
        if (at >= until)
            return;
        if (played->at < 0)
            *played = (kickseq_was_played_t){ at, seq->t[seq->next], seq->start };
        seq->next++;
    }
}

/* the gate of a hit at time `t` of the loop that starts at step `start` (counted from PLAY), in 1/65536 of a step: the law's (seqlaw_gate). PER LOOP its place is t's in its loop;
 * PER BAR it runs from PLAY: the hit's step since PLAY and t's part of a step, taken modulo KICKSEQ_WAS_BAR_SPANS steps (a whole number of the curve's turns), as the law's time
 * in loop 0. While STEPS stays, that is the law's own place, loop x STEPS x 65536 + t */
static uint32_t kickseq_was_gate_of(const uint8_t *value, uint32_t start, int32_t t)
{
    uint32_t steps = kickseq_was_steps(value), since = start + ((uint32_t)t >> 16);
    if (kickseq_was_value(value, KICKSEQ_WAS_PER))
        return seqlaw_gate(value, t, start / steps);
    return seqlaw_gate(value, (int32_t)((since % KICKSEQ_WAS_BAR_SPANS) << 16 | ((uint32_t)t & 0xFFFFu)), 0u);
}
/* the hold of the hit that played (`played`), 1/65536 of a step: its gate, cut by the next hit that plays: the first kept one at the call's end or after, else the next loop's
 * first. The next loop is the same list when its branch is (BRANCHES 1); else, when the gate reaches past the loop's end, it is worked out now, ahead: the list the next loop's
 * first step keeps while the values are the same. The steps left before it keep it only when the loop now came from these values too (`ahead`): with others, their entry
 * works it out again, and they take effect there. Values that moved since the step's entry make the cut a guess: the next hit is only known at the next entry */
static uint32_t kickseq_was_hold_of(kickseq_was_t *seq, const uint8_t *value, const kickseq_was_played_t *played, uint32_t from, uint32_t from_q16)
{
    uint32_t gate = kickseq_was_gate_of(value, played->start, played->t), steps = kickseq_was_steps(value), loop = seq->start / steps;
    int32_t next, end = (int32_t)((seq->start + steps - from) << 16) - (int32_t)from_q16;
    if (seq->next < seq->hits) {
        next = kickseq_was_at(seq, seq->next, from, from_q16);
    } else {
        if (!seq->hits || gate <= (uint32_t)(end - played->at))  /* no hit left: none, or the next loop's comes after the gate's end anyway */
            return gate;
        if ((loop + 1u) % seqlaw_branches(value) != seq->branch || !kickseq_was_same(seq, value, seq->branch)) {
            uint8_t same = (uint8_t)kickseq_was_same(seq, value, seq->branch);
            kickseq_was_keep(seq, value, loop + 1u);
            seq->start += steps;
            seq->next = 0;
            seq->ahead = same;
        }
        next = end + seq->t[0];
    }
    return gate < (uint32_t)(next - played->at) ? gate : (uint32_t)(next - played->at);
}

/* One call of `frames` frames (256 at most). `beats` and `clock_phase` (2^32 a beat): the bank's clock at this call's END (drone_bank_run has run). `value`: the fifteen values
 * as they are in this call, the twelve knobs with what the cables add, whole numbers. Returns the frame of this call (0 .. frames - 1) where it hits, or KICKSEQ_WAS_NO_HIT, and for
 * a hit writes *hold: how long it holds, in frames. One hit a call at most: a later one in the same call is dropped. After kickseq_was_rest the clock is taken to have been at 0 at
 * the call's start, so a hit at the loop's start is at frame 0. A hit is at the frame where the clock goes over its time, within one frame. A new LENGTH counts the steps again
 * in it, and the rest of the step it is in plays nothing */
static int32_t kickseq_was_run(kickseq_was_t *seq, const uint8_t *value, uint32_t beats, uint32_t clock_phase, uint32_t frames, uint32_t *hold)
{
    uint32_t per = kickseq_was_per_beat[kickseq_was_value(value, KICKSEQ_WAS_LENGTH)];
    uint32_t step, q16, from = 0, from_q16 = 0, moved, k;
    kickseq_was_played_t played = { -1, 0, 0 };
    kickseq_was_where(per, beats, clock_phase, &step, &q16);
    if (seq->moving) {
        kickseq_was_where(per, seq->beats, seq->clock_phase, &from, &from_q16);      /* the clock before, in this LENGTH's steps */
        if (seq->per != per)
            kickseq_was_lose(seq);
    }
    moved = ((step - from) << 16) + q16 - from_q16;
    if (moved >= KICKSEQ_WAS_JUMP) {
        moved = 0;
        kickseq_was_lose(seq);
    }
    if (moved)
        seq->frames_a_step = (frames << 16) / moved;
    if (!seq->moving)
        kickseq_was_enter(seq, value, 0u);
    if (moved) {
        for (k = 1u; k <= step - from; k++) {   /* the steps entered: fewer than 4 (KICKSEQ_WAS_JUMP), counted so that a count that wraps past 2^32 ends too */
            kickseq_was_pass(seq, from, from_q16, (int32_t)((k << 16) - from_q16), &played);
            kickseq_was_enter(seq, value, from + k);
        }
        kickseq_was_pass(seq, from, from_q16, (int32_t)moved, &played);
    }
    if (played.at >= 0)
        *hold = seqlaw_frames(kickseq_was_hold_of(seq, value, &played, from, from_q16), seq->frames_a_step);
    seq->count = step;
    seq->beats = beats;
    seq->clock_phase = clock_phase;
    seq->per = (uint8_t)per;
    seq->moving = 1;
    return played.at < 0 ? KICKSEQ_WAS_NO_HIT : (int32_t)((uint32_t)played.at * frames / moved);
}

/* a hit by hand's hold, in frames: GATE's own length (no curve) at the clock's speed now */
static uint32_t kickseq_was_gate_frames(const kickseq_was_t *seq, const uint8_t *value)
{
    return seqlaw_frames(seqlaw_gate_length(value), seq->frames_a_step);
}

#endif

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The sequencers' run: the KICK's own and SEQ 1 .. 12 (drone.h), each on the bank's clock with its fifteen values. PLAY starts a sequencer on its first step, and it gives
 * drone.h the frame of each hit and how long it holds (its gate: the kick's TAIL takes its part of it to lengthen its body's DECAY, kick.h's kick_longer; an envelope with GATE OPEN holds as long).
 * The law, where a loop's hits fall and how long each one's gate is, is app/seqlaw.h's (the web demo Kevin approved on 2026-12-19, "Sequencer branches" Draft 9, and its PHASE, Draft 10): this file
 * plays it. The values' places, tops and starts are the law's (SEQLAW_...), under the names the engine, the store and the pages use:
 *   STEPS HITS ROT REST (layer 1), CURVE GRID BRANCHES PHASE (layer 2), SHAPE CYCLES GATE DEPTH (layer 3): the twelve a knob holds and a cable can move; then
 *   LENGTH (a step's length), PER (the gate curve's turns a BAR or a LOOP) and the DICE.
 * How it plays the law (local/specs/seq_branches_port.md, section 3, and seq_branches_spread.md):
 *   - each sequencer keeps the hits of the loop it plays (seqlaw_loop), and a spare list. A list changes only at a step's entry: the one that plays stays while it is of the
 *     values the loop comes from and of its branch; else the spare takes its place when it is. Loop n (n = the step since PLAY / STEPS, at its first step) plays branch
 *     n % BRANCHES
 *   - the lists' work has a cap a call, for all the sequencers together (kickseq_budget_t, KICKSEQ_CAP): on the FM-1 a list of 128 hits on GRID 512 was about 5 points of
 *     load (measured on 2026-12-19, before STEPS and HITS stopped at 64: a list has 64 at most now), and 13 of them in one call (all the loops changing together) made the sound drop out. A worker (kickseq_work), at each call's start, fills the spares within the
 *     cap: first the next loop's list of a sequencer whose list is right (a steady one: its next list has a deadline, its loop change), then a list a sequencer's next step
 *     needs (a moving one: it is only late), the sequencers in turn. A step's entry that finds no right list works one out if the cap allows, else plays a stale list on,
 *     of the same STEPS and LENGTH only. A sequencer whose values do not move plays the same hits as with no cap, whatever the others do, while its loop lasts as many calls
 *     as the next lists need (7 calls for 13 lists of 64 hits). A value that moves takes effect at the first step's entry after its list is worked out: a moving one
 *     gets a list at least once every 13 calls (measured: at most 6 calls old, with 1 to 12 steady ones at 64 hits beside it, and 12 before STEPS and HITS stopped at 64, tests/kickseq_cap_test.c), and plays it
 *     from its next step's entry
 *   - one hit a call at most, and no queue: a later hit in the same call is dropped (hits closer than a call, 5.8 ms, fuse)
 *   - a hit's hold: its gate (worked out when it plays: the gate curve at its time), cut by the next hit that plays (for the last of a loop, the next loop's first)
 *   - the gate curve PER BAR runs from PLAY: its place comes from the steps since PLAY, so it does not jump when STEPS changes
 * A hit by hand (the kick's) has GATE's own length for its gate (seqlaw_gate_length, no curve). */
#ifndef KICKSEQ_H
#define KICKSEQ_H

#include <stdint.h>
#include "seqlaw.h"

enum { KICKSEQ_STEPS = SEQLAW_STEPS, KICKSEQ_HITS = SEQLAW_HITS, KICKSEQ_ROT = SEQLAW_ROT, KICKSEQ_REST = SEQLAW_REST,                /* layer 1 */
       KICKSEQ_CURVE = SEQLAW_CURVE, KICKSEQ_GRID = SEQLAW_GRID, KICKSEQ_BRANCHES = SEQLAW_BRANCHES, KICKSEQ_PHASE = SEQLAW_PHASE,    /* layer 2 */
       KICKSEQ_SHAPE = SEQLAW_SHAPE, KICKSEQ_CYCLES = SEQLAW_CYCLES, KICKSEQ_GATE = SEQLAW_GATE, KICKSEQ_DEPTH = SEQLAW_DEPTH,      /* layer 3 */
       KICKSEQ_NKNOB = SEQLAW_NKNOB,            /* the twelve places a knob holds and a cable can move */
       KICKSEQ_LENGTH = SEQLAW_LENGTH, KICKSEQ_PER = SEQLAW_PER, KICKSEQ_DICE = SEQLAW_DICE, KICKSEQ_NVALUE = SEQLAW_NVALUE };

#define KICKSEQ_STEPS_TOP SEQLAW_STEPS_TOP
#define KICKSEQ_HITS_TOP SEQLAW_HITS_TOP        /* the most hits a loop has */
#define KICKSEQ_GRIDS SEQLAW_GRIDS
#define KICKSEQ_SHAPES SEQLAW_SHAPES
#define KICKSEQ_CYCLES_N SEQLAW_CYCLES_N
#define KICKSEQ_LENGTHS SEQLAW_DIVISIONS        /* LENGTH's six step lengths */
#define KICKSEQ_NO_HIT (-1)
#define KICKSEQ_JUMP 0x40000u                   /* a clock that moves 4 steps or more in a call (or back) has been set: it starts nothing */
#define KICKSEQ_BAR_SPANS 384u                  /* every span of the gate curve PER BAR divides it: 1, 2 or 4 bars of 4 beats of LENGTH's 1 .. 8 steps (seqlaw_place) */
/* each value's top, what a click moves it and its value at power-on, and LENGTH's steps a beat: the law's tables. At power-on HITS is 0: the kick is silent until HITS is turned */
#define kickseq_spec seqlaw_spec
#define kickseq_per_beat seqlaw_per_beat

static uint32_t kickseq_value(const uint8_t *value, uint32_t which)     /* a value kept in its range */
{
    return seqlaw_value(value, which);
}
static uint32_t kickseq_steps(const uint8_t *value)     /* the loop's length, 1 .. 64 */
{
    return seqlaw_steps(value);
}

/* the values a loop's hits come from (seqlaw_loop reads these and no other, and BRANCHES only as the branch it gives, which a list keeps beside them): a list is of the values
 * now when these, and its branch, are the same */
static const uint8_t kickseq_loop_of[] = { KICKSEQ_STEPS, KICKSEQ_HITS, KICKSEQ_ROT, KICKSEQ_REST, KICKSEQ_CURVE, KICKSEQ_GRID, KICKSEQ_DICE };
#define KICKSEQ_LOOP_OF (sizeof kickseq_loop_of)
/* the most hits of the lists the sequencers work out in one call, all of them together (seqlaw_hits of each: the hits the law places before GRID fuses some). A list has 64 at
 * most (Kevin, 2026-12-20: STEPS and HITS stop at 64), so the first list of a call always fits, and two lists of the worst case fit in a call: the same work a call as when a list had 128 */
#define KICKSEQ_CAP 128u
#ifndef KICKSEQ_LOOP_HOOK
#define KICKSEQ_LOOP_HOOK(value) ((void)0)     /* tests/kickseq_cap_test.c counts each list worked out, apart from the budget */
#endif

/* a loop's hits (seqlaw_loop): their times from its start, 1/65536 of a step, in order; and what they came from */
typedef struct {
    int32_t t[KICKSEQ_HITS_TOP];
    uint8_t loop_of[KICKSEQ_LOOP_OF];           /* the values they came from (kickseq_loop_of's) */
    uint8_t branch;                             /* and their branch */
    uint8_t hits;                               /* how many in t */
    uint8_t kept;                               /* 0 from kickseq_rest: no loop in it yet */
    uint8_t steps, length;                      /* STEPS and LENGTH when it was worked out: a stale list plays only under the same (kickseq_fits) */
} kickseq_list_t;

/* what the sequencer keeps from a call to the next. `count` and `frames_a_step` are for the screen and the glue: the step it is in now, counted from PLAY, and a step's length
 * in frames at the clock's speed in the last call (0 before the first call) */
typedef struct {
    uint32_t count;
    uint32_t frames_a_step;
    uint32_t beats, clock_phase;                /* the clock at the last call's end */
    uint32_t start;                             /* the step, counted from PLAY, where the list that plays starts: its hits' times count from it */
    kickseq_list_t list[2];                     /* the list that plays, list[play], and the spare, which kickseq_work fills ahead: a swap turns `play` over, no list is copied */
    uint8_t play;
    uint8_t fresh;                              /* 1: the spare was worked out after the list that plays */
    uint8_t next;                               /* the first hit of the list that plays not played or passed yet */
    uint8_t moving;                             /* 0 from kickseq_rest: the clock was at 0 at this call's start */
    uint8_t per;                                /* the steps a beat of the last call */
} kickseq_t;
_Static_assert(KICKSEQ_HITS_TOP <= 255u, "a hit's number in a byte");

/* the lists' work of a call, for all the sequencers together (drone.h keeps it in the bank, whose clear in drone_init is a start) */
typedef struct {
    uint32_t spent;                             /* the hits of the lists worked out in this call so far */
    uint8_t turn[2];                            /* where each kind of the worker's round starts: the first it could not serve, or the one after the last it served */
    uint8_t started;                            /* 0 until the first call after a start */
    uint8_t first;                              /* 1 in that call: its lists are out of the cap (PLAY works out loop 0 for each, as it did with no cap: +19 points on the FM-1) */
} kickseq_budget_t;

static void kickseq_rest(kickseq_t *seq)        /* at a start, and at STOP's reset: PLAY then starts on the first step */
{
    seq->count = seq->frames_a_step = seq->beats = seq->clock_phase = seq->start = 0;
    seq->list[0].kept = seq->list[0].hits = seq->list[1].kept = seq->list[1].hits = 0;
    seq->play = seq->fresh = seq->next = seq->moving = seq->per = 0;
}

/* where a clock is in steps of `per` a beat: the whole steps, and the part of the next in 1/65536 */
static void kickseq_where(uint32_t per, uint32_t beats, uint32_t clock_phase, uint32_t *step, uint32_t *q16)
{
    uint32_t over = ((clock_phase >> 16) * per + (((clock_phase & 0xFFFFu) * per) >> 16)) >> 16;      /* whole steps in this beat */
    *step = beats * per + over;
    *q16 = (clock_phase * per) >> 16;
}

/* the list's hits are of these values and this branch */
static int kickseq_same(const kickseq_list_t *list, const uint8_t *value, uint32_t branch)
{
    uint32_t k;
    if (!list->kept || list->branch != branch)
        return 0;
    for (k = 0; k < KICKSEQ_LOOP_OF; k++)
        if (list->loop_of[k] != value[kickseq_loop_of[k]])
            return 0;
    return 1;
}
/* a stale list can play: it is of the STEPS and LENGTH now. With another STEPS its times can pass the loop's end, and `start` and kickseq_from disagree with it (a hit lost,
 * or twice) */
static int kickseq_fits(const kickseq_list_t *list, const uint8_t *value)
{
    return list->kept && list->steps == kickseq_steps(value) && list->length == kickseq_value(value, KICKSEQ_LENGTH);
}
/* loop `loop`'s hits, worked out straight into a list (it is the size of seqlaw_loop's), and what they came from */
static void kickseq_keep(kickseq_list_t *list, const uint8_t *value, uint32_t loop)
{
    uint32_t k;
    KICKSEQ_LOOP_HOOK(value);
    list->hits = (uint8_t)seqlaw_loop(value, loop, list->t);
    for (k = 0; k < KICKSEQ_LOOP_OF; k++)
        list->loop_of[k] = value[kickseq_loop_of[k]];
    list->branch = (uint8_t)(loop % seqlaw_branches(value));
    list->kept = 1;
    list->steps = (uint8_t)kickseq_steps(value);
    list->length = (uint8_t)kickseq_value(value, KICKSEQ_LENGTH);
}
/* loop `loop`'s list into the spare, when the call's budget allows it: the first list of a call always, then lists while the call's hits stay within KICKSEQ_CAP; in the first
 * call after a start, all. Every list the engine works out comes here. Returns 0 when the budget refuses it */
static int kickseq_make(kickseq_t *seq, kickseq_budget_t *budget, const uint8_t *value, uint32_t loop)
{
    uint32_t hits = seqlaw_hits(value);
    if (!budget->first && budget->spent && budget->spent + hits > KICKSEQ_CAP)
        return 0;
    budget->spent += hits;
    kickseq_keep(&seq->list[!seq->play], value, loop);
    seq->fresh = 1;
    return 1;
}
static void kickseq_swap(kickseq_t *seq)        /* the spare plays, and the list that played is the spare */
{
    seq->play = (uint8_t)!seq->play;
    seq->fresh = 0;
}
/* the first of a list's hits at `at` (1/65536 of a step from the loop's start) or after: they are in order, so it halves the list, 7 turns at most */
static uint32_t kickseq_from(const kickseq_list_t *list, int32_t at)
{
    uint32_t low = 0, high = list->hits, mid;
    while (low < high) {
        mid = (low + high) / 2u;
        if (list->t[mid] < at)
            low = mid + 1u;
        else
            high = mid;
    }
    return low;
}

/* the list a step's entry in loop `loop` plays: the one that plays, when it is of the values now and of the loop's branch; else the spare when it is, or one worked out now
 * when the call's budget allows. Else a stale list of the STEPS and LENGTH now: the spare when it is of the loop's branch and newer than the other (a value that moves in every
 * call is never at an entry what it was when the worker worked its list out: this is how that list takes effect), else the one that plays. Returns 0 when none can play */
static int kickseq_choose(kickseq_t *seq, kickseq_budget_t *budget, const uint8_t *value, uint32_t loop)
{
    uint32_t branch = loop % seqlaw_branches(value);
    const kickseq_list_t *spare = &seq->list[!seq->play];
    if (kickseq_same(&seq->list[seq->play], value, branch))
        return 1;
    if (kickseq_same(spare, value, branch) || kickseq_make(seq, budget, value, loop) || (seq->fresh && spare->branch == branch && kickseq_fits(spare, value))) {
        kickseq_swap(seq);
        return 1;
    }
    return kickseq_fits(&seq->list[seq->play], value);
}
/* the clock goes over the start of step `step` (counted from PLAY): its loop is step / STEPS, its place step % STEPS. The next hit to play is then the first of this step's in
 * the list kickseq_choose gives; with none that can play, no hit plays until a later entry finds one */
static void kickseq_enter(kickseq_t *seq, kickseq_budget_t *budget, const uint8_t *value, uint32_t step)
{
    uint32_t steps = kickseq_steps(value), place = step % steps;
    seq->start = step - place;
    if (kickseq_choose(seq, budget, value, step / steps))
        seq->next = (uint8_t)kickseq_from(&seq->list[seq->play], (int32_t)(place << 16));
    else
        seq->next = seq->list[seq->play].hits;
}
/* the list that plays is lost (a new LENGTH, a clock that jumped): no hit plays until the next step's entry */
static void kickseq_lose(kickseq_t *seq)
{
    seq->next = seq->list[seq->play].hits;
}

/* a hit that played in this call: its time from the call's start (1/65536 of a step; -1: none yet), and where it is: its time in its loop and its loop's first step */
typedef struct { int32_t at, t; uint32_t start; } kickseq_played_t;
/* hit `i` of the list that plays: its time from this call's start (the clock at its start: step `from`, `from_q16` into the next), 1/65536 of a step */
static int32_t kickseq_at(const kickseq_t *seq, uint32_t i, uint32_t from, uint32_t from_q16)
{
    return (int32_t)((seq->start - from) << 16) + seq->list[seq->play].t[i] - (int32_t)from_q16;
}
/* the hits of the list that plays before `until` (from the call's start): the call's first plays, the others are passed (dropped). Each turn passes one: 64 turns at most */
static void kickseq_pass(kickseq_t *seq, uint32_t from, uint32_t from_q16, int32_t until, kickseq_played_t *played)
{
    const kickseq_list_t *list = &seq->list[seq->play];
    while (seq->next < list->hits) {
        int32_t at = kickseq_at(seq, seq->next, from, from_q16);
        if (at >= until)
            return;
        if (played->at < 0)
            *played = (kickseq_played_t){ at, list->t[seq->next], seq->start };
        seq->next++;
    }
}

/* the gate of a hit at time `t` of the loop that starts at step `start` (counted from PLAY), in 1/65536 of a step: the law's (seqlaw_gate). PER LOOP its place is t's in its loop;
 * PER BAR it runs from PLAY: the hit's step since PLAY and t's part of a step, taken modulo KICKSEQ_BAR_SPANS steps (a whole number of the curve's turns), as the law's time
 * in loop 0. While STEPS stays, that is the law's own place, loop x STEPS x 65536 + t */
static uint32_t kickseq_gate_of(const uint8_t *value, uint32_t start, int32_t t)
{
    uint32_t steps = kickseq_steps(value), since = start + ((uint32_t)t >> 16);
    if (kickseq_value(value, KICKSEQ_PER))
        return seqlaw_gate(value, t, start / steps);
    return seqlaw_gate(value, (int32_t)((since % KICKSEQ_BAR_SPANS) << 16 | ((uint32_t)t & 0xFFFFu)), 0u);
}
/* the list of loop `loop`, the one after the list that plays, for a hold's cut: the spare when it is of it (the worker's), the list that plays when it is (BRANCHES 1), else one
 * worked out now into the spare when the call's budget allows. Else the list that plays is the best guess: a branch never moves a hit on the loop's start, and the others it
 * moves by a part of the way to the next */
static const kickseq_list_t *kickseq_after(kickseq_t *seq, kickseq_budget_t *budget, const uint8_t *value, uint32_t loop)
{
    uint32_t branch = loop % seqlaw_branches(value);
    const kickseq_list_t *now = &seq->list[seq->play], *spare = &seq->list[!seq->play];
    if (kickseq_same(spare, value, branch))
        return spare;
    if (kickseq_same(now, value, branch) || !kickseq_make(seq, budget, value, loop))
        return now;
    return spare;
}
/* the hold of the hit that played (`played`), 1/65536 of a step: its gate, cut by the next hit that plays: the first of the list that plays at the call's end or after, else, when
 * the gate reaches past the loop's end, the next loop's first (kickseq_after). The steps left before the next loop have no hit left in the list that plays, which stays. Values
 * that moved since the step's entry make the cut a guess: the next hit is only known at the next entry */
static uint32_t kickseq_hold_of(kickseq_t *seq, kickseq_budget_t *budget, const uint8_t *value, const kickseq_played_t *played, uint32_t from, uint32_t from_q16)
{
    const kickseq_list_t *now = &seq->list[seq->play], *after;
    uint32_t gate = kickseq_gate_of(value, played->start, played->t), steps = kickseq_steps(value), loop = seq->start / steps;
    int32_t next, end = (int32_t)((seq->start + steps - from) << 16) - (int32_t)from_q16;
    if (seq->next < now->hits) {
        next = kickseq_at(seq, seq->next, from, from_q16);
    } else {
        if (!now->hits || gate <= (uint32_t)(end - played->at))  /* no hit left: none, or the next loop's comes after the gate's end anyway */
            return gate;
        after = kickseq_after(seq, budget, value, loop + 1u);
        if (!after->hits)
            return gate;
        next = end + after->t[0];
    }
    return gate < (uint32_t)(next - played->at) ? gate : (uint32_t)(next - played->at);
}

/* what the worker would work out for a sequencer (`value`: its values in this call) and for which loop: kind 0, the list its next step's entry needs (the step after `count`),
 * when neither of its lists is that one; kind 1, when the list that plays is already that one, the next loop's (BRANCHES 2 or more), when the spare is not of it. Kind 1 never
 * takes the place of a spare kind 0 has filled: that one waits for its entry. Only a sequencer whose list is right gets kind 1, so one whose values move in every call (its list
 * never right) cannot take it and keep the steady ones' next lists waiting */
static int kickseq_wants(const kickseq_t *seq, const uint8_t *value, uint32_t kind, uint32_t *loop)
{
    uint32_t branches = seqlaw_branches(value), soon = (seq->count + 1u) / kickseq_steps(value);
    const kickseq_list_t *spare = &seq->list[!seq->play];
    if (!seq->moving)
        return 0;
    if (!kickseq_same(&seq->list[seq->play], value, soon % branches)) {
        *loop = soon;
        return kind == 0u && !kickseq_same(spare, value, soon % branches);
    }
    *loop = soon + 1u;
    return kind == 1u && branches > 1u && !kickseq_same(spare, value, *loop % branches);
}
/* one kind of the worker's round: the sequencers in turn from where the last round left off; each that wants a list gets it while the budget allows. The first one refused (its
 * list too big for what is left) starts the next call's round, so that none waits behind the others; the ones after it whose lists still fit get theirs now */
static void kickseq_work_kind(kickseq_budget_t *budget, kickseq_t *const *seq, const uint8_t *value, uint32_t n, uint32_t kind)
{
    uint32_t i, s = budget->turn[kind] < n ? budget->turn[kind] : 0u, turn = s, loop, refused = 0;
    for (i = 0; i < n; i++, s = s + 1u < n ? s + 1u : 0u) {
        const uint8_t *its = value + s * KICKSEQ_NVALUE;
        if (!kickseq_wants(seq[s], its, kind, &loop))
            continue;
        if (kickseq_make(seq[s], budget, its, loop)) {
            if (!refused)
                turn = s + 1u < n ? s + 1u : 0u;
        } else if (!refused) {
            refused = 1;
            turn = s;
        }
    }
    budget->turn[kind] = (uint8_t)turn;
}
/* a call's start, before the sequencers run: the call's budget whole, and the worker. `seq`: the n sequencers (drone.h: SEQ 1 .. 12, then the kick's), `value`: their values
 * in this call, KICKSEQ_NVALUE each, one after the other. Kind 1 first: a steady sequencer's next list has a deadline, its loop change, where a stale list would be a wrong hit;
 * a moving one's list is only late, by a few calls. The first call after a start works nothing out ahead: the step entries work out loop 0 for each, out of the cap */
static void kickseq_work(kickseq_budget_t *budget, kickseq_t *const *seq, const uint8_t *value, uint32_t n)
{
    budget->spent = 0;
    budget->first = (uint8_t)!budget->started;
    budget->started = 1;
    if (budget->first)
        return;
    kickseq_work_kind(budget, seq, value, n, 1u);
    kickseq_work_kind(budget, seq, value, n, 0u);
}

/* One call of `frames` frames (256 at most), after kickseq_work. `beats` and `clock_phase` (2^32 a beat): the bank's clock at this call's END (drone_bank_run has run). `value`:
 * the fifteen values as they are in this call, the twelve knobs with what the cables add, whole numbers; `budget`: the call's, shared by all the sequencers. Returns the frame of
 * this call (0 .. frames - 1) where it hits, or KICKSEQ_NO_HIT, and for a hit writes *hold: how long it holds, in frames. One hit a call at most: a later one in the same call is
 * dropped. After kickseq_rest the clock is taken to have been at 0 at the call's start, so a hit at the loop's start is at frame 0. A hit is at the frame where the clock goes
 * over its time, within one frame. A new LENGTH counts the steps again in it, and the rest of the step it is in plays nothing */
static int32_t kickseq_run(kickseq_t *seq, kickseq_budget_t *budget, const uint8_t *value, uint32_t beats, uint32_t clock_phase, uint32_t frames, uint32_t *hold)
{
    uint32_t per = kickseq_per_beat[kickseq_value(value, KICKSEQ_LENGTH)];
    uint32_t step, q16, from = 0, from_q16 = 0, moved, k;
    kickseq_played_t played = { -1, 0, 0 };
    kickseq_where(per, beats, clock_phase, &step, &q16);
    if (seq->moving) {
        kickseq_where(per, seq->beats, seq->clock_phase, &from, &from_q16);      /* the clock before, in this LENGTH's steps */
        if (seq->per != per)
            kickseq_lose(seq);
    }
    moved = ((step - from) << 16) + q16 - from_q16;
    if (moved >= KICKSEQ_JUMP) {
        moved = 0;
        kickseq_lose(seq);
    }
    if (moved)
        seq->frames_a_step = (frames << 16) / moved;
    if (!seq->moving)
        kickseq_enter(seq, budget, value, 0u);
    if (moved) {
        for (k = 1u; k <= step - from; k++) {   /* the steps entered: fewer than 4 (KICKSEQ_JUMP), counted so that a count that wraps past 2^32 ends too */
            kickseq_pass(seq, from, from_q16, (int32_t)((k << 16) - from_q16), &played);
            kickseq_enter(seq, budget, value, from + k);
        }
        kickseq_pass(seq, from, from_q16, (int32_t)moved, &played);
    }
    if (played.at >= 0)
        *hold = seqlaw_frames(kickseq_hold_of(seq, budget, value, &played, from, from_q16), seq->frames_a_step);
    seq->count = step;
    seq->beats = beats;
    seq->clock_phase = clock_phase;
    seq->per = (uint8_t)per;
    seq->moving = 1;
    return played.at < 0 ? KICKSEQ_NO_HIT : (int32_t)((uint32_t)played.at * frames / moved);
}

/* a hit by hand's hold, in frames: GATE's own length (no curve) at the clock's speed now */
static uint32_t kickseq_gate_frames(const kickseq_t *seq, const uint8_t *value)
{
    return seqlaw_frames(seqlaw_gate_length(value), seq->frames_a_step);
}

#endif

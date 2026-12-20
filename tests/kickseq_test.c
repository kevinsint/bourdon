/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The sequencers' run (app/kickseq.h) on this computer: kickseq_run on a clock made as drone_bank_run makes it, against a plain player of the law (app/seqlaw.h) written here
 * in 64-bit numbers: each hit of loop L at L x STEPS steps + its t, the first of a call at its frame, the others of that call dropped, its hold its gate cut by the next hit
 * that plays. Then the kept loop when values move at a step's entry, the branches, PLAY, a new LENGTH, the gate curve's place from the count, a hit by hand's gate. Build it
 * as tests/run_host_tests.sh does. */
#include <stdio.h>
#include <string.h>
#include "kickseq.h"

#define RATE (24e6 / 544.0)
#define CALL 256u                       /* the frames of a call */
#define Q 65536u

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

static uint32_t seed = 20261219u;
static uint32_t below(uint32_t n)
{
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return seed % n;
}

static void power_on(uint8_t *value)
{
    uint32_t k;
    for (k = 0u; k < KICKSEQ_NVALUE; k++) value[k] = (uint8_t)kickseq_spec[k].start;
}

/* one sequencer alone under its own cap (drone.h's call for the 13: the worker, then each one's run; tests/kickseq_cap_test.c tests the 13 together) */
static kickseq_budget_t budget;
static void rest_one(kickseq_t *seq)            /* a start: the sequencer and its budget */
{
    kickseq_rest(seq);
    memset(&budget, 0, sizeof budget);
}
static int32_t run_one(kickseq_t *seq, const uint8_t *value, uint32_t beats, uint32_t clock_phase, uint32_t frames, uint32_t *hold)
{
    kickseq_work(&budget, &seq, value, 1u);
    return kickseq_run(seq, &budget, value, beats, clock_phase, frames, hold);
}

/* ---- the bank's clock, as drone_bank_run moves it, and where it is in 1/65536 of a step of `per` a beat (64 bits: no wrap in a test) ---- */
typedef struct { uint32_t beats, phase, step; } bank_clock_t;
static void clock_start(bank_clock_t *clock, double bpm)
{
    clock->beats = clock->phase = 0u;
    clock->step = (uint32_t)(4294967296.0 * bpm / 60.0 * CALL / RATE + 0.5);
}
static void clock_tick(bank_clock_t *clock, uint32_t frames)
{
    uint32_t before = clock->phase;
    clock->phase += (uint32_t)((uint64_t)clock->step * frames / CALL);
    if (clock->phase < before) clock->beats++;
}
static uint64_t clock_q16(const bank_clock_t *clock, uint32_t per)
{
    return (((uint64_t)clock->beats << 32 | clock->phase) * per) >> 16;
}

/* ---- the plain player: the hits in order, loop after loop, each loop's list from seqlaw_loop for the values of the call that entered its step ---- */
typedef struct {
    uint32_t loop, i, n, steps;         /* the next hit: hit i of loop `loop` (n hits, its list t) */
    int32_t t[KICKSEQ_HITS_TOP];
    uint64_t start;                     /* the loop's start, 1/65536 of a step */
} player_t;
static void player_loop(player_t *p, const uint8_t *value, uint32_t loop)
{
    p->loop = loop;
    p->steps = seqlaw_steps(value);
    p->n = seqlaw_loop(value, loop, p->t);
    p->i = 0u;
    p->start = (uint64_t)loop * p->steps * Q;
}
/* the next hit's time from PLAY, or ~0: no hit in the next 64 loops (HITS 0) */
static uint64_t player_at(player_t *p, const uint8_t *value)
{
    uint32_t k;
    if (!seqlaw_hits(value))
        return ~(uint64_t)0;
    for (k = 0u; k < 64u && p->i >= p->n; k++)
        player_loop(p, value, p->loop + 1u);
    return p->i < p->n ? p->start + (uint32_t)p->t[p->i] : ~(uint64_t)0;
}

typedef struct { uint32_t calls, hits, dropped, held, cut, loops; } tally_t;

/* `calls` calls of random lengths now and then, the values fixed: every call's hit (its frame) and its hold as the player has them. Returns 1 when all are the same */
static int run_as_player(const uint8_t *value, double bpm, uint32_t calls, int uneven, tally_t *tally)
{
    static kickseq_t seq;
    player_t p;
    bank_clock_t clock;
    uint32_t per = kickseq_per_beat[kickseq_value(value, KICKSEQ_LENGTH)], k;
    uint64_t prev = 0u;
    int same = 1;
    rest_one(&seq);
    clock_start(&clock, bpm);
    player_loop(&p, value, 0u);
    for (k = 0u; k < calls; k++) {
        uint32_t frames = !uneven || below(5u) ? CALL : 1u + below(CALL), hold = 12345u, want_hold = 0u, moved, fas, in_call = 0u;
        int32_t at, want = KICKSEQ_NO_HIT;
        uint64_t now, first = 0u, after;
        clock_tick(&clock, frames);
        at = run_one(&seq, value, clock.beats, clock.phase, frames, &hold);
        now = clock_q16(&clock, per);
        moved = (uint32_t)(now - prev);
        if (!moved) {
            same &= at == KICKSEQ_NO_HIT;
            continue;
        }
        fas = (frames << 16) / moved;
        while ((after = player_at(&p, value)) < now) {      /* this call's hits: the first plays, the others are dropped */
            if (!in_call++) {
                first = after;
                want = (int32_t)((after - prev) * frames / moved);
                want_hold = seqlaw_gate(value, p.t[p.i], p.loop);
            }
            p.i++;
        }
        if (want != KICKSEQ_NO_HIT) {           /* cut by the next hit that plays: the first at the call's end or after */
            after = player_at(&p, value);
            tally->cut += after - first < want_hold;
            want_hold = seqlaw_frames(after - first < want_hold ? (uint32_t)(after - first) : want_hold, fas);
            tally->hits++, tally->dropped += in_call - 1u, tally->held += want_hold > 0u;
        }
        same &= at == want && (want == KICKSEQ_NO_HIT || hold == want_hold) && seq.count == (uint32_t)(now >> 16);
        prev = now;
    }
    tally->calls += calls, tally->loops += p.loop;
    return same;
}

static void values_random(uint8_t *value)
{
    uint32_t k;
    for (k = 0u; k < KICKSEQ_NVALUE; k++) value[k] = (uint8_t)below(kickseq_spec[k].top + 1u);
    value[KICKSEQ_STEPS] = (uint8_t)(below(2u) ? 1u + below(32u) : 1u + below(64u));
    value[KICKSEQ_HITS] = (uint8_t)(below(3u) ? below(17u) : below(65u));
    value[KICKSEQ_REST] = (uint8_t)(below(4u) ? 0u : below(128u));
    value[KICKSEQ_CURVE] = (uint8_t)(below(3u) ? below(128u) : 64u);
    value[KICKSEQ_GATE] = (uint8_t)(below(6u) ? below(128u) : 0u);
    value[KICKSEQ_PHASE] = (uint8_t)below(256u);      /* the gate curve's turn; the law holds a byte above 127 at 127 */
}

static void run_four_on_the_floor(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    tally_t tally = { 0 };
    static kickseq_t seq;
    bank_clock_t clock;
    uint32_t hold = 0u, k, hits = 0u, held = 1u;
    int32_t at;
    power_on(value);
    value[KICKSEQ_HITS] = 4;
    value[KICKSEQ_GATE] = 99;                   /* 2 steps */
    check("HITS 4 of 16 at 120 BPM 1/16, GATE 2 steps: as the law plays it, over 16 bars", run_as_player(value, 120.0, 16u * 4u * 22059u / CALL, 0, &tally) && tally.hits == 64u && !tally.dropped);
    rest_one(&seq);
    clock_start(&clock, 120.0);
    clock_tick(&clock, CALL);
    at = run_one(&seq, value, clock.beats, clock.phase, CALL, &hold);
    check("PLAY: loop 0's first step at the first call's start, its hit at frame 0", at == 0);
    for (k = 0u; k < 4000u; k++) {
        clock_tick(&clock, CALL);
        hold = 0u;
        if (run_one(&seq, value, clock.beats, clock.phase, CALL, &hold) != KICKSEQ_NO_HIT) {
            hits++;
            held &= hold == seqlaw_frames(2u * Q, seq.frames_a_step);
        }
    }
    check("a hit a beat, each held GATE's 2 steps (no hit closer cuts it)", hits == 4000u * CALL / 22059u && held);
    check("frames_a_step is a step's frames at the clock's speed", seq.frames_a_step >= 5512u && seq.frames_a_step <= 5516u);
    check("a hit by hand's gate: GATE's own length, no curve", kickseq_gate_frames(&seq, value) == seqlaw_frames(seqlaw_gate_length(value), seq.frames_a_step));
}

/* STEPS and HITS stop at 64 (Kevin, 2026-12-20: "Limit seq length at 64"): a sequencer saved with 100 of each plays call for call as one with 64 of each, a loop of 64 steps */
static void run_stop_at_64(void)
{
    uint8_t over[KICKSEQ_NVALUE], held[KICKSEQ_NVALUE];
    static kickseq_t seq_over, seq_held;
    kickseq_budget_t budget_over, budget_held;
    bank_clock_t clock;
    uint32_t hold_over, hold_held, k, hits = 0u, same = 1u;
    int32_t at_over, at_held;
    power_on(over);
    over[KICKSEQ_STEPS] = 100, over[KICKSEQ_HITS] = 100, over[KICKSEQ_CURVE] = 90, over[KICKSEQ_BRANCHES] = 3, over[KICKSEQ_GATE] = 99, over[KICKSEQ_LENGTH] = 5;
    memcpy(held, over, sizeof held);
    held[KICKSEQ_STEPS] = 64, held[KICKSEQ_HITS] = 64;
    check("kickseq_steps holds STEPS at 64", kickseq_steps(over) == 64u && kickseq_steps(held) == 64u && KICKSEQ_STEPS_TOP == 64u);
    kickseq_rest(&seq_over);
    kickseq_rest(&seq_held);
    memset(&budget_over, 0, sizeof budget_over);
    memset(&budget_held, 0, sizeof budget_held);
    clock_start(&clock, 140.0);
    for (k = 0u; k < 6000u; k++) {          /* 1/32 steps at 140 BPM: a loop of 64 steps is 591 calls, so this is 10 loops, BRANCHES 4 */
        kickseq_t *one_over = &seq_over, *one_held = &seq_held;
        clock_tick(&clock, CALL);
        hold_over = hold_held = 0u;
        kickseq_work(&budget_over, &one_over, over, 1u);
        at_over = kickseq_run(&seq_over, &budget_over, over, clock.beats, clock.phase, CALL, &hold_over);
        kickseq_work(&budget_held, &one_held, held, 1u);
        at_held = kickseq_run(&seq_held, &budget_held, held, clock.beats, clock.phase, CALL, &hold_held);
        same &= at_over == at_held && hold_over == hold_held;
        hits += at_held != KICKSEQ_NO_HIT;
    }
    check("STEPS 100 and HITS 100 play as 64 and 64: the same hit frames and holds, call for call", same && hits > 500u);
}

/* random values, tempos and call lengths: every hit's frame and hold as the plain player has them; dense loops drop hits, long gates are cut */
static void run_random(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    tally_t tally = { 0 };
    uint32_t run, bad = 0u;
    for (run = 0u; run < 600u; run++) {
        values_random(value);
        if (!run_as_player(value, 40.0 + below(561u), 1500u, 1, &tally)) {
            if (!bad++)
                printf("  first set that differs: run %u\n", (unsigned)run);
        }
    }
    printf("  as the plain player: %u calls, %u hits, %u dropped, %u held, %u cut by the next, %u loops\n", (unsigned)tally.calls, (unsigned)tally.hits,
           (unsigned)tally.dropped, (unsigned)tally.held, (unsigned)tally.cut, (unsigned)tally.loops);
    check("random values, tempos 40 .. 600 BPM, call lengths: each hit at the player's frame, each hold its gate cut by the next that plays", !bad && tally.hits > 20000u
          && tally.dropped > 100u && tally.cut > 2000u && tally.held > 10000u && tally.loops > 2000u);
}

/* the densest: HITS packed at the loop's start by CURVE's EXP and put on GRID 512 points, 32 a step: at 1/32 and 300 BPM a point every 34 frames, 7 or 8 a call: one a call
 * plays, the others are dropped */
static void run_dense(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    tally_t tally = { 0 };
    power_on(value);
    value[KICKSEQ_HITS] = 16, value[KICKSEQ_CURVE] = 127, value[KICKSEQ_GRID] = 11, value[KICKSEQ_LENGTH] = 5, value[KICKSEQ_GATE] = 64;
    check("HITS 16 of 16, CURVE 127, GRID 512, 1/32, 300 BPM: one hit a call, the others in it dropped, each held to the next that plays", run_as_player(value, 300.0, 2000u, 1, &tally));
    printf("  densest: %u calls, %u hits, %u dropped\n", (unsigned)tally.calls, (unsigned)tally.hits, (unsigned)tally.dropped);
    check("and so: hits dropped, at the packed start of each loop", tally.dropped > 100u && tally.hits > 200u);
}

/* loop n plays branch n % BRANCHES: the hits' times from each loop's start, as the engine fires them */
static void loop_times(const uint8_t *value, uint32_t loops, uint32_t *count, int32_t (*t)[KICKSEQ_HITS_TOP])
{
    static kickseq_t seq;
    bank_clock_t clock;
    uint32_t per = kickseq_per_beat[kickseq_value(value, KICKSEQ_LENGTH)], steps = seqlaw_steps(value), hold, k;
    uint64_t prev = 0u, now;
    rest_one(&seq);
    clock_start(&clock, 60.0);
    memset(count, 0, loops * sizeof count[0]);
    for (k = 0u; k < 200000u; k++) {
        int32_t at;
        clock_tick(&clock, CALL);
        at = run_one(&seq, value, clock.beats, clock.phase, CALL, &hold);
        now = clock_q16(&clock, per);
        if (at != KICKSEQ_NO_HIT) {             /* the hit's time, 1/65536 of a step from PLAY, to a call's frame */
            uint64_t when = prev + ((uint64_t)at * (now - prev) + CALL - 1u) / CALL;     /* up: the frame is the first at or after the hit's time */
            uint32_t loop = (uint32_t)((when + 64u) / ((uint64_t)steps * Q));
            if (loop >= loops)
                return;
            t[loop][count[loop]++] = (int32_t)(when - (uint64_t)loop * steps * Q);
        }
        prev = now;
    }
}
static int near(int32_t a, int32_t b)
{
    return a - b <= 64 && b - a <= 64;
}
static void branches(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    static int32_t t[8][KICKSEQ_HITS_TOP], other[8][KICKSEQ_HITS_TOP];
    uint32_t count[8], other_count[8], k;
    int same04 = 1, differ01 = 0, trunk = 1, dice = 0;
    power_on(value);
    value[KICKSEQ_HITS] = 7, value[KICKSEQ_BRANCHES] = 3, value[KICKSEQ_DICE] = 5;      /* 4 loops a chain */
    loop_times(value, 8u, count, t);
    for (k = 0u; k < count[0]; k++) {           /* to a call's frame: 64 of a step's 65536 are a few frames */
        same04 &= count[4] == count[0] && near(t[4][k], t[0][k]);
        differ01 |= count[1] == count[0] && !near(t[1][k], t[0][k]);
    }
    check("BRANCHES 4: loop 4 is loop 0 (the trunk again), loop 1 a branch that moves hits", count[0] == 7u && same04 && differ01);
    value[KICKSEQ_BRANCHES] = 0;
    loop_times(value, 8u, other_count, other);
    for (k = 0u; k < 8u * 7u; k++)
        trunk &= other_count[k / 7u] == 7u && near(other[k / 7u][k % 7u], t[0][k % 7u]);
    check("BRANCHES 1: every loop the trunk", trunk);
    value[KICKSEQ_BRANCHES] = 3, value[KICKSEQ_DICE] = 6;
    loop_times(value, 8u, other_count, other);
    for (k = 0u; k < 7u; k++)
        dice |= !near(other[1][k], t[1][k]);
    check("a new DICE: other branches", dice);
}

/* values that move at steps' entries (as the cables move them): each step's hits are those of the loop worked out of the values of the call that entered it */
typedef struct {                        /* the plain player of moving values: the list of the step entered last (made_step), and the clock at the last call's end */
    int32_t t[KICKSEQ_HITS_TOP];
    uint32_t n, made_step, steps;
    uint64_t prev;
} moving_t;
/* the frame of this call's first hit (clock from p->prev to `now`, `first` the call's first: step 0 is entered too), or KICKSEQ_NO_HIT: the steps the call enters, and the one it is in
 * at its start, each with the hits of the loop of the values at its entry (every entered step makes its list, so each is walked) */
static int32_t moving_want(moving_t *p, const uint8_t *value, uint64_t now, int first)
{
    uint32_t first_step = first ? 0u : (uint32_t)(p->prev >> 16) + 1u, last_step = (uint32_t)(now >> 16), s, j;
    int32_t want = KICKSEQ_NO_HIT;
    for (s = first_step ? first_step - 1u : 0u; s <= last_step; s++) {
        if (s >= first_step && s != p->made_step) {
            p->steps = seqlaw_steps(value);
            p->n = seqlaw_loop(value, s / p->steps, p->t);
            p->made_step = s;
        } else if (s < first_step && s != p->made_step) {
            continue;                           /* a step entered in a call before, which kept its own list: made_step tells it */
        }
        for (j = 0u; j < p->n && want == KICKSEQ_NO_HIT; j++) {
            uint64_t when = (uint64_t)(s - s % p->steps) * Q + (uint32_t)p->t[j];
            if ((uint32_t)p->t[j] >> 16 == s % p->steps && when >= p->prev && when < now)
                want = (int32_t)((when - p->prev) * CALL / (now - p->prev));
        }
    }
    return want;
}
static void run_moving(void)
{
    static kickseq_t seq;
    static moving_t p;
    static const uint8_t movable[] = { KICKSEQ_STEPS, KICKSEQ_HITS, KICKSEQ_ROT, KICKSEQ_REST, KICKSEQ_CURVE, KICKSEQ_GRID, KICKSEQ_BRANCHES, KICKSEQ_DICE,
                                       KICKSEQ_SHAPE, KICKSEQ_GATE };
    uint8_t value[KICKSEQ_NVALUE];
    uint32_t run, k, calls = 0u, hits = 0u, moves = 0u;
    int same = 1;
    for (run = 0u; run < 400u; run++) {
        bank_clock_t clock;
        uint32_t per;
        values_random(value);
        value[KICKSEQ_STEPS] = (uint8_t)(2u + below(15u));
        value[KICKSEQ_HITS] = (uint8_t)(1u + below(16u));
        value[KICKSEQ_GATE] = 0;
        value[KICKSEQ_LENGTH] = (uint8_t)(3u + below(3u));
        per = kickseq_per_beat[kickseq_value(value, KICKSEQ_LENGTH)];
        clock_start(&clock, 120.0 + below(181u));
        rest_one(&seq);
        p.n = 0u, p.made_step = ~0u, p.steps = 1u, p.prev = 0u;
        for (k = 0u; k < 600u; k++, calls++) {
            uint32_t hold;
            int32_t at, want;
            uint64_t now;
            if (k && !below(3u)) {              /* one value moved, by a step or anywhere */
                uint32_t which = movable[below(sizeof movable)], top = kickseq_spec[which].top;
                value[which] = (uint8_t)(below(2u) ? (value[which] + 1u > top ? top : value[which] + 1u) : below(top + 1u));
                value[KICKSEQ_STEPS] = (uint8_t)(value[KICKSEQ_STEPS] < 2u ? 2u : value[KICKSEQ_STEPS] > 16u ? 16u : value[KICKSEQ_STEPS]);
                moves++;
            }
            clock_tick(&clock, CALL);
            at = run_one(&seq, value, clock.beats, clock.phase, CALL, &hold);
            now = clock_q16(&clock, per);
            want = moving_want(&p, value, now, !k);
            same &= at == want;
            hits += want != KICKSEQ_NO_HIT;
            p.prev = now;
        }
    }
    printf("  values moving at the steps' entries: %u calls, %u hits, %u moves\n", (unsigned)calls, (unsigned)hits, (unsigned)moves);
    check("values moved by cables: each step's hits from the loop of the values at its entry, the change from the next step's entry on", same && hits > 3000u);
}

/* a new LENGTH mid-run: the steps are counted again in the new LENGTH, and the rest of the step it is in plays nothing */
static void run_length_change(void)
{
    static kickseq_t seq;
    uint8_t value[KICKSEQ_NVALUE];
    bank_clock_t clock;
    uint32_t hold = 0u, k, quiet = 1u, fired = 0u, entered = 0u;
    power_on(value);
    value[KICKSEQ_HITS] = 3;                    /* at 0, 5.33 and 10.67 steps */
    clock_start(&clock, 120.0);
    rest_one(&seq);
    while (clock_q16(&clock, 1u) < 85197u) {      /* 1.3 beats */
        clock_tick(&clock, CALL);
        run_one(&seq, value, clock.beats, clock.phase, CALL, &hold);
    }
    value[KICKSEQ_LENGTH] = 5;                  /* step 5 of 1/16 is step 10.4 of 1/32: no step starts in the next calls, and the hit at 10.67 is left */
    for (k = 0u; k < 4u; k++) {
        clock_tick(&clock, CALL);
        quiet &= run_one(&seq, value, clock.beats, clock.phase, CALL, &hold) == KICKSEQ_NO_HIT;
    }
    check("a new LENGTH mid-run: no hit in the call of the change, nor in the next three", quiet && seq.count == (uint32_t)(clock_q16(&clock, 8u) >> 16));
    value[KICKSEQ_HITS] = 16;                   /* from the next step's entry: a hit on each step */
    for (k = 0u; k < 200u; k++) {               /* each step of 1/32 has a hit at its start: in the call that enters it, at the frame where the clock goes over it */
        uint64_t before = clock_q16(&clock, 8u), now;
        int32_t at, want;
        clock_tick(&clock, CALL);
        at = run_one(&seq, value, clock.beats, clock.phase, CALL, &hold);
        now = clock_q16(&clock, 8u);
        want = now >> 16 > before >> 16 ? (int32_t)((((now >> 16) << 16) - before) * CALL / (now - before)) : KICKSEQ_NO_HIT;
        fired += at != KICKSEQ_NO_HIT && at == want;
        entered += want != KICKSEQ_NO_HIT;
        quiet &= at == want;
    }
    check("after it, a hit for each step the new LENGTH starts, at its frame", quiet && fired == entered && fired > 10u);
}

/* PER BAR's place from the steps since PLAY: the same gate as the law's (t from loop L's start) while STEPS stays */
static void gate_from_count(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    uint32_t k, loop, ok = 1u, bars = 0u;
    for (k = 0u; k < 20000u; k++) {
        int32_t t;
        values_random(value);
        value[KICKSEQ_GATE] = (uint8_t)(1u + below(127u));
        loop = below(4u) ? below(8u) : below(1u << 20);
        t = (int32_t)below(seqlaw_steps(value) * Q);
        bars += value[KICKSEQ_PER] == 0u;
        ok &= kickseq_gate_of(value, loop * seqlaw_steps(value), t) == seqlaw_gate(value, t, loop);
    }
    check("a hit's gate from its step since PLAY: the law's, PER BAR and PER LOOP, every LENGTH and CYCLES", ok && bars > 5000u);
    for (k = 0u, ok = 1u, bars = 0u; k < 20000u; k++) {          /* PER BAR: a hit's gate is the same at the same step since PLAY, whatever the loop's length */
        uint32_t since = below(1u << 20), steps = 1u + below(64u), other = 1u + below(64u), part = below(Q);
        uint32_t gate;
        values_random(value);
        value[KICKSEQ_GATE] = (uint8_t)(1u + below(127u)), value[KICKSEQ_PER] = 0, value[KICKSEQ_DEPTH] = 127;
        value[KICKSEQ_STEPS] = (uint8_t)steps;
        gate = kickseq_gate_of(value, since - since % steps, (int32_t)((since % steps) << 16 | part));
        value[KICKSEQ_STEPS] = (uint8_t)other;          /* STEPS moved in the step: the loop's start stays until the next entry */
        ok &= gate == kickseq_gate_of(value, since - since % steps, (int32_t)((since % steps) << 16 | part));
        ok &= gate == kickseq_gate_of(value, since - since % other, (int32_t)((since % other) << 16 | part));
        bars += steps % 3u != other % 3u;
    }
    check("PER BAR: the gate curve runs from PLAY, it does not jump when STEPS changes", ok && bars > 5000u);
}

/* after kickseq_rest the same values give the same frames again */
static void rest_again(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    tally_t a = { 0 }, b = { 0 };
    uint32_t keep = seed;
    power_on(value);
    value[KICKSEQ_HITS] = 9, value[KICKSEQ_CURVE] = 100, value[KICKSEQ_BRANCHES] = 2, value[KICKSEQ_GATE] = 90, value[KICKSEQ_DEPTH] = 80, value[KICKSEQ_SHAPE] = 106;
    check("STOP and PLAY: the same values play the same", run_as_player(value, 133.0, 3000u, 1, &a));
    seed = keep;
    check("and again after kickseq_rest", run_as_player(value, 133.0, 3000u, 1, &b) && a.hits == b.hits && a.held == b.held && a.hits > 50u);
}

/* the step count past 2^32 (years of play with no STOP): the run goes on, a hit a step, and returns */
static void count_wraps(void)
{
    static kickseq_t seq;
    uint8_t value[KICKSEQ_NVALUE];
    uint32_t hold, k, hits = 0, step = 65536u * 4u / 16u;      /* a sixteenth at 1/16: 2^32 / 4 a step */
    power_on(value);
    value[KICKSEQ_HITS] = 16, value[KICKSEQ_STEPS] = 1;
    rest_one(&seq);
    seq.moving = 1, seq.per = 4, seq.beats = 0x3FFFFFFFu, seq.clock_phase = 0xA0000000u;  /* step 0xFFFFFFFE and a half: the calls go on past 0xFFFFFFFF to 0 */
    for (k = 0; k < 8u; k++) {
        uint32_t phase = seq.clock_phase + step * 65536u, beats = seq.beats + (phase < seq.clock_phase);
        hits += run_one(&seq, value, beats, phase, CALL, &hold) != KICKSEQ_NO_HIT;
    }
    check("the step count wraps past 2^32: each call returns, a hit for each step entered", hits == 8u && seq.count < 8u);
}

int main(void)
{
    printf("sizeof(kickseq_t) %u bytes\n", (unsigned)sizeof(kickseq_t));
    run_four_on_the_floor();
    run_stop_at_64();
    run_random();
    run_dense();
    branches();
    run_moving();
    run_length_change();
    gate_from_count();
    rest_again();
    count_wraps();
    printf("kickseq_test: %s\n", failed ? "FAIL" : "ok");
    return failed;
}

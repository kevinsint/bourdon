/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The KICK's sequencer on this computer: the cells of the loop (against the float prototype's, as strings), the variations, the roll,
 * the gate, PROB, JITTER and SWING, then kickseq_run on a clock made as drone_bank_run makes it: the frame of each hit, none lost,
 * none twice. Build it as tests/run_host_tests.sh does. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "kickseq.h"
#include "kickseq_reference.h"                /* today's law before its loop was kept (e9a0703): the kept code against it, hit for hit */

#define RATE (24e6 / 544.0)
#define CALL 256u                       /* the frames of a call */
#define ROOM 4096u

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

static void power_on(uint8_t *value)
{
    uint32_t k;
    for (k = 0u; k < KICKSEQ_NVALUE; k++) value[k] = kickseq_spec[k].start;
}

/* the cells of loop `loop` as text: X a hit, . none */
static void cells_text(const uint8_t *value, uint32_t loop, char *text)
{
    uint8_t cell[KICKSEQ_STEPS_TOP];
    uint32_t k;
    kickseq_cells(value, loop, cell);
    for (k = 0u; k < KICKSEQ_STEPS_TOP; k++) text[k] = cell[k] ? 'X' : '.';
    text[KICKSEQ_STEPS_TOP] = 0;
}
static int cells_are(const uint8_t *value, uint32_t loop, const char *want)
{
    char text[KICKSEQ_STEPS_TOP + 1];
    cells_text(value, loop, text);
    return strcmp(text, want) == 0;
}
static uint32_t cells_count(const uint8_t *value, uint32_t loop)
{
    uint8_t cell[KICKSEQ_STEPS_TOP];
    uint32_t k, hits = 0u;
    kickseq_cells(value, loop, cell);
    for (k = 0u; k < KICKSEQ_STEPS_TOP; k++) hits += cell[k];
    return hits;
}

static void hits_on_the_floor(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    power_on(value);
    value[KICKSEQ_HITS] = 4;
    check("HITS 4, STEPS 16: four on the floor", cells_are(value, 0u, "X...X...X...X..."));
    value[KICKSEQ_HITS] = 0;
    check("HITS 0: none", cells_are(value, 0u, "................"));
    value[KICKSEQ_HITS] = 16;
    check("HITS 16: all", cells_are(value, 0u, "XXXXXXXXXXXXXXXX"));
    value[KICKSEQ_HITS] = 10;
    value[KICKSEQ_STEPS] = 8;
    check("HITS above STEPS: STEPS hits, none past STEPS", cells_are(value, 0u, "XXXXXXXX........"));
    value[KICKSEQ_STEPS] = 0;
    check("STEPS 0 is taken as 1", cells_are(value, 0u, "X..............."));
}

/* the float prototype's cells (local/kickseq/seq_proto.h) for the same values, taken from its output */
static void prototype_cells(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    static const uint8_t brk[4] = { 16, 32, 64, 112 };
    static const char *const brk_cells[4] = { "X...X...X..X....", "X...X..X...X....", "X..X...X..X.....", ".X....X...X...X." };
    uint32_t k;
    char what[100];
    power_on(value);
    value[KICKSEQ_HITS] = 4;
    value[KICKSEQ_DICE] = 1;
    for (k = 0u; k < 4u; k++) {
        value[KICKSEQ_BREAK] = brk[k];
        snprintf(what, sizeof what, "DICE 1 HITS 4 BREAK %u: the prototype's cells", (unsigned)brk[k]);
        check(what, cells_are(value, 0u, brk_cells[k]));
    }
    value[KICKSEQ_DICE] = 2;
    value[KICKSEQ_BREAK] = 64;
    check("DICE 2 HITS 4 BREAK 64: the prototype's cells", cells_are(value, 0u, "X....X.X......X."));
    value[KICKSEQ_DICE] = 1;
    value[KICKSEQ_HITS] = 5;
    check("DICE 1 HITS 5 BREAK 64: the prototype's cells", cells_are(value, 0u, "X.X..X..X..X...."));
    power_on(value);
    value[KICKSEQ_HITS] = 4;
    value[KICKSEQ_DICE] = 1;
    value[KICKSEQ_VARY] = 80;
    check("VARY 80 EVERY 4 loop 3: the prototype's cells", cells_are(value, 3u, "X...X..XX...XX.."));
    check("VARY 80 EVERY 4 loop 7: the prototype's cells", cells_are(value, 7u, "X...X...XX..X..X"));
    check("VARY 80 EVERY 4 loop 2 is the base", cells_are(value, 2u, "X...X...X...X..."));
    value[KICKSEQ_VARY] = 127;
    value[KICKSEQ_EVERY] = 3;
    value[KICKSEQ_BREAK] = 40;
    check("VARY 127 EVERY 1 BREAK 40 loop 1: the prototype's cells", cells_are(value, 1u, "X...X..XXX.X..XX"));
    check("VARY 127 EVERY 1 BREAK 40 loop 8 is loop 0's", cells_are(value, 8u, "X..XX......X.X.."));
    /* the prototype's roll counts of its loop 3 (VARY 80, EVERY 4): 3 . . . 1 . . 3 1 . . . 2 3 . . with its ROLL 0 plus VARY / 2 */
    power_on(value);
    value[KICKSEQ_HITS] = 4;
    value[KICKSEQ_DICE] = 1;
    value[KICKSEQ_VARY] = 80;
    {
        static const uint8_t want[KICKSEQ_STEPS_TOP] = { 3, 0, 0, 0, 1, 0, 0, 3, 1, 0, 0, 0, 2, 3, 0, 0 };
        kickseq_hit_t hit[KICKSEQ_ROLL_TOP];
        int same = 1;
        for (k = 0u; k < KICKSEQ_STEPS_TOP; k++) same &= kickseq_step_hits(value, 3u * 16u + k, hit) == want[k];
        check("VARY 80 EVERY 4 loop 3: the prototype's roll counts", same);
    }
}

static void base_loop_laws(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    uint32_t dice, h, brk, ok_first = 1u, ok_count = 1u, same_turn = 1u;
    power_on(value);
    for (dice = 0u; dice < 128u; dice++)
        for (h = 0u; h <= 16u; h++) {
            value[KICKSEQ_DICE] = (uint8_t)dice;
            value[KICKSEQ_HITS] = (uint8_t)h;
            for (brk = 0u; brk < 128u; brk++) {
                uint8_t cell[KICKSEQ_STEPS_TOP];
                value[KICKSEQ_BREAK] = (uint8_t)brk;
                ok_count &= cells_count(value, 0u) == h;
                kickseq_cells(value, 0u, cell);
                if (h >= 1u && h <= 8u && brk < 97u) ok_first &= cell[0];
            }
        }
    check("BREAK below 97 never moves the hit on step 0 (every DICE, HITS 1 .. 8)", ok_first);
    check("the number of hits is HITS for every BREAK and DICE", ok_count);
    value[KICKSEQ_HITS] = 5;
    value[KICKSEQ_BREAK] = 64;
    for (dice = 0u; dice < 16u; dice++) {
        uint8_t plain[KICKSEQ_STEPS_TOP], turned[KICKSEQ_STEPS_TOP];
        uint32_t k;
        value[KICKSEQ_DICE] = (uint8_t)dice;
        value[KICKSEQ_SHIFT] = 0;
        kickseq_cells(value, 0u, plain);
        value[KICKSEQ_SHIFT] = 3;
        kickseq_cells(value, 0u, turned);
        for (k = 0u; k < KICKSEQ_STEPS_TOP; k++) same_turn &= turned[(k + 3u) % KICKSEQ_STEPS_TOP] == plain[k];
    }
    check("SHIFT 3 turns the loop three steps later", same_turn);
    value[KICKSEQ_HITS] = 4;
    value[KICKSEQ_BREAK] = 0;
    value[KICKSEQ_SHIFT] = 3;
    check("SHIFT 3 of four on the floor", cells_are(value, 0u, "...X...X...X...X"));
}

static void variations(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    uint32_t loop, every_choice, never = 1u, as_said = 1u, back = 1u, new_each = 0u;
    static const uint8_t every_of[4] = { 8, 4, 2, 1 };
    power_on(value);
    value[KICKSEQ_HITS] = 4;
    value[KICKSEQ_DICE] = 1;
    for (loop = 0u; loop < 200u; loop++) never &= !kickseq_varies(value, loop);
    check("VARY 0 never varies", never);
    value[KICKSEQ_VARY] = 80;
    for (loop = 0u; loop < 16u; loop++) as_said &= kickseq_varies(value, loop) == (loop % 4u == 3u);
    check("EVERY 4: loops 3, 7, 11, 15 vary and no other", as_said);
    value[KICKSEQ_EVERY] = 3;
    for (loop = 0u, as_said = 1u; loop < 16u; loop++) as_said &= kickseq_varies(value, loop) != 0;
    check("EVERY 1: every loop varies", as_said);
    value[KICKSEQ_EVERY] = 4;
    for (loop = 0u, as_said = 1u; loop < 16u; loop++) as_said &= kickseq_varies(value, loop) != 0;
    check("EVERY's last choice: every loop varies", as_said);
    value[KICKSEQ_VARY] = 127;
    for (every_choice = 0u; every_choice < 4u; every_choice++) {
        uint32_t differ = 0u;
        value[KICKSEQ_EVERY] = (uint8_t)every_choice;
        for (loop = 0u; loop < 64u; loop++) {
            char a[KICKSEQ_STEPS_TOP + 1], b[KICKSEQ_STEPS_TOP + 1], c[KICKSEQ_STEPS_TOP + 1];
            cells_text(value, loop, a);
            cells_text(value, loop + KICKSEQ_LOOPS * every_of[every_choice], b);
            cells_text(value, loop + 1u, c);
            back &= strcmp(a, b) == 0;
            differ |= strcmp(a, c) != 0;
        }
        back &= differ;
    }
    check("the 8 variations come back after 8 * EVERY loops (and the loops between differ)", back);
    value[KICKSEQ_EVERY] = 4;
    for (loop = 0u; loop < 64u; loop++) {
        char a[KICKSEQ_STEPS_TOP + 1], b[KICKSEQ_STEPS_TOP + 1];
        cells_text(value, loop, a);
        cells_text(value, loop + KICKSEQ_LOOPS, b);
        new_each |= strcmp(a, b) != 0;
    }
    check("EVERY's last choice: loop L and loop L + 8 differ somewhere", new_each);
}

/* the hits of step `count` as a list; returns how many */
static uint32_t step_hits_of(const uint8_t *value, uint32_t count, kickseq_hit_t *hit)
{
    return kickseq_step_hits(value, count, hit);
}

static void roll(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    kickseq_hit_t hit[KICKSEQ_ROLL_TOP];
    uint32_t k, n, ok_zero = 1u, ok_full = 1u, ok_16 = 1u, ok_inside = 1u, level;
    power_on(value);
    value[KICKSEQ_HITS] = 4;
    value[KICKSEQ_DICE] = 1;
    for (k = 0u; k < KICKSEQ_STEPS_TOP; k++) ok_zero &= step_hits_of(value, k, hit) == (k % 4u == 0u ? 1u : 0u);
    check("ROLL 0: one hit a step with a hit, none elsewhere", ok_zero);
    value[KICKSEQ_ROLL] = 127;
    for (k = 0u; k < KICKSEQ_STEPS_TOP; k += 4u) ok_full &= step_hits_of(value, k, hit) == 8u;
    check("ROLL 127: 8 hits for every hit", ok_full);
    value[KICKSEQ_ROLL] = 16;
    for (k = 0u; k < KICKSEQ_STEPS_TOP; k += 4u) ok_16 &= step_hits_of(value, k, hit) == (k == 12u ? 2u : 1u);
    check("ROLL 16, four on the floor: only the loop's last hit (step 12) rolls", ok_16);
    value[KICKSEQ_ROLL] = 127;
    for (k = 0u; k < KICKSEQ_STEPS_TOP; k += 4u) {
        n = step_hits_of(value, k, hit);
        for (level = 0u; level < n; level++) ok_inside &= hit[level].at_q16 >= 0 && hit[level].at_q16 < 2 * 65536;
    }
    value[KICKSEQ_HITS] = 16;
    for (k = 0u; k < KICKSEQ_STEPS_TOP; k++) {
        n = step_hits_of(value, k, hit);
        for (level = 0u; level < n; level++) ok_inside &= hit[level].at_q16 >= 0 && hit[level].at_q16 < 65536;
    }
    check("a roll's hits stay inside the way to the next hit, two steps at most", ok_inside);
    value[KICKSEQ_HITS] = 1;
    {
        const uint8_t curve[3] = { 64, 127, 0 };
        int32_t gap[3][KICKSEQ_ROLL_TOP - 1];
        for (k = 0u; k < 3u; k++) {
            value[KICKSEQ_CURVE] = curve[k];
            n = step_hits_of(value, 0u, hit);
            check("ROLL 127 on one hit: 8 hits", n == 8u);
            for (level = 0u; level + 1u < n; level++) gap[k][level] = hit[level + 1u].at_q16 - hit[level].at_q16;
        }
        {
            int even = 1, shorter = 1, longer = 1;
            for (level = 0u; level + 2u < 8u; level++) {
                even &= gap[0][level] >= gap[0][level + 1u] - 2 && gap[0][level] <= gap[0][level + 1u] + 2;
                shorter &= gap[1][level + 1u] < gap[1][level];
                longer &= gap[2][level + 1u] > gap[2][level];
            }
            check("CURVE 64 spaces a roll's hits evenly", even);
            check("CURVE 127: each gap is shorter than the one before", shorter);
            check("CURVE 0: each gap is longer than the one before", longer);
        }
    }
}

static void gate_and_spread(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    kickseq_hit_t hit[KICKSEQ_ROLL_TOP];
    uint32_t k, low, high, plain = 1u, inside = 1u, differ = 0u, first = 0u;
    power_on(value);
    value[KICKSEQ_HITS] = 16;
    value[KICKSEQ_GATE] = 40;
    check("gate_q8 is GATE * 16", kickseq_gate_q8(value) == 640u);
    for (k = 0u; k < 64u; k++) plain &= kickseq_step_hits(value, k, hit) == 1u && hit[0].gate_q8 == 640u;
    check("SPREAD 0: every step's gate is GATE * 16", plain);
    kickseq_gate_range(value, &low, &high);
    check("SPREAD 0: the range is GATE's alone", low == 640u && high == 640u);
    value[KICKSEQ_SPREAD] = 127;
    kickseq_gate_range(value, &low, &high);
    check("SPREAD 127: the range is GATE / 4 .. GATE * 4 within 2 %", fabs(low - 160.0) <= 3.2 && fabs(high - 2560.0) <= 51.2);
    for (k = 0u; k < 256u; k++) {
        kickseq_step_hits(value, k, hit);
        inside &= hit[0].gate_q8 >= low && hit[0].gate_q8 <= high;
        if (!k) first = hit[0].gate_q8;
        differ |= hit[0].gate_q8 != first;
    }
    check("SPREAD 127: every step's gate is inside the range", inside);
    check("SPREAD 127: the steps' gates differ", differ);
    value[KICKSEQ_SPREAD] = 64;
    kickseq_gate_range(value, &low, &high);
    check("SPREAD 64: the range is GATE * 2^-1.01 .. 2^1.01 within 2 %", fabs(low - 640.0 * pow(2.0, -2.0 * 64.0 / 127.0)) <= 0.02 * low && fabs(high - 640.0 * pow(2.0, 2.0 * 64.0 / 127.0)) <= 0.02 * high);
    value[KICKSEQ_GATE] = 0;
    kickseq_gate_range(value, &low, &high);
    check("GATE 0: no gate at any SPREAD", low == 0u && high == 0u);
}

static void chance_jitter_swing(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    kickseq_hit_t hit[KICKSEQ_ROLL_TOP], again[KICKSEQ_ROLL_TOP];
    uint32_t k, played = 0u, all = 1u, none = 1u, twice = 1u, passes_differ = 0u;
    int32_t low = 0, high = 0;
    power_on(value);
    value[KICKSEQ_HITS] = 16;
    for (k = 0u; k < 1000u; k++) all &= kickseq_step_hits(value, k, hit) == 1u;
    check("PROB 127 plays every step", all);
    value[KICKSEQ_PROB] = 0;
    for (k = 0u; k < 1000u; k++) none &= kickseq_step_hits(value, k, hit) == 0u;
    check("PROB 0 plays none", none);
    value[KICKSEQ_PROB] = 64;
    for (k = 0u; k < 1000u; k++) {
        uint32_t n = kickseq_step_hits(value, k, hit), m = kickseq_step_hits(value, k, again);
        played += n;
        twice &= n == m && (!n || memcmp(hit, again, sizeof hit[0]) == 0);
    }
    check("PROB 64 plays about half of 1000 steps (40 to 60 %)", played >= 400u && played <= 600u);
    check("the same step gives the same list twice", twice);
    value[KICKSEQ_PROB] = 127;
    for (k = 0u; k < 16u; k++) none &= kickseq_step_hits(value, k, hit) == 1u && hit[0].at_q16 == 0;
    check("JITTER 0, SWING 0: every hit is at 0", none);
    value[KICKSEQ_JITTER] = 127;
    for (k = 0u; k < 1000u; k++) {
        kickseq_step_hits(value, k, hit);
        low = hit[0].at_q16 < low ? hit[0].at_q16 : low;
        high = hit[0].at_q16 > high ? hit[0].at_q16 : high;
        if (k >= 16u) {
            kickseq_step_hits(value, k - 16u, again);
            passes_differ |= hit[0].at_q16 != again[0].at_q16;
        }
    }
    check("JITTER 127: a hit is early or late by half a step at most, both ways", low >= -32768 && high <= 32768 && low < -20000 && high > 20000);
    check("JITTER 127: the same place differs from pass to pass", passes_differ);
    value[KICKSEQ_JITTER] = 0;
    value[KICKSEQ_SWING] = 127;
    for (k = 0u, all = 1u; k < 16u; k++) {
        kickseq_step_hits(value, k, hit);
        all &= hit[0].at_q16 == ((k & 1u) ? 32768 : 0);
    }
    check("SWING 127: odd places are 32768 later, even ones at 0", all);
}

/* ---- kickseq_run on the bank's clock ---- */
typedef struct { uint32_t beats, phase, step; } bank_clock_t;
static void clock_start(bank_clock_t *clock, double bpm)
{
    clock->beats = clock->phase = 0u;
    clock->step = (uint32_t)(4294967296.0 * bpm / 60.0 * CALL / RATE + 0.5);
}
static void clock_tick(bank_clock_t *clock)      /* as drone_bank_run does */
{
    uint32_t before = clock->phase;
    clock->phase += clock->step;
    if (clock->phase < before) clock->beats++;
}
static double steps_now(const bank_clock_t *clock, uint32_t per)
{
    return (clock->beats + clock->phase / 4294967296.0) * per;
}

typedef struct {
    uint32_t at[ROOM], hold[ROOM], n;           /* the frame from the first call's start, and the hold */
    uint32_t call;
    uint32_t two_in_a_call;
} fired_t;
/* `calls` calls; the first hit's frame counts from the call 0 of `fired` */
static void play(kickseq_t *seq, const uint8_t *value, bank_clock_t *clock, uint32_t calls, fired_t *fired)
{
    uint32_t k;
    for (k = 0u; k < calls; k++, fired->call++) {
        uint32_t hold = 0u;
        int32_t at;
        clock_tick(clock);
        at = kickseq_run(seq, value, clock->beats, clock->phase, CALL, &hold);
        if (at == KICKSEQ_NO_HIT) continue;
        if (at < 0 || at >= (int32_t)CALL || fired->n >= ROOM) {
            fired->two_in_a_call += 1000u;
            continue;
        }
        fired->at[fired->n] = fired->call * CALL + (uint32_t)at;
        fired->hold[fired->n++] = hold;
    }
}

static void run_four_on_the_floor(void)
{
    static kickseq_t seq;
    static fired_t fired;
    bank_clock_t clock;
    uint8_t value[KICKSEQ_NVALUE];
    uint32_t k, bars = 16u, spaced = 1u, held = 1u, follows = 1u;
    const double quarter = RATE * 60.0 / 120.0;
    power_on(value);
    value[KICKSEQ_HITS] = 4;
    value[KICKSEQ_GATE] = 16;
    clock_start(&clock, 120.0);
    kickseq_rest(&seq);
    for (k = 0u; k < (uint32_t)(bars * 4u * quarter / CALL); k++) {
        play(&seq, value, &clock, 1u, &fired);
        follows &= seq.count == (uint32_t)steps_now(&clock, 4u);
    }
    check("120 BPM 1/16 four on the floor: the first hit is at frame 0 of the first call", fired.n && fired.at[0] == 0u);
    check("120 BPM 1/16 four on the floor: one hit a beat over 16 bars", fired.n == bars * 4u);
    for (k = 1u; k < fired.n; k++) {
        spaced &= fabs((double)(fired.at[k] - fired.at[k - 1u]) - quarter) <= 2.0;
        held &= fabs((double)fired.hold[k] - quarter / 4.0) <= 0.01 * quarter / 4.0;
    }
    check("the hits are 22059 frames apart within 2 frames", spaced);
    check("a hit's hold is GATE's frames within 1 %", held && fabs((double)fired.hold[0] - quarter / 4.0) <= 0.01 * quarter / 4.0);
    check("count follows the clock's step", follows);
    check("frames_a_step is a step's frames at the clock's speed", fabs((double)seq.frames_a_step - quarter / 4.0) <= 1.0);
}

/* calls until the next call would enter step `limit`, then PROB 0 for `after` more calls: only the hits of the steps before it, and
 * what they left in the queue, fire */
static void play_steps(kickseq_t *seq, uint8_t *value, bank_clock_t *clock, uint32_t per, uint32_t limit, uint32_t after, fired_t *fired)
{
    for (;;) {
        bank_clock_t next = *clock;
        clock_tick(&next);
        if ((uint32_t)steps_now(&next, per) >= limit) break;
        play(seq, value, clock, 1u, fired);
    }
    value[KICKSEQ_PROB] = 0;
    play(seq, value, clock, after, fired);
}

static void run_roll_loses_nothing(void)
{
    static kickseq_t seq;
    static fired_t fired;
    bank_clock_t clock;
    uint8_t value[KICKSEQ_NVALUE];
    kickseq_hit_t hit[KICKSEQ_ROLL_TOP];
    uint32_t cases, k, expected, steps = 4u * 16u;
    static const uint8_t hits_of[3] = { 8, 6, 4 }, curve_of[3] = { 127, 127, 0 };
    for (cases = 0u; cases < 3u; cases++) {
        char what[160];
        power_on(value);
        value[KICKSEQ_HITS] = hits_of[cases];
        value[KICKSEQ_ROLL] = 127;
        value[KICKSEQ_CURVE] = curve_of[cases];
        value[KICKSEQ_DIVISION] = 5;
        value[KICKSEQ_GATE] = 8;
        for (k = 0u, expected = 0u; k < steps; k++) expected += kickseq_step_hits(value, k, hit);
        memset(&fired, 0, sizeof fired);
        clock_start(&clock, 300.0);
        kickseq_rest(&seq);
        play_steps(&seq, value, &clock, 8u, steps, 40u, &fired);
        snprintf(what, sizeof what, "ROLL 127 at 300 BPM 1/32, HITS %u CURVE %u: %u hits over 4 loops, none lost, none twice (%u fired)", (unsigned)hits_of[cases], (unsigned)curve_of[cases], (unsigned)expected, (unsigned)fired.n);
        check(what, fired.n == expected && !fired.two_in_a_call);
    }
}

static void run_jitter_swing(void)
{
    static kickseq_t seq;
    static fired_t fired, again;
    bank_clock_t clock;
    uint8_t value[KICKSEQ_NVALUE];
    kickseq_hit_t hit[KICKSEQ_ROLL_TOP];
    double want[200];
    uint32_t k, j, n, expected = 0u, exact = 1u;
    const double step_frames = RATE * 60.0 / 120.0 / 4.0;
    power_on(value);
    value[KICKSEQ_HITS] = 16;
    value[KICKSEQ_JITTER] = 127;
    value[KICKSEQ_SWING] = 127;
    for (k = 0u; k <= 64u; k++) {      /* step 64's hit comes in only if it is early: step 63 puts it in */
        n = kickseq_step_hits(value, k, hit);
        if (k == 64u && (n == 0u || hit[0].at_q16 >= 0)) break;
        for (j = 0u; j < n; j++) want[expected++] = (k + (hit[j].at_q16 - (k == 0u ? hit[0].at_q16 : 0)) / 65536.0) * step_frames;
    }
    for (j = 1u; j < expected; j++)      /* the times in order, as the hits fire */
        for (k = j; k > 0u && want[k] < want[k - 1u]; k--) {
            double t = want[k];
            want[k] = want[k - 1u];
            want[k - 1u] = t;
        }
    clock_start(&clock, 120.0);
    kickseq_rest(&seq);
    play_steps(&seq, value, &clock, 4u, 64u, 24u, &fired);
    check("JITTER 127 and SWING 127, every step with a hit: each fires once over 64 steps", fired.n == expected && !fired.two_in_a_call);
    for (k = 0u; k < fired.n && k < expected; k++) exact &= fabs((double)fired.at[k] - want[k]) <= 2.0 * CALL;
    check("JITTER 127 and SWING 127: each hit is where the pattern puts it, two calls late at most", exact);
    check("the first hit after a rest is at frame 0 even with JITTER", fired.n && fired.at[0] == 0u);
    value[KICKSEQ_PROB] = 127;
    clock_start(&clock, 120.0);
    kickseq_rest(&seq);
    play_steps(&seq, value, &clock, 4u, 64u, 24u, &again);
    check("after kickseq_rest the same values give the same frames again", again.n == fired.n && memcmp(again.at, fired.at, fired.n * sizeof fired.at[0]) == 0);
}

static void run_division_change(void)
{
    static kickseq_t seq;
    static fired_t fired;
    bank_clock_t clock;
    uint8_t value[KICKSEQ_NVALUE];
    uint32_t hold = 0u, k, quiet = 1u, crossed = 0u, after = fired.n;
    power_on(value);
    value[KICKSEQ_HITS] = 16;
    clock_start(&clock, 120.0);
    kickseq_rest(&seq);
    while (steps_now(&clock, 1u) < 1.3) play(&seq, value, &clock, 1u, &fired);
    check("a division change: the run so far fired a hit a step", fired.n == (uint32_t)(steps_now(&clock, 4u)) + 1u);
    value[KICKSEQ_DIVISION] = 5;      /* step 5 of 1/16 becomes step 10 of 1/32: no step starts for the next calls */
    for (k = 0u; k < 4u; k++) {
        clock_tick(&clock);
        quiet &= kickseq_run(&seq, value, clock.beats, clock.phase, CALL, &hold) == KICKSEQ_NO_HIT;
    }
    check("a DIVISION change mid-run fires no hit in the call of the change, nor in the next three", quiet);
    after = fired.n;
    for (k = 0u; k < 40u; k++) {
        double before = steps_now(&clock, 8u);
        play(&seq, value, &clock, 1u, &fired);
        crossed += (uint32_t)steps_now(&clock, 8u) - (uint32_t)before;
    }
    check("after a DIVISION change a hit fires for each step the new division starts", fired.n - after == crossed && !fired.two_in_a_call);
}


/* ---- the kept loop (Kevin's D12, 2026-12-18: "Yes, fix it now"): kickseq_run keeps its loop's cells and rolls from step to step, and works them out again only when a value they
 * come from changes. Beside the code of before (tests/kickseq_reference.h), with random values, a random tempo, calls of random lengths, and knobs that move from call to call as
 * the bank's cables move them (one to three of the twelve, by a step or a jump; now and then DIVISION, the DICE or EVERY; now and then STOP and PLAY): every hit's frame and its hold the same ---- */
static uint32_t same_seed = 20261218u;
static uint32_t same_below(uint32_t n)
{
    same_seed ^= same_seed << 13, same_seed ^= same_seed >> 17, same_seed ^= same_seed << 5;
    return same_seed % n;
}
static void same_values(uint8_t *value)        /* random values in their ranges; HITS, ROLL and JITTER often high, so that the dense loops come */
{
    uint32_t k;
    for (k = 0u; k < KICKSEQ_NVALUE; k++)
        value[k] = (uint8_t)same_below(kickseq_spec[k].top + 1u + (k < KICKSEQ_NKNOB ? 8u : 0u));     /* past the top now and then: kept in range as the engine does */
    if (same_below(2u))
        value[KICKSEQ_HITS] = (uint8_t)(8u + same_below(9u)), value[KICKSEQ_ROLL] = (uint8_t)(64u + same_below(64u));
    if (same_below(2u))                         /* short loops, each a variation: the kept loop changes at each loop */
        value[KICKSEQ_STEPS] = (uint8_t)(2u + same_below(6u)), value[KICKSEQ_VARY] = (uint8_t)(40u + same_below(88u)), value[KICKSEQ_EVERY] = (uint8_t)(3u + same_below(2u));
}
static void same_moved(uint8_t *value)         /* what the cables do to the knobs in a call: one to three of them, by a step or anywhere */
{
    uint32_t n = 1u + same_below(3u), k;
    for (k = 0u; k < n; k++) {
        uint32_t knob = same_below(KICKSEQ_NKNOB), top = kickseq_spec[knob].top;
        int32_t to = same_below(2u) ? (int32_t)value[knob] + (same_below(2u) ? 1 : -1) : (int32_t)same_below(top + 1u);
        value[knob] = (uint8_t)(to < 0 ? 0 : to > (int32_t)top ? (int32_t)top : to);
    }
    if (!same_below(40u))
        value[KICKSEQ_DIVISION] = (uint8_t)same_below(KICKSEQ_DIVISIONS);
    if (!same_below(40u))                       /* and the DICE or EVERY by hand */
        value[same_below(2u) ? KICKSEQ_DICE : KICKSEQ_EVERY] = (uint8_t)same_below(same_below(2u) ? 128u : KICKSEQ_EVERIES);
}
static void run_kept_as_before(void)
{
    static kickseq_t seq;
    static kickseq_ref_t ref;
    uint8_t value[KICKSEQ_NVALUE], ref_value[KICKSEQ_NVALUE];
    uint32_t run, call, calls = 0, hits = 0, moves = 0, k;
    int same = 1;
    for (run = 0u; run < 200u; run++) {
        bank_clock_t clock;
        clock_start(&clock, 30.0 + same_below(271u));
        same_values(value);
        kickseq_rest(&seq);
        kickseq_ref_rest(&ref);
        for (call = 0u; call < 128u; call++, calls++) {
            uint32_t frames = same_below(4u) ? CALL : 1u + same_below(CALL), hold = 0, ref_hold = 0;
            int32_t at, ref_at;
            if (!same_below(3u))
                same_moved(value), moves++;
            if (!same_below(500u))
                kickseq_rest(&seq), kickseq_ref_rest(&ref);
            clock_tick(&clock);
            for (k = 0u; k < KICKSEQ_NVALUE; k++)       /* as drone_seq_values gives them: each in its range, STEPS 1 or more */
                ref_value[k] = (uint8_t)kickseq_value(value, k);
            ref_value[KICKSEQ_STEPS] = ref_value[KICKSEQ_STEPS] ? ref_value[KICKSEQ_STEPS] : 1u;
            at = kickseq_run(&seq, ref_value, clock.beats, clock.phase, frames, &hold);
            ref_at = kickseq_ref_run(&ref, ref_value, clock.beats, clock.phase, frames, &ref_hold);
            same &= at == ref_at && (at == KICKSEQ_NO_HIT || hold == ref_hold) && seq.count == ref.count;
            hits += at != KICKSEQ_NO_HIT;
        }
    }
    printf("  the kept loop beside the code of before: %u calls, %u hits, %u calls with knobs moved\n", (unsigned)calls, (unsigned)hits, (unsigned)moves);
    check("the kept loop: every hit's frame and hold, and every step, as the code of before gives them (random values, tempos, call lengths, knobs moved by cables, DIVISION, STOP)",
          same && calls >= 20000u && hits > 2000u);
}
/* and the pure law the screen draws with: a step's hits, for random values and steps, as before */
static void step_hits_as_before(void)
{
    uint8_t value[KICKSEQ_NVALUE];
    kickseq_hit_t hit[KICKSEQ_ROLL_TOP];
    kickseq_ref_hit_t ref_hit[KICKSEQ_REF_ROLL_TOP];
    uint8_t cell[KICKSEQ_STEPS_TOP], ref_cell[KICKSEQ_STEPS_TOP];
    uint32_t k, j, n;
    int same = 1;
    for (k = 0u; k < 40000u; k++) {
        uint32_t count = same_below(4u) ? same_below(64u) : same_seed;
        same_values(value);
        n = kickseq_step_hits(value, count, hit);
        same &= n == kickseq_ref_step_hits(value, count, ref_hit);
        for (j = 0u; j < n && j < KICKSEQ_ROLL_TOP; j++)
            same &= hit[j].at_q16 == ref_hit[j].at_q16 && hit[j].gate_q8 == ref_hit[j].gate_q8;
        kickseq_cells(value, count / kickseq_steps(value), cell);
        kickseq_ref_cells(value, count / kickseq_steps(value), ref_cell);
        same &= !memcmp(cell, ref_cell, sizeof cell);
    }
    check("a step's hits and a loop's cells (the screen's law), for 40000 random values and steps: as before", same);
}

int main(void)
{
    printf("sizeof(kickseq_t) %u bytes\n", (unsigned)sizeof(kickseq_t));
    hits_on_the_floor();
    prototype_cells();
    base_loop_laws();
    variations();
    roll();
    gate_and_spread();
    chance_jitter_swing();
    run_four_on_the_floor();
    run_roll_loses_nothing();
    run_jitter_swing();
    run_division_change();
    run_kept_as_before();
    step_hits_as_before();
    printf("kickseq_test: %s\n", failed ? "FAIL" : "ok");
    return failed;
}

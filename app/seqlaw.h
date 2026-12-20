/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The sequencers' law: where the hits of a loop fall and how long each one's gate is, from the fifteen values of a sequencer. Every function
 * here is a pure function of the values, so the same values always give the same loops, for the engine and for the screen. It is the web
 * demo's law (local/seq_branches/core.js, Draft 10, the one Kevin approved: 2026-12-19, and PHASE on 2026-12-20) to the unit: tests/seqlaw_test.c proves it against
 * the demo's own numbers (tests/seqlaw_golden.h, from local/seq_branches/golden.js). A change of the law goes into core.js first, then here.
 * A hit's time `t` is in 1/65536 of a step from the loop's start: the hits are off the steps' grid (Kevin's D2: "Off the grid at LIN").
 *   STEPS     1 .. 64: the loop's length (0 is taken as 1; Kevin, 2026-12-20: "Limit seq length at 64": a saved value above 64 plays as 64)
 *   REST      0 .. 127: so many blank steps at the loop's end, taken from STEPS (one step always plays). The steps before them are the zone
 *   HITS      0 .. 64, held to the zone: hit k at zone x CURVE(k / HITS)
 *   CURVE     0 .. 127: where the hits fall, the ENV curves' law (drone_env_curve_q15, rising): 64 LIN, evenly; above it EXP, packed at the
 *             start; below it LOG, packed at the end
 *   ROT       0 .. 127: the hits turned so many whole steps later, inside the zone (the rests stay at the end)
 *   GRID      0 .. 11: OFF or so many points over the whole loop (16 24 32 48 64 96 128 192 256 384 512). Each hit goes to its nearest point in
 *             the zone; a hit on a taken point goes to the next free one (the one before at the zone's end), so EXP's packed start becomes
 *             a roll at the grid's rate. When the hits outnumber the points, the hits on one point play once
 *   BRANCHES  0 .. 3 (1 .. 4 loops): the trunk (the loop above), then BRANCHES - 1 branches, then the trunk again. A branch moves a quarter
 *             of the trunk's hits (one at least) early or late by a quarter or 3/8 of the way to the hit next to it (with GRID by whole
 *             points). A hit on the loop's start never moves, none goes into the rests, the hits keep their count and their order
 *   DICE      0 .. 127: every random choice comes from it, and from nothing else
 * The gate curve: one gate for each hit, read on a curve at the hit's own time; it never moves a hit.
 *   SHAPE     0 .. 127: FLAT RISE HILL FALL DIP SINE SQUARE at 0 21 42 64 85 106 127, a straight line from one to the next between them
 *   CYCLES    0 .. 7: the curve's turns in a bar of four beats (PER BAR) or in the loop (PER LOOP): 1/4 1/2 3/4 1 3/2 2 3 4
 *   PER       0 BAR: the curve runs on from PLAY; 1 LOOP: every loop starts it again, a part of a turn too (Kevin: "when partial, reset on
 *             loop start")
 *   GATE      0 .. 127: the gate where the curve is at its middle: 1/64 step at 1, twice as long each 14 places, 8 steps at 127; 0 OFF
 *   DEPTH     0 .. 127: how far the curve moves the gate: GATE's times 2^(-2 .. 2 octaves of DEPTH / 127)
 *   PHASE     0 .. 127 (Kevin, 2026-12-20: "add phase to seq gate length waveform"): the curve turned PHASE / 128 of a turn on, round the turn; PER BAR and
 *             PER LOOP both. 0 is the curve as it was before PHASE. It moves no hit
 *   LENGTH    0 .. 5: a step's length, 1/4 1/8 1/8T 1/16 1/16T 1/32 (what a bar is in steps, for PER BAR)
 * Whole numbers only, and no product above 32 bits (app/drone.h's rule: a 64-bit product is wrong on this processor). core.js works in
 * doubles where a product would pass 32 bits; each such place here says how it splits the product, to the same result.
 * It includes neither drone.h nor kickseq.h (kickseq.h takes its values' places from here), so it keeps its own copies of drone.h's curve
 * table and of the old law's random numbers (kickseq_random, frozen in tests/kickseq_reference.h): tests/seqlaw_test.c checks that they are the same. */
#ifndef SEQLAW_H
#define SEQLAW_H

#include <stdint.h>
#include "params.h"

enum { SEQLAW_STEPS, SEQLAW_HITS, SEQLAW_ROT, SEQLAW_REST,              /* layer 1 */
       SEQLAW_CURVE, SEQLAW_GRID, SEQLAW_BRANCHES, SEQLAW_PHASE,       /* layer 2 */
       SEQLAW_SHAPE, SEQLAW_CYCLES, SEQLAW_GATE, SEQLAW_DEPTH,         /* layer 3 */
       SEQLAW_NKNOB,                                                   /* the twelve places a knob holds */
       SEQLAW_LENGTH = SEQLAW_NKNOB, SEQLAW_PER, SEQLAW_DICE, SEQLAW_NVALUE };

#define SEQLAW_STEPS_TOP 64u
#define SEQLAW_HITS_TOP 64u             /* the most hits a loop has: the size of seqlaw_loop's list */
#define SEQLAW_GRIDS 12u
#define SEQLAW_BRANCHES_TOP 4u
#define SEQLAW_SHAPES 7u
#define SEQLAW_CYCLES_N 8u
#define SEQLAW_DIVISIONS 6u
#define SEQLAW_LIN 64u                  /* CURVE's straight line */
#define SEQLAW_Q 65536u                 /* a step, in the units of a hit's time and of a gate */

/* each value's top, what a click moves it, and its value at power-on. HITS and GATE: the kick's (silent, no gate); SEQ 1 .. 12 start
 * them elsewhere (the engine's) */
static const param_spec_t seqlaw_spec[SEQLAW_NVALUE] = {
    [SEQLAW_STEPS] = { SEQLAW_STEPS_TOP, 1, 16 }, [SEQLAW_HITS] = { SEQLAW_HITS_TOP, 1, 0 }, [SEQLAW_ROT] = { 127, 1, 0 },
    [SEQLAW_REST] = { 127, 1, 0 }, [SEQLAW_CURVE] = { 127, 4, SEQLAW_LIN }, [SEQLAW_GRID] = { SEQLAW_GRIDS - 1u, 1, 0 },
    [SEQLAW_BRANCHES] = { SEQLAW_BRANCHES_TOP - 1u, 1, 0 }, [SEQLAW_PHASE] = { 127, 4, 0 },
    [SEQLAW_SHAPE] = { 127, 4, 0 }, [SEQLAW_CYCLES] = { SEQLAW_CYCLES_N - 1u, 1, 3 },         /* FLAT; 1 turn */
    [SEQLAW_GATE] = { 127, 4, 0 }, [SEQLAW_DEPTH] = { 127, 4, 0 },
    [SEQLAW_LENGTH] = { SEQLAW_DIVISIONS - 1u, 1, 3 }, [SEQLAW_PER] = { 1, 1, 0 }, [SEQLAW_DICE] = { 127, 1, 0 },  /* 1/16, BAR */
};
static const uint8_t seqlaw_per_beat[SEQLAW_DIVISIONS] = { 1, 2, 3, 4, 6, 8 };                     /* LENGTH: steps a beat */
static const uint16_t seqlaw_grid_count[SEQLAW_GRIDS] = { 0, 16, 24, 32, 48, 64, 96, 128, 192, 256, 384, 512 };  /* GRID: points a loop */
static const uint8_t seqlaw_shape_at[SEQLAW_SHAPES] = { 0, 21, 42, 64, 85, 106, 127 };          /* SHAPE: where each preset is */
static const uint8_t seqlaw_turn_n[SEQLAW_CYCLES_N] = { 1, 1, 3, 1, 3, 2, 3, 4 };                /* CYCLES: n / d turns */
static const uint8_t seqlaw_turn_d[SEQLAW_CYCLES_N] = { 4, 2, 4, 1, 2, 1, 1, 1 };

static uint32_t seqlaw_value(const uint8_t *value, uint32_t which)      /* a value held in its range */
{
    return value[which] > seqlaw_spec[which].top ? seqlaw_spec[which].top : value[which];
}
static uint32_t seqlaw_steps(const uint8_t *value)
{
    uint32_t steps = seqlaw_value(value, SEQLAW_STEPS);
    return steps ? steps : 1u;
}
static uint32_t seqlaw_zone(const uint8_t *value)       /* the steps before the rests: where the hits are, 1 .. STEPS */
{
    uint32_t steps = seqlaw_steps(value), rest = seqlaw_value(value, SEQLAW_REST);
    return steps - (rest < steps - 1u ? rest : steps - 1u);
}
static uint32_t seqlaw_hits(const uint8_t *value)
{
    uint32_t hits = seqlaw_value(value, SEQLAW_HITS), zone = seqlaw_zone(value);
    return hits < zone ? hits : zone;
}
static uint32_t seqlaw_grid(const uint8_t *value) { return seqlaw_grid_count[seqlaw_value(value, SEQLAW_GRID)]; }    /* 0: OFF */
static uint32_t seqlaw_branches(const uint8_t *value) { return seqlaw_value(value, SEQLAW_BRANCHES) + 1u; }

/* every choice "the DICE's": 0 .. 65535, the same for the same three (the old law's kickseq_random, the demo's too). `use` tells what the
 * number is for (the demo's own numbers: who moves first, which way, how far), `i` which one of its kind */
enum { SEQLAW_USE_ORDER, SEQLAW_USE_WAY, SEQLAW_USE_FAR };
static uint32_t seqlaw_random(uint32_t dice, uint32_t use, uint32_t i)
{
    uint32_t x = (dice + 1u) * 0x9E3779B1u ^ (use + 1u) * 0x85EBCA6Bu ^ (i + 1u) * 0xC2B2AE35u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return x >> 16;
}

/* drone.h's drone_env_exp_q15: (e^(6 x) - 1) / (e^6 - 1), 32768 all of it, at x = i / 32 */
static const uint16_t seqlaw_exp_q15[33] = {
    0, 17, 37, 61, 91, 127, 169, 221, 283, 359, 450, 559, 691, 850, 1043, 1274, 1554, 1891, 2298, 2789, 3381, 4095, 4956, 5995, 7248, 8760,
    10583, 12783, 15436, 18636, 22496, 27152, 32768,
};
/* how far along the zone hit k is, 0 .. 32768, at x_q16 = k / HITS of the way (0 .. 65536): drone.h's drone_env_curve_q15 with `rising`
 * set, so CURVE places the hits as an envelope's CURVE shapes a stage that rises. It never goes back, so the hits come out in order */
static uint32_t seqlaw_curve_q15(uint32_t curve, uint32_t x_q16)
{
    uint32_t share, convex, at, x = x_q16 >= 65536u ? 32768u : x_q16 >> 1, toward;
    curve = curve > 127u ? 127u : curve;
    if (curve == SEQLAW_LIN)
        return x;
    share = curve > SEQLAW_LIN ? (curve - SEQLAW_LIN) * 32768u / (127u - SEQLAW_LIN) : (SEQLAW_LIN - curve) * 32768u / SEQLAW_LIN;
    convex = curve > SEQLAW_LIN;
    at = convex ? x_q16 : 65536u - (x_q16 > 65536u ? 65536u : x_q16);
    toward = at >= 65536u ? 32768u : seqlaw_exp_q15[at >> 11] + (((uint32_t)(seqlaw_exp_q15[(at >> 11) + 1u] - seqlaw_exp_q15[at >> 11]) * (at & 2047u)) >> 11);
    toward = convex ? toward : 32768u - toward;
    return ((32768u - share) * x + share * toward) >> 15;
}

/* THE GRID. Point n of it, in 1/65536 of a step: n x STEPS x 65536 / GRID (up to 2^31, more than a product may be) as its whole steps and
 * the rest, each part under 2^25 (n x STEPS <= 32768, the rest x 65536 < 2^25) */
static uint32_t seqlaw_point(uint32_t steps, uint32_t grid, uint32_t n)
{
    uint32_t whole = n * steps / grid, rest = n * steps % grid;
    return whole * SEQLAW_Q + rest * SEQLAW_Q / grid;
}
static uint32_t seqlaw_points(uint32_t steps, uint32_t zone, uint32_t grid)     /* the points before the rests */
{
    return (zone * grid + steps - 1u) / steps;
}
/* the point nearest to t: (2 t GRID + STEPS 65536) / (2 STEPS 65536) down, with t = a 65536 + b: (2 a GRID + STEPS + 2 b GRID / 65536) / 2 STEPS
 * (2 b GRID < 2^26) */
static uint32_t seqlaw_nearest(uint32_t steps, uint32_t grid, uint32_t t)
{
    return (2u * (t >> 16) * grid + steps + ((2u * (t & 65535u) * grid) >> 16)) / (2u * steps);
}

/* GRID: each hit, in the order of their times, on its nearest point in the zone; on a taken point the next free one, the one before at the
 * zone's end; more hits than points: one hit a point. `t` in, then the points' times out; returns how many */
static uint32_t seqlaw_snap(const uint8_t *value, int32_t *t, uint32_t n)
{
    uint32_t steps = seqlaw_steps(value), grid = seqlaw_grid(value), top, at, i, kept = 0u;
    if (!grid || !n)
        return n;
    top = seqlaw_points(steps, seqlaw_zone(value), grid) - 1u;
    for (i = 0u; i < n; i++) {                  /* the hits are in order, so their points never go back */
        at = seqlaw_nearest(steps, grid, (uint32_t)t[i]);
        t[i] = (int32_t)(at < top ? at : top);
    }
    if (n > top + 1u) {
        for (i = 0u; i < n; i++)
            if (!kept || t[i] != t[kept - 1u])
                t[kept++] = t[i];
        n = kept;
    } else {
        for (i = 1u; i < n; i++)
            t[i] = t[i] > t[i - 1u] + 1 ? t[i] : t[i - 1u] + 1;
        t[n - 1u] = t[n - 1u] < (int32_t)top ? t[n - 1u] : (int32_t)top;
        for (i = n - 1u; i-- > 0u;)
            t[i] = t[i] < t[i + 1u] - 1 ? t[i] : t[i + 1u] - 1;
    }
    for (i = 0u; i < n; i++) t[i] = (int32_t)seqlaw_point(steps, grid, (uint32_t)t[i]);
    return n;
}

/* turns t[0 .. n) so that t[from] comes first, in place: three turns over */
static void seqlaw_reverse(int32_t *t, uint32_t low, uint32_t high)    /* t[low .. high) back to front */
{
    int32_t keep;
    for (; low + 1u < high; low++, high--) {
        keep = t[low];
        t[low] = t[high - 1u];
        t[high - 1u] = keep;
    }
}
static void seqlaw_rotate(int32_t *t, uint32_t n, uint32_t from)
{
    seqlaw_reverse(t, 0u, from);
    seqlaw_reverse(t, from, n);
    seqlaw_reverse(t, 0u, n);
}

/* the trunk's hits in the order of their times. Hit k is at zone x curve(k / HITS) + ROT steps; past the zone's end it comes round to its
 * start. The curve never goes back, so the hits that come round are the last ones and all of them fall before ROT's step, where the
 * others start: turning the list puts it in order (core.js sorts it, to the same list) */
static uint32_t seqlaw_trunk(const uint8_t *value, int32_t *t)
{
    uint32_t zone = seqlaw_zone(value), hits = seqlaw_hits(value), rot = seqlaw_value(value, SEQLAW_ROT) % zone;
    uint32_t curve = seqlaw_value(value, SEQLAW_CURVE), k, at, round = hits;
    for (k = 0u; k < hits; k++) {
        at = zone * seqlaw_curve_q15(curve, k * SEQLAW_Q / hits) * 2u + rot * SEQLAW_Q;      /* under 2 zones: 2^24 */
        if (at >= zone * SEQLAW_Q) {
            at -= zone * SEQLAW_Q;
            round = round < k ? round : k;
        }
        t[k] = (int32_t)at;
    }
    seqlaw_rotate(t, hits, round);
    return seqlaw_snap(value, t, hits);
}

/* THE BRANCHES. Who moves first: the hits not on the loop's start in the DICE's order, kept as a heap (the smallest on top) of
 * random << 7 | hit, so two hits never tie and a tie of the random numbers goes to the first hit, as core.js's sort. Each branch has its own
 * 128 numbers of the DICE's (branch x 128 + hit, here and in seqlaw_move): that is not STEPS' top, and it stays when STEPS stops at 64, so every
 * saved pattern keeps its branches */
static void seqlaw_sift(uint32_t *heap, uint32_t n, uint32_t at)
{
    uint32_t level, child, keep;
    for (level = 0u; level < 8u; level++) {     /* 64 keys are 6 levels deep; 8 turns are more than enough */
        child = 2u * at + 1u;
        if (child >= n)
            return;
        child += child + 1u < n && heap[child + 1u] < heap[child];
        if (heap[at] <= heap[child])
            return;
        keep = heap[at];
        heap[at] = heap[child];
        heap[child] = keep;
        at = child;
    }
}
static uint32_t seqlaw_order(uint32_t dice, uint32_t branch, const int32_t *t, uint32_t n, uint32_t *heap)
{
    uint32_t i, movers = 0u;
    for (i = 0u; i < n; i++)
        if (t[i] > 0)
            heap[movers++] = seqlaw_random(dice, SEQLAW_USE_ORDER, branch * 128u + i) << 7 | i;
    for (i = movers / 2u; i-- > 0u;) seqlaw_sift(heap, movers, i);
    return movers;
}
static uint32_t seqlaw_next(uint32_t *heap, uint32_t *movers)            /* the next hit to try: the heap's top */
{
    uint32_t top = heap[0] & 127u;
    heap[0] = heap[--*movers];
    seqlaw_sift(heap, *movers, 0u);
    return top;
}
/* hit i of a branch tries its way (the DICE's), then the other: a quarter or 3/8 (the DICE's) of its room to the next hit, or the zone's
 * edge, that way; with GRID (`at` in points, `end` the zone's points) one point at least and never onto the next. Returns 1 when it moved */
static uint32_t seqlaw_move(uint32_t dice, uint32_t branch, int32_t *at, uint32_t n, uint32_t i, int32_t end, uint32_t grid)
{
    int32_t first = seqlaw_random(dice, SEQLAW_USE_WAY, branch * 128u + i) & 1u ? 1 : -1, way, wall, room, far;
    int32_t eighths = 2 + (int32_t)(seqlaw_random(dice, SEQLAW_USE_FAR, branch * 128u + i) % 2u);
    uint32_t pass;
    for (pass = 0u; pass < 2u; pass++) {
        way = pass ? -first : first;
        wall = way > 0 ? (i + 1u < n ? at[i + 1u] : end) : (i > 0u ? at[i - 1u] : 0);
        room = wall > at[i] ? wall - at[i] : at[i] - wall;
        far = room * eighths / 8;                                       /* room < 2^23 */
        if (grid)
            far = room - 1 < (far > 1 ? far : 1) ? room - 1 : (far > 1 ? far : 1);   /* signed: a room of 0 moves nothing */
        if (far < 1)
            continue;
        at[i] += way * far;
        return 1u;
    }
    return 0u;
}
/* branch `branch` (1 .. 3) of the trunk's hits t[0 .. n), in place: a quarter of them move (one at least, round(n / 4)) */
static void seqlaw_branch(const uint8_t *value, uint32_t branch, int32_t *t, uint32_t n)
{
    uint32_t heap[SEQLAW_HITS_TOP], steps = seqlaw_steps(value), grid = seqlaw_grid(value), dice = seqlaw_value(value, SEQLAW_DICE);
    uint32_t moves = (n + 2u) / 4u, moved = 0u, movers = seqlaw_order(dice, branch, t, n, heap), i;
    int32_t end = (int32_t)(grid ? seqlaw_points(steps, seqlaw_zone(value), grid) : seqlaw_zone(value) * SEQLAW_Q);
    moves = moves ? moves : 1u;
    if (grid)                                   /* a hit's place in points: the trunk's are points, so the way back gives them again */
        for (i = 0u; i < n; i++) t[i] = (int32_t)seqlaw_nearest(steps, grid, (uint32_t)t[i]);
    while (movers && moved < moves)             /* at most n turns: each takes one hit off the heap */
        moved += seqlaw_move(dice, branch, t, n, seqlaw_next(heap, &movers), end, grid);
    if (grid)
        for (i = 0u; i < n; i++) t[i] = (int32_t)seqlaw_point(steps, grid, (uint32_t)t[i]);
}

/* loop `loop`'s hits (counted from PLAY, from 0): its times in 1/65536 of a step from the loop's start, in order, in t (room for
 * SEQLAW_HITS_TOP); returns how many. Loop `loop` plays branch loop % BRANCHES: 0 the trunk */
static uint32_t seqlaw_loop(const uint8_t *value, uint32_t loop, int32_t *t)
{
    uint32_t n = seqlaw_trunk(value, t), branch = loop % seqlaw_branches(value);
    if (branch)
        seqlaw_branch(value, branch, t, n);
    return n;
}

/* THE GATE CURVE. Where the curve is at time t (0 or more) of loop `loop`, 0 .. 65535 of a turn. A turn is d / n of a bar (PER BAR) or of
 * the loop (PER LOOP); in 1/65536 of a step m = span x 65536, span = d x the bar's steps (up to 128) or d x STEPS (up to 256). BAR: the loop's
 * start is ((loop % span) (STEPS n % span) % span) 65536, so a long play stays exact; t is taken modulo m first, so t x n stays under 2^27.
 * PHASE turns the curve on: 512 of the 65536 a click, `& 65535` takes it round the turn */
static uint32_t seqlaw_place(const uint8_t *value, int32_t t, uint32_t loop)
{
    uint32_t cycles = seqlaw_value(value, SEQLAW_CYCLES), n = seqlaw_turn_n[cycles], d = seqlaw_turn_d[cycles], steps = seqlaw_steps(value);
    uint32_t span, m, start = 0u;
    if (seqlaw_value(value, SEQLAW_PER))
        span = d * steps;
    else {
        span = d * 4u * seqlaw_per_beat[seqlaw_value(value, SEQLAW_LENGTH)];
        start = (loop % span) * (steps * n % span) % span * SEQLAW_Q;
    }
    m = span * SEQLAW_Q;
    return ((start + (uint32_t)t % m * n) % m / span + seqlaw_value(value, SEQLAW_PHASE) * 512u) & 65535u;
}
/* one turn of a sine in 64 parts, -32768 .. 32768 (core.js's SINE_Q15) */
static const int32_t seqlaw_sine_q15[65] = {
    0, 3212, 6393, 9512, 12540, 15447, 18205, 20788, 23170, 25330, 27246, 28899, 30274, 31357, 32138, 32610, 32768, 32610, 32138, 31357, 30274,
    28899, 27246, 25330, 23170, 20788, 18205, 15447, 12540, 9512, 6393, 3212, 0, -3212, -6393, -9512, -12540, -15447, -18205, -20788, -23170,
    -25330, -27246, -28899, -30274, -31357, -32138, -32610, -32768, -32610, -32138, -31357, -30274, -28899, -27246, -25330, -23170, -20788,
    -18205, -15447, -12540, -9512, -6393, -3212, 0,
};
/* preset k (FLAT RISE HILL FALL DIP SINE SQUARE) at x (0 .. 65535 of a turn): -32768 .. 32768, the middle at 0 */
static int32_t seqlaw_preset_q15(uint32_t k, uint32_t x)
{
    int32_t mid = (int32_t)x - 32768, size = mid < 0 ? -mid : mid, i = (int32_t)(x >> 10);
    switch (k) {
    case 1: return mid;
    case 2: return 32768 - 2 * size;
    case 3: return -mid;
    case 4: return 2 * size - 32768;
    case 5: return i >= 64 ? 0 : seqlaw_sine_q15[i] + (((seqlaw_sine_q15[i + 1] - seqlaw_sine_q15[i]) * (int32_t)(x & 1023u)) >> 10);
    case 6: return x < 32768u ? 32768 : -32768;
    default: return 0;
    }
}
/* the curve at SHAPE and place: on a preset's place that preset, between two a straight line from one to the next, f / 65536 of the way.
 * (b - a) f / 65536 down: (b - a) up to 65536 and f up to 65536 pass 32 bits, so f a byte at a time (each product 2^24 at most); `>>` of a
 * number below 0 goes toward minus infinity, as core.js's Math.floor */
static int32_t seqlaw_shape_q15(const uint8_t *value, uint32_t place)
{
    uint32_t shape = seqlaw_value(value, SEQLAW_SHAPE), k = 0u, j, f;
    int32_t a, way;
    for (j = 0u; j + 2u < SEQLAW_SHAPES; j++)
        if (shape >= seqlaw_shape_at[j + 1u])
            k = j + 1u;
    f = (shape - seqlaw_shape_at[k]) * 65536u / (uint32_t)(seqlaw_shape_at[k + 1u] - seqlaw_shape_at[k]);
    a = seqlaw_preset_q15(k, place);
    way = seqlaw_preset_q15(k + 1u, place) - a;
    return a + ((way * (int32_t)(f >> 8) + ((way * (int32_t)(f & 255u)) >> 8)) >> 8);
}
/* 2^(k / 16) in 1/65536, k = 0 .. 16 (the old law's kickseq_pow2_table) */
static const uint32_t seqlaw_pow2_table[17] = { 65536, 68438, 71468, 74632, 77936, 81386, 84990, 88752, 92682, 96785, 101070, 105545,
                                                110218, 115098, 120194, 125515, 131072 };
/* 1/64 step times 2^e, in 1/65536 of a step, e in 1/32768 of an octave (-2 .. 11 octaves: the law's): core.js's timesPow2(1024, e). The
 * line between two of the table's points, shifted by the whole octaves, is under 2^28; times 1024 / 65536 is >> 6 */
static uint32_t seqlaw_gate_pow2(int32_t e)
{
    int32_t whole = e >> 15;                    /* toward minus infinity, so the rest below is 0 .. 32767 */
    uint32_t rest = (uint32_t)e & 32767u, at = rest >> 11, along = rest & 2047u, line;
    line = seqlaw_pow2_table[at] + (((seqlaw_pow2_table[at + 1u] - seqlaw_pow2_table[at]) * along) >> 11);
    line = whole < 0 ? line >> -whole : line << whole;
    return line >> 6;
}
static int32_t seqlaw_octaves(uint32_t gate)    /* GATE's octaves above 1/64 step, in 1/32768 of an octave: 14 places an octave */
{
    return (int32_t)((gate - 1u) * 32768u / 14u);
}
/* GATE's own length, in 1/65536 of a step (a flat line; a hit by hand's gate): 1024 at 1 .. 524288 (8 steps) at 127; 0 OFF */
static uint32_t seqlaw_gate_length(const uint8_t *value)
{
    uint32_t gate = seqlaw_value(value, SEQLAW_GATE);
    return gate ? seqlaw_gate_pow2(seqlaw_octaves(gate)) : 0u;
}
/* the gate of a hit at time t of loop `loop`, in 1/65536 of a step, up to 2^21 (32 steps: GATE 127 with DEPTH 127): GATE's octaves and the
 * curve's, DEPTH / 127 of two octaves (toward 0, as core.js's Math.trunc), in one 2^e; 0 OFF */
static uint32_t seqlaw_gate(const uint8_t *value, int32_t t, uint32_t loop)
{
    uint32_t gate = seqlaw_value(value, SEQLAW_GATE), depth = seqlaw_value(value, SEQLAW_DEPTH);
    if (!gate)
        return 0u;
    return seqlaw_gate_pow2(seqlaw_octaves(gate) + seqlaw_shape_q15(value, seqlaw_place(value, t, loop)) * 2 * (int32_t)depth / 127);
}
/* a gate in frames: gate x frames_a_step / 65536 down, with no product above 32 bits for a gate up to 2^21 and a step up to 2^19 frames (a
 * step at 10 BPM, 1/4, is 264708): the gate a byte at a time, the lower two bytes' sum down once, so the result is exact */
static uint32_t seqlaw_frames(uint32_t gate_q16, uint32_t frames_a_step)
{
    return (gate_q16 >> 16) * frames_a_step + ((((gate_q16 >> 8) & 255u) * frames_a_step + (((gate_q16 & 255u) * frames_a_step) >> 8)) >> 8);
}

#endif

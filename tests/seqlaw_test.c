/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The new sequencer's law (app/seqlaw.h) on this computer, against the web demo's (local/seq_branches/core.js, Draft 10) to the unit: the
 * goldens of tests/seqlaw_golden.h (made by local/seq_branches/golden.js) give every hit's time and gate for loops first .. first + 7 of each
 * full set, one hash a set for thousands more, the gate curve's place, its value and the gate at times that are not hits, GATE's length, and
 * frames. Then the copies seqlaw.h keeps (the ENV curve, the DICE's numbers) against the firmware's own. Build it as tests/run_host_tests.sh does. */
#include <stdio.h>
#include <string.h>
#include "drone.h"                      /* drone_env_curve_q15: the firmware's own, against seqlaw.h's copy */
#include "kickseq_reference.h"            /* the DICE's numbers of the old law (kickseq_ref_random, frozen): the demo's own, against seqlaw.h's copy */
#include "seqlaw.h"
#include "seqlaw_golden.h"

#define Q 65536u
#define USE_DRAW 40u                    /* golden.js's draw(): its numbers' use */
#define LAST_FIRST (4294967295u - (SEQLAW_GOLDEN_LOOPS - 1u))

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

/* FNV-1a over the four bytes of x, low byte first (golden.js's fnv) */
static uint32_t fnv(uint32_t hash, uint32_t x)
{
    uint32_t k;
    for (k = 0u; k < 4u; k++) hash = (hash ^ (x >> (8u * k) & 255u)) * 16777619u;
    return hash;
}

/* golden.js's draw(k), line for line: the value set of seed k and its first loop */
static uint32_t r(uint32_t k, uint32_t j) { return seqlaw_random(k, USE_DRAW, j); }
static void draw(uint32_t k, uint8_t *value, uint32_t *first)
{
    uint32_t j, zone, big;
    memset(value, 0, SEQLAW_NVALUE);
    if (r(k, 0u) % 16u == 0u) {
        for (j = 0u; j < SEQLAW_NVALUE; j++) value[j] = (uint8_t)(r(k, 1u + j) % 256u);
    } else {
        value[SEQLAW_STEPS] = (uint8_t)(r(k, 23u) % 8u ? 1u + r(k, 1u) % 64u : 65u + r(k, 1u) % 64u);
        value[SEQLAW_REST] = (uint8_t)(r(k, 2u) % 4u ? 0u : r(k, 3u) % 128u);
        zone = value[SEQLAW_STEPS] - (value[SEQLAW_REST] < value[SEQLAW_STEPS] - 1u ? value[SEQLAW_REST] : value[SEQLAW_STEPS] - 1u);
        value[SEQLAW_HITS] = (uint8_t)(r(k, 4u) % 8u ? r(k, 5u) % (zone + 1u) : r(k, 5u) % 129u);
        value[SEQLAW_ROT] = (uint8_t)(r(k, 6u) % 128u);
        value[SEQLAW_CURVE] = (uint8_t)(r(k, 7u) % 3u ? r(k, 8u) % 128u : 64u);
        value[SEQLAW_GRID] = (uint8_t)(r(k, 9u) % 12u);
        value[SEQLAW_BRANCHES] = (uint8_t)(r(k, 10u) % 4u);
        value[SEQLAW_PHASE] = (uint8_t)(r(k, 11u) % 256u);
        value[SEQLAW_SHAPE] = (uint8_t)(r(k, 12u) % 128u);
        value[SEQLAW_CYCLES] = (uint8_t)(r(k, 13u) % 8u);
        value[SEQLAW_GATE] = (uint8_t)(r(k, 14u) % 8u ? r(k, 15u) % 128u : 0u);
        value[SEQLAW_DEPTH] = (uint8_t)(r(k, 16u) % 128u);
        value[SEQLAW_LENGTH] = (uint8_t)(r(k, 17u) % 6u);
        value[SEQLAW_PER] = (uint8_t)(r(k, 18u) % 2u);
        value[SEQLAW_DICE] = (uint8_t)(r(k, 19u) % 128u);
    }
    big = r(k, 21u) << 16 | r(k, 22u);
    *first = r(k, 20u) % 4u ? 0u : big < LAST_FIRST ? big : LAST_FIRST;
}

/* the table of the port spec's §2: each value's top, click and start (HITS and GATE: the kick's) */
static void spec_table(void)
{
    static const uint8_t want[SEQLAW_NVALUE][3] = {
        { 64, 1, 16 }, { 64, 1, 0 }, { 127, 1, 0 }, { 127, 1, 0 }, { 127, 4, 64 }, { 11, 1, 0 }, { 3, 1, 0 }, { 127, 4, 0 },
        { 127, 4, 0 }, { 7, 1, 3 }, { 127, 4, 0 }, { 127, 4, 0 }, { 5, 1, 3 }, { 1, 1, 0 }, { 127, 1, 0 },
    };
    uint32_t k, same = 1u;
    for (k = 0u; k < SEQLAW_NVALUE; k++)
        same &= seqlaw_spec[k].top == want[k][0] && seqlaw_spec[k].per_click == want[k][1] && seqlaw_spec[k].start == want[k][2];
    check("seqlaw_spec is the table of the port spec's §2", same);
    check("12 knobs, 15 values, LENGTH after the knobs", SEQLAW_NKNOB == 12 && SEQLAW_NVALUE == 15 && SEQLAW_LENGTH == SEQLAW_NKNOB && SEQLAW_DICE == 14);
}

/* a few of test.js's cases, as words (the goldens hold them all, to the unit) */
static void demo_cases(void)
{
    uint8_t value[SEQLAW_NVALUE];
    int32_t t[SEQLAW_HITS_TOP];
    uint32_t k;
    for (k = 0u; k < SEQLAW_NVALUE; k++) value[k] = seqlaw_spec[k].start;
    value[SEQLAW_HITS] = 4;
    check("4 of 16: four on the floor", seqlaw_loop(value, 0u, t) == 4u && t[0] == 0 && t[1] == 4 * 65536 && t[2] == 8 * 65536 && t[3] == 12 * 65536);
    value[SEQLAW_HITS] = 5;
    value[SEQLAW_GRID] = 1;
    check("GRID 16, 5 of 16: 0 3 6 10 13", seqlaw_loop(value, 0u, t) == 5u && t[0] == 0 && t[1] == 3 * 65536 && t[2] == 6 * 65536 && t[3] == 10 * 65536 && t[4] == 13 * 65536);
    value[SEQLAW_GATE] = 85;
    check("GATE 85 is one step", seqlaw_gate_length(value) == Q);
    value[SEQLAW_GATE] = 0;
    check("GATE 0 is OFF", seqlaw_gate_length(value) == 0u);
}

/* the hits of loop `loop` and their gates against a golden list; returns 1 when all are the same */
static int loop_is(const uint8_t *value, uint32_t loop, uint32_t count, const int32_t *want_t, const uint32_t *want_gate)
{
    int32_t t[SEQLAW_HITS_TOP];
    uint32_t n = seqlaw_loop(value, loop, t), i;
    if (n != count)
        return 0;
    for (i = 0u; i < n; i++)
        if (t[i] != want_t[i] || seqlaw_gate(value, t[i], loop) != want_gate[i])
            return 0;
    return 1;
}

/* every full set: each loop's hits (its branch's list) and its gates */
static void full_sets(void)
{
    uint32_t s, l, wrong = 0u;
    char what[200];
    for (s = 0u; s < sizeof seqlaw_full / sizeof seqlaw_full[0]; s++) {
        const seqlaw_full_t *set = &seqlaw_full[s];
        uint32_t branches = (set->value[SEQLAW_BRANCHES] > 3u ? 3u : set->value[SEQLAW_BRANCHES]) + 1u, gate_at = set->gate_at;
        for (l = 0u; l < SEQLAW_GOLDEN_LOOPS; l++) {
            uint32_t loop = set->first + l, branch = loop % branches, t_at = set->t_at, b;
            for (b = 0u; b < branch; b++) t_at += set->count[b];
            if (!loop_is(set->value, loop, set->count[branch], &seqlaw_full_t_list[t_at], &seqlaw_full_gate[gate_at]) && wrong++ < 10u) {
                snprintf(what, sizeof what, "full set %u (%s), loop %u: the demo's hits and gates", (unsigned)s, set->name, (unsigned)loop);
                check(what, 0);
            }
            gate_at += set->count[branch];
        }
    }
    snprintf(what, sizeof what, "%u full sets x %u loops: every hit's t and gate the demo's (%u loops differ)",
             (unsigned)(sizeof seqlaw_full / sizeof seqlaw_full[0]), (unsigned)SEQLAW_GOLDEN_LOOPS, (unsigned)wrong);
    check(what, wrong == 0u);
}

/* the drawn sets: draw() is golden.js's (the hash of every drawn byte), then each set's hash of its loops */
static uint32_t loops_hash(const uint8_t *value, uint32_t first)
{
    int32_t t[SEQLAW_HITS_TOP];
    uint32_t hash = 2166136261u, l, i, n;
    for (l = 0u; l < SEQLAW_GOLDEN_LOOPS; l++) {
        n = seqlaw_loop(value, first + l, t);
        hash = fnv(hash, n);
        for (i = 0u; i < n; i++) hash = fnv(hash, (uint32_t)t[i]);
        for (i = 0u; i < n; i++) hash = fnv(hash, seqlaw_gate(value, t[i], first + l));
    }
    return hash;
}
static void hashed_sets(void)
{
    uint8_t value[SEQLAW_NVALUE];
    uint32_t k, j, first, drawn = 2166136261u, wrong = 0u;
    char what[200];
    for (k = 0u; k < SEQLAW_GOLDEN_HASHED; k++) {
        draw(k, value, &first);
        for (j = 0u; j < SEQLAW_NVALUE; j++) drawn = fnv(drawn, value[j]);
        drawn = fnv(drawn, first);
        if (loops_hash(value, first) != seqlaw_hashed[k] && wrong++ < 10u) {
            snprintf(what, sizeof what, "drawn set %u (first loop %u): the demo's hits and gates", (unsigned)k, (unsigned)first);
            check(what, 0);
        }
    }
    check("draw() draws golden.js's sets (the hash of their bytes)", drawn == SEQLAW_GOLDEN_DRAWN_HASH);
    snprintf(what, sizeof what, "%u drawn sets x %u loops: the demo's, by their hash (%u differ)", (unsigned)SEQLAW_GOLDEN_HASHED,
             (unsigned)SEQLAW_GOLDEN_LOOPS, (unsigned)wrong);
    check(what, wrong == 0u);
}

/* the gate curve at times that are not hits: its place, its value, the gate */
static void place_samples(void)
{
    uint32_t s, wrong = 0u;
    char what[200];
    for (s = 0u; s < sizeof seqlaw_samples / sizeof seqlaw_samples[0]; s++) {
        const seqlaw_sample_t *sample = &seqlaw_samples[s];
        uint32_t place = seqlaw_place(sample->value, sample->t, sample->loop);
        if ((place != sample->place || seqlaw_shape_q15(sample->value, place) != sample->shape_q15
             || seqlaw_gate(sample->value, sample->t, sample->loop) != sample->gate) && wrong++ < 10u) {
            snprintf(what, sizeof what, "sample %u (t %d, loop %u): place %u shape %d gate %u, want %u %d %u", (unsigned)s, (int)sample->t,
                     (unsigned)sample->loop, (unsigned)place, (int)seqlaw_shape_q15(sample->value, place),
                     (unsigned)seqlaw_gate(sample->value, sample->t, sample->loop), (unsigned)sample->place, (int)sample->shape_q15, (unsigned)sample->gate);
            check(what, 0);
        }
    }
    check("the gate curve's place, its value and the gate at every sample: the demo's", wrong == 0u);
}

static void gate_lengths(void)
{
    uint8_t value[SEQLAW_NVALUE];
    uint32_t k, same = 1u;
    memset(value, 0, sizeof value);
    for (k = 0u; k < 256u; k++) {
        value[SEQLAW_GATE] = (uint8_t)k;
        same &= seqlaw_gate_length(value) == seqlaw_lengths[k];
    }
    check("GATE's length at every byte: the demo's (1/64 step at 1, 8 steps at 127 and above, 0 OFF)", same);
}

/* frames: the golden cases, then a sweep against a 64-bit product (this computer's; the FM-1's law has none) */
static void frames(void)
{
    uint32_t k, same = 1u, g, f;
    for (k = 0u; k < sizeof seqlaw_frames_cases / sizeof seqlaw_frames_cases[0]; k++)
        same &= seqlaw_frames(seqlaw_frames_cases[k][0], seqlaw_frames_cases[k][1]) == seqlaw_frames_cases[k][2];
    check("seqlaw_frames: the golden cases", same);
    for (g = 0u; g <= 2097152u; g += 4093u)
        for (f = 0u; f <= 264708u; f += 7919u)
            same &= seqlaw_frames(g, f) == (uint32_t)(((uint64_t)g * f) >> 16);
    for (g = 2097152u - 300u; g <= 2097152u; g++)
        same &= seqlaw_frames(g, 264708u) == (uint32_t)(((uint64_t)g * 264708u) >> 16) && seqlaw_frames(g, 65535u) == (uint32_t)(((uint64_t)g * 65535u) >> 16);
    check("seqlaw_frames is floor(gate x frames / 65536) for gates up to 32 steps and steps up to 264708 frames", same);
}

/* seqlaw.h keeps its own copy of the ENV curve and of the DICE's numbers (it includes neither drone.h nor kickseq.h): the same as theirs */
static void copies(void)
{
    uint32_t c, x, same = 1u, i;
    for (c = 0u; c < 256u; c++)
        for (x = 0u; x <= 65536u; x++)
            same &= seqlaw_curve_q15(c, x) == drone_env_curve_q15(c, 1, x);
    check("seqlaw_curve_q15 is drone_env_curve_q15 rising, at every CURVE and every place", same && DRONE_ENV_LIN == SEQLAW_LIN);
    same = 1u;
    for (c = 0u; c < 256u; c++)
        for (x = 0u; x < 8u; x++)
            for (i = 0u; i < 600u; i += 7u) same &= seqlaw_random(c, x, i) == kickseq_ref_random(c, x, i);
    check("seqlaw_random is the old law's kickseq_random (frozen in tests/kickseq_reference.h)", same);
}

/* PHASE turns the gate curve and moves no hit (Kevin, 2026-12-20: "add phase to seq gate length waveform"): a click of 1 is 1/128 of a turn further round the curve (512 of 65536), a byte above
 * 127 is held at 127, and the curve's gates follow it (the goldens hold the exact numbers: this tests what PHASE means) */
static void phase_turns_the_curve(void)
{
    uint8_t value[SEQLAW_NVALUE], turned[SEQLAW_NVALUE];
    int32_t t[SEQLAW_HITS_TOP], t_turned[SEQLAW_HITS_TOP];
    uint32_t k, first, p, n, i, hits_same = 1u, place_ok = 1u, held = 1u, gate = 0u, gate_32, gate_96;
    for (k = 0u; k < 300u; k++) {
        draw(k, value, &first);
        memcpy(turned, value, sizeof turned);
        turned[SEQLAW_PHASE] = (uint8_t)(value[SEQLAW_PHASE] + 1u + k % 254u);
        n = seqlaw_loop(value, first, t);
        hits_same &= n == seqlaw_loop(turned, first, t_turned);
        for (i = 0u; i < n; i++) hits_same &= t[i] == t_turned[i];
    }
    check("PHASE moves no hit: the same times at any PHASE", hits_same);
    memset(value, 0, sizeof value);
    value[SEQLAW_STEPS] = 12;
    value[SEQLAW_CYCLES] = 5;                   /* 2 turns a bar of 16 steps */
    for (k = 0u; k < 40u; k++)
        for (p = 0u; p < 256u; p++) {
            int32_t at = (int32_t)(k * 98765u);
            value[SEQLAW_PHASE] = 0;
            value[SEQLAW_PER] = (uint8_t)(k & 1u);
            n = seqlaw_place(value, at, k);
            value[SEQLAW_PHASE] = (uint8_t)p;
            place_ok &= seqlaw_place(value, at, k) == (n + (p > 127u ? 127u : p) * 512u) % 65536u;
            held &= seqlaw_place(value, at, k) < 65536u;
        }
    check("PHASE p: the curve's place p / 128 of a turn on, round the turn, and a byte above 127 is 127", place_ok && held);
    memset(value, 0, sizeof value);
    value[SEQLAW_STEPS] = 16;
    value[SEQLAW_SHAPE] = 106;                  /* SINE: its middle at the turn's start, its top a quarter turn on, its bottom three quarters */
    value[SEQLAW_CYCLES] = 3;                   /* 1 turn a bar of 16 steps: a loop of 16 steps is one turn */
    value[SEQLAW_GATE] = 64;
    value[SEQLAW_DEPTH] = 127;
    gate = seqlaw_gate(value, 0, 0);
    value[SEQLAW_PHASE] = 32;
    gate_32 = seqlaw_gate(value, 0, 0);
    value[SEQLAW_PHASE] = 96;
    gate_96 = seqlaw_gate(value, 0, 0);
    check("a SINE gate curve at PHASE 0 is at its middle where a hit is at the loop's start, at PHASE 32 (90 degrees) at its top (two octaves longer), at 96 at its bottom",
          gate_32 > gate && gate > gate_96 && gate_32 / 4u + 4u >= gate && gate_32 / 4u <= gate + 4u && gate_96 * 4u + 4u >= gate && gate_96 * 4u <= gate + 4u);
}

/* STEPS and HITS stop at 64 (Kevin, 2026-12-20: "Limit seq length at 64"): a saved byte above 64 plays as 64, the loops and the gates the same as at 64 (the goldens
 * hold the demo's numbers: this tests what the stop means) */
static void steps_and_hits_stop_at_64(void)
{
    uint8_t value[SEQLAW_NVALUE], over[SEQLAW_NVALUE];
    uint32_t k, first, same = 1u, held = 1u;
    check("STEPS and HITS stop at 64", SEQLAW_STEPS_TOP == 64u && SEQLAW_HITS_TOP == 64u && seqlaw_spec[SEQLAW_STEPS].top == 64u && seqlaw_spec[SEQLAW_HITS].top == 64u);
    memset(value, 0, sizeof value);
    value[SEQLAW_STEPS] = 100;
    value[SEQLAW_HITS] = 100;
    held &= seqlaw_steps(value) == 64u && seqlaw_value(value, SEQLAW_HITS) == 64u && seqlaw_hits(value) == 64u;
    value[SEQLAW_STEPS] = 255;
    value[SEQLAW_HITS] = 255;
    held &= seqlaw_steps(value) == 64u && seqlaw_hits(value) == 64u;
    check("STEPS 100 and 255, HITS 100 and 255: held at 64", held);
    for (k = 0u; k < 600u; k++) {
        draw(k, value, &first);
        memcpy(over, value, sizeof over);
        value[SEQLAW_STEPS] = 64;
        value[SEQLAW_HITS] = 64;
        over[SEQLAW_STEPS] = (uint8_t)(65u + k % 191u);
        over[SEQLAW_HITS] = (uint8_t)(65u + (k * 7u) % 191u);
        same &= loops_hash(over, first) == loops_hash(value, first);
    }
    check("STEPS and HITS above 64: the same loops and gates as at 64 (600 drawn sets)", same);
}

int main(void)
{
    spec_table();
    demo_cases();
    full_sets();
    hashed_sets();
    place_samples();
    gate_lengths();
    frames();
    copies();
    phase_turns_the_curve();
    steps_and_hits_stop_at_64();
    printf("seqlaw_test: %s\n", failed ? "FAIL" : "ok");
    return failed;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The METAL voice's engine on this computer: its samples are the Voice Lab page's, bit for bit (tests/metal_golden.h,
 * made by local/metal_golden.js), its tables and what its knobs show are the page's, and a rest plays the same again. */
#include <stdio.h>
#include <string.h>
#include "drone.h"
#include "metal.h"
#include "metal_golden.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

/* one case from rest: the first 256 samples, a hash of all of them (FNV-1a over the four bytes of each), how many, and the levels at the end */
static void run_case(metal_t *voice, const metal_case_t *one, int32_t *first, uint32_t *hash, uint32_t *total, int *in_range, uint8_t *level)
{
    static metal_call_frame_t call_frames[METAL_MOST_FRAMES];      /* the engine's room for a call */
    int32_t out[256];
    uint32_t stage, call, n, shift, h = 0x811c9dc5u;
    *total = 0u;
    *in_range = 1;
    for (stage = 0u; stage < one->stages; stage++) {
        const metal_stage_t *s = &one->stage[stage];
        for (call = 0u; call < s->calls; call++) {
            metal_render(voice, call_frames, s->step, s->value, out, s->frames);
            for (n = 0u; n < s->frames; n++) {
                if (*total < 256u) first[*total] = out[n];
                if (out[n] > 32767 || out[n] < -32767) *in_range = 0;
                for (shift = 0u; shift < 32u; shift += 8u) h = (h ^ (((uint32_t)out[n] >> shift) & 255u)) * 0x01000193u;
                (*total)++;
            }
        }
    }
    *hash = h;
    metal_levels(voice, level);
}

static void check_case(const metal_case_t *one, metal_t *voice, const char *when)
{
    int32_t first[256];
    uint8_t level[METAL_MODES];
    uint32_t hash, total;
    int in_range;
    char what[200];
    run_case(voice, one, first, &hash, &total, &in_range, level);
    snprintf(what, sizeof what, "%s%s: the number of samples", one->name, when);
    check(what, total == one->total);
    snprintf(what, sizeof what, "%s%s: the first 256 samples", one->name, when);
    check(what, memcmp(first, one->first, sizeof first) == 0);
    snprintf(what, sizeof what, "%s%s: the hash of every sample", one->name, when);
    check(what, hash == one->hash);
    snprintf(what, sizeof what, "%s%s: every sample within +-32767", one->name, when);
    check(what, in_range);
    snprintf(what, sizeof what, "%s%s: each mode's level at the end", one->name, when);
    check(what, memcmp(level, one->level, sizeof level) == 0);
}

static void cases(void)
{
    uint32_t number;
    for (number = 0u; number < METAL_CASES; number++) {
        metal_t voice;
        memset(&voice, 0x5a, sizeof voice);      /* rest must set every field: no state from before it counts */
        metal_rest(&voice);
        check_case(&metal_cases[number], &voice, "");
    }
}

/* rest, then play again: the same samples as the first time; the levels are 0 at rest */
static void rest_then_again(void)
{
    const metal_case_t *one = &metal_cases[METAL_CASES - 1u];
    metal_t voice;
    uint8_t level[METAL_MODES], silent[METAL_MODES] = { 0 };
    metal_rest(&voice);
    check_case(&metal_cases[0], &voice, " (played first)");
    metal_rest(&voice);
    metal_levels(&voice, level);
    check("at rest every level is 0", memcmp(level, silent, sizeof level) == 0);
    check_case(one, &voice, " (after a rest)");
}

static void tables_and_shown(void)
{
    uint32_t k, v, which;
    for (k = 0u; k < 3u * METAL_MODES; k++) check("a multiple is the page's", metal_multiples[k / METAL_MODES][k % METAL_MODES] == metal_golden_multiples[k]);
    for (v = 0u; v < 128u; v++) {
        check("RING's time is the page's", metal_ring_ms[v] == metal_golden_ring_ms[v]);
        check("RING's scale is the page's", metal_ring_scale[v] == metal_golden_ring_scale[v]);
        check("DUST's chance is the page's", metal_dust_step[v] == metal_golden_dust_step[v]);
        check("DUST's scale is the page's", metal_dust_scale[v] == metal_golden_dust_scale[v]);
        check("HIT's alpha is the page's", metal_hit_alpha[v] == metal_golden_hit_alpha[v]);
        check("HIT's make-up is the page's", metal_hit_ahead[v] == metal_golden_hit_ahead[v]);
        for (which = 0u; which < 4u; which++) check("what a knob shows is the page's", metal_shown(which, v) == metal_golden_shown[which * 128u + v]);
    }
    for (k = 0u; k < 65u; k++) check("the sine table is the page's", metal_sine[k] == metal_golden_sine[k]);
    check("a value over 127 shows as 127", metal_shown(METAL_RING, 200u) == metal_shown(METAL_RING, 127u));
}

int main(void)
{
    cases();
    rest_then_again();
    tables_and_shown();
    printf("metal_test: %s\n", failed ? "FAIL" : "ok");
    return failed;
}

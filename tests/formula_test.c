/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The FORMULA voice's engine on this computer: its samples are the Voice Lab page's, bit for bit (tests/formula_golden.h,
 * made by local/formula_golden.js), the 16 texts, the knobs' zones, the rest and the range of the output. */
#include <stdio.h>
#include <string.h>
#include "drone.h"
#include "formula.h"
#include "formula_golden.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

/* one case from rest: the first 256 samples, a hash of all of them (FNV-1a over the four bytes of each), and how many; rendered into `first` and `hash` */
static void run_case(const formula_case_t *one, int32_t *first, uint32_t *hash, uint32_t *total, int *in_range)
{
    formula_t voice;
    int32_t out[256];
    uint32_t stage, call, n, shift, h = 0x811c9dc5u;
    formula_rest(&voice);
    *total = 0u;
    *in_range = 1;
    for (stage = 0u; stage < one->stages; stage++) {
        const formula_stage_t *s = &one->stage[stage];
        for (call = 0u; call < s->calls; call++) {
            formula_render(&voice, s->step, s->value, out, s->frames);
            for (n = 0u; n < s->frames; n++) {
                if (*total < 256u) first[*total] = out[n];
                if (out[n] > 32767 || out[n] < -32767) *in_range = 0;
                for (shift = 0u; shift < 32u; shift += 8u) h = (h ^ (((uint32_t)out[n] >> shift) & 255u)) * 0x01000193u;
                (*total)++;
            }
        }
    }
    *hash = h;
}

static void cases(void)
{
    uint32_t number;
    for (number = 0u; number < FORMULA_CASES; number++) {
        const formula_case_t *one = &formula_cases[number];
        int32_t first[256];
        uint32_t hash, total;
        int in_range;
        char what[160];
        run_case(one, first, &hash, &total, &in_range);
        snprintf(what, sizeof what, "%s: the number of samples", one->name);
        check(what, total == one->total);
        snprintf(what, sizeof what, "%s: the first 256 samples", one->name);
        check(what, memcmp(first, one->first, sizeof first) == 0);
        snprintf(what, sizeof what, "%s: the hash of every sample", one->name);
        check(what, hash == one->hash);
        snprintf(what, sizeof what, "%s: every sample within +-32767", one->name);
        check(what, in_range);
    }
}

static void texts_and_zones(void)
{
    uint32_t i, j, v;
    for (i = 0u; i < FORMULA_COUNT; i++) {
        check("a formula's text is the page's", strcmp(formula_text(i), formula_golden_text[i]) == 0);
        for (j = i + 1u; j < FORMULA_COUNT; j++) check("the 16 texts are different", strcmp(formula_text(i), formula_text(j)) != 0);
    }
    for (v = 0u; v < 128u; v++) {
        check("A is the page's zone", formula_shown(FORMULA_A, v) == (int32_t)formula_golden_zone[v]);
        check("B is the page's zone", formula_shown(FORMULA_B, v) == (int32_t)formula_golden_zone[v]);
        check("the formula's number is the page's zone", formula_shown(FORMULA_WHICH, v) == (int32_t)formula_golden_zone[v]);
        check("LOOP is the page's count of steps", (uint32_t)formula_shown(FORMULA_LOOP, v) == formula_golden_loop[v]);
    }
}

/* rest, then play again: the same samples as the first time, and the picture's value is 0 at rest */
static void rest_then_again(void)
{
    const formula_case_t *one = &formula_cases[3];
    const formula_stage_t *s = &one->stage[0];
    formula_t voice;
    int32_t out[256], again[256];
    uint32_t call;
    formula_rest(&voice);
    check("at rest the last value is 0", formula_last(&voice) == 0u);
    for (call = 0u; call < 40u; call++) formula_render(&voice, s->step, s->value, out, 256u);
    check("after playing the last value is a byte", formula_last(&voice) <= 255u);
    formula_rest(&voice);
    formula_render(&voice, s->step, s->value, again, 256u);
    check("after a rest the voice gives the first samples again", memcmp(again, one->first, sizeof again) == 0);
    check("after a rest t is at its first steps", voice.t < 256u);
}

int main(void)
{
    cases();
    texts_and_zones();
    rest_then_again();
    printf("formula_test: %s\n", failed ? "FAIL" : "ok");
    return failed;
}

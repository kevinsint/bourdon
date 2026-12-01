/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The RUNGLER voice (app/rungler.h) against the Voice Lab page's engine: every golden case's samples to the bit (the first 256 and the hash of 2 s), the
 * tables, what the screen shows, the rest, and the range. */
#include <stdio.h>
#include <string.h>
#include "drone.h"
#include "rungler.h"
#include "rungler_golden.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

static int32_t made[88236 + 256];

/* a case's whole run from rest: its samples in `made`; the call's stage changes where the case says */
static void play(rungler_t *voice, const rungler_golden_t *g, uint32_t *peak)
{
    uint32_t call, stage = 0, step = 0, n;
    uint8_t value[RUNGLER_NVALUE] = { 0 };
    *peak = 0;
    for (call = 0; call < g->calls; call++) {
        if (stage < g->nstages && g->stage[stage].call == call) {
            step = g->stage[stage].step;
            memcpy(value, g->stage[stage].value, sizeof value);
            stage++;
        }
        rungler_render(voice, step, value, made + call * g->frames, g->frames);
    }
    for (n = 0; n < g->calls * g->frames; n++) {
        uint32_t size = made[n] < 0 ? (uint32_t)-made[n] : (uint32_t)made[n];
        if (size > *peak)
            *peak = size;
    }
}

static uint32_t hash_of(uint32_t count)
{
    uint32_t hash = 2166136261u, n, b;
    for (n = 0; n < count; n++)
        for (b = 0; b < 4; b++)
            hash = (hash ^ (((uint32_t)made[n] >> (8u * b)) & 255u)) * 16777619u;
    return hash;
}

int main(void)
{
    static rungler_t voice, again;
    uint32_t k, n, peak, first_hash;
    int32_t kept[256];

    for (k = 0; k < 128; k++)
        check("RATE's step table is the page's", rungler_rate_step[k] == golden_rate_step[k]);
    for (k = 0; k < 12; k++)
        check("the coarse table is the page's", rungler_coarse[k] == golden_coarse[k]);
    for (k = 0; k < 256; k++)
        check("the fine table is the page's", rungler_fine[k] == golden_fine[k]);
    for (k = 0; k < 4; k++)
        for (n = 0; n < 128; n++)
            if (rungler_shown(k, n) != (int32_t)golden_shown[k][n]) {
                printf("FAIL: shown knob %u value %u: %d, the page %u\n", k, n, rungler_shown(k, n), golden_shown[k][n]);
                failed = 1;
            }
    check("a value above 127 shows as 127", rungler_shown(RUNGLER_TONE, 200) == 100 && rungler_shown(RUNGLER_RATE, 255) == 2000000);

    for (k = 0; k < sizeof rungler_golden / sizeof rungler_golden[0]; k++) {
        const rungler_golden_t *g = &rungler_golden[k];
        int same = 1;
        rungler_rest(&voice);
        play(&voice, g, &peak);
        for (n = 0; n < 256; n++)
            same &= made[n] == g->samples[n];
        if (!same || hash_of(g->calls * g->frames) != g->hash || peak != (uint32_t)g->peak) {
            printf("FAIL: case %u (%s): first samples %s, hash %08x, the page %08x, peak %u, the page %d\n", k, g->name, same ? "same" : "differ",
                   hash_of(g->calls * g->frames), g->hash, peak, g->peak);
            failed = 1;
        }
        check("every sample in -32767 .. 32767", peak <= 32767u);
    }

    /* rest then play again: the same samples as the first time, from a voice that has played something else */
    rungler_rest(&voice);
    play(&voice, &rungler_golden[0], &peak);
    first_hash = hash_of(rungler_golden[0].calls * rungler_golden[0].frames);
    memcpy(kept, made, sizeof kept);
    play(&voice, &rungler_golden[6], &peak);      /* it plays on, with the register and the chance wherever they are */
    rungler_rest(&voice);
    play(&voice, &rungler_golden[0], &peak);
    check("rest then play again gives the same samples", hash_of(rungler_golden[0].calls * rungler_golden[0].frames) == first_hash && memcmp(kept, made, sizeof kept) == 0);
    memset(&again, 0xAA, sizeof again);      /* a voice never rested has no meaning: rest alone sets all of the state that matters */
    rungler_rest(&again);
    play(&again, &rungler_golden[0], &peak);
    check("rest sets all the state", hash_of(rungler_golden[0].calls * rungler_golden[0].frames) == first_hash);

    printf("rungler_test: %s\n", failed ? "FAILED" : "ok");
    return failed;
}

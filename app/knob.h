/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* A knob's function (Kevin, 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo and the envelope"): its value is
 * its place, plus what its modulators add, each one's output times its amount, held within the knob's two ends. A knob has three modulators at most (his D2: "limit the assignment
 * modulator to a knob to 3, like 2 lfo + 1 env, 2env 1lfo, 3 env"), each a cable (knob_mod_t): from one of the bank's twelve LFOs or one of the twelve envelopes, by an amount -100 .. 100.
 * The law is the one of every knob that takes an LFO (V0.37; drone.h's drone_bank_cabled_q8): at 100, an LFO at its top moves the knob its whole travel up, at its bottom its whole
 * travel down; an envelope gives 0 .. its top, so it moves the knob one way, as on the VCA. A fourth source on a knob that has three cables is refused (his D3), and an amount of 0 frees
 * its cable. Step 1 of his plan (2026-12-17): the designed knobs (design.h) take it; the other knobs keep their rows of twelve amounts until step 2 moves them onto it.
 * Whole numbers only, and no product above 32 bits: it runs in the engine, each call (drone.h). */
#pragma once
#include <stdint.h>

#define KNOB_MODS 3u                    /* the cables a knob has (Kevin's D2) */
#define KNOB_FULL_TEXT "3 MAX"          /* what the value line says when a fourth source is turned on a knob that has its KNOB_MODS cables (his D3) */
#define KNOB_LFOS 12u                   /* the sources: the bank's LFOs (drone.h's DRONE_BANK_LFOS), */
#define KNOB_ENVS 12u                   /* and the envelopes (DRONE_ENVS) */
#define KNOB_FROM_LFO 1u                /* a cable's `from`: 0 none, KNOB_FROM_LFO + l the bank's LFO l, KNOB_FROM_ENV + e envelope e; KNOB_FROM_END and past it none */
#define KNOB_FROM_ENV (KNOB_FROM_LFO + KNOB_LFOS)
#define KNOB_FROM_END (KNOB_FROM_ENV + KNOB_ENVS)
#define KNOB_AMOUNT_TOP 100
typedef struct {
    uint8_t from;                       /* KNOB_FROM_...: where it takes its output */
    int8_t amount;                      /* -100 .. 100; 0: the cable is free */
} knob_mod_t;

/* a cable in use: from one of the 24 sources, with an amount */
static int knob_mod_on(const knob_mod_t *mod)
{
    return mod->from >= KNOB_FROM_LFO && mod->from < KNOB_FROM_END && mod->amount != 0;
}
/* no cable of the knob is in use */
static int knob_uncabled(const knob_mod_t mod[KNOB_MODS])
{
    return !knob_mod_on(&mod[0]) && !knob_mod_on(&mod[1]) && !knob_mod_on(&mod[2]);
}
_Static_assert(KNOB_MODS == 3u, "knob_uncabled reads three cables");

/* the knob's place moved by its cables, in 1/256 of a step: `place_q8` its place, 0 .. top * 256; `lfo_now` the bank's outputs (-32767 .. 32767), `env_now` the envelopes' (0 .. 32768).
 * Each cable adds its output times its amount over the knob's whole travel (drone_bank_cabled_q8's term, its reach the knob's top), and the sum is held within 0 .. top * 256 */
static int32_t knob_moved_q8(int32_t place_q8, int32_t top, const knob_mod_t mod[KNOB_MODS], const int32_t *lfo_now, const int32_t *env_now)
{
    int32_t moved = place_q8;
    uint32_t n;
    for (n = 0; n < KNOB_MODS; n++) {
        int32_t amount = mod[n].amount > KNOB_AMOUNT_TOP ? KNOB_AMOUNT_TOP : mod[n].amount < -KNOB_AMOUNT_TOP ? -KNOB_AMOUNT_TOP : mod[n].amount, out;
        if (!knob_mod_on(&mod[n]))
            continue;
        out = mod[n].from < KNOB_FROM_ENV ? lfo_now[mod[n].from - KNOB_FROM_LFO] : env_now[mod[n].from - KNOB_FROM_ENV];
        moved += ((out * amount / KNOB_AMOUNT_TOP) * top) >> 7;
    }
    return moved < 0 ? 0 : moved > top * 256 ? top * 256 : moved;
}

/* ---- the cables as the panel turns them ---- */
/* the cable of `from` on the knob: its place, or -1: none */
static int32_t knob_mod_find(const knob_mod_t mod[KNOB_MODS], uint32_t from)
{
    uint32_t n;
    for (n = 0; n < KNOB_MODS; n++)
        if (knob_mod_on(&mod[n]) && mod[n].from == from)
            return (int32_t)n;
    return -1;
}
/* the amount of `from` on the knob: 0 when it has no cable of it */
static int32_t knob_mod_amount(const knob_mod_t mod[KNOB_MODS], uint32_t from)
{
    int32_t n = knob_mod_find(mod, from);
    return n < 0 ? 0 : mod[n].amount;
}
/* the knob has its KNOB_MODS cables in use, none of them of `from`: an amount of `from` is refused (KNOB_FULL_TEXT) */
static int knob_mod_full(const knob_mod_t mod[KNOB_MODS], uint32_t from)
{
    uint32_t n, used = 0;
    for (n = 0; n < KNOB_MODS; n++)
        used += (uint32_t)knob_mod_on(&mod[n]);
    return used == KNOB_MODS && knob_mod_find(mod, from) < 0;
}
/* the amount of `from` (KNOB_FROM_LFO .. KNOB_FROM_END - 1) set to `amount`: on its own cable, or on a free one; 0 frees its cable ({ 0, 0 }). 1: done; 0: refused, nothing changes (a source
 * out of the 24, or a new one on a knob that is full) */
static int knob_mod_set(knob_mod_t mod[KNOB_MODS], uint32_t from, int32_t amount)
{
    int32_t n = knob_mod_find(mod, from);
    amount = amount > KNOB_AMOUNT_TOP ? KNOB_AMOUNT_TOP : amount < -KNOB_AMOUNT_TOP ? -KNOB_AMOUNT_TOP : amount;
    if (from < KNOB_FROM_LFO || from >= KNOB_FROM_END)
        return 0;
    if (n < 0) {
        if (!amount)                            /* no cable of it, and none wanted */
            return 1;
        for (n = 0; n < (int32_t)KNOB_MODS && knob_mod_on(&mod[n]); n++)      /* a new one: the first free cable */
            ;
        if (n >= (int32_t)KNOB_MODS)
            return 0;
    }
    mod[n] = amount ? (knob_mod_t){ (uint8_t)from, (int8_t)amount } : (knob_mod_t){ 0, 0 };
    return 1;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* A knob's function (Kevin, 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo and the envelope"): its value is
 * its place, plus what its modulators add, each one's output times its amount, held within the knob's two ends. A knob has three modulators at most (his D2: "limit the assignment
 * modulator to a knob to 3, like 2 lfo + 1 env, 2env 1lfo, 3 env"), each a cable (knob_mod_t): from one of the bank's twelve LFOs or one of the twelve envelopes, by an amount -100 .. 100.
 * The law is the one of every knob that takes an LFO (V0.37; knob_cabled_q8, the sum a row of twelve amounts had): at 100, an LFO at its top moves the knob its whole travel up, at its bottom its whole
 * travel down; an envelope gives 0 .. its top, so it moves the knob one way, as on the VCA. A fourth source on a knob that has three cables is refused (his D3), and an amount of 0 frees
 * its cable. Step 1 of his plan (2026-12-17): the designed knobs (design.h) take it; step 2: every other knob that took the bank's LFOs, each with its row of twelve amounts until then (a voice's
 * knobs and its VCA, the kick's, its sequencer's, the bank's own, the tempo, the envelopes'), has its three cables in the place of its row, and so takes the envelopes too.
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

/* no cable moves the knob: all three amounts 0 (a cable with an amount and no source adds 0 too: knob_cabled_q8). The engine's one test before it adds a knob's cables */
static inline int knob_still(const knob_mod_t mod[KNOB_MODS])
{
    return !(mod[0].amount | mod[1].amount | mod[2].amount);
}
/* what the knob's cables add to it, in 1/256 of its step: `now` the sources' outputs by a cable's `from` (KNOB_FROM_END of them: [0] is 0, then the bank's twelve outputs, -32767 .. 32767,
 * then the twelve envelopes', 0 .. 32768); each cable adds its output times its amount, over `reach` steps at 100. The law of every knob that takes an LFO (V0.37): the sum of a row of twelve
 * amounts was this, term by term, so three sources or fewer give the same sum, to the bit. A source past the 24 reads [0]: it adds nothing */
static int32_t knob_cabled_q8(const knob_mod_t mod[KNOB_MODS], const int32_t *now, int32_t reach)
{
    int32_t moved = 0;
    uint32_t n;
    if (knob_still(mod))
        return 0;
    for (n = 0; n < KNOB_MODS; n++) {
        int32_t amount = mod[n].amount > KNOB_AMOUNT_TOP ? KNOB_AMOUNT_TOP : mod[n].amount < -KNOB_AMOUNT_TOP ? -KNOB_AMOUNT_TOP : mod[n].amount;
        if (!amount)                            /* a free cable adds 0: no divide for it (the FM-1's compiler divides by 100 for real), as a row skipped its zeros */
            continue;
        moved += ((now[mod[n].from < KNOB_FROM_END ? mod[n].from : 0u] * amount / KNOB_AMOUNT_TOP) * reach) >> 7;
    }
    return moved;
}
/* the knob's place moved by its cables, in 1/256 of a step: `place_q8` its place, 0 .. top * 256, and knob_cabled_q8's sum over the knob's whole travel (its reach the knob's top), held
 * within 0 .. top * 256 */
static int32_t knob_moved_q8(int32_t place_q8, int32_t top, const knob_mod_t mod[KNOB_MODS], const int32_t *now)
{
    int32_t moved = place_q8 + knob_cabled_q8(mod, now, top);
    return moved < 0 ? 0 : moved > top * 256 ? top * 256 : moved;
}

/* ---- the cables as the panel turns them ---- */
/* the sources of the knob's cables in use, a bit each: bit `from` (KNOB_FROM_LFO + l the bank's LFO l, KNOB_FROM_ENV + e envelope e) */
static uint32_t knob_sources(const knob_mod_t mod[KNOB_MODS])
{
    uint32_t n, sources = 0;
    for (n = 0; n < KNOB_MODS; n++)
        sources |= knob_mod_on(&mod[n]) ? 1u << mod[n].from : 0u;
    return sources;
}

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

/* ---- a record of before step 2 (store.h's load of layout 27 or older) ---- */
/* the cables of a knob that had rows of amounts: `lfo` the bank LFOs' twelve, `env` the envelopes' twelve (the VCA's; 0: none). The three largest amounts stay (each held within -100 .. 100
 * first; a tie: the lower source, an LFO before an envelope), each on a cable in the order of the sources; the others go (Kevin's D2: three a knob). A row of three or fewer is the same
 * sound, to the bit (knob_cabled_q8) */
static void knob_mods_of_amounts(knob_mod_t mod[KNOB_MODS], const int8_t *lfo, const int8_t *env)
{
    uint32_t kept = 0, k, from;
    for (k = 0; k < KNOB_MODS; k++) {
        uint32_t best = 0;
        int32_t most = 0;
        for (from = KNOB_FROM_LFO; from < KNOB_FROM_END; from++) {
            int32_t amount = from < KNOB_FROM_ENV ? lfo[from - KNOB_FROM_LFO] : env ? env[from - KNOB_FROM_ENV] : 0;
            amount = amount < 0 ? -amount : amount;
            amount = amount > KNOB_AMOUNT_TOP ? KNOB_AMOUNT_TOP : amount;
            if (!(kept >> from & 1u) && amount > most)
                best = from, most = amount;
        }
        kept |= best ? 1u << best : 0u;
    }
    for (k = 0, from = KNOB_FROM_LFO; from < KNOB_FROM_END; from++) {
        int32_t amount = from < KNOB_FROM_ENV ? lfo[from - KNOB_FROM_LFO] : env ? env[from - KNOB_FROM_ENV] : 0;
        if (kept >> from & 1u)
            mod[k++] = (knob_mod_t){ (uint8_t)from, (int8_t)(amount > KNOB_AMOUNT_TOP ? KNOB_AMOUNT_TOP : amount < -KNOB_AMOUNT_TOP ? -KNOB_AMOUNT_TOP : amount) };
    }
    for (; k < KNOB_MODS; k++)
        mod[k] = (knob_mod_t){ 0, 0 };
}
_Static_assert(KNOB_FROM_END <= 32u, "a bit for each source in knob_mods_of_amounts");

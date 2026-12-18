/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The one knob function (app/knob.h, Kevin 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo and the envelope"):
 * a knob's place moved by its three cables, by the law of every knob that takes an LFO (knob_cabled_q8: 5b26461's drone_bank_cabled_q8, the sum of a row), and the cables' own rules: three at most (his D2), a fourth refused,
 * an amount of 0 frees one */
#include <stdio.h>
#include <string.h>
#include "drone.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

#define TOP_Q8 (127 * 256)
static int32_t now[KNOB_FROM_END];               /* the sources' outputs by a cable's `from` (knob_cabled_q8): 0 none, the twelve LFOs, the twelve envelopes */
static int32_t *const lfo_now = now + KNOB_FROM_LFO, *const env_now = now + KNOB_FROM_ENV;
static knob_mod_t mods[KNOB_MODS];
static void none(void)
{
    memset(mods, 0, sizeof mods);
    memset(now, 0, sizeof now);
}
static int32_t moved(int32_t place)                /* the knob at a whole place, 0 .. 127, moved by `mods` */
{
    return knob_moved_q8(place * 256, 127, mods, now);
}

static void law(void)
{
    int32_t p, amount, out, same = 1;
    none();
    for (p = 0; p <= 127; p++)
        same &= moved(p) == p * 256;
    check("no cable: the place as it is, in 1/256 of a step", same);
    mods[0] = (knob_mod_t){ KNOB_FROM_LFO + 3u, 100 };
    lfo_now[3] = 32767;
    check("an LFO at its top, amount 100, from the middle: the knob's top", moved(64) == TOP_Q8);
    check("and from 0: 1/256 of a step under it, as every knob's LFO (knob_cabled_q8)", moved(0) == TOP_Q8 - 1);
    lfo_now[3] = -32767;
    check("at its bottom: the knob's bottom, held there (the shift rounds down: from the top too)", moved(64) == 0 && moved(127) == 0);
    mods[0].amount = -100;
    check("amount -100: the LFO upside down", moved(64) == TOP_Q8 && moved(0) == TOP_Q8 - 1);
    for (amount = -100, same = 1; amount <= 100; amount += 7)
        for (out = -32767; out <= 32767; out += 4099) {
            int32_t want = 64 * 256 + ((out * amount / 100) * 127 >> 7);
            mods[0].amount = (int8_t)amount;
            lfo_now[3] = out;
            same &= moved(64) == (want < 0 ? 0 : want > TOP_Q8 ? TOP_Q8 : want);
        }
    check("every amount and output: knob_cabled_q8's sum, reach 127, held within the knob's ends", same);
    none();
    mods[1] = (knob_mod_t){ KNOB_FROM_ENV + 11u, 100 };
    env_now[11] = 32768;
    check("an envelope at its top, amount 100, from 0: the knob's top", moved(0) == TOP_Q8);
    env_now[11] = 0;
    check("at 0: nothing; it moves one way", moved(40) == 40 * 256);
    env_now[11] = 16384, mods[1].amount = -100;
    check("half way, amount -100: half the travel down", moved(127) == TOP_Q8 - TOP_Q8 / 2);
    none();
    mods[0] = (knob_mod_t){ KNOB_FROM_LFO, 50 }, mods[1] = (knob_mod_t){ KNOB_FROM_LFO + 1u, 25 }, mods[2] = (knob_mod_t){ KNOB_FROM_ENV, 10 };
    lfo_now[0] = lfo_now[1] = 32767, env_now[0] = 32768;
    check("three cables add", moved(0) == ((32767 * 50 / 100) * 127 >> 7) + ((32767 * 25 / 100) * 127 >> 7) + ((32768 * 10 / 100) * 127 >> 7));
    none();
    mods[0] = (knob_mod_t){ KNOB_FROM_END, 100 }, mods[1] = (knob_mod_t){ 0, 100 }, mods[2] = (knob_mod_t){ KNOB_FROM_LFO, 0 };
    lfo_now[0] = 32767;
    check("a cable from nothing (0, or past the twelve envelopes) or with no amount moves nothing", moved(30) == 30 * 256 && knob_uncabled(mods));
    mods[2].amount = 127;
    check("an amount past 100 is 100", moved(64) == TOP_Q8 && !knob_uncabled(mods));
}

static void cables(void)
{
    knob_mod_t knob[KNOB_MODS];
    uint32_t from;
    memset(knob, 0, sizeof knob);
    check("a knob with no cable: no amount of any source, not full", knob_mod_amount(knob, KNOB_FROM_LFO) == 0 && !knob_mod_full(knob, KNOB_FROM_ENV + 3u));
    check("a first amount takes a cable", knob_mod_set(knob, KNOB_FROM_LFO + 2u, 40) && knob_mod_amount(knob, KNOB_FROM_LFO + 2u) == 40);
    check("the same source again: its own cable", knob_mod_set(knob, KNOB_FROM_LFO + 2u, -10) && knob_mod_amount(knob, KNOB_FROM_LFO + 2u) == -10
          && (knob[0].from == 0 || knob[1].from == 0 || knob[2].from == 0));
    check("two LFOs and an envelope (Kevin: \"2 lfo + 1 env\")", knob_mod_set(knob, KNOB_FROM_LFO + 5u, 100) && knob_mod_set(knob, KNOB_FROM_ENV + 7u, -100)
          && knob_mod_amount(knob, KNOB_FROM_ENV + 7u) == -100 && knob_mod_amount(knob, KNOB_FROM_LFO + 5u) == 100);
    check("full: a fourth source is refused, nothing changes", knob_mod_full(knob, KNOB_FROM_ENV) && !knob_mod_set(knob, KNOB_FROM_ENV, 30)
          && knob_mod_amount(knob, KNOB_FROM_ENV) == 0 && knob_mod_amount(knob, KNOB_FROM_LFO + 2u) == -10 && knob_mod_amount(knob, KNOB_FROM_LFO + 5u) == 100);
    check("but one of its three still turns", !knob_mod_full(knob, KNOB_FROM_LFO + 5u) && knob_mod_set(knob, KNOB_FROM_LFO + 5u, 60) && knob_mod_amount(knob, KNOB_FROM_LFO + 5u) == 60);
    check("an amount of 0 frees its cable: the fourth source then takes it", knob_mod_set(knob, KNOB_FROM_LFO + 2u, 0) && !knob_mod_full(knob, KNOB_FROM_ENV)
          && knob_mod_set(knob, KNOB_FROM_ENV, 30) && knob_mod_amount(knob, KNOB_FROM_ENV) == 30 && knob_mod_amount(knob, KNOB_FROM_LFO + 2u) == 0);
    check("an amount of 0 for a source with no cable: nothing to do, not refused, also when full", knob_mod_set(knob, KNOB_FROM_LFO + 9u, 0) && knob_mod_full(knob, KNOB_FROM_LFO + 9u));
    for (from = 0; from < 3u; from++)
        knob_mod_set(knob, knob[from].from, 0);
    check("all freed: no cable left, each one { 0, 0 }", knob_uncabled(knob) && !knob[0].from && !knob[1].from && !knob[2].from && !knob[0].amount && !knob[1].amount && !knob[2].amount);
    check("a source out of the 24 takes no cable", !knob_mod_set(knob, 0, 50) && !knob_mod_set(knob, KNOB_FROM_END, 50) && knob_uncabled(knob));
    knob[1] = (knob_mod_t){ KNOB_FROM_LFO, 0 };
    check("a cable with a source and no amount is free", knob_mod_set(knob, KNOB_FROM_LFO + 1u, 5) && knob_mod_set(knob, KNOB_FROM_LFO + 2u, 5) && knob_mod_set(knob, KNOB_FROM_LFO + 3u, 5));
    check("the limit: three (his D2), and the text the value line says at a fourth, in one place", KNOB_MODS == 3u && !strcmp(KNOB_FULL_TEXT, "3 MAX"));
}

/* drone.h's sum of a row of twelve amounts before step 2 (5b26461's drone_bank_cabled_q8), the reference the cables are held to */
static int32_t row_cabled_q8(const int32_t *out, const int8_t *amount, uint32_t count, int32_t reach)
{
    int32_t moved = 0;
    uint32_t l;
    for (l = 0; l < count; l++)
        if (amount[l])
            moved += ((out[l] * drone_limited(amount[l], DRONE_AMOUNT_TOP) / DRONE_AMOUNT_TOP) * reach) >> 7;
    return moved;
}
static uint32_t seed = 12345u;
static uint32_t below(uint32_t n)
{
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return seed % n;
}

/* step 2 (Kevin's plan, 2026-12-17): every knob's twelve LFO amounts are its three cables, the same sum to the bit with three sources or fewer */
static void sum(void)
{
    uint32_t run, k, same = 1, raw = 1, still = 1;
    for (run = 0; run < 200000u; run++) {
        int8_t row[DRONE_BANK_LFOS + DRONE_ENVS];
        int32_t reach = (int32_t)below(255) + 1;
        memset(row, 0, sizeof row);
        none();
        for (k = 0; k < KNOB_FROM_END; k++)
            now[k] = k == 0 ? 0 : k < KNOB_FROM_ENV ? (int32_t)below(65535) - 32767 : (int32_t)below(32769);
        for (k = below(4); k; k--) {            /* up to three sources, an amount past 100 now and then, the same source twice now and then */
            uint32_t from = KNOB_FROM_LFO + below(DRONE_BANK_LFOS + DRONE_ENVS);
            int32_t amount = (int32_t)below(255) - 127;
            row[from - KNOB_FROM_LFO] = (int8_t)amount;
            check("a source of three or fewer takes a cable", knob_mod_set(mods, from, amount));
        }
        same &= knob_cabled_q8(mods, now, reach) == row_cabled_q8(now + KNOB_FROM_LFO, row, DRONE_BANK_LFOS + DRONE_ENVS, reach);
        still &= !knob_still(mods) || knob_cabled_q8(mods, now, reach) == 0;
        raw &= knob_moved_q8(64 * 256, 127, mods, now) == drone_moved_q8(&(param_spec_t){ 127, 4, 0 }, 64, knob_cabled_q8(mods, now, 127));
    }
    check("three cables or fewer: the sum of the row of their amounts, to the bit (200000 at random, amounts past 100 too)", same);
    check("no amount: the knob is still, and its sum 0", still);
    check("knob_moved_q8 is the place and knob_cabled_q8's sum, held within the knob's ends, as drone_moved_q8 holds a value", raw);
    none();
    mods[0] = (knob_mod_t){ KNOB_FROM_END + 3u, 100 }, mods[1] = (knob_mod_t){ 255, -100 };
    now[0] = 0;
    check("a cable from no source (past the 24) adds nothing, and reads within the sources", knob_cabled_q8(mods, now, 127) == 0);
    mods[0] = mods[1] = (knob_mod_t){ 0, 0 };
    check("all amounts 0: still", knob_still(mods));
    mods[2] = (knob_mod_t){ 0, 7 };
    check("an amount on a cable with no source: not still, it adds nothing", !knob_still(mods) && knob_cabled_q8(mods, now, 127) == 0);
}

/* a row of a record before layout 28 into three cables (store.h's load): the three largest amounts (held within -100 .. 100 first), ties to the lower source, in the order of the sources */
static void of_rows(void)
{
    int8_t lfo[DRONE_BANK_LFOS], env[DRONE_ENVS];
    uint32_t run, k, same = 1;
    memset(lfo, 0, sizeof lfo), memset(env, 0, sizeof env);
    knob_mods_of_amounts(mods, lfo, env);
    check("no amount: no cable", knob_uncabled(mods) && !mods[0].from && !mods[1].from && !mods[2].from);
    lfo[1] = 10, lfo[4] = -90, lfo[6] = 30, lfo[8] = 90, lfo[11] = -5;
    knob_mods_of_amounts(mods, lfo, 0);
    check("five sources: the three largest stay, in the order of the sources", mods[0].from == KNOB_FROM_LFO + 4u && mods[0].amount == -90 && mods[1].from == KNOB_FROM_LFO + 6u
          && mods[1].amount == 30 && mods[2].from == KNOB_FROM_LFO + 8u && mods[2].amount == 90);
    memset(lfo, 0, sizeof lfo);
    lfo[2] = 40, lfo[3] = -40, lfo[7] = 40, lfo[9] = 40;
    knob_mods_of_amounts(mods, lfo, 0);
    check("a tie: the lower LFO stays", mods[0].from == KNOB_FROM_LFO + 2u && mods[1].from == KNOB_FROM_LFO + 3u && mods[2].from == KNOB_FROM_LFO + 7u);
    memset(lfo, 0, sizeof lfo);
    lfo[0] = 100, lfo[1] = 127, lfo[2] = -128, lfo[3] = 99;
    knob_mods_of_amounts(mods, lfo, 0);
    check("an amount past 100 is 100 before it is ranked: the three at 100 stay, held to 100", mods[0].from == KNOB_FROM_LFO && mods[0].amount == 100
          && mods[1].from == KNOB_FROM_LFO + 1u && mods[1].amount == 100 && mods[2].from == KNOB_FROM_LFO + 2u && mods[2].amount == -100);
    memset(lfo, 0, sizeof lfo);
    lfo[11] = 50, env[0] = 50, env[5] = -60, env[6] = 20;
    knob_mods_of_amounts(mods, lfo, env);
    check("the VCA's two rows: the LFOs' and the envelopes' ranked together, an LFO before an envelope at a tie", mods[0].from == KNOB_FROM_LFO + 11u && mods[0].amount == 50
          && mods[1].from == KNOB_FROM_ENV && mods[1].amount == 50 && mods[2].from == KNOB_FROM_ENV + 5u && mods[2].amount == -60);
    for (run = 0; run < 20000u; run++) {        /* three sources or fewer: the cables are the row, each source with its amount */
        int32_t want = 0, got = 0;
        memset(lfo, 0, sizeof lfo), memset(env, 0, sizeof env);
        for (k = below(4); k; k--) {
            uint32_t at = below(DRONE_BANK_LFOS + DRONE_ENVS);
            int8_t amount = (int8_t)((int32_t)below(201) - 100);
            if (at < DRONE_BANK_LFOS)
                lfo[at] = amount;
            else
                env[at - DRONE_BANK_LFOS] = amount;
        }
        knob_mods_of_amounts(mods, lfo, env);
        for (k = 0; k < DRONE_BANK_LFOS + DRONE_ENVS; k++) {
            int8_t amount = k < DRONE_BANK_LFOS ? lfo[k] : env[k - DRONE_BANK_LFOS];
            want += amount != 0;
            same &= knob_mod_amount(mods, KNOB_FROM_LFO + k) == amount;
        }
        for (k = 0; k < KNOB_MODS; k++)
            got += knob_mod_on(&mods[k]);
        same &= got == want;
    }
    check("three sources or fewer: a cable for each, its amount the row's (20000 at random)", same);
}

int main(void)
{
    check("the sources: the bank's twelve LFOs, then the twelve envelopes", KNOB_FROM_LFO == 1u && KNOB_FROM_ENV == 1u + DRONE_BANK_LFOS && KNOB_FROM_END == KNOB_FROM_ENV + DRONE_ENVS);
    law();
    cables();
    sum();
    of_rows();
    puts(failed ? "knob_test: FAILED" : "knob_test: ok");
    return failed;
}

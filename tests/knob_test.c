/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The one knob function (app/knob.h, Kevin 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo and the envelope"):
 * a knob's place moved by its three cables, by the law of every knob that takes an LFO (drone.h's drone_bank_cabled_q8), and the cables' own rules: three at most (his D2), a fourth refused,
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
static int32_t lfo_now[DRONE_BANK_LFOS], env_now[DRONE_ENVS];
static knob_mod_t mods[KNOB_MODS];
static void none(void)
{
    memset(mods, 0, sizeof mods);
    memset(lfo_now, 0, sizeof lfo_now);
    memset(env_now, 0, sizeof env_now);
}
static int32_t moved(int32_t place)                /* the knob at a whole place, 0 .. 127, moved by `mods` */
{
    return knob_moved_q8(place * 256, 127, mods, lfo_now, env_now);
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
    check("and from 0: 1/256 of a step under it, as every knob's LFO (drone_bank_cabled_q8)", moved(0) == TOP_Q8 - 1);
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
    check("every amount and output: drone_bank_cabled_q8's sum, reach 127, held within the knob's ends", same);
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

int main(void)
{
    check("the sources: the bank's twelve LFOs, then the twelve envelopes", KNOB_FROM_LFO == 1u && KNOB_FROM_ENV == 1u + DRONE_BANK_LFOS && KNOB_FROM_END == KNOB_FROM_ENV + DRONE_ENVS);
    law();
    cables();
    puts(failed ? "knob_test: FAILED" : "knob_test: ok");
    return failed;
}

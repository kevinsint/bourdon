/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* A voice's engine controls as 5b26461 had them (drone.h's drone_voice_controls_t before step 2 of Kevin's plan of 2026-12-17: each knob's twelve LFO amounts in a row, the VCA's
 * LFOs and envelopes in two rows), and the controls of now in that form, byte for byte as 5b26461 would have made them: the proof that the cables (knob.h) changed nothing else of a
 * voice's controls, and the same amounts where a knob has three sources or fewer. tests/voice_patch_golden.h holds the hashes of 5b26461's play_voice_patch in this form */
#pragma once
#include <stddef.h>
#include <string.h>
#include "drone.h"

/* the things of a voice the bank moved in 5b26461: all of them before the feedback cable's four knobs (2026-12-21), which came after its routes */
#define VOICE_NBANKED_V27 DRONE_BANKED_FB
typedef struct {
    uint8_t on;
    drone_block_controls_t block[DRONE_SLOTS];
    int8_t out_amount[DRONE_OUT_NCABLED][DRONE_LFOS];
    int8_t lfo_amount[DRONE_LFOS][DRONE_LFO_NCABLED][DRONE_LFOS];
    uint8_t fb[DRONE_FB_NPARAM];
    int8_t fb_amount[DRONE_LFOS];
    uint8_t param[DRONE_NPARAM];
    uint8_t lfo[DRONE_LFOS][DRONE_LFO_NPARAM];
    uint8_t send, send_reverb, post, duck, muted;
    int8_t pan;
    uint8_t level_log;
    uint8_t band_low, band_high_less;
    int8_t band_shift;
    uint8_t string[DRONE_STRING_NCTL];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    uint8_t fold;
    int8_t bank_amount[VOICE_NBANKED_V27][DRONE_BANK_LFOS];
    uint8_t howl_low_last;
    drone_bank_route_t bank_route[DRONE_BANK_ROUTES];
    int16_t bank_low[VOICE_NBANKED_V27], bank_high[VOICE_NBANKED_V27];
    uint8_t loop[DRONE_LOOP_NCTL];
    uint8_t loop_source;
    uint8_t source[DRONE_SOURCE_NCTL];
    uint8_t noise, noise_own[DRONE_DIS_NPARAM];
    uint8_t howl[DRONE_HOWL_NPARAM];
    uint8_t howl_lfo[DRONE_HOWL_LFO_NPARAM];
    uint8_t howl_fine;
    uint8_t howl_comp[DRONE_COMP_NPARAM];
    uint8_t howl_invert;
    uint8_t vca_less;
    int8_t vca_bank[DRONE_BANK_LFOS];
    int8_t vca_env[DRONE_ENVS];
    uint8_t noise_to, pd_back, mod_sync;
} voice_controls_v27_t;
/* 5b26461's sizes and places, as its compiler had them (measured on its tree) */
_Static_assert(sizeof(voice_controls_v27_t) == 672u && offsetof(voice_controls_v27_t, bank_amount) == 153u && offsetof(voice_controls_v27_t, howl_low_last) == 489u
               && offsetof(voice_controls_v27_t, bank_route) == 490u && offsetof(voice_controls_v27_t, vca_bank) == 644u && offsetof(voice_controls_v27_t, noise_to) == 668u,
               "the controls of 5b26461, byte for byte");

/* a knob's cables as its row of twelve: each LFO's amount (`env` 1: each envelope's), 0 where it has none */
static void voice_cables_row(const knob_mod_t mod[KNOB_MODS], int env, int8_t row[DRONE_BANK_LFOS])
{
    uint32_t n, first = env ? KNOB_FROM_ENV : KNOB_FROM_LFO;
    memset(row, 0, DRONE_BANK_LFOS);
    for (n = 0; n < KNOB_MODS; n++)
        if (knob_mod_on(&mod[n]) && mod[n].from >= first && mod[n].from < first + DRONE_BANK_LFOS)
            row[mod[n].from - first] = mod[n].amount;
}
/* the controls of now in 5b26461's form: every value as it is, each knob's cables as its row. What 5b26461 did not have is not in it: the feedback cable's four knobs (their values, their
 * cables and their limits), which style_test.c checks apart */
static void voice_controls_to_v27(const drone_voice_controls_t *now, voice_controls_v27_t *was)
{
    uint32_t k;
    memset(was, 0, sizeof *was);
    was->on = now->on;
    memcpy(was->block, now->block, sizeof was->block);
    memcpy(was->out_amount, now->out_amount, sizeof was->out_amount);
    memcpy(was->lfo_amount, now->lfo_amount, sizeof was->lfo_amount);
    memcpy(was->fb, now->fb, sizeof was->fb);
    memcpy(was->fb_amount, now->fb_amount, sizeof was->fb_amount);
    memcpy(was->param, now->param, sizeof was->param);
    memcpy(was->lfo, now->lfo, sizeof was->lfo);
    was->send = now->send, was->send_reverb = now->send_reverb, was->post = now->post, was->duck = now->duck, was->muted = now->muted;
    was->pan = now->pan, was->level_log = now->level_log, was->band_low = now->band_low, was->band_high_less = now->band_high_less, was->band_shift = now->band_shift;
    memcpy(was->string, now->string, sizeof was->string);
    memcpy(was->dis, now->dis, sizeof was->dis);
    memcpy(was->dis_to, now->dis_to, sizeof was->dis_to);
    was->fold = now->fold;
    for (k = 0; k < VOICE_NBANKED_V27; k++)
        voice_cables_row(now->banked_mod[k], 0, was->bank_amount[k]);
    was->howl_low_last = now->howl_low_last;
    memcpy(was->bank_route, now->bank_route, sizeof was->bank_route);
    memcpy(was->bank_low, now->bank_low, sizeof was->bank_low);       /* the first VOICE_NBANKED_V27 of each */
    memcpy(was->bank_high, now->bank_high, sizeof was->bank_high);
    memcpy(was->loop, now->loop, sizeof was->loop);
    was->loop_source = now->loop_source;
    memcpy(was->source, now->source, sizeof was->source);
    was->noise = now->noise;
    memcpy(was->noise_own, now->noise_own, sizeof was->noise_own);
    memcpy(was->howl, now->howl, sizeof was->howl);
    memcpy(was->howl_lfo, now->howl_lfo, sizeof was->howl_lfo);
    was->howl_fine = now->howl_fine;
    memcpy(was->howl_comp, now->howl_comp, sizeof was->howl_comp);
    was->howl_invert = now->howl_invert, was->vca_less = now->vca_less;
    voice_cables_row(now->vca_mod, 0, was->vca_bank);
    voice_cables_row(now->vca_mod, 1, was->vca_env);
    was->noise_to = now->noise_to, was->pd_back = now->pd_back, was->mod_sync = now->mod_sync;
}

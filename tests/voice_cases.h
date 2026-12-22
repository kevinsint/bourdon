/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* Voices at random, each the same every time (a seeded count), and the hash of the controls that play_voice_patch makes of each: the proof that a change of the panel or the screen changes
 * no voice's sound (Kevin, 2026-12-08: "Never transform a voice when we are making an ux ui change"). tests/voice_patch_golden.h holds the hashes of 5b26461's play_voice_patch (itself
 * ddaca67's on these voices, as style_test.c proved until then), made with this file; style_test.c compares the tree's. Every value of the voice is drawn, past its range too: the knobs, the
 * frequency, the SOURCE, the disruptors, the LFO amounts (each knob's three largest, as a record of before step 2 keeps them: knob.h's knob_mods_of_amounts), the howl and its fine pitch, the
 * VCA and its amounts, the designed knobs; and its channel of the mixer, its DUCK and its mute. Its STYLE is the one asked, with no push. */
#pragma once
#include <stdint.h>
#include <string.h>
#include "style.h"
#include "voice_controls_v27.h"

#define VOICE_CASES 300u                /* for each style */
static uint32_t voice_cases_seed;
static uint32_t voice_cases_next(void)
{
    voice_cases_seed = voice_cases_seed * 1664525u + 1013904223u;
    return voice_cases_seed >> 8;
}
static uint32_t voice_cases_cut;         /* the rows of more than three amounts that voice_case cut to three, all its calls together */
static int8_t voice_cases_amount(void)  /* an LFO's amount: most of them none */
{
    uint32_t r = voice_cases_next();
    return (int8_t)(r % 4u ? 0 : (int32_t)(r / 4u % 201u) - 100);
}
/* case n of style `style`: the voice, its channel, its DUCK and its mute */
static void voice_case(uint32_t style, uint32_t n, play_voice_t *play, mixer_channel_t *channel, uint32_t *duck, int *muted)
{
    uint32_t k, l;
    voice_cases_seed = 0x5EED0000u + style * 7919u + n;
    play_voice_start(play, style == STYLE_BOW ? DRONE_STRING_VOICE : 0u);
    play->knob[PLAY_STYLE] = (uint8_t)style;
    for (k = 0; k < PLAY_NKNOB; k++)
        if (k != PLAY_STYLE)
            play->knob[k] = (uint8_t)(n % 10u ? voice_cases_next() % 128u : voice_cases_next() % 256u);
    play->freq = (uint16_t)(voice_cases_next() % (PLAY_FREQ_TOP + 300u));
    play->bow_source = (uint8_t)(voice_cases_next() % (DRONE_VOICES + 2u));
    for (k = 0; k < DRONE_DISRUPTORS; k++) {
        play->dis[k] = (uint8_t)(voice_cases_next() % 2u ? voice_cases_next() % 128u : 0u);
        play->dis_to[k] = (uint8_t)(voice_cases_next() % (DRONE_NTO + 1u));
    }
    for (k = 0; k < PLAY_NBANKED; k++) {       /* a row of twelve amounts, most of them none: its three largest are the knob's cables */
        int8_t row[DRONE_BANK_LFOS];
        uint32_t on = 0;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            on += (row[l] = voice_cases_amount()) != 0;
        voice_cases_cut += on > KNOB_MODS;
        knob_mods_of_amounts(play->banked_mod[k], row, 0);
    }
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        play->howl[k] = (uint8_t)(voice_cases_next() % 140u);
    play->howl_fine = (uint8_t)(voice_cases_next() % 140u);
    play->vca_less = (uint8_t)(voice_cases_next() % 110u);
    {   /* the VCA's two rows, the LFOs' and the envelopes': its three largest */
        int8_t lfo[DRONE_BANK_LFOS], env[DRONE_ENVS];
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            lfo[l] = voice_cases_amount();
        for (l = 0; l < DRONE_ENVS; l++)
            env[l] = voice_cases_amount();
        knob_mods_of_amounts(play->vca_mod, lfo, env);
    }
    for (k = 0; k < DESIGN_SLOTS; k++)
        play->design_place[k] = (uint8_t)(voice_cases_next() % 140u);
    *channel = mixer_channel_new();
    for (k = 0; k < MIXER_NVALUE; k++)
        channel->value[k] = (uint8_t)(voice_cases_next() % 200u);
    channel->post = (uint8_t)(voice_cases_next() % 2u);
    *duck = voice_cases_next() % 128u;
    *muted = (int)(voice_cases_next() % 5u == 0u);
}
static uint64_t voice_cases_hash(const void *bytes, uint32_t size)     /* FNV-1a, a byte at a time */
{
    const uint8_t *b = bytes;
    uint64_t h = 0xCBF29CE484222325ull;
    while (size--)
        h = (h ^ *b++) * 0x100000001B3ull;
    return h;
}
/* the hash of the controls the engine gets, in 5b26461's form, by play_voice_patch: its mixer is the SQUARE curve's since T-032 part 1 (2026-12-22), which tests/voice_patch_golden.h does not
 * hold. The golden is checked, and must be made again, through style_test's seam onto the engine, voice_case_heard_by with mixer_apply_old (the mixer of before), never with this */
static uint64_t voice_case_heard(const play_voice_t *play, const mixer_channel_t *channel, uint32_t duck, int muted)
{
    drone_voice_controls_t patch;
    voice_controls_v27_t was;
    memset(&patch, 0, sizeof patch);
    play_voice_patch(play, channel, duck, muted, &patch);
    voice_controls_to_v27(&patch, &was);
    return voice_cases_hash(&was, sizeof was);
}

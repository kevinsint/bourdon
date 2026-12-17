/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* Voices at random, each the same every time (a seeded count), and the hash of the controls that play_voice_patch makes of each: the proof that a change of the panel or the screen changes
 * no voice's sound (Kevin, 2026-12-08: "Never transform a voice when we are making an ux ui change"). tests/voice_patch_golden.h holds the hashes of ddaca67's play_voice_patch, made with
 * this file; style_test.c compares the tree's. Every value of the voice is drawn, past its range too: the knobs, the frequency, the SOURCE, the disruptors, the LFO amounts, the howl and
 * its fine pitch, the VCA and its amounts, the designed knobs; and its channel of the mixer, its DUCK and its mute. Its STYLE is the one asked, with no push. */
#pragma once
#include <stdint.h>
#include <string.h>
#include "style.h"

#define VOICE_CASES 300u                /* for each style */
#define VOICE_CASES_BYTES offsetof(drone_voice_controls_t, noise_to)   /* the controls as the hashes were made, before noise_to (2026-12-15) and pd_back and pd_flipped (2026-12-16), which no style sets */
static uint32_t voice_cases_seed;
static uint32_t voice_cases_next(void)
{
    voice_cases_seed = voice_cases_seed * 1664525u + 1013904223u;
    return voice_cases_seed >> 8;
}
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
    for (k = 0; k < PLAY_NBANKED; k++)
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            play->bank_amount[k][l] = voice_cases_amount();
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        play->howl[k] = (uint8_t)(voice_cases_next() % 140u);
    play->howl_fine = (uint8_t)(voice_cases_next() % 140u);
    play->vca_less = (uint8_t)(voice_cases_next() % 110u);
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        play->vca_bank[l] = voice_cases_amount();
    for (l = 0; l < DRONE_ENVS; l++)
        play->vca_env[l] = voice_cases_amount();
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
static uint64_t voice_case_heard(const play_voice_t *play, const mixer_channel_t *channel, uint32_t duck, int muted)    /* the hash of the controls the engine gets */
{
    drone_voice_controls_t patch;
    memset(&patch, 0, sizeof patch);
    play_voice_patch(play, channel, duck, muted, &patch);
    return voice_cases_hash(&patch, VOICE_CASES_BYTES);
}

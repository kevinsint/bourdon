/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* MADE BY tools/design_to_c.js FROM tools/designs/<style>.json: do not change it by hand. Kevin's designs, from Macro Craft's export */
#pragma once
#include <stddef.h>
#include "design.h"

/* style 0 */
static const design_target_t design_0_target[] = {
    { (uint16_t)offsetof(drone_voice_controls_t, band_low), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* LOW */
    { (uint16_t)offsetof(drone_voice_controls_t, block[2].param[0]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 70 },    /* Cutoff */
    { (uint16_t)offsetof(drone_voice_controls_t, param[DRONE_LEVEL]), DESIGN_LEVEL, DESIGN_ADD, 0, 188, 0, 0 },    /* GAIN */
    { (uint16_t)offsetof(drone_voice_controls_t, block[2].param[1]), DESIGN_U8, DESIGN_STRONGEST, 0, 127, 0, 20 },    /* Resonance */
    { (uint16_t)offsetof(drone_voice_controls_t, fold), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* Fold */
    { (uint16_t)offsetof(drone_voice_controls_t, noise), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* Noise to Sound */
    { (uint16_t)offsetof(drone_voice_controls_t, noise_own[1]), DESIGN_U8, DESIGN_ADD, 0, 11, 0, 11 },    /* Noise Bits */
    { (uint16_t)offsetof(drone_voice_controls_t, noise_own[2]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* Noise Dust */
    { (uint16_t)offsetof(drone_voice_controls_t, noise_own[0]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 127 },    /* Noise Rate */
    { (uint16_t)offsetof(drone_voice_controls_t, block[2].amount[0][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to Cutoff */
    { (uint16_t)offsetof(drone_voice_controls_t, block[1].amount[0][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to VCO 2 Pitch */
    { (uint16_t)offsetof(drone_voice_controls_t, block[0].amount[0][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to VCO 1 Pitch */
    { (uint16_t)offsetof(drone_voice_controls_t, block[2].amount[1][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to Resonance */
    { (uint16_t)offsetof(drone_voice_controls_t, block[2].amount[1][1]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 2 to Resonance */
    { (uint16_t)offsetof(drone_voice_controls_t, block[1].param[0]), DESIGN_OSC_FINE, DESIGN_ADD, -72, 55, 0, 0 },    /* VCO 2 Detune */
    { (uint16_t)offsetof(drone_voice_controls_t, lfo[1][0]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 22 },    /* LFO 2 Cycle */
    { (uint16_t)offsetof(drone_voice_controls_t, block[3].amount[0][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to Level */
    { (uint16_t)offsetof(drone_voice_controls_t, block[1].amount[0][1]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 2 to VCO 2 Pitch */
    { (uint16_t)offsetof(drone_voice_controls_t, lfo[0][0]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 30 },    /* LFO 1 Cycle */
    { (uint16_t)offsetof(drone_voice_controls_t, lfo_amount[1][0][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to LFO 2 Speed */
    { (uint16_t)offsetof(drone_voice_controls_t, howl[2]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 90 },    /* Loop Feedback */
    { (uint16_t)offsetof(drone_voice_controls_t, howl[0]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* Loop Mix */
    { (uint16_t)offsetof(drone_voice_controls_t, howl[4]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 100 },    /* Loop Cutoff */
    { (uint16_t)offsetof(drone_voice_controls_t, howl[6]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* Loop Fold */
    { (uint16_t)offsetof(drone_voice_controls_t, howl_invert), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 },    /* Loop Polarity */
    { (uint16_t)offsetof(drone_voice_controls_t, howl_low_last), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 },    /* Loop Order */
};
static const design_link_t design_0_link[] = {
    { 0, 0, DESIGN_LATE, 0, 39 },    /* LOW */
    { 0, 1, DESIGN_EVEN, 18, -7 },    /* Cutoff */
    { 0, 2, DESIGN_EVEN, -8, 9 },    /* GAIN */
    { 1, 3, DESIGN_LATE, -20, -6 },    /* Resonance */
    { 1, 4, DESIGN_EVEN, 0, 77 },    /* Fold */
    { 1, 5, DESIGN_LATE, 0, 65 },    /* Noise to Sound */
    { 1, 6, DESIGN_LATE, 0, -7 },    /* Noise Bits */
    { 1, 7, DESIGN_EVEN, 127, 87 },    /* Noise Dust */
    { 1, 8, DESIGN_LATE, -127, -72 },    /* Noise Rate */
    { 2, 9, DESIGN_EVEN, -29, 23 },    /* LFO 1 to Cutoff */
    { 2, 10, DESIGN_EVEN, -1, 21 },    /* LFO 1 to VCO 2 Pitch */
    { 2, 11, DESIGN_EVEN, 1, -7 },    /* LFO 1 to VCO 1 Pitch */
    { 2, 12, DESIGN_EVEN, 0, 100 },    /* LFO 1 to Resonance */
    { 2, 13, DESIGN_EVEN, 0, 68 },    /* LFO 2 to Resonance */
    { 3, 14, DESIGN_EVEN, -8, 33 },    /* VCO 2 Detune */
    { 3, 15, DESIGN_EVEN, 68, 95 },    /* LFO 2 Cycle */
    { 3, 16, DESIGN_EVEN, 1, 15 },    /* LFO 1 to Level */
    { 3, 17, DESIGN_EVEN, -4, 51 },    /* LFO 2 to VCO 2 Pitch */
    { 3, 18, DESIGN_EVEN, -19, 97 },    /* LFO 1 Cycle */
    { 3, 19, DESIGN_EVEN, 0, -100 },    /* LFO 1 to LFO 2 Speed */
    { 4, 20, DESIGN_EVEN, -90, -26 },    /* Loop Feedback */
    { 4, 21, DESIGN_EARLY, 0, 127 },    /* Loop Mix */
    { 5, 22, DESIGN_EVEN, -44, 16 },    /* Loop Cutoff */
    { 5, 3, DESIGN_EVEN, -20, 107 },    /* Resonance */
    { 5, 23, DESIGN_EVEN, 0, 35 },    /* Loop Fold */
    { 6, 24, DESIGN_EVEN, 0, 1 },    /* Loop Polarity */
    { 7, 25, DESIGN_EVEN, 0, 1 },    /* Loop Order */
};
static const design_t design_0 = {
    .key_name = { "SOUND", "FEEDBACK", "", "", "", "", "", "", "", "", "", "", "", "", "", "" },
    .knob_name = {
        "FREQ", "GRIT", "MOV", "STRS",
        "FBK", "GRIT", "POL", "MODE",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
    },
    .designed = 0x00000000000000ffull, .switched = 0x00000000000000c0ull,
    .freq_slot = 0, .freq_left = 435, .freq_right = 8832,
    .target = design_0_target, .targets = 26, .link = design_0_link, .links = 27,
};

/* style 1 */
static const design_target_t design_1_target[] = {
    { (uint16_t)offsetof(drone_voice_controls_t, pd_back), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 },    /* VCO 1 Direction */
    { (uint16_t)offsetof(drone_voice_controls_t, block[0].param[2]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 64 },    /* VCO 1 PD Amount */
    { (uint16_t)offsetof(drone_voice_controls_t, block[1].param[0]), DESIGN_OSC_FINE, DESIGN_ADD, -3076, 3068, 0, 0 },    /* VCO 2 Pitch */
    { (uint16_t)offsetof(drone_voice_controls_t, source[0]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* VCO 2 to Phase */
    { (uint16_t)offsetof(drone_voice_controls_t, source[1]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* VCO 2 to Freq */
    { (uint16_t)offsetof(drone_voice_controls_t, source[2]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 40 },    /* VCO 2 to PD Amount */
    { (uint16_t)offsetof(drone_voice_controls_t, mod_sync), DESIGN_U8, DESIGN_ADD, 0, 2, 0, 0 },    /* VCO 2 Sync */
};
static const design_link_t design_1_link[] = {
    { 1, 0, DESIGN_EVEN, 0, 1 },    /* VCO 1 Direction */
    { 2, 1, DESIGN_EVEN, -64, 63 },    /* VCO 1 PD Amount */
    { 4, 2, DESIGN_EVEN, -3076, 3068 },    /* VCO 2 Pitch */
    { 5, 3, DESIGN_EVEN, 0, 90 },    /* VCO 2 to Phase */
    { 6, 4, DESIGN_LATE, 0, 106 },    /* VCO 2 to Freq */
    { 6, 5, DESIGN_EVEN, 0, 87 },    /* VCO 2 to PD Amount */
    { 7, 6, DESIGN_EVEN, 0, 2 },    /* VCO 2 Sync */
};
static const design_t design_1 = {
    .key_name = { "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "" },
    .knob_name = {
        "FREQ", "DIR", "PD1", "",
        "P2", "PH", "GRIT", "SYNC",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
    },
    .designed = 0x00000000000000f7ull, .switched = 0x0000000000000082ull,
    .freq_slot = 0, .freq_left = 0, .freq_right = 13722,
    .target = design_1_target, .targets = 7, .link = design_1_link, .links = 7,
};

/* style 2 */
static const design_target_t design_2_target[] = {
    { (uint16_t)offsetof(drone_voice_controls_t, band_high_less), DESIGN_U8_LESS, DESIGN_ADD, 0, 127, 0, 0 },    /* HIGH */
    { (uint16_t)offsetof(drone_voice_controls_t, band_low), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* LOW */
    { (uint16_t)offsetof(drone_voice_controls_t, block[1].param[1]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 90 },    /* Resonance */
    { (uint16_t)offsetof(drone_voice_controls_t, block[0].kind), DESIGN_U8, DESIGN_ADD, 0, 2, 0, 2 },    /* VCO 1 Wave */
    { (uint16_t)offsetof(drone_voice_controls_t, lfo[0][0]), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 50 },    /* LFO 1 Cycle */
    { (uint16_t)offsetof(drone_voice_controls_t, block[0].amount[0][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to VCO 1 Pitch */
    { (uint16_t)offsetof(drone_voice_controls_t, block[1].amount[0][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to Cutoff */
    { (uint16_t)offsetof(drone_voice_controls_t, block[1].amount[1][0]), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 },    /* LFO 1 to Resonance */
    { (uint16_t)offsetof(drone_voice_controls_t, fb[3]), DESIGN_FB_TIME, DESIGN_ADD, 0, 4095, 0, 0 },    /* Feedback Time */
    { (uint16_t)offsetof(drone_voice_controls_t, fb_cutoff), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 100 },    /* Feedback Cutoff */
    { (uint16_t)offsetof(drone_voice_controls_t, fb_resonance), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },    /* Feedback Resonance */
    { (uint16_t)offsetof(drone_voice_controls_t, fb_invert), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 },    /* Feedback Polarity */
    { (uint16_t)offsetof(drone_voice_controls_t, fb[2]), DESIGN_U8, DESIGN_ADD, 1, 127, 77, 50 },    /* Feedback Level */
    { (uint16_t)offsetof(drone_voice_controls_t, block[2].amount[0][0]), DESIGN_S8, DESIGN_ADD, -100, 100, -1, 0 },    /* LFO 1 to Level */
    { (uint16_t)offsetof(drone_voice_controls_t, fb_filter), DESIGN_U8, DESIGN_ADD, 0, 4, 4, 0 },    /* Feedback Filter */
};
static const design_link_t design_2_link[] = {
    { 1, 0, DESIGN_EARLY, -82, 0 },    /* HIGH */
    { 1, 1, DESIGN_LATE, 0, 90 },    /* LOW */
    { 2, 2, DESIGN_EVEN, -90, 37 },    /* Resonance */
    { 3, 3, DESIGN_EVEN, -2, 0 },    /* VCO 1 Wave */
    { 4, 4, DESIGN_EVEN, 26, 77 },    /* LFO 1 Cycle */
    { 5, 5, DESIGN_EVEN, -100, 100 },    /* LFO 1 to VCO 1 Pitch */
    { 6, 6, DESIGN_EVEN, -100, 100 },    /* LFO 1 to Cutoff */
    { 7, 7, DESIGN_EVEN, -100, 100 },    /* LFO 1 to Resonance */
    { 8, 8, DESIGN_EVEN, -256, 3839 },    /* Feedback Time */
    { 9, 9, DESIGN_EVEN, -100, 27 },    /* Feedback Cutoff */
    { 10, 10, DESIGN_EVEN, 0, 127 },    /* Feedback Resonance */
    { 11, 11, DESIGN_EVEN, 0, 1 },    /* Feedback Polarity */
};
static const design_t design_2 = {
    .key_name = { "OSC", "LFO", "FBK", "", "", "", "", "", "", "", "", "", "", "", "", "" },
    .knob_name = {
        "FRQ", "LP", "RES", "SHP",
        "FRQ", "", "", "",
        "TIME", "LP", "RES", "POL",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
        "", "", "", "",
    },
    .designed = 0x0000000000000fffull, .switched = 0x0000000000000808ull,
    .freq_slot = 0, .freq_left = 1976, .freq_right = 13722,
    .target = design_2_target, .targets = 15, .link = design_2_link, .links = 12,
};

static const design_t *const design_of_style[DESIGN_STYLES] = {
    [0] = &design_0,
    [1] = &design_1,
    [2] = &design_2,
};

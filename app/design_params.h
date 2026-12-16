/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The values of a style that Macro Craft (Kevin's voice designer, local/macro_craft) lets a design move: the style's own, one by one, in the page's order, with their name, their range and
 * what they are (SHOW_...). One walk for the test page's engine (local/voice_test/engine.c: its screens and its inside list) and for tools/design_params.c (what tools/design_to_c.js
 * reads), so that a name the page offers is the name the converter knows. The visitor may put a new value in `place`: the page turns the style that way. */
#pragma once
#include "style.h"

enum { SHOW_WAVE, SHOW_FILTER, SHOW_LFO_WAVE, SHOW_SEMITONES, SHOW_CENTS, SHOW_CUTOFF, SHOW_PERCENT, SHOW_DB, SHOW_LFO_SPEED, SHOW_TO_PITCH, SHOW_TO_CUTOFF, SHOW_TO_PERCENT, SHOW_TO_SPEED, SHOW_FB_TIME, SHOW_FREE_PITCH };
#define SHOW_FREE_PITCH SHOW_FREE_PITCH /* so that the test page's engine, which also builds on an app/ of before, sees that this one has it */
/* SHOW_FREE_PITCH: the value is two bytes from `place`, an oscillator's pitch and fine tuning, as one number, 128 * pitch + fine; every other value is one byte */
/* one value: its group and name (the name is `a` and `b` put together), where it is, whether it is a signed byte, its range, how it is shown (SHOW_...) and `from` for that */
typedef void (*design_visit_t)(void *who, const char *group, const char *a, const char *b, uint8_t *place, int is_signed, int32_t low, int32_t high, int show, int32_t from);
static void design_walk(style_t *style, design_visit_t one, void *who)
{
    static const char *const vco_name[DRONE_SLOTS] = { "VCO 1", "VCO 2", "VCO 3", "VCO 4", "VCO 5", "VCO 6" };
    static const char *const lfo_name[DRONE_LFOS] = { "LFO 1", "LFO 2", "LFO 3" };
    static const char *const to_pitch[DRONE_SLOTS] = { " to VCO 1 Pitch", " to VCO 2 Pitch", " to VCO 3 Pitch", " to VCO 4 Pitch", " to VCO 5 Pitch", " to VCO 6 Pitch" };
    static const char *const to_pd[DRONE_SLOTS] = { " to VCO 1 PD", " to VCO 2 PD", " to VCO 3 PD", " to VCO 4 PD", " to VCO 5 PD",
                                                    " to VCO 6 PD" };
    drone_voice_controls_t *p = &style->patch;
    drone_block_controls_t *first = &p->block[0];
    uint32_t s, l, r, n = 0;
    for (s = 0; s < DRONE_SLOTS; s++) {
        drone_block_controls_t *b = &p->block[s];
        if (b->type != DRONE_BLOCK_VCO)
            continue;
        if (b->kind <= DRONE_TRIANGLE)
            one(who, "Oscillators", vco_name[n], " Wave", &b->kind, 0, 0, DRONE_TRIANGLE, SHOW_WAVE, 0);
        if (drone_wave_is_pd(b->kind))          /* a phase distortion wave's amount (drone.h's drone_pd_knee ..); the wave is the style's (Kevin, 2026-12-15, REED: "this voice is only reso") */
            one(who, "Oscillators", vco_name[n], " PD Amount", &b->param[DRONE_VCO_PD], 0, 0, 127, SHOW_PERCENT, 0);
        if (b != first) {
            if (b->kind == DRONE_MOD)           /* free, in 1/128 semitone (Kevin, 2026-12-15: "vco free pitch too") */
                one(who, "Oscillators", vco_name[n], " Pitch", &b->param[DRONE_VCO_PITCH], 0, (first->param[DRONE_VCO_PITCH] - 24) * 128 + first->param[DRONE_VCO_FINE],
                    (first->param[DRONE_VCO_PITCH] + 24) * 128 + first->param[DRONE_VCO_FINE], SHOW_FREE_PITCH, first->param[DRONE_VCO_PITCH] * 128 + first->param[DRONE_VCO_FINE]);
            else
                one(who, "Oscillators", vco_name[n], " Pitch", &b->param[DRONE_VCO_PITCH], 0, first->param[DRONE_VCO_PITCH] - 24, first->param[DRONE_VCO_PITCH] + 24, SHOW_SEMITONES, first->param[DRONE_VCO_PITCH]);
            if (b->kind != DRONE_MOD)           /* a modulator has none (Kevin, 2026-12-16: "remove vco detune, not useful"): its free pitch has the fine steps */
                one(who, "Oscillators", vco_name[n], " Detune", &b->param[DRONE_VCO_FINE], 0, 0, 127, SHOW_CENTS, first->param[DRONE_VCO_FINE]);
        }
        if (b->kind == DRONE_MOD) {             /* a PD wave's modulator: its three depths, the voice's source places (drone.h: DRONE_MOD_...) */
            one(who, "Oscillators", vco_name[n], " to Phase", &p->source[DRONE_MOD_PHASE], 0, 0, 127, SHOW_PERCENT, 0);
            one(who, "Oscillators", vco_name[n], " to Freq", &p->source[DRONE_MOD_FREQ], 0, 0, 127, SHOW_PERCENT, 0);
            one(who, "Oscillators", vco_name[n], " to PD Amount", &p->source[DRONE_MOD_PD], 0, 0, 127, SHOW_PERCENT, 0);
        }
        n++;
    }
    for (s = 0; s < DRONE_SLOTS; s++) {
        drone_block_controls_t *b = &p->block[s];
        if (b->type == DRONE_BLOCK_VCF) {
            one(who, "Filter and Level", "Filter", "", &b->kind, 0, 0, DRONE_NFILTER - 1, SHOW_FILTER, 0);
            one(who, "Filter and Level", "Cutoff", "", &b->param[DRONE_VCF_CUTOFF], 0, 0, 127, SHOW_CUTOFF, 0);
            one(who, "Filter and Level", "Resonance", "", &b->param[DRONE_VCF_RESONANCE], 0, 0, 127, SHOW_PERCENT, 0);
        } else if (b->type == DRONE_BLOCK_VCA) {
            one(who, "Filter and Level", "Level", "", &b->param[DRONE_VCA_LEVEL], 0, 0, 127, SHOW_DB, 0);
        }
    }
    for (l = 0; l < DRONE_LFOS; l++) {
        int32_t depth = p->lfo[l][DRONE_LFO_DEPTH];     /* of 128: how much of its amounts the LFO gives (drone_play) */
        if (!depth)                             /* the style does not have it */
            continue;
        one(who, lfo_name[l], lfo_name[l], " Cycle", &p->lfo[l][DRONE_LFO_SPEED], 0, 0, 127, SHOW_LFO_SPEED, 0);
        one(who, lfo_name[l], lfo_name[l], " Wave", &p->lfo[l][DRONE_LFO_WAVE], 0, 0, DRONE_LFO_NWAVE - 1, SHOW_LFO_WAVE, 0);
        for (s = n = 0; s < DRONE_SLOTS; s++) {
            drone_block_controls_t *b = &p->block[s];
            if (b->type == DRONE_BLOCK_VCO) {
                one(who, lfo_name[l], lfo_name[l], to_pitch[n], (uint8_t *)&b->amount[DRONE_VCO_PITCH][l], 1, -100, 100, SHOW_TO_PITCH, drone_block_reach[DRONE_BLOCK_VCO][DRONE_VCO_PITCH] * 100 * depth / 128);
                if (drone_wave_is_pd(b->kind))
                    one(who, lfo_name[l], lfo_name[l], to_pd[n], (uint8_t *)&b->amount[DRONE_VCO_PD][l], 1, -100, 100, SHOW_TO_PERCENT, drone_block_reach[DRONE_BLOCK_VCO][DRONE_VCO_PD] * depth / 128);
                n++;
            } else if (b->type == DRONE_BLOCK_VCF) {
                one(who, lfo_name[l], lfo_name[l], " to Cutoff", (uint8_t *)&b->amount[DRONE_VCF_CUTOFF][l], 1, -100, 100, SHOW_TO_CUTOFF, drone_block_reach[DRONE_BLOCK_VCF][DRONE_VCF_CUTOFF] * depth / 128);
                one(who, lfo_name[l], lfo_name[l], " to Resonance", (uint8_t *)&b->amount[DRONE_VCF_RESONANCE][l], 1, -100, 100, SHOW_TO_PERCENT, 127 * depth / 128);
            } else if (b->type == DRONE_BLOCK_VCA)
                one(who, lfo_name[l], lfo_name[l], " to Level", (uint8_t *)&b->amount[DRONE_VCA_LEVEL][l], 1, -100, 100, SHOW_TO_PERCENT, 127 * depth / 128);
        }
        if (l == 0 && p->lfo[1][DRONE_LFO_DEPTH])
            one(who, lfo_name[0], lfo_name[0], " to LFO 2 Speed", (uint8_t *)&p->lfo_amount[1][DRONE_LFO_TO_SPEED][0], 1, -100, 100, SHOW_TO_SPEED, drone_lfo_cable_reach[DRONE_LFO_TO_SPEED] * depth / 128);
    }
    if (p->fb[DRONE_FB_LEVEL]) {
        one(who, "Feedback", "Feedback Level", "", &p->fb[DRONE_FB_LEVEL], 0, 1, 127, SHOW_PERCENT, 0);
        one(who, "Feedback", "Feedback Time", "", &p->fb[DRONE_FB_TIME], 0, 0, 255, SHOW_FB_TIME, 0);
    }
    for (r = 0; r < STYLE_ROUTES; r++) {
        style_route_t *route = &style->route[r];
        int vco = route->block != STYLE_TO_FB && p->block[route->block % DRONE_SLOTS].type == DRONE_BLOCK_VCO;     /* REED's: onto its PD amount */
        int cutoff = route->block != STYLE_TO_FB && !vco && route->param == DRONE_VCF_CUTOFF;
        if (route->reach)
            one(who, "Knob Range", route->knob == PLAY_TONE ? "TONE" : "GRIT", route->block == STYLE_TO_FB ? " to Feedback" : vco ? " to PD Amount" : cutoff ? " to Cutoff" : " to Resonance",
                (uint8_t *)&route->reach, 1, 1, 127, cutoff ? SHOW_TO_CUTOFF : SHOW_TO_PERCENT, 100);
    }
}

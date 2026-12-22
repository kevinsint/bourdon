/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* design_apply (design.h) on a design made here: each kind, each Together mode, each curve, the halves, the FREQ knob's followers and the held ranges. The proof that it is
 * what Macro Craft plays is local/macro_craft/design_diff_test.js; this is the rule in plain cases, and against a float reference over many places. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "design.h"
#include "design_table.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

#define AT(field) ((uint16_t)offsetof(drone_voice_controls_t, field))
static drone_voice_controls_t controls;
static uint8_t place[DESIGN_SLOTS];

/* a design of `targets` and `links`, with no FREQ knob */
static design_t made(const design_target_t *target, uint8_t targets, const design_link_t *link, uint8_t links)
{
    design_t design;
    memset(&design, 0, sizeof design);
    design.freq_slot = DESIGN_NO_SLOT;
    design.target = target, design.targets = targets;
    design.link = link, design.links = links;
    return design;
}
/* the value of one byte after one design of one target and its links, the knobs at `p` (all slots) */
static int32_t band_low_after(int mode, const design_link_t *link, uint8_t links, uint8_t band_low, uint8_t p)
{
    design_target_t target = { AT(band_low), DESIGN_U8, (uint8_t)mode, 0, 127, 0, 0 };
    design_t design = made(&target, 1, link, links);
    memset(place, p, sizeof place);
    memset(&controls, 0, sizeof controls);
    controls.band_low = band_low;
    design_apply(&design, place, 0, &controls);
    return controls.band_low;
}

static void kinds_and_curves(void)
{
    const design_link_t even = { 0, 0, DESIGN_EVEN, 10, 50 }, late = { 0, 0, DESIGN_LATE, 0, 100 }, early = { 0, 0, DESIGN_EARLY, 0, 100 };
    design_t none = made(0, 0, 0, 0);
    uint8_t before[sizeof controls];
    memset(&controls, 7, sizeof controls);
    memcpy(before, &controls, sizeof controls);
    design_apply(&none, place, 0, &controls);
    check("a design with no link changes nothing", !memcmp(before, &controls, sizeof controls));
    design_apply(0, place, 0, &controls);
    check("no design changes nothing", !memcmp(before, &controls, sizeof controls));
    check("EVEN: the knob at 0 gives left", band_low_after(DESIGN_ADD, &even, 1, 20, 0) == 30);
    check("EVEN: the knob at its top gives right", band_low_after(DESIGN_ADD, &even, 1, 20, 127) == 70);
    check("EVEN: 63 of 127: 10 + 40 * 63 / 127 = 29.84, to 30, on top of the 20 it had", band_low_after(DESIGN_ADD, &even, 1, 20, 63) == 50);
    check("LATE: 64 of 127: 100 * x^2 = 25.39, to 25", band_low_after(DESIGN_ADD, &late, 1, 0, 64) == 25);
    check("EARLY: 64 of 127: 100 * (1 - (1 - x)^2) = 75.38, to 75", band_low_after(DESIGN_ADD, &early, 1, 0, 64) == 75);
    check("a place past 127 is 127", band_low_after(DESIGN_ADD, &even, 1, 0, 200) == 50);
}

static void halves(void)
{
    /* two links of one knob, moves 1 and 2 at place 0: the mean 1.5 goes up to 2; moves -1 and -2: -1.5 goes up to -1 (Math.round) */
    const design_link_t up[2] = { { 0, 0, DESIGN_EVEN, 1, 1 }, { 0, 0, DESIGN_EVEN, 2, 2 } }, down[2] = { { 0, 0, DESIGN_EVEN, -1, -1 }, { 0, 0, DESIGN_EVEN, -2, -2 } };
    const design_link_t sum[3] = { { 0, 0, DESIGN_EVEN, 1, 1 }, { 0, 0, DESIGN_EVEN, 1, 1 }, { 0, 0, DESIGN_EVEN, -2, -2 } };
    check("AVERAGE of 1 and 2 is 1.5: a half goes up", band_low_after(DESIGN_AVERAGE, up, 2, 50, 0) == 52);
    check("AVERAGE of -1 and -2 is -1.5: a half goes up, to -1", band_low_after(DESIGN_AVERAGE, down, 2, 50, 0) == 49);
    check("AVERAGE of 1, 1 and -2 is 0", band_low_after(DESIGN_AVERAGE, sum, 3, 50, 0) == 50);
    check("ADD of 1 and 2 is 3", band_low_after(DESIGN_ADD, up, 2, 50, 0) == 53);
}

static void strongest(void)
{
    const design_link_t tie[2] = { { 0, 0, DESIGN_EVEN, 5, 5 }, { 0, 0, DESIGN_EVEN, -5, -5 } }, back[2] = { { 0, 0, DESIGN_EVEN, -5, -5 }, { 0, 0, DESIGN_EVEN, 5, 5 } };
    const design_link_t far[2] = { { 0, 0, DESIGN_EVEN, 3, 3 }, { 0, 0, DESIGN_EVEN, -7, -7 } };
    const design_link_t zero[2] = { { 0, 0, DESIGN_EVEN, 0, 0 }, { 0, 0, DESIGN_EVEN, 0, 0 } };
    check("STRONGEST: +5 and -5 tie: the first", band_low_after(DESIGN_STRONGEST, tie, 2, 50, 0) == 55);
    check("STRONGEST: -5 and +5 tie: the first", band_low_after(DESIGN_STRONGEST, back, 2, 50, 0) == 45);
    check("STRONGEST: the move furthest from 0", band_low_after(DESIGN_STRONGEST, far, 2, 50, 0) == 43);
    check("STRONGEST: no move at all", band_low_after(DESIGN_STRONGEST, zero, 2, 50, 0) == 50);
}

static void held_ranges_and_kinds(void)
{
    const design_link_t big = { 0, 0, DESIGN_EVEN, 100, 100 }, small = { 0, 0, DESIGN_EVEN, -100, -100 };
    design_target_t target;
    design_t design;
    check("U8 is held at its top", band_low_after(DESIGN_ADD, &big, 1, 100, 0) == 127);
    check("U8 is held at its bottom", band_low_after(DESIGN_ADD, &small, 1, 30, 0) == 0);

    memset(&controls, 0, sizeof controls);
    target = (design_target_t){ AT(band_shift), DESIGN_S8, DESIGN_ADD, -100, 100, 0, 0 };
    design = made(&target, 1, &small, 1);
    controls.band_shift = -20;
    design_apply(&design, place, 0, &controls);
    check("S8: a signed byte, held at -100", controls.band_shift == -100);
    design = made(&target, 1, &big, 1);
    controls.band_shift = -20;
    design_apply(&design, place, 0, &controls);
    check("S8: -20 + 100 = 80", controls.band_shift == 80);

    target = (design_target_t){ AT(param[DRONE_LEVEL]), DESIGN_LEVEL, DESIGN_ADD, 0, DRONE_FADER_TOP, 0, 0 };
    design = made(&target, 1, &big, 1);
    controls.param[DRONE_LEVEL] = 0;
    design_apply(&design, place, 0, &controls);
    check("LEVEL: a GAIN that is 0 (OFF) stays 0", controls.param[DRONE_LEVEL] == 0);
    controls.param[DRONE_LEVEL] = 127;
    design_apply(&design, place, 0, &controls);
    check("LEVEL: held at the fader's top", controls.param[DRONE_LEVEL] == DRONE_FADER_TOP);
    design = made(&target, 1, &small, 1);
    controls.param[DRONE_LEVEL] = 50;
    design_apply(&design, place, 0, &controls);
    check("LEVEL: it may reach 0", controls.param[DRONE_LEVEL] == 0);

    /* the high cut is stored as 127 less the knob (band_high_less): the move is the knob's, rounded as the knob's. -2 and -3 give -2.5, which goes up to -2: the knob is 125, the byte 2 */
    {
        const design_link_t two[2] = { { 0, 0, DESIGN_EVEN, -2, -2 }, { 0, 0, DESIGN_EVEN, -3, -3 } };
        target = (design_target_t){ AT(band_high_less), DESIGN_U8_LESS, DESIGN_AVERAGE, 0, 127, 0, 0 };
        design = made(&target, 1, two, 2);
        controls.band_high_less = 0;
        design_apply(&design, place, 0, &controls);
        check("U8_LESS: the knob 127 moves -2.5 to 125: the byte 2, not 3", controls.band_high_less == 2);
        design = made(&target, 1, &big, 1);
        controls.band_high_less = 100;
        design_apply(&design, place, 0, &controls);
        check("U8_LESS: held at the knob's top (the byte 0)", controls.band_high_less == 0);
        {
            const design_link_t low = { 0, 0, DESIGN_EVEN, -300, -300 };
            design = made(&target, 1, &low, 1);
        }
        design_apply(&design, place, 0, &controls);
        check("U8_LESS: held at the knob's bottom (the byte 127)", controls.band_high_less == 127);
    }
}

static void howl_pitch(void)
{
    const design_link_t more = { 0, 0, DESIGN_EVEN, 50, 50 }, less = { 0, 0, DESIGN_EVEN, -7000, -7000 }, top = { 0, 0, DESIGN_EVEN, 6000, 6000 };
    design_target_t target = { AT(howl[DRONE_HOWL_PITCH]), DESIGN_HOWL_PITCH, DESIGN_ADD, 0, DRONE_HOWL_PITCH_TOP, 0, 0 };
    design_t design = made(&target, 1, &more, 1);
    memset(&controls, 0, sizeof controls);
    controls.howl[DRONE_HOWL_PITCH] = 24, controls.howl_fine = 100;
    design_apply(&design, place, 0, &controls);
    check("HOWL_PITCH: 3072 + 100 + 50 = 3222: 25 semitones and 22", controls.howl[DRONE_HOWL_PITCH] == 25 && controls.howl_fine == 22);
    design = made(&target, 1, &top, 1);
    design_apply(&design, place, 0, &controls);
    check("HOWL_PITCH: held at 6144: 48 semitones, no fine", controls.howl[DRONE_HOWL_PITCH] == 48 && controls.howl_fine == 0);
    design = made(&target, 1, &less, 1);
    design_apply(&design, place, 0, &controls);
    check("HOWL_PITCH: held at 0", controls.howl[DRONE_HOWL_PITCH] == 0 && controls.howl_fine == 0);
}

/* GLASS's Feedback Time (Kevin, 2026-12-21): the cable's time in 1/16 frame, 0 .. DRONE_FB_TIME_TOP, two bytes of the controls that are not side by side, fb[DRONE_FB_TIME] (whole frames) and fb_fine
 * (the 1/16 above them): a move carries from one into the other, held at both ends. A cable on its knob reaches both bytes (design_target_bytes) */
static void fb_time(void)
{
    const design_link_t more = { 0, 0, DESIGN_EVEN, 50, 50 }, less = { 0, 0, DESIGN_EVEN, -7000, -7000 }, top = { 0, 0, DESIGN_EVEN, 6000, 6000 };
    design_target_t target = { AT(fb[DRONE_FB_TIME]), DESIGN_FB_TIME, DESIGN_ADD, 0, DRONE_FB_TIME_TOP, 0, 0 }, fine = { AT(fb_fine), DESIGN_U8, DESIGN_ADD, 0, 15, 0, 0 };
    design_t design = made(&target, 1, &more, 1);
    uint32_t byte[2];
    memset(&controls, 0, sizeof controls);
    controls.fb[DRONE_FB_TIME] = 16, controls.fb_fine = 9;
    design_apply(&design, place, 0, &controls);
    check("FB_TIME: 256 + 9 + 50 = 315: 19 frames and 11/16", controls.fb[DRONE_FB_TIME] == 19 && controls.fb_fine == 11);
    design = made(&target, 1, &top, 1);
    design_apply(&design, place, 0, &controls);
    check("FB_TIME: held at 4095: 255 frames and 15/16", controls.fb[DRONE_FB_TIME] == 255 && controls.fb_fine == 15);
    design = made(&target, 1, &less, 1);
    design_apply(&design, place, 0, &controls);
    check("FB_TIME: held at 0", controls.fb[DRONE_FB_TIME] == 0 && controls.fb_fine == 0);
    check("FB_TIME writes its two bytes, and shares fb_fine's", design_target_bytes(&target, byte) == 2u && byte[0] == AT(fb[DRONE_FB_TIME]) && byte[1] == AT(fb_fine)
          && design_targets_share(&target, &fine));
}

/* an oscillator's pitch and fine tuning as style_patch makes them from the voice's FREQ: the pair is one number, 128 * pitch + fine, and a move of one carries into the other */
static void oscillator(void)
{
    const design_link_t fine = { 0, 0, DESIGN_EVEN, 50, 50 }, octave = { 0, 0, DESIGN_EVEN, 12, 12 }, down = { 0, 0, DESIGN_EVEN, -127, -127 };
    design_target_t target = { AT(block[1].param[DRONE_VCO_PITCH]), DESIGN_OSC_FINE, DESIGN_ADD, -64, 63, 0, 0 };
    design_t design = made(&target, 1, &fine, 1);
    memset(&controls, 0, sizeof controls);
    controls.block[1].param[DRONE_VCO_PITCH] = 40, controls.block[1].param[DRONE_VCO_FINE] = 100;
    design_apply(&design, place, 0, &controls);
    check("OSC_FINE: 40 * 128 + 100 + 50: 41 and 22", controls.block[1].param[DRONE_VCO_PITCH] == 41 && controls.block[1].param[DRONE_VCO_FINE] == 22);
    target.low = -10, target.high = 10;
    design = made(&target, 1, &fine, 1);
    controls.block[1].param[DRONE_VCO_PITCH] = 40, controls.block[1].param[DRONE_VCO_FINE] = 100;
    design_apply(&design, place, 0, &controls);
    check("OSC_FINE: the move is held to the range of the move: 10", controls.block[1].param[DRONE_VCO_PITCH] == 40 && controls.block[1].param[DRONE_VCO_FINE] == 110);
    target = (design_target_t){ AT(block[1].param[DRONE_VCO_PITCH]), DESIGN_OSC_PITCH, DESIGN_ADD, -24, 24, 0, 0 };
    design = made(&target, 1, &octave, 1);
    controls.block[1].param[DRONE_VCO_PITCH] = 40, controls.block[1].param[DRONE_VCO_FINE] = 100;
    design_apply(&design, place, 0, &controls);
    check("OSC_PITCH: 12 semitones are 1536", controls.block[1].param[DRONE_VCO_PITCH] == 52 && controls.block[1].param[DRONE_VCO_FINE] == 100);
    target = (design_target_t){ AT(block[1].param[DRONE_VCO_PITCH]), DESIGN_OSC_FINE, DESIGN_ADD, -127, 127, 0, 0 };
    design = made(&target, 1, &down, 1);
    controls.block[1].param[DRONE_VCO_PITCH] = 0, controls.block[1].param[DRONE_VCO_FINE] = 100;
    design_apply(&design, place, 0, &controls);
    check("OSC_FINE: held at the lowest pitch, 0", controls.block[1].param[DRONE_VCO_PITCH] == 0 && controls.block[1].param[DRONE_VCO_FINE] == 0);
    controls.block[1].param[DRONE_VCO_PITCH] = 127, controls.block[1].param[DRONE_VCO_FINE] = 127;
    design = made(&target, 1, &fine, 1);
    target.high = 127;
    design_apply(&design, place, 0, &controls);
    check("OSC_FINE: held at the highest pitch, 127 and 127", controls.block[1].param[DRONE_VCO_PITCH] == 127 && controls.block[1].param[DRONE_VCO_FINE] == 127);
}

static void freq_knob(void)
{
    const design_link_t follower = { 0, 0, DESIGN_EVEN, 0, 100 }, own = { 1, 0, DESIGN_EVEN, 0, 100 };
    design_link_t both[2];
    design_target_t target = { AT(band_low), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 };
    design_t design = made(&target, 1, &follower, 1);
    design.freq_slot = 0, design.freq_left = 1000, design.freq_right = 5000;
    memset(place, 0, sizeof place);
    place[0] = 77;                                  /* the FREQ knob's own place is not read */
#define AFTER(freq) (memset(&controls, 0, sizeof controls), design_apply(&design, place, (freq), &controls), controls.band_low)
    check("freq_slot: FREQ at its left: the knob at 0", AFTER(1000) == 0);
    check("freq_slot: FREQ at its right: the knob at its top", AFTER(5000) == 100);
    check("freq_slot: half way", AFTER(3000) == 50);
    check("freq_slot: below its left, 0", AFTER(0) == 0);
    check("freq_slot: past its right, the top", AFTER(16000) == 100);
    check("freq_slot: continuous: 1 % of the way gives 1", AFTER(1040) == 1);
    check("freq_slot: continuous: a step of FREQ is under a step of the knob", AFTER(3001) == 50 && AFTER(3039) == 51);
    both[0] = follower, both[1] = own;
    both[1].curve = DESIGN_LATE;
    design = made(&target, 1, both, 2);
    design.freq_slot = 0, design.freq_left = 1000, design.freq_right = 5000;
    place[1] = 127;
    target.high = 255;
    check("freq_slot: another knob of the design is read as ever (its top gives 100) and the follower adds 50", AFTER(3000) == 150);
#undef AFTER
}

/* against Macro Craft's own arithmetic in doubles (macro.js: place(), together(), Math.round, held): every combination of curve and mode over every place of three knobs */
static double curve(int kind, double x)
{
    return kind == DESIGN_LATE ? x * x : kind == DESIGN_EARLY ? 1 - (1 - x) * (1 - x) : x;
}
static void against_floats(void)
{
    static const int16_t moves[] = { -97, -40, -3, 0, 1, 7, 22, 63, 120 };
    design_link_t link[3];
    design_target_t target = { AT(band_low), DESIGN_U8, 0, 0, 255, 0, 0 };
    uint32_t mode, a, b, c, n = 0, odd = 0;
    int32_t p;
    for (mode = 0; mode < 3; mode++)
        for (a = 0; a < 9; a++)
            for (b = 0; b < 9; b++)
                for (c = 0; c < 9; c++)
                    for (p = 0; p <= 127; p += 5) {
                        double pos = (double)p / 127, move[3], sum = 0, top = 0, got;
                        uint32_t k;
                        design_t design;
                        for (k = 0; k < 3; k++) {
                            link[k] = (design_link_t){ (uint8_t)k, 0, (uint8_t)((a + b + c + k) % 3), moves[k == 0 ? a : k == 1 ? b : c], moves[k == 0 ? b : k == 1 ? c : a] };
                            move[k] = link[k].left + (link[k].right - link[k].left) * curve(link[k].curve, (double)(k == 0 ? p : k == 1 ? 127 - p : (p * 3) % 128) / 127);
                            sum += move[k];
                            top = fabs(move[k]) > fabs(top) ? move[k] : top;
                        }
                        (void)pos;
                        got = mode == DESIGN_STRONGEST ? top : mode == DESIGN_AVERAGE ? sum / 3 : sum;
                        if (fabs(got - floor(got) - 0.5) < 1e-9)   /* a half in doubles may fall either way: only the plain cases are compared */
                            continue;
                        target.mode = (uint8_t)mode;
                        design = made(&target, 1, link, 3);
                        memset(&controls, 0, sizeof controls);
                        controls.band_low = 100;
                        place[0] = (uint8_t)p, place[1] = (uint8_t)(127 - p), place[2] = (uint8_t)((p * 3) % 128);
                        design_apply(&design, place, 0, &controls);
                        n++;
                        if (controls.band_low != (uint8_t)fmin(255, fmax(0, 100 + floor(got + 0.5)))) {
                            odd++;
                            if (odd < 5)
                                printf("against floats: mode %u links %u %u %u place %d: %d, wanted %.0f\n", mode, a, b, c, p, controls.band_low, fmin(255, fmax(0, 100 + floor(got + 0.5))));
                        }
                    }
    check("every curve and mode, 3 links, over the places: the same as doubles", n > 50000 && odd == 0);
}

/* a design's rest (Macro Craft's Make It the Rest): the value a target rests at when its links do not move it, as its move from the style's own (`rest`). The page plays rest + the links'
 * moves from the rest (macro.js: runner().run()), so the FM-1 adds the rest, then the moves, held once */
static void rests(void)
{
    const design_target_t alone = { AT(band_low), DESIGN_U8, DESIGN_ADD, 0, 127, 15, 0 };
    const design_target_t moved = { AT(band_low), DESIGN_U8, DESIGN_AVERAGE, 0, 127, -10, 0 };
    const design_target_t low_rest = { AT(band_low), DESIGN_U8, DESIGN_STRONGEST, 0, 127, -40, 0 };
    const design_target_t level = { AT(param[DRONE_LEVEL]), DESIGN_LEVEL, DESIGN_ADD, 0, DRONE_FADER_TOP, 20, 0 };
    const design_target_t osc = { AT(block[1].param[DRONE_VCO_PITCH]), DESIGN_OSC_FINE, DESIGN_ADD, -72, 55, 9, 0 };
    const design_link_t two[2] = { { 0, 0, DESIGN_EVEN, 4, 4 }, { 1, 0, DESIGN_EVEN, 1, 1 } };     /* moves from the rest: 4 and 1, their mean 2.5 */
    design_t design = made(&alone, 1, 0, 0);
    memset(&controls, 0, sizeof controls);
    controls.band_low = 30;
    design_apply(&design, place, 0, &controls);
    check("a rest with no link: the value is the style's own plus the rest's move (30 + 15)", controls.band_low == 45);
    design = made(&moved, 1, two, 2);
    controls.band_low = 30;
    design_apply(&design, place, 0, &controls);
    check("a rest and two links, AVERAGE: 30 - 10 + 2.5, a half up: 23", controls.band_low == 23);
    design = made(&low_rest, 1, two, 1);
    controls.band_low = 30;
    design_apply(&design, place, 0, &controls);
    check("held once, after the rest and the moves: 30 - 40 + 4 is held at 0", controls.band_low == 0);
    design = made(&level, 1, 0, 0);
    controls.param[DRONE_LEVEL] = 100;
    design_apply(&design, place, 0, &controls);
    check("LEVEL: a rest moves the GAIN (100 + 20)", controls.param[DRONE_LEVEL] == 120);
    controls.param[DRONE_LEVEL] = 0;
    design_apply(&design, place, 0, &controls);
    check("LEVEL: a GAIN that is OFF stays OFF with a rest", controls.param[DRONE_LEVEL] == 0);
    design = made(&osc, 1, 0, 0);
    controls.block[1].param[DRONE_VCO_PITCH] = 40, controls.block[1].param[DRONE_VCO_FINE] = 120;
    design_apply(&design, place, 0, &controls);
    check("an oscillator's Detune at rest +9: 40 * 128 + 120 + 9", controls.block[1].param[DRONE_VCO_PITCH] * 128 + controls.block[1].param[DRONE_VCO_FINE] == 40 * 128 + 129);
}

/* a switch knob (a knob whose links all move a value of two places): design_switch_state is the value design_apply makes of the voice, at every place of the knob, whatever the link's ends, curve or
 * rest (Kevin, 2026-12-11: "when a button has only two values, rotate left value 1, rotate right value 2, no percent"); nothing in design_apply changed for it */
static void switch_state(void)
{
    static const design_link_t go[] = { { 7, 0, DESIGN_EVEN, 0, 1 }, { 7, 0, DESIGN_EVEN, 1, 0 }, { 7, 0, DESIGN_LATE, 0, 1 }, { 7, 0, DESIGN_EARLY, 0, 1 }, { 7, 0, DESIGN_EVEN, 1, 1 } };
    design_target_t target = { AT(howl_low_last), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 };
    uint32_t n, p, same = 1;
    for (n = 0; n < sizeof go / sizeof go[0]; n++) {
        design_t design = made(&target, 1, &go[n], 1);
        for (p = 0; p < 128u; p++) {
            memset(place, 0, sizeof place);
            place[7] = (uint8_t)p;
            memset(&controls, 0, sizeof controls);
            design_apply(&design, place, 0, &controls);
            same &= controls.howl_low_last == design_switch_state(&design, 7, place, 0);
        }
    }
    check("a switch's state is the value the voice gets, at each of the 128 places, for each link's ends and curve", same);
    {   /* the rounding that decides a saved place: left 0, right 1, even: places 0 to 63 give the first value, 64 to 127 the second (63.5 of 127 is a half, and a half goes up) */
        design_t design = made(&target, 1, &go[0], 1);
        memset(place, 0, sizeof place);
        place[7] = 63;
        check("place 63 is the first value", design_switch_state(&design, 7, place, 0) == 0);
        place[7] = 64;
        check("place 64 is the second value", design_switch_state(&design, 7, place, 0) == 1);
    }
    {   /* a rest on the value moves the state with it, as design_apply moves the byte */
        design_target_t rested = { AT(howl_low_last), DESIGN_U8, DESIGN_ADD, 0, 1, 1, 0 };
        design_link_t link = { 7, 0, DESIGN_EVEN, -1, 0 };      /* from the rest 1: the move is -1 .. 0 */
        design_t design = made(&rested, 1, &link, 1);
        memset(place, 0, sizeof place);
        memset(&controls, 0, sizeof controls);
        design_apply(&design, place, 0, &controls);
        check("with a rest: the state is the byte", controls.howl_low_last == 0 && design_switch_state(&design, 7, place, 0) == 0);
        place[7] = 127;
        memset(&controls, 0, sizeof controls);
        design_apply(&design, place, 0, &controls);
        check("with a rest, at the top", controls.howl_low_last == 1 && design_switch_state(&design, 7, place, 0) == 1);
    }
    {   /* a knob on a value of more places than two is a switch too, with a step for each (Kevin, 2026-12-16: "don'T use percentage when it's discreet values for the knobs"): a
         * value of three places, a link over the three, then over two of them, down, and from a style whose own value is not the lowest (the target's `home`) */
        static const design_link_t over[] = { { 7, 0, DESIGN_EVEN, 0, 2 }, { 7, 0, DESIGN_EVEN, 2, 0 }, { 7, 0, DESIGN_EVEN, 0, 1 }, { 7, 0, DESIGN_EVEN, -1, 1 } };
        static const uint8_t stops[3] = { 0, 64, 127 };
        design_target_t three = { AT(mod_sync), DESIGN_U8, DESIGN_ADD, 0, 2, 0, 0 }, from_middle = { AT(mod_sync), DESIGN_U8, DESIGN_ADD, 0, 2, 0, 1 };
        uint32_t ok = 1, stepped = 1;
        int32_t click;
        for (n = 0; n < sizeof over / sizeof over[0]; n++) {
            design_t design = made(n == 3u ? &from_middle : &three, 1, &over[n], 1);
            for (p = 0; p < 128u; p++) {
                memset(place, 0, sizeof place);
                place[7] = (uint8_t)p;
                memset(&controls, 0, sizeof controls);
                controls.mod_sync = n == 3u ? 1 : 0;        /* the style's own value */
                design_apply(&design, place, 0, &controls);
                ok &= controls.mod_sync == design_switch_state(&design, 7, place, 0);
            }
            ok &= design_steps(&design, 7) == (n == 2u ? 1u : 2u);
        }
        check("a switch of three places: its state is the value the voice gets at each of the 128 places, up, down, over two of the three, and from a style's own value that is not the lowest", ok);
        {
            design_t design = made(&three, 1, &over[0], 1);
            for (n = 0; n < 3u; n++)
                for (p = 0; p < 128u; p++) {    /* from any place, no click puts it on the stop nearest to it; a click goes one stop, and it stays at the ends */
                    uint32_t at = p < 32u ? 0u : p < 96u ? 1u : 2u;
                    stepped &= design_stepped(&design, 7, p, 0) == stops[at] && design_stepped(&design, 7, p, 1) == stops[at < 2u ? at + 1u : 2u]
                               && design_stepped(&design, 7, p, -1) == stops[at ? at - 1u : 0u];
                }
            for (click = 2; click <= 64; click++)
                stepped &= design_stepped(&design, 7, 0, click) == 127 && design_stepped(&design, 7, 127, -click) == 0;
            for (n = 0; n < 3u; n++) {          /* and each stop gives its value */
                memset(place, 0, sizeof place);
                place[7] = stops[n];
                stepped &= design_switch_state(&design, 7, place, 0) == n;
            }
        }
        check("its knob has a stop for each value, even over the knob (0, 64, 127): a click goes one stop, the ends hold, and each stop gives its value", stepped);
        {
            design_t design = made(&target, 1, &go[0], 1);
            stepped = design_steps(&design, 7) == 1u && design_steps(&design, 6) == 1u;
            for (click = 1; click <= 64; click++)
                for (p = 0; p < 128u; p++)
                    stepped &= design_stepped(&design, 7, p, -click) == 0 && design_stepped(&design, 7, p, click) == 127;
            check("a switch of two places is as it was: a click left is place 0, a click right 127, whatever its size and wherever the knob was", stepped);
        }
    }
    {
        design_t design = made(&target, 1, &go[0], 1);
        design.switched = 1ull << 7;
        check("design_is_switch reads the mask: slot 7 yes, 6 no, no design no", design_is_switch(&design, 7) && !design_is_switch(&design, 6) && !design_is_switch(0, 7));
    }
}

/* ---- the knobs moved by their cables (app/knob.h; Kevin, 2026-12-17: "A knob is a global function to any parameters ... the lfo and the envelope") ---- */
static knob_mod_t mod[DESIGN_SLOTS][KNOB_MODS];
static int32_t now[KNOB_FROM_END];               /* the sources' outputs by a cable's `from` (knob.h's knob_cabled_q8) */
static int32_t *const lfo_now = now + KNOB_FROM_LFO, *const env_now = now + KNOB_FROM_ENV;
static uint32_t seed = 1u;
static uint32_t next(void)
{
    seed = seed * 1664525u + 1013904223u;
    return seed >> 8;
}
/* `design` at the places `place`, as design_apply and as design_apply_moved: the two controls, from the same bytes */
static drone_voice_controls_t applied, moved_by;
static void base(drone_voice_controls_t *c)    /* the controls before a design */
{
    memset(c, 0, sizeof *c);
    c->param[DRONE_LEVEL] = 90;                 /* a GAIN that is not OFF */
    c->block[2].param[0] = 70;                  /* and a few values in their middle */
    c->howl[DRONE_HOWL_FEEDBACK] = 60;
}
static void apply_at(const design_t *design, uint32_t freq)       /* design_apply alone, at `place` */
{
    base(&applied);
    design_apply(design, place, freq, &applied);
}
static void both(const design_t *design, uint32_t freq)
{
    apply_at(design, freq);
    base(&moved_by);
    design_apply_moved(design, place, mod, freq, now, &moved_by);
}
static void fine_places(void)
{
    const design_t *designs[2] = { design_of_style[0], design_of_style[1] };
    uint16_t at[DESIGN_SLOTS];
    uint32_t d, n, s, freq, same = 1;
    for (d = 0; d < 2u; d++)
        for (n = 0; n < 500u; n++) {
            for (s = 0; s < DESIGN_SLOTS; s++)
                place[s] = (uint8_t)(next() % 140u), at[s] = (uint16_t)((place[s] > 127u ? 127u : place[s]) * 256u);
            freq = next() % 17000u;
            memset(&applied, 0x21, sizeof applied);
            memset(&moved_by, 0x21, sizeof moved_by);
            design_apply(designs[d], place, freq, &applied);
            design_apply_fine(designs[d], at, freq, &moved_by);
            same &= !memcmp(&applied, &moved_by, sizeof applied);
        }
    check("Kevin's FLOOR and REED: the places in 1/256 of a step (each whole place times 256, past 127 held) give the controls of the whole places, to the bit", designs[0] && designs[1] && same);
}
static void moved_places(void)
{
    const design_t *floor = design_of_style[0];
    uint32_t s, n, same = 1, top = 1, bottom = 1, env = 1, cabled = 0;
    memset(mod, 0, sizeof mod);
    memset(now, 0, sizeof now);
    for (n = 0; n < 300u; n++) {
        for (s = 0; s < DESIGN_SLOTS; s++)
            place[s] = (uint8_t)(next() % 128u);
        lfo_now[next() % DRONE_BANK_LFOS] = (int32_t)(next() % 65535u) - 32767;
        env_now[next() % DRONE_ENVS] = (int32_t)(next() % 32769u);
        both(floor, next() % 17000u);
        same &= !memcmp(&applied, &moved_by, sizeof applied);
    }
    check("no cable: design_apply_moved is design_apply, to the bit, whatever the LFOs and the envelopes give", same);
    lfo_now[4] = 32767, env_now[9] = 32768;
    for (s = 1; s < 8u; s++) {             /* FLOOR's designed knobs but its FREQ (slot 0) */
        memset(place, 0, sizeof place);
        memset(mod, 0, sizeof mod);
        place[s] = 64;
        mod[s][1] = (knob_mod_t){ KNOB_FROM_LFO + 4u, 100 };
        both(floor, 4000u);
        place[s] = 127;
        apply_at(floor, 4000u);
        top &= !memcmp(&applied, &moved_by, sizeof applied);
        mod[s][1].amount = -100;
        place[s] = 64;
        both(floor, 4000u);
        place[s] = 0;
        apply_at(floor, 4000u);
        bottom &= !memcmp(&applied, &moved_by, sizeof applied);
        mod[s][1] = (knob_mod_t){ 0, 0 }, mod[s][2] = (knob_mod_t){ KNOB_FROM_ENV + 9u, 100 };
        place[s] = 0;
        both(floor, 4000u);
        place[s] = 127;
        apply_at(floor, 4000u);
        env &= !memcmp(&applied, &moved_by, sizeof applied);
        place[s] = 0;
        apply_at(floor, 4000u);
        cabled += memcmp(&applied, &moved_by, sizeof applied) != 0;      /* and the knob moves something */
    }
    check("an LFO at its top, amount 100, from the middle: the knob at its top, every link of it as there (FLOOR's seven knobs)", top);
    check("amount -100: the knob at 0, every link as there", bottom);
    check("an envelope at its top, amount 100, from 0: the knob at its top", env && cabled == 7u);
}
static void moved_switch(void)
{
    /* a switch of three values on a late curve: at place 100 the curve gives 1 (2 * 0.62 = 1.24), and the stop nearest to 100 is the last one, 127 (2 of 2), which gives 2 */
    static const design_link_t late = { 7, 0, DESIGN_LATE, 0, 2 };
    design_target_t target = { AT(mod_sync), DESIGN_U8, DESIGN_ADD, 0, 2, 0, 0 };
    design_t design = made(&target, 1, &late, 1);
    design.switched = 1ull << 7;
    memset(mod, 0, sizeof mod);
    memset(now, 0, sizeof now);
    memset(place, 0, sizeof place);
    place[7] = 100;
    both(&design, 0);
    check("a switch with no cable keeps its place as it is: 100 gives what it gave (1)", moved_by.mod_sync == 1 && applied.mod_sync == 1);
    place[7] = 0;
    mod[7][0] = (knob_mod_t){ KNOB_FROM_ENV, 100 };
    env_now[0] = 32768 * 100 / 127;        /* the knob moved to about 100 */
    both(&design, 0);
    check("with a cable, its moved place goes over its stops: about 100 is its last stop (2), not what the curve gives there", moved_by.mod_sync == 2);
    env_now[0] = 32768 * 20 / 127;
    both(&design, 0);
    check("about 20: its first stop (0)", moved_by.mod_sync == 0);
    env_now[0] = 32768 * 50 / 127;
    both(&design, 0);
    check("about 50: its middle stop, 64 (the curve there: 0.51, to 1)", moved_by.mod_sync == 1);
}

/* ---- the cut (Kevin's D7, 2026-12-17: "Cut it now"): the engine recomputes only the values a cabled knob reaches, and the divide loops over the quotient's bits ---- */
/* the divide as it was (before the cut): the bits one at a time, all 64 */
static int64_t div_down_before(int64_t n, uint64_t d)
{
    uint64_t rest = 0, quotient = 0, top = n < 0 ? (uint64_t)0 - (uint64_t)n : (uint64_t)n;
    int bit;
    for (bit = 63; bit >= 0; bit--) {
        rest = rest << 1 | (top >> bit & 1u);
        if (rest >= d) {
            rest -= d;
            quotient |= (uint64_t)1 << bit;
        }
    }
    return n < 0 ? -(int64_t)quotient - (rest != 0) : (int64_t)quotient;
}
static uint64_t next64(void)
{
    uint64_t high = next(), low = next();
    return high << 40 ^ low << 16 ^ next();
}
static void fast_divide(void)
{
    static const int64_t edge_n[] = { 0, 1, -1, 2, -2, 1057030144, -1057030144, 2114060288, -2114060287, INT64_MAX, -INT64_MAX, INT64_MAX - 1, -(INT64_MAX - 1),
                                      (int64_t)1 << 62, -((int64_t)1 << 62), ((int64_t)1 << 45) + 12345, -((int64_t)1 << 45) - 12345 };
    static const uint64_t edge_d[] = { 1, 2, 3, 1057030144, 2114060288, 2u * 1057030144u * 59u, (uint64_t)1 << 62, ((uint64_t)1 << 63) - 1, (uint64_t)1 << 63, UINT64_MAX };
    uint32_t i, j, same = 1, shift;
    for (i = 0; i < sizeof edge_n / sizeof edge_n[0]; i++)
        for (j = 0; j < sizeof edge_d / sizeof edge_d[0]; j++)
            same &= design_div_down(edge_n[i], edge_d[j]) == div_down_before(edge_n[i], edge_d[j]);
    check("the divide: as before at the edges (0, 1, the signs, the largest numerators and divisors)", same);
    for (i = 0, same = 1; i < 200000u; i++) {
        int64_t n = (int64_t)(next64() >> (next() % 64u));
        uint64_t d = next64() >> (shift = next() % 64u);
        n = next() % 2u ? -n : n;
        d = d ? d : 1u;
        same &= design_div_down(n, d) == div_down_before(n, d);
    }
    for (i = 0; i < 200000u; i++) {          /* as the design divides: a sum of moves over 2 * DESIGN_ONE * count */
        uint64_t d = 2u * (uint64_t)DESIGN_ONE * (1u + next() % 60u);
        int64_t n = ((int64_t)(next() % 2000000u) - 1000000) * (int64_t)(next() % 1100000000u) + (int64_t)(d / 2u);
        same &= design_div_down(n, d) == div_down_before(n, d);
    }
    check("the divide: as before, to the bit, for 400000 numerators and divisors at random, the design's own among them", same);
}
/* a design whose values share bytes: an oscillator's pitch and its fine tuning are one pair (two targets on it), the howl's PITCH writes howl_fine too, which another target moves */
static const design_target_t share_target[] = {
    { AT(block[1].param[0]), DESIGN_OSC_PITCH, DESIGN_ADD, -24, 24, 0, 0 }, { AT(band_low), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 },
    { AT(block[1].param[0]), DESIGN_OSC_FINE, DESIGN_ADD, -100, 100, 0, 0 }, { AT(howl[DRONE_HOWL_PITCH]), DESIGN_HOWL_PITCH, DESIGN_ADD, 0, DRONE_HOWL_PITCH_TOP, 0, 0 },
    { AT(howl_fine), DESIGN_U8, DESIGN_STRONGEST, 0, 127, 0, 0 }, { AT(param[DRONE_LEVEL]), DESIGN_LEVEL, DESIGN_AVERAGE, 0, 188, 0, 0 },
};
static const design_link_t share_link[] = { { 1, 0, DESIGN_LATE, -5, 7 }, { 2, 1, DESIGN_EVEN, 0, 90 }, { 3, 2, DESIGN_EARLY, -60, 50 }, { 4, 3, DESIGN_EVEN, -900, 1200 },
                                            { 5, 4, DESIGN_EVEN, 0, 100 }, { 6, 5, DESIGN_EVEN, -40, 40 }, { 1, 5, DESIGN_LATE, 10, -10 }, { 0, 1, DESIGN_EVEN, -20, 20 } };
/* the engine's way (design_apply_reached: the whole controls, the reached values again from the ones before the design) against design_apply_fine on the whole voice at the moved places */
static int reached_same(const design_t *design, uint32_t freq)
{
    static drone_voice_controls_t before, whole, cut, full;
    uint16_t at[DESIGN_SLOTS];
    uint32_t b;
    for (b = 0; b < sizeof before; b++)
        ((uint8_t *)&before)[b] = (uint8_t)(next() % 128u);
    before.param[DRONE_LEVEL] = (uint8_t)(next() % 4u ? 1u + next() % 180u : 0u);
    whole = before;
    design_apply(design, place, freq, &whole);
    cut = whole;
    design_apply_reached(design, place, (const knob_mod_t (*)[KNOB_MODS])mod, freq, now, design_reached(design, (const knob_mod_t (*)[KNOB_MODS])mod), &before, &cut);
    full = before;
    design_moved_places(design, place, (const knob_mod_t (*)[KNOB_MODS])mod, now, at);
    design_apply_fine(design, at, freq, &full);
    return !memcmp(&cut, &full, sizeof full);
}
static void random_cables(uint32_t knobs)      /* cables on `knobs` slots at random (64: on every slot), the LFOs and the envelopes at random */
{
    uint32_t s, k;
    memset(mod, 0, sizeof mod);
    for (s = 0; s < DESIGN_SLOTS; s++)
        place[s] = (uint8_t)(next() % 128u);
    for (k = 0; k < DRONE_BANK_LFOS; k++)
        lfo_now[k] = (int32_t)(next() % 65535u) - 32767, env_now[k] = (int32_t)(next() % 32769u);
    for (k = 0; k < (knobs < DESIGN_SLOTS ? knobs : DESIGN_SLOTS); k++) {
        s = knobs < DESIGN_SLOTS ? next() % 8u : k;     /* FLOOR's and REED's knobs are slots 0 .. 7 */
        mod[s][next() % KNOB_MODS] = (knob_mod_t){ (uint8_t)(KNOB_FROM_LFO + next() % 24u), (int8_t)((int32_t)(next() % 201u) - 100) };
    }
}
static void reached_values(void)
{
    static const uint32_t knobs[4] = { 1, 2, 5, DESIGN_SLOTS };
    design_t shared = made(share_target, 6, share_link, 8);
    uint32_t d, k, n, same = 1, fewer = 0;
    shared.freq_slot = 0, shared.freq_left = 0, shared.freq_right = 12000;
    for (d = 0; d < 3u; d++)
        for (k = 0; k < 4u; k++)
            for (n = 0; n < 400u; n++) {
                const design_t *design = d == 2u ? &shared : design_of_style[d];
                random_cables(knobs[k]);
                same &= reached_same(design, next() % 17000u);
                fewer += k == 0u && design_reached(design, (const knob_mod_t (*)[KNOB_MODS])mod) != ((uint64_t)1 << design->targets) - 1u;
            }
    check("the engine recomputes the values a cabled knob reaches alone: the same controls as the whole design at the moved places, to the bit (FLOOR, REED, a design whose values share bytes; one "
          "cabled knob, two, five, all)", same && fewer > 1000u);
    {   /* sharing bytes: a cable on the knob of the fine tuning alone reaches its pitch too, and one on howl_fine's knob the howl's PITCH */
        memset(mod, 0, sizeof mod);
        mod[3][0] = (knob_mod_t){ KNOB_FROM_LFO, 50 };
        n = (uint32_t)design_reached(&shared, (const knob_mod_t (*)[KNOB_MODS])mod);
        memset(mod, 0, sizeof mod);
        mod[5][2] = (knob_mod_t){ KNOB_FROM_ENV, 50 };
        k = (uint32_t)design_reached(&shared, (const knob_mod_t (*)[KNOB_MODS])mod);
        memset(mod, 0, sizeof mod);
        mod[0][0] = (knob_mod_t){ KNOB_FROM_LFO, 50 };        /* the FREQ knob: no cable there */
        check("what a cable reaches: its knob's values, and every value that shares a byte with one of them; on the FREQ knob nothing", n == (1u << 0 | 1u << 2)
              && k == (1u << 3 | 1u << 4) && design_reached(&shared, (const knob_mod_t (*)[KNOB_MODS])mod) == 0u);
    }
}

int main(void)
{
    memset(place, 0, sizeof place);
    fine_places();
    moved_places();
    moved_switch();
    fast_divide();
    reached_values();
    memset(place, 0, sizeof place);
    kinds_and_curves();
    halves();
    strongest();
    held_ranges_and_kinds();
    howl_pitch();
    fb_time();
    oscillator();
    freq_knob();
    against_floats();
    rests();
    switch_state();
    puts(failed ? "design_test: FAILED" : "design_test: ok");
    return failed;
}

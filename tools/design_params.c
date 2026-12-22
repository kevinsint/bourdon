/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* Every value that Macro Craft (Kevin's voice designer) lets a design move, for each style: its name, where it is in the voice's controls (as the text of an offsetof, so that the
 * table made from it is right on the FM-1 as well as here), its kind, its range and the value the page rests it at. Printed as JSON for tools/design_to_c.js, which builds it with
 * cc -Iapp. The style's own values come from app/design_params.h, the walk that the test page's engine uses too; the voice's own knobs (FREQ, GAIN, LOW, HIGH, FLOOR's noise and
 * wave folder, the RUNGLER's, METAL's and FORMULA's four, the loop and its compressor, GLASS's feedback cable's four) are listed here, in the order and with the names of local/macro_craft/kit.js:
 * design_diff_test.js fails when the two differ.   cc -std=c99 -Iapp tools/design_params.c -o design_params */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "design_params.h"

typedef struct {
    const char *name;
    char field[64];                     /* the controls' field, "band_low", "block[2].param[0]" */
    const char *kind;
    int32_t low, high, home;
} design_param_t;
#define MOST_PARAMS 96u
static design_param_t param[MOST_PARAMS];
static uint32_t params;

static void put(const char *name, const char *field, const char *kind, int32_t low, int32_t high, int32_t home)
{
    design_param_t *p = &param[params++];
    if (params > MOST_PARAMS) {
        fprintf(stderr, "design_params: more than %u values in a style\n", MOST_PARAMS);
        exit(1);
    }
    p->name = name, p->kind = kind, p->low = low, p->high = high, p->home = home;
    snprintf(p->field, sizeof p->field, "%s", field);
}
/* the voice's own knobs, as kit.js lists them (FREQ is no value of the controls: the converter reads it as the voice's FREQ knob) */
static void put_voice(uint32_t style)
{
    static const char *const source_name[][DRONE_SOURCE_NCTL] = { [STYLE_RUNGLER] = { "RATE", "RUNG", "LOOP", "XOR" }, [STYLE_METAL] = { "SHAPE", "RING", "DUST", "HIT" },
                                                                  [STYLE_FORMULA] = { "FORM", "A", "B", "LOOP" } };
    static const char *const noise_name[DRONE_DIS_NPARAM] = { "Noise Rate", "Noise Bits", "Noise Dust" };
    static const char *const noise_field[DRONE_DIS_NPARAM] = { "noise_own[0]", "noise_own[1]", "noise_own[2]" };
    static const char *const howl_name[DRONE_HOWL_NPARAM] = { "Loop Mix", "Loop Pitch", "Loop Feedback", "Loop Detune", "Loop Cutoff", "Loop Resonance", "Loop Fold" };
    static const char *const howl_field[DRONE_HOWL_NPARAM] = { "howl[0]", "howl[1]", "howl[2]", "howl[3]", "howl[4]", "howl[5]", "howl[6]" };
    static const char *const comp_name[DRONE_COMP_NPARAM] = { "Comp Threshold", "Comp Ratio", "Comp Release", "Comp Gain" };
    static const char *const comp_field[DRONE_COMP_NPARAM] = { "howl_comp[0]", "howl_comp[1]", "howl_comp[2]", "howl_comp[3]" };
    uint32_t n;
    _Static_assert(DRONE_HOWL_PITCH == 1 && DRONE_NOISE_RATE == 0 && DRONE_NOISE_BITS == 1 && DRONE_NOISE_DUST == 2, "the names above are in the engine's order");
    put("FREQ", "", "FREQ", 0, PLAY_FREQ_TOP, play_freq_at_start[0]);
    put("GAIN", "param[DRONE_LEVEL]", "LEVEL", 0, DRONE_FADER_TOP, DRONE_FADER_UNITY);
    put("LOW", "band_low", "U8", 0, play_knob_spec[PLAY_HP].top, play_knob_spec[PLAY_HP].start);
    put("HIGH", "band_high_less", "U8_LESS", 0, play_knob_spec[PLAY_LP].top, play_knob_spec[PLAY_LP].start);       /* the byte is 127 less the knob */
    if (style == STYLE_FLOOR)
        put("Noise to Sound", "noise", "U8", 0, drone_dis_send_spec.top, drone_dis_send_spec.start);
    if (style == STYLE_REED)                    /* a REED's noise goes to its second oscillator's frequency alone, and has its sample rate alone */
        put("Noise to VCO 2 Freq", "noise_to", "U8", 0, drone_dis_send_spec.top, drone_dis_send_spec.start);
    if (style == STYLE_FLOOR || style == STYLE_REED)
        put(noise_name[DRONE_NOISE_RATE], noise_field[DRONE_NOISE_RATE], "U8", 0, (int32_t)style_noise_rate_top(style), (int32_t)style_noise_rate_top(style));
    for (n = DRONE_NOISE_BITS; n < DRONE_DIS_NPARAM && style == STYLE_FLOOR; n++)
        put(noise_name[n], noise_field[n], "U8", 0, drone_dis_spec[DRONE_DIS_NOISE][n].top, drone_dis_spec[DRONE_DIS_NOISE][n].start);
    if (style == STYLE_FLOOR)
        put("Fold", "fold", "U8", 0, drone_dis_send_spec.top, drone_dis_send_spec.start);
    if (style == STYLE_REED)                    /* its PD RESO wave read forward or backward: a switch */
        put("VCO 1 Direction", "pd_back", "U8", 0, 1, 0);
    if (style == STYLE_REED)                    /* and its second oscillator synced to the first: none, on a ratio, or hard */
        put("VCO 2 Sync", "mod_sync", "U8", 0, DRONE_SYNC_HARD, 0);
    for (n = 0; n < DRONE_SOURCE_NCTL && source_name[style][n]; n++) {
        char field[32];
        snprintf(field, sizeof field, "source[%u]", n);
        put(source_name[style][n], field, "U8", 0, play_knob_spec[PLAY_SOURCE1 + n].top, play_knob_spec[PLAY_SOURCE1 + n].start);
    }
    if (!style_has_howl(style))                 /* a REED: no loop, so no compressor of one */
        return;
    for (n = 0; n < DRONE_HOWL_NPARAM; n++)
        if (n == DRONE_HOWL_PITCH)
            put(howl_name[n], howl_field[n], "HOWL_PITCH", 0, DRONE_HOWL_PITCH_TOP, drone_howl_spec[n].start * 128);
        else
            put(howl_name[n], howl_field[n], "U8", 0, drone_howl_spec[n].top, drone_howl_spec[n].start);
    put("Loop LFO Speed", "howl_lfo[0]", "U8", 0, drone_howl_lfo_spec[DRONE_HOWL_LFO_SPEED].top, drone_howl_lfo_spec[DRONE_HOWL_LFO_SPEED].start);
    put("Loop LFO Amount", "howl_lfo[1]", "U8", 0, drone_howl_lfo_spec[DRONE_HOWL_LFO_AMOUNT].top, drone_howl_lfo_spec[DRONE_HOWL_LFO_AMOUNT].start);
    put("Loop Polarity", "howl_invert", "U8", 0, 1, 0);
    put("Loop Order", "howl_low_last", "U8", 0, 1, 0);
    for (n = 0; n < DRONE_COMP_NPARAM; n++)
        put(comp_name[n], comp_field[n], "U8", 0, drone_comp_spec[n].top, drone_comp_spec[n].start);
}

/* where a byte of the style's patch is, as a field of the controls: the blocks, the LFOs, their cables, the feedback and a modulator's depths are all the walk reaches */
static void field_of(const drone_voice_controls_t *patch, const uint8_t *at, char *text, size_t room)
{
    size_t o = (size_t)(at - (const uint8_t *)patch), block = offsetof(drone_voice_controls_t, block), lfo = offsetof(drone_voice_controls_t, lfo);
    size_t cable = offsetof(drone_voice_controls_t, lfo_amount), fb = offsetof(drone_voice_controls_t, fb), source = offsetof(drone_voice_controls_t, source);
    if (o >= block && o < block + sizeof patch->block) {
        size_t s = (o - block) / sizeof patch->block[0], r = (o - block) % sizeof patch->block[0];
        if (r == offsetof(drone_block_controls_t, kind))
            snprintf(text, room, "block[%zu].kind", s);
        else if (r >= offsetof(drone_block_controls_t, param) && r < offsetof(drone_block_controls_t, param) + DRONE_BLOCK_NPARAM)
            snprintf(text, room, "block[%zu].param[%zu]", s, r - offsetof(drone_block_controls_t, param));
        else if (r >= offsetof(drone_block_controls_t, amount) && r < offsetof(drone_block_controls_t, amount) + sizeof patch->block[0].amount)
            snprintf(text, room, "block[%zu].amount[%zu][%zu]", s, (r - offsetof(drone_block_controls_t, amount)) / DRONE_LFOS, (r - offsetof(drone_block_controls_t, amount)) % DRONE_LFOS);
        else
            goto unknown;
    } else if (o >= lfo && o < lfo + sizeof patch->lfo)
        snprintf(text, room, "lfo[%zu][%zu]", (o - lfo) / DRONE_LFO_NPARAM, (o - lfo) % DRONE_LFO_NPARAM);
    else if (o >= cable && o < cable + sizeof patch->lfo_amount)
        snprintf(text, room, "lfo_amount[%zu][%zu][%zu]", (o - cable) / (DRONE_LFO_NCABLED * DRONE_LFOS), (o - cable) / DRONE_LFOS % DRONE_LFO_NCABLED, (o - cable) % DRONE_LFOS);
    else if (o >= fb && o < fb + sizeof patch->fb)
        snprintf(text, room, "fb[%zu]", o - fb);
    else if (o >= source && o < source + sizeof patch->source)     /* a PD wave's modulator's depths (REED's) */
        snprintf(text, room, "source[%zu]", o - source);
    else
        goto unknown;
    return;
unknown:
    fprintf(stderr, "design_params: a value of the style's walk is not in a field that this knows (offset %zu)\n", o);
    exit(1);
}
static const drone_voice_controls_t *walking;
static uint32_t walking_style;
/* GLASS's feedback cable (Kevin, 2026-12-21): its TIME, FILTER, CUTOFF, RESONANCE and POLARITY are the voice's own (style.h's style_fb_knobs), in the place of the style's own Feedback Time, as kit.js
 * lists them: TIME 1/16 frame in two bytes (fb[DRONE_FB_TIME] and fb_fine), FILTER 0 OFF .. 4 WASP, the others as they are */
static void put_fb_knobs(void)
{
    put("Feedback Time", "fb[3]", "FB_TIME", 0, DRONE_FB_TIME_TOP, PLAY_FB_TIME_START);
    put("Feedback Filter", "fb_filter", "U8", 0, drone_fb_knob_spec[DRONE_FB_KNOB_FILTER].top, drone_fb_knob_spec[DRONE_FB_KNOB_FILTER].start);
    put("Feedback Cutoff", "fb_cutoff", "U8", 0, drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].top, drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].start);
    put("Feedback Resonance", "fb_resonance", "U8", 0, drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE].top, drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE].start);
    put("Feedback Polarity", "fb_invert", "U8", 0, drone_fb_knob_spec[DRONE_FB_KNOB_POLARITY].top, drone_fb_knob_spec[DRONE_FB_KNOB_POLARITY].start);
}
_Static_assert(DRONE_FB_TIME == 3, "fb[3] is the cable's TIME");
static void visit(void *who, const char *group, const char *a, const char *b, uint8_t *place, int is_signed, int32_t low, int32_t high, int show, int32_t from)
{
    char name[80], field[64];
    const char *kind = is_signed ? "S8" : show == SHOW_SEMITONES ? "OSC_PITCH" : show == SHOW_CENTS || show == SHOW_FREE_PITCH ? "OSC_FINE" : "U8";
    uint8_t *at = place;
    static char names[MOST_PARAMS][80];
    (void)who, (void)from;
    if (!strcmp(group, "Knob Range"))           /* the style's routes: no value of the controls (the page does not offer them either) */
        return;
    snprintf(name, sizeof name, "%s%s", a, b);
    if (style_has_fb_knobs(walking_style) && !strcmp(name, "Feedback Time")) {
        put_fb_knobs();
        return;
    }
    if (show == SHOW_CENTS)                     /* a Detune is the fine byte; its pair is moved from the pitch byte before it */
        at = place - 1;
    field_of(walking, at, field, sizeof field);
    snprintf(names[params], sizeof names[params], "%s", name);
    put(names[params], field, kind, low, high, show == SHOW_FREE_PITCH ? place[0] * 128 + place[1] : is_signed ? (int8_t)*place : *place);
}

int main(void)
{
    uint32_t style;
    printf("{\"freq_top\":%u,\"styles\":{", (unsigned)PLAY_FREQ_TOP);
    for (style = 0; style < STYLE_NSTYLE; style++) {
        static style_t copy;
        uint32_t n;
        if (style == STYLE_BOW)                 /* Macro Craft has no BOW */
            continue;
        params = 0;
        copy = style_list[style];
        walking = &copy.patch, walking_style = style;
        put_voice(style);
        design_walk(&copy, visit, 0);
        printf("%s\"%u\":[", style == STYLE_FLOOR ? "" : ",", style);
        for (n = 0; n < params; n++)
            printf("%s{\"name\":\"%s\",\"field\":\"%s\",\"kind\":\"%s\",\"low\":%d,\"high\":%d,\"home\":%d}", n ? "," : "", param[n].name, param[n].field, param[n].kind,
                   (int)param[n].low, (int)param[n].high, (int)param[n].home);
        printf("]");
    }
    printf("}}\n");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The styles: each one is a patch the engine plays; the frequency is free; the knobs move the patch and keep every
 * value in its range. */
#include <stdio.h>
#include <string.h>
#include "style.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

static play_voice_t plain(uint32_t style)
{
    play_voice_t play = { .freq = 42u * 128u };
    uint32_t k;
    for (k = 0; k < PLAY_NKNOB; k++)
        play.knob[k] = play_knob_spec[k].start;
    play.knob[PLAY_STYLE] = (uint8_t)style;
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        play.howl[k] = drone_howl_spec[k].start;
    return play;
}

static int in_range(const drone_voice_controls_t *patch)     /* every value the engine reads is one it knows */
{
    uint32_t s, p, l, ok = 1;
    for (s = 0; s < DRONE_SLOTS; s++) {
        uint32_t type = patch->block[s].type;
        ok &= type < DRONE_NBLOCK && patch->block[s].kind <= drone_block_kind_spec[type].top;
        for (p = 0; p < DRONE_BLOCK_NPARAM && type < DRONE_NBLOCK; p++)
            ok &= patch->block[s].param[p] <= drone_block_spec[type][p].top;
    }
    for (l = 0; l < DRONE_LFOS; l++)
        for (p = 0; p < DRONE_LFO_NPARAM; p++)
            ok &= patch->lfo[l][p] <= drone_lfo_spec[p].top;
    for (p = 0; p < DRONE_FB_NPARAM; p++)
        ok &= patch->fb[p] <= drone_fb_spec[p].top;
    for (p = 0; p < DRONE_NPARAM; p++)
        ok &= patch->param[p] <= drone_param_spec[p].top;
    return ok && patch->send <= drone_send_spec.top && patch->loop_source <= DRONE_VOICES;
}

static drone_t engine;
static drone_controls_t controls;
static int32_t out[2u * DRONE_BLOCK_FRAMES];

static uint32_t loudest(const drone_voice_controls_t *patch)    /* the engine plays it alone for half a second */
{
    uint32_t i, block, peak = 0;
    drone_controls_t fresh = { .master = DRONE_MASTER_MAX };
    controls = fresh;
    for (i = 0; i < DRONE_REVERB_NPARAM; i++)
        controls.reverb[i] = drone_reverb_spec[i].start;
    for (i = 0; i < DRONE_DELAY_NPARAM; i++)
        controls.delay[i] = drone_delay_spec[i].start;
    for (i = 0; i < DRONE_COMP_NPARAM; i++)
        controls.comp[i] = drone_comp_spec[i].start;
    controls.voice[DRONE_STRING_VOICE] = *patch;
    controls.voice[DRONE_STRING_VOICE].on = 1;
    controls.voice[DRONE_STRING_VOICE].param[DRONE_LEVEL] = 32;  /* the mixer's, at its start */
    drone_init(&engine);
    for (block = 0; block < 86u; block++) {
        drone_render(&engine, &controls, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++) {
            uint32_t size = (uint32_t)(out[i] < 0 ? -out[i] : out[i]);
            peak = size > peak ? size : peak;
        }
    }
    return peak;
}

int main(void)
{
    uint32_t style, k, s;
    drone_voice_controls_t patch, other;
    play_voice_t play;

    check("ten styles, each with a name the screen has room for", STYLE_NSTYLE == 10);
    for (style = 0; style < STYLE_NSTYLE; style++) {
        uint32_t letters = 0, fx = 0;
        while (style_list[style].name[letters])
            letters++;
        play = plain(style);
        style_patch(&play, &patch);
        check("a style's name: one to five letters", letters >= 1 && letters <= 5);
        check("a style starts with an oscillator", patch.block[0].type == DRONE_BLOCK_VCO);
        check("the patch is off: the voice's key turns it on", !patch.on);
        check("with the knobs at their start, every value is in its range", in_range(&patch));
        for (s = 0; s < DRONE_SLOTS; s++)
            fx |= patch.block[s].type == DRONE_BLOCK_FX;
        check("no style has an FX block: the voice's own reverb is gone, and the sound goes through such a block", !fx);
        check("the engine plays it on OP5, the voice that has a string: there is sound", loudest(&patch) > 1000u);
        if (style == STYLE_BOW) {               /* a bowed string and a level, nothing else; its knobs are the string's values */
            uint32_t vco = 0, vcf = 0, vca = 0, cabled = 0, l, p;
            for (s = 0; s < DRONE_SLOTS; s++) {
                vco += patch.block[s].type == DRONE_BLOCK_VCO;
                vcf += patch.block[s].type == DRONE_BLOCK_VCF;
                vca += patch.block[s].type == DRONE_BLOCK_VCA;
                for (p = 0; p < DRONE_BLOCK_NPARAM; p++)
                    for (l = 0; l < DRONE_LFOS; l++)
                        cabled |= (uint32_t)(patch.block[s].amount[p][l] != 0);
            }
            for (l = 0; l < DRONE_LFOS; l++)
                cabled |= (uint32_t)(patch.lfo[l][DRONE_LFO_DEPTH] != 0 || patch.fb_amount[l] != 0);
            check("BOW starts with the string, then a level: no filter, no FX, no feedback, no LFO", patch.block[0].kind == DRONE_STRING && vco == 1 && vca == 1
                  && !vcf && !fx && patch.fb[DRONE_FB_LEVEL] == 0 && !cabled && patch.block[0].type == DRONE_BLOCK_VCO);
            check("its seven values are at the engine's start: PRESS, SPEED, POINT in the middle, BOUNCE 51 (40 %), RING 78, BRIGHT 79, STRUCTURE 64", patch.string[DRONE_STRING_PRESS] == 64
                  && patch.string[DRONE_STRING_SPEED] == 64 && patch.string[DRONE_STRING_POINT] == 64 && patch.string[DRONE_STRING_RING] == 78
                  && patch.string[DRONE_STRING_BRIGHT] == 79 && patch.string[DRONE_STRING_BOUNCE] == 51 && play_knob_spec[PLAY_BOUNCE].start == 51
                  && patch.string[DRONE_STRING_STRUCTURE] == 64 && play_knob_spec[PLAY_STRUCTURE].start == 64 && play_knob_spec[PLAY_STRUCTURE].top == 127);
            play.knob[PLAY_TONE] = 10, play.knob[PLAY_SPEED] = 30, play.knob[PLAY_GRIT] = 20, play.knob[PLAY_RING] = 40, play.knob[PLAY_BRIGHT] = 50, play.knob[PLAY_BOUNCE] = 60, play.knob[PLAY_STRUCTURE] = 70;
            play.knob[PLAY_TUNE] = 5, play.knob[PLAY_SYMPA] = 90;
            style_patch(&play, &patch);
            check("TONE is PRESS, SPEED is the bow's SPEED, GRIT is POINT, then BOUNCE, RING, BRIGHT and STRUCTURE: each knob's value as it is",
                  patch.string[DRONE_STRING_BOUNCE] == 60 && patch.string[DRONE_STRING_PRESS] == 10 && patch.string[DRONE_STRING_SPEED] == 30 && patch.string[DRONE_STRING_POINT] == 20
                  && patch.string[DRONE_STRING_RING] == 40 && patch.string[DRONE_STRING_BRIGHT] == 50 && patch.string[DRONE_STRING_STRUCTURE] == 70);
            check("and TUNE as it is; SYMPA left the page: the sympathetic strings are off for the engine (SYMPA 0) whatever the knob holds", patch.string[DRONE_STRING_TUNE] == 5
                  && patch.string[DRONE_STRING_SYMPA] == 0 && play_knob_spec[PLAY_SYMPA].start == 0 && play_knob_spec[PLAY_TUNE].start == 64
                  && play_knob_spec[PLAY_TUNE].top == 127 && DRONE_STRING_TUNE != DRONE_STRING_SYMPA);
            check("and the SPEED moves no LFO's speed: there is none", patch.lfo[0][DRONE_LFO_DEPTH] == 0);
        }

        for (k = 0; k < PLAY_NKNOB; k++) {      /* each knob at its two ends, and all of them together */
            play = plain(style);
            play.knob[k] = 0;
            style_patch(&play, &patch);
            check("a knob at 0: every value in its range", in_range(&patch));
            play.knob[k] = play_knob_spec[k].top;
            style_patch(&play, &patch);
            check("a knob at its top: every value in its range", in_range(&patch));
        }
        for (k = 0; k < PLAY_NKNOB; k++)
            play.knob[k] = play_knob_spec[k].top;
        play.freq = PLAY_FREQ_TOP;
        style_patch(&play, &patch);
        check("all the knobs and the frequency at the top: in range", in_range(&patch));
        for (k = 0; k < PLAY_NKNOB; k++)
            play.knob[k] = 0;
        play.freq = 0;
        style_patch(&play, &patch);
        check("all at 0: in range", in_range(&patch));

        play = plain(style);                    /* TONE is brighter on every style but BOW (there it is PRESS, and there is no filter): its first filter opens */
        style_patch(&play, &patch);
        play.knob[PLAY_TONE] = 127;
        style_patch(&play, &other);
        for (s = 0; s < DRONE_SLOTS && patch.block[s].type != DRONE_BLOCK_VCF; s++)
            ;
        check("a style has a filter, and TONE opens it; BOW has none, and FLOOR has no TONE", style == STYLE_BOW ? s == DRONE_SLOTS
              : style_macros(style) ? s < DRONE_SLOTS && other.block[s].param[DRONE_VCF_CUTOFF] == patch.block[s].param[DRONE_VCF_CUTOFF] && !memcmp(other.macro, patch.macro, sizeof patch.macro)
              : s < DRONE_SLOTS && other.block[s].param[DRONE_VCF_CUTOFF] > patch.block[s].param[DRONE_VCF_CUTOFF]);
    }

    /* the frequency is free: 1/128 of a semitone, the first oscillator's pitch and fine tuning together */
    play = plain(STYLE_FLOOR);
    play.freq = 42u * 128u;
    style_patch(&play, &patch);
    check("frequency 42 * 128: the first oscillator at pitch 42, in tune",
          patch.block[0].param[DRONE_VCO_PITCH] == 42 && patch.block[0].param[DRONE_VCO_FINE] == 64);
    play.freq = 42u * 128u + 1u;
    style_patch(&play, &other);
    check("one step more: 1/128 of a semitone up, not a note",
          other.block[0].param[DRONE_VCO_PITCH] == 42 && other.block[0].param[DRONE_VCO_FINE] == 65);
    play.freq = 42u * 128u + 100u;
    style_patch(&play, &other);
    check("the fine tuning goes on into the next pitch", other.block[0].param[DRONE_VCO_PITCH] == 43 && other.block[0].param[DRONE_VCO_FINE] == 36);
    check("FLOOR has a second oscillator a little above the first", patch.block[1].type == DRONE_BLOCK_VCO
          && patch.block[1].param[DRONE_VCO_PITCH] * 128 + patch.block[1].param[DRONE_VCO_FINE]
             > patch.block[0].param[DRONE_VCO_PITCH] * 128 + patch.block[0].param[DRONE_VCO_FINE]);
    check("and it stays that far above at another frequency",
          other.block[1].param[DRONE_VCO_PITCH] * 128 + other.block[1].param[DRONE_VCO_FINE]
          - (other.block[0].param[DRONE_VCO_PITCH] * 128 + other.block[0].param[DRONE_VCO_FINE])
          == patch.block[1].param[DRONE_VCO_PITCH] * 128 + patch.block[1].param[DRONE_VCO_FINE]
             - (patch.block[0].param[DRONE_VCO_PITCH] * 128 + patch.block[0].param[DRONE_VCO_FINE]));
    check("the frequency in tenths of a hertz: pitch 42 is 92.5 Hz, pitch 69 is 440 Hz",
          style_freq_hz10(42u * 128u) == 925 && style_freq_hz10(69u * 128u) == 4400);
    check("half a semitone above 440 Hz: about 453 Hz, as the engine goes between two pitches",
          style_freq_hz10(69u * 128u + 64u) >= 4528 && style_freq_hz10(69u * 128u + 64u) <= 4532);

    play = plain(STYLE_REED);
    style_patch(&play, &patch);
    check("a style leaves the voice's level, pan and sends to the mixer", patch.param[DRONE_LEVEL] == 0 && patch.send == 0
          && patch.send_reverb == 0 && patch.pan == 0 && !patch.post && PLAY_NKNOB == 24);
    check("a voice starts with its own loop (SOURCE SELF), and the engine has it so", play.bow_source == DRONE_LOOP_SELF && patch.loop_source == DRONE_LOOP_SELF);
    play = plain(STYLE_BOW);
    play.bow_source = 3;
    style_patch(&play, &patch);
    check("a BOW's SOURCE goes to the engine as its loop's source: OP3", patch.loop_source == 3);
    play.bow_source = DRONE_VOICES;
    style_patch(&play, &patch);
    check("the last voice, OP5, goes as it is", patch.loop_source == DRONE_VOICES);
    play.bow_source = DRONE_VOICES + 1u;
    style_patch(&play, &patch);
    check("a source past the last voice (a flash that is not ours): SELF", patch.loop_source == DRONE_LOOP_SELF);
    play = plain(STYLE_FLOOR);
    play.bow_source = 3;
    style_patch(&play, &patch);
    check("a voice of another style has no loop: its SOURCE stays saved but the engine gets SELF, so that no voice is kept running for it", patch.loop_source == DRONE_LOOP_SELF);
    play = plain(STYLE_REED);
    style_patch(&play, &patch);
    check("the band at power-on: HP 0, POSITION in the middle, LP at the top; the engine has it open",
          play_knob_spec[PLAY_HP].start == 0 && play_knob_spec[PLAY_POS].start == PLAY_KNOB_MIDDLE
          && play_knob_spec[PLAY_LP].start == 127 && patch.band_low == 0 && patch.band_shift == 0 && patch.band_high_less == 0);
    play.knob[PLAY_HP] = 40;
    play.knob[PLAY_POS] = 20;
    play.knob[PLAY_LP] = 100;
    style_patch(&play, &patch);
    check("the band's four knobs go to the engine: POSITION as a move from the middle, LP as what is below the top",
          patch.band_low == 40 && patch.band_shift == -44 && patch.band_high_less == 27);
    play.knob[PLAY_HP] = 0;
    play.knob[PLAY_POS] = PLAY_KNOB_MIDDLE;
    play.knob[PLAY_LP] = 127;

    /* STYLE is a knob: the patch is that style's. The style's LFOs go as deep as the style has them; SPEED: their speed */
    check("STYLE is a choice: a style a click, all the styles, FLOOR at power-on", play_knob_spec[PLAY_STYLE].top == STYLE_NSTYLE - 1
          && play_knob_spec[PLAY_STYLE].per_click == 1 && play_knob_spec[PLAY_STYLE].start == STYLE_FLOOR);
    play = plain(STYLE_REED);
    style_patch(&play, &other);
    check("the STYLE knob on REED: the patch is REED's, a square into the MS-20", style_now(&play) == STYLE_REED
          && other.block[0].kind == DRONE_SQUARE && other.block[1].type == DRONE_BLOCK_VCF && other.block[1].kind == DRONE_MS20);
    play = plain(STYLE_FLOOR);
    style_patch(&play, &patch);
    check("the style's LFOs go as deep as the style has them", patch.lfo[0][DRONE_LFO_DEPTH] == style_list[STYLE_FLOOR].patch.lfo[0][DRONE_LFO_DEPTH]
          && patch.lfo[1][DRONE_LFO_DEPTH] == style_list[STYLE_FLOOR].patch.lfo[1][DRONE_LFO_DEPTH] && patch.lfo[0][DRONE_LFO_DEPTH] > 0);
    {   /* the bank's LFOs move the STYLE: at 100, an LFO at its top goes the whole list; to the nearest style */
        int16_t lfo_out[DRONE_BANK_LFOS] = { 0 };
        play = plain(STYLE_REED);
        lfo_out[4] = 32767;
        check("no amount: the bank does not push the style", style_pushed(&play, lfo_out) == 0);
        play.bank_amount[PLAY_BANKED_STYLE][4] = 100;
        check("an amount of 100 and the LFO at its top: the whole list up, nine stops with no BOW, so eight", style_pushed(&play, lfo_out) == STYLE_NSTOPS - 1);
        lfo_out[4] = -32767;
        check("at its bottom: the whole list down", style_pushed(&play, lfo_out) == -(STYLE_NSTOPS - 1));
        lfo_out[4] = 32767 / (STYLE_NSTOPS - 1) + 10;
        check("one part of the list up: one style", style_pushed(&play, lfo_out) == 1);
        lfo_out[4] = 32767 / (2 * (STYLE_NSTOPS - 1)) - 300;
        check("less than half a style: none", style_pushed(&play, lfo_out) == 0);
        lfo_out[4] = 32767 / (2 * (STYLE_NSTOPS - 1)) + 300;
        check("more than half a style: to the nearest, one", style_pushed(&play, lfo_out) == 1);
        play.bank_amount[PLAY_BANKED_STYLE][4] = -40;
        lfo_out[4] = 32767;
        check("an amount below 0: the LFO upside down, -40 is three styles down (-3.2 of the eight places, to the nearest)", style_pushed(&play, lfo_out) == -3);
        play.bank_amount[PLAY_BANKED_STYLE][4] = 100;
        play.bank_amount[PLAY_BANKED_STYLE][9] = 100;
        lfo_out[4] = 32767 / (STYLE_NSTOPS - 1) + 10;
        lfo_out[9] = 2 * 32767 / (STYLE_NSTOPS - 1) + 10;
        check("two LFOs add up: one style and two styles are three", style_pushed(&play, lfo_out) == 3);
        play.style_push = 2;
        style_patch(&play, &other);
        check("REED pushed two styles up is GROWL: the patch is GROWL's, the knob stays on REED", style_now(&play) == STYLE_GROWL
              && other.block[1].kind == DRONE_POLIVOKS && play.knob[PLAY_STYLE] == STYLE_REED);
        play.style_push = STYLE_NSTOPS - 1;
        check("a push past the last style stops at it", style_now(&play) == STYLE_NSTYLE - 1);
        play.style_push = -(int8_t)(STYLE_NSTOPS - 1);
        check("and below the first style, at the first", style_now(&play) == STYLE_FLOOR);
        play = plain(STYLE_PULSE);
        play.style_push = 1;
        check("PULSE pushed one up is RUNG: BOW is skipped", style_now(&play) == STYLE_RUNGLER);
        play = plain(STYLE_RUNGLER);
        play.style_push = -1;
        check("RUNG pushed one down is PULSE", style_now(&play) == STYLE_PULSE);
    }
    {   /* the rule: a voice whose STYLE knob is BOW is a BOW (OP5), whatever pushes it; any other is never BOW, by the knob or by the push */
        static const uint8_t stops[STYLE_NSTOPS] = { STYLE_FLOOR, STYLE_REED, STYLE_GLASS, STYLE_GROWL, STYLE_TIDE, STYLE_PULSE, STYLE_RUNGLER, STYLE_METAL, STYLE_FORMULA };
        uint32_t knob, ok = 1, bow_stays = 1, in_order = 1;
        int32_t push;
        for (knob = 0; knob < 256u; knob++)
            for (push = -127; push <= 127; push++) {
                uint32_t now;
                play = plain(knob);
                play.style_push = (int8_t)push;
                now = style_now(&play);
                if (knob == STYLE_BOW)
                    bow_stays &= now == STYLE_BOW;
                else
                    ok &= now != STYLE_BOW && now < STYLE_NSTYLE;
            }
        check("a STYLE knob on BOW is a BOW with any push; any other knob value, any push, never gives BOW", bow_stays && ok);
        for (knob = 0; knob < STYLE_NSTOPS; knob++) {
            play = plain(stops[0]);
            play.style_push = (int8_t)knob;
            in_order &= style_now(&play) == stops[knob];
            play = plain(stops[STYLE_NSTOPS - 1u]);
            play.style_push = -(int8_t)knob;
            in_order &= style_now(&play) == stops[STYLE_NSTOPS - 1u - knob];
        }
        check("nine stops in order, FLOOR REED GLASS GROWL TIDE PULSE RUNG METAL FORM, from each end", in_order && STYLE_NSTOPS == STYLE_NSTYLE - 1);
        play = plain(STYLE_BOW);
        play.bank_amount[PLAY_BANKED_STYLE][2] = 100;
        {
            int16_t lfo_out[DRONE_BANK_LFOS] = { 0 };
            lfo_out[2] = 32767;
            play.style_push = (int8_t)style_pushed(&play, lfo_out);
            check("a BOW (OP5) with an amount of 100 on STYLE still is a BOW", style_now(&play) == STYLE_BOW);
        }
        for (knob = 0, ok = 1; knob < DRONE_VOICES; knob++) {
            uint32_t style;
            for (style = 0; style < STYLE_NSTYLE; style++)
                ok &= style_allowed(knob, style) == (knob == DRONE_STRING_VOICE ? style == STYLE_BOW : style != STYLE_BOW);
            ok &= !style_allowed(knob, STYLE_NSTYLE) && !style_allowed(knob, 200u);
        }
        check("OP5 may have BOW only; OP1 to OP4 any style but BOW; no style past the list", ok && DRONE_STRING_VOICE == DRONE_VOICES - 1u);
    }
    play = plain(STYLE_TIDE);
    style_patch(&play, &patch);
    play.knob[PLAY_SPEED] = 127;
    style_patch(&play, &other);
    check("SPEED at the top: the LFOs are faster, their wave the same", other.lfo[0][DRONE_LFO_SPEED] > patch.lfo[0][DRONE_LFO_SPEED]
          && other.lfo[0][DRONE_LFO_WAVE] == patch.lfo[0][DRONE_LFO_WAVE]);

    /* ---- FLOOR's macros: FREQ, MOV and GRIT ---- */
    {
        static const int32_t no_bank[DRONE_BANK_LFOS];
        int32_t bank_up[DRONE_BANK_LFOS] = { [3] = 32767 };
        const drone_voice_controls_t *now;
        uint32_t ok = 1, at;
        for (s = 0; s < sizeof style_floor_links / sizeof style_floor_links[0]; s++)        /* each link at each place of its knob: Macro Craft's own value, Math.round: a half goes up */
            for (at = 0; at < 128u; at++) {
                const drone_link_t *link = &style_floor_links[s];
                double place = at / 127.0, value = link->left + (link->right - link->left) * (link->curve == DRONE_LINK_LATE ? place * place : link->curve == DRONE_LINK_EARLY ? 1.0 - (1.0 - place) * (1.0 - place) : place) + 0.5;
                int32_t down = (int32_t)value - (value < (int32_t)value);
                ok &= drone_link_value(link, (int32_t)at * 256) == down;
            }
        check("every link of FLOOR, at each of its knob's 128 places: the value that the design has there", ok);
        play = plain(STYLE_FLOOR);
        play.freq = 0, play.knob[PLAY_SPEED] = play.knob[PLAY_GRIT] = 0;
        style_patch(&play, &patch);
        patch.param[DRONE_LEVEL] = DRONE_FADER_UNITY;
        now = drone_linked(&engine, &patch, no_bank);
        check("the three at 0: the design's left ends", now != &patch && now->band_low == 0 && now->block[2].param[DRONE_VCF_CUTOFF] == 88 && now->param[DRONE_LEVEL] == 119
              && now->block[1].param[DRONE_VCO_PITCH] == 0 && now->block[1].param[DRONE_VCO_FINE] == 64 && now->lfo[1][DRONE_LFO_SPEED] == 90 && now->lfo[0][DRONE_LFO_SPEED] == 40
              && now->block[3].amount[DRONE_VCA_LEVEL][0] == 1 && now->block[1].amount[DRONE_VCO_PITCH][1] == 0 && now->lfo_amount[1][DRONE_LFO_TO_SPEED][0] == 0
              && now->block[2].param[DRONE_VCF_RESONANCE] == 0 && now->fold == 0 && now->noise == 0);
        play.freq = STYLE_MACRO_FREQ_TOP, play.knob[PLAY_SPEED] = play.knob[PLAY_GRIT] = 127;
        style_patch(&play, &patch);
        patch.param[DRONE_LEVEL] = DRONE_FADER_UNITY;
        now = drone_linked(&engine, &patch, no_bank);
        check("the three at their top: its right ends", now->band_low == 39 && now->block[2].param[DRONE_VCF_CUTOFF] == 60 && now->param[DRONE_LEVEL] == 136
              && now->block[1].param[DRONE_VCO_PITCH] * 128 + now->block[1].param[DRONE_VCO_FINE] - 64 == STYLE_MACRO_FREQ_TOP + 105 - 64
              && now->lfo[1][DRONE_LFO_SPEED] == 117 && now->lfo[0][DRONE_LFO_SPEED] == 108 && now->block[3].amount[DRONE_VCA_LEVEL][0] == 15
              && now->block[1].amount[DRONE_VCO_PITCH][1] == 55 && now->lfo_amount[1][DRONE_LFO_TO_SPEED][0] == -100 && now->block[2].param[DRONE_VCF_RESONANCE] == 0    /* 14, less the loop GRIT's -20 at its 0 (D37, Macro Craft's sum) */
              && now->fold == 77 && now->noise == 65 && now->noise_own[DRONE_NOISE_BITS] == 4 && now->noise_own[DRONE_NOISE_DUST] == 87 && now->noise_own[DRONE_NOISE_RATE] == 55);
        check("the first oscillator is at the voice's FREQ, and the engine's copy is not the voice's controls", now->block[0].param[DRONE_VCO_PITCH] * 128 + now->block[0].param[DRONE_VCO_FINE] - 64 == STYLE_MACRO_FREQ_TOP
              && patch.fold == 0 && patch.param[DRONE_LEVEL] == DRONE_FADER_UNITY);
        play.freq = PLAY_FREQ_TOP;
        play.knob[PLAY_HP] = 120;
        style_patch(&play, &patch);
        patch.param[DRONE_LEVEL] = DRONE_FADER_TOP;
        now = drone_linked(&engine, &patch, no_bank);
        check("above 440 Hz FREQ's links stay at their end; HP and the GAIN stop at their top", now->block[2].param[DRONE_VCF_CUTOFF] == 60 && now->band_low == 127 && now->param[DRONE_LEVEL] == DRONE_FADER_TOP);
        patch.param[DRONE_LEVEL] = 0;
        check("a GAIN that is OFF stays OFF", drone_linked(&engine, &patch, no_bank)->param[DRONE_LEVEL] == 0);
        play = plain(STYLE_FLOOR);              /* the bank on MOV and GRIT: as the knob itself, its whole range each way, to its ends */
        play.knob[PLAY_SPEED] = play.knob[PLAY_GRIT] = 0;
        play.bank_amount[PLAY_BANKED_SPEED][3] = 50, play.bank_amount[PLAY_BANKED_GRIT][3] = 100, play.bank_amount[PLAY_BANKED_TONE][3] = 100;
        style_patch(&play, &patch);
        now = drone_linked(&engine, &patch, bank_up);
        check("an LFO on MOV and on GRIT moves every value of the knob, and the LFOs' speed no second time", now->lfo[1][DRONE_LFO_SPEED] >= 103 && now->lfo[1][DRONE_LFO_SPEED] <= 104 && now->fold == 77 && now->noise == 65
              && now->bank_amount[DRONE_BANKED_LFO_SPEED][3] == 0);
        bank_up[3] = -32767;
        now = drone_linked(&engine, &patch, bank_up);
        check("and down no further than its 0", now->lfo[1][DRONE_LFO_SPEED] == 90 && now->fold == 0);
        check("a style with no macro: its controls as they are", (play = plain(STYLE_REED), style_patch(&play, &patch), drone_linked(&engine, &patch, bank_up) == &patch));
        check("MOV and GRIT start at 0 on FLOOR, SPEED and GRIT in their middle on the others", play_knob_start(STYLE_FLOOR, PLAY_SPEED) == 0 && play_knob_start(STYLE_FLOOR, PLAY_GRIT) == 0
              && play_knob_start(STYLE_FLOOR, PLAY_HP) == 0 && play_knob_start(STYLE_FLOOR, PLAY_LP) == 127 && play_knob_start(STYLE_REED, PLAY_SPEED) == PLAY_KNOB_MIDDLE);
        for (s = 0, ok = 1; s < STYLE_NSTYLE; s++)
            ok &= style_macros(s) == (style_list[s].patch.links != 0);
        check("style_macros: the styles that have links", ok);
    }

    /* ---- FLOOR's loop: FBK, PTCH, GRIT and FLD, four macros in the place of the howl's seven values (Kevin's Macro Craft design, D14, D15, D18 to D20, 2026-12-06) ---- */
    {
        static const uint16_t top[PLAY_NHOWL_MACRO] = { 127, PLAY_HOWL_PTCH_TOP, 127, 127 };
        static const uint8_t raw[DRONE_HOWL_NPARAM] = { 100, 31, 120, 60, 20, 90, 33 };
        uint32_t ok = 1, at, p, f;
        for (s = 0; s < sizeof style_floor_howl_links / sizeof style_floor_howl_links[0]; s++)     /* even, late or early: Macro Craft's own value, Math.round: a half goes up */
            for (at = 0; at < 128u; at++) {
                const drone_link_t *link = &style_floor_howl_links[s];
                double place = at / 127.0, shaped = link->curve == DRONE_LINK_LATE ? place * place : link->curve == DRONE_LINK_EARLY ? 1.0 - (1.0 - place) * (1.0 - place) : place;
                double value = link->left + (link->right - link->left) * shaped + 0.5;
                int32_t down = (int32_t)value - (value < (int32_t)value);
                ok &= drone_link_value(link, (int32_t)at * 256) == down;
            }
        check("every link of FLOOR's loop, at each of its knob's 128 places: the value that the design has there", ok);
        for (at = 0, ok = 1; at <= DRONE_MACRO_TOP; at++) {
            static const drone_link_t early = { 0, DRONE_LINK_SET, DRONE_LINK_EARLY, 0, 0, 127, 0 };
            int32_t now = drone_link_value(&early, (int32_t)at);
            ok &= now >= 0 && now <= 127 && (!at || now >= drone_link_value(&early, (int32_t)at - 1));
        }
        check("an EARLY link goes from its left to its right and never back: much at first (1 - (1 - x)^2)", ok && drone_link_value(&style_floor_howl_links[1], 64 * 256) > 64);
        check("PTCH's places: 0 .. +17 semitones in 1/128 semitone", PLAY_HOWL_PTCH_TOP == 17u * 128u);
        play = plain(STYLE_FLOOR);
        memcpy(play.howl, raw, sizeof play.howl);
        style_patch(&play, &patch);
        check("FLOOR with the four at 0: no loop (MIX 0), FEEDBACK 0, PITCH the voice's FREQ, DETUNE 92, CUTOFF 56, RESONANCE 0, FOLD 0, whatever its own howl holds",
              patch.howl[DRONE_HOWL_MIX] == 0 && patch.howl[DRONE_HOWL_FEEDBACK] == 0 && patch.howl[DRONE_HOWL_PITCH] * 128u + patch.howl_fine == 3072u
              && patch.howl[DRONE_HOWL_DETUNE] == 92 && patch.howl[DRONE_HOWL_CUTOFF] == 56 && patch.howl[DRONE_HOWL_RESONANCE] == 0 && patch.howl[DRONE_HOWL_FOLD] == 0);
        memcpy(play.howl_macro, top, sizeof play.howl_macro);
        style_patch(&play, &patch);
        check("the four at their top: MIX 127, FEEDBACK 127, PITCH +17 semitones (5248), DETUNE 78, CUTOFF 107, the loop's RESONANCE 0 (GRIT moves the voice's, D37), FOLD 127",
              patch.howl[DRONE_HOWL_MIX] == 127 && patch.howl[DRONE_HOWL_FEEDBACK] == 127 && patch.howl[DRONE_HOWL_PITCH] == 41 && patch.howl_fine == 0
              && patch.howl[DRONE_HOWL_DETUNE] == 78 && patch.howl[DRONE_HOWL_CUTOFF] == 107 && patch.howl[DRONE_HOWL_RESONANCE] == 0 && patch.howl[DRONE_HOWL_FOLD] == 127);
        check("and the voice's own howl is kept as it was, for another style", !memcmp(play.howl, raw, sizeof play.howl));
        {   /* the loop's GRIT moves the voice's own RESONANCE, as the design (Kevin, D37: "grit is influencing more that one parameters"), added to layer 1's GRIT as Macro Craft adds two links:
             * its rest, 20, plus each link's move from it: GRIT's 0 .. 14 late and the loop GRIT's 0 .. 127 early, held within 0 .. 127 */
            static const int32_t no_bank[DRONE_BANK_LFOS];
            static const uint8_t grits[][2] = { { 0, 0 }, { 0, 127 }, { 127, 127 }, { 17, 43 }, { 127, 0 }, { 64, 64 }, { 100, 20 } };
            uint32_t g;
            for (g = 0, ok = 1; g < sizeof grits / sizeof grits[0]; g++) {
                double l1 = grits[g][0] / 127.0, l2 = grits[g][1] / 127.0, want = 20.0 + (14.0 * l1 * l1 - 20.0) + (127.0 * (1.0 - (1.0 - l2) * (1.0 - l2)) - 20.0);
                const drone_voice_controls_t *heard;
                int32_t res;
                play = plain(STYLE_FLOOR);
                play.knob[PLAY_GRIT] = grits[g][0], play.howl_macro[PLAY_HOWL_GRIT] = grits[g][1];
                style_patch(&play, &patch);
                heard = drone_linked(&engine, &patch, no_bank);
                res = heard->block[2].param[DRONE_VCF_RESONANCE];
                want = want < 0 ? 0 : want > 127 ? 127 : want;
                ok &= res >= (int32_t)want - 1 && res <= (int32_t)want + 1 && heard->howl[DRONE_HOWL_RESONANCE] == 0;
                if (res < (int32_t)want - 1 || res > (int32_t)want + 1)
                    printf("    the voice's RESONANCE at GRIT %u, the loop's GRIT %u: %d, want %.1f\n", grits[g][0], grits[g][1], (int)res, want);
            }
            check("the two GRITs together: the voice's RESONANCE is Macro Craft's sum (within 1), the loop's RESONANCE 0", ok);
        }
        play.howl_macro[PLAY_HOWL_FBK] = 500, play.howl_macro[PLAY_HOWL_PTCH] = 60000;
        style_patch(&play, &patch);
        check("a place past its top is its top", patch.howl[DRONE_HOWL_MIX] == 127 && patch.howl[DRONE_HOWL_PITCH] == 41 && patch.howl_fine == 0);
        play = plain(STYLE_FLOOR);
        for (p = 0, ok = 1; p <= PLAY_HOWL_PTCH_TOP; p++) {
            play.howl_macro[PLAY_HOWL_PTCH] = (uint16_t)p;
            style_patch(&play, &patch);
            ok &= patch.howl[DRONE_HOWL_PITCH] * 128u + patch.howl_fine == 3072u + p;
        }
        check("PTCH is not quantized: each of its 2177 places is its own pitch, 1/128 semitone apart", ok);
        for (p = 0, ok = 1; p <= PLAY_HOWL_PTCH_TOP; p += 17u)
            for (f = 0; f < 128u; f++) {
                int32_t sum;
                play.howl_macro[PLAY_HOWL_PTCH] = (uint16_t)p, play.howl_macro[PLAY_HOWL_FLD] = (uint16_t)f;
                style_patch(&play, &patch);
                sum = drone_link_value(&style_floor_howl_links[3], style_howl_macro_at(&play, PLAY_HOWL_PTCH)) + drone_link_value(&style_floor_howl_links[7], (int32_t)f * 256);
                ok &= patch.howl[DRONE_HOWL_DETUNE] == (sum > 127 ? 127 : sum);
            }
        play.howl_macro[PLAY_HOWL_PTCH] = 0, play.howl_macro[PLAY_HOWL_FLD] = 127;
        style_patch(&play, &patch);
        check("DETUNE is PTCH's and FLD's together, held within 0 .. 127", ok && patch.howl[DRONE_HOWL_DETUNE] == 127);
        for (s = 0, ok = 1; s < STYLE_NSTYLE; s++) {
            if (s == STYLE_FLOOR)
                continue;
            play = plain(s);
            memcpy(play.howl, raw, sizeof play.howl);
            memcpy(play.howl_macro, top, sizeof play.howl_macro);
            style_patch(&play, &patch);
            ok &= !memcmp(patch.howl, raw, sizeof raw) && patch.howl_fine == 0;
        }
        check("on any other style the four do nothing: its howl is its own seven values", ok);
        check("the engine's macros are FREQ, MOV, GRIT and the loop's GRIT (for its link onto the voice's RESONANCE, D37); the other loop links are style_patch's", DRONE_NMACRO == 4 && DRONE_MACRO_LOOP_GRIT == 3);
    }

    /* GRIT on a style with a feedback cable: its level */
    play = plain(STYLE_GROWL);
    style_patch(&play, &patch);
    play.knob[PLAY_GRIT] = 127;
    style_patch(&play, &other);
    check("GROWL has a feedback cable, and GRIT makes it louder", patch.fb[DRONE_FB_LEVEL] > 0
          && other.fb[DRONE_FB_LEVEL] > patch.fb[DRONE_FB_LEVEL]);

    /* the bank's cables onto a played voice: FREQ, TONE, GRIT and SPEED in the engine; STYLE is not the engine's */
    play = plain(STYLE_GLASS);
    style_patch(&play, &patch);
    for (s = 0, k = 0; s < DRONE_NBANKED * DRONE_BANK_LFOS; s++)
        k |= (uint32_t)patch.bank_amount[s / DRONE_BANK_LFOS][s % DRONE_BANK_LFOS];
    check("no amount on the play page: none in the patch (it sounds as it did)", k == 0 && PLAY_NBANKED == 26);
    play.bank_amount[PLAY_BANKED_FREQ][3] = 40;
    play.bank_amount[PLAY_BANKED_TONE][5] = -30;
    play.bank_amount[PLAY_BANKED_STYLE][0] = 100;
    play.bank_amount[PLAY_BANKED_GRIT][11] = -100;
    play.bank_amount[PLAY_BANKED_GRIT][2] = 20;
    play.bank_amount[PLAY_BANKED_SPEED][4] = -70;
    play.bank_amount[PLAY_BANKED_GAIN][9] = 33;
    play.bank_amount[PLAY_BANKED_HP][2] = 11;
    play.bank_amount[PLAY_BANKED_POS][3] = -22;
    play.bank_amount[PLAY_BANKED_LP][5] = -44;
    style_patch(&play, &patch);
    check("HP, POSITION and LP: the voice's band", patch.bank_amount[DRONE_BANKED_BAND_LOW][2] == 11 && patch.bank_amount[DRONE_BANKED_BAND_SHIFT][3] == -22
          && patch.bank_amount[DRONE_BANKED_BAND_HIGH][5] == -44
          && patch.bank_amount[DRONE_BANKED_BAND_HIGH][2] == 0);
    check("GAIN and FREQ: the voice's level and its pitch", patch.bank_amount[DRONE_BANKED_LEVEL][9] == 33 && patch.bank_amount[DRONE_BANKED_LEVEL][1] == 0
          && patch.bank_amount[DRONE_BANKED_PITCH][3] == 40 && patch.bank_amount[DRONE_BANKED_PITCH][5] == 0);
    check("SPEED: the speed of the voice's own LFOs", patch.bank_amount[DRONE_BANKED_LFO_SPEED][4] == -70
          && patch.bank_amount[DRONE_BANKED_LFO_SPEED][3] == 0 && drone_banked_reach[DRONE_BANKED_LFO_SPEED] == (PLAY_SPEED_REACH * 127 + 32) / PLAY_KNOB_MIDDLE);
    for (s = 0, k = 0; s < DRONE_BANK_LFOS; s++)
        k |= (uint32_t)patch.bank_amount[DRONE_BANKED_LFO_DEPTH][s];
    check("the amount onto STYLE is no cable of the patch: the main loop moves the style", k == 0);
    for (s = 0, k = 1; s < STYLE_ROUTES; s++) {    /* GLASS: TONE to the filter, GRIT to the feedback and the resonance */
        const style_route_t *route = &style_list[STYLE_GLASS].route[s];
        const int8_t *amounts = patch.bank_amount[DRONE_BANKED_ROUTE + s];
        k &= patch.bank_route[s].block == route->block && patch.bank_route[s].param == route->param
             && patch.bank_route[s].reach == route->reach * 127 / 64;
        k &= route->knob == PLAY_TONE ? amounts[5] == -30 && amounts[11] == 0 : amounts[11] == -100 && amounts[2] == 20 && amounts[5] == 0;
    }
    check("TONE and GRIT: each route of the knob, its whole range (127 steps of the knob) each way", k && STYLE_TO_FB == DRONE_SLOTS
          && DRONE_BANK_ROUTES == STYLE_ROUTES);
    for (s = 0, k = 1; s < STYLE_ROUTES; s++) {    /* the bank never takes a value past its knob's ends */
        int32_t reach = style_list[STYLE_GLASS].route[s].reach;
        k &= patch.bank_low[DRONE_BANKED_ROUTE + s] == -reach && patch.bank_high[DRONE_BANKED_ROUTE + s] == 63 * reach / 64;
    }
    check("the knobs at their middle: the bank has each route's reach down, and up as far as the knob's top", k
          && patch.bank_low[DRONE_BANKED_LFO_SPEED] == -PLAY_SPEED_REACH && patch.bank_high[DRONE_BANKED_LFO_SPEED] == 63 * PLAY_SPEED_REACH / 64);
    play.knob[PLAY_TONE] = 127;
    play.knob[PLAY_GRIT] = 0;
    play.knob[PLAY_SPEED] = 96;
    style_patch(&play, &patch);
    for (s = 0, k = 1; s < STYLE_ROUTES; s++) {
        const style_route_t *route = &style_list[STYLE_GLASS].route[s];
        int32_t low = patch.bank_low[DRONE_BANKED_ROUTE + s], high = patch.bank_high[DRONE_BANKED_ROUTE + s];
        k &= route->knob == PLAY_TONE ? high == 0 && low == -route->reach - 63 * route->reach / 64
                                      : low == 0 && high == route->reach + 63 * route->reach / 64;
    }
    check("a knob at its top: no room up, its whole travel down; a knob at 0: no room down, its whole travel up; the SPEED at three quarters", k
          && patch.bank_low[DRONE_BANKED_LFO_SPEED] == -PLAY_SPEED_REACH - 12 && patch.bank_high[DRONE_BANKED_LFO_SPEED] == 63 * PLAY_SPEED_REACH / 64 - 12);
    play.knob[PLAY_TONE] = play.knob[PLAY_GRIT] = play.knob[PLAY_SPEED] = PLAY_KNOB_MIDDLE;
    play = plain(STYLE_TIDE);                   /* in the engine: TONE at 0, an LFO always up on it, 100 */
    play.knob[PLAY_TONE] = 0;
    play.bank_amount[PLAY_BANKED_TONE][DRONE_BANK_LFOS - 1u] = 100;
    style_patch(&play, &patch);
    for (s = 0; s < DRONE_LFOS; s++)
        patch.lfo[s][DRONE_LFO_DEPTH] = 0;      /* the style's own LFOs still */
    {
        drone_controls_t fresh = { .master = DRONE_MASTER_MAX, .tempo = DRONE_TEMPO_START };
        uint32_t l, p;
        int32_t want = drone_between(drone_pole_q14, 40 * 256 + ((32767 * (40 * 127 / 64)) >> 7)), got;
        controls = fresh;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (p = 0; p < DRONE_BANK_NPARAM; p++)
                controls.bank[l][p] = drone_bank_spec[p].start;
        controls.bank[DRONE_BANK_LFOS - 1u][DRONE_BANK_LEVEL] = 0;      /* always up: no LEVEL, all the OFFSET up */
        controls.bank[DRONE_BANK_LFOS - 1u][DRONE_BANK_OFFSET] = 200;
        controls.voice[0] = patch;
        controls.voice[0].on = 1;
        drone_init(&engine);
        for (l = 0; l < 4u; l++)
            drone_render(&engine, &controls, out, DRONE_BLOCK_FRAMES);
        got = engine.voice[0].block[2].cutoff.now >> 15;
        check("TIDE, TONE at 0 and the bank all up on it: its filter 79 steps above the knob's 40", got >= want - 1 && got <= want + 1);
        play.knob[PLAY_TONE] = 127;             /* the knob at its top: the bank has no room up */
        style_patch(&play, &patch);
        for (s = 0; s < DRONE_LFOS; s++)
            patch.lfo[s][DRONE_LFO_DEPTH] = 0;
        controls.voice[0] = patch;
        controls.voice[0].on = 1;
        drone_init(&engine);
        for (l = 0; l < 4u; l++)
            drone_render(&engine, &controls, out, DRONE_BLOCK_FRAMES);
        want = drone_between(drone_pole_q14, (80 + 63 * 40 / 64) * 256);
        got = engine.voice[0].block[2].cutoff.now >> 15;
        check("TONE at its top and the bank all up on it: the filter stays where the knob has it, 119", got >= want - 1 && got <= want + 1);
    }

    /* ---- the bank's cables onto a BOW's nine values: TONE (PRESS), SPEED, GRIT (POINT), BOUNCE, RING, BRIGHT, STRUCTURE, TUNE, SYMPA; each over the knob's whole range ---- */
    {
        static const uint8_t knob_of[DRONE_STRING_NCTL] = { PLAY_TONE, PLAY_SPEED, PLAY_GRIT, PLAY_BOUNCE, PLAY_RING, PLAY_BRIGHT, PLAY_STRUCTURE, PLAY_TUNE, PLAY_SYMPA };
        static const uint8_t banked_of[DRONE_STRING_NCTL] = { PLAY_BANKED_TONE, PLAY_BANKED_SPEED, PLAY_BANKED_GRIT, PLAY_BANKED_BOUNCE, PLAY_BANKED_RING, PLAY_BANKED_BRIGHT,
                                                              PLAY_BANKED_STRUCTURE, PLAY_BANKED_TUNE, PLAY_BANKED_SYMPA };
        static const uint8_t knob_at[3] = { 0, 40, 127 };
        uint32_t at, ok = 1, l, who;
        for (at = 0; at < 3u; at++) {
            play = plain(STYLE_BOW);
            for (who = 0; who < DRONE_STRING_NCTL; who++) {
                play.knob[knob_of[who]] = knob_at[at];
                play.bank_amount[banked_of[who]][who + 1u] = (int8_t)(10 * (int)(who + 1u));
            }
            style_patch(&play, &patch);
            for (who = 0; who < DRONE_STRING_NCTL; who++) {
                int knob = knob_at[at];
                if (who == DRONE_STRING_SYMPA) {        /* no knob: off, and no LFO lifts it from 0 */
                    ok &= patch.string[who] == 0;
                    for (l = 0; l < DRONE_BANK_LFOS; l++)
                        ok &= patch.bank_amount[DRONE_BANKED_STRING + who][l] == 0;
                    continue;
                }
                ok &= patch.string[who] == knob;
                ok &= patch.bank_low[DRONE_BANKED_STRING + who] == -knob && patch.bank_high[DRONE_BANKED_STRING + who] == 127 - knob;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= patch.bank_amount[DRONE_BANKED_STRING + who][l] == (l == who + 1u ? 10 * (int)(who + 1u) : 0);
            }
        }
        check("a BOW's values: the bank's amounts as the voice has them, and the room a knob has left, down and up (-knob, 127 - knob); SYMPA 0 with no amount, whatever is saved", ok);
        {   /* SYMPA saved at its top with an LFO at 100 on it: the engine's SYMPA stays 0 with the LFO at either end */
            int32_t bank_now[DRONE_BANK_LFOS] = { 0 }, value_q8[DRONE_STRING_NCTL];
            play = plain(STYLE_BOW);
            play.knob[PLAY_SYMPA] = 127;
            play.bank_amount[PLAY_BANKED_SYMPA][3] = 100;
            style_patch(&play, &patch);
            bank_now[3] = 32767;
            drone_string_values(&patch, bank_now, value_q8);
            ok = value_q8[DRONE_STRING_SYMPA] == 0;
            play.knob[PLAY_SYMPA] = 0;
            style_patch(&play, &patch);
            drone_string_values(&patch, bank_now, value_q8);
            check("SYMPA saved up, or an LFO on it: the sympathetic strings stay off", ok && value_q8[DRONE_STRING_SYMPA] == 0);
        }
        play = plain(STYLE_BOW);
        play.bank_amount[PLAY_BANKED_TONE][0] = 50;
        style_patch(&play, &patch);
        check("a BOW has no route: the amount onto TONE is PRESS's, and no route takes it", patch.bank_amount[DRONE_BANKED_STRING + DRONE_STRING_PRESS][0] == 50
              && patch.bank_route[0].reach == 0 && patch.bank_route[1].reach == 0 && patch.bank_route[2].reach == 0);
    }

    /* ---- a BOW's own loop: FEEDBACK, COMB, COMB FREQ, CUTOFF, RESONANCE, five knobs of the voice; the engine's loop as they are, with the bank's amounts; off on any other style ---- */
    {
        static const uint8_t loop_knob[DRONE_LOOP_NCTL] = { PLAY_FEEDBACK, PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE };
        static const uint8_t loop_banked[DRONE_LOOP_NCTL] = { PLAY_BANKED_FEEDBACK, PLAY_BANKED_COMB, PLAY_BANKED_COMB_FREQ, PLAY_BANKED_CUTOFF, PLAY_BANKED_RESONANCE };
        static const uint8_t knob_at[3] = { 0, 40, 127 };
        uint32_t at, ok = 1, l, who, st;
        for (who = 0; who < DRONE_LOOP_NCTL; who++)
            ok &= play_knob_spec[loop_knob[who]].start == drone_loop_spec[who].start && play_knob_spec[loop_knob[who]].top == 127;
        play = plain(STYLE_BOW);
        style_patch(&play, &patch);
        check("the five knobs start where the engine's loop starts: FEEDBACK 0 (off), COMB 0, COMB FREQ 51, CUTOFF 127 (no cut), RESONANCE 0; a BOW gets them",
              ok && patch.loop[DRONE_LOOP_FEEDBACK] == 0 && patch.loop[DRONE_LOOP_COMB] == 0 && patch.loop[DRONE_LOOP_COMB_FREQ] == 51
              && patch.loop[DRONE_LOOP_CUTOFF] == 127 && patch.loop[DRONE_LOOP_RESONANCE] == 0);
        for (at = 0; at < 3u; at++) {
            play = plain(STYLE_BOW);
            for (who = 0; who < DRONE_LOOP_NCTL; who++) {
                play.knob[loop_knob[who]] = knob_at[at];
                play.bank_amount[loop_banked[who]][who + 1u] = (int8_t)(10 * (int)(who + 1u));
            }
            style_patch(&play, &patch);
            for (who = 0; who < DRONE_LOOP_NCTL; who++) {
                int knob = knob_at[at];
                ok &= patch.loop[who] == knob;
                ok &= patch.bank_low[DRONE_BANKED_LOOP + who] == -knob && patch.bank_high[DRONE_BANKED_LOOP + who] == 127 - knob;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= patch.bank_amount[DRONE_BANKED_LOOP + who][l] == (l == who + 1u ? 10 * (int)(who + 1u) : 0);
            }
        }
        check("a BOW's five loop knobs: each value as it is, the bank's amounts as the voice has them, and the room the knob has left", ok);
        for (st = 0, ok = 1; st < STYLE_NSTYLE; st++) {
            if (st == STYLE_BOW)
                continue;
            play = plain(st);
            for (who = 0; who < DRONE_LOOP_NCTL; who++) {
                play.knob[loop_knob[who]] = 100;
                play.bank_amount[loop_banked[who]][2] = 50;
            }
            style_patch(&play, &patch);
            for (who = 0; who < DRONE_LOOP_NCTL; who++) {
                ok &= patch.loop[who] == 0;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= patch.bank_amount[DRONE_BANKED_LOOP + who][l] == 0;
            }
        }
        check("a voice of another style (a BOW that stops being one): no loop, FEEDBACK 0, and no LFO on it, whatever the knobs hold", ok);
    }

    /* ---- RUNGLER, METAL and FORMULA: a VCO of the voice's own source, a low-pass and a level; four knobs shared by the three (SOURCE1 .. 4) are the source's four values ---- */
    {
        static const uint8_t source_style[3] = { STYLE_RUNGLER, STYLE_METAL, STYLE_FORMULA };
        static const uint8_t source_wave[3] = { DRONE_RUNGLER, DRONE_METAL, DRONE_FORMULA };
        static const char *const source_name[3] = { "RUNG", "METAL", "FORM" };      /* RUNGLER and FORMULA have no room on the top line */
        static const uint8_t source_knob[DRONE_SOURCE_NCTL] = { PLAY_SOURCE1, PLAY_SOURCE2, PLAY_SOURCE3, PLAY_SOURCE4 };
        static const uint8_t source_banked[DRONE_SOURCE_NCTL] = { PLAY_BANKED_SOURCE1, PLAY_BANKED_SOURCE2, PLAY_BANKED_SOURCE3, PLAY_BANKED_SOURCE4 };
        static const uint8_t knob_at[3] = { 0, 40, 127 };
        uint32_t st, who, at, l, ok = 1, starts = 1;
        check("the three come after BOW, in that order", STYLE_RUNGLER == STYLE_BOW + 1 && STYLE_METAL == STYLE_BOW + 2 && STYLE_FORMULA == STYLE_BOW + 3
              && STYLE_NSTYLE == STYLE_FORMULA + 1 && DRONE_SOURCE_NCTL == 4);
        for (who = 0; who < DRONE_SOURCE_NCTL; who++)
            starts &= play_knob_spec[source_knob[who]].start == drone_source_spec[who].start && play_knob_spec[source_knob[who]].top == 127
                   && play_knob_spec[source_knob[who]].per_click == 4 && drone_source_spec[who].top == 127;
        check("the four knobs start where the engine's sources start, 0 .. 127, as the other knobs", starts);
        for (st = 0; st < 3u; st++) {
            uint32_t vcf = 0, vca = 0, filter_at = DRONE_SLOTS;
            play = plain(source_style[st]);
            style_patch(&play, &patch);
            for (s = 0; s < DRONE_SLOTS; s++) {
                if (patch.block[s].type == DRONE_BLOCK_VCF && filter_at == DRONE_SLOTS)
                    filter_at = s;
                vcf += patch.block[s].type == DRONE_BLOCK_VCF;
                vca += patch.block[s].type == DRONE_BLOCK_VCA;
            }
            check("RUNGLER, METAL, FORMULA: their names on the screen, RUNG, METAL, FORM", !strcmp(style_list[source_style[st]].name, source_name[st]));
            check("each one: its source's VCO first, then a low-pass, then a level", patch.block[0].type == DRONE_BLOCK_VCO && patch.block[0].kind == source_wave[st]
                  && filter_at == 1 && vcf == 1 && vca == 1 && patch.block[2].type == DRONE_BLOCK_VCA && patch.block[3].type == DRONE_BLOCK_NONE);
            check("TONE moves its cutoff and GRIT its resonance, as on FLOOR", style_list[source_style[st]].route[0].knob == PLAY_TONE
                  && style_list[source_style[st]].route[0].block == 1 && style_list[source_style[st]].route[0].param == DRONE_VCF_CUTOFF
                  && style_list[source_style[st]].route[1].knob == PLAY_GRIT && style_list[source_style[st]].route[1].block == 1
                  && style_list[source_style[st]].route[1].param == DRONE_VCF_RESONANCE);
            play.knob[PLAY_SPEED] = 127;
            style_patch(&play, &other);
            check("SPEED makes its LFO faster: the one LFO that moves its cutoff", other.lfo[0][DRONE_LFO_SPEED] > patch.lfo[0][DRONE_LFO_SPEED]
                  && patch.block[1].amount[DRONE_VCF_CUTOFF][0] != 0);
            check("the four knobs at their start: the source's values at their start", patch.source[0] == drone_source_spec[0].start
                  && patch.source[1] == drone_source_spec[1].start && patch.source[2] == drone_source_spec[2].start && patch.source[3] == drone_source_spec[3].start);
            for (at = 0; at < 3u; at++) {
                play = plain(source_style[st]);
                for (who = 0; who < DRONE_SOURCE_NCTL; who++) {
                    play.knob[source_knob[who]] = knob_at[at];
                    play.bank_amount[source_banked[who]][who + 1u] = (int8_t)(10 * (int)(who + 1u));
                }
                style_patch(&play, &patch);
                for (who = 0; who < DRONE_SOURCE_NCTL; who++) {
                    int knob = knob_at[at];
                    ok &= patch.source[who] == knob;
                    ok &= patch.bank_low[DRONE_BANKED_SOURCE + who] == -knob && patch.bank_high[DRONE_BANKED_SOURCE + who] == 127 - knob;
                    for (l = 0; l < DRONE_BANK_LFOS; l++)
                        ok &= patch.bank_amount[DRONE_BANKED_SOURCE + who][l] == (l == who + 1u ? 10 * (int)(who + 1u) : 0);
                }
            }
        }
        check("the four knobs: each value as it is, the bank's amounts as the voice has them, and the room the knob has left", ok);
        for (st = 0, ok = 1; st < STYLE_NSTYLE; st++) {
            if (st == STYLE_RUNGLER || st == STYLE_METAL || st == STYLE_FORMULA)
                continue;
            play = plain(st);
            for (who = 0; who < DRONE_SOURCE_NCTL; who++) {
                play.knob[source_knob[who]] = 100;
                play.bank_amount[source_banked[who]][2] = 50;
            }
            style_patch(&play, &patch);
            for (who = 0; who < DRONE_SOURCE_NCTL; who++) {
                ok &= patch.source[who] == 0;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= patch.bank_amount[DRONE_BANKED_SOURCE + who][l] == 0;
            }
        }
        check("a voice of another style: the four are 0 for the engine, with no LFO on them, whatever the knobs hold", ok);
        check("style_source says which styles have a source of their own", style_source(STYLE_RUNGLER) && style_source(STYLE_METAL) && style_source(STYLE_FORMULA)
              && !style_source(STYLE_BOW) && !style_source(STYLE_FLOOR) && !style_source(STYLE_PULSE) && !style_source(STYLE_NSTYLE));
        {   /* a voice that goes from one of the three to another, and on, and back: the engine goes on, and each one sounds */
            static const uint8_t walk[5] = { STYLE_RUNGLER, STYLE_METAL, STYLE_FORMULA, STYLE_RUNGLER, STYLE_FORMULA };
            uint32_t step_at, block, i, sounded = 1;
            (void)loudest(&patch);                  /* the engine and the controls at their start */
            for (step_at = 0; step_at < 5u; step_at++) {
                uint32_t peak = 0;
                play = plain(walk[step_at]);
                style_patch(&play, &patch);
                controls.voice[DRONE_STRING_VOICE] = patch;
                controls.voice[DRONE_STRING_VOICE].on = 1;
                controls.voice[DRONE_STRING_VOICE].param[DRONE_LEVEL] = 32;
                for (block = 0; block < 40u; block++) {
                    drone_render(&engine, &controls, out, DRONE_BLOCK_FRAMES);
                    for (i = 0; block >= 20u && i < 2u * DRONE_BLOCK_FRAMES; i++) {
                        uint32_t size = (uint32_t)(out[i] < 0 ? -out[i] : out[i]);
                        peak = size > peak ? size : peak;
                    }
                }
                sounded &= peak > 1000u;
            }
            check("RUNGLER to METAL to FORMULA and back, the voice on: each sounds after the change", sounded);
        }
    }

    /* ---- EDIT: a voice's knobs and its amounts at random ---- */
    {
        static const uint8_t random_knob[] = { PLAY_TONE, PLAY_STYLE, PLAY_GRIT, PLAY_SPEED };
        static const uint8_t random_banked[] = { PLAY_BANKED_TONE, PLAY_BANKED_STYLE, PLAY_BANKED_GRIT, PLAY_BANKED_SPEED };
        static const uint8_t kept_banked[] = { PLAY_BANKED_FREQ, PLAY_BANKED_GAIN, PLAY_BANKED_LINK, PLAY_BANKED_OWN, PLAY_BANKED_HP, PLAY_BANKED_POS,
                                               PLAY_BANKED_LP, PLAY_BANKED_RING, PLAY_BANKED_BRIGHT, PLAY_BANKED_BOUNCE, PLAY_BANKED_STRUCTURE,
                                               PLAY_BANKED_TUNE, PLAY_BANKED_SYMPA, PLAY_BANKED_FEEDBACK, PLAY_BANKED_COMB, PLAY_BANKED_COMB_FREQ,
                                               PLAY_BANKED_CUTOFF, PLAY_BANKED_RESONANCE, PLAY_BANKED_SOURCE1, PLAY_BANKED_SOURCE2,
                                               PLAY_BANKED_SOURCE3, PLAY_BANKED_SOURCE4 };
        uint32_t seed, k, l, moved = 0, cabled = 0, styles = 0;
        int kept = 1, ranged = 1, few = 1, same;
        play_voice_t before = plain(STYLE_REED), other;
        before.bow_source = 4;                  /* a BOW's SOURCE: EDIT leaves it, as it left the link's kind */
        before.knob[PLAY_OWN] = 33;
        before.knob[PLAY_HP] = 30;             /* the band: EDIT leaves it, as the voice's pitch and loudness */
        before.knob[PLAY_LP] = 90;
        before.knob[PLAY_RING] = 99;            /* and a BOW's RING and BRIGHT, with their amounts: not touched */
        before.knob[PLAY_BRIGHT] = 111;
        before.knob[PLAY_BOUNCE] = 77;
        before.knob[PLAY_STRUCTURE] = 101;
        before.knob[PLAY_TUNE] = 6;
        before.knob[PLAY_SYMPA] = 88;
        before.knob[PLAY_FEEDBACK] = 70;        /* and a BOW's loop, with its amounts */
        before.knob[PLAY_COMB] = 71;
        before.knob[PLAY_COMB_FREQ] = 72;
        before.knob[PLAY_CUTOFF] = 73;
        before.knob[PLAY_RESONANCE] = 74;
        before.knob[PLAY_SOURCE1] = 5;          /* and the four of RUNGLER, METAL and FORMULA, with their amounts */
        before.knob[PLAY_SOURCE4] = 125;
        before.bank_amount[PLAY_BANKED_SOURCE2][6] = 41;
        before.bank_amount[PLAY_BANKED_SOURCE3][0] = -9;
        before.bank_amount[PLAY_BANKED_FEEDBACK][1] = 21;
        before.bank_amount[PLAY_BANKED_RESONANCE][11] = -22;
        before.bank_amount[PLAY_BANKED_STRUCTURE][10] = -17;
        before.bank_amount[PLAY_BANKED_TUNE][2] = 40;
        before.bank_amount[PLAY_BANKED_SYMPA][3] = -38;
        before.bank_amount[PLAY_BANKED_BOUNCE][9] = 14;
        before.bank_amount[PLAY_BANKED_RING][7] = 12;
        before.bank_amount[PLAY_BANKED_BRIGHT][8] = -13;
        before.bank_amount[PLAY_BANKED_LP][6] = -30;
        before.dis[1] = 50;
        before.dis_to[1] = DRONE_TO_SOUND;
        before.bank_amount[PLAY_BANKED_FREQ][3] = 40;
        before.bank_amount[PLAY_BANKED_GAIN][4] = -20;
        before.bank_amount[PLAY_BANKED_OWN][5] = 10;
        before.bank_amount[PLAY_BANKED_LINK][2] = 30;     /* no knob holds LINK now: random does not make it, and does not put an amount on it */
        before.bank_amount[PLAY_BANKED_TONE][0] = 100;      /* an amount of before: a random voice does not keep it */
        before.bank_amount[PLAY_BANKED_TONE][1] = 100;
        before.bank_amount[PLAY_BANKED_TONE][2] = 100;
        for (seed = 1; seed <= 200u; seed++) {
            uint32_t state = seed * 2654435761u;
            play = before;
            play_randomize(&play, &state);
            kept &= play.freq == before.freq && play.bow_source == before.bow_source && play.knob[PLAY_LINK] == before.knob[PLAY_LINK] && play.knob[PLAY_OWN] == before.knob[PLAY_OWN]
                 && play.knob[PLAY_HP] == before.knob[PLAY_HP] && play.knob[PLAY_LP] == before.knob[PLAY_LP]
                 && play.knob[PLAY_RING] == before.knob[PLAY_RING] && play.knob[PLAY_BRIGHT] == before.knob[PLAY_BRIGHT] && play.knob[PLAY_BOUNCE] == before.knob[PLAY_BOUNCE]
                 && play.knob[PLAY_STRUCTURE] == before.knob[PLAY_STRUCTURE] && play.knob[PLAY_TUNE] == before.knob[PLAY_TUNE] && play.knob[PLAY_SYMPA] == before.knob[PLAY_SYMPA]
                 && !memcmp(play.knob + PLAY_FEEDBACK, before.knob + PLAY_FEEDBACK, PLAY_RESONANCE + 1u - PLAY_FEEDBACK)
                 && !memcmp(play.knob + PLAY_SOURCE1, before.knob + PLAY_SOURCE1, DRONE_SOURCE_NCTL)
                 && !memcmp(play.dis, before.dis, sizeof play.dis) && !memcmp(play.dis_to, before.dis_to, sizeof play.dis_to);
            for (k = 0; k < sizeof kept_banked; k++)
                kept &= !memcmp(play.bank_amount[kept_banked[k]], before.bank_amount[kept_banked[k]], DRONE_BANK_LFOS);
            for (k = 0; k < sizeof random_knob; k++) {
                ranged &= play.knob[random_knob[k]] <= play_knob_spec[random_knob[k]].top;
                moved += play.knob[random_knob[k]] != before.knob[random_knob[k]];
            }
            styles |= 1u << play.knob[PLAY_STYLE];
            for (k = 0; k < sizeof random_banked; k++) {
                uint32_t on_it = 0;
                for (l = 0; l < DRONE_BANK_LFOS; l++) {
                    int32_t amount = play.bank_amount[random_banked[k]][l];
                    ranged &= amount >= -100 && amount <= 100;
                    on_it += amount != 0;
                }
                few &= on_it <= PLAY_RANDOM_LFOS;
                cabled += on_it;
            }
            style_patch(&play, &patch);
            ranged &= in_range(&patch);
        }
        check("a random voice keeps its frequency, its SOURCE, its LINK, its OWN, its band, its RING, BRIGHT, BOUNCE, STRUCTURE, TUNE, SYMPA, its loop, its four SOURCE knobs and its disruptors", kept);
        check("and the amounts onto its FREQ, its GAIN, its LINK, its OWN, its band, its RING, BRIGHT, BOUNCE, STRUCTURE, TUNE, SYMPA, its loop and its four SOURCE knobs", kept);
        check("its TONE, STYLE, GRIT and SPEED are in their ranges, its amounts -100 to 100, and its patch is one the engine knows", ranged);
        check("the knobs do change", moved > 600u);
        check("every style but BOW comes", styles == (1u << STYLE_NSTYLE) - 1u - (1u << STYLE_BOW));
        check("a value has two LFOs at most on it", few);
        check("LFOs do come onto the values, and not onto every one", cabled > 200u && cabled < 200u * sizeof random_banked * PLAY_RANDOM_LFOS);
        seed = 5;
        play = before;
        play_randomize(&play, &seed);
        other = before;
        play_randomize(&other, &seed);
        same = !memcmp(&play, &other, sizeof play);
        check("the next random voice is another one", !same);
    }

    /* ---- EDIT's other actions: RANDOM LFO, RESET LFO, SET VOICE ---- */
    {
        static const uint8_t random_banked[] = { PLAY_BANKED_TONE, PLAY_BANKED_STYLE, PLAY_BANKED_GRIT, PLAY_BANKED_SPEED };
        static const uint8_t kept_banked[] = { PLAY_BANKED_FREQ, PLAY_BANKED_GAIN, PLAY_BANKED_LINK, PLAY_BANKED_OWN, PLAY_BANKED_HP, PLAY_BANKED_POS, PLAY_BANKED_LP,
                                               PLAY_BANKED_RING, PLAY_BANKED_BRIGHT, PLAY_BANKED_BOUNCE, PLAY_BANKED_STRUCTURE,
                                               PLAY_BANKED_TUNE, PLAY_BANKED_SYMPA };
        play_voice_t before = plain(STYLE_REED), after;
        uint32_t seed, k, l, cabled = 0;
        int knobs_stay = 1, kept = 1, few = 1, ranged = 1, again = 0;
        before.bow_source = 4;
        before.style_push = 2;
        before.knob[PLAY_TONE] = 11;
        before.knob[PLAY_GRIT] = 22;
        before.knob[PLAY_LINK] = 33;
        before.knob[PLAY_SPEED] = 44;
        before.knob[PLAY_OWN] = 55;
        before.knob[PLAY_HP] = 66;
        before.knob[PLAY_POS] = 77;
        before.knob[PLAY_LP] = 88;
        before.knob[PLAY_RING] = 99;
        before.knob[PLAY_BRIGHT] = 111;
        before.knob[PLAY_BOUNCE] = 22;
        before.knob[PLAY_STRUCTURE] = 120;
        before.knob[PLAY_TUNE] = 5;
        before.knob[PLAY_SYMPA] = 99;
        before.knob[PLAY_FEEDBACK] = 90;
        before.knob[PLAY_CUTOFF] = 30;
        before.knob[PLAY_SOURCE2] = 3;
        before.dis[1] = 50;
        before.dis_to[1] = DRONE_TO_PITCH;
        for (k = 0; k < PLAY_NBANKED; k++)
            before.bank_amount[k][k % DRONE_BANK_LFOS] = (int8_t)(k + 1);       /* an amount of each kind */
        before.bank_amount[PLAY_BANKED_TONE][5] = 100;
        for (seed = 1; seed <= 200u; seed++) {
            uint32_t state = seed * 2654435761u;
            after = before;
            play_random_lfo(&after, &state);
            knobs_stay &= !memcmp(after.knob, before.knob, sizeof after.knob) && after.freq == before.freq && after.bow_source == before.bow_source
                       && after.style_push == before.style_push && !memcmp(after.dis, before.dis, sizeof after.dis)
                       && !memcmp(after.dis_to, before.dis_to, sizeof after.dis_to);
            for (k = 0; k < sizeof kept_banked; k++)
                kept &= !memcmp(after.bank_amount[kept_banked[k]], before.bank_amount[kept_banked[k]], DRONE_BANK_LFOS);
            for (k = 0; k < sizeof random_banked; k++) {
                uint32_t on_it = 0;
                for (l = 0; l < DRONE_BANK_LFOS; l++) {
                    ranged &= after.bank_amount[random_banked[k]][l] >= -100 && after.bank_amount[random_banked[k]][l] <= 100;
                    on_it += after.bank_amount[random_banked[k]][l] != 0;
                }
                few &= on_it <= PLAY_RANDOM_LFOS;
                cabled += on_it;
            }
            again |= memcmp(after.bank_amount[PLAY_BANKED_TONE], before.bank_amount[PLAY_BANKED_TONE], DRONE_BANK_LFOS) != 0;
        }
        check("RANDOM LFO leaves every knob, the frequency, the SOURCE, the push and the disruptors", knobs_stay);
        check("and the amounts onto FREQ, GAIN, LINK, OWN and the band", kept);
        check("the four values' amounts are made again: -100 to 100, two LFOs at most on each, and some do come", ranged && few && again
              && cabled > 200u && cabled < 200u * sizeof random_banked * PLAY_RANDOM_LFOS);
        {   /* RANDOM VOICE draws its four amounts by one law */
            play_voice_t one = before, two = before;
            uint32_t a = 7, b = 7;
            play_randomize(&one, &a);
            play_randomize(&two, &b);
            check("RANDOM VOICE is still one law with one seed", !memcmp(&one, &two, sizeof one) && a == b);
        }

        after = before;
        play_reset_lfo(&after);
        kept = 1;
        for (k = 0; k < PLAY_NBANKED; k++)
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                kept &= after.bank_amount[k][l] == 0;
        check("RESET LFO: every amount onto the voice is 0, the band's, the FREQ's, STRUCTURE's, TUNE's and SYMPA's too, and the style's push",
              kept && after.style_push == 0 && before.bank_amount[PLAY_BANKED_STRUCTURE][PLAY_BANKED_STRUCTURE % DRONE_BANK_LFOS] != 0
              && before.bank_amount[PLAY_BANKED_TUNE][PLAY_BANKED_TUNE % DRONE_BANK_LFOS] != 0 && before.bank_amount[PLAY_BANKED_SYMPA][PLAY_BANKED_SYMPA % DRONE_BANK_LFOS] != 0);
        check("it leaves the knobs, the frequency, the SOURCE and the disruptors", !memcmp(after.knob, before.knob, sizeof after.knob)
              && after.freq == before.freq && after.bow_source == before.bow_source && !memcmp(after.dis, before.dis, sizeof after.dis)
              && !memcmp(after.dis_to, before.dis_to, sizeof after.dis_to));

        after = before;
        play_set_voice(&after);
        kept = 1;
        for (k = 0; k < PLAY_NKNOB; k++)
            kept &= k == PLAY_STYLE ? after.knob[k] == before.knob[k] : after.knob[k] == play_knob_spec[k].start;
        check("SET VOICE: every knob at its power-on value (TONE, GRIT, LINK, SPEED, OWN, HP, POS, LP, RING, BRIGHT, BOUNCE, STRUCTURE 64, SYMPA 0, TUNE 64), the STYLE as it was", kept
              && after.knob[PLAY_TONE] == PLAY_KNOB_MIDDLE && after.knob[PLAY_OWN] == 127 && after.knob[PLAY_HP] == 0
              && after.knob[PLAY_RING] == 78 && after.knob[PLAY_BRIGHT] == 79 && after.knob[PLAY_BOUNCE] == 51 && after.knob[PLAY_STRUCTURE] == 64
              && after.knob[PLAY_SYMPA] == 0 && after.knob[PLAY_TUNE] == 64 && before.knob[PLAY_SYMPA] == 99 && before.knob[PLAY_TUNE] == 5
              && after.knob[PLAY_FEEDBACK] == 0 && after.knob[PLAY_CUTOFF] == 127 && after.knob[PLAY_COMB_FREQ] == 51
              && after.knob[PLAY_SOURCE2] == drone_source_spec[1].start && before.knob[PLAY_SOURCE2] == 3);
        check("it leaves the frequency, the SOURCE, the disruptors, the bank's amounts and the push", after.freq == before.freq
              && after.bow_source == before.bow_source && !memcmp(after.dis, before.dis, sizeof after.dis)
              && !memcmp(after.dis_to, before.dis_to, sizeof after.dis_to) && !memcmp(after.bank_amount, before.bank_amount, sizeof after.bank_amount)
              && after.style_push == before.style_push);
    }

    /* ---- RANDOM VOICE and RANDOM LFO on OP5, the BOW: it keeps BOW; PRESS, SPEED and POINT (TONE, SPEED, GRIT) are drawn; no amount ever comes onto STYLE ---- */
    {
        static const uint8_t drawn[] = { PLAY_TONE, PLAY_SPEED, PLAY_GRIT };
        static const uint8_t drawn_banked[] = { PLAY_BANKED_TONE, PLAY_BANKED_SPEED, PLAY_BANKED_GRIT };
        play_voice_t before = plain(STYLE_BOW), after;
        uint32_t seed, k, l, moved = 0, cabled = 0;
        int bow = 1, no_style_amount = 1, kept = 1, few = 1;
        before.knob[PLAY_RING] = 99;
        before.knob[PLAY_FEEDBACK] = 70;
        before.bow_source = 2;
        before.freq = 4000;
        before.bank_amount[PLAY_BANKED_RING][3] = 12;
        before.bank_amount[PLAY_BANKED_STYLE][1] = 80;      /* a record that broke the rule: random puts it right */
        before.bank_amount[PLAY_BANKED_TONE][0] = 100;
        for (seed = 1; seed <= 300u; seed++) {
            uint32_t state = seed * 2654435761u;
            int random_lfo;
            for (random_lfo = 0; random_lfo < 2; random_lfo++) {
                after = before;
                if (random_lfo)
                    play_random_lfo(&after, &state);
                else
                    play_randomize(&after, &state);
                bow &= after.knob[PLAY_STYLE] == STYLE_BOW && style_now(&after) == STYLE_BOW;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    no_style_amount &= after.bank_amount[PLAY_BANKED_STYLE][l] == 0;
                kept &= after.freq == before.freq && after.bow_source == before.bow_source && after.knob[PLAY_RING] == before.knob[PLAY_RING]
                     && after.knob[PLAY_FEEDBACK] == before.knob[PLAY_FEEDBACK] && !memcmp(after.bank_amount[PLAY_BANKED_RING], before.bank_amount[PLAY_BANKED_RING], DRONE_BANK_LFOS);
                if (!random_lfo)
                    for (k = 0; k < sizeof drawn; k++)
                        moved += after.knob[drawn[k]] != before.knob[drawn[k]];
                else
                    kept &= !memcmp(after.knob, before.knob, sizeof after.knob);
                for (k = 0; k < sizeof drawn_banked; k++) {
                    uint32_t on_it = 0;
                    for (l = 0; l < DRONE_BANK_LFOS; l++)
                        on_it += after.bank_amount[drawn_banked[k]][l] != 0;
                    few &= on_it <= PLAY_RANDOM_LFOS;
                    cabled += on_it;
                }
            }
        }
        check("RANDOM VOICE and RANDOM LFO on a BOW: it stays BOW, with no amount onto STYLE (a broken record is put right)", bow && no_style_amount);
        check("and its frequency, SOURCE, RING, FEEDBACK and the amounts onto RING stay; RANDOM LFO leaves every knob", kept);
        check("PRESS, SPEED and POINT are drawn, with two LFOs at most on each, and some do come", moved > 400u && few && cabled > 300u);
    }

    play = plain(200);
    style_patch(&play, &patch);
    check("a style number that does not exist: the last style, in range", in_range(&patch) && patch.block[0].type == DRONE_BLOCK_VCO
          && style_now(&play) == STYLE_NSTYLE - 1);

    /* ---- each voice at a start (play_voice_start, main.c's app_main): its own style, its own frequency, its knobs at their start, no LFO on it, no disruptor ---- */
    {
        static const double hz_at_start[5] = { 92.5, 159.1, 228.3, 292.0, 360.1 };       /* as the screen shows them */
        play_voice_t voice[DRONE_VOICES], plain_voice;
        uint32_t v, w, k, l, ok = 1, apart = 1;
        memset(voice, 0x55, sizeof voice);
        for (v = 0; v < DRONE_VOICES; v++) {
            play_voice_start(&voice[v], v);
            plain_voice = plain(v == DRONE_STRING_VOICE ? STYLE_BOW : v);
            plain_voice.freq = voice[v].freq;
            for (k = 0; k < PLAY_NKNOB; k++)
                plain_voice.knob[k] = k == PLAY_STYLE ? plain_voice.knob[k] : play_knob_start(plain_voice.knob[PLAY_STYLE], k);
            ok &= !memcmp(&plain_voice, &voice[v], sizeof plain_voice) && voice[v].knob[PLAY_STYLE] == (v == DRONE_STRING_VOICE ? STYLE_BOW : v)
               && style_allowed(v, voice[v].knob[PLAY_STYLE]);
            ok &= (double)style_freq_hz10(voice[v].freq) > hz_at_start[v] * 10.0 - 1.0 && (double)style_freq_hz10(voice[v].freq) < hz_at_start[v] * 10.0 + 1.0;
            for (k = 0; k < PLAY_NBANKED; k++)
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= !voice[v].bank_amount[k][l];
        }
        check("each voice starts with its own style (FLOOR, REED, GLASS, GROWL, and OP5 the BOW), its knobs at their start, no LFO on it, and its own frequency: 92, 159, 228, 292 and 360 Hz",
              ok && DRONE_VOICES == 5u);
        /* no chord: no two of the five a unison, an octave, a fifth or a fourth apart (within 40 cents, by whole octaves), nor a major or a minor third (within 20) */
        for (v = 0; v < DRONE_VOICES; v++)
            for (w = v + 1u; w < DRONE_VOICES; w++) {
                int32_t cents = (int32_t)(voice[w].freq - voice[v].freq) * 100 / 128 % 1200, n;
                static const int32_t near[7][2] = { { 0, 40 }, { 1200, 40 }, { 702, 40 }, { 498, 40 }, { 386, 20 }, { 316, 20 }, { 814, 20 } };
                for (n = 0; n < 7; n++)
                    apart &= cents < near[n][0] - near[n][1] || cents > near[n][0] + near[n][1];
            }
        check("and the five are no chord: no two a unison, an octave, a fifth or a fourth apart (40 cents), nor a third or a sixth (20)", apart);
    }

    /* ---- the STYLE knob: each style of a voice keeps its own values (play_style_set). The knobs, the GAIN and the LFO amounts of the style it leaves go into that style's memory,
     * and the ones of the style it comes to come back; a style it never had comes with the values in hand, as before (Kevin, D42: no jump of the level). Its FREQ and the amounts onto it, the amounts onto STYLE, the push, the SOURCE and the
     * disruptors stay with the voice ---- */
    {
        static style_memory_t memory[STYLE_NSTYLE], zero[STYLE_NSTYLE];
        static const uint8_t own_banked[] = { PLAY_BANKED_FREQ, PLAY_BANKED_STYLE };
        play_voice_t reed = plain(STYLE_REED), voice, fresh;
        drone_voice_controls_t reed_patch, patch_after;
        uint8_t gain = 150, reed_gain;
        uint32_t k, l, s;
        int stays = 1, start_ok = 1, empty = 1;
        reed.freq = 7000;
        reed.bow_source = 3;
        reed.style_push = 0;
        reed.knob[PLAY_TONE] = 11;
        reed.knob[PLAY_GRIT] = 0;                   /* 0, a knob's own value that is not its start */
        reed.knob[PLAY_SPEED] = 99;
        reed.knob[PLAY_HP] = 20;
        reed.knob[PLAY_POS] = 70;
        reed.knob[PLAY_LP] = 100;
        reed.knob[PLAY_SOURCE2] = 5;
        reed.bank_amount[PLAY_BANKED_TONE][0] = 40;
        reed.bank_amount[PLAY_BANKED_GAIN][4] = -20;
        reed.bank_amount[PLAY_BANKED_HP][11] = 100;
        reed.bank_amount[PLAY_BANKED_FREQ][3] = 25;     /* the pitch's: the voice's, whatever the style */
        reed.bank_amount[PLAY_BANKED_STYLE][7] = -60;   /* the STYLE's: the voice's */
        reed.dis[1] = 50;
        reed.dis_to[1] = DRONE_TO_SOUND;
        reed_gain = gain;
        voice = reed;
        style_patch(&reed, &reed_patch);
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        for (k = 0; k < PLAY_NKNOB; k++)
            start_ok &= voice.knob[k] == (k == PLAY_STYLE ? STYLE_METAL : reed.knob[k]);
        for (k = 0; k < PLAY_NBANKED; k++)
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                start_ok &= voice.bank_amount[k][l] == reed.bank_amount[k][l];
        check("REED to METAL, a style it never had: it comes with the values in hand, its knobs, its GAIN and its LFO amounts, as before", start_ok && gain == reed_gain);
        for (k = 0; k < sizeof own_banked; k++)
            stays &= !memcmp(voice.bank_amount[own_banked[k]], reed.bank_amount[own_banked[k]], DRONE_BANK_LFOS);
        check("and its FREQ, the amounts onto FREQ and STYLE, the push, its SOURCE and its disruptors stay", stays && voice.freq == 7000 && voice.bow_source == 3
              && voice.style_push == 0 && !memcmp(voice.dis, reed.dis, sizeof voice.dis) && !memcmp(voice.dis_to, reed.dis_to, sizeof voice.dis_to));
        check("REED's memory holds its values as their difference from the start: its TONE, its GAIN, its amounts; the FREQ's and the STYLE's rows are not in it",
              memory[STYLE_REED].knob[PLAY_TONE] == (11 ^ PLAY_KNOB_MIDDLE) && memory[STYLE_REED].knob[PLAY_GRIT] == PLAY_KNOB_MIDDLE && memory[STYLE_REED].knob[PLAY_STYLE] == STYLE_MEMORY_KEPT
              && memory[STYLE_REED].knob[PLAY_RING] == 0 && memory[STYLE_REED].gain == (150 ^ mixer_spec[MIXER_LEVEL].start)
              && memory[STYLE_REED].bank_amount[PLAY_BANKED_TONE][0] == 40 && memory[STYLE_REED].bank_amount[PLAY_BANKED_GAIN][4] == -20
              && memory[STYLE_REED].bank_amount[PLAY_BANKED_FREQ][3] == 0 && memory[STYLE_REED].bank_amount[PLAY_BANKED_STYLE][7] == 0);
        voice.knob[PLAY_TONE] = 120;                /* METAL played with its own values */
        voice.knob[PLAY_SOURCE1] = 7;
        voice.bank_amount[PLAY_BANKED_SOURCE1][2] = 66;
        gain = 40;
        play_style_set(&voice, &gain, memory, STYLE_FLOOR);
        check("METAL to FLOOR, a style it never had: METAL's values in hand", voice.knob[PLAY_TONE] == 120 && voice.knob[PLAY_SOURCE1] == 7
              && gain == 40 && voice.bank_amount[PLAY_BANKED_SOURCE1][2] == 66);
        voice.knob[PLAY_TONE] = 3;                  /* FLOOR played: its own values from here */
        gain = 60;
        play_style_set(&voice, &gain, memory, STYLE_REED);
        check("then back to REED: every value of the voice is the one it had on REED, its GAIN too", !memcmp(&voice, &reed, sizeof voice) && gain == reed_gain);
        style_patch(&voice, &patch_after);
        check("and its patch is the one it had before the turns, byte for byte", !memcmp(&reed_patch, &patch_after, sizeof reed_patch));
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        check("and to METAL again: its values come back too (TONE 120, SOURCE1 7, the amount onto it, GAIN 40)", voice.knob[PLAY_TONE] == 120 && voice.knob[PLAY_SOURCE1] == 7
              && voice.bank_amount[PLAY_BANKED_SOURCE1][2] == 66 && gain == 40 && voice.freq == 7000);
        for (s = 0; s < STYLE_NSTYLE; s++)
            empty &= s == STYLE_REED || s == STYLE_FLOOR || !memcmp(&memory[s], &zero[s], sizeof memory[s]);
        check("the memory of the style in hand is empty (its values are the voice's), as is that of every style never left", empty);
        voice = reed;
        gain = reed_gain;
        memcpy(zero, memory, sizeof zero);
        play_style_set(&voice, &gain, memory, STYLE_REED);
        check("the style it has already: nothing moves", !memcmp(&voice, &reed, sizeof voice) && gain == reed_gain && !memcmp(zero, memory, sizeof zero));
        memset(zero, 0, sizeof zero);
        memset(memory, 0, sizeof memory);
        voice = reed;
        voice.style_push = 2;                       /* an LFO pushes REED two stops up: the voice plays GROWL with the values in hand, still REED's */
        s = style_now(&voice);
        play_style_set(&voice, &gain, memory, STYLE_GLASS);
        check("a voice an LFO pushes: the values go into the memory of the style its knob is on, not of the one it sounds in", s == STYLE_GROWL
              && memory[STYLE_REED].knob[PLAY_TONE] == (11 ^ PLAY_KNOB_MIDDLE) && !memcmp(&memory[STYLE_GROWL], &zero[STYLE_GROWL], sizeof memory[STYLE_GROWL])
              && voice.style_push == 2);
        memset(memory, 0, sizeof memory);
        memory[STYLE_GLASS].gain = (uint8_t)(255 ^ mixer_spec[MIXER_LEVEL].start);     /* a byte of a flash that is not ours */
        memory[STYLE_GLASS].knob[PLAY_STYLE] = STYLE_MEMORY_KEPT;
        voice = reed;
        play_style_set(&voice, &gain, memory, STYLE_GLASS);
        check("a remembered GAIN above the fader's top comes back at its top", gain == DRONE_FADER_TOP);
        voice = plain(STYLE_BOW);
        fresh = voice;
        gain = 77;
        play_style_set(&voice, &gain, 0, STYLE_BOW);
        check("OP5, the BOW, has no memory: nothing moves", !memcmp(&voice, &fresh, sizeof voice) && gain == 77);
    }

    /* ---- the HOWL's seven values are the voice's: at their start on a start, into the patch as they are (held within their tops), kept by a change of style (no style's memory has them),
     * by RANDOM VOICE and by SET VOICE ---- */
    {
        static style_memory_t memory[STYLE_NSTYLE];
        static const uint8_t set[DRONE_HOWL_NPARAM] = { 100, 31, 127, 60, 20, 90, 255 };
        play_voice_t voice, kept;
        drone_voice_controls_t patch_now;
        uint8_t gain = 127;
        uint32_t v, k, seed = 7, ok = 1;
        for (v = 0; v < DRONE_VOICES; v++) {
            play_voice_start(&voice, v);
            for (k = 0; k < DRONE_HOWL_NPARAM; k++)
                ok &= voice.howl[k] == drone_howl_spec[k].start;
        }
        check("a voice starts with its howl at its start: MIX 0 (none), PITCH 24, FEEDBACK 90, DETUNE 0, CUTOFF 100, RESONANCE 0, FOLD 0",
              ok && voice.howl[DRONE_HOWL_MIX] == 0 && voice.howl[DRONE_HOWL_PITCH] == 24 && voice.howl[DRONE_HOWL_FEEDBACK] == 90 && voice.howl[DRONE_HOWL_CUTOFF] == 100);
        for (v = 0; v < STYLE_NSTYLE; v++) {
            if (v == STYLE_FLOOR)               /* its howl is its four loop macros' (FBK, PTCH, GRIT, FLD), above */
                continue;
            voice = plain(v);
            memcpy(voice.howl, set, sizeof voice.howl);
            style_patch(&voice, &patch_now);
            for (k = 0; k < DRONE_HOWL_NPARAM; k++)
                ok &= patch_now.howl[k] == (set[k] > drone_howl_spec[k].top ? drone_howl_spec[k].top : set[k]);
        }
        check("style_patch gives the engine the voice's howl on every style but FLOOR, each value within its top", ok);
        voice = plain(STYLE_REED);
        memcpy(voice.howl, set, sizeof voice.howl);
        kept = voice;
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        ok = !memcmp(voice.howl, kept.howl, sizeof voice.howl);
        play_style_set(&voice, &gain, memory, STYLE_REED);
        check("a change of style keeps the howl, and back too: it is the voice's", ok && !memcmp(voice.howl, kept.howl, sizeof voice.howl));
        check("and the styles' memories keep their size: no howl in them", sizeof(style_memory_t) == PLAY_NKNOB + 1u + PLAY_NBANKED * DRONE_BANK_LFOS);
        play_randomize(&voice, &seed);
        ok = !memcmp(voice.howl, kept.howl, sizeof voice.howl);
        play_set_voice(&voice);
        check("RANDOM VOICE and SET VOICE leave the howl as it is", ok && !memcmp(voice.howl, kept.howl, sizeof voice.howl));
        /* PITCH's fine: a voice starts with none, the engine gets it held (0 at PITCH's top), the pitch helpers split and join it, and a change of style, RANDOM VOICE and SET VOICE keep it */
        play_voice_start(&voice, 1);            /* a REED: a FLOOR's howl is its loop macros' */
        check("a voice starts with no fine PITCH, at 3072 (its FREQ itself)", voice.howl_fine == 0 && play_howl_pitch(&voice) == DRONE_HOWL_PITCH_MIDDLE * 128u);
        for (k = 0, ok = 1; k <= DRONE_HOWL_PITCH_TOP; k++) {
            play_howl_pitch_set(&voice, k);
            ok &= voice.howl[DRONE_HOWL_PITCH] == k / 128u && voice.howl_fine == k % 128u && play_howl_pitch(&voice) == k;
            style_patch(&voice, &patch_now);
            ok &= patch_now.howl[DRONE_HOWL_PITCH] == k / 128u && patch_now.howl_fine == k % 128u;
        }
        check("every pitch of the 6145 splits into its whole semitones and fine, joins back, and goes to the engine so", ok);
        play_howl_pitch_set(&voice, 100000u);
        check("a pitch past the top is the top, with no fine", voice.howl[DRONE_HOWL_PITCH] == 48 && voice.howl_fine == 0 && play_howl_pitch(&voice) == DRONE_HOWL_PITCH_TOP);
        voice.howl[DRONE_HOWL_PITCH] = 48;
        voice.howl_fine = 99;                   /* a fine that a record or a turn left at the top: held to 0 */
        style_patch(&voice, &patch_now);
        check("with PITCH at its top the fine is 0, in the pitch and for the engine", play_howl_pitch(&voice) == DRONE_HOWL_PITCH_TOP && patch_now.howl_fine == 0);
        voice = plain(STYLE_REED);
        play_howl_pitch_set(&voice, 3072u + 93u);
        kept = voice;
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        ok = voice.howl_fine == 93;
        play_style_set(&voice, &gain, memory, STYLE_REED);
        play_randomize(&voice, &seed);
        play_set_voice(&voice);
        check("a change of style, RANDOM VOICE and SET VOICE keep the fine PITCH", ok && voice.howl_fine == 93 && play_howl_pitch(&voice) == 3072u + 93u);
        voice = plain(STYLE_FLOOR);             /* FLOOR's loop macros are the voice's too */
        voice.howl_macro[PLAY_HOWL_FBK] = 40, voice.howl_macro[PLAY_HOWL_PTCH] = 801, voice.howl_macro[PLAY_HOWL_GRIT] = 7, voice.howl_macro[PLAY_HOWL_FLD] = 127;
        kept = voice;
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        ok = !memcmp(voice.howl_macro, kept.howl_macro, sizeof voice.howl_macro);
        play_style_set(&voice, &gain, memory, STYLE_FLOOR);
        ok &= !memcmp(voice.howl_macro, kept.howl_macro, sizeof voice.howl_macro);
        play_randomize(&voice, &seed);
        play_style_set(&voice, &gain, memory, STYLE_FLOOR);
        play_set_voice(&voice);
        check("a change of style, RANDOM VOICE and SET VOICE keep FLOOR's four loop macros", ok && !memcmp(voice.howl_macro, kept.howl_macro, sizeof voice.howl_macro));
        for (v = 0, ok = 1; v < DRONE_VOICES; v++) {
            play_voice_start(&voice, v);
            for (k = 0; k < PLAY_NHOWL_MACRO; k++)
                ok &= voice.howl_macro[k] == 0;
        }
        check("a voice starts with its four loop macros at 0: on a FLOOR, no loop", ok);
    }
    {   /* the VCA (D26, D27): the voice's level and its amounts, the same on every style, into the engine; a change of style, RANDOM VOICE and SET VOICE keep them, RESET LFO
         * takes the LFOs' amounts away */
        play_voice_t voice, kept;
        drone_voice_controls_t patch_now;
        style_memory_t memory[STYLE_NSTYLE];
        uint8_t gain = 100;
        uint32_t v, k, seed = 5, s;
        int ok = 1;
        memset(memory, 0, sizeof memory);
        for (v = 0; v < DRONE_VOICES; v++) {
            play_voice_start(&voice, v);
            ok &= voice.vca_less == 0 && play_vca(&voice) == DRONE_VCA_TOP;
            for (k = 0; k < DRONE_BANK_LFOS; k++)
                ok &= !voice.vca_bank[k] && !voice.vca_env[k];
            style_patch(&voice, &patch_now);
            ok &= !patch_now.vca_less && drone_bank_uncabled(patch_now.vca_bank) && drone_bank_uncabled(patch_now.vca_env);
        }
        check("a voice starts with its VCA at 100 % and no amount onto it: the engine's VCA as none", ok);
        for (s = 0, ok = 1; s < STYLE_NSTYLE; s++) {
            voice = plain(s);
            voice.vca_less = DRONE_VCA_TOP - 38u;
            voice.vca_bank[2] = -40;
            voice.vca_env[11] = 100;
            style_patch(&voice, &patch_now);
            ok &= play_vca(&voice) == 38u && patch_now.vca_less == DRONE_VCA_TOP - 38u && patch_now.vca_bank[2] == -40 && patch_now.vca_env[11] == 100 && patch_now.vca_bank[1] == 0;
            voice.vca_less = 250;               /* past its end (a record not ours): 0 % */
            style_patch(&voice, &patch_now);
            ok &= play_vca(&voice) == 0u && patch_now.vca_less == DRONE_VCA_TOP;
        }
        check("on every style, the engine takes the VCA's level and its amounts as they are; a level past its end is 0 %", ok);
        voice = plain(STYLE_REED);
        voice.vca_less = 80;
        voice.vca_bank[0] = 55;
        voice.vca_env[3] = -70;
        kept = voice;
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        ok = voice.vca_less == 80 && !memcmp(voice.vca_bank, kept.vca_bank, sizeof kept.vca_bank) && !memcmp(voice.vca_env, kept.vca_env, sizeof kept.vca_env);
        play_style_set(&voice, &gain, memory, STYLE_REED);
        play_randomize(&voice, &seed);
        play_random_lfo(&voice, &seed);
        play_set_voice(&voice);
        check("a change of style, RANDOM VOICE, RANDOM LFO and SET VOICE keep the VCA, its LFOs' and its envelopes' amounts",
              ok && voice.vca_less == 80 && !memcmp(voice.vca_bank, kept.vca_bank, sizeof kept.vca_bank) && !memcmp(voice.vca_env, kept.vca_env, sizeof kept.vca_env));
        play_reset_lfo(&voice);
        check("RESET LFO: the LFOs' amounts onto the VCA go too; its level and the envelopes' amounts stay",
              voice.vca_less == 80 && drone_bank_uncabled(voice.vca_bank) && !memcmp(voice.vca_env, kept.vca_env, sizeof kept.vca_env));
        {   /* the VCA at 100 % with an envelope's amount up (it stays at 100 %): the styles' own patches sound as with none, to the bit: a FLOOR (its macros through drone_linked, its loop),
             * a REED with its HOWL, and the BOW on OP5 */
            static drone_t twin;
            static drone_controls_t twin_controls;
            static int32_t twin_out[2u * DRONE_BLOCK_FRAMES];
            static const uint8_t styles[3] = { STYLE_FLOOR, STYLE_REED, STYLE_BOW };
            uint32_t e, p, block;
            for (s = 0, ok = 1; s < 3u; s++) {
                voice = plain(styles[s]);
                voice.knob[PLAY_SPEED] = 90;
                voice.knob[PLAY_GRIT] = 70;
                voice.howl[DRONE_HOWL_MIX] = 90;
                voice.howl_macro[PLAY_HOWL_FBK] = 80;
                style_patch(&voice, &patch_now);
                memset(&controls, 0, sizeof controls);
                controls.master = DRONE_MASTER_MAX;
                controls.tempo = 120;
                for (e = 0; e < DRONE_ENVS; e++)
                    for (p = 0; p < DRONE_ENV_NPARAM; p++)
                        controls.env[e][p] = drone_env_spec[p].start;
                controls.voice[DRONE_STRING_VOICE] = patch_now;
                controls.voice[DRONE_STRING_VOICE].on = 1;
                controls.voice[DRONE_STRING_VOICE].param[DRONE_LEVEL] = 64;
                twin_controls = controls;
                twin_controls.voice[DRONE_STRING_VOICE].vca_env[4] = 100;
                drone_init(&engine);
                drone_init(&twin);
                for (block = 0; block < 300u; block++) {
                    drone_render(&engine, &controls, out, DRONE_BLOCK_FRAMES);
                    drone_render(&twin, &twin_controls, twin_out, DRONE_BLOCK_FRAMES);
                    ok &= !memcmp(out, twin_out, sizeof out);
                }
                ok &= loudest(&patch_now) > 0u;
            }
            check("a FLOOR, a REED with its HOWL and the BOW, their VCA at 100 % with an envelope's amount up: as with none, to the bit", ok);
        }
    }

    printf(failed ? "style_test: FAILED\n" : "style_test: ok\n");
    return failed;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The panel: the LFO key opens the bank's page and goes back; the SELECT encoder chooses a block while the shift key
 * is held, and the choice is the place's only when it is let go; a patch's chain, its LFOs and its feedback on the
 * encoders; the bank's LFOs, and their amounts on the play page. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "panel.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

/* the four page keys (LFO, ENV, SEL, SEQ) as one press of each, so that a test can run the same checks on all four */
enum { KEY_LFO, KEY_ENV, KEY_SEL, KEY_SEQ, KEY_N };
static const uint8_t page_key_page[KEY_N] = { PANEL_BANK, PANEL_ENV, PANEL_SEL, PANEL_SEQ };
static void press_page_key(panel_t *panel, uint32_t key)
{
    if (key == KEY_LFO)
        panel_lfo_key(panel, 1, 1, 0);
    else if (key == KEY_ENV)
        panel_env_key(panel, 1, 1, 0);
    else if (key == KEY_SEL)
        panel_sel_key(panel);
    else
        panel_seq_key(panel);
}

/* ---- the SQUARE curve of the sends and LEVEL (T-032 part 1; Kevin, 2026-12-22: the sends "are too reactive, I don't have enough control", "make the db curve less EXP", his D6
 * "SQUARE", D7 "Sends and LEVEL") ---- a knob's place p is a gain of (p / 127)^2; the engine still takes a level in fader places (0.39 dB each) and a send as a straight gain, a finer
 * one (1/256 of a place) so that no click is dead */
static double fader_db(int32_t level_q8)        /* the engine's own gain of a fader place in 1/256 (drone_between on drone_fader_q8), in dB under 0 dB */
{
    return 20.0 * log10((double)drone_between(drone_fader_q8, level_q8) / (127.0 * 256.0));
}
static void mixer_table_tests(void)
{
    uint32_t p, nearest = 1, rising = 1, heard = 1, db_ok = 1, text_ok = 1, send_ok = 1, back_ok = 1;
    double worst = 0.0;
    for (p = 0; p < 128u; p++) {
        int32_t q8 = mixer_level_q8[p], want = (int32_t)(p * p * 256u);        /* the gain p * p * 256 / 127, in 127ths of the engine's units */
        int32_t off = abs(drone_between(drone_fader_q8, q8) * 127 - want);
        nearest &= (q8 == 0 || abs(drone_between(drone_fader_q8, q8 - 1) * 127 - want) > off) && (q8 == 127 * 256 || abs(drone_between(drone_fader_q8, q8 + 1) * 127 - want) >= off);
        rising &= !p || q8 > mixer_level_q8[p - 1u];
        if (!p)
            continue;
        heard &= drone_between(drone_fader_q8, q8) > 0;
        worst = fabs(fader_db(q8) - 40.0 * log10(p / 127.0)) > worst ? fabs(fader_db(q8) - 40.0 * log10(p / 127.0)) : worst;
        text_ok &= mixer_square_db[p] == (uint32_t)floor(40.0 * log10(127.0 / p) + 0.5) && mixer_level_db(p) == mixer_square_db[p];
        send_ok &= mixer_send_q8(p) == (p * p * 256u + 63u) / 127u;
        back_ok &= mixer_place_of_gain_q8(p * p * 256u / 127u) / 256u <= p && (mixer_place_of_gain_q8(p * p * 256u / 127u) + 255u) / 256u >= p
                   && abs((int32_t)mixer_level_place_q8(q8) - (int32_t)(p * 256u)) <= 192;
    }
    db_ok = worst < 0.1;
    printf("panel_test: the SQUARE level's table, worst gain off (p / 127)^2: %.3f dB\n", worst);
    check("LEVEL's table: each knob place is the fader place (1/256) whose engine gain is nearest (p / 127)^2 (of a tie the lowest), rising; 0 is OFF, 127 is 0 dB", nearest && rising
          && mixer_level_q8[0] == 0 && mixer_level_q8[127] == 127u * 256u && mixer_level_q8[64] == 24771u);
    check("every place but 0 is heard: the places under fader place 1 (-50 dB) take the engine's straight line to 0, none is silent", heard && mixer_level_q8[1] > 0 && mixer_level_q8[7] < 256u);
    check("and its gain is the SQUARE law's within 0.1 dB at every place", db_ok);
    check("the screen's dB: 40 log10(127 / p), rounded, for a level up to 0 dB and a send (-84 at 1, -12 at 64, 0 at 127)", text_ok && mixer_square_db[1] == 84 && mixer_square_db[64] == 12
          && mixer_square_db[127] == 0 && mixer_level_db(127) == 0 && mixer_level_db(160) == 0);
    check("a send's straight gain, 1/256 of a place: p * p * 256 / 127, rounded (no gain over 0 dB: 127 is the old top, 127 * 256)", send_ok && mixer_send_q8(0) == 0
          && mixer_send_q8(127) == 127u * 256u && mixer_send_q8(64) == 8257u && mixer_send_q8(1) == 2u && mixer_send_q8(255) == mixer_send_q8(127));
    check("the way back from a gain, and from a fader place, to the knob's place (the screen's), within the place", back_ok && mixer_place_of_gain_q8(127u * 256u) == 127u * 256u
          && mixer_place_of_gain_q8(0) == 0 && mixer_level_place_q8(0) == 0 && mixer_level_place_q8(127 * 256) == 127u * 256u && mixer_level_place_q8(160 * 256) == 160u * 256u);
    check("a voice's level above 0 dB as it was: 0.39 dB a place to +24 dB, the engine takes the place itself; a byte over 188 is 188", mixer_level_engine_q8(128) == 128u * 256u
          && mixer_level_engine_q8(188) == 188u * 256u && mixer_level_engine_q8(255) == 188u * 256u && mixer_level_engine_q8(127) == 127u * 256u && mixer_level_engine_q8(64) == 24771u);
}
static void mixer_saved_tests(void)
{
    {   /* a saved level (a fader place, layout 32 or older) and a saved send (a straight gain) as the nearest place of the curve, p = round(127 sqrt(gain)) (the spec's law, store.h's conversion):
         * back in the engine, off the saved gain by half a place of the curve at most (and the table's 0.1 dB). That is under 0.3 dB from -30 dB up, under 0.2 dB from -18 dB up (where half a place
         * is 0.2 dB: the spec said 0.2 dB from -30 dB, which a whole place cannot give at -26 dB, half a place 0.31 dB there), and 1.2 dB at most at the bottom (the spec said up to 3 dB) */
        double worst = 0.0, worst_30 = 0.0;
        uint32_t saved, law = 1, within = 1;
        for (saved = 1; saved < 128u; saved++) {
            uint32_t level = mixer_level_place(saved), send = mixer_send_place(saved);
            double level_db = 20.0 * log10(drone_fader_q8[saved] / (127.0 * 256.0)), send_db = 20.0 * log10(saved / 127.0);
            double level_off = fabs(fader_db((int32_t)mixer_level_q8[level]) - level_db), send_off = fabs(20.0 * log10(mixer_send_q8(send) / (127.0 * 256.0)) - send_db);
            law &= level == (uint32_t)floor(127.0 * sqrt(drone_fader_q8[saved] / (127.0 * 256.0)) + 0.5) && send == (uint32_t)floor(127.0 * sqrt(saved / 127.0) + 0.5);
            within &= level_off <= 40.0 * log10(level / (level - 0.5)) + 0.1 && send_off <= 40.0 * log10(send / (send - 0.5)) + 0.01;
            worst = level_off > worst ? level_off : send_off > worst ? send_off : worst;
            worst_30 = level_db >= -30.0 && level_off > worst_30 ? level_off : worst_30;
            worst_30 = send_db >= -30.0 && send_off > worst_30 ? send_off : worst_30;
        }
        printf("panel_test: a saved level or send as the curve's place: at most %.2f dB off, from -30 dB up %.3f dB\n", worst, worst_30);
        check("every saved level and send, 1 .. 127: its place is round(127 sqrt(gain)), and its gain back in the engine is within half a place of the curve", law && within);
        check("from -30 dB up under 0.3 dB, and nowhere over 3 dB (the spec's honest limit)", worst_30 < 0.3 && worst <= 3.0);
        check("OFF stays OFF; a voice's level over 0 dB stays as it was (0.39 dB a place, as before); the old starts: LEVEL 96 as 63, a send 32 as 64",
              mixer_level_place(0) == 0 && mixer_send_place(0) == 0 && mixer_level_place(127) == 127 && mixer_send_place(127) == 127 && mixer_level_place(128) == 128
              && mixer_level_place(188) == 188 && mixer_level_place(96) == 63 && mixer_send_place(32) == 64);
    }
}
static void mixer_apply_tests(void)
{
    {
        mixer_channel_t channel = mixer_channel_new();
        drone_voice_controls_t patch = { .on = 1 };
        volatile drone_kick_controls_t kick = { .level = 0 };
        check("a channel starts: LEVEL 64 (-12 dB, as 96 was), its sends 64 (-12 dB, as 32 was)", channel.value[MIXER_LEVEL] == 64 && channel.value[MIXER_SEND_DELAY] == 64
              && channel.value[MIXER_SEND_REVERB] == 64 && mixer_spec[MIXER_LEVEL].start == 64 && mixer_spec[MIXER_SEND_DELAY].start == 64 && mixer_spec[MIXER_SEND_REVERB].start == 64);
        channel.value[MIXER_SEND_REVERB] = 90;
        mixer_apply(&channel, 0, 0, &patch);
        check("into the engine: the level's fader place and its fine part, each send's whole and fine part", patch.param[DRONE_LEVEL] == 24771u / 256u && patch.level_fine == 24771u % 256u
              && patch.send == 8257u / 256u && patch.send_fine == 8257u % 256u && patch.send_reverb == mixer_send_q8(90) / 256u && patch.send_reverb_fine == mixer_send_q8(90) % 256u
              && patch.level_log);
        channel.value[MIXER_LEVEL] = 127, channel.value[MIXER_SEND_DELAY] = 127;
        mixer_apply(&channel, 0, 0, &patch);
        check("0 dB is the old top to the bit: place 127, no fine; a send at 127 is 127 with no fine", patch.param[DRONE_LEVEL] == 127 && !patch.level_fine && patch.send == 127 && !patch.send_fine);
        channel.value[MIXER_LEVEL] = 0, channel.value[MIXER_SEND_DELAY] = 0;
        mixer_apply(&channel, 0, 0, &patch);
        check("OFF is 0 with no fine, a level and a send", !patch.param[DRONE_LEVEL] && !patch.level_fine && !patch.send && !patch.send_fine);
        mixer_apply_q8(&channel, 96u * 256u, 32u * 256u, 7u * 256u, 0, 0, &patch);
        check("the engine's values as they come (the tests' seam, mixer_apply_q8): 96, 32 and 7 whole, no fine", patch.param[DRONE_LEVEL] == 96 && !patch.level_fine && patch.send == 32
              && !patch.send_fine && patch.send_reverb == 7 && !patch.send_reverb_fine);
        channel.value[MIXER_LEVEL] = 64, channel.value[MIXER_SEND_DELAY] = 1;
        mixer_apply_kick(&channel, 0, &kick);
        check("the kick's channel: the same laws, its level a fader's place and its fine part", kick.level == 24771u / 256u && kick.level_fine == 24771u % 256u && kick.send == 0
              && kick.send_fine == 2u && kick.send_reverb == mixer_send_q8(90) / 256u && kick.send_reverb_fine == mixer_send_q8(90) % 256u);
        channel.value[MIXER_LEVEL] = 200;
        mixer_apply_kick(&channel, 0, &kick);
        check("the kick's level stops at 0 dB: a byte over 127 is its low seven bits, as before", kick.level == mixer_level_q8[200u & 127u] / 256u);
    }
}

int main(void)
{
    panel_t panel = { 0 };
    uint32_t block = DRONE_BLOCK_VCO, i, channel = 0;
    drone_block_controls_t chain[DRONE_SLOTS] = { { 0 } };

    check("it starts on the voice's page", panel.page == PANEL_VOICE && PANEL_NPATCH == 2 + DRONE_LFOS && PANEL_NPAGE == PANEL_NPATCH + 15);
    for (i = 1; i <= DRONE_LFOS; i++)           /* the patch's pages have no key: they wait for the EDIT key */
        check("a patch's LFO page for each of its LFOs", panel_page_lfo(i) == (int32_t)i - 1);
    panel.page = PANEL_FEEDBACK;
    check("after the last LFO: the feedback's page", panel_page_lfo(PANEL_FEEDBACK) < 0 && panel_page_lfo(PANEL_VOICE) < 0 && !panel_in_eoc(&panel));
    panel_glo_key(&panel);                      /* the GLO key: the end of the chain, the mixer its first module */
    check("the GLO key: the end of the chain, on the mixer, its first module", panel.page == PANEL_MIXER && panel_in_eoc(&panel)
          && panel_page_eoc(PANEL_MIXER) && panel_page_lfo(PANEL_MIXER) < 0);
    channel = 3;                                /* an OP key's: SELECT's stops are the modules, it skips the mixer's channels */
    panel_eoc_select(&panel, &channel, 0);
    check("no click: the channel stays", panel.page == PANEL_MIXER && channel == 3);
    panel_eoc_select(&panel, &channel, 1);
    check("SELECT from a channel of the mixer: the next module, the duck's", panel.page == PANEL_DUCK && panel_in_eoc(&panel) && panel_page_eoc(PANEL_DUCK)
          && panel_page_lfo(PANEL_DUCK) < 0 && !strcmp(panel_page_name[PANEL_DUCK], "DUCK") && PANEL_DUCK + 1 == PANEL_DELAY);
    panel_eoc_select(&panel, &channel, -1);
    check("and back: the mixer with no channel, a click away", panel.page == PANEL_MIXER && channel == 0);
    channel = MIXER_KICK + 1u;
    panel_eoc_select(&panel, &channel, -1);
    check("a click back on a channel: the mixer with none", panel.page == PANEL_MIXER && channel == 0 && MIXER_KICK == PANEL_CHANNELS - 1u);
    panel_eoc_select(&panel, &channel, 2);
    check("two on: the delay", panel.page == PANEL_DELAY && panel_in_eoc(&panel));
    panel_eoc_select(&panel, &channel, 1);
    check("the reverb", panel.page == PANEL_REVERB);
    panel_eoc_select(&panel, &channel, 1);
    check("the DJ filter, after the effects and before the compressor", panel.page == PANEL_FILTER && panel_in_eoc(&panel) && PANEL_EOC_STOPS == 6u);
    panel_eoc_select(&panel, &channel, 100);
    check("then the compressor, the sixth stop, and it stops there", panel.page == PANEL_COMP);
    panel_eoc_select(&panel, &channel, -100);
    check("a long turn back stops at the mixer with no channel, the first", panel.page == PANEL_MIXER && channel == 0);
    panel_eoc_select(&panel, &channel, 1);
    check("one on from there: the duck's page", panel.page == PANEL_DUCK && channel == 0);
    panel_glo_key(&panel);
    check("GLO from the duck's page: the play page", panel.page == PANEL_PLAY);
    panel_glo_key(&panel);
    check("and GLO back: the duck's page, the module open last", panel.page == PANEL_DUCK);
    panel_eoc_select(&panel, &channel, 2);
    check("on to the reverb for what follows", panel.page == PANEL_REVERB && channel == 0);
    panel_glo_key(&panel);
    check("the GLO key again: the play page", panel.page == PANEL_PLAY && !panel_in_eoc(&panel));
    panel_eoc_select(&panel, &channel, 1);
    check("SELECT is not the end of the chain's there", panel.page == PANEL_PLAY && channel == 0);
    panel_glo_key(&panel);
    check("round again: the module that was open last", panel.page == PANEL_REVERB);
    panel_glo_key(&panel);

    check("the delay's page: its four on the four right encoders",
          panel_eoc_spec(PANEL_DELAY, PANEL_ENC_VALUES) == &drone_delay_spec[DRONE_DELAY_TIME]
          && panel_eoc_spec(PANEL_DELAY, PANEL_ENC_VALUES + 3) == &drone_delay_spec[DRONE_DELAY_LEVEL]);
    check("the reverb's page: the voice's send, then the reverb's three",
          !panel_eoc_spec(PANEL_REVERB, PANEL_ENC_VALUES) && panel_eoc_spec(PANEL_REVERB, PANEL_ENC_VALUES + 1) == &drone_reverb_spec[DRONE_REVERB_DECAY]
          && panel_eoc_spec(PANEL_REVERB, PANEL_ENC_VALUES + 3) == &drone_reverb_spec[DRONE_REVERB_RETURN]);
    check("the compressor's page: its four",
          panel_eoc_spec(PANEL_COMP, PANEL_ENC_VALUES) == &drone_comp_spec[DRONE_COMP_THRESHOLD]
          && panel_eoc_spec(PANEL_COMP, PANEL_ENC_VALUES + 3) == &drone_comp_spec[DRONE_COMP_GAIN]);
    check("the duck's page: ATK, HOLD, REL, DEPTH on the four right encoders, by the duck's spec; none on the others",
          panel_eoc_spec(PANEL_DUCK, PANEL_ENC_VALUES) == &drone_duck_spec[DRONE_DUCK_ATTACK] && panel_eoc_spec(PANEL_DUCK, PANEL_ENC_VALUES + 1) == &drone_duck_spec[DRONE_DUCK_HOLD]
          && panel_eoc_spec(PANEL_DUCK, PANEL_ENC_VALUES + 2) == &drone_duck_spec[DRONE_DUCK_RELEASE]
          && panel_eoc_spec(PANEL_DUCK, PANEL_ENC_VALUES + 3) == &drone_duck_spec[DRONE_DUCK_DEPTH]
          && !panel_eoc_spec(PANEL_DUCK, PANEL_ENC_KIND) && !panel_eoc_spec(PANEL_DUCK, 0));
    check("with OCT- held they snap, as the compressor's: ATK from 5 ms up to the middle and back to 0; DEPTH from the top down to the middle",
          param_snapped(panel_eoc_spec(PANEL_DUCK, PANEL_ENC_VALUES), 5, 1) == 64 && param_snapped(panel_eoc_spec(PANEL_DUCK, PANEL_ENC_VALUES), 5, -1) == 0
          && param_snapped(panel_eoc_spec(PANEL_DUCK, PANEL_ENC_VALUES + 3), 127, -1) == 64 && drone_duck_spec[DRONE_DUCK_DEPTH].start == 127);
    check("the DJ filter's page: FILTER, one knob for the low-pass and the high-pass, then each one's resonance; KNOB4 holds nothing",
          panel_eoc_spec(PANEL_FILTER, PANEL_ENC_VALUES) == &drone_dj_knob_spec[DRONE_DJ_KNOB_FILTER]
          && panel_eoc_spec(PANEL_FILTER, PANEL_ENC_VALUES + 1) == &drone_dj_knob_spec[DRONE_DJ_KNOB_LOW_RES]
          && panel_eoc_spec(PANEL_FILTER, PANEL_ENC_VALUES + 2) == &drone_dj_knob_spec[DRONE_DJ_KNOB_HIGH_RES]
          && !panel_eoc_spec(PANEL_FILTER, PANEL_ENC_VALUES + 3) && !panel_eoc_spec(PANEL_FILTER, PANEL_ENC_KIND));
    check("FILTER: four steps a click, however fast it turns: 12 clicks, about half a turn, from the middle to near a limit, the 13th to it",
          PANEL_DJ_CLICK == 4 && panel_dj_filter_turned(20, 2, 0, 0) == 28 && panel_dj_filter_turned(100, -3, 0, 9999) == 88
          && panel_dj_filter_turned(64, -12, 0, 9999) == 16 && panel_dj_filter_turned(16, -1, 0, 0) == DRONE_DJ_LOW_LIMIT
          && panel_dj_filter_turned(64, 12, 0, 9999) == 112 && panel_dj_filter_turned(112, 1, 0, 0) == DRONE_DJ_HIGH_LIMIT);
    check("it always stops in its middle: a turn that gets there or goes over it ends there, from each side",
          panel_dj_filter_turned(60, 2, 0, 0) == DRONE_DJ_MIDDLE && panel_dj_filter_turned(70, -9, 0, 9999) == DRONE_DJ_MIDDLE
          && panel_dj_filter_turned(60, 1, 0, 0) == DRONE_DJ_MIDDLE);
    check("in the middle it stays while the knob still moves: a click less than half a second after the one before does nothing",
          PANEL_DJ_REST_MS == 500u && panel_dj_filter_turned(64, 1, 0, 0) == DRONE_DJ_MIDDLE && panel_dj_filter_turned(64, -3, 0, 499) == DRONE_DJ_MIDDLE);
    check("after half a second with no click the next turn leaves it, either way", panel_dj_filter_turned(64, 1, 0, 500) == 68
          && panel_dj_filter_turned(64, -1, 0, 500) == 60 && panel_dj_filter_turned(64, -2, 0, 2000) == 56);
    check("out of the middle a click moves it at once, with no rest", panel_dj_filter_turned(68, 1, 0, 0) == 72 && panel_dj_filter_turned(60, -1, 0, 10) == 56);
    check("it stops at its limits: the low-pass at 100 Hz, the high-pass at 4 kHz",
          DRONE_DJ_LOW_LIMIT == 15 && DRONE_DJ_HIGH_LIMIT == 113 && panel_dj_filter_turned(24, -3, 0, 0) == 15 && panel_dj_filter_turned(15, -9, 0, 0) == 15
          && panel_dj_filter_turned(110, 1, 0, 0) == 113 && panel_dj_filter_turned(113, 20, 0, 0) == 113 && panel_dj_filter_turned(64, 100, 0, 9999) == 113
          && panel_dj_filter_turned(64, -100, 0, 9999) == 15);
    check("past a limit with OCT- let go: it comes back, and goes no further out", panel_dj_filter_turned(5, -1, 0, 0) == 5
          && panel_dj_filter_turned(5, 1, 0, 0) == 9 && panel_dj_filter_turned(5, 3, 0, 0) == 17 && panel_dj_filter_turned(125, 1, 0, 0) == 125
          && panel_dj_filter_turned(125, -1, 0, 0) == 121 && panel_dj_filter_turned(200, -1, 0, 0) == 124);
    check("with OCT- held it goes past the limits, to its ends", panel_dj_filter_turned(15, -1, 1, 0) == 11 && panel_dj_filter_turned(15, -1000000, 1, 0) == 0
          && panel_dj_filter_turned(113, 1, 1, 0) == 117 && panel_dj_filter_turned(120, 9, 1, 0) == 128);
    check("with OCT- held it does not lock in the middle: it goes through with no stop, and leaves it with no rest",
          panel_dj_filter_turned(60, 2, 1, 0) == 68 && panel_dj_filter_turned(70, -9, 1, 0) == 34 && panel_dj_filter_turned(64, 1, 1, 0) == 68
          && panel_dj_filter_turned(64, -1, 1, 10) == 60 && panel_dj_filter_turned(60, 1, 1, 0) == 64 && panel_dj_filter_turned(16, 30, 1, 0) == 128);
    check("no value on the other encoders, or on a patch's page",
          !panel_eoc_spec(PANEL_DELAY, 0) && !panel_eoc_spec(PANEL_COMP, PANEL_ENC_KIND) && !panel_eoc_spec(PANEL_REVERB, PANEL_ENC_MOVE)
          && !panel_eoc_spec(PANEL_VOICE, PANEL_ENC_VALUES) && !panel_eoc_spec(PANEL_FEEDBACK, PANEL_ENC_VALUES));

    block = panel_choice(&panel, 0, 3, &drone_block_type_spec, block);
    check("the encoder without shift does not choose a block", block == DRONE_BLOCK_VCO && !panel.choosing);
    block = panel_choice(&panel, 1, 0, &drone_block_type_spec, block);
    check("shift down: the choice starts at the place's block", panel.choosing && panel.choice == DRONE_BLOCK_VCO);
    block = panel_choice(&panel, 1, 2, &drone_block_type_spec, block);
    check("two clicks: the choice is two further, the place's block is not yet", panel.choice == DRONE_BLOCK_VCA && block == DRONE_BLOCK_VCO);
    block = panel_choice(&panel, 1, -1, &drone_block_type_spec, block);
    check("a click back", panel.choice == DRONE_BLOCK_VCF && block == DRONE_BLOCK_VCO);
    block = panel_choice(&panel, 0, 0, &drone_block_type_spec, block);
    check("shift let go: the place has the choice", block == DRONE_BLOCK_VCF && !panel.choosing);
    block = panel_choice(&panel, 0, 0, &drone_block_type_spec, block);
    check("and keeps it", block == DRONE_BLOCK_VCF);

    block = panel_choice(&panel, 1, 0, &drone_block_type_spec, block);
    block = panel_choice(&panel, 0, 0, &drone_block_type_spec, block);
    check("shift down and up with no turn changes nothing", block == DRONE_BLOCK_VCF);

    block = panel_choice(&panel, 1, 100, &drone_block_type_spec, block);
    check("the choice stops at the last block", panel.choice == DRONE_NBLOCK - 1);
    block = panel_choice(&panel, 1, -100, &drone_block_type_spec, block);
    check("and at none", panel.choice == DRONE_BLOCK_NONE);
    block = panel_choice(&panel, 0, 5, &drone_block_type_spec, block);
    check("clicks in the turn shift is let go do not count", block == DRONE_BLOCK_NONE);

    /* ---- a patch ---- */
    check("an empty chain: the empty place, then OUT",
          panel_patch_count(chain) == 0 && panel_patch_places(0) == 2 && panel_patch_at(0, 0) == PANEL_AT_NEW && panel_patch_at(0, 1) == PANEL_AT_OUT);
    panel_patch_put(chain, 0, DRONE_BLOCK_VCO);
    check("a block put in the empty place: one block, with its values at their start",
          panel_patch_count(chain) == 1 && chain[0].type == DRONE_BLOCK_VCO && chain[0].kind == DRONE_SAW
          && chain[0].param[DRONE_VCO_PITCH] == 42 && chain[0].param[DRONE_VCO_FINE] == 64);
    check("then: the block, the empty place, OUT",
          panel_patch_places(1) == 3 && panel_patch_at(1, 0) == PANEL_AT_BLOCK && panel_patch_at(1, 1) == PANEL_AT_NEW && panel_patch_at(1, 2) == PANEL_AT_OUT);
    panel_patch_put(chain, 1, DRONE_BLOCK_VCF);
    panel_patch_put(chain, 2, DRONE_BLOCK_VCA);
    check("two more: oscillator, filter, level", panel_patch_count(chain) == 3 && chain[1].type == DRONE_BLOCK_VCF && chain[2].type == DRONE_BLOCK_VCA
          && chain[2].param[DRONE_VCA_LEVEL] == 127);
    panel_patch_put(chain, 4, DRONE_BLOCK_VCA);
    check("a place after the empty one gets no block", panel_patch_count(chain) == 3);
    chain[0].param[DRONE_VCO_PITCH] = 50;
    check("a block moved to the right keeps its values, and the place it has is given", panel_patch_move(chain, 0, 1) == 1
          && chain[0].type == DRONE_BLOCK_VCF && chain[1].type == DRONE_BLOCK_VCO && chain[1].param[DRONE_VCO_PITCH] == 50);
    check("and back to the left", panel_patch_move(chain, 1, -1) == 0 && chain[0].type == DRONE_BLOCK_VCO);
    check("the first block does not move further left, the last not further right",
          panel_patch_move(chain, 0, -1) == 0 && chain[0].type == DRONE_BLOCK_VCO && panel_patch_move(chain, 2, 1) == 2 && chain[2].type == DRONE_BLOCK_VCA);
    panel_patch_put(chain, 1, DRONE_BLOCK_VCA);
    check("a block's place can get another block", panel_patch_count(chain) == 3 && chain[1].type == DRONE_BLOCK_VCA);
    panel_patch_put(chain, 0, DRONE_BLOCK_NONE);
    check("a block taken away: those after it move down", panel_patch_count(chain) == 2 && chain[0].type == DRONE_BLOCK_VCA
          && chain[1].type == DRONE_BLOCK_VCA && chain[2].type == DRONE_BLOCK_NONE);
    for (i = 2; i < DRONE_SLOTS; i++)
        panel_patch_put(chain, i, DRONE_BLOCK_VCO);
    check("a full chain: six blocks, then OUT, no empty place", panel_patch_count(chain) == DRONE_SLOTS
          && panel_patch_places(DRONE_SLOTS) == DRONE_SLOTS + 1 && panel_patch_at(DRONE_SLOTS, DRONE_SLOTS) == PANEL_AT_OUT);
    panel_patch_put(chain, DRONE_SLOTS - 1, DRONE_BLOCK_NONE);
    check("the last block of a full chain taken away", panel_patch_count(chain) == DRONE_SLOTS - 1);

    chain[0] = panel_block_new(DRONE_BLOCK_VCO);
    chain[0].amount[DRONE_VCO_PITCH][1] = 40;
    panel_patch_put(chain, 1, DRONE_BLOCK_VCF);
    check("a block's cables go with it when it moves", panel_patch_move(chain, 0, 1) == 1 && chain[1].amount[DRONE_VCO_PITCH][1] == 40
          && chain[0].amount[DRONE_VCO_PITCH][1] == 0);
    panel_patch_put(chain, 1, DRONE_BLOCK_VCA);
    check("a new block has no cable", chain[1].amount[DRONE_VCO_PITCH][1] == 0);

    check("on an oscillator: its wave on ALGORITHM, its pitch on the first right encoder, and no more",
          PANEL_ENC_KIND == 1 && PANEL_ENC_VALUES == 2 && PANEL_ENC_MOVE == 6 && panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, PANEL_ENC_KIND, 0) == &drone_block_kind_spec[DRONE_BLOCK_VCO]
          && panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, PANEL_ENC_VALUES, 0) == &drone_block_spec[DRONE_BLOCK_VCO][DRONE_VCO_PITCH]
          && !panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, PANEL_ENC_VALUES + 1, 0) && !panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, 0, 0)
          && !panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, PANEL_ENC_MOVE, 0));
    check("with shift: the first right encoder is its fine tuning",
          panel_patch_value(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, PANEL_ENC_VALUES, 1) == DRONE_VCO_FINE
          && panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, PANEL_ENC_VALUES, 1) == &drone_block_spec[DRONE_BLOCK_VCO][DRONE_VCO_FINE]);
    check("on a filter: cutoff and resonance, with shift the same two", panel_patch_value(PANEL_AT_BLOCK, DRONE_BLOCK_VCF, PANEL_ENC_VALUES, 1) == DRONE_VCF_CUTOFF
          && panel_patch_value(PANEL_AT_BLOCK, DRONE_BLOCK_VCF, PANEL_ENC_VALUES + 1, 0) == DRONE_VCF_RESONANCE);
    check("a value with shift moves in the smallest steps", panel_fine(&drone_block_spec[DRONE_BLOCK_VCF][DRONE_VCF_RESONANCE]).per_click == 1
          && panel_fine(&drone_block_spec[DRONE_BLOCK_VCF][DRONE_VCF_RESONANCE]).top == 127);
    check("on a level: no kind, one value", !panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCA, PANEL_ENC_KIND, 0)
          && panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCA, PANEL_ENC_VALUES, 0) && !panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_VCA, PANEL_ENC_VALUES + 1, 0));
    check("on an FX block: its mix, decay and tone on the first three right encoders, no kind, and a cable to the mix only",
          panel_patch_value(PANEL_AT_BLOCK, DRONE_BLOCK_FX, PANEL_ENC_VALUES, 0) == DRONE_FX_MIX
          && panel_patch_value(PANEL_AT_BLOCK, DRONE_BLOCK_FX, PANEL_ENC_VALUES + 1, 0) == DRONE_FX_DECAY
          && panel_patch_value(PANEL_AT_BLOCK, DRONE_BLOCK_FX, PANEL_ENC_VALUES + 2, 1) == DRONE_FX_TONE
          && panel_patch_value(PANEL_AT_BLOCK, DRONE_BLOCK_FX, PANEL_ENC_VALUES + 3, 0) < 0 && !panel_patch_spec(PANEL_AT_BLOCK, DRONE_BLOCK_FX, PANEL_ENC_KIND, 0)
          && panel_patch_cable(PANEL_AT_BLOCK, DRONE_BLOCK_FX, PANEL_ENC_VALUES) == DRONE_FX_MIX
          && panel_patch_cable(PANEL_AT_BLOCK, DRONE_BLOCK_FX, PANEL_ENC_VALUES + 1) < 0 && panel_block_new(DRONE_BLOCK_FX).param[DRONE_FX_MIX] == 64);
    check("on OUT: the voice's level, fade and send", panel_patch_spec(PANEL_AT_OUT, 0, PANEL_ENC_VALUES, 0) == &drone_param_spec[DRONE_LEVEL]
          && panel_patch_spec(PANEL_AT_OUT, 0, PANEL_ENC_VALUES + 1, 0) == &drone_param_spec[DRONE_FADE]
          && panel_patch_spec(PANEL_AT_OUT, 0, PANEL_ENC_VALUES + 2, 0) == &drone_send_spec && !panel_patch_spec(PANEL_AT_OUT, 0, PANEL_ENC_VALUES + 3, 0)
          && !panel_patch_spec(PANEL_AT_OUT, 0, PANEL_ENC_KIND, 0));
    check("on the empty place: nothing to turn", !panel_patch_spec(PANEL_AT_NEW, 0, PANEL_ENC_VALUES, 0) && !panel_patch_spec(PANEL_AT_NEW, 0, PANEL_ENC_KIND, 0));

    {
        uint32_t to[4], what[4], n;
        for (n = 0; n < 4; n++)
            check("the LFO key held on an LFO's page: four cables", panel_lfo_cable(PANEL_ENC_VALUES + n, 1, &to[n], &what[n]));
        check("from the second LFO: to the first one's speed and depth, then the third one's",
              to[0] == 0 && what[0] == DRONE_LFO_TO_SPEED && to[1] == 0 && what[1] == DRONE_LFO_TO_DEPTH && to[2] == 2 && what[2] == DRONE_LFO_TO_SPEED
              && to[3] == 2 && what[3] == DRONE_LFO_TO_DEPTH);
        check("from the first: to the second and the third; from the third: to the first and the second",
              panel_lfo_cable(PANEL_ENC_VALUES, 0, &to[0], &what[0]) && to[0] == 1 && panel_lfo_cable(PANEL_ENC_VALUES + 2, 0, &to[0], &what[0]) && to[0] == 2
              && panel_lfo_cable(PANEL_ENC_VALUES + 2, 2, &to[0], &what[0]) && to[0] == 1);
        check("and no cable on the other encoders", !panel_lfo_cable(PANEL_ENC_KIND, 0, &to[0], &what[0]) && !panel_lfo_cable(PANEL_ENC_MOVE, 0, &to[0], &what[0]));
    }
    check("the feedback's page: from, to, level and time on the four right encoders",
          panel_fb_param(PANEL_ENC_VALUES) == DRONE_FB_FROM && panel_fb_param(PANEL_ENC_VALUES + 1) == DRONE_FB_TO
          && panel_fb_param(PANEL_ENC_VALUES + 2) == DRONE_FB_LEVEL && panel_fb_param(PANEL_ENC_VALUES + 3) == DRONE_FB_TIME
          && panel_fb_param(PANEL_ENC_KIND) < 0 && panel_fb_param(PANEL_ENC_MOVE) < 0);
    check("a patch's LFO page: the wave on ALGORITHM, the speed and the depth on the first two right encoders",
          panel_patch_lfo_param(PANEL_ENC_KIND) == DRONE_LFO_WAVE && panel_patch_lfo_param(PANEL_ENC_VALUES) == DRONE_LFO_SPEED
          && panel_patch_lfo_param(PANEL_ENC_VALUES + 1) == DRONE_LFO_DEPTH && panel_patch_lfo_param(PANEL_ENC_VALUES + 2) < 0 && panel_patch_lfo_param(0) < 0 && panel_patch_lfo_param(PANEL_ENC_MOVE) < 0);
    check("the LFO key held: a cable to each value the LFOs can move",
          panel_patch_cable(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, PANEL_ENC_VALUES) == DRONE_VCO_PITCH
          && panel_patch_cable(PANEL_AT_BLOCK, DRONE_BLOCK_VCF, PANEL_ENC_VALUES + 1) == DRONE_VCF_RESONANCE
          && panel_patch_cable(PANEL_AT_BLOCK, DRONE_BLOCK_VCA, PANEL_ENC_VALUES) == DRONE_VCA_LEVEL
          && panel_patch_cable(PANEL_AT_OUT, 0, PANEL_ENC_VALUES) == DRONE_OUT_LEVEL && panel_patch_cable(PANEL_AT_OUT, 0, PANEL_ENC_VALUES + 2) == DRONE_OUT_SEND);
    check("and none to the fade, an encoder with no value, or the empty place",
          panel_patch_cable(PANEL_AT_OUT, 0, PANEL_ENC_VALUES + 1) < 0 && panel_patch_cable(PANEL_AT_BLOCK, DRONE_BLOCK_VCA, PANEL_ENC_VALUES + 1) < 0
          && panel_patch_cable(PANEL_AT_NEW, 0, PANEL_ENC_VALUES) < 0 && panel_patch_cable(PANEL_AT_BLOCK, DRONE_BLOCK_VCO, PANEL_ENC_KIND) < 0);
    check("a cable's amount after its knob's steps: to the left it is negative, it stops at -100 and 100",
          panel_amount_turned(0, 10, 0) == 10 && panel_amount_turned(0, -15, 0) == -15 && panel_amount_turned(10, 1, 0) == 11
          && panel_amount_turned(90, 45, 0) == 100 && panel_amount_turned(-90, -1000, 0) == -100);
    check("with the snap key: each click to the next of -100, -50, 0, 50, 100 that way",
          panel_amount_turned(0, 1, 1) == 50 && panel_amount_turned(37, 1, 1) == 50 && panel_amount_turned(37, -1, 1) == 0
          && panel_amount_turned(50, 1, 1) == 100 && panel_amount_turned(-20, -1, 1) == -50 && panel_amount_turned(-20, 1, 1) == 0
          && panel_amount_turned(-50, -1, 1) == -100 && panel_amount_turned(100, 1, 1) == 100 && panel_amount_turned(0, -3, 1) == -100
          && panel_amount_turned(13, 2, 1) == 100 && panel_amount_turned(13, 0, 1) == 13);
    /* ---- the play page ---- */
    {
        panel_t play = { .page = PANEL_PLAY };
        uint32_t play_channel = 2;
        panel_glo_key(&play);
        check("the GLO key: from the play page into the end of the chain, on the mixer", play.page == PANEL_MIXER);
        panel_eoc_select(&play, &play_channel, 9);
        check("SELECT there stops at the compressor: the play page is not its page", play.page == PANEL_COMP);
        panel_glo_key(&play);
        check("the GLO key again: back on the play page", play.page == PANEL_PLAY);
        play.page = PANEL_REVERB;
        panel_home_key(&play);
        check("HOME in the end of the chain: the play page, the selected OP's", play.page == PANEL_PLAY);
        panel_glo_key(&play);
        check("and GLO after it: the module open then, as from GLO", play.page == PANEL_REVERB);
        play.page = PANEL_CHOP;
        panel_home_key(&play);
        check("HOME on a disruptor's page: the play page", play.page == PANEL_PLAY);
        play.page = PANEL_BANK;
        panel_home_key(&play);
        check("HOME on the bank's page: the play page", play.page == PANEL_PLAY);
        panel_home_key(&play);
        check("HOME on the play page: it stays", play.page == PANEL_PLAY);

        {
            uint32_t turned_ms = 0;
            check("no click of SELECT: no step, and the time of the last click stays", panel_freq_steps(0, 5000, &turned_ms) == 0 && turned_ms == 0);
            check("a very slow click of SELECT: the smallest step, 1/128 of a semitone",
                  panel_freq_steps(1, 5000, &turned_ms) == 1 && turned_ms == 5000 && panel_freq_steps(-1, 5250, &turned_ms) == -1);
            check("faster: 2 steps a click from 100 ms a click, 8 from 50 ms, 32 from 25 ms, a semitone from 15 ms",
                  panel_freq_steps(1, 5350, &turned_ms) == 2 && panel_freq_steps(-1, 5400, &turned_ms) == -8
                  && panel_freq_steps(1, 5425, &turned_ms) == 32 && panel_freq_steps(2, 5455, &turned_ms) == 2 * 128);
            check("the fastest: 2 semitones a click, so the 6 clicks of a quarter turn are an octave",
                  panel_freq_steps(6, 5515, &turned_ms) == 12 * 128 && panel_freq_steps(-2, 5515, &turned_ms) == -4 * 128);
            check("then a pause: the smallest step again", panel_freq_steps(1, 6000, &turned_ms) == 1);
        }
        check("SELECT alone: the frequency moves by its steps", panel_freq_turned(5376, 1, 2, PANEL_FREQ_FREE) == 5376 + 2
              && panel_freq_turned(5376, -3, -96, PANEL_FREQ_FREE) == 5376 - 96 && panel_freq_turned(5376, 0, 0, PANEL_FREQ_FREE) == 5376);
        check("by notes: the first click goes to the nearest note that way",
              panel_freq_turned(5376 + 5, 1, 256, PANEL_FREQ_NOTES) == 5376 + 128 && panel_freq_turned(5376 + 5, -1, -1, PANEL_FREQ_NOTES) == 5376
              && panel_freq_turned(5376 + 5, 0, 0, PANEL_FREQ_NOTES) == 5376 + 5);
        check("by notes, from a note: a semitone a click at any speed", panel_freq_turned(5376, 2, 512, PANEL_FREQ_NOTES) == 5376 + 2 * 128
              && panel_freq_turned(5376, -1, -1, PANEL_FREQ_NOTES) == 5376 - 128 && panel_freq_turned(5376 + 5, -2, -2, PANEL_FREQ_NOTES) == 5376 - 128);
        check("by octaves: an octave a click, and the place between two notes stays", panel_freq_turned(5376, 1, 1, PANEL_FREQ_OCTAVES) == 5376 + 12 * 128
              && panel_freq_turned(5376 + 5, -2, -512, PANEL_FREQ_OCTAVES) == 5376 + 5 - 24 * 128);
        check("the frequency stops at its two ends", panel_freq_turned(10, -5, -40, PANEL_FREQ_FREE) == 0
              && panel_freq_turned(PLAY_FREQ_TOP - 10, 5, 40, PANEL_FREQ_FREE) == PLAY_FREQ_TOP
              && panel_freq_turned(100, -100000, -25600000, PANEL_FREQ_FREE) == 0
              && panel_freq_turned(PLAY_FREQ_TOP - 100, 100000, 25600000, PANEL_FREQ_FREE) == PLAY_FREQ_TOP
              && panel_freq_turned(5, -3, -3, PANEL_FREQ_NOTES) == 0 && panel_freq_turned(PLAY_FREQ_TOP - 5, 3, 3, PANEL_FREQ_NOTES) == PLAY_FREQ_TOP);
        check("an octave that does not fit is not taken; the ones before it are", panel_freq_turned(100, -1, -1, PANEL_FREQ_OCTAVES) == 100
              && panel_freq_turned(PLAY_FREQ_TOP - 100, 2, 2, PANEL_FREQ_OCTAVES) == PLAY_FREQ_TOP - 100
              && panel_freq_turned(5376, -4, -4, PANEL_FREQ_OCTAVES) == 5376 - 36 * 128);
        {   /* the howl's PITCH turns as the frequency does, over its own range: 0 .. 6144 in 1/128 semitone, 3072 the voice's FREQ (DRONE_HOWL_PITCH_TOP) */
            const uint32_t top = DRONE_HOWL_PITCH_TOP, middle = DRONE_HOWL_PITCH_MIDDLE * 128u;
            check("the howl's PITCH goes from 0 to 6144 in 1/128 semitone, the voice's FREQ in the middle", top == 6144u && middle == 3072u);
            check("the frequency's turn is the same turn with its own top", panel_pitch_turned(5376, PLAY_FREQ_TOP, 3, 96, PANEL_FREQ_FREE) == panel_freq_turned(5376, 3, 96, PANEL_FREQ_FREE)
                  && panel_pitch_turned(5376 + 5, PLAY_FREQ_TOP, 1, 256, PANEL_FREQ_NOTES) == panel_freq_turned(5376 + 5, 1, 256, PANEL_FREQ_NOTES)
                  && panel_pitch_turned(5376, PLAY_FREQ_TOP, -2, -512, PANEL_FREQ_OCTAVES) == panel_freq_turned(5376, -2, -512, PANEL_FREQ_OCTAVES));
            check("PITCH: a slow click is 1/128 of a semitone, a fast one up to 2 semitones", panel_pitch_turned(middle, top, 1, 1, PANEL_FREQ_FREE) == middle + 1
                  && panel_pitch_turned(middle, top, -1, -1, PANEL_FREQ_FREE) == middle - 1 && panel_pitch_turned(middle, top, 3, 3 * 256, PANEL_FREQ_FREE) == middle + 6 * 128);
            check("PITCH by notes (OCT- held): the first click goes to the whole semitone that way, then a semitone a click",
                  panel_pitch_turned(middle + 40, top, 1, 1, PANEL_FREQ_NOTES) == middle + 128 && panel_pitch_turned(middle + 40, top, -1, -1, PANEL_FREQ_NOTES) == middle
                  && panel_pitch_turned(middle, top, 2, 2, PANEL_FREQ_NOTES) == middle + 2 * 128 && panel_pitch_turned(middle + 40, top, 0, 0, PANEL_FREQ_NOTES) == middle + 40);
            check("PITCH by octaves (OCT+ held): an octave a click, and the fine stays", panel_pitch_turned(middle + 40, top, 1, 1, PANEL_FREQ_OCTAVES) == middle + 40 + 12 * 128
                  && panel_pitch_turned(middle + 40, top, -2, -2, PANEL_FREQ_OCTAVES) == middle + 40 - 24 * 128
                  && panel_pitch_turned(middle + 40, top, 2, 2, PANEL_FREQ_OCTAVES) == middle + 40 + 12 * 128);
            check("PITCH stops at 0 and at 6144, in every way of turning", panel_pitch_turned(10, top, -5, -40, PANEL_FREQ_FREE) == 0 && panel_pitch_turned(top - 10, top, 5, 40, PANEL_FREQ_FREE) == top
                  && panel_pitch_turned(5, top, -3, -3, PANEL_FREQ_NOTES) == 0 && panel_pitch_turned(top - 5, top, 3, 3, PANEL_FREQ_NOTES) == top
                  && panel_pitch_turned(100, top, -1, -1, PANEL_FREQ_OCTAVES) == 100 && panel_pitch_turned(top - 100, top, 1, 1, PANEL_FREQ_OCTAVES) == top - 100
                  && panel_pitch_turned(top, top, 1, 256, PANEL_FREQ_FREE) == top && panel_pitch_turned(0, top, -1, -256, PANEL_FREQ_NOTES) == 0);
        }

        {   /* what each encoder holds, layer by layer (the code counts layers from 0: Kevin's layer 1 is 0), on each kind of voice. Encoders 0 SELECT, 1 ALGORITHM, 2 to 5 KNOB1 to
             * KNOB4, 6 PRESETS; -1: none. Kevin's layout (2026-12-08, D15 and D16): the style's own keys, then the loop's two on the first free keys after them (keys 3 and 4 on a voice of
             * another style, 5 and 6 on a RUNG, METAL or FORM, 6 and 7 on a BOW), and on every voice the GAIN on key 8, the band (the filter) on 9 and the VCA on 10. LINK and OWN are on
             * none; ALGORITHM is the STYLE in every layer, a BOW's SOURCE */
            enum { N = -1, F = PANEL_PLAY_FREQ, G = PANEL_PLAY_GAIN, SRC = PANEL_PLAY_BOW_SOURCE, H = PANEL_PLAY_HOWL, V = PANEL_PLAY_VCA };
#define LOOP_A(k) { N, k, H + DRONE_HOWL_MIX, H + DRONE_HOWL_PITCH, H + DRONE_HOWL_FEEDBACK, H + DRONE_HOWL_DETUNE, N }
#define LOOP_B(k) { N, k, H + DRONE_HOWL_CUTOFF, H + DRONE_HOWL_RESONANCE, H + DRONE_HOWL_FOLD, N, N }
#define NONE(k) { N, k, N, N, N, N, N }
#define FIXED(k) { N, k, N, N, G, N, N }, { N, k, PLAY_HP, PLAY_POS, N, PLAY_LP, N }, { N, k, N, N, N, V, N }
            static const int8_t held[4][PANEL_PLAY_KEYS][7] = {
                { { N, PLAY_STYLE, PLAY_TONE, PLAY_SPEED, PLAY_GRIT, N, N }, { N, PLAY_STYLE, F, N, N, N, N }, LOOP_A(PLAY_STYLE), LOOP_B(PLAY_STYLE),
                  NONE(PLAY_STYLE), NONE(PLAY_STYLE), NONE(PLAY_STYLE), FIXED(PLAY_STYLE) },
                { { N, SRC, PLAY_TONE, PLAY_SPEED, PLAY_GRIT, N, N }, { N, SRC, F, PLAY_RING, N, PLAY_BOUNCE, N }, { N, SRC, N, N, PLAY_BRIGHT, N, N },
                  { N, SRC, PLAY_STRUCTURE, PLAY_FEEDBACK, N, N, N }, { N, SRC, PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE, N }, LOOP_A(SRC), LOOP_B(SRC), FIXED(SRC) },
                { { N, PLAY_STYLE, PLAY_TONE, PLAY_SPEED, PLAY_GRIT, N, N }, { N, PLAY_STYLE, F, N, N, N, N }, NONE(PLAY_STYLE),
                  { N, PLAY_STYLE, PLAY_SOURCE1, PLAY_SOURCE2, PLAY_SOURCE3, PLAY_SOURCE4, N }, LOOP_A(PLAY_STYLE), LOOP_B(PLAY_STYLE), NONE(PLAY_STYLE), FIXED(PLAY_STYLE) },
                { { N, PLAY_STYLE, PLAY_TONE, PLAY_SPEED, PLAY_GRIT, N, N }, { N, PLAY_STYLE, F, N, N, N, N }, NONE(PLAY_STYLE), NONE(PLAY_STYLE),       /* a REED: no loop */
                  NONE(PLAY_STYLE), NONE(PLAY_STYLE), NONE(PLAY_STYLE), FIXED(PLAY_STYLE) },
            };
#undef LOOP_A
#undef LOOP_B
#undef NONE
#undef FIXED
            static const int kind_of[4] = { 0, PANEL_PLAY_BOW, PANEL_PLAY_SOURCE, PANEL_PLAY_NO_LOOP };
            static const int8_t banked_of[PLAY_NKNOB] = {
                [PLAY_TONE] = PLAY_BANKED_TONE, [PLAY_STYLE] = PLAY_BANKED_STYLE, [PLAY_GRIT] = PLAY_BANKED_GRIT, [PLAY_SPEED] = PLAY_BANKED_SPEED, [PLAY_HP] = PLAY_BANKED_HP,
                [PLAY_POS] = PLAY_BANKED_POS, [PLAY_LP] = PLAY_BANKED_LP, [PLAY_RING] = PLAY_BANKED_RING, [PLAY_BRIGHT] = PLAY_BANKED_BRIGHT, [PLAY_BOUNCE] = PLAY_BANKED_BOUNCE,
                [PLAY_STRUCTURE] = PLAY_BANKED_STRUCTURE, [PLAY_FEEDBACK] = PLAY_BANKED_FEEDBACK, [PLAY_COMB] = PLAY_BANKED_COMB, [PLAY_COMB_FREQ] = PLAY_BANKED_COMB_FREQ,
                [PLAY_CUTOFF] = PLAY_BANKED_CUTOFF, [PLAY_RESONANCE] = PLAY_BANKED_RESONANCE, [PLAY_SOURCE1] = PLAY_BANKED_SOURCE1, [PLAY_SOURCE2] = PLAY_BANKED_SOURCE2,
                [PLAY_SOURCE3] = PLAY_BANKED_SOURCE3, [PLAY_SOURCE4] = PLAY_BANKED_SOURCE4,
            };
            uint32_t kind, layer, n, ok = 1, amounts = 1, none = 1, presets = 1, source_alone = 1;
            for (kind = 0; kind < 4u; kind++)
                for (layer = 0; layer < PANEL_PLAY_KEYS; layer++)
                    for (n = 0; n < 7u; n++) {
                        int32_t knob = panel_play_knob(n, (int)layer, kind_of[kind]), banked = panel_banked(n, (int)layer, kind_of[kind]);
                        int32_t want_banked = knob == F ? PLAY_BANKED_FREQ : knob == G ? PLAY_BANKED_GAIN : knob >= 0 && knob < PLAY_NKNOB ? banked_of[knob] : -1;
                        ok &= knob == held[kind][layer][n];
                        if (knob != held[kind][layer][n])
                            printf("  kind %u layer %u encoder %u: %d, want %d\n", kind, layer, n, (int)knob, held[kind][layer][n]);
                        if (n == PANEL_ENC_MOVE)
                            presets &= banked == PLAY_BANKED_FREQ;
                        else
                            amounts &= banked == want_banked;       /* every knob with a value has its amount on the same encoder; SOURCE, the loop and the VCA (its own) have none */
                        none &= knob != PLAY_LINK && knob != PLAY_OWN && banked != PLAY_BANKED_LINK && banked != PLAY_BANKED_OWN;
                        source_alone &= knob != PANEL_PLAY_BOW_SOURCE || (kind == 1u && n == PANEL_ENC_KIND && banked < 0);
                    }
            check("the knob each encoder holds, in each of the ten layers, on each kind of voice (a BOW's, a RUNGLER's, METAL's or FORMULA's, any other)", ok);
            check("every knob with a value has its LFO amount on the same encoder (the GAIN on key 8, the band on key 9); PRESETS the FREQ's, in every layer; SOURCE has no amount", amounts && presets);
            check("LINK and OWN: no encoder holds them or an amount onto them, in any layer, on any voice; SOURCE is only a BOW's ALGORITHM", none && source_alone);
            check("a BOW's SOURCE has a code of its own, past the knobs, the FREQ and the GAIN", PANEL_PLAY_BOW_SOURCE > PANEL_PLAY_GAIN && PANEL_PLAY_GAIN > PANEL_PLAY_FREQ);
            check("from OP3 (voice 2): SELF, OP1, OP2, OP4, OP5", panel_bow_source_turned(2, 0, 1) == 1 && panel_bow_source_turned(2, 1, 1) == 2
                  && panel_bow_source_turned(2, 2, 1) == 4 && panel_bow_source_turned(2, 4, 1) == 5 && panel_bow_source_turned(2, 4, -1) == 2
                  && panel_bow_source_turned(0, 0, 1) == 2 && panel_bow_source_turned(4, 4, 1) == 4 && panel_bow_source_turned(4, 0, 1) == 1);
        }
        check("the three fixed keys of every voice: the GAIN on white key 8 (note 12), the band on 9 (14), the VCA on 10 (16); the loop on the first free keys after a voice's own",
              PANEL_PLAY_GAIN_LAYER == 7 && PANEL_PLAY_BAND_LAYER == 8 && PANEL_PLAY_VCA_LAYER == 9 && PANEL_PLAY_KEYS == 10 && PANEL_PLAY_FIXED == 0x380u
              && panel_layer_key[7] == 12 && panel_layer_key[8] == 14 && panel_layer_key[9] == 16
              && panel_play_loop_layer(0) == 2 && panel_play_loop_layer(PANEL_PLAY_SOURCE) == 4 && panel_play_loop_layer(PANEL_PLAY_BOW) == 5);
        check("a voice of another style: white keys 1 and 2, the loop on 3 and 4 (notes 4 and 6), 8 to 10; 5 to 7 do nothing",
              panel_play_layers(0) == (0x0Fu | 0x380u) && panel_layer_of_keys(1u << 4, panel_play_layers(0)) == 2 && panel_layer_of_keys(1u << 6, panel_play_layers(0)) == 3
              && panel_layer_of_keys(1u << 7, panel_play_layers(0)) < 0 && panel_layer_of_keys(1u << 9, panel_play_layers(0)) < 0 && panel_layer_of_keys(1u << 11, panel_play_layers(0)) < 0
              && panel_layer_of_keys(1u << 12, panel_play_layers(0)) == 7 && panel_layer_of_keys(1u << 14, panel_play_layers(0)) == 8 && panel_layer_of_keys(1u << 16, panel_play_layers(0)) == 9
              && panel_layer_of_keys(1u << 18, panel_play_layers(0)) < 0 && panel_layer_of_keys(1u << 2 | 1u << 0, panel_play_layers(0)) == 0);
        check("their lights: its keys, the one in hand's blinks", panel_layer_lights(panel_play_layers(0), 0, 0) == (1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 12 | 1u << 14 | 1u << 16)
              && panel_layer_lights(panel_play_layers(0), 8, 1000) == (1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 12 | 1u << 16)
              && panel_layer_lights(panel_play_layers(0), 8, 512) == (1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 12 | 1u << 14 | 1u << 16));
        check("a BOW: keys 1 to 5 its own (3: its BRIGHT), the loop on 6 and 7 (notes 9 and 11); a RUNG, METAL or FORM: 1, 2 and 4, the loop on 5 and 6 (notes 7 and 9), no key 3",
              panel_play_layers(PANEL_PLAY_BOW) == (0x7Fu | 0x380u) && panel_play_layers(PANEL_PLAY_SOURCE) == (0x3Bu | 0x380u)
              && panel_layer_of_keys(1u << 4, panel_play_layers(PANEL_PLAY_BOW)) == 2 && panel_layer_of_keys(1u << 9, panel_play_layers(PANEL_PLAY_BOW)) == 5
              && panel_layer_of_keys(1u << 11, panel_play_layers(PANEL_PLAY_BOW)) == 6 && panel_layer_of_keys(1u << 4, panel_play_layers(PANEL_PLAY_SOURCE)) < 0
              && panel_layer_of_keys(1u << 7, panel_play_layers(PANEL_PLAY_SOURCE)) == 4 && panel_layer_of_keys(1u << 9, panel_play_layers(PANEL_PLAY_SOURCE)) == 5
              && panel_layer_of_keys(1u << 11, panel_play_layers(PANEL_PLAY_SOURCE)) < 0 && panel_layer_of_keys(1u << 7, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) == PANEL_BANK_TRIG
              && panel_layer_of_keys(1u << 9, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) < 0
              && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), 0, 0) == (1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 7));
        check("a REED has no loop (Kevin, 2026-12-15): white keys 1, 2 and 8 to 10 alone; keys 3 and 4 do nothing, and a voice that becomes a REED with one of them open shows the first",
              panel_play_kind(STYLE_REED) == PANEL_PLAY_NO_LOOP && panel_play_kind(STYLE_FLOOR) == 0 && panel_play_kind(STYLE_GROWL) == 0
              && panel_play_layers(PANEL_PLAY_NO_LOOP) == (0x03u | 0x380u) && panel_layer_of_keys(1u << 4, panel_play_layers(PANEL_PLAY_NO_LOOP)) < 0
              && panel_layer_of_keys(1u << 6, panel_play_layers(PANEL_PLAY_NO_LOOP)) < 0 && panel_play_layer_in(2, PANEL_PLAY_NO_LOOP) == 0 && panel_play_layer_in(3, PANEL_PLAY_NO_LOOP) == 0
              && panel_play_layer_in(8, PANEL_PLAY_NO_LOOP) == 8);
        check("a voice whose style has no such layer shows the first; the fixed three are kept on every voice",
              panel_play_layer_in(3, 0) == 3 && panel_play_layer_in(3, PANEL_PLAY_BOW) == 3 && panel_play_layer_in(5, PANEL_PLAY_SOURCE) == 5 && panel_play_layer_in(6, PANEL_PLAY_SOURCE) == 0
              && panel_play_layer_in(4, 0) == 0 && panel_play_layer_in(2, PANEL_PLAY_SOURCE) == 0 && panel_play_layer_in(6, PANEL_PLAY_BOW) == 6
              && panel_play_layer_in(8, 0) == 8 && panel_play_layer_in(9, PANEL_PLAY_SOURCE) == 9 && panel_play_layer_in(10, PANEL_PLAY_BOW) == 0 && panel_play_layer_in(1, 0) == 1);
        {   /* GLASS (Kevin, 2026-12-21): no HOWL, and its feedback cable's knobs on white keys 3 and 4, where the howl's two keys were: TIME, FILTER, CUTOFF, RESONANCE on key 3 (FILTER since
             * Macro Craft's Draft 49: "let me set the feedback filter form wasp, to latter"), POLARITY on KNOB1 of key 4, its three other knobs empty */
            static const int32_t want[2][4] = { { DRONE_FB_KNOB_TIME, DRONE_FB_KNOB_FILTER, DRONE_FB_KNOB_CUTOFF, DRONE_FB_KNOB_RESONANCE }, { DRONE_FB_KNOB_POLARITY, -1, -1, -1 } };
            const int glass = panel_play_kind(STYLE_GLASS);
            uint32_t n, layer, codes = 1, keys = 1, banked = 1, others = 1;
            for (n = 0; n < DRONE_FB_NKNOB; n++)
                codes &= panel_play_fb(PANEL_PLAY_FB + (int32_t)n) == (int32_t)n && panel_play_design(PANEL_PLAY_FB + (int32_t)n) < 0 && panel_play_howl(PANEL_PLAY_FB + (int32_t)n) < 0
                         && PANEL_PLAY_FB + (int32_t)n != PANEL_PLAY_VCA;
            check("the cable's five have codes of their own, past the designed knobs, one for each", codes && PANEL_PLAY_FB == PANEL_PLAY_DESIGN + (int32_t)DESIGN_SLOTS
                  && panel_play_fb(PANEL_PLAY_FB - 1) < 0 && panel_play_fb(PANEL_PLAY_FB + (int32_t)DRONE_FB_NKNOB) < 0 && panel_play_fb(PLAY_TONE) < 0);
            check("a GLASS is its own kind: no loop, and the cable's knobs", glass == (PANEL_PLAY_NO_LOOP | PANEL_PLAY_CABLE) && panel_play_kind(STYLE_REED) == PANEL_PLAY_NO_LOOP
                  && panel_play_kind(STYLE_GROWL) == 0 && panel_play_kind(STYLE_FLOOR) == 0);
            check("its layers: white keys 1 to 4, and 8 to 10 (notes 0, 2, 4, 6, 12, 14, 16)",
                  panel_play_layers(glass) == (0x0Fu | 0x380u) && panel_layer_of_keys(1u << 4, panel_play_layers(glass)) == 2 && panel_layer_of_keys(1u << 6, panel_play_layers(glass)) == 3
                  && panel_layer_of_keys(1u << 7, panel_play_layers(glass)) < 0 && panel_voice_layers(glass, 0) == panel_play_layers(glass));
            for (layer = 0; layer < 2u; layer++)
                for (n = 0; n < 4u; n++) {
                    int32_t code = want[layer][n] < 0 ? -1 : PANEL_PLAY_FB + want[layer][n];
                    keys &= panel_play_knob(PANEL_ENC_VALUES + n, PANEL_PLAY_CABLE_LAYER + (int)layer, glass) == code
                            && panel_voice_knob(PANEL_ENC_VALUES + n, PANEL_PLAY_CABLE_LAYER + (int)layer, glass, 0) == code;
                    banked &= panel_banked(PANEL_ENC_VALUES + n, PANEL_PLAY_CABLE_LAYER + (int)layer, glass) < 0 && panel_voice_banked(PANEL_ENC_VALUES + n, PANEL_PLAY_CABLE_LAYER + (int)layer, glass, 0) < 0;
                }
            for (n = 0; n < 4u; n++)
                for (layer = 0; layer < PANEL_PLAY_KEYS; layer++)       /* no other kind has them anywhere */
                    others &= panel_play_fb(panel_play_knob(PANEL_ENC_VALUES + n, (int)layer, 0)) < 0 && panel_play_fb(panel_play_knob(PANEL_ENC_VALUES + n, (int)layer, PANEL_PLAY_BOW)) < 0
                              && panel_play_fb(panel_play_knob(PANEL_ENC_VALUES + n, (int)layer, PANEL_PLAY_SOURCE)) < 0
                              && panel_play_fb(panel_play_knob(PANEL_ENC_VALUES + n, (int)layer, PANEL_PLAY_NO_LOOP)) < 0
                              && (layer == PANEL_PLAY_CABLE_LAYER || layer == PANEL_PLAY_CABLE_LAYER + 1u || panel_play_fb(panel_play_knob(PANEL_ENC_VALUES + n, (int)layer, glass)) < 0);
            check("white key 3 on a GLASS: TIME, FILTER, CUTOFF, RESONANCE; white key 4: POLARITY and three empty knobs; ALGORITHM its STYLE, PRESETS the FREQ's amount", keys
                  && PANEL_PLAY_CABLE_LAYER == 2 && panel_play_knob(PANEL_ENC_KIND, PANEL_PLAY_CABLE_LAYER, glass) == PLAY_STYLE && panel_play_knob(PANEL_ENC_KIND, 3, glass) == PLAY_STYLE
                  && panel_banked(PANEL_ENC_MOVE, PANEL_PLAY_CABLE_LAYER, glass) == PLAY_BANKED_FREQ && panel_banked(PANEL_ENC_KIND, PANEL_PLAY_CABLE_LAYER, glass) == PLAY_BANKED_STYLE);
            check("their cables are the voice's own (fb_mod), not a PLAY_BANKED_ place, as the VCA's", banked);
            check("no other style has them, on any key", others);
            check("FILTER: a list, a click a stop whatever the click's size, OFF to WASP and no further", panel_fb_filter_turned(0, 1) == 1 && panel_fb_filter_turned(1, 1) == 2
                  && panel_fb_filter_turned(2, -1) == 1 && panel_fb_filter_turned(4, 1) == 4 && panel_fb_filter_turned(0, -1) == 0 && panel_fb_filter_turned(1, 2) == 3
                  && panel_fb_filter_turned(9, 0) == 4 && panel_fb_filter_turned(3, 0) == 3);
            check("a voice on white key 3 whose style changes: from GLASS to GROWL it is the howl's first layer, to REED the first; from GROWL's howl to GLASS the cable's",
                  panel_voice_layer_in(2, panel_play_kind(STYLE_GROWL), 0) == 2 && panel_voice_layer_in(2, panel_play_kind(STYLE_REED), 0) == 0
                  && panel_voice_layer_in(2, glass, 0) == 2 && panel_voice_layer_in(3, glass, 0) == 3 && panel_voice_layer_in(4, glass, 0) == 0 && panel_play_layer_in(9, glass) == 9);
            check("TIME turns as FREQ does: a fine step a click slow, the speed's steps fast, 1/16 frame each",
                  panel_fb_time_turned(256, 1, 1, 0) == 257 && panel_fb_time_turned(256, -1, -1, 0) == 255 && panel_fb_time_turned(256, 2, 64, 0) == 320
                  && panel_fb_time_turned(256, 1, 256, 0) == 512);
            check("OCT- held: to the next whole frame that way, then a frame a click", panel_fb_time_turned(260, 1, 1, 1) == 272 && panel_fb_time_turned(260, -1, -1, 1) == 256
                  && panel_fb_time_turned(256, 2, 2, 1) == 288 && panel_fb_time_turned(256, -1, -1, 1) == 240 && panel_fb_time_turned(256, 0, 0, 1) == 256);
            check("TIME stops at 0 (0.36 ms) and 4095 (6.1 ms), every way", panel_fb_time_turned(5, -3, -40, 0) == 0 && panel_fb_time_turned(4090, 3, 40, 0) == DRONE_FB_TIME_TOP
                  && panel_fb_time_turned(3, -1, -1, 1) == 0 && panel_fb_time_turned(4090, 1, 1, 1) == DRONE_FB_TIME_TOP && panel_fb_time_turned(4095, 1, 1, 1) == DRONE_FB_TIME_TOP
                  && panel_fb_time_turned(4095, -1, -1, 1) == 4080 && panel_fb_time_turned(60000, 0, 0, 0) == DRONE_FB_TIME_TOP && DRONE_FB_TIME_TOP == 4095u);
            check("POLARITY: a click right is - INVERTED, a click left +, whatever the click's size; none, as it was",
                  panel_fb_polarity_turned(0, 1) == 1 && panel_fb_polarity_turned(0, 9) == 1 && panel_fb_polarity_turned(1, 1) == 1 && panel_fb_polarity_turned(1, -1) == 0
                  && panel_fb_polarity_turned(1, -7) == 0 && panel_fb_polarity_turned(0, -1) == 0 && panel_fb_polarity_turned(1, 0) == 1 && panel_fb_polarity_turned(0, 0) == 0);
            check("CUTOFF and RESONANCE turn as the howl's (4 a click) and stop at 0 and 127; CUTOFF starts at 100 (2 kHz, heard with a FILTER)",
                  drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].per_click == drone_howl_spec[DRONE_HOWL_CUTOFF].per_click && drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].top == 127
                  && drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].start == 100 && drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE].per_click == drone_howl_spec[DRONE_HOWL_RESONANCE].per_click
                  && param_turned(&drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF], 125, 3) == 127 && param_turned(&drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE], 2, -3) == 0);
        }
        {   /* the loop (the howl): on each kind its two layers; no LFO amount onto them; ALGORITHM is still the STYLE (a BOW's SOURCE) and PRESETS the FREQ's amount */
            uint32_t n, codes = 1;
            for (n = 0; n < DRONE_HOWL_NPARAM; n++)
                codes &= panel_play_howl(PANEL_PLAY_HOWL + (int32_t)n) == (int32_t)n;
            check("the howl's values have codes of their own, past a BOW's SOURCE, one for each", codes && PANEL_PLAY_HOWL > PANEL_PLAY_BOW_SOURCE && panel_play_howl(PANEL_PLAY_HOWL - 1) < 0
                  && panel_play_howl(PANEL_PLAY_HOWL + DRONE_HOWL_NPARAM) < 0 && panel_play_howl(PLAY_TONE) < 0);
            check("on the kick's page and its sequencer's, keys 9 and 11 still hit the kick", panel_kick_hit(1u << 9, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS))
                  && panel_kick_hit(1u << 11, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS)) && panel_layer_of_keys(1u << 9, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) < 0);
        }
        {   /* a designed voice (Kevin, 2026-12-07: "if not done in craft, it's not showing in the fm1 app"): its design's keys and knobs alone (its loop too: no raw loop
             * layer, Kevin's D16), and the three fixed keys of every voice, the GAIN, the band and the VCA on white keys 8 to 10, which no design takes */
            enum { D = PANEL_PLAY_DESIGN };
            static const design_t design = { .designed = 0x7ull | 0xF0ull | 1ull << 40, .freq_slot = 0 };       /* key 1 FREQ and two, key 2 four, key 11 one */
            static const design_t on_defaults = { .designed = 1ull << 36 | 1ull << 32, .freq_slot = DESIGN_NO_SLOT };  /* key 10 KNOB1 and key 9 KNOB1, which the converter refuses: the defaults stay */
            static const int kinds[3] = { 0, PANEL_PLAY_BOW, PANEL_PLAY_SOURCE };
            static const int32_t want[3][4] = { { PANEL_PLAY_FREQ, D + 1, D + 2, -1 }, { D + 4, D + 5, D + 6, D + 7 }, { D + 40, -1, -1, -1 } };
            static const int layer_of[3] = { 0, 1, 10 };
            uint32_t layers = panel_voice_layers(0, &design), k, n, e, held_ok = 1, empty = 1, none = 1, same = 1, codes = 1, cabled = 1;
            int layer;
            check("its layers: the keys its design has knobs on (white keys 1, 2 and 11), and the three fixed, white keys 8 to 10", panel_design_keys(&design) == (1u << 0 | 1u << 1 | 1u << 10)
                  && layers == (1u << 0 | 1u << 1 | 1u << 10 | PANEL_PLAY_FIXED) && panel_voice_layers(PANEL_PLAY_BOW, &design) == layers);
            check("white key 11 (note 18) is its layer 11; white keys 3, 4, 6 and 7 (notes 4, 6, 9 and 11) are no layer of it: no raw loop; 8 to 10 are", panel_layer_of_keys(1u << 18, layers) == 10
                  && panel_layer_of_keys(1u << 4, layers) < 0 && panel_layer_of_keys(1u << 6, layers) < 0 && panel_layer_of_keys(1u << 9, layers) < 0 && panel_layer_of_keys(1u << 11, layers) < 0
                  && panel_layer_of_keys(1u << 12, layers) == 7 && panel_layer_of_keys(1u << 16, layers) == 9 && panel_layer_of_keys(1u << 2, layers) == 1);
            check("its keys are lit, the one in hand's blinks", panel_layer_lights(layers, 0, 0) == (1u << 0 | 1u << 2 | 1u << 12 | 1u << 14 | 1u << 16 | 1u << 18)
                  && panel_layer_lights(layers, 10, 1000) == (1u << 0 | 1u << 2 | 1u << 12 | 1u << 14 | 1u << 16));
            for (k = 0; k < 3u; k++)
                for (n = 0; n < 4u; n++) {
                    int32_t banked = panel_voice_banked(PANEL_ENC_VALUES + n, layer_of[k], 0, &design);
                    held_ok &= panel_voice_knob(PANEL_ENC_VALUES + n, layer_of[k], 0, &design) == want[k][n];
                    cabled &= want[k][n] == PANEL_PLAY_FREQ ? banked == PLAY_BANKED_FREQ && panel_banked_design(banked) < 0
                            : want[k][n] < 0 ? banked < 0 : banked == PANEL_BANKED_DESIGN + want[k][n] - D && panel_banked_design(banked) == want[k][n] - D;
                }
            check("each designed knob on its key: the FREQ knob the voice's FREQ, the others their slot; a knob it does not design is empty", held_ok);
            for (layer = 0; layer < (int)PANEL_LAYER_KEYS; layer++)
                for (n = 0; n < 4u; n++) {
                    int32_t knob = panel_voice_knob(PANEL_ENC_VALUES + n, layer, 0, &design);
                    if (PANEL_PLAY_FIXED >> layer & 1u) {       /* a fixed key, as on every voice: its knobs and the LFOs' amounts onto them */
                        empty &= knob == panel_play_knob(PANEL_ENC_VALUES + n, layer, 0) && panel_voice_banked(PANEL_ENC_VALUES + n, layer, 0, &design) == panel_banked(PANEL_ENC_VALUES + n, layer, 0);
                        continue;
                    }
                    if (layer != 0 && layer != 1 && layer != 10)
                        empty &= knob == -1, none &= panel_voice_banked(PANEL_ENC_VALUES + n, layer, 0, &design) < 0;
                }
            check("no usual control but the fixed three: TONE, the raw loop and the rest are on no key; the GAIN (and its amount) on 8, the band on 9, the VCA on 10",
                  empty && panel_voice_knob(PANEL_ENC_VALUES, PANEL_PLAY_BAND_LAYER, 0, &design) == PLAY_HP && panel_voice_knob(PANEL_ENC_VALUES + 3u, PANEL_PLAY_BAND_LAYER, 0, &design) == PLAY_LP
                  && panel_voice_banked(PANEL_ENC_VALUES + 1u, PANEL_PLAY_BAND_LAYER, 0, &design) == PLAY_BANKED_POS
                  && panel_voice_knob(PANEL_ENC_VALUES + 2u, PANEL_PLAY_GAIN_LAYER, 0, &design) == PANEL_PLAY_GAIN && panel_voice_banked(PANEL_ENC_VALUES + 2u, PANEL_PLAY_GAIN_LAYER, 0, &design) == PLAY_BANKED_GAIN
                  && panel_voice_knob(PANEL_ENC_VALUES, 2, 0, &design) == -1 && panel_voice_knob(PANEL_ENC_VALUES, 5, 0, &design) == -1
                  && panel_voice_knob(PANEL_ENC_VALUES + 3u, PANEL_PLAY_VCA_LAYER, 0, &design) == PANEL_PLAY_VCA);
            check("the LFO key held (Kevin, 2026-12-17: \"A knob is a global function ... the lfo and the envelope\"): a designed knob is its own cables' (PANEL_BANKED_DESIGN + its slot), "
                  "the FREQ knob the FREQ's amounts (Kevin: \"every knob the same\"; the ones PRESETS sets, as KNOB1 of layer 2 on a voice with no design), an empty knob none", cabled && none);
            check("a designed knob's code is past the VCA's (PLAY_NBANKED) and every PLAY_BANKED_ place", PANEL_BANKED_DESIGN > PLAY_NBANKED && panel_banked_design(PANEL_BANKED_DESIGN - 1) < 0
                  && panel_banked_design(PANEL_BANKED_DESIGN + (int32_t)DESIGN_SLOTS) < 0 && panel_banked_design(-1) < 0 && panel_banked_design(PLAY_BANKED_TONE) < 0
                  && panel_banked_design(PANEL_BANKED_DESIGN + 63) == 63);
            for (layer = 0; layer < (int)PANEL_LAYER_KEYS; layer++)
                same &= panel_voice_knob(PANEL_ENC_KIND, layer, 0, &design) == PLAY_STYLE && panel_voice_banked(PANEL_ENC_KIND, layer, 0, &design) == PLAY_BANKED_STYLE
                        && panel_voice_banked(PANEL_ENC_MOVE, layer, 0, &design) == PLAY_BANKED_FREQ && panel_voice_knob(PANEL_ENC_MOVE, layer, 0, &design) < 0
                        && panel_voice_knob(0, layer, 0, &design) < 0;
            check("ALGORITHM is its STYLE and PRESETS the FREQ's amount, as on every voice", same);
            check("the fixed three are the same on every voice (Kevin: \"100% the same across all voices\"): a knob a design has on keys 9 and 10 is left out, the band and the VCA stay",
                  panel_voice_layers(0, &on_defaults) == PANEL_PLAY_FIXED
                  && panel_voice_knob(PANEL_ENC_VALUES, PANEL_PLAY_VCA_LAYER, 0, &on_defaults) == -1 && panel_voice_knob(PANEL_ENC_VALUES + 3u, PANEL_PLAY_VCA_LAYER, 0, &on_defaults) == PANEL_PLAY_VCA
                  && panel_voice_knob(PANEL_ENC_VALUES, PANEL_PLAY_BAND_LAYER, 0, &on_defaults) == PLAY_HP && panel_voice_knob(PANEL_ENC_VALUES + 3u, PANEL_PLAY_BAND_LAYER, 0, &on_defaults) == PLAY_LP
                  && panel_voice_banked(PANEL_ENC_VALUES + 3u, PANEL_PLAY_BAND_LAYER, 0, &on_defaults) == PLAY_BANKED_LP
                  && panel_voice_knob(PANEL_ENC_VALUES + 2u, PANEL_PLAY_GAIN_LAYER, 0, &on_defaults) == PANEL_PLAY_GAIN);
            check("the layer in hand: one the voice has, or its first", panel_voice_layer_in(10, 0, &design) == 10 && panel_voice_layer_in(3, 0, &design) == 0
                  && panel_voice_layer_in(2, 0, &design) == 0 && panel_voice_layer_in(8, 0, &design) == 8
                  && panel_voice_layer_in(6, 0, &design) == 0 && panel_voice_layer_in(0, 0, &on_defaults) == 7 && panel_voice_layer_in(20, 0, &on_defaults) == 7);
            for (k = 0, same = 1; k < 3u; k++) {
                same &= panel_voice_layers(kinds[k], 0) == panel_play_layers(kinds[k]);
                for (layer = 0; layer < (int)PANEL_LAYER_KEYS; layer++) {
                    same &= panel_voice_layer_in((uint32_t)layer, kinds[k], 0) == panel_play_layer_in((uint32_t)layer, kinds[k]);
                    for (e = 0; e < 7u; e++)
                        same &= panel_voice_knob(e, layer, kinds[k], 0) == panel_play_knob(e, layer, kinds[k]) && panel_voice_banked(e, layer, kinds[k], 0) == panel_banked(e, layer, kinds[k]);
                }
            }
            check("a voice with no design: its keys, knobs and amounts as before", same);
            for (n = 0; n < DESIGN_SLOTS; n++)
                codes &= panel_play_design(D + (int32_t)n) == (int32_t)n && panel_play_howl(D + (int32_t)n) < 0;
            check("each slot has a code of its own, past the VCA's", codes && D == PANEL_PLAY_VCA + 1 && panel_play_design(PANEL_PLAY_VCA) < 0
                  && panel_play_design(D + (int32_t)DESIGN_SLOTS) < 0 && panel_play_design(PLAY_TONE) < 0 && panel_play_design(PANEL_PLAY_FREQ) < 0);
            {   /* Kevin's FLOOR, from his Macro Craft design (tools/designs/floor.json): button 1 "Sound" FREQ, GRIT, MOV, STRS; button 2 "Feedback" FBK, GRIT, POL, MODE (his design of 2026-12-11); and the five defaults */
                const design_t *floor = style_design(STYLE_FLOOR);
                static const int32_t kevin[2][4] = { { PANEL_PLAY_FREQ, D + 1, D + 2, D + 3 }, { D + 4, D + 5, D + 6, D + 7 } };
                static const char *const names[2][4] = { { "FREQ", "GRIT", "MOV", "STRS" }, { "FBK", "GRIT", "POL", "MODE" } };
                uint32_t key, kevin_ok = floor != 0;
                for (key = 0; key < 2u && floor; key++)
                    for (n = 0; n < 4u; n++)
                        kevin_ok &= panel_voice_knob(PANEL_ENC_VALUES + n, (int)key, 0, floor) == kevin[key][n] && !strcmp(floor->knob_name[key * 4u + n], names[key][n]);
                check("Kevin's FLOOR: white key 1 FREQ, GRIT, MOV, STRS; white key 2 FBK, GRIT, POL, MODE; 8 the GAIN, 9 the band, 10 the VCA; no other key (its loop is its design's)", kevin_ok
                      && panel_voice_layers(0, floor) == (1u << 0 | 1u << 1 | PANEL_PLAY_FIXED) && panel_voice_knob(PANEL_ENC_VALUES, PANEL_PLAY_BAND_LAYER, 0, floor) == PLAY_HP
                      && !strcmp(floor->key_name[0], "SOUND") && !strcmp(floor->key_name[1], "FEEDBACK")
                      && panel_voice_knob(PANEL_ENC_VALUES + 3u, PANEL_PLAY_VCA_LAYER, 0, floor) == PANEL_PLAY_VCA && panel_voice_knob(PANEL_ENC_VALUES + 2u, PANEL_PLAY_GAIN_LAYER, 0, floor) == PANEL_PLAY_GAIN);
            }
            {   /* a switch (Kevin, 2026-12-11: "rotate left value 1, rotate right value 2, no percent"): his FLOOR's POL and MODE (slots 6 and 7) alone; a click to the left is place 0, to the right 127, whatever
                 * the click's size and wherever the knob was, and a switch is a knob of the design (it is turned by the design's slot) */
                const design_t *floor = style_design(STYLE_FLOOR);
                int32_t click;
                uint32_t slot, only = floor != 0, ends = 1;
                for (slot = 0; slot < DESIGN_SLOTS && floor; slot++)
                    only &= design_is_switch(floor, slot) == (slot == 6u || slot == 7u);
                for (click = 1; click <= 64; click++)
                    ends &= panel_switch_turned(floor, 6, 127, -click) == 0 && panel_switch_turned(floor, 7, 0, click) == 127;
                check("Kevin's FLOOR has two switches, POL and MODE, and no other knob is one; a click left is place 0, a click right 127, whatever its size", only && ends);
            }
            {   /* Kevin's GLASS (2026-12-21, tools/designs/glass.json): white key 1 "OSC" FRQ (the voice's FREQ), LP, RES, SHP; key 2 "LFO" FRQ and three knobs with no name; key 3 "FBK" TIME, LP,
                 * RES, POL; 8 to 10 as on every voice, and no other key: key 4, which holds a GLASS's POLARITY when it has no design, is no layer. The LFO key or the ENV key held, each designed knob
                 * is its own cables' (its FREQ knob the FREQ's amounts): three a knob, a fourth refused, their LFOs and envelopes in use. SHP and POL are its switches */
                const design_t *glass = style_design(STYLE_GLASS);
                const int kind = panel_play_kind(STYLE_GLASS);
                play_voice_t voice;
                uint32_t key, slot, knobs = glass != 0, banked = glass != 0, cables = glass != 0, switches = glass != 0;
                play_voice_start(&voice, 2);
                voice.knob[PLAY_STYLE] = STYLE_GLASS;
                for (key = 0; key < 3u && glass; key++)
                    for (n = 0; n < 4u; n++) {
                        int32_t code = panel_voice_banked(PANEL_ENC_VALUES + n, (int)key, kind, glass);
                        slot = key * 4u + n;
                        knobs &= panel_voice_knob(PANEL_ENC_VALUES + n, (int)key, kind, glass) == (slot ? D + (int32_t)slot : PANEL_PLAY_FREQ);
                        banked &= code == (slot ? PANEL_BANKED_DESIGN + (int32_t)slot : PLAY_BANKED_FREQ);
                        if (slot && panel_banked_design(code) == (int32_t)slot)
                            cables &= knob_mod_set(voice.design_mod[slot], KNOB_FROM_LFO + 3u, 20) && knob_mod_set(voice.design_mod[slot], KNOB_FROM_ENV + 7u, -60)
                                      && knob_mod_set(voice.design_mod[slot], KNOB_FROM_LFO + 5u, 100) && !knob_mod_set(voice.design_mod[slot], KNOB_FROM_LFO + 6u, 50)
                                      && !knob_mod_set(voice.design_mod[slot], KNOB_FROM_ENV + 1u, 50);
                    }
                for (slot = 0; slot < DESIGN_SLOTS && glass; slot++)
                    switches &= design_is_switch(glass, slot) == (slot == 3u || slot == 11u);
                check("Kevin's GLASS: white key 1 FREQ and three designed knobs, key 2 four, key 3 four; 8 the GAIN, 9 the band, 10 the VCA; no other key (key 4 is no layer, the layer in hand goes to key 1)",
                      knobs && glass && panel_voice_layers(kind, glass) == (1u << 0 | 1u << 1 | 1u << 2 | PANEL_PLAY_FIXED) && panel_voice_layer_in(3, kind, glass) == 0
                      && panel_voice_layer_in(2, kind, glass) == 2 && panel_voice_knob(PANEL_ENC_VALUES, 3, kind, glass) < 0
                      && panel_voice_knob(PANEL_ENC_VALUES, PANEL_PLAY_BAND_LAYER, kind, glass) == PLAY_HP && panel_voice_knob(PANEL_ENC_VALUES + 3u, PANEL_PLAY_VCA_LAYER, kind, glass) == PANEL_PLAY_VCA
                      && panel_voice_knob(PANEL_ENC_VALUES + 2u, PANEL_PLAY_GAIN_LAYER, kind, glass) == PANEL_PLAY_GAIN && !strcmp(glass->key_name[0], "OSC") && !strcmp(glass->key_name[1], "LFO")
                      && !strcmp(glass->key_name[2], "FBK") && !glass->key_name[3][0]);
                check("... the LFO key held: each designed knob is its own cables' (PANEL_BANKED_DESIGN + its slot), its FREQ knob the FREQ's amounts", banked);
                check("... each of its eleven knobs takes three cables, LFOs and envelopes mixed, a fourth refused ('3 MAX'); the voice's cables in use, its LFOs 3 and 5 and its envelope 7, and moved by the engine",
                      cables && (play_voice_sources(&voice) >> KNOB_FROM_LFO & ((1u << DRONE_BANK_LFOS) - 1u)) == (1u << 3 | 1u << 5)
                      && (play_voice_sources(&voice) >> KNOB_FROM_ENV & ((1u << DRONE_ENVS) - 1u)) == 1u << 7
                      && play_voice_cabled(&voice));
                check("... its switches: SHP (the wave) and POL, no other knob", switches);
            }
            {   /* the FREQ knob of a design stays within its range, freq_left .. freq_right, as Macro Craft's knob does (Kevin's D19, 2026-12-08) */
                static const design_t ranged = { .designed = 1ull, .freq_slot = 0, .freq_left = 435, .freq_right = 8832 };
                static const design_t no_freq = { .designed = 1ull, .freq_slot = DESIGN_NO_SLOT };
                uint32_t low = 9, high = 9, f, ok = 1;
                panel_freq_range(&ranged, &low, &high);
                check("its range: freq_left .. freq_right; a design with no FREQ knob, or none, the whole 0 .. PLAY_FREQ_TOP", low == 435u && high == 8832u
                      && (panel_freq_range(&no_freq, &low, &high), low == 0u && high == PLAY_FREQ_TOP) && (panel_freq_range(0, &low, &high), low == 0u && high == PLAY_FREQ_TOP));
                check("a slow turn: a step; a fast one stops at the end, up and down", panel_freq_turned_within(5000, 435, 8832, 1, 1, PANEL_FREQ_FREE) == 5001
                      && panel_freq_turned_within(8700, 435, 8832, 6, 6 * 256, PANEL_FREQ_FREE) == 8832 && panel_freq_turned_within(600, 435, 8832, -6, -6 * 256, PANEL_FREQ_FREE) == 435
                      && panel_freq_turned_within(8832, 435, 8832, 1, 1, PANEL_FREQ_FREE) == 8832 && panel_freq_turned_within(435, 435, 8832, -1, -1, PANEL_FREQ_FREE) == 435);
                check("OCT- (notes): a semitone a click, stopping at the ends", panel_freq_turned_within(5000, 435, 8832, 1, 1, PANEL_FREQ_NOTES) == 5120
                      && panel_freq_turned_within(500, 435, 8832, -1, -1, PANEL_FREQ_NOTES) == 435 && panel_freq_turned_within(8800, 435, 8832, 1, 1, PANEL_FREQ_NOTES) == 8832);
                check("OCT+ (octaves): an octave a click; one that does not fit in the range is not taken", panel_freq_turned_within(5000, 435, 8832, 1, 1, PANEL_FREQ_OCTAVES) == 5000 + 1536
                      && panel_freq_turned_within(7500, 435, 8832, 1, 1, PANEL_FREQ_OCTAVES) == 7500 && panel_freq_turned_within(1500, 435, 8832, -1, -1, PANEL_FREQ_OCTAVES) == 1500
                      && panel_freq_turned_within(2000, 435, 8832, -1, -1, PANEL_FREQ_OCTAVES) == 464);
                check("a FREQ outside the range (saved before it, or on another style) is left as it is until a turn: no click, no change",
                      panel_freq_turned_within(100, 435, 8832, 0, 0, PANEL_FREQ_FREE) == 100 && panel_freq_turned_within(9000, 435, 8832, 0, 0, PANEL_FREQ_OCTAVES) == 9000);
                check("its first turn, any way, takes it to the nearest end of the range, and no further", panel_freq_turned_within(100, 435, 8832, 1, 1, PANEL_FREQ_FREE) == 435
                      && panel_freq_turned_within(100, 435, 8832, -3, -3, PANEL_FREQ_NOTES) == 435 && panel_freq_turned_within(9000, 435, 8832, 1, 256, PANEL_FREQ_FREE) == 8832
                      && panel_freq_turned_within(9000, 435, 8832, -2, -512, PANEL_FREQ_OCTAVES) == 8832);
                for (f = 0; f <= PLAY_FREQ_TOP; f += 7u)
                    ok &= panel_freq_turned_within(f, 0, PLAY_FREQ_TOP, 3, 300, PANEL_FREQ_FREE) == panel_freq_turned(f, 3, 300, PANEL_FREQ_FREE)
                          && panel_freq_turned_within(f, 0, PLAY_FREQ_TOP, -2, -2, PANEL_FREQ_NOTES) == panel_freq_turned(f, -2, -2, PANEL_FREQ_NOTES)
                          && panel_freq_turned_within(f, 0, PLAY_FREQ_TOP, 1, 1, PANEL_FREQ_OCTAVES) == panel_freq_turned(f, 1, 1, PANEL_FREQ_OCTAVES);
                check("over the whole range (a voice with no design) a turn is the FREQ's turn as before", ok);
            }
            check("a designed knob turns as a play knob, from 0: 127 places, 4 a click, OCT- snaps to 0, 64 and 127", panel_design_spec.top == play_knob_spec[PLAY_TONE].top
                  && panel_design_spec.per_click == play_knob_spec[PLAY_TONE].per_click && panel_design_spec.start == 0
                  && param_snapped(&panel_design_spec, 10, 1) == 64 && param_snapped(&panel_design_spec, 64, 1) == 127 && param_snapped(&panel_design_spec, 64, -1) == 0);
        }
        {   /* SYMPA and TUNE: no knob holds them, nor their amounts, in any layer, on any voice */
            uint32_t layer, n, kind, ok = 1;
            for (layer = 0; layer < PANEL_PLAY_LAYERS; layer++)
                for (n = PANEL_ENC_KIND; n < PANEL_ENC_MOVE + 1u; n++)
                    for (kind = 0; kind < 8u; kind++) {
                        int32_t knob = panel_play_knob(n, (int)layer, (int)kind), banked = panel_banked(n, (int)layer, (int)kind);
                        ok &= knob != PLAY_SYMPA && knob != PLAY_TUNE && banked != PLAY_BANKED_SYMPA && banked != PLAY_BANKED_TUNE;
                    }
            check("SYMPA and TUNE: no encoder holds them or an amount onto them, in any layer, on any voice", ok);
        }
        {   /* RUNGLER, METAL and FORMULA: one kind (SOURCE), four layers; the fourth holds the source's four values, each with its LFO amount on the same knob */
            uint32_t layer, n, kind, same = 1, hidden = 1;
            check("a SOURCE voice has white keys 1, 2 and 4 (notes 0, 2, 6), its loop on 5 and 6 (notes 7 and 9) and the fixed three; key 3 and key 7 do nothing",
                  panel_play_layers(PANEL_PLAY_SOURCE) == (0x3Bu | 0x380u) && panel_layer_of_keys(1u << 6, panel_play_layers(PANEL_PLAY_SOURCE)) == 3
                  && panel_layer_of_keys(1u << 7, panel_play_layers(PANEL_PLAY_SOURCE)) == 4 && panel_layer_of_keys(1u << 4, panel_play_layers(PANEL_PLAY_SOURCE)) < 0
                  && panel_layer_of_keys(1u << 11, panel_play_layers(PANEL_PLAY_SOURCE)) < 0
                  && panel_layer_lights(panel_play_layers(PANEL_PLAY_SOURCE), 3, 1000) == (1u << 0 | 1u << 2 | 1u << 7 | 1u << 9 | 1u << 12 | 1u << 14 | 1u << 16)
                  && panel_layer_lights(panel_play_layers(PANEL_PLAY_SOURCE), 0, 0) == (1u << 0 | 1u << 2 | 1u << 6 | 1u << 7 | 1u << 9 | 1u << 12 | 1u << 14 | 1u << 16));
            check("its layer in hand: the fourth and its loop's are kept, a third and a seventh go back to the first",
                  panel_play_layer_in(3, PANEL_PLAY_SOURCE) == 3 && panel_play_layer_in(4, PANEL_PLAY_SOURCE) == 4 && panel_play_layer_in(2, PANEL_PLAY_SOURCE) == 0
                  && panel_play_layer_in(6, PANEL_PLAY_SOURCE) == 0);
            for (layer = 0; layer < PANEL_PLAY_LAYERS; layer++)
                for (n = PANEL_ENC_KIND; n < PANEL_ENC_MOVE + 1u; n++)
                    for (kind = 0; kind < 8u; kind++) {
                        int32_t knob = panel_play_knob(n, (int)layer, (int)kind), banked = panel_banked(n, (int)layer, (int)kind);
                        int source_knob = knob >= PLAY_SOURCE1 && knob <= PLAY_SOURCE4, source_banked = banked >= PLAY_BANKED_SOURCE1 && banked <= PLAY_BANKED_SOURCE4;
                        int bow_knob = knob >= PLAY_STRUCTURE && knob <= PLAY_RESONANCE, bow_banked = banked >= PLAY_BANKED_STRUCTURE && banked <= PLAY_BANKED_RESONANCE;
                        if ((kind & PANEL_PLAY_BOW) && (kind & PANEL_PLAY_SOURCE))
                            continue;           /* no such voice: a style is a BOW or a SOURCE, not both */
                        if (!(kind & PANEL_PLAY_SOURCE))
                            hidden &= !source_knob && !source_banked;
                        else
                            hidden &= !bow_knob && !bow_banked;
                    }
            for (layer = 0; layer < 2u; layer++)
                for (n = PANEL_ENC_KIND; n < PANEL_ENC_MOVE + 1u; n++)
                    same &= panel_play_knob(n, (int)layer, PANEL_PLAY_SOURCE) == panel_play_knob(n, (int)layer, 0)
                         && panel_banked(n, (int)layer, PANEL_PLAY_SOURCE) == panel_banked(n, (int)layer, 0);
            check("the four are nowhere on a voice of another style, nor a BOW's own on a SOURCE voice", hidden);
            check("its first two layers are as any voice's of another style: no RING or BOUNCE", same);
        }
        {   /* OCT- held: each of the five snaps to its bottom, its middle, its power-on value and its top */
            static const uint8_t five[5] = { PLAY_FEEDBACK, PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE };
            uint32_t k, ok = 1;
            for (k = 0; k < 5u; k++)
                ok &= param_snapped(&play_knob_spec[five[k]], 30, 1) == (play_knob_spec[five[k]].start > 30 && play_knob_spec[five[k]].start < 64 ? play_knob_spec[five[k]].start : 64)
                      && param_snapped(&play_knob_spec[five[k]], 64, 4) == 127 && param_snapped(&play_knob_spec[five[k]], 100, -4) == 0;
            check("OCT- held: FEEDBACK, COMB, CUTOFF and RESONANCE snap to 0, 64 and 127 (their power-on value is an end), COMB FREQ to 0, 51 (its power-on value), 64 and 127",
                  ok && param_snapped(&play_knob_spec[PLAY_COMB_FREQ], 0, 1) == 51 && param_snapped(&play_knob_spec[PLAY_COMB_FREQ], 51, 1) == 64
                  && param_snapped(&play_knob_spec[PLAY_CUTOFF], 64, 1) == 127 && param_snapped(&play_knob_spec[PLAY_FEEDBACK], 64, -1) == 0);
        }
        {   /* ALGORITHM is one thing on an OP, whatever the layer in hand is (Kevin, 2026-12-03) */
            int layer, style = 1, source = 1;
            for (layer = 0; layer < (int)PANEL_PLAY_LAYERS; layer++) {
                style &= panel_play_knob(PANEL_ENC_KIND, layer, 0) == PLAY_STYLE && panel_play_knob(PANEL_ENC_KIND, layer, PANEL_PLAY_SOURCE) == PLAY_STYLE
                      && panel_banked(PANEL_ENC_KIND, layer, 0) == PLAY_BANKED_STYLE && panel_banked(PANEL_ENC_KIND, layer, PANEL_PLAY_SOURCE) == PLAY_BANKED_STYLE
                      ;
                source &= panel_play_knob(PANEL_ENC_KIND, layer, PANEL_PLAY_BOW) == PANEL_PLAY_BOW_SOURCE && panel_banked(PANEL_ENC_KIND, layer, PANEL_PLAY_BOW) < 0;
            }
            check("ALGORITHM is the STYLE in every layer on OP1 to OP4 (any kind but BOW), and the LFO key held the amount onto it", style);
            check("on OP5, the BOW, it is the SOURCE in every layer, with no amount", source);
        }
        {   /* the STYLE turn: nine stops (no BOW), a click a stop, both ends hold; the knob keeps 6 for the BOW as a saved value */
            static const uint8_t stops[9] = { STYLE_FLOOR, STYLE_REED, STYLE_GLASS, STYLE_GROWL, STYLE_TIDE, STYLE_PULSE, STYLE_RUNGLER, STYLE_METAL, STYLE_FORMULA };
            uint32_t n, at = STYLE_FLOOR, ok = 1, ends = 1;
            for (n = 1; n < 9u; n++) {
                at = style_turned(at, 1);
                ok &= at == stops[n];
            }
            for (n = 8; n > 0; n--) {
                ok &= at == stops[n];
                at = style_turned(at, -1);
            }
            ends &= at == STYLE_FLOOR && style_turned(STYLE_FLOOR, -1) == STYLE_FLOOR && style_turned(STYLE_FORMULA, 1) == STYLE_FORMULA
                 && style_turned(STYLE_FLOOR, 1000) == STYLE_FORMULA && style_turned(STYLE_FORMULA, -1000) == STYLE_FLOOR
                 && style_turned(STYLE_REED, 0) == STYLE_REED && style_turned(STYLE_PULSE, 1) == STYLE_RUNGLER && style_turned(STYLE_RUNGLER, -1) == STYLE_PULSE
                 && style_turned(STYLE_BOW, 1) == STYLE_BOW && style_turned(STYLE_BOW, -1) == STYLE_BOW && style_turned(STYLE_BOW, 0) == STYLE_BOW
                 && style_turned(200, -1) == STYLE_METAL;
            check("the STYLE turn goes over nine stops in order, FLOOR to FORM and back, BOW skipped, a click a stop", ok);
            check("it stops at both ends, a big turn goes to the end, a BOW stays a BOW, a value past the list is the last style", ends);
            check("the knob's own range still holds the BOW (6): saved styles keep their meaning", play_knob_spec[PLAY_STYLE].top == STYLE_NSTYLE - 1
                  && play_knob_spec[PLAY_STYLE].per_click == 1 && STYLE_BOW == 6);
        }
        {   /* OP5's SOURCE: SELF, then OP1 to OP4; no OP5 (its own number); the ends hold */
            uint32_t at = DRONE_LOOP_SELF, n, ok = 1;
            for (n = 1; n <= 4u; n++) {
                at = panel_bow_source_turned(DRONE_STRING_VOICE, at, 1);
                ok &= at == n;
            }
            ok &= panel_bow_source_turned(DRONE_STRING_VOICE, at, 1) == 4u && panel_bow_source_turned(DRONE_STRING_VOICE, at, -4) == DRONE_LOOP_SELF
                  && panel_bow_source_turned(DRONE_STRING_VOICE, DRONE_VOICES, 1) == 1u;
            check("OP5's SOURCE stops: SELF, OP1, OP2, OP3, OP4 (never OP5, its own number); the ends hold; its own number is SELF", ok);
        }
    }
    /* ---- the function buttons' lights ---- */
    {
        uint32_t used = 1u << PANEL_BTN_OCT_DOWN | 1u << PANEL_BTN_OCT_UP | 1u << PANEL_BTN_FX | 1u << PANEL_BTN_SEL | 1u << PANEL_BTN_LFO
                      | 1u << PANEL_BTN_GLO | 1u << PANEL_BTN_EDIT | 1u << PANEL_BTN_HOME | 1u << PANEL_BTN_SAVE | 1u << PANEL_BTN_PLAY | 1u << PANEL_BTN_SEQ | 1u << PANEL_BTN_ENV;
        check("the buttons' numbers: OCT- 0 and OCT+ 1 as felucca-bsp has them, FX 2, SEL 3, ENV 4, LFO 5, EDIT 6, GLO 7, HOME 8, SAVE 9, SEQ 11, PLAY/STOP 12",
              PANEL_BTN_OCT_DOWN == 0 && PANEL_BTN_OCT_UP == 1 && PANEL_BTN_FX == 2 && PANEL_BTN_SEL == 3 && PANEL_BTN_ENV == 4 && PANEL_BTN_LFO == 5 && PANEL_BTN_GLO == 7
              && PANEL_BTN_EDIT == 6 && PANEL_BTN_HOME == 8 && PANEL_BTN_SAVE == 9 && PANEL_BTN_SEQ == 11 && PANEL_BTN_PLAY == 12);
        check("SAVE's light: lit; dark after a save that failed; after a good one it blinks as the others", panel_save_light(0, 0, 0) && panel_save_light(0, 0, 1000)
              && !panel_save_light(1, 0, 0) && !panel_save_light(1, 1, 64) && panel_save_light(0, 1, 0) && panel_save_light(0, 1, 895) && !panel_save_light(0, 1, 896)
              && !panel_save_light(0, 1, 1023));
        check("on the play page: the twelve buttons that have a use are lit, SEQ and ENV too, none blinks; the two others are dark",
              panel_button_lights(PANEL_PLAY, 0, 0, 0) == used && panel_button_lights(PANEL_PLAY, 1000, 0, 0) == used);
        check("on a disruptor's page FX blinks, as a muted OP's key: off for the last quarter of every second beat", panel_button_lights(PANEL_NOISE, 0, 0, 0) == used
              && panel_button_lights(PANEL_CHOP, 1000, 0, 0) == (used & ~(1u << PANEL_BTN_FX)) && panel_button_lights(PANEL_RING, 512, 0, 0) == used);
        check("on the bank's page LFO blinks", panel_button_lights(PANEL_BANK, 1000, 0, 0) == (used & ~(1u << PANEL_BTN_LFO))
              && panel_button_lights(PANEL_BANK, 0, 0, 0) == used);
        check("in the mixer and the end of the chain GLO blinks", panel_button_lights(PANEL_MIXER, 1000, 0, 0) == (used & ~(1u << PANEL_BTN_GLO))
              && panel_button_lights(PANEL_DELAY, 1000 + 1024, 0, 0) == (used & ~(1u << PANEL_BTN_GLO)) && panel_button_lights(PANEL_COMP, 1000, 0, 0) == (used & ~(1u << PANEL_BTN_GLO)));
        check("on the SEL page SEL blinks, and the other buttons that have a use stay lit", panel_button_lights(PANEL_SEL, 1000, 0, 0) == (used & ~(1u << PANEL_BTN_SEL))
              && panel_button_lights(PANEL_SEL, 0, 0, 0) == used && panel_button_lights(PANEL_SEL, 896, 0, 0) == (used & ~(1u << PANEL_BTN_SEL))
              && panel_button_lights(PANEL_SEL, 1000, 1, 0) == (used & ~(1u << PANEL_BTN_EDIT)));
        check("on the kick's sequencer's page SEQ blinks, and the others that have a use stay lit", panel_button_lights(PANEL_SEQ, 1000, 0, 0) == (used & ~(1u << PANEL_BTN_SEQ))
              && panel_button_lights(PANEL_SEQ, 0, 0, 0) == used && panel_button_lights(PANEL_KICK, 1000, 0, 0) == used
              && panel_button_lights(PANEL_SEQ, 1000, 1, 0) == (used & ~(1u << PANEL_BTN_EDIT)));
        check("they blink together with the layers' keys", (panel_button_lights(PANEL_BANK, 1000, 0, 0) >> PANEL_BTN_LFO & 1u)
              == (panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), 0, 1000) & 1u));
        check("EDIT blinks while its menu is open, on any page, and the page's own button too then is lit",
              panel_button_lights(PANEL_PLAY, 1000, 1, 0) == (used & ~(1u << PANEL_BTN_EDIT)) && panel_button_lights(PANEL_PLAY, 0, 1, 0) == used
              && panel_button_lights(PANEL_MIXER, 1000, 1, 0) == (used & ~(1u << PANEL_BTN_EDIT)));
        check("PLAY/STOP: lit while it plays, on every page, and while it is stopped it blinks as the open page's button: lit at 0, dark at 1000, lit at 512",
              panel_button_lights(PANEL_PLAY, 0, 0, 0) >> PANEL_BTN_PLAY & 1u && panel_button_lights(PANEL_PLAY, 1000, 0, 0) >> PANEL_BTN_PLAY & 1u
              && panel_button_lights(PANEL_MIXER, 1000, 0, 0) >> PANEL_BTN_PLAY & 1u && panel_button_lights(PANEL_BANK, 1000, 0, 0) >> PANEL_BTN_PLAY & 1u
              && panel_button_lights(PANEL_PLAY, 0, 0, 1) >> PANEL_BTN_PLAY & 1u && !(panel_button_lights(PANEL_PLAY, 1000, 0, 1) >> PANEL_BTN_PLAY & 1u)
              && panel_button_lights(PANEL_PLAY, 512, 0, 1) >> PANEL_BTN_PLAY & 1u && !(panel_button_lights(PANEL_BANK, 1000, 0, 1) >> PANEL_BTN_PLAY & 1u));
        check("the other lights are the same stopped or not, and the two buttons with no use stay dark",
              (panel_button_lights(PANEL_BANK, 1000, 0, 0) & ~(1u << PANEL_BTN_PLAY)) == (panel_button_lights(PANEL_BANK, 1000, 0, 1) & ~(1u << PANEL_BTN_PLAY))
              && (panel_button_lights(PANEL_MIXER, 1000, 0, 0) & ~(1u << PANEL_BTN_PLAY)) == (panel_button_lights(PANEL_MIXER, 1000, 0, 1) & ~(1u << PANEL_BTN_PLAY))
              && (panel_button_lights(PANEL_PLAY, 1000, 1, 0) & ~(1u << PANEL_BTN_PLAY)) == (panel_button_lights(PANEL_PLAY, 1000, 1, 1) & ~(1u << PANEL_BTN_PLAY))
              && !(panel_button_lights(PANEL_PLAY, 0, 0, 0) & (1u << 10 | 1u << 13))
              && !(panel_button_lights(PANEL_PLAY, 0, 0, 1) & (1u << 10 | 1u << 13)));
        check("ARP and REC mute all the voices and the kick; ENV, SEQ, PLAY/STOP and the buttons that have a use do not",
              !panel_mutes_all(1u << 4) && panel_mutes_all(1u << 10) && panel_mutes_all(1u << 13) && panel_mutes_all(1u << 10 | 1u << PANEL_BTN_SEQ)
              && !panel_mutes_all(1u << PANEL_BTN_SEQ) && !panel_mutes_all(1u << PANEL_BTN_PLAY) && !panel_mutes_all(used) && !panel_mutes_all(0));
        check("on the ENV page ENV blinks, and the others that have a use stay lit", panel_button_lights(PANEL_ENV, 1000, 0, 0) == (used & ~(1u << PANEL_BTN_ENV))
              && panel_button_lights(PANEL_ENV, 0, 0, 0) == used && panel_button_lights(PANEL_BANK, 1000, 0, 0) >> PANEL_BTN_ENV & 1u);
    }
    /* ---- the EDIT menu: four actions on the selected voice ---- */
    {
        panel_t menu = { 0 };
        check("four actions: RANDOM VOICE, RANDOM LFO, RESET LFO, SET VOICE", PANEL_EDIT_NACTION == 4 && PANEL_EDIT_RANDOM_VOICE == 0
              && !strcmp(panel_edit_name[PANEL_EDIT_RANDOM_VOICE], "RANDOM VOICE") && !strcmp(panel_edit_name[PANEL_EDIT_RANDOM_LFO], "RANDOM LFO")
              && !strcmp(panel_edit_name[PANEL_EDIT_RESET_LFO], "RESET LFO") && !strcmp(panel_edit_name[PANEL_EDIT_SET_VOICE], "SET VOICE"));
        check("the menu starts closed, on RANDOM VOICE", !menu.edit_open && menu.edit_choice == PANEL_EDIT_RANDOM_VOICE);
        check("a click with the menu closed moves nothing", (panel_edit_click(&menu, 2), menu.edit_choice == PANEL_EDIT_RANDOM_VOICE));
        check("EDIT with the menu closed opens it and does nothing yet", panel_edit_press(&menu, 1, 0) < 0 && menu.edit_open
              && menu.edit_choice == PANEL_EDIT_RANDOM_VOICE);
        panel_edit_click(&menu, 1);
        check("a click is one action", menu.edit_choice == PANEL_EDIT_RANDOM_LFO);
        panel_edit_click(&menu, 5);
        check("it stops at the last action", menu.edit_choice == PANEL_EDIT_SET_VOICE);
        panel_edit_click(&menu, -1);
        check("and goes back a click", menu.edit_choice == PANEL_EDIT_RESET_LFO);
        panel_edit_click(&menu, -9);
        check("it stops at the first", menu.edit_choice == PANEL_EDIT_RANDOM_VOICE);
        panel_edit_click(&menu, 2);
        check("a press of nothing changes nothing", panel_edit_press(&menu, 0, 0) < 0 && menu.edit_open && menu.edit_choice == PANEL_EDIT_RESET_LFO);
        check("EDIT again: the chosen action, and the menu closes", panel_edit_press(&menu, 1, 0) == PANEL_EDIT_RESET_LFO && !menu.edit_open);
        panel_edit_click(&menu, -1);
        check("closed: the clicks are not the menu's", menu.edit_choice == PANEL_EDIT_RESET_LFO);
        check("it opens on the action used last", panel_edit_press(&menu, 1, 0) < 0 && menu.edit_open && menu.edit_choice == PANEL_EDIT_RESET_LFO);
        check("another button or an OP key: the menu closes and nothing is done", panel_edit_press(&menu, 0, 1) < 0 && !menu.edit_open
              && menu.edit_choice == PANEL_EDIT_RESET_LFO);
        check("another button with the menu closed: it stays closed", panel_edit_press(&menu, 0, 1) < 0 && !menu.edit_open);
        panel_edit_press(&menu, 1, 0);
        check("EDIT with another button at once: closed, nothing done", panel_edit_press(&menu, 1, 1) < 0 && !menu.edit_open);
        check("the OP keys: a press of one is seen, OP6's (the kick's) too, the white keys' are not",
              panel_op_pressed(1u << panel_op_key[0]) && panel_op_pressed(1u << panel_op_key[2]) && panel_op_pressed(1u << 8) && panel_op_pressed(1u << 10)
              && panel_op_pressed(1u << PANEL_KICK_KEY) && !panel_op_pressed(0) && !panel_op_pressed(1u << 0) && !panel_op_pressed(1u << 2) && !panel_op_pressed(1u << 7)
              && !panel_op_pressed(1u << 9));
        menu.page = PANEL_KICK;
        check("EDIT on the kick's page: nothing, its menu is a voice's", panel_edit_press(&menu, 1, 0) < 0 && !menu.edit_open);
    }
    {   /* the action on the voice: what is done, by its number. Only RANDOM VOICE keeps the values of the style it leaves (play_style_set): the others work on the values in hand */
        static style_memory_t memory[STYLE_NSTYLE], none[STYLE_NSTYLE];
        play_voice_t voice = { .freq = 6000 }, was;
        uint32_t seed = 1, k, l, amounts = 0, drawn;
        uint8_t gain = 120;
        for (k = 0; k < PLAY_NKNOB; k++)
            voice.knob[k] = 5;
        for (k = 0; k < PLAY_NBANKED; k++)
            for (l = 0; l < KNOB_MODS; l++)
                voice.banked_mod[k][l] = (knob_mod_t){ (uint8_t)(KNOB_FROM_LFO + l), 9 };
        voice.style_push = 3;
        panel_edit_do(&voice, gain, memory, PANEL_EDIT_RESET_LFO, &seed);
        for (k = 0; k < PLAY_NBANKED; k++)
            for (l = 0; l < KNOB_MODS; l++)
                amounts += voice.banked_mod[k][l].amount != 0;
        check("RESET LFO is done", !amounts && !voice.style_push && voice.knob[PLAY_TONE] == 5);
        panel_edit_do(&voice, gain, memory, PANEL_EDIT_SET_VOICE, &seed);
        check("SET VOICE is done", voice.knob[PLAY_TONE] == play_knob_spec[PLAY_TONE].start && voice.knob[PLAY_STYLE] == 5);
        panel_edit_do(&voice, gain, memory, PANEL_EDIT_RANDOM_LFO, &seed);
        check("RANDOM LFO is done: the knobs stay", voice.knob[PLAY_TONE] == play_knob_spec[PLAY_TONE].start && voice.knob[PLAY_STYLE] == 5);
        check("RESET LFO, SET VOICE and RANDOM LFO leave every style's memory as it was", !memcmp(memory, none, sizeof memory));
        voice.knob[PLAY_TONE] = 77;
        check("a cable on GAIN", knob_mod_set(voice.banked_mod[PLAY_BANKED_GAIN], KNOB_FROM_LFO + 3u, -40));
        was = voice;
        seed = 2;                               /* a seed that draws another style than PULSE */
        panel_edit_do(&voice, gain, memory, PANEL_EDIT_RANDOM_VOICE, &seed);
        check("RANDOM VOICE is done: the seed moved, and the voice is not a BOW", seed != 2u && voice.freq == 6000 && voice.knob[PLAY_STYLE] != STYLE_BOW);
        check("and the values of the style it had, PULSE, are kept in its memory first: its TONE 77, its GAIN, the amount onto its GAIN",
              memory[STYLE_PULSE].knob[PLAY_TONE] == (77 ^ play_knob_spec[PLAY_TONE].start) && memory[STYLE_PULSE].gain == (120 ^ mixer_spec[MIXER_LEVEL].start)
              && knob_mod_amount(memory[STYLE_PULSE].banked_mod[PLAY_BANKED_GAIN], KNOB_FROM_LFO + 3u) == -40 && was.knob[PLAY_STYLE] == STYLE_PULSE);
        drawn = voice.knob[PLAY_STYLE];
        gain = 30;                              /* the new style played with a GAIN of its own */
        play_style_set(&voice, &gain, memory, STYLE_PULSE);
        check("a turn back to the style it had (the draw gave another): its values come back", drawn != STYLE_PULSE
              && voice.knob[PLAY_TONE] == 77 && knob_mod_amount(voice.banked_mod[PLAY_BANKED_GAIN], KNOB_FROM_LFO + 3u) == -40 && gain == 120);
        voice.knob[PLAY_STYLE] = STYLE_BOW;
        check("a cable on STYLE", knob_mod_set(voice.banked_mod[PLAY_BANKED_STYLE], KNOB_FROM_LFO + 2u, 50));
        panel_edit_do(&voice, gain, 0, PANEL_EDIT_RANDOM_VOICE, &seed);
        check("RANDOM VOICE on a BOW: still a BOW, no amount onto its STYLE", voice.knob[PLAY_STYLE] == STYLE_BOW && !knob_mod_amount(voice.banked_mod[PLAY_BANKED_STYLE], KNOB_FROM_LFO + 2u));
        panel_edit_do(&voice, gain, memory, 99, &seed);
        check("an action that does not exist does nothing", voice.freq == 6000);
    }
    /* ---- the mixer ---- */
    {
        mixer_channel_t channel = mixer_channel_new();
        drone_voice_controls_t patch = { .on = 1, .param = { [DRONE_FADE] = 96 } };
        uint32_t voice = 9, value = 9;
        /* changed on purpose (T-032 part 1, Kevin 2026-12-22, his D6 "SQUARE", D7 "Sends and LEVEL"): the starts were LEVEL 96 and the sends 32, the engine's own places; they are 64 on the
         * SQUARE curve (-12 dB as before), and the engine takes their fader place and straight gain with a fine part (mixer_curve_tests) */
        check("a channel starts: its level low, its pan in the centre, its sends a little open, taken before the level",
              channel.value[MIXER_LEVEL] == 64 && channel.value[MIXER_PAN] == MIXER_PAN_CENTRE && channel.value[MIXER_SEND_DELAY] == 64
              && channel.value[MIXER_SEND_REVERB] == 64 && !channel.post);
        mixer_apply(&channel, 0, 0, &patch);
        check("the channel into the voice: its level, its sends, the pan in the centre, not muted; the rest of the voice as it was",
              patch.param[DRONE_LEVEL] == mixer_level_q8[64] >> 8 && patch.level_log && patch.send == mixer_send_q8(64) >> 8 && patch.send_reverb == mixer_send_q8(64) >> 8 && patch.pan == 0
              && !patch.post && !patch.muted && patch.on && patch.param[DRONE_FADE] == 96);
        mixer_apply(&channel, 0, 1, &patch);
        check("muted: the voice is muted, its values kept for when it is not", patch.muted == 1 && patch.param[DRONE_LEVEL] == mixer_level_q8[64] >> 8 && patch.send == mixer_send_q8(64) >> 8);
        channel.value[MIXER_PAN] = 0;
        channel.value[MIXER_SEND_DELAY] = 90;
        channel.value[MIXER_SEND_REVERB] = 7;
        channel.post = 1;
        mixer_apply(&channel, 0, 0, &patch);
        check("the pan at 0 is all to the left; send 1 is the delay's, send 2 the reverb's; POST", patch.pan == -64 && patch.send == mixer_send_q8(90) >> 8
              && patch.send_reverb == mixer_send_q8(7) >> 8 && patch.post == 1);
        channel.value[MIXER_PAN] = 128;
        mixer_apply(&channel, 0, 0, &patch);
        check("the pan at the top is all to the right, as far as the left", patch.pan == 64 && mixer_spec[MIXER_PAN].top == 2 * MIXER_PAN_CENTRE);
        check("the pan from each end comes back to the centre", mixer_turned(MIXER_PAN, 128, -64, 0) == MIXER_PAN_CENTRE
              && mixer_turned(MIXER_PAN, 0, 64, 0) == MIXER_PAN_CENTRE);
        check("the pan stops in the centre when a turn goes over it, from any place", mixer_turned(MIXER_PAN, 61, 4, 0) == MIXER_PAN_CENTRE
              && mixer_turned(MIXER_PAN, 66, -3, 0) == MIXER_PAN_CENTRE && mixer_turned(MIXER_PAN, 63, 9, 0) == MIXER_PAN_CENTRE);
        check("and the next turn leaves the centre", mixer_turned(MIXER_PAN, MIXER_PAN_CENTRE, 4, 0) == MIXER_PAN_CENTRE + 4
              && mixer_turned(MIXER_PAN, MIXER_PAN_CENTRE, -1, 0) == MIXER_PAN_CENTRE - 1);
        check("the other values take their knob's steps, and stop at the ends", mixer_turned(MIXER_LEVEL, 96, 8, 0) == 104
              && mixer_turned(MIXER_LEVEL, 96, -1, 0) == 95 && mixer_turned(MIXER_SEND_REVERB, 126, 3, 0) == 127 && mixer_turned(MIXER_LEVEL, 2, -4, 0) == 0);
        /* changed on purpose (T-032 part 1): the level's start, 96, was a place of its own; on the SQUARE curve the start is the middle, 64, so the places are 0, 64, 127; a send's were 0, 32, 64, 127 */
        check("with the snap key: the level to its middle (its value at power-on, 64), its ends; the pan to the left, the centre, the right; a send 0, 64, 127",
              mixer_turned(MIXER_LEVEL, 30, 1, 1) == 64 && mixer_turned(MIXER_LEVEL, 70, 1, 1) == 127 && mixer_turned(MIXER_LEVEL, 96, -1, 1) == 64
              && mixer_turned(MIXER_LEVEL, 64, -1, 1) == 0 && mixer_turned(MIXER_PAN, 10, 1, 1) == MIXER_PAN_CENTRE
              && mixer_turned(MIXER_PAN, MIXER_PAN_CENTRE, 1, 1) == 2 * MIXER_PAN_CENTRE && mixer_turned(MIXER_PAN, 100, -1, 1) == MIXER_PAN_CENTRE
              && mixer_turned(MIXER_SEND_DELAY, 0, 1, 1) == 64 && mixer_turned(MIXER_SEND_DELAY, 64, 1, 1) == 127 && mixer_turned(MIXER_SEND_REVERB, 127, -1, 1) == 64);
        /* changed on purpose (T-032 part 1): the fader's dB were 0.39 dB a place (96: 12 down, 1: 50 down); on the SQUARE curve 40 log10(127 / p) */
        check("the level in dB: 0 at the top, 12 down at its start (64), 84 down one step from the bottom", mixer_level_db(127) == 0
              && mixer_level_db(64) == 12 && mixer_level_db(1) == 84);
        check("the fader above 0 dB: 0.39 dB a place to +24 at its top; a place or two over is still 0", DRONE_FADER_UNITY == 127u && DRONE_FADER_TOP == 188u
              && mixer_level_up_db(127) == 0 && mixer_level_up_db(128) == 0 && mixer_level_up_db(140) == 5 && mixer_level_up_db(188) == 24 && mixer_level_up_db(255) == 24 && mixer_level_up_db(96) == 0);
        check("a voice's level turns from 0 to 188 with its knob's steps, and stops at the ends", mixer_fader_turned(96, 8, 0) == 104 && mixer_fader_turned(130, 100, 0) == 188
              && mixer_fader_turned(150, -1, 0) == 149 && mixer_fader_turned(2, -4, 0) == 0 && mixer_fader_turned(188, 1, 0) == 188 && mixer_fader_turned(200, -1, 0) == 187);
        check("a turn that goes over 0 dB stops on it, from either side and from any place, and the next turn goes on",
              mixer_fader_turned(100, 40, 0) == 127 && mixer_fader_turned(126, 1, 0) == 127 && mixer_fader_turned(0, 188, 0) == 127 && mixer_fader_turned(127, 4, 0) == 131
              && mixer_fader_turned(140, -40, 0) == 127 && mixer_fader_turned(128, -1, 0) == 127 && mixer_fader_turned(188, -188, 0) == 127 && mixer_fader_turned(127, -4, 0) == 123
              && mixer_fader_turned(100, 27, 0) == 127 && mixer_fader_turned(127, 61, 0) == 188);
        /* changed on purpose (T-032 part 1): the places were 0, 64, 96 (the start), 127, 188; the start is 64 now */
        check("with the snap key a voice's level goes by its places: 0, 64 (its start), 0 dB and 188",
              mixer_fader_turned(0, 1, 1) == 64 && mixer_fader_turned(64, 1, 1) == 127 && mixer_fader_turned(96, 1, 1) == 127 && mixer_fader_turned(127, 1, 1) == 188
              && mixer_fader_turned(188, 1, 1) == 188 && mixer_fader_turned(188, -1, 1) == 127 && mixer_fader_turned(127, -1, 1) == 64 && mixer_fader_turned(96, -1, 1) == 64
              && mixer_fader_turned(64, -1, 1) == 0 && mixer_fader_turned(70, 1, 1) == 127 && mixer_fader_turned(130, 1, 1) == 188 && mixer_fader_turned(130, -1, 1) == 127
              && mixer_fader_turned(0, 2, 1) == 127 && mixer_fader_turned(0, 9, 1) == 188);
        check("the kick's level and a DUCK stay 0 to 127: its turn stops there, and snaps to 0, 64, 127",
              mixer_level_turned(MIXER_KICK, 120, 20, 0) == 127 && mixer_level_turned(MIXER_KICK, 96, 1, 1) == 127 && mixer_level_turned(MIXER_KICK, 127, 1, 1) == 127
              && mixer_level_turned(MIXER_KICK, 127, -1, 1) == 64 && mixer_level_turned(0, 127, 20, 0) == 147 && mixer_level_turned(0, 96, 1, 1) == 127 && mixer_level_turned(0, 127, 1, 1) == 188);

        /* changed on purpose (T-032 part 4, Kevin 2026-12-22: "By default, select the first three plus the kick"): with no channel the four knobs were the levels of OP1 to OP4 */
        /* ---- a voice's level locks on 0 dB going up (T-032 part 2, Kevin 2026-12-22: "it gets stuck at zero. I need to stop for a moment and then continue. Same as I did with the filter") ---- */
        check("locked: at 0 dB (127) with a click less than half a second ago; free after it; not locked anywhere else",
              panel_level_locked(DRONE_FADER_UNITY, 0) && panel_level_locked(DRONE_FADER_UNITY, PANEL_DJ_REST_MS - 1u) && !panel_level_locked(DRONE_FADER_UNITY, PANEL_DJ_REST_MS)
              && !panel_level_locked(DRONE_FADER_UNITY - 1u, 0) && !panel_level_locked(DRONE_FADER_UNITY + 1u, 0) && !panel_level_locked(0, 0) && !panel_level_locked(DRONE_FADER_TOP, 0));
        check("a turn up from below 0 dB that goes over it ends on it, at any speed (as before)",
              panel_level_turned(0, 100, 60, 0, 0) == 127 && panel_level_turned(0, 126, 1, 0, 0) == 127 && panel_level_turned(0, 0, 188, 0, 9999) == 127);
        check("at 0 dB a turn up does nothing until the knob has been still for 500 ms: 0 and 499 stay, 500 goes on",
              panel_level_turned(0, 127, 1, 0, 0) == 127 && panel_level_turned(0, 127, 60, 0, 0) == 127 && panel_level_turned(0, 127, 4, 0, PANEL_DJ_REST_MS - 1u) == 127
              && panel_level_turned(0, 127, 4, 0, PANEL_DJ_REST_MS) == 131 && panel_level_turned(0, 127, 61, 0, 9999) == 188);
        check("a turn down from 0 dB goes at once, whatever the rest", panel_level_turned(0, 127, -1, 0, 0) == 126 && panel_level_turned(0, 127, -4, 0, 0) == 123
              && panel_level_turned(0, 127, -200, 0, 0) == 0);
        check("a turn down from above 0 dB that crosses it ends on it, and the next turn down goes on at once",
              panel_level_turned(0, 150, -60, 0, 0) == 127 && panel_level_turned(0, 127, -4, 0, 0) == 123 && panel_level_turned(0, 150, -5, 0, 0) == 145);
        check("above 0 dB a turn up goes as ever, and the top is held", panel_level_turned(0, 140, 4, 0, 0) == 144 && panel_level_turned(0, 188, 1, 0, 0) == 188 && panel_level_turned(0, 200, 1, 0, 0) == 188);
        check("the snap key's places are as they are, lock or not (T-032 part 1: 0, 64, 127, 188)", panel_level_turned(0, 127, 1, 1, 0) == 188 && panel_level_turned(0, 96, 1, 1, 0) == 127
              && panel_level_turned(0, 127, -1, 1, 0) == 64 && panel_level_turned(0, 0, 1, 1, 0) == 64);
        check("the kick's level is never locked: its top is 0 dB", panel_level_turned(MIXER_KICK, 127, 1, 0, 0) == 127 && panel_level_turned(MIXER_KICK, 100, 60, 0, 0) == 127
              && panel_level_turned(MIXER_KICK, 126, -1, 0, 0) == 125 && panel_level_turned(MIXER_KICK, 127, -4, 0, 0) == 123);
        check("every voice's level is locked the same: OP1 .. OP5", panel_level_turned(4, 127, 8, 0, 100) == 127 && panel_level_turned(2, 127, 8, 0, 600) == 135);
        check("no channel selected: KNOB1 to KNOB4 are the levels of the selection, at a start OP1, OP2, OP3 and the kick (OP4's and OP5's are set with their channel)",
              panel_mixer_value(0, MIXER_PICK_START, PANEL_ENC_VALUES, 0, &voice, &value) && voice == 0 && value == MIXER_LEVEL
              && panel_mixer_value(0, MIXER_PICK_START, PANEL_ENC_VALUES + 2, 0, &voice, &value) && voice == 2 && value == MIXER_LEVEL
              && panel_mixer_value(0, MIXER_PICK_START, PANEL_ENC_VALUES + 3, 0, &voice, &value) && voice == MIXER_KICK && value == MIXER_LEVEL);
        check("OP5's channel: KNOB1 its level, KNOB4 its pan, as the others'",
              panel_mixer_value(5, MIXER_PICK_START, PANEL_ENC_VALUES, 0, &voice, &value) && voice == 4 && value == MIXER_LEVEL
              && panel_mixer_value(5, MIXER_PICK_START, PANEL_ENC_VALUES + 3, 0, &voice, &value) && voice == 4 && value == MIXER_PAN);
        check("the kick's channel: KNOB1 its level, KNOB2 its send 1, KNOB3 its send 2, KNOB4 its pan, as a voice's",
              panel_mixer_value(MIXER_KICK + 1u, MIXER_PICK_START, PANEL_ENC_VALUES, 0, &voice, &value) && voice == MIXER_KICK && value == MIXER_LEVEL
              && panel_mixer_value(MIXER_KICK + 1u, MIXER_PICK_START, PANEL_ENC_VALUES + 1, 0, &voice, &value) && voice == MIXER_KICK && value == MIXER_SEND_DELAY
              && panel_mixer_value(MIXER_KICK + 1u, MIXER_PICK_START, PANEL_ENC_VALUES + 3, 0, &voice, &value) && voice == MIXER_KICK && value == MIXER_PAN
              && !panel_mixer_value(MIXER_KICK + 2u, MIXER_PICK_START, PANEL_ENC_VALUES, 0, &voice, &value));
        check("a channel selected: KNOB1 its level, KNOB2 its send 1, KNOB3 its send 2, KNOB4 its pan",
              panel_mixer_value(2, MIXER_PICK_START, PANEL_ENC_VALUES, 0, &voice, &value) && voice == 1 && value == MIXER_LEVEL
              && panel_mixer_value(2, MIXER_PICK_START, PANEL_ENC_VALUES + 1, 0, &voice, &value) && voice == 1 && value == MIXER_SEND_DELAY
              && panel_mixer_value(2, MIXER_PICK_START, PANEL_ENC_VALUES + 2, 0, &voice, &value) && value == MIXER_SEND_REVERB
              && panel_mixer_value(3, MIXER_PICK_START, PANEL_ENC_VALUES + 3, 0, &voice, &value) && voice == 2 && value == MIXER_PAN);
        check("the saved record's order is not the knobs': the enum stays level, pan, send 1, send 2",
              MIXER_LEVEL == 0 && MIXER_PAN == 1 && MIXER_SEND_DELAY == 2 && MIXER_SEND_REVERB == 3);
        {   /* the pan's centre stop and the snap work on the pan's own knob, KNOB4 */
            uint32_t knob;
            panel_mixer_value(1, MIXER_PICK_START, PANEL_ENC_VALUES + 3, 0, &voice, &knob);
            check("KNOB4's value turned over the centre stops there", mixer_turned(knob, 61, 4, 0) == MIXER_PAN_CENTRE
                  && mixer_turned(knob, MIXER_PAN_CENTRE, 1, 1) == 2 * MIXER_PAN_CENTRE);
        }
        check("the mutes at a start: exactly as saved, all the voices muted too (Kevin, 2026-12-20, his D12: \"Start exactly as saved\"); the kick's as saved; the other bits are dropped",
              mixer_muted_at_start(MIXER_ALL_MUTED) == MIXER_ALL_MUTED && mixer_muted_at_start(0xFF) == (MIXER_ALL_MUTED | MIXER_KICK_MUTED)
              && mixer_muted_at_start(0x06) == 0x06 && mixer_muted_at_start(0xC0 | 0x05) == 0x05 && mixer_muted_at_start(0xF8 | 0x05) == (0x1D | MIXER_KICK_MUTED)
              && MIXER_ALL_MUTED == 0x1Fu && MIXER_MUTED_FRESH == 0x1Eu
              && mixer_muted_at_start(0) == 0 && mixer_muted_at_start(MIXER_KICK_MUTED) == MIXER_KICK_MUTED);
        check("OCT- held (the duck's key), a channel OP1 to OP5 selected: KNOB1 is its DUCK in place of its LEVEL; KNOB2 to KNOB4 are as before",
              panel_mixer_value(2, MIXER_PICK_START, PANEL_ENC_VALUES, 1, &voice, &value) && voice == 1 && value == MIXER_DUCK
              && panel_mixer_value(5, MIXER_PICK_START, PANEL_ENC_VALUES, 1, &voice, &value) && voice == 4 && value == MIXER_DUCK
              && panel_mixer_value(2, MIXER_PICK_START, PANEL_ENC_VALUES + 1, 1, &voice, &value) && voice == 1 && value == MIXER_SEND_DELAY
              && panel_mixer_value(2, MIXER_PICK_START, PANEL_ENC_VALUES + 2, 1, &voice, &value) && voice == 1 && value == MIXER_SEND_REVERB
              && panel_mixer_value(2, MIXER_PICK_START, PANEL_ENC_VALUES + 3, 1, &voice, &value) && voice == 1 && value == MIXER_PAN);
        /* changed on purpose: the four were the DUCKs of OP1 to OP4; now the selection's voices' DUCKs, and the kick's knob stays its level */
        check("OCT- held, no channel: a selected voice's knob is its DUCK, the kick's knob its LEVEL (it has no DUCK)",
              panel_mixer_value(0, MIXER_PICK_START, PANEL_ENC_VALUES, 1, &voice, &value) && voice == 0 && value == MIXER_DUCK
              && panel_mixer_value(0, MIXER_PICK_START, PANEL_ENC_VALUES + 2, 1, &voice, &value) && voice == 2 && value == MIXER_DUCK
              && panel_mixer_value(0, MIXER_PICK_START, PANEL_ENC_VALUES + 3, 1, &voice, &value) && voice == MIXER_KICK && value == MIXER_LEVEL
              && MIXER_DUCK >= MIXER_NVALUE);
        check("OCT- held, the kick's channel: it has no DUCK, KNOB1 is its LEVEL still (and snaps), the others as before",
              panel_mixer_value(MIXER_KICK + 1u, MIXER_PICK_START, PANEL_ENC_VALUES, 1, &voice, &value) && voice == MIXER_KICK && value == MIXER_LEVEL
              && panel_mixer_value(MIXER_KICK + 1u, MIXER_PICK_START, PANEL_ENC_VALUES + 3, 1, &voice, &value) && voice == MIXER_KICK && value == MIXER_PAN);
        check("OCT- held, the left encoders and a channel that is none hold nothing",
              !panel_mixer_value(1, MIXER_PICK_START, 0, 1, &voice, &value) && !panel_mixer_value(1, MIXER_PICK_START, PANEL_ENC_KIND, 1, &voice, &value) && !panel_mixer_value(MIXER_KICK + 2u, MIXER_PICK_START, PANEL_ENC_VALUES, 1, &voice, &value));
        check("a DUCK turns by the level's steps, never snapped, and stops at 0 and 127",
              mixer_duck_turned(0, 8) == 8 && mixer_duck_turned(100, -3) == 97 && mixer_duck_turned(96, 1) == 97 && mixer_duck_turned(120, 40) == 127
              && mixer_duck_turned(127, 1) == 127 && mixer_duck_turned(5, -9) == 0 && mixer_duck_turned(0, -1) == 0 && mixer_duck_turned(10, 1) == 11);
        check("its amount in dB is the fader's: 0.39 dB a place, 127 is 50", drone_duck_db(127) == 50 && drone_duck_db(96) == 38 && drone_duck_db(0) == 0);
        mixer_apply(&channel, 77, 0, &patch);
        check("mixer_apply gives the voice its DUCK amount; the rest as ever", patch.duck == 77 && patch.param[DRONE_LEVEL] == 96 && !patch.muted);
        mixer_apply(&channel, 0, 0, &patch);
        check("and 0 is OFF", patch.duck == 0);
        channel.value[MIXER_LEVEL] = 160;
        mixer_apply(&channel, 0, 0, &patch);
        check("a level above 0 dB goes into the voice as it is (no mask of 127)", patch.param[DRONE_LEVEL] == 160);
        channel.value[MIXER_LEVEL] = 255;
        mixer_apply(&channel, 0, 0, &patch);
        check("a byte over 188 is held to 188 (a record of another build)", patch.param[DRONE_LEVEL] == 188);
        channel.value[MIXER_LEVEL] = 96;
        check("the left encoders hold no value of the mixer", !panel_mixer_value(1, MIXER_PICK_START, 0, 0, &voice, &value) && !panel_mixer_value(1, MIXER_PICK_START, PANEL_ENC_KIND, 0, &voice, &value)
              && !panel_mixer_value(1, MIXER_PICK_START, PANEL_ENC_MOVE, 0, &voice, &value));
    }

    /* ---- the mixer's selection: with no channel open the four knobs hold four of the six channels (T-032 part 4, Kevin 2026-12-22: "I press the four pads I want") ---- */
    {
        uint32_t voice, value, n, ok = 1, pick = MIXER_PICK_START, key[PANEL_CHANNELS], shown[4];
        uint8_t started = 0;
        panel_t mixer_page = { .page = PANEL_MIXER };
        for (n = 0; n < PANEL_CHANNELS; n++)
            key[n] = 1u << (n < DRONE_VOICES ? panel_op_key[n] : PANEL_KICK_KEY);
        for (n = 0; n < 4u; n++)
            shown[n] = mixer_pick_strip(pick, n);
        check("a start: OP1, OP2, OP3 and the kick, left to right", MIXER_PICK_START == 0x27u && shown[0] == 0 && shown[1] == 1 && shown[2] == 2 && shown[3] == MIXER_KICK
              && mixer_pick_valid(MIXER_PICK_START));
        check("the selection is no channel: a mask of six bits, one to four of them set (a stored one that is not is bad)",
              !mixer_pick_valid(0) && mixer_pick_valid(1u << 4) && mixer_pick_valid(0x0F) && mixer_pick_valid(0x3C) && !mixer_pick_valid(0x1F) && !mixer_pick_valid(0x3F)
              && !mixer_pick_valid(0x40) && !mixer_pick_valid(0x127) && !mixer_pick_valid(0xFFu));
        check("a hold of OCT+ picks only on the mixer's page with no channel open, with OCT+ held and OCT- not (OCT- with an OP key is the mute)",
              panel_mix_picking(&mixer_page, 0, 1, 0) && !panel_mix_picking(&mixer_page, 3, 1, 0) && !panel_mix_picking(&mixer_page, MIXER_KICK + 1u, 1, 0)
              && !panel_mix_picking(&mixer_page, 0, 0, 0) && !panel_mix_picking(&mixer_page, 0, 1, 1)
              && !panel_mix_picking(&(panel_t){ .page = PANEL_PLAY }, 0, 1, 0) && !panel_mix_picking(&(panel_t){ .page = PANEL_DUCK }, 0, 1, 0));
        pick = panel_mix_pick(pick, &started, key[2]);
        check("the first press of a hold empties the selection and takes its channel: OP3 alone", pick == 1u << 2 && started == 1u);
        pick = panel_mix_pick(pick, &started, key[MIXER_KICK]);
        pick = panel_mix_pick(pick, &started, key[0]);
        pick = panel_mix_pick(pick, &started, key[3]);
        for (n = 0; n < 4u; n++)
            shown[n] = mixer_pick_strip(pick, n);
        check("then OP3, the kick, OP1, OP4 in that order: the knobs are OP1, OP3, OP4, the kick, left to right as on the screen",
              pick == (1u << 0 | 1u << 2 | 1u << 3 | 1u << 5) && shown[0] == 0 && shown[1] == 2 && shown[2] == 3 && shown[3] == MIXER_KICK && mixer_pick_valid(pick));
        pick = panel_mix_pick(pick, &started, key[1]);
        check("a fifth key does nothing", pick == (1u << 0 | 1u << 2 | 1u << 3 | 1u << 5));
        pick = panel_mix_pick(pick, &started, key[3]);
        check("a key already taken does nothing", pick == (1u << 0 | 1u << 2 | 1u << 3 | 1u << 5));
        pick = panel_mix_pick(pick, &started, 0);
        check("no key pressed changes nothing", pick == (1u << 0 | 1u << 2 | 1u << 3 | 1u << 5) && started == 1u);
        started = 0;                            /* OCT+ let go: main.c clears it; a new hold */
        pick = panel_mix_pick(pick, &started, key[4]);
        check("a new hold starts from empty at its first press only: OP5 alone", pick == 1u << 4 && started == 1u);
        pick = panel_mix_pick(pick, &started, key[1]);
        check("and the next press adds to it, kept sorted: OP2 before OP5", pick == (1u << 1 | 1u << 4) && mixer_pick_strip(pick, 0) == 1 && mixer_pick_strip(pick, 1) == 4);
        check("fewer than four keys: the knobs after them hold nothing; the first two hold the two channels' levels",
              panel_mixer_value(0, pick, PANEL_ENC_VALUES, 0, &voice, &value) && voice == 1 && value == MIXER_LEVEL
              && panel_mixer_value(0, pick, PANEL_ENC_VALUES + 1, 0, &voice, &value) && voice == 4 && value == MIXER_LEVEL
              && !panel_mixer_value(0, pick, PANEL_ENC_VALUES + 2, 0, &voice, &value) && !panel_mixer_value(0, pick, PANEL_ENC_VALUES + 3, 0, &voice, &value)
              && !panel_mixer_value(0, pick, PANEL_ENC_VALUES + 2, 1, &voice, &value) && mixer_pick_strip(pick, 2) == PANEL_CHANNELS && mixer_pick_strip(pick, 3) == PANEL_CHANNELS);
        started = 0;
        pick = panel_mix_pick(MIXER_PICK_START, &started, key[0] | key[MIXER_KICK] | key[2]);
        check("keys pressed together in one turn of the loop are all taken (none lost), the first press of the hold still emptying: OP1, OP3, the kick",
              pick == (1u << 0 | 1u << 2 | 1u << 5) && started == 1u);
        pick = panel_mix_pick(pick, &started, key[1] | key[3] | key[4]);
        check("and a turn with more keys than room takes them left to right until it is full: OP1, OP2, OP3, the kick",
              pick == (1u << 0 | 1u << 1 | 1u << 2 | 1u << 5));
        started = 0;
        pick = panel_mix_pick(MIXER_PICK_START, &started, key[0]);
        check("the first press empties the selection even when its key was in it: OP1 alone", pick == 1u && mixer_pick_strip(pick, 1) == PANEL_CHANNELS);
        started = 0;
        pick = panel_mix_pick(MIXER_PICK_START, &started, 1u << 0);     /* a key that is no OP key (F, the first note key) */
        check("a key that is no OP key picks nothing and does not start the hold", pick == MIXER_PICK_START && started == 0u);
        check("with a channel open nothing of this is used: the channel's own values, whatever the selection",
              panel_mixer_value(2, 1u << 4, PANEL_ENC_VALUES, 0, &voice, &value) && voice == 1 && value == MIXER_LEVEL
              && panel_mixer_value(2, 1u << 4, PANEL_ENC_VALUES + 1, 0, &voice, &value) && voice == 1 && value == MIXER_SEND_DELAY);
        for (n = 0; n < 64u; n++)               /* every mask that is valid gives each knob a strip or none, the strips rising */
            if (mixer_pick_valid(n)) {
                uint32_t k, last = 0, count = 0;
                for (k = 0; k < 4u; k++) {
                    uint32_t strip = mixer_pick_strip(n, k);
                    ok &= strip == PANEL_CHANNELS ? k >= count : strip < PANEL_CHANNELS && (!k || strip > last) && (n >> strip & 1u);
                    count += strip < PANEL_CHANNELS, last = strip;
                }
                ok &= count >= 1u && count <= 4u;
            }
        check("every valid selection gives its knobs rising strips, then none", ok);
    }

    /* ---- an encoder turned fast moves its value further ---- */
    {
        uint32_t turned_ms = 0;
        /* a knob's turn: a value of 4 a click (a play knob's) */
        check("no click: nothing, and the time of the last click stays", panel_knob_steps(4, 0, 5000, &turned_ms) == 0 && turned_ms == 0);
        check("a click after a long time: 1, the smallest step", panel_knob_steps(4, 1, 5000, &turned_ms) == 1 && turned_ms == 5000);
        check("notch by notch, a click each 120 ms or more: 1 each, up and down", panel_knob_steps(4, 1, 5120, &turned_ms) == 1
              && panel_knob_steps(4, -1, 5400, &turned_ms) == -1 && panel_knob_steps(4, 1, 5520, &turned_ms) == 1);
        check("a click 100 ms later: half of the value's click, 2", panel_knob_steps(4, 1, 5620, &turned_ms) == 2);
        check("a click 40 ms later: the value's click, 4", panel_knob_steps(4, -1, 5660, &turned_ms) == -4);
        check("a click 20 ms later: twice, 8", panel_knob_steps(4, 1, 5680, &turned_ms) == 8);
        check("a click 5 ms later: four times, 16, the fastest", panel_knob_steps(4, -1, 5685, &turned_ms) == -16);
        check("three clicks in 60 ms: 20 ms each, 8 times three", panel_knob_steps(4, 3, 5745, &turned_ms) == 24);
        check("clicks in the same millisecond: the fastest", panel_knob_steps(4, -2, 5745, &turned_ms) == -32);
        check("then a pause: 1 again", panel_knob_steps(4, 1, 6000, &turned_ms) == 1);
        turned_ms = 0;
        check("a value of 5 a click: 1, 3, 5, 10, 20", panel_knob_steps(5, 1, 1000, &turned_ms) == 1 && panel_knob_steps(5, 1, 1060, &turned_ms) == 3
              && panel_knob_steps(5, 1, 1090, &turned_ms) == 5 && panel_knob_steps(5, 1, 1105, &turned_ms) == 10
              && panel_knob_steps(5, 1, 1110, &turned_ms) == 20);
        turned_ms = 0;
        check("the tempo, 2: 1 BPM a click down to 60 ms a click, then 2, 4, 8", panel_knob_steps(2, 1, 1000, &turned_ms) == 1
              && panel_knob_steps(2, 1, 1060, &turned_ms) == 1 && panel_knob_steps(2, 1, 1090, &turned_ms) == 2
              && panel_knob_steps(2, 1, 1105, &turned_ms) == 4 && panel_knob_steps(2, 1, 1110, &turned_ms) == 8);
        {   /* the steps onto a value: with a click of 1 (panel_fine), and kept in its range */
            param_spec_t by_one = panel_fine(&play_knob_spec[PLAY_TONE]);
            turned_ms = 0;
            check("TONE at 64, one notch: 65; one notch back: 64", param_turned(&by_one, 64, panel_knob_steps(4, 1, 1000, &turned_ms)) == 65
                  && param_turned(&by_one, 65, panel_knob_steps(4, -1, 2000, &turned_ms)) == 64);
            check("a fast turn near the top stops at the top", param_turned(&by_one, 120, panel_knob_steps(4, 2, 2002, &turned_ms)) == 127);
        }
    }

    /* ---- the disruptors: the FX key goes through their pages, the noise, the pulse, the sine, then the play page ---- */
    {
        panel_t fx = { .page = PANEL_PLAY };
        uint32_t fx_channel = 0;
        panel_fx_key(&fx);
        check("the FX key on the play page: the noise", fx.page == PANEL_NOISE && panel_page_dis(fx.page) == DRONE_DIS_NOISE && !panel_in_eoc(&fx)
              && panel_page_lfo(PANEL_NOISE) < 0);
        panel_eoc_select(&fx, &fx_channel, 1);
        check("the end of the chain's SELECT does nothing there", fx.page == PANEL_NOISE);
        panel_fx_key(&fx);
        check("the FX key again: the pulse", fx.page == PANEL_CHOP && panel_page_dis(fx.page) == DRONE_DIS_CHOP);
        panel_fx_key(&fx);
        check("again: the sine", fx.page == PANEL_RING && panel_page_dis(fx.page) == DRONE_DIS_RING);
        panel_fx_key(&fx);
        check("again: the play page, which is no disruptor's", fx.page == PANEL_PLAY && panel_page_dis(fx.page) < 0 && panel_page_dis(PANEL_MIXER) < 0);
        panel_glo_key(&fx);
        panel_fx_key(&fx);
        check("from the mixer too: the noise first", fx.page == PANEL_NOISE);
        panel_fx_key(&fx);
        panel_glo_key(&fx);
        check("the GLO key on a disruptor's page: the end of the chain, on the mixer", fx.page == PANEL_MIXER);
        for (i = 0; i < DRONE_DISRUPTORS; i++)
            check("KNOB1 to KNOB3 are the disruptor's own three values; KNOB4 the voice's amount; ALGORITHM where the voice takes it",
                  panel_dis_spec(i, PANEL_ENC_VALUES) == &drone_dis_spec[i][0] && panel_dis_spec(i, PANEL_ENC_VALUES + 1u) == &drone_dis_spec[i][1]
                  && panel_dis_spec(i, PANEL_ENC_VALUES + 2u) == &drone_dis_spec[i][2] && panel_dis_spec(i, PANEL_ENC_VALUES + 3u) == &drone_dis_send_spec
                  && panel_dis_spec(i, PANEL_ENC_KIND) == &drone_to_spec && !panel_dis_spec(i, 0) && !panel_dis_spec(i, PANEL_ENC_MOVE));
        check("no page, no value", !panel_dis_spec(DRONE_DISRUPTORS, PANEL_ENC_VALUES));
        check("the noise goes into a voice's SOUND; the pulse and the sine change its LEVEL; all three its PITCH or its CUTOFF",
              panel_to_name(DRONE_DIS_NOISE, DRONE_TO_SOUND)[0] == 'S' && panel_to_name(DRONE_DIS_CHOP, DRONE_TO_SOUND)[0] == 'L'
              && panel_to_name(DRONE_DIS_RING, DRONE_TO_SOUND)[0] == 'L' && panel_to_name(DRONE_DIS_RING, DRONE_TO_PITCH)[0] == 'P'
              && panel_to_name(DRONE_DIS_CHOP, DRONE_TO_CUTOFF)[0] == 'C');
    }
    {
        play_voice_t play = { .knob = { [PLAY_STYLE] = STYLE_REED }, .freq = 42u * 128u, .dis = { 90, 0, 30 }, .dis_to = { DRONE_TO_PITCH, 0, 9 } };
        drone_voice_controls_t patch;
        style_patch(&play, &patch);
        check("a voice's amount of each disruptor and where it takes it go into its patch", patch.dis[DRONE_DIS_NOISE] == 90
              && patch.dis_to[DRONE_DIS_NOISE] == DRONE_TO_PITCH && patch.dis[DRONE_DIS_CHOP] == 0 && patch.dis[DRONE_DIS_RING] == 30);
        check("a place that is none: its sound", patch.dis_to[DRONE_DIS_RING] == DRONE_TO_SOUND);
    }

    /* ---- the ENV key and the ENV page; the VCA on the play page (Kevin's D26 to D28, 2026-12-07) ---- */
    {
        panel_t env = { .page = PANEL_PLAY };
        static const int kinds[3] = { 0, PANEL_PLAY_BOW, PANEL_PLAY_SOURCE };
        static const uint8_t layer_knob[3][4] = { { DRONE_ENV_ATTACK, DRONE_ENV_DECAY, DRONE_ENV_SUSTAIN, DRONE_ENV_RELEASE },
                                                  { DRONE_ENV_ATTACK_CURVE, DRONE_ENV_DECAY_CURVE, DRONE_ENV_RELEASE_CURVE, DRONE_ENV_NPARAM },
                                                  { DRONE_ENV_TRIGGER, DRONE_ENV_THRESH, DRONE_ENV_SLOPE, DRONE_ENV_GATE } };
        drone_controls_t c;
        uint32_t k, n, set, ok = 1;
        panel_env_key(&env, 1, 0, 0);
        check("the ENV key pressed: no page yet", env.page == PANEL_PLAY);
        panel_env_key(&env, 0, 1, 0);
        check("let go with nothing turned: the ENV page, which is no other page's", env.page == PANEL_ENV && !panel_in_eoc(&env) && panel_page_lfo(PANEL_ENV) < 0 && panel_page_dis(PANEL_ENV) < 0
              && !strcmp(panel_page_name[PANEL_ENV], "ENV"));
        panel_env_key(&env, 1, 1, 0);
        check("a short press there: Home, the play page (Kevin, 2026-12-22: no page piles on another)", env.page == PANEL_PLAY);
        env.page = PANEL_SEL;
        panel_env_key(&env, 1, 0, 0);
        panel_env_key(&env, 0, 1, 0);
        ok = env.page == PANEL_ENV;
        panel_env_key(&env, 1, 0, 0);
        panel_env_key(&env, 0, 1, 0);
        check("from any page, and Home from its own, not back to the page before", ok && env.page == PANEL_PLAY);
        env.page = PANEL_PLAY;
        panel_env_key(&env, 1, 0, 0);
        panel_env_key(&env, 0, 0, 1);
        panel_env_key(&env, 0, 1, 0);
        check("held on the play page with a knob turned (an envelope's amount): its release opens no page", env.page == PANEL_PLAY);
        for (k = 0, ok = 1; k < 3u; k++)
            for (set = 0; set < PANEL_LAYER_KEYS; set++)
                for (n = 0; n < 4u; n++)
                    ok &= (panel_play_knob(PANEL_ENC_VALUES + n, (int)set, kinds[k]) == PANEL_PLAY_VCA) == (set == PANEL_PLAY_VCA_LAYER && n == 3u)
                          && (set != PANEL_PLAY_VCA_LAYER || panel_banked(PANEL_ENC_VALUES + n, (int)set, kinds[k]) < 0);
        check("the VCA: KNOB4 of white key 10 on every voice with no design (a BOW, a METAL and any other), no other encoder; it has no PLAY_BANKED_ place (its LFO amounts are its own)",
              ok && PANEL_PLAY_VCA == PANEL_PLAY_HOWL + (int32_t)DRONE_HOWL_NPARAM && panel_play_howl(PANEL_PLAY_VCA) < 0 && panel_play_design(PANEL_PLAY_VCA) < 0);
        for (set = 0, ok = 1; set < PANEL_ENV_NSET; set++)
            for (n = 0; n < 4u; n++) {
                panel_bank_holds_t value = panel_env_holds(set, PANEL_ENC_VALUES + n, 0), amount = panel_env_holds(set, PANEL_ENC_VALUES + n, 1);
                ok &= layer_knob[set][n] < DRONE_ENV_NPARAM ? value.kind == PANEL_HOLDS_VALUE && value.which == layer_knob[set][n] && amount.kind == PANEL_HOLDS_AMOUNT
                                                             && amount.which == layer_knob[set][n]
                                                           : value.kind == PANEL_HOLDS_NOTHING && amount.kind == PANEL_HOLDS_NOTHING;
            }
        check("the ENV page's layers, white keys 1 to 3: ATTACK DECAY SUSTAIN RELEASE, the three CURVEs, TRIGGER THRESH SLOPE GATE; the LFO key held: the source's amount onto each",
              ok && PANEL_ENV_NSET == 3u);
        check("ALGORITHM holds nothing now, held or not; SELECT and PRESETS hold nothing",
              panel_env_holds(PANEL_ENV_ADSR, PANEL_ENC_KIND, 0).kind == PANEL_HOLDS_NOTHING && panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_KIND, 1).kind == PANEL_HOLDS_NOTHING
              && panel_env_holds(PANEL_ENV_ADSR, 0, 0).kind == PANEL_HOLDS_NOTHING && panel_env_holds(PANEL_ENV_ADSR, PANEL_ENC_MOVE, 0).kind == PANEL_HOLDS_NOTHING
              && panel_env_holds(PANEL_ENV_ADSR, PANEL_ENC_MOVE, 1).kind == PANEL_HOLDS_NOTHING);
        memset(&c, 0, sizeof c);
        c.env[3][DRONE_ENV_ATTACK] = 120;
        panel_env_apply(&c, 3, KNOB_FROM_LFO + 7u, panel_env_holds(PANEL_ENV_ADSR, PANEL_ENC_VALUES, 0), 20, 0);
        ok = c.env[3][DRONE_ENV_ATTACK] == 127u;
        panel_env_apply(&c, 3, KNOB_FROM_LFO + 7u, panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_VALUES, 0), 30, 0);
        ok &= c.env[3][DRONE_ENV_TRIGGER] == DRONE_TRIG_N - 1u;     /* a list: it stops at its end */
        panel_env_apply(&c, 3, KNOB_FROM_LFO + 7u, panel_env_holds(PANEL_ENV_ADSR, PANEL_ENC_VALUES + 2u, 0), 1, 1);
        ok &= c.env[3][DRONE_ENV_SUSTAIN] == 50u;           /* OCT- held: to the next of its places (its middle) */
        panel_env_apply(&c, 3, KNOB_FROM_LFO + 7u, panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_VALUES + 3u, 1), 40, 0);
        ok &= panel_cable_amount(c.env_mod[3][DRONE_ENV_GATE], KNOB_FROM_LFO + 7u) == 40 && !panel_cable_amount(c.env_mod[3][DRONE_ENV_GATE], KNOB_FROM_LFO + 6u);
        panel_env_apply(&c, 3, KNOB_FROM_LFO + 7u, panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_VALUES + 3u, 1), 1, 1);
        ok &= panel_cable_amount(c.env_mod[3][DRONE_ENV_GATE], KNOB_FROM_LFO + 7u) == 50;
        check("a turn on the ENV page: the shown envelope's value in its range (OCT- to its places); held, the source LFO's amount", ok);
        check("SELECT: ENV 1 to 12, it stops at the ends", panel_bank_select(0, -3) == 0u && panel_bank_select(10, 5) == DRONE_ENVS - 1u && DRONE_ENVS == DRONE_BANK_LFOS);
        {   /* a switch (TRIGGER, SLOPE, GATE) goes one stop a click, with OCT- held too: its snap places (bottom, middle, start, top) are not its stops */
            static drone_controls_t sw;
            uint32_t at, stops_ok = 1;
            memset(&sw, 0, sizeof sw);
            sw.env[3][DRONE_ENV_TRIGGER] = DRONE_TRIG_SEQ + 3u;
            sw.bank[4][DRONE_BANK_TRIGGER] = DRONE_TRIG_SEQ + 3u;
            for (at = 0; at < 4u; at++) {
                panel_env_apply(&sw, 3, KNOB_FROM_LFO, panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_VALUES, 0), 1, 1);
                panel_bank_apply(&sw, 4, KNOB_FROM_LFO, panel_bank_holds(PANEL_BANK_TRIG, PANEL_ENC_VALUES, 0, 0), 1, 1);
                stops_ok &= sw.env[3][DRONE_ENV_TRIGGER] == DRONE_TRIG_SEQ + 4u + at && sw.bank[4][DRONE_BANK_TRIGGER] == DRONE_TRIG_SEQ + 4u + at;
            }
            panel_env_apply(&sw, 3, KNOB_FROM_LFO, panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_VALUES, 0), -1, 1);
            panel_bank_apply(&sw, 4, KNOB_FROM_LFO, panel_bank_holds(PANEL_BANK_TRIG, PANEL_ENC_VALUES, 0, 0), -1, 1);
            stops_ok &= sw.env[3][DRONE_ENV_TRIGGER] == DRONE_TRIG_SEQ + 6u && sw.bank[4][DRONE_BANK_TRIGGER] == DRONE_TRIG_SEQ + 6u;
            panel_env_apply(&sw, 3, KNOB_FROM_LFO, panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_VALUES + 2u, 0), 1, 1);
            panel_env_apply(&sw, 3, KNOB_FROM_LFO, panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_VALUES + 3u, 0), 1, 1);
            panel_bank_apply(&sw, 4, KNOB_FROM_LFO, panel_bank_holds(PANEL_BANK_TRIG, PANEL_ENC_VALUES + 2u, 0, 0), 1, 1);
            stops_ok &= sw.env[3][DRONE_ENV_SLOPE] == DRONE_SLOPE_FALL && sw.env[3][DRONE_ENV_GATE] == DRONE_GATE_TRIG && sw.bank[4][DRONE_BANK_SLOPE] == DRONE_SLOPE_FALL;
            panel_env_apply(&sw, 3, KNOB_FROM_LFO, panel_env_holds(PANEL_ENV_TRIG, PANEL_ENC_VALUES + 1u, 0), 1, 1);
            check("OCT- held, one click: TRIGGER goes one stop on the ENV page and the LFO page, SLOPE and GATE their other stop; THRESH still snaps (from 0 to its middle)", stops_ok
                  && sw.env[3][DRONE_ENV_THRESH] == 100);
        }
    }

    /* ---- the LFO key and the bank's page (V0.32) ---- */
    {
        panel_t bank = { .page = PANEL_PLAY };
        panel_lfo_key(&bank, 1, 0, 0);
        check("the LFO key pressed: no page yet", bank.page == PANEL_PLAY);
        panel_lfo_key(&bank, 0, 1, 0);
        check("let go with nothing turned: the bank's page, which is no other page's", bank.page == PANEL_BANK && !panel_in_eoc(&bank)
              && panel_page_lfo(PANEL_BANK) < 0 && panel_page_dis(PANEL_BANK) < 0);
        panel_lfo_key(&bank, 1, 1, 0);
        check("a short press there: Home, the play page", bank.page == PANEL_PLAY);
        bank.page = PANEL_REVERB;
        panel_lfo_key(&bank, 1, 0, 0);
        panel_lfo_key(&bank, 0, 1, 0);
        panel_lfo_key(&bank, 1, 0, 0);
        panel_lfo_key(&bank, 0, 1, 0);
        check("from any page, and Home from its own, not back to the page before", bank.page == PANEL_PLAY);
        bank.page = PANEL_REVERB;
        panel_lfo_key(&bank, 1, 0, 0);
        panel_lfo_key(&bank, 0, 0, 1);
        panel_lfo_key(&bank, 0, 0, 0);
        panel_lfo_key(&bank, 0, 1, 0);
        check("a knob turned or a white key pressed while it is down: its release opens no page", bank.page == PANEL_REVERB);
        panel_lfo_key(&bank, 1, 0, 1);
        panel_lfo_key(&bank, 0, 1, 0);
        check("a turn in the same turn of the loop as the press counts too", bank.page == PANEL_REVERB);
        panel_lfo_key(&bank, 1, 0, 0);
        panel_lfo_key(&bank, 0, 1, 0);
        check("the next short press opens it again", bank.page == PANEL_BANK);
        panel_lfo_key(&bank, 1, 0, 0);
        panel_lfo_key(&bank, 0, 0, 1);
        panel_lfo_key(&bank, 0, 1, 0);
        check("on the bank's page too: a turn while it is down keeps the page", bank.page == PANEL_BANK);
        panel_glo_key(&bank);
        check("GLO on the bank's page: the end of the chain, on the module open before it (the reverb: the LFO key kept it)", bank.page == PANEL_REVERB);
        panel_lfo_key(&bank, 1, 1, 0);
        panel_fx_key(&bank);
        check("FX on the bank's page: the noise, as from the play page", bank.page == PANEL_NOISE);
        panel_lfo_key(&bank, 1, 1, 0);
        panel_lfo_key(&bank, 1, 1, 0);
        check("the noise, the bank's page, and Home, not the noise again", bank.page == PANEL_PLAY);
    }
    /* ---- the four page keys never stack pages (Kevin, 2026-12-22: "When I select the Enveloppe button and then select Séquenceur, it stacks them as layers... I want clicking
     * Séquenceur after Enveloppe to exit the Enveloppe view instead of stacking... it should bring me back to Home") ---- */
    {
        uint32_t a, b, pair_ok = 1, twice_ok = 1, eoc_ok = 1, kick_ok = 1, glo_ok = 1;
        for (a = 0; a < KEY_N; a++) {
            panel_t twice = { .page = PANEL_PLAY }, from_mixer = { .page = PANEL_MIXER }, with_kick = { .page = PANEL_KICK, .kick = 1 };
            press_page_key(&twice, a);
            press_page_key(&twice, a);
            twice_ok &= twice.page == PANEL_PLAY;
            press_page_key(&from_mixer, a);
            eoc_ok &= from_mixer.page == page_key_page[a];
            press_page_key(&from_mixer, a);
            eoc_ok &= from_mixer.page == PANEL_PLAY;
            panel_glo_key(&from_mixer);
            glo_ok &= from_mixer.page == PANEL_MIXER;                   /* GLO still finds the module that was open */
            press_page_key(&with_kick, a);
            kick_ok &= with_kick.page == page_key_page[a];
            press_page_key(&with_kick, a);
            kick_ok &= with_kick.page == PANEL_KICK && with_kick.kick;
            for (b = 0; b < KEY_N; b++) {
                panel_t pair = { .page = PANEL_PLAY };
                press_page_key(&pair, a);
                press_page_key(&pair, b);
                pair_ok &= pair.page == (a == b ? PANEL_PLAY : page_key_page[b]);   /* another page key opens its own page: no stack; its second press never lands on the first key's page */
                if (a != b) {
                    press_page_key(&pair, b);
                    pair_ok &= pair.page == PANEL_PLAY;
                }
            }
        }
        check("each page key twice, from the play page: Home", twice_ok);
        check("each key after another (ENV then SEQ then SEQ, SEQ then ENV then ENV, LFO, ENV, SEL, SEQ in every pair): the second's page, then the play page, never the first's", pair_ok);
        check("each key twice from the mixer: its page, then the play page", eoc_ok);
        check("and GLO then opens the mixer, the module that was open", glo_ok);
        check("with the kick selected, each key twice lands on the kick's page", kick_ok);
        {
            panel_t held = { .page = PANEL_PLAY, .eoc_page = PANEL_DELAY }, from_reverb = { .page = PANEL_REVERB };
            panel_env_key(&held, 1, 0, 0);
            panel_env_key(&held, 0, 0, 1);
            panel_env_key(&held, 0, 1, 0);
            panel_lfo_key(&held, 1, 0, 0);
            panel_lfo_key(&held, 0, 0, 1);
            panel_lfo_key(&held, 0, 1, 0);
            check("ENV or LFO held with a knob turned still opens nothing", held.page == PANEL_PLAY && held.eoc_page == PANEL_DELAY);
            press_page_key(&from_reverb, KEY_SEQ);
            panel_glo_key(&from_reverb);
            check("leaving a module of the end of the chain by a page key keeps it for GLO (the reverb here), as HOME does", from_reverb.page == PANEL_REVERB);
        }
    }

    {
        static const uint8_t white[11] = { 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26 };
        uint32_t keys = 0, l;
        play_voice_t voices[DRONE_VOICES] = { { 0 } };
        static drone_controls_t used_c;             /* the kick's, its sequencer's and the envelopes' cables, for panel_bank_used and panel_env_used */
        for (l = 0; l < 11u; l++)               /* the eleven white keys right of the layers' five: they choose nothing */
            keys |= 1u << white[l];
        check("the white keys from the sixth choose no layer: nothing on the bank's page", panel_layer_of_keys(keys, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) < 0);
        check("the five leftmost white keys (keys 0, 2, 4, 6, 7): the layers 1 to 5 (WAVE, STEPS, LOOP, MORE, TRIG), the first layer on the first key whatever the number of layers", panel_layer_of_keys(1u << 0, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) == PANEL_BANK_WAVE
              && panel_layer_of_keys(1u << 2, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) == PANEL_BANK_STEPS && panel_layer_of_keys(1u << 4, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) == PANEL_BANK_LOOP
              && panel_layer_of_keys(1u << 6, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) == PANEL_BANK_MORE && panel_layer_of_keys(1u << 7, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) == PANEL_BANK_TRIG
              && PANEL_BANK_NSET == 5 && PANEL_BANK_TRIG == 4 && panel_layer_key[PANEL_BANK_TRIG] == 7);
        check("no layer for the sixth white key, a black key, or none", panel_layer_of_keys(1u << 9, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) < 0
              && panel_layer_of_keys(1u << 1 | 1u << 3, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) < 0 && panel_layer_of_keys(0, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) < 0);
        check("two of them at once: the one on the left", panel_layer_of_keys(1u << 4 | 1u << 2, PANEL_LAYERS_FIRST(PANEL_BANK_NSET)) == PANEL_BANK_STEPS);
        {
            uint32_t sets = 1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 7;
            check("their lights: the five keys; the layer in hand's blinks as a muted OP's: off for the last quarter of every second beat",
                  panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_WAVE, 0) == sets && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_WAVE, 895) == sets
                  && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_WAVE, 1000) == (sets & ~(1u << 0))
                  && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_STEPS, 1023) == (sets & ~(1u << 2))
                  && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_LOOP, 896) == (sets & ~(1u << 4))
                  && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_MORE, 1000) == (sets & ~(1u << 6))
                  && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_TRIG, 1000) == (sets & ~(1u << 7))
                  && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_LOOP, 1024) == sets
                  && panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), 9, 1000) == (sets & ~(1u << 0)) && !(panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), PANEL_BANK_LOOP, 0) & keys));
        }
        {
            uint32_t shown = 4, source = 9;
            panel_bank_choose(&shown, &source, 1, -7);
            check("the LFO key held on the bank's page: SELECT chooses the source, the shown LFO stays", source == 2 && shown == 4);
            panel_bank_choose(&shown, &source, 1, 3);
            check("and on", source == 5 && shown == 4);
            panel_bank_choose(&shown, &source, 0, 3);
            check("the key up: SELECT shows another LFO, the source stays", shown == 7 && source == 5);
            panel_bank_choose(&shown, &source, 0, -2);
            check("and back", shown == 5 && source == 5);
            panel_bank_choose(&shown, &source, 0, 0);
            check("no click: no change", shown == 5 && source == 5);
            panel_bank_choose(&shown, &source, 0, 40);
            check("it stops at the twelfth LFO, and at the first", shown == 11 && (panel_bank_choose(&shown, &source, 0, -40), shown == 0));
        }
        check("the page starts with the WAVE knobs", (panel_t){ 0 }.bank_set == PANEL_BANK_WAVE);

        check("SELECT: the LFO on the screen, 1 to 12, it stops at the ends", panel_bank_select(0, 1) == 1 && panel_bank_select(0, -1) == 0
              && panel_bank_select(10, 5) == DRONE_BANK_LFOS - 1 && panel_bank_select(11, -100) == 0 && panel_bank_select(99, 0) == DRONE_BANK_LFOS - 1);
        {
            /* each layer's four knobs: KNOB1 .. KNOB4 */
            static const uint8_t held_by[PANEL_BANK_NSET][4] = {
                { DRONE_BANK_RATE, DRONE_BANK_WIDTH, DRONE_BANK_LEVEL, DRONE_BANK_OFFSET },
                { DRONE_BANK_PROB, DRONE_BANK_STEPS, DRONE_BANK_TRIGS, DRONE_BANK_SHIFT },
                { DRONE_BANK_LOOP, DRONE_BANK_NAP, DRONE_BANK_WAKE, DRONE_BANK_LSHIFT },
                { DRONE_BANK_PHASE, DRONE_BANK_SLEW, DRONE_BANK_PAD, DRONE_BANK_RAND },
                { DRONE_BANK_TRIGGER, DRONE_BANK_THRESH, DRONE_BANK_SLOPE, DRONE_BANK_NPARAM },      /* the fifth layer's fourth place is empty */
            };
            uint32_t set, n, values = 1, amounts = 1;
            for (set = 0; set < PANEL_BANK_NSET; set++)
                for (n = 0; n < 4; n++) {
                    panel_bank_holds_t a = panel_bank_holds(set, PANEL_ENC_VALUES + n, 0, 0);
                    panel_bank_holds_t h = panel_bank_holds(set, PANEL_ENC_VALUES + n, 1, 0), hs = panel_bank_holds(set, PANEL_ENC_VALUES + n, 1, 1);
                    if (held_by[set][n] == DRONE_BANK_NPARAM) {     /* an empty place holds nothing, held or not */
                        values &= a.kind == PANEL_HOLDS_NOTHING && h.kind == PANEL_HOLDS_NOTHING && hs.kind == PANEL_HOLDS_NOTHING && panel_bank_cable(set, n) == DRONE_BANK_NCABLED;
                        continue;
                    }
                    values &= a.kind == PANEL_HOLDS_VALUE && a.which == held_by[set][n];
                    amounts &= h.kind == PANEL_HOLDS_AMOUNT && drone_bank_cabled_param[h.which] == held_by[set][n] && h.which == panel_bank_cable(set, n)
                                 && hs.kind == PANEL_HOLDS_AMOUNT && hs.which == h.which;
                }
            check("WAVE: RATE WIDTH LEVEL OFFSET; STEPS: PROB STEPS TRIGS SHIFT; LOOP: LOOP NAP WAKE L SHIFT; MORE: PHASE SLEW PAD RAND; TRIG: TRIGGER THRESH SLOPE and a fourth place that holds nothing", values);
            check("the LFO key held: each knob is the amount onto the value it holds, in each layer (the MORE and TRIG layers too), whatever the sync",
                  amounts && DRONE_BANK_TO_TRIGGER == 4 * PANEL_BANK_TRIG && DRONE_BANK_NCABLED == 4 * PANEL_BANK_TRIG + 3 && panel_bank_cable(PANEL_BANK_NSET, 0) == DRONE_BANK_NCABLED
                  && panel_bank_cable(PANEL_BANK_MORE, 4) == DRONE_BANK_NCABLED && panel_bank_cable(PANEL_BANK_TRIG, 2) == DRONE_BANK_TO_SLOPE);
        }
        check("a synced LFO: KNOB1 of the WAVE knobs is its RATIO; the other layers do not change",
              panel_bank_holds(PANEL_BANK_WAVE, PANEL_ENC_VALUES, 0, 1).which == DRONE_BANK_RATIO
              && panel_bank_holds(PANEL_BANK_STEPS, PANEL_ENC_VALUES, 0, 1).which == DRONE_BANK_PROB
              && panel_bank_holds(PANEL_BANK_LOOP, PANEL_ENC_VALUES, 0, 1).which == DRONE_BANK_LOOP
              && panel_bank_holds(PANEL_BANK_MORE, PANEL_ENC_VALUES, 0, 1).which == DRONE_BANK_PHASE);
        check("ALGORITHM: the SHAPE; in the MORE layer: the RANGE; the LFO key held: nothing",
              panel_bank_holds(PANEL_BANK_STEPS, PANEL_ENC_KIND, 0, 0).kind == PANEL_HOLDS_VALUE && panel_bank_holds(PANEL_BANK_STEPS, PANEL_ENC_KIND, 0, 0).which == DRONE_BANK_SHAPE
              && panel_bank_holds(PANEL_BANK_LOOP, PANEL_ENC_KIND, 0, 1).which == DRONE_BANK_SHAPE
              && panel_bank_holds(PANEL_BANK_MORE, PANEL_ENC_KIND, 0, 1).which == DRONE_BANK_RANGE
              && panel_bank_holds(PANEL_BANK_WAVE, PANEL_ENC_KIND, 1, 0).kind == PANEL_HOLDS_NOTHING
              && panel_bank_holds(PANEL_BANK_MORE, PANEL_ENC_KIND, 1, 0).kind == PANEL_HOLDS_NOTHING);
        {
            uint32_t set, e, ok = 1;
            for (set = 0; set < PANEL_BANK_NSET; set++)
                for (e = 0; e < 2u; e++)
                    ok &= panel_bank_holds(set, PANEL_ENC_MOVE, (int)e, 0).kind == PANEL_HOLDS_NOTHING && panel_bank_holds(set, PANEL_ENC_MOVE, (int)e, 1).kind == PANEL_HOLDS_NOTHING;
            check("PRESETS holds nothing on the bank's page, with the LFO key held or not, in each layer: the tempo is on the SEL page now", ok);
        }
        check("SELECT holds none of these: it chooses the LFO", panel_bank_holds(PANEL_BANK_WAVE, 0, 0, 0).kind == PANEL_HOLDS_NOTHING
              && panel_bank_holds(PANEL_BANK_WAVE, 0, 1, 0).kind == PANEL_HOLDS_NOTHING && panel_bank_holds(PANEL_BANK_WAVE, 7, 0, 0).kind == PANEL_HOLDS_NOTHING);
        check("a set out of range is the WAVE set", panel_bank_holds(9, PANEL_ENC_VALUES + 1, 0, 0).which == DRONE_BANK_WIDTH);

        check("the RATE after its knob's steps; it stops at 0 and 127", panel_bank_turned(DRONE_BANK_RATE, 40, 2, 0) == 42
              && panel_bank_turned(DRONE_BANK_RATE, 40, -1, 0) == 39 && panel_bank_turned(DRONE_BANK_RATE, 126, 10, 0) == 127
              && panel_bank_turned(DRONE_BANK_RATE, 1, -10, 0) == 0 && drone_bank_spec[DRONE_BANK_RATE].start == 40);
        check("the RATIO: one of its 26 a click, it stops at the ends", panel_bank_turned(DRONE_BANK_RATIO, 6, 1, 0) == 7
              && panel_bank_turned(DRONE_BANK_RATIO, 23, 5, 0) == DRONE_BANK_RATIOS - 1 && panel_bank_turned(DRONE_BANK_RATIO, 0, -1, 0) == 0
              && DRONE_BANK_RATIOS == 26
              && drone_bank_spec[DRONE_BANK_RATIO].per_click == 1);
        check("the WIDTH", panel_bank_turned(DRONE_BANK_WIDTH, 50, 5, 0) == 55 && panel_bank_turned(DRONE_BANK_WIDTH, 50, -500, 0) == 0);
        check("the PHASE: round the cycle at both ends, 1 a step (2.8 degrees)", panel_bank_turned(DRONE_BANK_PHASE, 0, 4, 0) == 4
              && panel_bank_turned(DRONE_BANK_PHASE, 124, 4, 0) == 0 && panel_bank_turned(DRONE_BANK_PHASE, 0, -4, 0) == 124
              && panel_bank_turned(DRONE_BANK_PHASE, 127, 1, 0) == 0 && panel_bank_turned(DRONE_BANK_PHASE, 0, -1, 0) == 127
              && panel_bank_turned(DRONE_BANK_PHASE, 8, 132, 0) == 12 && panel_bank_turned(DRONE_BANK_PHASE, 8, -100000, 0) < 128
              && panel_bank_turned(DRONE_BANK_PHASE, 200, 1, 0) < 128);
        check("the SLEW, the LEVEL", panel_bank_turned(DRONE_BANK_SLEW, 0, 8, 0) == 8
              && panel_bank_turned(DRONE_BANK_LEVEL, 100, -1, 0) == 99 && panel_bank_turned(DRONE_BANK_LEVEL, 100, 5, 0) == 100);
        check("the OFFSET, from its middle, -100 % .. +100 %", panel_bank_turned(DRONE_BANK_OFFSET, 100, 20, 0) == 120
              && panel_bank_turned(DRONE_BANK_OFFSET, 100, -1, 0) == 99 && panel_bank_turned(DRONE_BANK_OFFSET, 190, 25, 0) == 200
              && panel_bank_turned(DRONE_BANK_OFFSET, 3, -5, 0) == 0);
        check("the PROB, 0 .. 100 %", panel_bank_turned(DRONE_BANK_PROB, 100, -40, 0) == 60
              && panel_bank_turned(DRONE_BANK_PROB, 60, 1, 0) == 61 && panel_bank_turned(DRONE_BANK_PROB, 99, 15, 0) == 100);
        check("with the snap key: the LEVEL to 0, 50, 100; the OFFSET to -100 %, none, +100 %; the RATE to 0, its start (40), its middle (64), its top",
              panel_bank_turned(DRONE_BANK_LEVEL, 30, 1, 1) == 50 && panel_bank_turned(DRONE_BANK_LEVEL, 50, 1, 1) == 100
              && panel_bank_turned(DRONE_BANK_LEVEL, 30, -1, 1) == 0 && panel_bank_turned(DRONE_BANK_OFFSET, 130, -1, 1) == 100
              && panel_bank_turned(DRONE_BANK_OFFSET, 100, -1, 1) == 0 && panel_bank_turned(DRONE_BANK_OFFSET, 100, 1, 1) == 200
              && panel_bank_turned(DRONE_BANK_RATE, 100, -1, 1) == 64 && panel_bank_turned(DRONE_BANK_RATE, 64, -1, 1) == 40
              && panel_bank_turned(DRONE_BANK_RATE, 40, -1, 1) == 0 && panel_bank_turned(DRONE_BANK_RATE, 100, 1, 1) == 127
              && panel_bank_turned(DRONE_BANK_RATE, 10, 2, 1) == 64);
        check("with the snap key: the PHASE to 0, half a cycle, its end; TRIGS never below 1", panel_bank_turned(DRONE_BANK_PHASE, 10, 1, 1) == 64
              && panel_bank_turned(DRONE_BANK_PHASE, 64, 1, 1) == 127 && panel_bank_turned(DRONE_BANK_PHASE, 10, -1, 1) == 0
              && panel_bank_turned(DRONE_BANK_TRIGS, 4, -1, 1) == 1 && panel_bank_turned(DRONE_BANK_TRIGS, 4, 1, 1) == 8);
        check("STEPS 0 (none) .. 16, PAD and RAND 0 .. 8, SHIFT 0 .. 15: one a click", panel_bank_turned(DRONE_BANK_STEPS, 0, 1, 0) == 1
              && panel_bank_turned(DRONE_BANK_STEPS, 15, 9, 0) == 16 && panel_bank_turned(DRONE_BANK_STEPS, 1, -1, 0) == 0
              && panel_bank_turned(DRONE_BANK_PAD, 7, 4, 0) == 8 && panel_bank_turned(DRONE_BANK_RAND, 1, -4, 0) == 0
              && panel_bank_turned(DRONE_BANK_SHIFT, 14, 1, 0) == 15 && panel_bank_turned(DRONE_BANK_SHIFT, 15, 1, 0) == 15);
        check("TRIGS and WAKE never go below 1", panel_bank_turned(DRONE_BANK_TRIGS, 1, -1, 0) == 1 && panel_bank_turned(DRONE_BANK_TRIGS, 4, -100, 0) == 1
              && panel_bank_turned(DRONE_BANK_TRIGS, 0, 0, 0) == 1 && panel_bank_turned(DRONE_BANK_TRIGS, 15, 3, 0) == 16
              && panel_bank_turned(DRONE_BANK_WAKE, 1, -1, 0) == 1 && panel_bank_turned(DRONE_BANK_WAKE, 2, -100000, 0) == 1
              && panel_bank_turned(DRONE_BANK_WAKE, 7, 5, 0) == 8);
        check("LOOP 0 (none) .. 32, NAP 0 .. 8, L SHIFT 0 .. 8", panel_bank_turned(DRONE_BANK_LOOP, 0, 4, 0) == 4 && panel_bank_turned(DRONE_BANK_LOOP, 30, 5, 0) == 32
              && panel_bank_turned(DRONE_BANK_NAP, 1, -1, 0) == 0 && panel_bank_turned(DRONE_BANK_NAP, 7, 3, 0) == 8
              && panel_bank_turned(DRONE_BANK_LSHIFT, 0, 9, 0) == 8);
        check("the SHAPE: GATE .. SOFT_RANDOM, and it stops there", panel_bank_turned(DRONE_BANK_SHAPE, DRONE_BANK_SINE, 1, 0) == DRONE_BANK_HUMP
              && panel_bank_turned(DRONE_BANK_SHAPE, DRONE_BANK_RANDOM, 3, 0) == DRONE_BANK_SOFT_RANDOM && panel_bank_turned(DRONE_BANK_SHAPE, DRONE_BANK_RATCHET2, -4, 0) == DRONE_BANK_GATE);
        check("the RANGE: BOTH, then UP", panel_bank_turned(DRONE_BANK_RANGE, 0, 1, 0) == 1 && panel_bank_turned(DRONE_BANK_RANGE, 1, 3, 0) == 1
              && panel_bank_turned(DRONE_BANK_RANGE, 1, -1, 0) == 0);
        {
            uint8_t knob[DRONE_BANK_NPARAM] = { 0 };
            knob[DRONE_BANK_SHAPE] = DRONE_BANK_SINE;
            panel_bank_turn(knob, DRONE_BANK_SHAPE, 2, 0);
            check("a new SHAPE sets the RANGE it fits: EXP up only", knob[DRONE_BANK_SHAPE] == DRONE_BANK_EXP && knob[DRONE_BANK_RANGE] == 1
                  && !drone_bank_both_ways[DRONE_BANK_EXP]);
            panel_bank_turn(knob, DRONE_BANK_SHAPE, -8, 0);
            check("GATE both ways", knob[DRONE_BANK_SHAPE] == DRONE_BANK_GATE && knob[DRONE_BANK_RANGE] == 0 && drone_bank_both_ways[DRONE_BANK_GATE]);
            panel_bank_turn(knob, DRONE_BANK_SHAPE, 1, 0);
            check("RATCHET 2 up only", knob[DRONE_BANK_SHAPE] == DRONE_BANK_RATCHET2 && knob[DRONE_BANK_RANGE] == 1);
            panel_bank_turn(knob, DRONE_BANK_RANGE, -1, 0);
            check("the RANGE turned: the shape stays", knob[DRONE_BANK_SHAPE] == DRONE_BANK_RATCHET2 && knob[DRONE_BANK_RANGE] == 0);
            knob[DRONE_BANK_SHAPE] = DRONE_BANK_SOFT_RANDOM;
            knob[DRONE_BANK_RANGE] = 1;
            panel_bank_turn(knob, DRONE_BANK_SHAPE, 1, 0);
            check("a turn at the end, where the SHAPE does not change: the RANGE set by hand stays", knob[DRONE_BANK_SHAPE] == DRONE_BANK_SOFT_RANDOM
                  && knob[DRONE_BANK_RANGE] == 1);
            panel_bank_turn(knob, DRONE_BANK_TRIGS, -3, 0);
            panel_bank_turn(knob, DRONE_BANK_LEVEL, 10, 0);
            check("any other value: only that one", knob[DRONE_BANK_TRIGS] == 1 && knob[DRONE_BANK_LEVEL] == 10 && knob[DRONE_BANK_RANGE] == 1);
        }
        {
            /* the bank's page, the LFO key up: an encoder turns LFO 4's own values; held: LFO 9's amounts onto them */
            static drone_controls_t c, before;
            uint32_t set, e, ok = 1;
            c.tempo = 60;
            for (e = 0; e < DRONE_BANK_NPARAM; e++)
                c.bank[4][e] = drone_bank_spec[e].start;
            panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(PANEL_BANK_STEPS, PANEL_ENC_VALUES + 2, 0, 0), 2, 0);
            panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(PANEL_BANK_WAVE, PANEL_ENC_KIND, 0, 0), 2, 0);
            panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(PANEL_BANK_WAVE, PANEL_ENC_MOVE, 0, 0), -5, 0);
            check("the key up: the knobs move the shown LFO's own values, ALGORITHM its SHAPE; PRESETS moves nothing (the tempo is on the SEL page)", c.bank[4][DRONE_BANK_TRIGS] == 6
                  && c.bank[4][DRONE_BANK_SHAPE] == DRONE_BANK_EXP && c.bank[4][DRONE_BANK_RANGE] == 1 && c.tempo == 60);
            panel_sel_apply(&c, KNOB_FROM_LFO + 9u, PANEL_SEL_TEMPO, 0, -5, 0);
            panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(PANEL_BANK_MORE, PANEL_ENC_VALUES + 1, 0, 0), 12, 0);
            panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(PANEL_BANK_MORE, PANEL_ENC_KIND, 0, 0), -1, 0);
            check("the MORE layer: KNOB2 is the SLEW, ALGORITHM the RANGE", c.bank[4][DRONE_BANK_SLEW] == 12 && c.bank[4][DRONE_BANK_RANGE] == 0
                  && c.bank[4][DRONE_BANK_SHAPE] == DRONE_BANK_EXP);
            panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(PANEL_BANK_WAVE, PANEL_ENC_VALUES + 2, 0, 0), -1, 1);
            panel_sel_apply(&c, KNOB_FROM_LFO + 9u, PANEL_SEL_TEMPO, 0, 1, 1);
            check("with the snap key: the LEVEL from 100 to 50, the tempo from 55 to 60", c.bank[4][DRONE_BANK_LEVEL] == 50 && c.tempo == 60);
            c.bank[4][DRONE_BANK_LEVEL] = 100;
            c.bank[4][DRONE_BANK_SLEW] = 0;
            c.bank[4][DRONE_BANK_RANGE] = 1;
            c.tempo = 55;
            before = c;
            for (set = 0; set < PANEL_BANK_NSET; set++)
                for (e = PANEL_ENC_KIND; e <= PANEL_ENC_MOVE; e++)
                    panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(set, e, 1, 1), 15, 0);
            for (e = 0; e < DRONE_BANK_NCABLED; e++)    /* the five layers' */
                ok &= panel_cable_amount(c.bank_mod[4][e], KNOB_FROM_LFO + 9u) == 15 && panel_cable_amount(c.bank_mod[4][e], KNOB_FROM_LFO + 8u) == 0
                      && panel_cable_amount(c.bank_mod[9][e], KNOB_FROM_LFO + 4u) == 0;
            check("the key held: the five layers' knobs are LFO 9's amounts onto LFO 4's nineteen values", ok);
            check("and PRESETS holds no amount onto the tempo any more: no knob of the bank's page moves it", knob_still(c.tempo_mod));
            check("the key held, no knob moves the shown LFO's own values or the tempo",
                  !memcmp(c.bank, before.bank, sizeof c.bank) && c.tempo == before.tempo);
            panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(PANEL_BANK_LOOP, PANEL_ENC_VALUES + 3, 1, 0), -2, 0);
            panel_sel_apply(&c, KNOB_FROM_LFO + 9u, PANEL_SEL_TEMPO, 1, 100, 0);
            check("an amount stops at -100 and 100", panel_cable_amount(c.bank_mod[4][DRONE_BANK_TO_LSHIFT], KNOB_FROM_LFO + 9u) == 13 && panel_cable_amount(c.tempo_mod, KNOB_FROM_LFO + 9u) == 100);
            panel_bank_apply(&c, 4, KNOB_FROM_LFO + 9u, panel_bank_holds(PANEL_BANK_LOOP, PANEL_ENC_VALUES + 3, 1, 0), 1, 1);
            panel_sel_apply(&c, KNOB_FROM_LFO + 9u, PANEL_SEL_TEMPO, 1, -1, 1);
            check("with the snap key: an amount to the next of -100, -50, 0, 50, 100", panel_cable_amount(c.bank_mod[4][DRONE_BANK_TO_LSHIFT], KNOB_FROM_LFO + 9u) == 50
                  && panel_cable_amount(c.tempo_mod, KNOB_FROM_LFO + 9u) == 50);
            {   /* step 2 (Kevin, 2026-12-17: "limit the assignment modulator to a knob to 3, like 2 lfo + 1 env, 2env 1lfo, 3 env"): a knob of the bank's page, of the ENV page and the tempo
                 * take three cables, LFOs and envelopes mixed; a fourth source is refused, nothing changes; an amount of 0 frees a cable for it */
                static drone_controls_t cabled;
                panel_bank_holds_t rate = panel_bank_holds(PANEL_BANK_WAVE, PANEL_ENC_VALUES, 1, 0), attack = panel_env_holds(PANEL_ENV_ADSR, PANEL_ENC_VALUES, 1);
                volatile knob_mod_t *lfo_rate = cabled.bank_mod[2][rate.which], *env_attack = cabled.env_mod[6][attack.which];
                memset(&cabled, 0, sizeof cabled);
                panel_bank_apply(&cabled, 2, KNOB_FROM_LFO + 1u, rate, 30, 0);
                panel_bank_apply(&cabled, 2, KNOB_FROM_ENV + 4u, rate, 20, 0);
                panel_bank_apply(&cabled, 2, KNOB_FROM_ENV + 5u, rate, -10, 0);
                panel_bank_apply(&cabled, 2, KNOB_FROM_LFO + 6u, rate, 50, 0);
                check("the bank's page: 1 LFO and 2 envelopes on a knob, a fourth source refused", rate.kind == PANEL_HOLDS_AMOUNT && panel_cable_amount(lfo_rate, KNOB_FROM_LFO + 1u) == 30
                      && panel_cable_amount(lfo_rate, KNOB_FROM_ENV + 4u) == 20 && panel_cable_amount(lfo_rate, KNOB_FROM_ENV + 5u) == -10 && !panel_cable_amount(lfo_rate, KNOB_FROM_LFO + 6u));
                panel_bank_apply(&cabled, 2, KNOB_FROM_ENV + 4u, rate, -20, 0);
                panel_bank_apply(&cabled, 2, KNOB_FROM_LFO + 6u, rate, 50, 0);
                check("an amount turned to 0 frees its cable: the fourth source takes it", !panel_cable_amount(lfo_rate, KNOB_FROM_ENV + 4u) && panel_cable_amount(lfo_rate, KNOB_FROM_LFO + 6u) == 50);
                panel_env_apply(&cabled, 6, KNOB_FROM_ENV + 6u, attack, 40, 0);
                panel_env_apply(&cabled, 6, KNOB_FROM_ENV + 0u, attack, 40, 0);
                panel_env_apply(&cabled, 6, KNOB_FROM_ENV + 1u, attack, 40, 0);
                panel_env_apply(&cabled, 6, KNOB_FROM_LFO + 0u, attack, 40, 0);
                check("the ENV page: 3 envelopes (its own too) on ATTACK, an LFO refused", panel_cable_amount(env_attack, KNOB_FROM_ENV + 6u) == 40
                      && panel_cable_amount(env_attack, KNOB_FROM_ENV + 1u) == 40 && !panel_cable_amount(env_attack, KNOB_FROM_LFO));
                panel_sel_apply(&cabled, KNOB_FROM_ENV + 3u, PANEL_SEL_TEMPO, 1, 100, 0);
                panel_sel_apply(&cabled, KNOB_FROM_LFO + 3u, PANEL_SEL_TEMPO, 1, -30, 0);
                panel_sel_apply(&cabled, KNOB_FROM_ENV + 8u, PANEL_SEL_TEMPO, 1, 1, 1);
                panel_sel_apply(&cabled, KNOB_FROM_ENV + 9u, PANEL_SEL_TEMPO, 1, 5, 0);
                check("the SEL page: an envelope onto the tempo, an LFO with it, a snap to 50, a fourth refused", panel_cable_amount(cabled.tempo_mod, KNOB_FROM_ENV + 3u) == 100
                      && panel_cable_amount(cabled.tempo_mod, KNOB_FROM_LFO + 3u) == -30 && panel_cable_amount(cabled.tempo_mod, KNOB_FROM_ENV + 8u) == 50
                      && !panel_cable_amount(cabled.tempo_mod, KNOB_FROM_ENV + 9u));
                {   /* every new knob takes three cables and refuses a fourth: the bank's TRIGGER, THRESH, SLOPE (layer 5), each envelope value of the ENV page's three layers, each SEQ n's twelve knobs */
                    uint32_t set, n, m, ok = 1, seen = 0;
                    for (n = 0; n < 3u; n++) {
                        panel_bank_holds_t amount = panel_bank_holds(PANEL_BANK_TRIG, PANEL_ENC_VALUES + n, 1, 0);
                        for (m = 0; m < 4u; m++)
                            panel_bank_apply(&cabled, 5, (m & 1u ? KNOB_FROM_ENV : KNOB_FROM_LFO) + m, amount, 10 + (int32_t)m, 0);
                        ok &= amount.kind == PANEL_HOLDS_AMOUNT && panel_cable_amount(cabled.bank_mod[5][amount.which], KNOB_FROM_LFO + 0u) == 10
                              && panel_cable_amount(cabled.bank_mod[5][amount.which], KNOB_FROM_ENV + 1u) == 11 && panel_cable_amount(cabled.bank_mod[5][amount.which], KNOB_FROM_LFO + 2u) == 12
                              && !panel_cable_amount(cabled.bank_mod[5][amount.which], KNOB_FROM_ENV + 3u);
                    }
                    check("the bank's TRIG layer: TRIGGER, THRESH and SLOPE each take three cables (LFOs and envelopes mixed), a fourth is refused", ok);
                    for (set = 0, ok = 1; set < PANEL_ENV_NSET; set++)
                        for (n = 0; n < 4u; n++) {
                            panel_bank_holds_t amount = panel_env_holds(set, PANEL_ENC_VALUES + n, 1);
                            if (amount.kind != PANEL_HOLDS_AMOUNT)
                                continue;
                            seen++;
                            for (m = 0; m < 4u; m++)
                                panel_env_apply(&cabled, 9, (m & 1u ? KNOB_FROM_LFO : KNOB_FROM_ENV) + m, amount, 10 + (int32_t)m, 0);
                            ok &= panel_cable_amount(cabled.env_mod[9][amount.which], KNOB_FROM_ENV + 0u) == 10 && panel_cable_amount(cabled.env_mod[9][amount.which], KNOB_FROM_LFO + 1u) == 11
                                  && panel_cable_amount(cabled.env_mod[9][amount.which], KNOB_FROM_ENV + 2u) == 12 && !panel_cable_amount(cabled.env_mod[9][amount.which], KNOB_FROM_LFO + 3u);
                        }
                    check("the ENV page: every one of its eleven values takes three cables, a fourth is refused", ok && seen == DRONE_ENV_NPARAM);
                    for (n = 0, ok = 1; n < KICKSEQ_NKNOB; n++) {      /* main.c's seq_controls does this on SEQ n: controls_cable_turned, panel_cable_set */
                        volatile knob_mod_t *mod = cabled.seq_mod[7][n];
                        ok &= panel_cable_set(mod, KNOB_FROM_LFO + 2u, 20) && panel_cable_set(mod, KNOB_FROM_ENV + 5u, -20) && panel_cable_set(mod, KNOB_FROM_LFO + 9u, 30)
                              && !panel_cable_set(mod, KNOB_FROM_ENV + 7u, 40) && panel_cable_amount(mod, KNOB_FROM_LFO + 9u) == 30 && !panel_cable_amount(mod, KNOB_FROM_ENV + 7u)
                              && knob_still(cabled.seq_mod[6][n]) && knob_still(cabled.seq_mod[8][n]);
                    }
                    check("SEQ 8's twelve knobs (PHASE too): three cables each, a fourth refused, SEQ 7 and SEQ 9 untouched", ok);
                }
                check("a cable is set with its source before its amount and freed with its amount first: never a half one in use (panel_cable_set)",
                      panel_cable_set(cabled.tempo_mod, KNOB_FROM_ENV + 3u, 0) && cabled.tempo_mod[0].from == 0 && cabled.tempo_mod[0].amount == 0
                      && panel_cable_set(cabled.tempo_mod, KNOB_FROM_LFO + 11u, 7) && cabled.tempo_mod[0].from == KNOB_FROM_LFO + 11u && cabled.tempo_mod[0].amount == 7);
            }
        }
        check("PRESETS: the tempo after its knob's steps, 10 .. 300 BPM", panel_tempo_turned(60, 1, 0) == 61 && panel_tempo_turned(60, -3, 0) == 57
              && panel_tempo_turned(12, -5, 0) == DRONE_TEMPO_LOW && panel_tempo_turned(298, 9, 0) == DRONE_TEMPO_HIGH
              && panel_tempo_turned(60, -100000, 0) == DRONE_TEMPO_LOW && panel_tempo_turned(60, 100000, 0) == DRONE_TEMPO_HIGH
              && panel_tempo_turned(5, 0, 0) == DRONE_TEMPO_LOW && panel_tempo_turned(900, 0, 0) == DRONE_TEMPO_HIGH && DRONE_TEMPO_START == 60);
        check("with the snap key: the tempo to the next ten", panel_tempo_turned(60, 1, 1) == 70 && panel_tempo_turned(63, 1, 1) == 70
              && panel_tempo_turned(63, -1, 1) == 60 && panel_tempo_turned(60, -1, 1) == 50 && panel_tempo_turned(295, 2, 1) == DRONE_TEMPO_HIGH
              && panel_tempo_turned(12, -1, 1) == DRONE_TEMPO_LOW && panel_tempo_turned(60, 3, 1) == 90);
        {   /* ---- the SEL page: the global key and the tempo ---- */
            panel_t sel = { .page = PANEL_PLAY };
            static drone_controls_t c;
            uint32_t e;
            check("the SEL page is a page of its own, after the bank's, with its name; no LFO's, no disruptor's, not of the end of the chain",
                  PANEL_SEL == PANEL_BANK + 1 && PANEL_KICK == PANEL_SEL + 1 && !strcmp(panel_page_name[PANEL_SEL], "SEL") && !panel_page_eoc(PANEL_SEL)
                  && panel_page_lfo(PANEL_SEL) < 0 && panel_page_dis(PANEL_SEL) < 0);
            check("the kick's page, then its sequencer's, then the ENV page, the last, with their names; no LFO's, no disruptor's, not of the end of the chain", PANEL_SEQ == PANEL_KICK + 1
                  && PANEL_ENV == PANEL_SEQ + 1 && PANEL_NPAGE == PANEL_ENV + 1 && !strcmp(panel_page_name[PANEL_KICK], "KICK") && !panel_page_eoc(PANEL_ENV) && !panel_page_eoc(PANEL_KICK) && panel_page_lfo(PANEL_KICK) < 0
                  && panel_page_dis(PANEL_KICK) < 0 && !panel_page_eoc(PANEL_SEQ) && panel_page_lfo(PANEL_SEQ) < 0 && panel_page_dis(PANEL_SEQ) < 0);
            panel_sel_key(&sel);
            check("SEL pressed on the play page: the SEL page", sel.page == PANEL_SEL);
            panel_sel_key(&sel);
            check("pressed again: Home, the play page", sel.page == PANEL_PLAY);
            sel.page = PANEL_MIXER;
            panel_sel_key(&sel);
            panel_sel_key(&sel);
            check("from the mixer, and Home from its own, not back to the mixer", sel.page == PANEL_PLAY);
            sel.page = PANEL_NOISE;
            panel_sel_key(&sel);
            panel_sel_key(&sel);
            check("from a disruptor's page, and Home from its own", sel.page == PANEL_PLAY);
            sel.page = PANEL_BANK;
            panel_sel_key(&sel);
            panel_sel_key(&sel);
            check("from the bank's page, and Home from its own", sel.page == PANEL_PLAY);
            sel.page = PANEL_PLAY;
            panel_sel_key(&sel);
            panel_lfo_key(&sel, 1, 1, 0);
            check("the LFO key opens the bank's page from the SEL page", sel.page == PANEL_BANK);
            panel_lfo_key(&sel, 1, 1, 0);
            check("and a short press there goes Home, not back to the SEL page", sel.page == PANEL_PLAY);
            panel_glo_key(&sel);
            panel_sel_key(&sel);
            check("GLO leaves the play page for the end of the chain, and SEL from there is the SEL page", sel.page == PANEL_SEL);
            panel_sel_key(&sel);
            check("which goes Home, not back to the mixer", sel.page == PANEL_PLAY);
            sel.page = PANEL_SEL;
            panel_fx_key(&sel);
            check("FX on the SEL page: the noise", sel.page == PANEL_NOISE);
            sel.page = PANEL_SEL;
            panel_home_key(&sel);
            check("HOME on the SEL page: the play page", sel.page == PANEL_PLAY);

            check("KNOB1 .. KNOB4 are TEMPO, ROOT, SCALE, MODE; SELECT, ALGORITHM and PRESETS hold nothing",
                  panel_sel_knob(PANEL_ENC_VALUES, 0) == PANEL_SEL_TEMPO && panel_sel_knob(PANEL_ENC_VALUES + 1, 0) == PANEL_SEL_ROOT
                  && panel_sel_knob(PANEL_ENC_VALUES + 2, 0) == PANEL_SEL_SCALE && panel_sel_knob(PANEL_ENC_VALUES + 3, 0) == PANEL_SEL_MODE
                  && panel_sel_knob(0, 0) < 0 && panel_sel_knob(PANEL_ENC_KIND, 0) < 0 && panel_sel_knob(PANEL_ENC_MOVE, 0) < 0);
            check("the LFO key held: KNOB1 is the amount onto the tempo; ROOT, SCALE and MODE take no LFO, and nothing else does",
                  panel_sel_knob(PANEL_ENC_VALUES, 1) == PANEL_SEL_TEMPO && panel_sel_knob(PANEL_ENC_VALUES + 1, 1) < 0 && panel_sel_knob(PANEL_ENC_VALUES + 2, 1) < 0
                  && panel_sel_knob(PANEL_ENC_VALUES + 3, 1) < 0 && panel_sel_knob(PANEL_ENC_KIND, 1) < 0 && panel_sel_knob(PANEL_ENC_MOVE, 1) < 0);
            c.tempo = 60;
            c.key = (drone_key_t){ 0, DRONE_SCALE_MAJOR, 1 };
            panel_sel_apply(&c, KNOB_FROM_LFO + 3u, PANEL_SEL_TEMPO, 0, -7, 0);
            check("TEMPO: its steps, 1 BPM each, 10 to 300, as it was on the bank's page", c.tempo == 53);
            panel_sel_apply(&c, KNOB_FROM_LFO + 3u, PANEL_SEL_TEMPO, 0, 1, 1);
            check("with the snap key: to the next ten", c.tempo == 60);
            panel_sel_apply(&c, KNOB_FROM_LFO + 3u, PANEL_SEL_TEMPO, 0, 100000, 0);
            check("it stops at 300", c.tempo == DRONE_TEMPO_HIGH);
            panel_sel_apply(&c, KNOB_FROM_LFO + 3u, PANEL_SEL_TEMPO, 1, 30, 0);
            panel_sel_apply(&c, KNOB_FROM_LFO + 8u, PANEL_SEL_TEMPO, 1, -20, 0);
            check("the LFO key held: the amount of the chosen LFO onto the tempo, the tempo itself stays", panel_cable_amount(c.tempo_mod, KNOB_FROM_LFO + 3u) == 30
                  && panel_cable_amount(c.tempo_mod, KNOB_FROM_LFO + 8u) == -20 && c.tempo == DRONE_TEMPO_HIGH);
            for (e = 0; e < 14u; e++)
                panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_ROOT, 0, 1, 0);
            check("ROOT: a click a note, C to B, and it stops at B (11)", c.key.root == 11);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_ROOT, 0, -4, 0);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_ROOT, 0, 1, 1);
            check("ROOT: down 4 from B is G sharp; the snap key does not change a list: one a click", c.key.root == 8);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_SCALE, 0, 1, 0);
            check("SCALE: OFF, MAJOR, HARMONIC MINOR, MELODIC MINOR, one a click", c.key.scale == DRONE_SCALE_HARMONIC);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_SCALE, 0, 5, 0);
            check("and it stops at the last", c.key.scale == DRONE_SCALE_MELODIC && DRONE_NSCALE == 3);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_SCALE, 0, -9, 0);
            check("and at the first, OFF", c.key.scale == DRONE_SCALE_OFF);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_SCALE, 0, 1, 0);
            check("a click up from OFF: MAJOR; the ROOT and the MODE were not touched", c.key.scale == DRONE_SCALE_MAJOR && c.key.root == 8 && c.key.mode == 1);
            check("the places of the list: OFF the first, so that the numbers of the scales (and the saves) are as they were",
                  panel_scale_place(DRONE_SCALE_OFF) == 0 && panel_scale_place(DRONE_SCALE_MAJOR) == 1 && panel_scale_place(DRONE_SCALE_MELODIC) == 3 && DRONE_SCALE_MAJOR == 0);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_MODE, 0, 2, 0);
            check("MODE: 1 to 7, one a click, from 1", c.key.mode == 3);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_MODE, 0, 20, 0);
            check("it stops at 7", c.key.mode == 7);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_MODE, 0, -20, 0);
            check("and at 1", c.key.mode == 1);
            c.key.mode = 0;
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_MODE, 0, 1, 0);
            check("a mode that is 0 (a zeroed key) is taken as 1", c.key.mode == 2);
            c.key = (drone_key_t){ 99, 99, 99 };
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_ROOT, 0, 0, 0);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_SCALE, 0, 0, 0);
            panel_sel_apply(&c, KNOB_FROM_LFO + 0u, PANEL_SEL_MODE, 0, 0, 0);
            check("values out of their range (a flash that was not written by this firmware) come back into it", c.key.root == 11 && c.key.scale == DRONE_SCALE_OFF && c.key.mode == 7);
        }
        check("the LFO key held on the play page: KNOB1 to KNOB3 are the amounts onto TONE, SPEED, GRIT, KNOB4 holds nothing; ALGORITHM onto the STYLE, as it holds the STYLE; PRESETS onto the FREQ",
              panel_banked(PANEL_ENC_VALUES, 0, 0) == PLAY_BANKED_TONE && panel_banked(PANEL_ENC_VALUES + 1, 0, 0) == PLAY_BANKED_SPEED
              && panel_banked(PANEL_ENC_VALUES + 2, 0, 0) == PLAY_BANKED_GRIT && panel_banked(PANEL_ENC_VALUES + 3, 0, 0) < 0
              && panel_banked(PANEL_ENC_KIND, 0, 0) == PLAY_BANKED_STYLE && panel_banked(PANEL_ENC_MOVE, 0, 0) == PLAY_BANKED_FREQ);
        check("in the second layer: KNOB1 is the amount onto the FREQ; the others hold nothing (the GAIN is on key 8); PRESETS as before",
              panel_banked(PANEL_ENC_VALUES, 1, 0) == PLAY_BANKED_FREQ && panel_banked(PANEL_ENC_VALUES + 1, 1, 0) < 0 && panel_banked(PANEL_ENC_VALUES + 3, 1, 0) < 0
              && panel_banked(PANEL_ENC_VALUES + 2, 1, 0) < 0 && panel_banked(PANEL_ENC_MOVE, 1, 0) == PLAY_BANKED_FREQ);
        check("key 8: KNOB3 the amount onto the GAIN; key 9: the amounts onto the band, HP, POSITION, LP, none on KNOB3", panel_banked(PANEL_ENC_VALUES + 2, PANEL_PLAY_GAIN_LAYER, 0) == PLAY_BANKED_GAIN
              && panel_banked(PANEL_ENC_VALUES, PANEL_PLAY_BAND_LAYER, 0) == PLAY_BANKED_HP
              && panel_banked(PANEL_ENC_VALUES + 1, PANEL_PLAY_BAND_LAYER, 0) == PLAY_BANKED_POS && panel_banked(PANEL_ENC_VALUES + 2, PANEL_PLAY_BAND_LAYER, 0) < 0
              && panel_banked(PANEL_ENC_VALUES + 3, PANEL_PLAY_BAND_LAYER, 0) == PLAY_BANKED_LP
              && panel_banked(PANEL_ENC_MOVE, PANEL_PLAY_BAND_LAYER, 0) == PLAY_BANKED_FREQ);
        check("a BOW voice, the LFO key held: the amounts onto TONE (PRESS), SPEED, GRIT (POINT); in the second layer RING on KNOB2 and BOUNCE on KNOB4, in the third BRIGHT on KNOB3",
              panel_banked(PANEL_ENC_VALUES, 0, PANEL_PLAY_BOW) == PLAY_BANKED_TONE && panel_banked(PANEL_ENC_VALUES + 1, 0, PANEL_PLAY_BOW) == PLAY_BANKED_SPEED
              && panel_banked(PANEL_ENC_VALUES + 2, 0, PANEL_PLAY_BOW) == PLAY_BANKED_GRIT && panel_banked(PANEL_ENC_VALUES + 3, 0, PANEL_PLAY_BOW) < 0
              && panel_banked(PANEL_ENC_VALUES + 1, 1, PANEL_PLAY_BOW) == PLAY_BANKED_RING && panel_banked(PANEL_ENC_VALUES + 2, 2, PANEL_PLAY_BOW) == PLAY_BANKED_BRIGHT
              && panel_banked(PANEL_ENC_VALUES + 1, 1, 0) < 0 && panel_banked(PANEL_ENC_VALUES + 2, 2, 0) < 0
              && panel_banked(PANEL_ENC_VALUES + 3, 1, PANEL_PLAY_BOW) == PLAY_BANKED_BOUNCE && panel_banked(PANEL_ENC_VALUES + 3, 1, 0) < 0);
        {   /* the rule: each value that one of the four knobs holds, in each layer, takes an LFO, whatever the voice is; a BOW's SOURCE (ALGORITHM) takes none */
            uint32_t layer, n, kind, ok = 1;
            for (layer = 0; layer < PANEL_PLAY_LAYERS; layer++)
                for (n = 0; n < 4u; n++)
                    for (kind = 0; kind < 8u; kind++)
                        ok &= (uint32_t)((panel_play_knob(PANEL_ENC_VALUES + n, (int)layer, (int)kind) >= 0 && panel_play_howl(panel_play_knob(PANEL_ENC_VALUES + n, (int)layer, (int)kind)) < 0)
                                         == (panel_banked(PANEL_ENC_VALUES + n, (int)layer, (int)kind) >= 0));
            check("each value that KNOB1 to KNOB4 hold, in each layer, on every kind of voice, takes an LFO's amount on the same knob, the loop's none", ok);
            check("the LFO key held: a BOW's SOURCE has no amount, and OCT- is not asked for there (main.c turns it with plain clicks)", panel_banked(PANEL_ENC_KIND, 3, PANEL_PLAY_BOW) < 0);
        }
        check("SELECT holds no amount", panel_banked(0, 0, 0) < 0 && panel_banked(0, 1, 0) < 0 && panel_banked(7, 1, 0) < 0);
        check("an amount after its knob's steps, -100 .. 100", panel_amount_turned(0, 15, 0) == 15 && panel_amount_turned(0, -1, 0) == -1
              && panel_amount_turned(98, 5, 0) == 100 && panel_amount_turned(-98, -5, 0) == -100);
        {   /* an amount's knob, as any knob's: its own click is 5 */
            uint32_t at_ms = 0;
            int32_t amount = panel_amount_turned(0, panel_knob_steps(PANEL_AMOUNT_STEP, 1, 1000, &at_ms), 0);
            check("an amount's knob, notch by notch: 1 a click", amount == 1
                  && panel_amount_turned(amount, panel_knob_steps(PANEL_AMOUNT_STEP, -1, 1200, &at_ms), 0) == 0);
            check("turned faster: 3, then 5, 10 and 20 a click; it stops at 100",
                  panel_amount_turned(0, panel_knob_steps(PANEL_AMOUNT_STEP, 1, 1270, &at_ms), 0) == 3
                  && panel_amount_turned(0, panel_knob_steps(PANEL_AMOUNT_STEP, 1, 1310, &at_ms), 0) == 5
                  && panel_amount_turned(0, panel_knob_steps(PANEL_AMOUNT_STEP, -1, 1330, &at_ms), 0) == -10
                  && panel_amount_turned(90, panel_knob_steps(PANEL_AMOUNT_STEP, 1, 1335, &at_ms), 0) == 100);
        }
        check("no voice has an amount: no LFO is in use", panel_bank_used(voices, &used_c) == 0);
        voices[1].banked_mod[PLAY_BANKED_GRIT][0] = (knob_mod_t){ KNOB_FROM_LFO + 4u, -5 };
        voices[2].banked_mod[PLAY_BANKED_FREQ][1] = (knob_mod_t){ KNOB_FROM_LFO + 11u, 30 };
        voices[2].banked_mod[PLAY_BANKED_TONE][2] = (knob_mod_t){ KNOB_FROM_LFO + 4u, 1 };
        check("an LFO is in use when any voice has an amount of it, on anything", panel_bank_used(voices, &used_c) == (1u << 4 | 1u << 11));
        voices[0].knob[PLAY_STYLE] = STYLE_FLOOR, voices[3].knob[PLAY_STYLE] = STYLE_GROWL;
        voices[0].design_mod[2][1] = (knob_mod_t){ KNOB_FROM_LFO + 7u, 20 }, voices[0].design_mod[3][0] = (knob_mod_t){ KNOB_FROM_ENV + 2u, -20 };
        voices[0].design_mod[0][0] = (knob_mod_t){ KNOB_FROM_LFO + 8u, 20 };     /* FLOOR's FREQ knob: no cable there */
        voices[3].design_mod[2][0] = (knob_mod_t){ KNOB_FROM_LFO + 9u, 20 }, voices[3].design_mod[2][1] = (knob_mod_t){ KNOB_FROM_ENV + 5u, 20 };      /* GROWL has no design: not heard */
        check("and a designed knob's cable of an LFO, on a voice whose style has that knob", panel_bank_used(voices, &used_c) == (1u << 4 | 1u << 11 | 1u << 7));
        check("an envelope is in use when a voice has an amount of it onto its VCA or a cable of it on a designed knob", panel_env_used(voices, &used_c) == 1u << 2);
        voices[4].banked_mod[PLAY_BANKED_GAIN][0] = (knob_mod_t){ KNOB_FROM_ENV + 9u, 40 };
        used_c.kick.knob_mod[DRONE_KICK_DRIVE][2] = (knob_mod_t){ KNOB_FROM_ENV + 0u, -40 };
        used_c.kick.seq_mod[KICKSEQ_HITS][0] = (knob_mod_t){ KNOB_FROM_LFO + 1u, 40 };
        used_c.env_mod[5][3][1] = (knob_mod_t){ KNOB_FROM_ENV + 11u, 40 };
        used_c.kick.seq_mod[KICKSEQ_GATE][1] = (knob_mod_t){ 200, 40 };       /* no source: in use of none */
        used_c.seq_mod[9][KICKSEQ_DEPTH][2] = (knob_mod_t){ KNOB_FROM_LFO + 6u, 10 };    /* SEQ 10's knob: it counts too, as the kick's */
        check("a cable on a knob of SEQ 1 to SEQ 12 counts as a knob's: its LFO is in use", panel_bank_used(voices, &used_c) >> 6 & 1u);
        used_c.seq_mod[9][KICKSEQ_DEPTH][2] = (knob_mod_t){ 0, 0 };
        check("step 2: a cable of an envelope on any knob of a voice, the kick's, its sequencer's or an envelope's; an LFO's there too",
              panel_env_used(voices, &used_c) == (1u << 2 | 1u << 9 | 1u << 0 | 1u << 11) && panel_bank_used(voices, &used_c) == (1u << 4 | 1u << 11 | 1u << 7 | 1u << 1));
        {   /* the cables onto GLASS's cable's five (the voice's fb_mod): three a knob, LFOs and envelopes mixed, a fourth refused; their sources in use; EDIT's RESET LFO and SET VOICE */
            play_voice_t glass_voices[DRONE_VOICES];
            style_memory_t memory[STYLE_NSTYLE];
            uint32_t v, k, ok = 1, seed = 5;
            memset(memory, 0, sizeof memory);
            for (v = 0; v < DRONE_VOICES; v++)
                play_voice_start(&glass_voices[v], v);
            for (k = 0; k < DRONE_FB_NKNOB; k++)
                ok &= knob_mod_set(glass_voices[2].fb_mod[k], KNOB_FROM_LFO + 3u, 20) && knob_mod_set(glass_voices[2].fb_mod[k], KNOB_FROM_ENV + 7u, -60)
                      && knob_mod_set(glass_voices[2].fb_mod[k], KNOB_FROM_LFO + 5u, 100) && !knob_mod_set(glass_voices[2].fb_mod[k], KNOB_FROM_LFO + 6u, 50)
                      && !knob_mod_set(glass_voices[2].fb_mod[k], KNOB_FROM_ENV + 1u, 50);
            check("each of the cable's five takes three cables, LFOs and envelopes mixed; a fourth is refused ('3 MAX')", ok);
            check("their LFOs and envelopes are in use", (panel_bank_used(glass_voices, &used_c) >> 3 & 1u) && (panel_bank_used(glass_voices, &used_c) >> 5 & 1u)
                  && !(panel_bank_used(glass_voices, &used_c) >> 6 & 1u) && (panel_env_used(glass_voices, &used_c) >> 7 & 1u));
            glass_voices[2].fb_time = 1000, glass_voices[2].fb_filter = 4, glass_voices[2].fb_cutoff = 30, glass_voices[2].fb_resonance = 50, glass_voices[2].fb_polarity = 1;
            panel_edit_do(&glass_voices[2], 32, memory, PANEL_EDIT_RESET_LFO, &seed);
            for (k = 0, ok = 1; k < DRONE_FB_NKNOB; k++)
                ok &= !knob_mod_amount(glass_voices[2].fb_mod[k], KNOB_FROM_LFO + 3u) && !knob_mod_amount(glass_voices[2].fb_mod[k], KNOB_FROM_LFO + 5u)
                      && knob_mod_amount(glass_voices[2].fb_mod[k], KNOB_FROM_ENV + 7u) == -60;
            check("EDIT, RESET LFO: the LFOs' cables onto the four go, the envelopes' stay, the values stay", ok && glass_voices[2].fb_time == 1000 && glass_voices[2].fb_polarity == 1);
            panel_edit_do(&glass_voices[2], 32, memory, PANEL_EDIT_SET_VOICE, &seed);
            for (k = 0, ok = 1; k < DRONE_FB_NKNOB; k++)
                ok &= knob_uncabled(glass_voices[2].fb_mod[k]);
            check("EDIT, SET VOICE: the cable's knobs at their start (TIME 256, FILTER OFF, CUTOFF 100, RESONANCE 0, +), no cable", ok && glass_voices[2].fb_time == 256 && glass_voices[2].fb_cutoff == 100 && !glass_voices[2].fb_filter
                  && glass_voices[2].fb_resonance == 0 && glass_voices[2].fb_polarity == 0);
        }
        check("a cable on TAIL (the kick's ninth knob): taken, three of them with a fourth refused ('3 MAX'), and freed when its amount goes to 0",
              knob_mod_set(used_c.kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_LFO + 8u, 30) && knob_mod_set(used_c.kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_ENV + 3u, -30)
              && knob_mod_set(used_c.kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_LFO + 9u, 10) && !knob_mod_set(used_c.kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_LFO + 10u, 10)
              && (panel_bank_used(voices, &used_c) >> 8 & 3u) == 3u && (panel_env_used(voices, &used_c) >> 3 & 1u) == 1u && !(panel_bank_used(voices, &used_c) >> 10 & 1u));
        check("... and when freed the LFO is in use no more",
              knob_mod_set(used_c.kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_LFO + 8u, 0) && knob_mod_set(used_c.kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_ENV + 3u, 0)
              && knob_mod_set(used_c.kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_LFO + 9u, 0) && !(panel_bank_used(voices, &used_c) >> 8 & 3u) && !(panel_env_used(voices, &used_c) >> 3 & 1u)
              && panel_env_used(voices, &used_c) == (1u << 2 | 1u << 9 | 1u << 0 | 1u << 11));
    }

    check("the mixer has six channels", PANEL_CHANNELS == 6u);
    /* ---- OCT- (the shift key) and an OP key: that voice's mute, on every page; the OP keys' lights ---- */
    check("the OP keys are the first five black keys (OP4 C sharp, OP5 D sharp)", panel_op_key[0] == 1 && panel_op_key[1] == 3 && panel_op_key[2] == 5
          && panel_op_key[3] == 8 && panel_op_key[4] == 10 && sizeof panel_op_key == DRONE_VOICES);
    check("an OP key pressed with OCT- held: its voice's mute changes, OP6's the kick's; with no OCT-, or another key: none",
          panel_op_mutes(1u << 1, 1) == 1u && panel_op_mutes(1u << 3 | 1u << 5, 1) == 6u && panel_op_mutes(1u << 1 | 1u << 3 | 1u << 5, 0) == 0
          && panel_op_mutes(1u << 0 | 1u << 2 | 1u << 7, 1) == 0 && panel_op_mutes(1u << PANEL_KICK_KEY, 1) == MIXER_KICK_MUTED
          && panel_op_mutes(1u << PANEL_KICK_KEY, 0) == 0 && PANEL_KICK_KEY == 13u && panel_op_mutes(1u << 8, 1) == 1u << 3 && panel_op_mutes(1u << 10, 1) == 1u << 4
          && panel_op_mutes(1u << 8 | 1u << 10, 0) == 0 && panel_op_mutes(1u << 9 | 1u << 11, 1) == 0);
    check("an OP key pressed alone selects its voice, OP6 the kick; with OCT- held it does not: -1",
          panel_op_selects(1u << 3, 0) == 1 && panel_op_selects(1u << 5, 0) == 2 && panel_op_selects(1u << 3, 1) == -1 && panel_op_selects(1u << 0, 0) == -1
          && panel_op_selects(1u << 1 | 1u << 5, 0) == 2 && panel_op_selects(1u << PANEL_KICK_KEY, 0) == PANEL_KICK_OP
          && panel_op_selects(1u << PANEL_KICK_KEY, 1) == -1 && PANEL_KICK_OP == DRONE_VOICES && panel_op_selects(1u << 8, 0) == 3 && panel_op_selects(1u << 10, 0) == 4
          && panel_op_selects(1u << 10, 1) == -1);
    {
        const uint32_t all = 1u << 1 | 1u << 3 | 1u << 5 | 1u << 8 | 1u << 10 | 1u << PANEL_KICK_KEY;
        check("the OP keys' lights: on; a muted one's goes off for the last quarter of every second blink",
              panel_op_lights(0, 0) == all && panel_op_lights(0, 1000) == all
              && panel_op_lights(2u, 0) == all && panel_op_lights(2u, 895) == all
              && panel_op_lights(2u, 896) == (all & ~(1u << 3)) && panel_op_lights(2u, 1023) == (all & ~(1u << 3))
              && panel_op_lights(7u, 1024) == all && panel_op_lights(7u, 1024 + 1000) == (1u << 8 | 1u << 10 | 1u << PANEL_KICK_KEY)
              && panel_op_lights(0x18u, 1000) == (all & ~(1u << 8 | 1u << 10))
              && panel_op_lights(MIXER_KICK_MUTED, 1000) == (all & ~(1u << PANEL_KICK_KEY)) && panel_op_lights(MIXER_KICK_MUTED, 100) == all);
    }
    {   /* the time the lights blink on: the clock's beats while the instrument plays; while it is stopped it goes on at the tempo */
        const uint32_t quarter = 0x40000000u, half = 0x80000000u, last = 0xFFFFFFFFu;
        panel_blink_t blink = { 0, 0 };
        uint32_t ms, n, was, dark = 0, every = 1;
        check("a beat is 512 of its time, and a light is off for the last quarter of every second beat: lit on the beat",
              panel_blink_ms(&blink, 0, 0, 120, 0, 77777) == 0 && panel_blink_ms(&blink, 0, half, 120, 0, 77777) == 256 && panel_blink_ms(&blink, 0, last, 120, 0, 77777) == 511
              && panel_blink_ms(&blink, 1, 0, 120, 0, 77777) == 512 && panel_blink_ms(&blink, 7, quarter, 120, 0, 77777) == 7 * 512 + 128
              && !panel_blink_dark(panel_blink_ms(&blink, 3, half, 120, 0, 5)) && panel_blink_dark(panel_blink_ms(&blink, 3, half + quarter, 120, 0, 5))
              && panel_blink_dark(panel_blink_ms(&blink, 3, last, 120, 0, 5)) && !panel_blink_dark(panel_blink_ms(&blink, 4, 0, 120, 0, 5))
              && !panel_blink_dark(panel_blink_ms(&blink, 4, last, 120, 0, 5)));
        check("the same at 60 and at 300 BPM; slower, the blinks are on the half, the quarter and the eighth of a beat",
              panel_blink_ms(&blink, 5, half, 60, 0, 0) == 5 * 512 + 256 && panel_blink_ms(&blink, 5, half, 300, 0, 0) == 5 * 512 + 256
              && panel_blink_ms(&blink, 5, half, 59, 0, 0) == 11 * 512 && panel_blink_ms(&blink, 5, half, 30, 0, 0) == 11 * 512
              && panel_blink_ms(&blink, 5, half, 29, 0, 0) == 22 * 512 && panel_blink_ms(&blink, 5, half, 15, 0, 0) == 22 * 512
              && panel_blink_ms(&blink, 5, half, 14, 0, 0) == 44 * 512 && panel_blink_ms(&blink, 5, half, 10, 0, 0) == 44 * 512);
        was = panel_blink_ms(&blink, 1, half, 120, 0, 1000);
        check("STOP: the clock stands still at 0, and the lights go on from where they were", panel_blink_ms(&blink, 0, 0, 120, 1, 1000) == was);
        for (ms = 1001; ms <= 61000; ms++) {    /* a minute at 120 BPM, a turn of the loop a ms: 120 beats, 60 dark moments of an eighth of a second */
            n = panel_blink_ms(&blink, 0, 0, 120, 1, ms);
            every &= n - was <= 2u;
            dark += panel_blink_dark(n);
            was = n;
        }
        check("stopped, they go at the tempo, with no jump: 60 blinks in a minute at 120 BPM, a quarter of a beat each", every && dark > 7450 && dark < 7550
              && was > (512 + 256 + 120 * 512) - 40u && was < (512 + 256 + 120 * 512) + 40u);
        n = panel_blink_ms(&blink, 0, 0, 240, 1, 61000);
        check("a new TEMPO while stopped: no jump, the next milliseconds go faster", n == was && panel_blink_ms(&blink, 0, 0, 240, 1, 61250) - was >= 511u
              && panel_blink_ms(&blink, 0, 0, 240, 1, 61250) - was <= 513u);
        check("PLAY: on the clock again, from its first beat", panel_blink_ms(&blink, 0, 0, 240, 0, 61300) == 0);
    }
    check("the band's graph: from a band knob's turn to a second after it; never before one is turned",
          !panel_band_graph(0, 0) && !panel_band_graph(0, 500) && panel_band_graph(1, 1) && panel_band_graph(5000, 5999)
          && !panel_band_graph(5000, 6000) && panel_band_graph(0xFFFFFF00u, 100));
    check("the LFO's preview: from SELECT's click with the LFO key held, for a second; none before the first click; the clock going round changes nothing",
          !panel_lfo_preview(0, 0) && !panel_lfo_preview(0, 500) && panel_lfo_preview(1, 1) && panel_lfo_preview(5000, 5999)
          && !panel_lfo_preview(5000, 6000) && panel_lfo_preview(0xFFFFFF00u, 100));

    /* ---- the band (Kevin, 2026-12-10): POSITION only on a band-pass, HP and LP stop where they touch ---- */
    check("a band-pass: HP on (above 0) and LP on (below 127), and not otherwise", drone_band_pass(1, 126) && drone_band_pass(40, 90)
          && !drone_band_pass(0, 127) && !drone_band_pass(0, 90) && !drone_band_pass(40, 127));
    check("no band-pass: POSITION in its middle, whatever it was (both off, LP alone, HP alone)", panel_band_position(90, 0, 127) == PLAY_KNOB_MIDDLE
          && panel_band_position(10, 0, 100) == PLAY_KNOB_MIDDLE && panel_band_position(0, 30, 127) == PLAY_KNOB_MIDDLE);
    check("a band-pass: POSITION where it is, inside its room", panel_band_position(70, 40, 90) == 70 && panel_band_position(40, 40, 90) == 40);
    check("POSITION stops where a cut comes to its end: LP at 126, HP at 1", panel_band_position(127, 40, 90) == PLAY_KNOB_MIDDLE + 126 - 90
          && panel_band_position(0, 40, 90) == PLAY_KNOB_MIDDLE + 1 - 40 && panel_band_position(0, 100, 120) == 0 && panel_band_position(127, 1, 10) == 127);
    check("HP stops at LP: it goes up to it, not past it; with LP off its whole way", panel_band_hp(80, 60) == 60 && panel_band_hp(60, 60) == 60
          && panel_band_hp(30, 60) == 30 && panel_band_hp(127, 127) == 127);
    check("LP stops at HP: it goes down to it, not past it; with HP off its whole way", panel_band_lp(40, 60) == 60 && panel_band_lp(60, 60) == 60
          && panel_band_lp(90, 60) == 90 && panel_band_lp(0, 0) == 0);

    /* ---- the DJ filter's lock: FILTER in its middle, and a click now would not move it ---- */
    check("locked: in the middle, with a click less than half a second ago, and OCT- not held", panel_dj_locked(DRONE_DJ_MIDDLE, 0, 0) && panel_dj_locked(DRONE_DJ_MIDDLE, 0, PANEL_DJ_REST_MS - 1u)
          && !panel_dj_locked(DRONE_DJ_MIDDLE, 0, PANEL_DJ_REST_MS) && !panel_dj_locked(DRONE_DJ_MIDDLE, 1, 0));
    check("not locked out of the middle", !panel_dj_locked(DRONE_DJ_MIDDLE + 4, 0, 0) && !panel_dj_locked(DRONE_DJ_MIDDLE - 4, 0, 0) && !panel_dj_locked(0, 0, 0));
    {
        uint32_t value, rest, ok = 1;
        static const uint32_t rests[] = { 0, 1, PANEL_DJ_REST_MS - 1u, PANEL_DJ_REST_MS, 9999 };
        for (value = 0; value <= 2u * DRONE_DJ_MIDDLE; value++)
            for (rest = 0; rest < sizeof rests / sizeof rests[0]; rest++) {
                int hold;
                for (hold = 0; hold < 2; hold++) {      /* the lock says what the knob does: a click in the middle that does not move it, in either direction */
                    int locked = panel_dj_locked(value, hold, rests[rest]);
                    int stays = panel_dj_filter_turned(value, 1, hold, rests[rest]) == value && panel_dj_filter_turned(value, -1, hold, rests[rest]) == value;
                    ok &= !locked || stays;
                    ok &= value != DRONE_DJ_MIDDLE || hold || locked == (rests[rest] < PANEL_DJ_REST_MS);
                }
            }
        check("a click that the lock holds does not move FILTER, and the lock is the half second's, the one function", ok);
    }

    /* ---- assign mode: OCT- held and a press of LFO holds the LFO key for us ---- */
    {
        panel_t assign = { .page = PANEL_PLAY };
        check("off at power-on, and the key alone is the key", !assign.lfo_latched && !panel_lfo_on(&assign, 0) && panel_lfo_on(&assign, 1));
        panel_lfo_button(&assign, 1, 0, 0, 1);
        check("OCT- held and LFO pressed: latched, as if the key were down", assign.lfo_latched && panel_lfo_on(&assign, 0) && assign.page == PANEL_PLAY);
        panel_lfo_button(&assign, 0, 1, 0, 0);
        check("the press that latches opens no page at its release, and the latch stays", assign.page == PANEL_PLAY && assign.lfo_latched && panel_lfo_on(&assign, 0));
        panel_glo_key(&assign);
        panel_fx_key(&assign);
        panel_sel_key(&assign);
        check("it stays across page changes (GLO, FX, SEL)", assign.lfo_latched && panel_lfo_on(&assign, 0));
        panel_lfo_button(&assign, 1, 0, 0, 0);
        check("a press of LFO ends it", !assign.lfo_latched && !panel_lfo_on(&assign, 0));
        panel_lfo_button(&assign, 0, 1, 0, 0);
        check("that press and its release open no page", assign.page == PANEL_SEL);
        assign.page = PANEL_PLAY;
        panel_lfo_button(&assign, 1, 0, 0, 1);
        panel_lfo_button(&assign, 0, 1, 0, 1);
        panel_lfo_button(&assign, 1, 0, 0, 1);
        panel_lfo_button(&assign, 0, 1, 0, 1);
        check("OCT- still held on the ending press: it ends, it does not latch again", !assign.lfo_latched && assign.page == PANEL_PLAY);
        panel_lfo_button(&assign, 1, 0, 0, 1);
        panel_lfo_button(&assign, 0, 1, 0, 0);
        panel_home_key(&assign);
        check("HOME ends it, and does its own job", !assign.lfo_latched && assign.page == PANEL_PLAY);
        panel_lfo_button(&assign, 1, 0, 0, 0);
        panel_lfo_button(&assign, 0, 1, 0, 0);
        check("with no latch the LFO key is as it was: pressed and let go, the bank's page", assign.page == PANEL_BANK && !assign.lfo_latched);
        panel_lfo_button(&assign, 1, 0, 0, 0);
        panel_lfo_button(&assign, 0, 0, 1, 0);
        panel_lfo_button(&assign, 0, 1, 0, 0);
        check("and held with a knob turned: no page", assign.page == PANEL_BANK && !assign.lfo_latched);
        panel_lfo_button(&assign, 1, 1, 0, 1);
        check("a press and a release in one turn of the loop latch it too, with no page", assign.lfo_latched && assign.page == PANEL_BANK);
        panel_lfo_button(&assign, 1, 1, 0, 0);
        check("and end it so", !assign.lfo_latched && assign.page == PANEL_BANK);
        check("its light blinks as the others while latched, and is lit if not", panel_latch_light(1, 0) && panel_latch_light(1, 895) && !panel_latch_light(1, 896)
              && !panel_latch_light(1, 1023) && panel_latch_light(1, 1024) && panel_latch_light(0, 1000));
    }

    /* ---- SELECT on the play page chooses the voice ---- */
    check("SELECT: the next voice, the one before, OP1 to OP5, after OP5 the kick, and it stops at the ends", panel_voice_select(0, 1) == 1 && panel_voice_select(1, 1) == 2
          && panel_voice_select(2, 1) == 3 && panel_voice_select(3, 1) == 4 && panel_voice_select(4, 1) == PANEL_KICK_OP
          && panel_voice_select(PANEL_KICK_OP, 1) == PANEL_KICK_OP && panel_voice_select(PANEL_KICK_OP, -1) == 4
          && panel_voice_select(2, -1) == 1 && panel_voice_select(1, -5) == 0 && panel_voice_select(0, -1) == 0 && panel_voice_select(1, 0) == 1 && panel_voice_select(0, 2) == 2
          && panel_voice_select(0, 9) == PANEL_KICK_OP);

    /* ---- the kick (OP6): selected, its page and its keys ---- */
    {
        panel_t k = { .page = PANEL_PLAY };
        uint32_t voice = 1, strip = 2, n, key, hits = 0, others = 0, page, op;
        panel_select_op(&k, &voice, &strip, PANEL_KICK_OP);
        check("OP6 (or SELECT past OP3): the kick is selected and its page opens; the voice the voices' pages act on stays, and the mixer's channel",
              k.kick && k.page == PANEL_KICK && voice == 1 && strip == 2);
        panel_home_key(&k);
        check("HOME with the kick selected: its page", k.page == PANEL_KICK);
        k.page = PANEL_DELAY;
        panel_home_key(&k);
        check("HOME from the end of the chain: the kick's page", k.page == PANEL_KICK);
        panel_glo_key(&k);
        panel_glo_key(&k);
        check("GLO in and GLO out: back on the kick's page, the page of the one selected", k.page == PANEL_KICK);
        k.page = PANEL_RING;
        panel_fx_key(&k);
        check("FX after the last disruptor: the kick's page", k.page == PANEL_KICK);
        panel_select_op(&k, &voice, &strip, 0);
        check("OP1 on the kick's page: voice 1 selected and the play page", !k.kick && k.page == PANEL_PLAY && voice == 0 && strip == 2);
        k.page = PANEL_BANK;
        panel_select_op(&k, &voice, &strip, 2);
        check("OP3 on another page: the voice, the page stays", !k.kick && k.page == PANEL_BANK && voice == 2 && strip == 2);
        panel_select_op(&k, &voice, &strip, PANEL_KICK_OP);
        check("OP6 on another page: the kick's page", k.kick && k.page == PANEL_KICK && voice == 2 && strip == 2);
        /* in the end of the chain (GLO) an OP key, OP6 too, is its channel in the mixer, from each of its modules */
        for (page = 0; page < PANEL_NPAGE; page++) {
            for (op = 0; op <= PANEL_KICK_OP && panel_page_eoc(page); op++) {
                k = (panel_t){ .page = (uint8_t)page, .kick = op != PANEL_KICK_OP };
                voice = 1;
                strip = 0;
                panel_select_op(&k, &voice, &strip, op);
                check("an OP key in the end of the chain: the mixer, on its channel", k.page == PANEL_MIXER && strip == op + 1u);
                check("and it is the one selected: the kick, or the voice", k.kick == (op == PANEL_KICK_OP) && voice == (op == PANEL_KICK_OP ? 1u : op));
            }
        }
        panel_glo_key(&k);
        check("GLO after OP6 in the mixer: the kick's page", k.page == PANEL_KICK);
        panel_glo_key(&k);
        check("and GLO again: the mixer, on the kick's channel", k.page == PANEL_MIXER && strip == MIXER_KICK + 1u && panel_mixer_channel(&k, voice, strip) == MIXER_KICK + 1u);
        k.kick = 0;                             /* another OP selected on another page: the mixer comes back on its channel, and never takes the selection back to the old one */
        check("the mixer opened again on a channel: the selected OP's", panel_mixer_channel(&k, 2, strip) == 3u && panel_mixer_channel(&k, 0, 5) == 1u);
        check("with no channel it stays with none", panel_mixer_channel(&k, 2, 0) == 0u);
        k.kick = 1;
        check("with none and the kick selected too", panel_mixer_channel(&k, 2, 0) == 0u);
        panel_home_key(&k);
        k.kick = 0;
        panel_home_key(&k);
        check("HOME with a voice selected: the play page", k.page == PANEL_PLAY);
        check("the kick's page has three layers, on white keys 1 to 3 (key 4 is TAIL's)", PANEL_KICK_LAYERS == 3u && panel_layer_of_keys(1u << 2, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS)) == 1
              && panel_layer_of_keys(1u << 0, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS)) == 0 && panel_layer_of_keys(1u << 4, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS)) == 2
              && panel_layer_of_keys(1u << 6, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS)) == -1);
        for (key = 0; key < 27u; key++) {       /* white: F G A B C D E, from F at key 0: 0, 2, 4, 6, 7, 9, 11 of each 12 */
            uint32_t hitter = (0xAD5u >> (key % 12u) & 1u) && key != 0 && key != 2 && key != 4;
            hits += hitter && panel_kick_hit(1u << key, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS));
            others += !hitter && panel_kick_hit(1u << key, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS));
        }
        check("on the kick's page, the thirteen white keys that are not the layers' hit it; the layers' keys (key 4 no longer hits) and the black keys do not",
              hits == 13u && !others && !panel_kick_hit(0, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS)));
        check("layer 1: CLICK, BODY, TEXTURE, DRIVE on KNOB1 to KNOB4; ALGORITHM holds nothing (it held the TRIG: the SEQ page hits the kick now)",
              panel_kick_knob(PANEL_ENC_VALUES, 0) == DRONE_KICK_CLICK && panel_kick_knob(PANEL_ENC_VALUES + 1u, 0) == DRONE_KICK_BODY
              && panel_kick_knob(PANEL_ENC_VALUES + 2u, 0) == DRONE_KICK_TEXTURE && panel_kick_knob(PANEL_ENC_VALUES + 3u, 0) == DRONE_KICK_DRIVE
              && panel_kick_knob(PANEL_ENC_KIND, 0) < 0);
        check("layer 2: HP, LP, HPQ, LPQ on KNOB1 to KNOB4; ALGORITHM holds nothing; SELECT and PRESETS hold nothing in any layer",
              panel_kick_knob(PANEL_ENC_VALUES, 1) == DRONE_KICK_HP && panel_kick_knob(PANEL_ENC_VALUES + 1u, 1) == DRONE_KICK_LP
              && panel_kick_knob(PANEL_ENC_VALUES + 2u, 1) == DRONE_KICK_HPQ && panel_kick_knob(PANEL_ENC_VALUES + 3u, 1) == DRONE_KICK_LPQ
              && panel_kick_knob(PANEL_ENC_KIND, 1) < 0 && panel_kick_knob(0, 0) < 0 && panel_kick_knob(PANEL_ENC_MOVE, 0) < 0 && panel_kick_knob(PANEL_ENC_MOVE, 1) < 0
              && panel_kick_knob(PANEL_ENC_KIND, 2) < 0 && panel_kick_knob(0, 2) < 0 && panel_kick_knob(PANEL_ENC_MOVE, 2) < 0);
        check("layer 3: TAIL on KNOB1, nothing on KNOB2, KNOB3 and KNOB4 (-1: their clicks are taken and dropped)",
              panel_kick_knob(PANEL_ENC_VALUES, 2) == DRONE_KICK_TAIL && panel_kick_knob(PANEL_ENC_VALUES + 1u, 2) == -1 && panel_kick_knob(PANEL_ENC_VALUES + 2u, 2) == -1
              && panel_kick_knob(PANEL_ENC_VALUES + 3u, 2) == -1);
        check("a knob is its layer times four and its place: the nine of the enum, each on one encoder, TAIL the ninth",
              DRONE_KICK_NKNOB == 9u && DRONE_KICK_DRIVE == 3 && DRONE_KICK_HP == 4 && DRONE_KICK_TAIL == 8);
        for (n = 0, key = 1; n < 3u; n++) {
            uint32_t e;
            for (e = PANEL_ENC_VALUES; e < PANEL_ENC_VALUES + 4u; e++)
                key &= panel_kick_banked(e, (int)n) == panel_kick_knob(e, (int)n) && (n < 2u ? panel_kick_banked(e, (int)n) == (int32_t)(4u * n + e - PANEL_ENC_VALUES)
                                                                                           : panel_kick_banked(e, (int)n) == (e == PANEL_ENC_VALUES ? (int32_t)DRONE_KICK_TAIL : -1));
            key &= panel_kick_banked(PANEL_ENC_KIND, (int)n) < 0 && panel_kick_banked(0, (int)n) < 0 && panel_kick_banked(PANEL_ENC_MOVE, (int)n) < 0;
        }
        check("the LFO key held: each knob in each layer is its LFO's amount onto its value, all nine; ALGORITHM, the left encoders and layer 3's three empty places hold nothing, held or not", key
              && panel_kick_banked(PANEL_ENC_VALUES + 3u, 0) == DRONE_KICK_DRIVE && panel_kick_banked(PANEL_ENC_VALUES + 1u, 1) == DRONE_KICK_LP
              && panel_kick_banked(PANEL_ENC_VALUES + 3u, 1) == DRONE_KICK_LPQ);
        check("HP turns as any play knob, 0 to 127 from 0; LP the same from 127 (open): both ordinary specs, no padlock",
              drone_kick_spec[DRONE_KICK_HP].top == 127u && drone_kick_spec[DRONE_KICK_HP].start == 0u
              && drone_kick_spec[DRONE_KICK_LP].top == 127u && drone_kick_spec[DRONE_KICK_LP].start == 127u
              && drone_kick_spec[DRONE_KICK_HPQ].start == 0u && drone_kick_spec[DRONE_KICK_LPQ].start == 0u);
        check("TAIL: 0 to 100 in steps of 2 % (4 a click), 100 % at power-on; OCT- snaps it to 0, 50 and 100 (the quarters of its travel, as any knob: param_snapped)",
              drone_kick_spec[DRONE_KICK_TAIL].top == 100u && drone_kick_spec[DRONE_KICK_TAIL].start == 50u && drone_kick_spec[DRONE_KICK_TAIL].per_click == 4u
              && param_snapped(&drone_kick_spec[DRONE_KICK_TAIL], 10, -1) == 0 && param_snapped(&drone_kick_spec[DRONE_KICK_TAIL], 60, -1) == 50
              && param_snapped(&drone_kick_spec[DRONE_KICK_TAIL], 0, 1) == 50 && param_snapped(&drone_kick_spec[DRONE_KICK_TAIL], 60, 1) == 100);
    }

    /* ---- the kick's sequencer (the SEQ key): its page, its three layers, its keys ---- */
    {
        static const int8_t knob[PANEL_SEQ_LAYERS][4] = { { KICKSEQ_STEPS, KICKSEQ_HITS, KICKSEQ_ROT, KICKSEQ_REST }, { KICKSEQ_CURVE, KICKSEQ_GRID, KICKSEQ_BRANCHES, KICKSEQ_PHASE },
                                                         { KICKSEQ_SHAPE, KICKSEQ_CYCLES, KICKSEQ_GATE, KICKSEQ_DEPTH } };
        panel_t q = { .page = PANEL_PLAY };
        uint32_t voice = 2, strip = 0, n, e, key, hits = 0, others = 0, ok = 1;
        check("the SEQ button is 11, and its page is named SEQ", PANEL_BTN_SEQ == 11 && !strcmp(panel_page_name[PANEL_SEQ], "SEQ"));
        panel_seq_key(&q);
        check("SEQ on the play page: the sequencer's page; the voice stays selected", q.page == PANEL_SEQ && !q.kick && voice == 2);
        panel_seq_key(&q);
        check("SEQ again: Home, the play page", q.page == PANEL_PLAY);
        q.page = PANEL_KICK;
        q.kick = 1;
        panel_seq_key(&q);
        panel_seq_key(&q);
        check("from the kick's page and Home, the kick's", q.page == PANEL_KICK && q.kick);
        q.page = PANEL_DELAY;
        panel_seq_key(&q);
        check("from the end of the chain, and Home", q.page == PANEL_SEQ && (panel_seq_key(&q), q.page == PANEL_KICK));
        q.page = PANEL_SEQ;
        q.kick = 1;
        panel_home_key(&q);
        check("HOME from it: the page of the one selected (the kick's)", q.page == PANEL_KICK);
        q.page = PANEL_SEQ;
        panel_glo_key(&q);
        check("GLO from it: the end of the chain", panel_in_eoc(&q));
        q.page = PANEL_SEQ;
        panel_fx_key(&q);
        check("FX from it: the first disruptor", q.page == PANEL_NOISE);
        q.page = PANEL_SEQ;
        panel_sel_key(&q);
        panel_sel_key(&q);
        check("SEL from it, and Home from SEL (the kick is selected)", q.page == PANEL_KICK);
        q.page = PANEL_SEQ;
        panel_select_op(&q, &voice, &strip, 3);
        check("OP4 on it: voice 4 selected and the play page", !q.kick && q.page == PANEL_PLAY && voice == 3);
        q.page = PANEL_SEQ;
        panel_select_op(&q, &voice, &strip, PANEL_KICK_OP);
        check("OP6 on it: the kick's page", q.kick && q.page == PANEL_KICK);
        q.page = PANEL_SEQ;
        check("EDIT does nothing there: its actions are a voice's", panel_edit_press(&q, 1, 0) < 0 && !q.edit_open);
        check("three layers, on white keys 1 to 3", PANEL_SEQ_LAYERS == 3u && panel_layer_of_keys(1u << 0, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS)) == 0
              && panel_layer_of_keys(1u << 2, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS)) == 1 && panel_layer_of_keys(1u << 4, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS)) == 2 && panel_layer_of_keys(1u << 6, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS)) == -1);
        for (key = 0; key < 27u; key++) {
            uint32_t hitter = (0xAD5u >> (key % 12u) & 1u) && key != 0 && key != 2 && key != 4;
            hits += hitter && panel_kick_hit(1u << key, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS));
            others += !hitter && panel_kick_hit(1u << key, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS));
        }
        check("the thirteen white keys that are not the layers' hit the kick by hand; the layers' keys and the black keys do not", hits == 13u && !others);
        for (n = 0; n < PANEL_SEQ_LAYERS; n++)
            for (e = 0; e < 4u; e++)
                ok &= panel_seq_knob(PANEL_ENC_VALUES + e, (int)n) == knob[n][e] && panel_seq_banked(PANEL_ENC_VALUES + e, (int)n) == knob[n][e];
        check("KNOB1 to KNOB4: STEPS, HITS, ROT, REST; CURVE, GRID, BRANCHES, PHASE (Kevin, 2026-12-20); SHAPE, CYCLES, GATE, DEPTH; with the LFO key, the amounts onto the same", ok);
        check("ALGORITHM: LENGTH in every layer; PRESETS: the DICE; SELECT: nothing",
              panel_seq_knob(PANEL_ENC_KIND, 0) == KICKSEQ_LENGTH && panel_seq_knob(PANEL_ENC_KIND, 1) == KICKSEQ_LENGTH && panel_seq_knob(PANEL_ENC_KIND, 2) == KICKSEQ_LENGTH
              && panel_seq_knob(PANEL_ENC_MOVE, 0) == KICKSEQ_DICE && panel_seq_knob(PANEL_ENC_MOVE, 2) == KICKSEQ_DICE && panel_seq_knob(0, 0) < 0 && panel_seq_knob(0, 1) < 0);
        check("the LFO key held: ALGORITHM, PRESETS and SELECT take no LFO", panel_seq_banked(PANEL_ENC_KIND, 0) < 0 && panel_seq_banked(PANEL_ENC_KIND, 1) < 0
              && panel_seq_banked(PANEL_ENC_MOVE, 0) < 0 && panel_seq_banked(0, 2) < 0);
        for (n = 0, ok = 1; n < KICKSEQ_NVALUE; n++)
            ok &= panel_seq_by_click(n) == (n == KICKSEQ_STEPS || n == KICKSEQ_HITS || n == KICKSEQ_ROT || n == KICKSEQ_REST || n == KICKSEQ_GRID || n == KICKSEQ_BRANCHES
                                            || n == KICKSEQ_CYCLES || n == KICKSEQ_LENGTH || n == KICKSEQ_PER || n == KICKSEQ_DICE);
        check("STEPS, HITS, ROT, REST, GRID, BRANCHES, CYCLES, LENGTH, PER and the DICE go one a click; CURVE, SHAPE, GATE and DEPTH turn as a knob", ok);
        check("layer 2's KNOB4 is PHASE: the kick's and SEQ n's both (one table), and with the LFO key held its cables' too", panel_seq_knob(PANEL_ENC_VALUES + 3u, 1) == KICKSEQ_PHASE
              && panel_seq_banked(PANEL_ENC_VALUES + 3u, 1) == KICKSEQ_PHASE && panel_seq_knob(PANEL_ENC_VALUES + 3u, 0) == KICKSEQ_REST && panel_seq_knob(PANEL_ENC_VALUES + 3u, 2) == KICKSEQ_DEPTH);
        check("PHASE: round the turn at both ends, a step each (2.8 degrees), as the LFO's PHASE; 0 to 127, a click of 4, 0 at power-on",
              panel_phase_round(127, 1) == 0 && panel_phase_round(0, -1) == 127 && panel_phase_round(124, 4) == 0 && panel_phase_round(0, -4) == 124 && panel_phase_round(8, 132) == 12
              && panel_phase_round(8, -100000) < 128 && panel_phase_round(40, 0) == 40 && panel_phase_round(200, 0) == 127 && panel_phase_round(200, 1) == 0 && kickseq_spec[KICKSEQ_PHASE].top == 127 && kickseq_spec[KICKSEQ_PHASE].per_click == 4
              && kickseq_spec[KICKSEQ_PHASE].start == 0);
        check("HITS: one a click, 0 to 64, stopping at the ends", panel_seq_clicked(KICKSEQ_HITS, 0, 1) == 1 && panel_seq_clicked(KICKSEQ_HITS, 4, 3) == 7
              && panel_seq_clicked(KICKSEQ_HITS, 60, 9) == 64 && panel_seq_clicked(KICKSEQ_HITS, 64, 1) == 64 && panel_seq_clicked(KICKSEQ_HITS, 2, -5) == 0);
        check("STEPS: 1 to 64, never 0; ROT and REST 0 to 127", panel_seq_clicked(KICKSEQ_STEPS, 64, 1) == 64 && panel_seq_clicked(KICKSEQ_STEPS, 60, 9) == 64 && panel_seq_clicked(KICKSEQ_STEPS, 2, -1) == 1
              && panel_seq_clicked(KICKSEQ_STEPS, 2, -9) == 1 && panel_seq_clicked(KICKSEQ_STEPS, 12, -1) == 11 && panel_seq_clicked(KICKSEQ_ROT, 124, 4) == 127
              && panel_seq_clicked(KICKSEQ_ROT, 1, -4) == 0 && panel_seq_clicked(KICKSEQ_REST, 126, 3) == 127);
        check("LENGTH: its six choices, GRID its twelve, BRANCHES 1 to 4, CYCLES its eight, PER two, the DICE 0 to 127, one a click, stopping at the ends",
              panel_seq_clicked(KICKSEQ_LENGTH, 3, 1) == 4 && panel_seq_clicked(KICKSEQ_LENGTH, 3, 9) == KICKSEQ_LENGTHS - 1u && panel_seq_clicked(KICKSEQ_GRID, 10, 5) == KICKSEQ_GRIDS - 1u
              && panel_seq_clicked(KICKSEQ_BRANCHES, 1, 9) == 3u && panel_seq_clicked(KICKSEQ_CYCLES, 3, 9) == KICKSEQ_CYCLES_N - 1u && panel_seq_clicked(KICKSEQ_PER, 0, 3) == 1u
              && panel_seq_clicked(KICKSEQ_DICE, 126, 1) == 127 && panel_seq_clicked(KICKSEQ_DICE, 127, 1) == 127 && panel_seq_clicked(KICKSEQ_DICE, 0, -1) == 0
              && panel_seq_clicked(KICKSEQ_DICE, 11, 3) == 14);
        check("a value out of its range comes back into it (a saved STEPS or HITS above 64 is 64)", panel_seq_clicked(KICKSEQ_HITS, 200, 0) == 64 && panel_seq_clicked(KICKSEQ_STEPS, 128, 0) == 64
              && panel_seq_clicked(KICKSEQ_STEPS, 100, -1) == 63 && panel_seq_clicked(KICKSEQ_STEPS, 0, 0) == 1 && panel_seq_clicked(KICKSEQ_DICE, 250, -1) == 126);
        /* OCT- held and STEPS: each click goes to the next multiple of 16 (param_snapped_every), kept in 1 .. 64, as TEMPO goes to the next ten */
        check("STEPS with OCT- held: 1, 16, 32, 48, 64 up, and 64 stays", panel_seq_steps_snapped(1, 1) == 16 && panel_seq_steps_snapped(16, 1) == 32 && panel_seq_steps_snapped(32, 1) == 48
              && panel_seq_steps_snapped(48, 1) == 64 && panel_seq_steps_snapped(64, 1) == 64 && panel_seq_steps_snapped(64, 5) == 64);
        check("STEPS with OCT- held, down: from 20 to 16, then 1; from 64 to 48 .. 16, 1; and 1 stays", panel_seq_steps_snapped(20, -1) == 16 && panel_seq_steps_snapped(16, -1) == 1
              && panel_seq_steps_snapped(64, -1) == 48 && panel_seq_steps_snapped(64, -3) == 16 && panel_seq_steps_snapped(64, -4) == 1 && panel_seq_steps_snapped(1, -1) == 1
              && panel_seq_steps_snapped(1, -7) == 1);
        check("STEPS with OCT- held, from between two: up to the next, down to the one below, a click each", panel_seq_steps_snapped(17, 1) == 32 && panel_seq_steps_snapped(31, 1) == 32
              && panel_seq_steps_snapped(8, 3) == 48 && panel_seq_steps_snapped(40, -2) == 16 && panel_seq_steps_snapped(17, -1) == 16 && panel_seq_steps_snapped(33, -1) == 32
              && panel_seq_steps_snapped(2, 1) == 16 && panel_seq_steps_snapped(15, -1) == 1);
        check("STEPS with OCT- held: a saved value above 64 is 64 first; no click gives the value; never 0; a huge turn stops at the ends",
              panel_seq_steps_snapped(100, -1) == 48 && panel_seq_steps_snapped(255, 1) == 64 && panel_seq_steps_snapped(0, 0) == 1 && panel_seq_steps_snapped(40, 0) == 40
              && panel_seq_steps_snapped(40, 100000) == 64 && panel_seq_steps_snapped(40, -100000) == 1 && panel_seq_steps_snapped(0, 1) == 16);
        check("STEPS without OCT- held is still one a click", panel_seq_clicked(KICKSEQ_STEPS, 16, 1) == 17 && panel_seq_clicked(KICKSEQ_STEPS, 16, -1) == 15);
        {   /* SELECT on the page (the LFO key not held): the kick's sequencer, then SEQ 1 to SEQ 12, thirteen stops */
            uint32_t at = 0, stops = 1;
            check("SELECT: thirteen stops, KICK then SEQ 1 to SEQ 12; the page starts on the kick's", PANEL_SEQ_STOPS == 13u && PANEL_SEQ_STOPS == DRONE_SEQS + 1u && (panel_t){ 0 }.seq_which == PANEL_SEQ_KICK
                  && PANEL_SEQ_KICK == 0u);
            while (panel_seq_select(at, 1) != at)
                at = panel_seq_select(at, 1), stops++;
            check("one click a stop from KICK to SEQ 12, then it stops at the end", at == DRONE_SEQS && stops == 13u && panel_seq_select(DRONE_SEQS, 5) == DRONE_SEQS);
            check("and back down to KICK, where it stops", panel_seq_select(DRONE_SEQS, -40) == PANEL_SEQ_KICK && panel_seq_select(1, -1) == PANEL_SEQ_KICK
                  && panel_seq_select(PANEL_SEQ_KICK, -1) == PANEL_SEQ_KICK && panel_seq_select(4, 0) == 4u);
            check("a stop out of range comes back into it", panel_seq_select(99, 0) == DRONE_SEQS && panel_seq_select(99, -1) == DRONE_SEQS - 1u);
        }
        {   /* OCT+ toggles PER on the third layer, as it toggles a mixer channel's sends PRE / POST; on the first two layers it does nothing, and with the LFO or ENV key held neither */
            uint8_t seq[KICKSEQ_NVALUE] = { 0 }, was[KICKSEQ_NVALUE];
            int32_t shown;
            uint32_t layer, on = 1;
            shown = panel_seq_oct_up(2, 0, seq);
            check("OCT+ on layer 3: PER BAR becomes LOOP, and the value line shows CYCLES (the encoder that PER's value line is on: its words end A LOOP)", seq[KICKSEQ_PER] == 1u && shown == PANEL_ENC_VALUES + 1
                  && panel_seq_knob(PANEL_ENC_VALUES + 1u, 2) == KICKSEQ_CYCLES);
            shown = panel_seq_oct_up(2, 0, seq);
            check("OCT+ again: back to BAR", seq[KICKSEQ_PER] == 0u && shown == PANEL_ENC_VALUES + 1);
            seq[KICKSEQ_PER] = 1;
            memcpy(was, seq, sizeof was);
            for (layer = 0; layer < 2u; layer++)
                on &= panel_seq_oct_up((int)layer, 0, seq) < 0 && !memcmp(seq, was, sizeof seq);
            check("on layers 1 and 2 OCT+ does nothing: no value moves, nothing is shown", on);
            check("with the LFO or ENV key held (the knobs are cables) OCT+ does nothing on layer 3 either", panel_seq_oct_up(2, 1, seq) < 0 && !memcmp(seq, was, sizeof seq));
            check("a layer out of range is the first: nothing", panel_seq_oct_up(7, 0, seq) < 0 && panel_seq_oct_up(-1, 0, seq) < 0 && !memcmp(seq, was, sizeof seq));
            seq[KICKSEQ_PER] = 200;     /* a byte out of its range: one more press is a switch to BAR, not a number past 1 */
            panel_seq_oct_up(2, 0, seq);
            check("PER holds 0 or 1 whatever it was", seq[KICKSEQ_PER] <= 1u);
        }
        {   /* its light: lit on the third layer only, on the SEQ page; the other pages as panel_button_lights has them */
            uint32_t used = PANEL_BTNS_USED, lit_bit = 1u << PANEL_BTN_OCT_UP, layer, ok = 1;
            for (layer = 0; layer < 3u; layer++)
                ok &= (panel_seq_lights(used, PANEL_SEQ, (int)layer) & lit_bit) == (layer == 2u ? lit_bit : 0u) && (panel_seq_lights(used, PANEL_SEQ, (int)layer) | lit_bit) == used;
            check("on the SEQ page the OCT+ light is on at layer 3 and off at layers 1 and 2; the other lights stay as they were", ok);
            check("on any other page it is left as it was, whatever the layer", panel_seq_lights(used, PANEL_KICK, 0) == used && panel_seq_lights(used, PANEL_PLAY, 1) == used && panel_seq_lights(used, PANEL_BANK, 0) == used);
            check("a light that is dark is not lit by it, and a layer out of range is the first", panel_seq_lights(used & ~lit_bit, PANEL_SEQ, 2) == (used & ~lit_bit) && !(panel_seq_lights(used, PANEL_SEQ, 9) & lit_bit));
        }
    }
    /* ---- THRESH and SLOPE are for an LFO as the TRIGGER ---- */
    {
        uint32_t t, ok = 1;
        for (t = 0; t < DRONE_TRIG_N; t++)
            ok &= panel_trigger_is_lfo(t) == (t >= DRONE_TRIG_LFO && t < DRONE_TRIG_LFO + DRONE_BANK_LFOS);
        check("a TRIGGER is an LFO for its sources LFO 1 to LFO 12 only: OFF, the SEQs and the kick's do not use THRESH and SLOPE (their dials go dim)",
              ok && !panel_trigger_is_lfo(DRONE_TRIG_OFF) && panel_trigger_is_lfo(DRONE_TRIG_LFO) && panel_trigger_is_lfo(DRONE_TRIG_SEQ - 1u) && !panel_trigger_is_lfo(DRONE_TRIG_SEQ)
              && !panel_trigger_is_lfo(DRONE_TRIG_KICK) && !panel_trigger_is_lfo(200u));
        check("which knobs are dim: the ENV page's THRESH and SLOPE, the LFO page's, when the TRIGGER is not an LFO; every other knob never",
              panel_env_dim(DRONE_ENV_THRESH, DRONE_TRIG_SEQ) && panel_env_dim(DRONE_ENV_SLOPE, DRONE_TRIG_OFF) && panel_env_dim(DRONE_ENV_THRESH, DRONE_TRIG_KICK)
              && !panel_env_dim(DRONE_ENV_THRESH, DRONE_TRIG_LFO + 2u) && !panel_env_dim(DRONE_ENV_SLOPE, DRONE_TRIG_LFO)
              && !panel_env_dim(DRONE_ENV_TRIGGER, DRONE_TRIG_SEQ) && !panel_env_dim(DRONE_ENV_GATE, DRONE_TRIG_SEQ) && !panel_env_dim(DRONE_ENV_ATTACK, DRONE_TRIG_OFF)
              && panel_bank_dim(DRONE_BANK_THRESH, DRONE_TRIG_SEQ + 3u) && panel_bank_dim(DRONE_BANK_SLOPE, DRONE_TRIG_OFF) && !panel_bank_dim(DRONE_BANK_SLOPE, DRONE_TRIG_LFO + 4u)
              && !panel_bank_dim(DRONE_BANK_TRIGGER, DRONE_TRIG_OFF) && !panel_bank_dim(DRONE_BANK_RATE, DRONE_TRIG_OFF));
    }

    check("a list or a count is a value of one a click and under 127: the style, a wave, the noise's bits, the bank's steps; not a pitch, a level, a time", panel_spec_is_list(&play_knob_spec[PLAY_STYLE])
          && panel_spec_is_list(&drone_lfo_spec[DRONE_LFO_WAVE]) && panel_spec_is_list(&drone_dis_spec[DRONE_DIS_NOISE][DRONE_NOISE_BITS]) && panel_spec_is_list(&drone_bank_spec[DRONE_BANK_STEPS])
          && !panel_spec_is_list(&drone_block_spec[DRONE_BLOCK_VCO][DRONE_VCO_PITCH]) && !panel_spec_is_list(&play_knob_spec[PLAY_TONE]) && !panel_spec_is_list(&drone_fb_spec[DRONE_FB_TIME])
          && !panel_spec_is_list(&drone_bank_spec[DRONE_BANK_PROB]));
    /* ---- a knob that chooses from a list goes one choice a click: FORMULA's four SOURCE knobs ---- */
    {
        uint32_t knob, zones, value, ok = 1;
        int32_t n;
        check("FORMULA's four source knobs are lists of 16; no other style's, and no other knob of it", FORMULA_ZONES == 16u
              && style_knob_zones(STYLE_RUNGLER, PLAY_SOURCE1) == 0 && style_knob_zones(STYLE_METAL, PLAY_SOURCE2) == 0 && style_knob_zones(STYLE_FORMULA, PLAY_TONE) == 0
              && style_knob_zones(STYLE_FORMULA, PLAY_STYLE) == 0 && style_knob_zones(STYLE_BOW, PLAY_SOURCE4) == 0);
        for (knob = PLAY_SOURCE1; knob <= PLAY_SOURCE4; knob++) {
            zones = style_knob_zones(STYLE_FORMULA, knob);
            ok &= zones == FORMULA_ZONES;
            value = 0;
            for (n = 1; n < (int32_t)zones; n++) {      /* N clicks from the first choice reach choice N, one at a time */
                value = panel_zone_turned(value, 1, zones);
                ok &= formula_zone(value) == (uint32_t)n;
            }
            ok &= panel_zone_turned(0, 15, zones) == value && formula_zone(value) == 15u;
            for (n = 1; n < 16; n++)
                ok &= formula_zone(panel_zone_turned(0, n, zones)) == (uint32_t)n;
        }
        check("from the first choice, N clicks reach choice N (FORMULA's own formula_zone says so)", ok);
        ok = 1;
        for (value = 0; value < 128u; value++) {
            uint32_t zone = formula_zone(value), up = panel_zone_turned(value, 1, FORMULA_ZONES), down = panel_zone_turned(value, -1, FORMULA_ZONES);
            ok &= zone == 15u ? up == value : up == (zone + 1u) * 8u + 4u && formula_zone(up) == zone + 1u;
            ok &= zone == 0u ? down == value : down == (zone - 1u) * 8u + 4u && formula_zone(down) == zone - 1u;
            ok &= panel_zone_turned(value, 0, FORMULA_ZONES) == value;
        }
        check("from any value, one click reaches the middle of the next zone, and the ends hold", ok);
        check("more clicks than there are zones: the end, and no overflow", panel_zone_turned(70, 100000, FORMULA_ZONES) == 15u * 8u + 4u && panel_zone_turned(70, -100000, FORMULA_ZONES) == 4u);
    }

    mixer_table_tests();
    mixer_saved_tests();
    mixer_apply_tests();
    puts(failed ? "panel_test: FAILED" : "panel_test: ok");
    return failed;
}

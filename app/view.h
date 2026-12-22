/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The screen: the selected voice as its chain of blocks (drone.h), left to right:
 *
 *   OP1                        PATCH      the voice, the open page
 *   [VCO] [VCF] [VCA] [ + ] [OUT]         a picture for each block, then the empty place while there is room, then OUT
 *   below the row: the place where the cursor is, large, with its values; or what the open page shows
 *   [ 1 ] [ 2 ] [ 3 ] [ 4 ] [ 5 ] [ 6 ]  the voices, then the kick: filled is heard, the yellow mark is the selected one
 *
 * The place where the cursor is has the yellow frame. While a block is chosen for it (OCT- held): the blocks to
 * choose from. Above each picture, three small marks: the LFOs with a cable to it, the open LFO's brighter. On an
 * LFO's page the LFO is below the row: its wave, its speed and the list of its cables. While the LFO key is
 * held, the place's values give way to the amounts of that LFO's cables to them; on an LFO's page, to the LFO's
 * cables to the two other LFOs. The feedback cable is a violet line over the row, from the output of its first block
 * back to the input of its second one, with arrows that show its direction, and has a page with its four values.
 *
 * The play page and the kick's have a scene in the sound's place: a still picture for each voice type (scenes.h), drawn when the page opens or the type changes. The band's
 * graph, a BOW's loop and the kick's two cuts take its place while they are in hand.
 *
 * The end of the chain (the GLO key) has the same frame, with EOC in the voice's place: its row is what the voices'
 * sends go through, the delay then the reverb, then the compressor where the voices themselves (DRY) join them, then
 * OUT. Below the row: the open effect, large, with its four values.
 *
 * A disruptor (the FX key) has DS1, DS2 or DS3 in the voice's place. Below: a picture of the disruptor as its values
 * make it, a dial for each right encoder, and over each voice's box how much of it that voice takes.
 *
 * The bank's page (the LFO key) has the shown LFO's number in the voice's place and the set of values the knobs hold,
 * its wave as the engine plays it, those values, and below them the row of the twelve LFOs, its pattern or its loop;
 * the LFO key held, the range a source LFO moves each of them over, in turquoise. On the play page the bank adds marks
 * under the dials, and while the LFO key is held, in turquoise, the range the current LFO moves each knob over.
 * The LFO key held, on any page that gives LFOs: SELECT turned shows the wave of the LFO it chose on the top line for a second, still.
 *
 * The kick's sequencer's page (the SEQ key) has OP6 in the voice's place, SEQ, the DICE and what ALGORITHM holds; below, the loop that plays now, each hit with its gate,
 * a cell for each step and the step now; four dials, the value line, and the branches (the trunk white, the loop now framed) when BRANCHES is above 1; else the band is empty.
 *
 * The ENV page (the ENV key) has the shown envelope's number in the voice's place, its shape (one trig, each segment as long as its time) with the yellow mark where it is, its values on
 * four layers, and the row of the twelve envelopes, its pattern or its loop (view_env). On the play page the VCA is KNOB4 of the seventh layer; the ENV key held, its envelope's amount in turquoise.
 *
 * The SEL page has SEL in the voice's place, then the version and the processor's load. Below: the tempo and the key in large (120 BPM, G HARM MIN, MODE 3), then four dials,
 * TEMPO, ROOT, SCALE and MODE (a list's dial is its place in the list), each with its name under it; the value line is the one turned last. The LFO key held: the path from the source LFO to
 * the tempo, the row of the twelve LFOs, and the source's amount onto the tempo.
 *
 * view_show(&model) draws only what is different from the last time; view_reset() makes it draw all again (after
 * something else wrote on the screen). It has no hardware code in it, so tests/view_test.c runs it on a computer.
 * The includer gives FONT_RECT(x, y, w, h, colour), as for font.h, and VIEW_BLIT(x, y, w, h, pixels) for w * h
 * RGB565 pixels, row by row. */
#pragma once
#include <stdint.h>
#include "app_id.h"
#include "drone.h"
#include "labels.h"
#include "panel.h"

/* the palette NIGHT, as RGB565: the ground, the values and the text, the names, the frames, the faint marks; pink (muted, cut, a fault, a load over 80 %), yellow (in hand),
 * turquoise (the LFO key held, DUCK), sea (cabled, not the current LFO), violet (ON, feedback) */
enum { VIEW_NIGHT = 0x1067, VIEW_WHITE = 0xFFFF, VIEW_LILAC = 0xA4B9, VIEW_DIM = 0x5A53, VIEW_FAINT = 0x312D, VIEW_PINK = 0xF151,
       VIEW_YELLOW = 0xF665, VIEW_TURQUOISE = 0x3E38, VIEW_SEA = 0x1249, VIEW_VIOLET = 0x9B7F,
       /* the open one's fill (T-032 part 3; Kevin, 2026-12-22, his D9: the open strip's fill "clearly stronger" than the first mock-up's 0x4A0F, which was too subtle): the module of the end of
        * the chain's row that the page is, the mixer's open channel's strip and its OP key, over the calm fill VIEW_FAINT of the others. Not a frame: nothing in the mixer or the row has one */
       VIEW_OPEN = 0x62D4 };
#define VIEW_ENCODERS 7u

typedef struct {                        /* all that the screen shows */
    uint8_t voices_heard;               /* bit n: voice n is heard: its channel is not muted; bit MIXER_KICK: the kick */
    uint8_t selected;                   /* the voice the knobs are for; PANEL_KICK_OP: the kick (the mixer's page: DRONE_VOICES is no channel) */
    uint8_t page;                       /* PANEL_VOICE .. */
    uint8_t choosing;                   /* a block is chosen for the cursor's place (OCT- held) */
    uint8_t touched;                    /* the encoder turned last on this page */
    uint8_t param[DRONE_NPARAM];        /* the selected voice's level and fade */
    uint8_t lfo[DRONE_LFO_NPARAM];      /* its LFO, on an LFO's page */
    uint8_t send;
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t duck[DRONE_DUCK_NPARAM];    /* the duck's page: its times and its depth (drone_duck_spec) */
    uint8_t dj[DRONE_DJ_NKNOB];         /* the DJ filter's knobs (drone_dj_knob_spec) */
    uint8_t dj_locked;                  /* the DJ filter's page: FILTER is in its middle and a click would not move it (panel_dj_locked): a padlock */
    uint8_t limited;                    /* the end of the chain: the compressor's ceiling holds the output at a full sample now (the engine's out_held, held a moment) */
    uint8_t load_percent;
    uint8_t faults;                     /* VIEW_CRASHED | VIEW_NO_AUDIO */
    uint8_t place;                      /* where the cursor is in its chain */
    uint8_t choice;                     /* while a block is chosen: the one chosen so far for that place */
    uint8_t lfo_held;                   /* the LFO key is down: the cables' amounts in place of the values */
    uint8_t lfo_current;                /* the LFO the cables shown are of: 0 .. */
    drone_block_controls_t block[DRONE_SLOTS];
    int8_t out_amount[DRONE_OUT_NCABLED][DRONE_LFOS];
    int8_t lfo_amount[DRONE_LFOS][DRONE_LFO_NCABLED][DRONE_LFOS];
    uint8_t fb[DRONE_FB_NPARAM];
    int8_t fb_amount[DRONE_LFOS];
    uint8_t style;                      /* the play page: the selected voice's style, its frequency and its knobs */
    uint8_t layer;                      /* and the layer in hand: 1, the knobs' second set (FREQ, RING, GAIN, BOUNCE); 2, the band; a BOW's 3 and 4, its loop; a RUNGLER's, METAL's or
                                         * FORMULA's 3, its source's four values */
    uint8_t band_graph;                 /* in the band's layer: the band's graph in the sound's place (panel_band_graph) */
    uint16_t freq;
    uint8_t knob[PLAY_NKNOB];
    uint8_t bow_source;                 /* the selected voice's SOURCE (play_voice_t's): a BOW's fourth layer shows it, SELF or a voice, OP1 .. OP5 */
    uint8_t howl[DRONE_HOWL_NPARAM];    /* its howl's seven values (play_voice_t's): the play page's sixth and seventh layers */
    uint8_t howl_fine;                  /* its howl's PITCH above the whole semitones in `howl`, 1/128 semitone (play_voice_t's) */
    uint8_t howl_full;                  /* the MIX it sounds with is up (a designed voice's: as its design sets it) and the two howls are other voices' (drone_howl_full): it has none */
    const design_t *design;             /* its style's design (style_design), or 0: none; its play page is its design's keys and knobs (panel_voice_knob) */
    uint8_t design_place[DESIGN_SLOTS]; /* its designed knobs' places (play_voice_t's), 0 .. 127 */
    knob_mod_t design_mod[4][KNOB_MODS];        /* the cables of the designed knobs KNOB1 .. KNOB4 hold in the layer in hand (play_voice_t's design_mod); none on another knob */
    uint8_t mixer[PANEL_CHANNELS][MIXER_NVALUE];        /* the mixer's page: each voice's channel, and the kick's (MIXER_KICK). A voice's level goes to DRONE_FADER_TOP, the kick's to 127 */
    uint8_t post[PANEL_CHANNELS];       /* its sends are taken after its level */
    uint8_t channel;                    /* the channel selected there: 0 none, 1 .. the voices', MIXER_KICK + 1 the kick's */
    uint8_t mixer_pick;                 /* with no channel: the strips the four knobs hold, a mask of six bits (mixer.h's MIXER_PICK_START); the value row names them */
    uint8_t level_locked;               /* bit n: voice n's level is locked on 0 dB and a click up would not move it (panel_level_locked). The mixer's row draws a padlock by it while a knob of the page holds that level */
    uint8_t duck_amount[PANEL_CHANNELS];        /* each voice's DUCK, 0 OFF .. 127 (drone_duck_db): a turquoise bar on its strip. The kick's (MIXER_KICK) is 0, and never drawn */
    uint8_t duck_held;                  /* the mixer, OCT- held: the levels are the voices' DUCKs (panel_mixer_value) */
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];    /* the disruptors' pages: each one's values */
    uint8_t dis_send[DRONE_DISRUPTORS][DRONE_VOICES];   /* how much of it each voice takes */
    uint8_t dis_to[DRONE_DISRUPTORS][DRONE_VOICES];     /* and where: DRONE_TO_... */
    /* the bank (V0.32). On its page `touched` is what was turned last: a DRONE_BANK_... value.
     * view_bank_take fills the shown LFO's part from the engine's picture of the bank */
    uint8_t bank_lfo;                   /* the LFO on the bank's page, and the one the play page's amounts are of: 0 .. */
    uint8_t bank_source;                /* the LFO key held on the bank's page: the LFO whose amounts the knobs are */
    uint8_t env_source;                 /* the ENV key held on the bank's page, the ENV page and the SEL page: the envelope whose cables the knobs are */
    uint8_t bank_set;                   /* the set of values the knobs hold there: PANEL_BANK_WAVE .. */
    uint8_t amount_touched;             /* the LFO key held: the encoder turned last */
    uint8_t lfo_preview;                /* and SELECT has just chosen the LFO: its wave on the top line (panel_lfo_preview) */
    uint16_t tempo;                     /* BPM */
    uint16_t bank_used;                 /* bit l: a cable takes the bank's LFO l (panel_bank_used) */
    uint16_t bank_synced;               /* bit l: the bank's LFO l is synced */
    uint8_t bank_knob[DRONE_BANK_NPARAM];       /* the shown LFO's own values, as its knobs set them */
    uint8_t bank_value[DRONE_BANK_NPARAM];      /* and as the engine takes them, with what the cables add */
    uint8_t bank_source_knob[DRONE_BANK_NPARAM];        /* the source LFO's own values, for its preview */
    knob_mod_t bank_cables[4][KNOB_MODS];       /* the cables onto the values KNOB1 .. KNOB4 hold in the set without shift (knob.h); none where a knob holds no cabled value */
    knob_mod_t tempo_mod[KNOB_MODS];            /* the cables onto the tempo, as the SEL page shows them */
    uint8_t key_root, key_scale, key_mode;      /* the global key (drone_key_t), as the SEL page shows it */
    int16_t bank_held;                  /* the shown LFO in the engine (drone_bank_view_t): the height a step that does not play holds, */
    uint32_t bank_phase, bank_step, bank_loop, bank_loop_at;    /* where it is in its step, its step, its loop, where it is in its loop */
    knob_mod_t banked_mod[PLAY_NBANKED][KNOB_MODS];     /* the selected voice's cables onto its knobs */
    int16_t bank_out[DRONE_BANK_LFOS];  /* the engine's bank as it was last taken (drone_bank_view_t): each LFO's output */
    int16_t bank_low[DRONE_BANK_LFOS], bank_high[DRONE_BANK_LFOS];     /* the least and the most each LFO gives, as its RANGE, LEVEL and OFFSET are set */
    uint32_t clock_phase;               /* where the clock is in its beat: as the engine gave it last, not ten times a second */
    uint8_t edit_open;                  /* EDIT's menu is open, over the page */
    uint8_t edit_choice;                /* its action chosen: PANEL_EDIT_... */
    uint8_t edit_voice;                 /* the voice it acts on: its title */
    /* the kick's page (OP6): its eight knobs (drone_kick_spec), the cables onto them and its layer in hand. `touched` is the encoder turned last */
    uint8_t kick_knob[DRONE_KICK_NKNOB];
    knob_mod_t kick_mod[DRONE_KICK_NKNOB][KNOB_MODS];
    uint8_t kick_layer;
    /* the kick's sequencer's page (SEQ): its fifteen values as the knobs set them and as the engine has them now (with the bank's LFOs: drone_kickseq_view_t), the
     * cables onto its twelve knobs, the step it is in (counted from PLAY) and its layer in hand. `touched` is the encoder turned last */
    uint8_t seq_knob[KICKSEQ_NVALUE];
    uint8_t seq_value[KICKSEQ_NVALUE];
    knob_mod_t seq_mod[KICKSEQ_NKNOB][KNOB_MODS];
    uint32_t seq_count;
    uint8_t seq_layer;
    uint8_t seq_which;                  /* the sequencer the page is of: 0 the kick's, 1 .. 12 SEQ n (panel_t's seq_which); then seq_knob, seq_value, seq_mod and seq_count are SEQ n's */
    /* the envelopes (ENV, Kevin's D27 and D28) and the selected voice's VCA (D26). On the ENV page `touched` is what was turned last: a DRONE_ENV_... value. view_env_take fills the envelopes' part */
    uint8_t env_held;                   /* the ENV key is held, not the LFO key: the knobs are an envelope's cables, on every page where the LFO key makes them an LFO's */
    uint8_t env_shown;                  /* the envelope on the ENV page, and the one the play page's, the kick's and the sequencer's cables are of: 0 .. */
    uint8_t env_set;                    /* the ENV page's layer: PANEL_ENV_ADSR .. */
    uint8_t env_knob[DRONE_ENV_NPARAM];         /* the shown envelope's own values, as its knobs set them */
    uint8_t env_value[DRONE_ENV_NPARAM];        /* and as the engine takes them, with what the cables add */
    knob_mod_t env_cables[4][KNOB_MODS];        /* the cables onto the values KNOB1 .. KNOB4 hold in the layer in hand */
    int16_t env_level[DRONE_ENVS];      /* each envelope's level as the engine gave it last, 0 .. 32767 */
    uint32_t env_since;                 /* the shown one's frames since its trig */
    uint16_t env_used;                  /* bit e: a cable takes envelope e (panel_env_used) */
    /* the TRIGGERs (Kevin, 2026-12-18): each envelope's and each bank LFO's (DRONE_TRIG_..., as the engine takes it), for the SEQ page's "ENV 2 LFO 5"; and what the shown one's source is
     * (view_trigger_take): an LFO's values as the engine has them, a SEQ's or the kick's sequencer's, for the pictures of the ENV page's third layer and the bank's fifth */
    uint8_t env_trigger[DRONE_ENVS];
    uint8_t lfo_trigger[DRONE_BANK_LFOS];
    uint8_t trig_lfo[DRONE_BANK_NPARAM];
    uint8_t trig_seq[KICKSEQ_NVALUE];
    uint8_t vca_less;                   /* the selected voice's VCA: 100 less its level (play_voice_t's) */
    knob_mod_t vca_mod[KNOB_MODS];      /* and its cables */
    uint16_t fb_time;                   /* the selected voice's feedback cable's knobs (play_voice_t's; Kevin, 2026-12-21): TIME in 1/16 frame, */
    uint8_t fb_cutoff, fb_resonance, fb_polarity;       /* CUTOFF and RESONANCE (dim with FILTER OFF), POLARITY (1 - INVERTED), */
    knob_mod_t fb_mod[DRONE_FB_NKNOB][KNOB_MODS];       /* and their cables: GLASS's white keys 3 and 4 */
    uint8_t fb_filter;                  /* its FILTER: DRONE_FB_FILTER_OFF, or DRONE_FB_FILTER_OF(DRONE_LADDER ..) */
} view_model_t;
enum { VIEW_CRASHED = 1, VIEW_NO_AUDIO = 2 };

/* ---- the values as text ---- */
static char *view_put(char *to, const char *text)
{
    while (*text)
        *to++ = *text++;
    *to = 0;
    return to;
}
static char *view_put_number(char *to, uint32_t value)
{
    char digits[10];
    uint32_t n = 0;
    do {
        digits[n++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value);
    while (n)
        *to++ = digits[--n];
    *to = 0;
    return to;
}
static void view_note_text(char *to, uint32_t pitch)    /* as MIDI numbers the notes: 60 is C4 */
{
    static const char *const name[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    to = view_put(to, name[pitch % 12u]);
    if (pitch < 12u)
        view_put(to, "-1");
    else
        view_put_number(to, pitch / 12u - 1u);
}
static void view_fine_text(char *to, uint32_t fine)     /* 64 is in tune */
{
    *to++ = fine < 64u ? '-' : '+';
    view_put_number(to, fine < 64u ? 64u - fine : fine - 64u);
}
static uint32_t view_cutoff_hz(uint32_t value)          /* drone.h's: 20 Hz * 2^(value / 15) */
{
    static const uint16_t part_q10[15] = { 1024, 1072, 1123, 1176, 1232, 1290, 1351, 1415, 1482, 1552, 1625, 1702, 1783, 1867, 1956 };
    return ((20u << (value / 15u)) * part_q10[value % 15u]) >> 10;
}
static void view_hz_text(char *to, uint32_t hz)
{
    if (hz < 1000u) {
        view_put_number(to, hz);
        return;
    }
    hz = (hz + 50u) / 100u;                             /* tenths of a kilohertz */
    to = view_put_number(to, hz / 10u);
    if (hz < 100u) {
        *to++ = '.';
        to = view_put_number(to, hz % 10u);
    }
    view_put(to, "K");
}
static void view_time_text(char *to, uint32_t ms)
{
    if (ms < 100u) {
        view_put(view_put_number(to, ms), " MS");
        return;
    }
    if (ms < 9950u) {
        ms = (ms + 50u) / 100u;                         /* tenths of a second */
        to = view_put_number(to, ms / 10u);
        *to++ = '.';
        to = view_put_number(to, ms % 10u);
    } else {
        to = view_put_number(to, (ms + 500u) / 1000u);
    }
    view_put(to, " S");
}
/* a time in the little room of the duck's lines (no space before its unit): "5MS", "508MS", "1.1S", "2.0S" */
static void view_short_time_text(char *to, uint32_t ms)
{
    if (ms < 1000u) {
        view_put(view_put_number(to, ms), "MS");
        return;
    }
    ms = (ms + 50u) / 100u;                             /* tenths of a second */
    to = view_put_number(to, ms / 10u);
    *to++ = '.';
    view_put(view_put_number(to, ms % 10u), "S");
}
static uint32_t view_fade_ms(uint32_t value)            /* drone_render's fade: the whole way, at 44118 frames a second */
{
    uint32_t slow = 127u - value;
    return DRONE_LEVEL_TOP / (8000u + slow * slow * slow * 5u) * 1000u / 44118u;
}
static uint32_t view_lfo_ms(uint32_t value)             /* one cycle: drone_render's speed, 62.6 s halved every 12 steps */
{
    static const uint16_t part_q10[12] = { 1024, 967, 912, 861, 813, 767, 724, 683, 645, 609, 575, 542 };
    return ((62622u >> (value / 12u)) * part_q10[value % 12u]) >> 10;
}
/* the reverb's time down to a thousandth for each decay value: 300 ms * 100^(value / 127), as drone_reverb_back_q13 */
static const uint16_t view_decay_ms[128] = {
    300, 311, 323, 334, 347, 360, 373, 387, 401, 416, 431, 447, 464, 481, 498, 517,
    536, 556, 576, 597, 620, 642, 666, 691, 716, 743, 770, 799, 828, 859, 890, 923,
    957, 993, 1029, 1067, 1107, 1148, 1190, 1234, 1280, 1327, 1376, 1427, 1479, 1534, 1590, 1649,
    1710, 1773, 1839, 1907, 1977, 2050, 2126, 2204, 2286, 2370, 2458, 2548, 2642, 2740, 2841, 2946,
    3055, 3168, 3285, 3406, 3532, 3662, 3797, 3938, 4083, 4234, 4390, 4552, 4720, 4895, 5075, 5263,
    5457, 5659, 5868, 6084, 6309, 6542, 6783, 7034, 7294, 7563, 7842, 8132, 8432, 8744, 9066, 9401,
    9748, 10108, 10482, 10869, 11270, 11686, 12118, 12565, 13029, 13510, 14009, 14526, 15063, 15619, 16196, 16794,
    17414, 18057, 18724, 19415, 20132, 20876, 21647, 22446, 23275, 24134, 25025, 25950, 26908, 27901, 28932, 30000,
};
static void view_percent_text(char *to, uint32_t value, uint32_t of)    /* "50%": `value` of `of`, to the nearest */
{
    view_put(view_put_number(to, (value * 100u + of / 2u) / of), "%");
}
/* a linear gain in dB below its top (127), "0", "-12", "OFF" with none: the engine's gain is the place / 128, not a
 * fader's log curve. 6.02 dB is 4096 of the log: 6165 / 2^10 */
static void view_gain_text(char *to, uint32_t value)
{
    uint32_t down;
    value = value > 127u ? 127u : value;
    if (!value) {
        view_put(to, "OFF");
        return;
    }
    down = (uint32_t)(((drone_log_q12(127u << 12) - drone_log_q12(value << 12)) * 6165 + (1 << 21)) >> 22);
    view_put_number(view_put(to, down ? "-" : ""), down);
}
/* the cut of the delay's and the reverb's tone filter, a one-pole low-pass: a = (32 + TONE * 224 / 127) / 256 of the
 * way to its input each frame, at 44118 Hz: -ln(1 - a) * 44118 / 2 pi. At the top a is 1: all of it is open (0) */
static const uint16_t view_tone_hz[128] = {
    938, 969, 1032, 1096, 1161, 1193, 1258, 1324, 1391, 1424, 1492, 1560, 1629, 1663, 1733, 1804,
    1875, 1911, 1984, 2057, 2131, 2205, 2243, 2319, 2396, 2473, 2512, 2591, 2671, 2752, 2792, 2874,
    2958, 3042, 3084, 3170, 3256, 3344, 3433, 3478, 3569, 3660, 3753, 3800, 3895, 3991, 4089, 4138,
    4238, 4339, 4441, 4493, 4598, 4704, 4812, 4922, 4978, 5090, 5204, 5320, 5379, 5498, 5619, 5742,
    5805, 5931, 6060, 6191, 6258, 6393, 6530, 6671, 6742, 6887, 7035, 7186, 7340, 7419, 7578, 7741,
    7909, 7994, 8167, 8345, 8527, 8620, 8810, 9005, 9206, 9308, 9518, 9734, 9957, 10187, 10305, 10547,
    10798, 11058, 11192, 11467, 11754, 12053, 12207, 12526, 12861, 13212, 13394, 13774, 14175, 14601, 15054, 15292,
    15794, 16334, 16920, 17232, 17901, 18641, 19468, 19921, 20926, 22099, 23508, 24335, 26355, 29202, 34069, 0,
};
static void view_tone_text(char *to, uint32_t tone)
{
    tone = tone > 127u ? 127u : tone;
    if (tone == 127u)
        view_put(to, "OPEN");
    else
        view_hz_text(to, view_tone_hz[tone]);
}
/* "X1.0": how much faster the style's LFOs go. style_patch adds (SPEED - 64) * 24 / 64 steps to each one's speed, 12
 * steps to an octave; it is the same for every style and every LFO */
static void view_speed_text(char *to, uint32_t speed)
{
    static const uint16_t part_q10[12] = { 1024, 1085, 1149, 1218, 1290, 1367, 1448, 1534, 1625, 1722, 1825, 1933 };   /* 2^(n / 12) */
    uint32_t steps = (uint32_t)(((int32_t)(speed > 127u ? 127u : speed) - PLAY_KNOB_MIDDLE) * PLAY_SPEED_REACH / PLAY_KNOB_MIDDLE + PLAY_SPEED_REACH);
    uint32_t tenths = ((((uint32_t)part_q10[steps % 12u] << (steps / 12u)) >> 2) * 10u + 512u) >> 10;      /* 24 steps down is a quarter */
    *to++ = 'X';
    to = view_put_number(to, tenths / 10u);
    *to++ = '.';
    view_put_number(to, tenths % 10u);
}

static const char *const view_wave_name[DRONE_NWAVE] = { [DRONE_SAW] = "SAW", [DRONE_SQUARE] = "SQUARE", [DRONE_TRIANGLE] = "TRIANGLE", [DRONE_STRING] = "STRING",
                                                         [DRONE_RUNGLER] = "RUNGLER", [DRONE_METAL] = "METAL", [DRONE_FORMULA] = "FORMULA",
                                                         [DRONE_PD_SAW] = "PD SAW", [DRONE_PD_SQUARE] = "PD SQUARE", [DRONE_PD_RESO] = "PD RESO",
                                                         [DRONE_MOD] = "MOD" };
static const char *const view_lfo_wave_name[DRONE_LFO_NWAVE] = {
    [DRONE_LFO_SINE] = "SINE", [DRONE_LFO_TRIANGLE] = "TRIANGLE", [DRONE_LFO_SAW] = "SAW", [DRONE_LFO_SQUARE] = "SQUARE",
};

/* ---- drawing ---- */
static void view_frame(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t thick, uint16_t colour)
{
    FONT_RECT(x, y, w, thick, colour);
    FONT_RECT(x, y + h - thick, w, thick, colour);
    FONT_RECT(x, y, thick, h, colour);
    FONT_RECT(x + w - thick, y, thick, h, colour);
}
/* text in a cell `w` wide that is cleared first; at its left, or with right != 0 at its right */
static void view_text(uint32_t x, uint32_t y, uint32_t w, uint32_t scale, const char *text, uint16_t colour, int right)
{
    uint32_t width = font_text_width(text, scale);
    FONT_RECT(x, y, w, 7u * scale, VIEW_NIGHT);
    if (width <= w)
        font_draw_text(right ? x + w - width : x, y, scale, text, colour);
}

/* A picture with lines is drawn here first, then sent row by row: one pass over the screen, so it does not flicker.
 * One byte a pixel: an ink. */
enum { VIEW_INK_NIGHT, VIEW_INK_WHITE, VIEW_INK_LILAC, VIEW_INK_DIM, VIEW_INK_YELLOW, VIEW_INK_TURQUOISE, VIEW_INK_VIOLET, VIEW_INK_PANEL, VIEW_INK_OPEN };
static const uint16_t view_ink[] = { VIEW_NIGHT, VIEW_WHITE, VIEW_LILAC, VIEW_DIM, VIEW_YELLOW, VIEW_TURQUOISE, VIEW_VIOLET, VIEW_FAINT, VIEW_OPEN };
#include "scenes.h"                     /* in these inks */
#define VIEW_CANVAS_W 226              /* the bank's rows have a frame a pixel each side of the 224 */
#define VIEW_CANVAS_H 64
static uint8_t view_canvas[VIEW_CANVAS_W * VIEW_CANVAS_H];
static int32_t view_canvas_w, view_canvas_h;

static void view_canvas_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t ink)   /* what is outside is left out */
{
    int32_t i, j, right = x + w > view_canvas_w ? view_canvas_w : x + w, bottom = y + h > view_canvas_h ? view_canvas_h : y + h;
    for (j = y < 0 ? 0 : y; j < bottom; j++)
        for (i = x < 0 ? 0 : x; i < right; i++)
            view_canvas[j * VIEW_CANVAS_W + i] = ink;
}
static void view_canvas_panel(int32_t w, int32_t h, uint8_t ink)       /* a canvas that is a filled panel, with no frame */
{
    view_canvas_w = w;
    view_canvas_h = h;
    view_canvas_rect(0, 0, w, h, ink);
}
static void view_canvas_start(int32_t w, int32_t h, uint32_t frame_thick, uint8_t frame_ink)
{
    view_canvas_panel(w, h, frame_ink);
    view_canvas_rect((int32_t)frame_thick, (int32_t)frame_thick, w - 2 * (int32_t)frame_thick, h - 2 * (int32_t)frame_thick, VIEW_INK_NIGHT);
}
static void view_canvas_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t ink)       /* two pixels thick; x0 <= x1 */
{
    int32_t x, before = y0;
    if (x1 <= x0) {
        view_canvas_rect(x0, y0 < y1 ? y0 : y1, 2, (y0 < y1 ? y1 - y0 : y0 - y1) + 2, ink);
        return;
    }
    for (x = x0; x <= x1; x++) {
        int32_t y = y0 + (y1 - y0) * (x - x0) / (x1 - x0);
        view_canvas_rect(x, y < before ? y : before, 2, (y < before ? before - y : y - before) + 2, ink);
        before = y;
    }
}
/* the canvas's columns from .. from + w only, at their place: what is outside the canvas is left out */
static void view_canvas_send_part(uint32_t x, uint32_t y, int32_t from, int32_t w)
{
    static uint16_t row[VIEW_CANVAS_W];
    int32_t i, j;
    w = from < 0 ? w + from : w;
    from = from < 0 ? 0 : from;
    w = from + w > view_canvas_w ? view_canvas_w - from : w;
    for (j = 0; j < view_canvas_h && w > 0; j++) {
        for (i = 0; i < w; i++)
            row[i] = view_ink[view_canvas[j * VIEW_CANVAS_W + from + i]];
        VIEW_BLIT(x + (uint32_t)from, y + (uint32_t)j, (uint32_t)w, 1u, row);
    }
}
static void view_canvas_send(uint32_t x, uint32_t y)
{
    view_canvas_send_part(x, y, 0, view_canvas_w);
}
/* a voice type's scene in the sound's place: the still picture that says which type it is (a style, or SCENE_KICK) */
static void view_scene(uint32_t which)
{
    const scene_t *scene = &scene_list[which < SCENE_NSCENE ? which : 0u];
    uint32_t i;
    view_canvas_start(SCENE_W, SCENE_H, 0, VIEW_INK_NIGHT);
    for (i = 0; i < SCENE_W * SCENE_H; i++)
        view_canvas[i / SCENE_W * VIEW_CANVAS_W + i % SCENE_W] = scene->ink[scene->pixels[i / 4u] >> i % 4u * 2u & 3u];
    view_canvas_send(8, 30);
}

#define VIEW_VOICES_Y 212u              /* the voices' boxes, and the kick's: they and the gaps of 4 between them fill 8 .. 232 */
#define VIEW_BOXES (DRONE_VOICES + 1u)  /* the voices', then the kick's (OP6) */
#define VIEW_VOICE_STEP (228u / VIEW_BOXES)
#define VIEW_VOICE_W (VIEW_VOICE_STEP - 4u)

/* ---- a patch ---- */
#define VIEW_CELLS (DRONE_SLOTS + 1u)   /* a full chain and OUT */
#define VIEW_CELL_X(cell) (6u + (cell) * 34u)
#define VIEW_CELL_Y 35u                 /* above the row: the LFOs' marks, and above them the feedback cable */
#define VIEW_CELL_W 28
#define VIEW_CELL_H 26
#define VIEW_PLACE_Y 72u                /* below the row: the place where the cursor is */
enum { VIEW_AT_NOTHING = PANEL_AT_OUT + 1 };
static const char *const view_block_name[DRONE_NBLOCK] = {
    [DRONE_BLOCK_NONE] = "", [DRONE_BLOCK_VCO] = "VCO", [DRONE_BLOCK_VCF] = "VCF", [DRONE_BLOCK_VCA] = "VCA", [DRONE_BLOCK_FX] = "FX",
};

typedef struct {                        /* all that one picture shows: bytes only, so that two compare byte by byte */
    uint8_t at;                         /* PANEL_AT_.., VIEW_AT_NOTHING */
    uint8_t cursor, preview;
    drone_block_controls_t block;
    uint8_t level, fade, send;          /* OUT's */
    int8_t out_amount[DRONE_OUT_NCABLED][DRONE_LFOS];
    uint8_t cabled;                     /* bit l: LFO l has a cable to it */
    uint8_t lfo_current;
    uint8_t idle;                       /* an FX block: it has no sound of its own, the sound goes through it */
} view_cell_t;

static int view_same(const void *a, const void *b, uint32_t bytes)
{
    const uint8_t *x = a, *y = b;
    while (bytes--)
        if (*x++ != *y++)
            return 0;
    return 1;
}

static view_cell_t view_cell(const view_model_t *m, uint32_t cell)
{
    uint32_t count = panel_patch_count(m->block);
    view_cell_t c = { 0 };
    c.at = (uint8_t)(cell < panel_patch_places(count) ? panel_patch_at(count, cell) : VIEW_AT_NOTHING);
    uint32_t p, l;
    c.cursor = cell == m->place;
    c.lfo_current = m->lfo_current;
    if (c.at == PANEL_AT_BLOCK)
        c.block = m->block[cell];
    c.idle = c.at == PANEL_AT_BLOCK && c.block.type == DRONE_BLOCK_FX;
    if (c.at == PANEL_AT_OUT)
        c.level = m->param[DRONE_LEVEL], c.fade = m->param[DRONE_FADE], c.send = m->send;
    for (l = 0; l < DRONE_LFOS; l++) {
        for (p = 0; p < DRONE_OUT_NCABLED && c.at == PANEL_AT_OUT; p++)
            c.cabled |= (uint8_t)((m->out_amount[p][l] != 0) << l), c.out_amount[p][l] = m->out_amount[p][l];
        for (p = 0; p < DRONE_BLOCK_NPARAM && c.at == PANEL_AT_BLOCK; p++)
            c.cabled |= (uint8_t)((c.block.amount[p][l] != 0) << l);
    }
    /* OCT- held with another block chosen: the place shows what it gets */
    if (c.cursor && m->choosing && c.at != PANEL_AT_OUT && m->choice < DRONE_NBLOCK && m->choice != c.block.type) {
        c.preview = 1;
        c.cabled = c.idle = 0;
        c.at = m->choice == DRONE_BLOCK_NONE ? PANEL_AT_NEW : PANEL_AT_BLOCK;
        c.block = panel_block_new(m->choice);
    }
    return c;
}

/* what a block, the empty place or OUT looks like, on the canvas in the space x, y, w, h */
static void view_picture(const view_cell_t *c, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t ink)
{
    int32_t right = x + w - 2, bottom = y + h - 2, middle = y + (h - 2) / 2;
    if (c->at == PANEL_AT_NEW) {                /* a plus */
        view_canvas_rect(x + w / 2 - 4, y + h / 2 - 1, 9, 2, VIEW_INK_DIM);
        view_canvas_rect(x + w / 2 - 1, y + h / 2 - 4, 2, 9, VIEW_INK_DIM);
    } else if (c->at == PANEL_AT_OUT) {         /* the fade in, as slow as it is, up to the level */
        int32_t top = bottom - (c->level & 127) * (h - 2) / 127, slope_x = x + 2 + (c->fade & 127) * (w / 2) / 127;
        view_canvas_line(x, bottom, slope_x, top, ink);
        view_canvas_line(slope_x, top, right, top, ink);
    } else if (c->block.type == DRONE_BLOCK_VCO) {      /* one cycle of its wave */
        if (c->block.kind == DRONE_SQUARE) {
            view_canvas_line(x, y, x, bottom, ink);
            view_canvas_line(x, y, x + w / 2, y, ink);
            view_canvas_line(x + w / 2, y, x + w / 2, bottom, ink);
            view_canvas_line(x + w / 2, bottom, right, bottom, ink);
            view_canvas_line(right, y, right, bottom, ink);
        } else if (c->block.kind == DRONE_TRIANGLE) {
            view_canvas_line(x, bottom, x + w / 2, y, ink);
            view_canvas_line(x + w / 2, y, right, bottom, ink);
        } else {
            view_canvas_line(x, bottom, right, y, ink);
            view_canvas_line(right, y, right, bottom, ink);
        }
    } else if (c->block.type == DRONE_BLOCK_VCF) {      /* flat, the resonance's peak at the cutoff, then down: steeper with four poles */
        int32_t flat_y = y + h * 2 / 5, cut_x = x + w / 8 + (c->block.param[DRONE_VCF_CUTOFF] & 127) * (w * 5 / 8) / 127;
        int32_t peak_y = flat_y - (c->block.param[DRONE_VCF_RESONANCE] & 127) * (flat_y - y) / 127;
        int32_t fall = c->block.kind == DRONE_LADDER ? 3 : 6, floor_x = cut_x + 1 + (bottom - peak_y) * fall * w / (9 * h);
        int32_t rise_x = cut_x - w / 8;
        view_canvas_line(x, flat_y, rise_x, flat_y, ink);
        view_canvas_line(rise_x, flat_y, cut_x, peak_y, ink);
        if (floor_x <= right) {
            view_canvas_line(cut_x, peak_y, floor_x, bottom, ink);
            view_canvas_line(floor_x, bottom, right, bottom, ink);
        } else {                                /* it leaves the space before it is down */
            view_canvas_line(cut_x, peak_y, right, peak_y + (right - cut_x) * (bottom - peak_y) / (floor_x - cut_x), ink);
        }
    } else if (c->block.type == DRONE_BLOCK_VCA) {      /* an amplifier's triangle: as large as the level, in the outline of all of it */
        int32_t level = c->block.param[DRONE_VCA_LEVEL] & 127, half = (h - 2) / 2 * level / 127, tip = x + (w - 2) * level / 127;
        if (ink != VIEW_INK_DIM) {
            view_canvas_line(x, y, x, bottom, VIEW_INK_DIM);
            view_canvas_line(x, y, right, middle, VIEW_INK_DIM);
            view_canvas_line(x, bottom, right, middle, VIEW_INK_DIM);
        }
        view_canvas_line(x, middle - half, x, middle + half, ink);
        view_canvas_line(x, middle - half, tip, middle, ink);
        view_canvas_line(x, middle + half, tip, middle, ink);
    } else if (c->block.type == DRONE_BLOCK_FX) {       /* the reverb's tail: bars that die away, further with a longer decay */
        static const uint8_t rough[8] = { 16, 11, 14, 9, 13, 10, 15, 12 };      /* of 16: not a smooth slope */
        int32_t bars = w / 3, last = 2 + (bars - 2) * (c->block.param[DRONE_FX_DECAY] & 127) / 127, i;
        for (i = 0; i < last; i++) {
            int32_t tall = (h - 2) * (last - i) / last * rough[i & 7] / 16;
            view_canvas_rect(x + i * 3, bottom - tall + 1, 2, tall + 1, c->idle ? VIEW_INK_DIM : ink);
        }
    }
}

static const char *view_cell_name(const view_cell_t *c)
{
    return c->at == PANEL_AT_OUT ? "OUT" : c->at == PANEL_AT_BLOCK ? view_block_name[c->block.type < DRONE_NBLOCK ? c->block.type : 0] : "";
}

static void view_cell_draw(const view_cell_t *c, uint32_t cell)      /* the picture, the line from the one before, the name below */
{
    uint32_t x = VIEW_CELL_X(cell), l;
    const char *name = view_cell_name(c);
    for (l = 0; l < DRONE_LFOS; l++)            /* the LFOs with a cable to it */
        FONT_RECT(x + 1u + l * 9u, VIEW_CELL_Y - 5u, 8, 3, !(c->cabled >> l & 1u) ? VIEW_NIGHT : l == c->lfo_current ? VIEW_TURQUOISE : VIEW_SEA);
    if (cell)
        FONT_RECT(x - 6u, VIEW_CELL_Y + 12u, 6, 2, c->at == VIEW_AT_NOTHING ? VIEW_NIGHT : VIEW_LILAC);
    FONT_RECT(x, VIEW_CELL_Y + VIEW_CELL_H + 3u, VIEW_CELL_W, 7, VIEW_NIGHT);
    if (c->at == VIEW_AT_NOTHING) {
        FONT_RECT(x, VIEW_CELL_Y, VIEW_CELL_W, VIEW_CELL_H, VIEW_NIGHT);
        return;
    }
    view_canvas_start(VIEW_CELL_W, VIEW_CELL_H, c->cursor ? 2 : 1, c->cursor ? VIEW_INK_YELLOW : VIEW_INK_DIM);
    view_picture(c, 5, 5, VIEW_CELL_W - 10, VIEW_CELL_H - 10, c->preview ? VIEW_INK_YELLOW : VIEW_INK_WHITE);
    view_canvas_send(x, VIEW_CELL_Y);
    font_draw_text(x + (VIEW_CELL_W - font_text_width(name, 1)) / 2u, VIEW_CELL_Y + VIEW_CELL_H + 3u, 1, name,
                   c->cursor ? VIEW_YELLOW : VIEW_LILAC);
}

/* the place's values, one row for each of the right encoders; the one turned last in white */
static void view_place_values(const view_model_t *m, const view_cell_t *c)
{
    char text[3][16] = { "", "", "" };
    uint32_t row;
    if (c->at == PANEL_AT_OUT) {
        view_put_number(view_put(text[0], "LVL "), c->level);
        view_time_text(text[1], view_fade_ms(c->fade & 127u));
        view_put_number(view_put(text[2], "SEND "), c->send);
    } else if (c->block.type == DRONE_BLOCK_VCO) {
        view_note_text(text[0], c->block.param[DRONE_VCO_PITCH] & 127u);
        view_fine_text(view_put(text[1], "FINE "), c->block.param[DRONE_VCO_FINE] & 127u);
    } else if (c->block.type == DRONE_BLOCK_VCF) {
        view_hz_text(view_put(text[0], "CUT "), view_cutoff_hz(c->block.param[DRONE_VCF_CUTOFF] & 127u));
        view_put_number(view_put(text[1], "RES "), c->block.param[DRONE_VCF_RESONANCE] & 127u);
    } else if (c->block.type == DRONE_BLOCK_VCA) {
        view_put_number(view_put(text[0], "LVL "), c->block.param[DRONE_VCA_LEVEL] & 127u);
    } else if (c->block.type == DRONE_BLOCK_FX) {
        view_put_number(view_put(text[0], "MIX "), c->block.param[DRONE_FX_MIX] & 127u);
        view_time_text(text[1], view_decay_ms[c->block.param[DRONE_FX_DECAY] & 127u]);
        view_put_number(view_put(text[2], "TONE "), c->block.param[DRONE_FX_TONE] & 127u);
    }
    for (row = 0; row < 3u; row++)
        view_text(128, VIEW_PLACE_Y + 32u + row * 18u, 104, 2, text[row], row + PANEL_ENC_VALUES == m->touched ? VIEW_WHITE : VIEW_LILAC, 0);
}

/* a cable's name and amount: "CUT -25" */
static char *view_amount_text(char *to, const char *name, int32_t amount)
{
    to = view_put(to, name);
    *to++ = ' ';
    *to++ = amount < 0 ? '-' : '+';
    return view_put_number(to, (uint32_t)(amount < 0 ? -amount : amount));
}
static const char *const view_cable_name[DRONE_NBLOCK][DRONE_BLOCK_NPARAM] = {
    [DRONE_BLOCK_NONE] = { "", "", "" }, [DRONE_BLOCK_VCO] = { "PIT", "", "PD" }, [DRONE_BLOCK_VCF] = { "CUT", "RES", "" },
    [DRONE_BLOCK_VCA] = { "LVL", "", "" }, [DRONE_BLOCK_FX] = { "MIX", "", "" },
};
static const char *const view_out_cable_name[DRONE_OUT_NCABLED] = { [DRONE_OUT_LEVEL] = "LVL", [DRONE_OUT_SEND] = "SND" };

/* the LFO key held: in the values' rows, the amount of the LFO's cable to each value; a row with no cable is lilac */
static void view_place_amounts(const view_model_t *m, const view_cell_t *c)
{
    uint32_t row, lfo = m->lfo_current < DRONE_LFOS ? m->lfo_current : 0u;
    for (row = 0; row < 3u; row++) {
        char text[16] = "";
        int32_t cable = panel_patch_cable(c->at, c->block.type, PANEL_ENC_VALUES + row), amount = 0;
        if (cable >= 0) {
            amount = c->at == PANEL_AT_OUT ? c->out_amount[cable][lfo] : c->block.amount[cable][lfo];
            view_amount_text(text, c->at == PANEL_AT_OUT ? view_out_cable_name[cable] : view_cable_name[c->block.type][cable], amount);
        }
        view_text(128, VIEW_PLACE_Y + 32u + row * 18u, 104, 2, text, amount ? VIEW_TURQUOISE : VIEW_LILAC, 0);
    }
}

static const char *view_kind_name(const view_cell_t *c)
{
    if (c->at != PANEL_AT_BLOCK)
        return "";
    if (c->block.type == DRONE_BLOCK_VCO)
        return view_wave_name[c->block.kind < DRONE_NWAVE ? c->block.kind : DRONE_SAW];
    if (c->block.type == DRONE_BLOCK_VCF)
        return panel_filter_name[c->block.kind < DRONE_NFILTER ? c->block.kind : DRONE_LADDER];
    if (c->block.type == DRONE_BLOCK_FX)        /* a patch's FX block lets the sound through; the end of the chain's reverb, drawn as one, is not idle */
        return c->idle ? "NO REVERB" : "REVERB";
    return "";
}

static void view_lfo_name(char *to, uint32_t lfo)
{
    to = view_put(to, "LFO ");
    *to++ = (char)('1' + (lfo < DRONE_LFOS ? lfo : 0u));
    *to = 0;
}

/* a patch's LFO page, below the row: the LFO's wave, as high as its depth, its speed and depth, and its cables as a
 * list: to a block (the place in the chain, the block, the value), to OUT, to an LFO, to the feedback's level.
 * `all`: it is drawn on a cleared screen */
#define VIEW_CABLE_ROWS 6u
#define VIEW_CABLE_Y (VIEW_PLACE_Y + 72u)
static void view_cable_row(const char *text, uint32_t *row, uint32_t *more)
{
    if (*row >= VIEW_CABLE_ROWS - 1u)           /* the last row stays free for how many more there are */
        (*more)++;
    else
        view_text(128, VIEW_CABLE_Y + (*row)++ * 12u, 104, 1, text, VIEW_TURQUOISE, 0);
}
static const char *const view_lfo_cable_name[DRONE_LFO_NCABLED] = { [DRONE_LFO_TO_SPEED] = "SPD", [DRONE_LFO_TO_DEPTH] = "DEP" };

static void view_place_lfo(const view_model_t *m, const view_model_t *shown, int all)
{
    char text[24];
    uint32_t wave = m->lfo[DRONE_LFO_WAVE] < DRONE_LFO_NWAVE ? m->lfo[DRONE_LFO_WAVE] : DRONE_LFO_SINE;
    uint32_t lfo = m->lfo_current < DRONE_LFOS ? m->lfo_current : 0u, count = panel_patch_count(m->block), cell, p, row = 0, more = 0;
    int touched_new = all || m->touched != shown->touched;
    if (all) {
        view_lfo_name(text, lfo);
        font_draw_text(8, VIEW_PLACE_Y + 8u, 2, text, VIEW_TURQUOISE);
    }
    if (touched_new || m->lfo[DRONE_LFO_WAVE] != shown->lfo[DRONE_LFO_WAVE])
        view_text(80, VIEW_PLACE_Y + 8u, 152, 2, view_lfo_wave_name[wave], m->touched == PANEL_ENC_KIND ? VIEW_WHITE : VIEW_LILAC, 1);
    if (all || m->lfo[DRONE_LFO_WAVE] != shown->lfo[DRONE_LFO_WAVE] || m->lfo[DRONE_LFO_DEPTH] != shown->lfo[DRONE_LFO_DEPTH]) {
        int32_t x, before = 31, reach = 1 + (m->lfo[DRONE_LFO_DEPTH] & 127) * 22 / 127;     /* two cycles */
        view_canvas_start(112, 62, 1, VIEW_INK_DIM);
        for (x = 6; x < 106; x += 4)
            view_canvas_rect(x, 31, 2, 1, VIEW_INK_DIM);
        for (x = 6; x < 106; x++) {
            int32_t y = 31 - drone_lfo_wave(wave, (uint32_t)(x - 6) * (0xFFFFFFFFu / 50u)) * reach / 32767;
            view_canvas_rect(x, y < before ? y : before, 2, (y < before ? before - y : y - before) + 2, VIEW_INK_TURQUOISE);
            before = y;
        }
        view_canvas_send(8, VIEW_PLACE_Y + 30u);
    }
    if (touched_new || m->lfo[DRONE_LFO_SPEED] != shown->lfo[DRONE_LFO_SPEED]) {
        view_time_text(text, view_lfo_ms(m->lfo[DRONE_LFO_SPEED] & 127u));
        view_text(128, VIEW_PLACE_Y + 32u, 104, 2, text, m->touched == PANEL_ENC_VALUES ? VIEW_WHITE : VIEW_LILAC, 0);
    }
    if (touched_new || m->lfo[DRONE_LFO_DEPTH] != shown->lfo[DRONE_LFO_DEPTH]) {
        view_put_number(view_put(text, "DEP "), m->lfo[DRONE_LFO_DEPTH] & 127u);
        view_text(128, VIEW_PLACE_Y + 50u, 104, 2, text, m->touched == PANEL_ENC_VALUES + 1u ? VIEW_WHITE : VIEW_LILAC, 0);
    }
    if (!all && view_same(m->block, shown->block, sizeof m->block) && view_same(m->out_amount, shown->out_amount, sizeof m->out_amount)
        && view_same(m->lfo_amount, shown->lfo_amount, sizeof m->lfo_amount) && view_same(m->fb_amount, shown->fb_amount, sizeof m->fb_amount))
        return;
    for (cell = 0; cell <= count; cell++)       /* each block's cables, then OUT's */
        for (p = 0; p < (cell < count ? DRONE_BLOCK_NPARAM : DRONE_OUT_NCABLED); p++) {
            int32_t amount = cell < count ? m->block[cell].amount[p][lfo] : m->out_amount[p][lfo];
            char *to = text;
            if (!amount || (cell < count && !drone_block_reach[m->block[cell].type][p]))
                continue;
            if (cell < count) {
                to = view_put(view_put_number(to, cell + 1u), " ");
                to = view_put(view_put(to, view_block_name[m->block[cell].type]), " ");
                view_amount_text(to, view_cable_name[m->block[cell].type][p], amount);
            } else {
                view_amount_text(view_put(to, "OUT "), view_out_cable_name[p], amount);
            }
            view_cable_row(text, &row, &more);
        }
    for (cell = 0; cell < DRONE_LFOS; cell++)   /* to the other LFOs */
        for (p = 0; p < DRONE_LFO_NCABLED; p++)
            if (m->lfo_amount[cell][p][lfo]) {
                char *to = view_put(text, "LFO ");
                *to++ = (char)('1' + cell);
                *to++ = ' ';
                view_amount_text(to, view_lfo_cable_name[p], m->lfo_amount[cell][p][lfo]);
                view_cable_row(text, &row, &more);
            }
    if (m->fb_amount[lfo]) {
        view_amount_text(text, "FB LVL", m->fb_amount[lfo]);
        view_cable_row(text, &row, &more);
    }
    if (!row && !more)
        view_text(128, VIEW_CABLE_Y + row++ * 12u, 104, 1, "NO CABLE", VIEW_LILAC, 0);
    if (more) {
        view_put(view_put_number(view_put(text, "+"), more), " MORE");
        view_text(128, VIEW_CABLE_Y + row++ * 12u, 104, 1, text, VIEW_LILAC, 0);
    }
    for (; row < VIEW_CABLE_ROWS; row++)
        view_text(128, VIEW_CABLE_Y + row * 12u, 104, 1, "", VIEW_LILAC, 0);
}

/* the LFO key held on an LFO's page: its cables to the two other LFOs, a row for each right encoder */
static void view_place_lfo_to(const view_model_t *m, const view_model_t *shown, int all)
{
    char text[24], *to;
    uint32_t lfo = m->lfo_current < DRONE_LFOS ? m->lfo_current : 0u, n, target, what;
    if (all) {
        view_lfo_name(text, lfo);
        view_put(text + 5, " TO");
        font_draw_text(8, VIEW_PLACE_Y + 8u, 2, text, VIEW_TURQUOISE);
    }
    if (!all && view_same(m->lfo_amount, shown->lfo_amount, sizeof m->lfo_amount))
        return;
    for (n = 0; panel_lfo_cable(PANEL_ENC_VALUES + n, lfo, &target, &what); n++) {
        to = view_put(text, "LFO ");
        *to++ = (char)('1' + target);
        *to++ = ' ';
        view_amount_text(to, what == DRONE_LFO_TO_SPEED ? "SPEED" : "DEPTH", m->lfo_amount[target][what][lfo]);
        view_text(8, VIEW_PLACE_Y + 32u + n * 18u, 224, 2, text, m->lfo_amount[target][what][lfo] ? VIEW_TURQUOISE : VIEW_LILAC, 0);
    }
}

/* the feedback cable ---- */
typedef struct { uint8_t on, from, to; } view_fb_t;
static view_fb_t view_fb(const view_model_t *m)
{
    view_fb_t fb = { m->fb[DRONE_FB_LEVEL] != 0, m->fb[DRONE_FB_FROM] < DRONE_SLOTS ? m->fb[DRONE_FB_FROM] : DRONE_SLOTS - 1u,
                     m->fb[DRONE_FB_TO] < DRONE_SLOTS ? m->fb[DRONE_FB_TO] : DRONE_SLOTS - 1u };
    uint32_t l;
    for (l = 0; l < DRONE_LFOS; l++)
        fb.on |= m->fb_amount[l] != 0;
    return fb;
}
/* over the row, in the gaps between the pictures: up from after its first block, along, and down to before its second.
 * Its direction: an arrow head where it goes back in, and one in the middle of the line over the row */
static void view_fb_cable(const view_model_t *m, const view_model_t *shown, int all)
{
    view_fb_t now = view_fb(m), before = view_fb(shown);
    uint32_t cell, from_x = VIEW_CELL_X(now.from) + VIEW_CELL_W + 2u, to_x = VIEW_CELL_X(now.to) - 4u, middle = (from_x + to_x) / 2u + 1u;
    if (!all && view_same(&now, &before, sizeof now))
        return;
    if (!all) {
        FONT_RECT(0, VIEW_CELL_Y - 12u, 240, 6, VIEW_NIGHT);
        for (cell = 0; cell < VIEW_CELLS; cell++)
            FONT_RECT(VIEW_CELL_X(cell) - 6u, VIEW_CELL_Y - 6u, 6, 18, VIEW_NIGHT);
    }
    if (!now.on)
        return;
    FONT_RECT(from_x, VIEW_CELL_Y - 10u, 2, 22, VIEW_VIOLET);
    FONT_RECT(to_x, VIEW_CELL_Y - 10u, 2, 22, VIEW_VIOLET);
    FONT_RECT(from_x < to_x ? from_x : to_x, VIEW_CELL_Y - 10u, (from_x < to_x ? to_x - from_x : from_x - to_x) + 2u, 2, VIEW_VIOLET);
    FONT_RECT(to_x - 1u, VIEW_CELL_Y + 9u, 4, 2, VIEW_VIOLET);           /* the head at its input: the gap is 6 wide */
    FONT_RECT(to_x - 2u, VIEW_CELL_Y + 7u, 6, 2, VIEW_VIOLET);
    if (from_x == to_x)                                                 /* to the next block: no line over the row */
        return;
    FONT_RECT(from_x < to_x ? middle - 2u : middle - 1u, VIEW_CELL_Y - 11u, 4, 4, VIEW_VIOLET);
    FONT_RECT(from_x < to_x ? middle - 2u : middle + 1u, VIEW_CELL_Y - 12u, 2, 6, VIEW_VIOLET);
}

/* the feedback's page, below the row. At the right its four values, a row for each right encoder; with the LFO key held, the
 * LFO's cable to its level in place of the level */
static void view_place_fb(const view_model_t *m, const view_model_t *shown, int all)
{
    char text[DRONE_FB_NPARAM][16], *to;
    uint32_t row, lfo = m->lfo_current < DRONE_LFOS ? m->lfo_current : 0u;
    uint32_t hundredths = (DRONE_FB_FRAMES(m->fb[DRONE_FB_TIME]) * 2267u + 500u) / 1000u;       /* of a millisecond: a frame is 22.67 us */
    view_fb_t fb = view_fb(m);
    if (all)
        font_draw_text(8, VIEW_PLACE_Y + 8u, 2, "FEEDBACK", VIEW_VIOLET);
    if (!all && view_same(m->fb, shown->fb, sizeof m->fb) && view_same(m->fb_amount, shown->fb_amount, sizeof m->fb_amount)
        && m->touched == shown->touched && m->lfo_held == shown->lfo_held && m->lfo_current == shown->lfo_current)
        return;
    view_put_number(view_put(text[DRONE_FB_FROM], "OUTPUT "), fb.from + 1u);    /* of the block at that place in the chain, as the row shows them */
    view_put_number(view_put(text[DRONE_FB_TO], "INPUT "), fb.to + 1u);         /* of the block at that place */
    if (m->lfo_held) {
        to = view_put(text[DRONE_FB_LEVEL], "L");
        *to++ = (char)('1' + lfo);
        view_amount_text(to, "", m->fb_amount[lfo]);
    } else {
        view_put_number(view_put(text[DRONE_FB_LEVEL], "LVL "), m->fb[DRONE_FB_LEVEL] & 127u);
    }
    to = view_put(view_put_number(text[DRONE_FB_TIME], hundredths / 100u), ".");
    *to++ = (char)('0' + hundredths / 10u % 10u);
    *to++ = (char)('0' + hundredths % 10u);
    view_put(to, " MS");
    for (row = 0; row < DRONE_FB_NPARAM; row++)
        view_text(128, VIEW_PLACE_Y + 32u + row * 18u, 104, 2, text[row],
                  m->lfo_held && row == DRONE_FB_LEVEL ? VIEW_TURQUOISE : row + PANEL_ENC_VALUES == m->touched ? VIEW_WHITE : VIEW_LILAC, 0);
}

/* what is below the row; the first three are of the place where the cursor is */
enum { VIEW_SHOW_PLACE, VIEW_SHOW_CHOICE, VIEW_SHOW_AMOUNTS, VIEW_SHOW_LFO, VIEW_SHOW_LFO_TO, VIEW_SHOW_FB };
static uint32_t view_place_mode(const view_model_t *m, uint32_t at)
{
    if (m->choosing && at != PANEL_AT_OUT)
        return VIEW_SHOW_CHOICE;
    if (m->page == PANEL_FEEDBACK)
        return VIEW_SHOW_FB;
    if (panel_page_lfo(m->page) >= 0)
        return m->lfo_held ? VIEW_SHOW_LFO_TO : VIEW_SHOW_LFO;
    return m->lfo_held ? VIEW_SHOW_AMOUNTS : VIEW_SHOW_PLACE;
}

/* below the row: the place where the cursor is, or the open LFO. `all`: it is drawn on a cleared screen */
static void view_place(const view_model_t *m, const view_model_t *shown, int all)
{
    view_cell_t now, before;
    view_model_t plain = *m;
    uint32_t i, mode;
    int content_new, touched_new;
    plain.choosing = 0;                         /* the place as it is, not what is chosen for it */
    now = view_cell(&plain, m->place);
    plain = *shown;
    plain.choosing = 0;
    before = view_cell(&plain, shown->place);
    mode = view_place_mode(m, now.at);
    if (!all && (now.at != before.at || now.block.type != before.block.type || mode != view_place_mode(shown, before.at)
                 || (mode <= VIEW_SHOW_AMOUNTS && m->place != shown->place) || m->lfo_current != shown->lfo_current)) {
        FONT_RECT(0, VIEW_PLACE_Y + 2u, 240, VIEW_VOICES_Y - VIEW_PLACE_Y - 2u, VIEW_NIGHT);
        all = 1;
    }
    content_new = all || !view_same(&now, &before, sizeof now);
    touched_new = all || m->touched != shown->touched;
    if (all)
        FONT_RECT(8, VIEW_PLACE_Y, 224, 1, VIEW_DIM);

    if (mode == VIEW_SHOW_CHOICE) {             /* the blocks to choose from, the chosen one yellow */
        uint32_t x = 8;
        if (all) {
            font_draw_text(8, VIEW_PLACE_Y + 8u, 2, "PUT", VIEW_YELLOW);
            font_draw_text(8, VIEW_PLACE_Y + 74u, 1, "LET GO OF OCT- TO KEEP", VIEW_LILAC);
        }
        for (i = 0; i < DRONE_NBLOCK; i++) {
            const char *name = i != DRONE_BLOCK_NONE ? view_block_name[i] : now.at == PANEL_AT_BLOCK ? "DEL" : "NONE";
            uint32_t w = font_text_width(name, 2);
            if (all || m->choice != shown->choice) {
                font_draw_text(x, VIEW_PLACE_Y + 40u, 2, name, i == m->choice ? VIEW_YELLOW : VIEW_LILAC);
                FONT_RECT(x, VIEW_PLACE_Y + 58u, w, 3, i == m->choice ? VIEW_YELLOW : VIEW_NIGHT);
            }
            x += w + 14u;
        }
        return;
    }
    if (mode == VIEW_SHOW_LFO) {
        view_place_lfo(m, shown, all);
        return;
    }
    if (mode == VIEW_SHOW_LFO_TO) {
        view_place_lfo_to(m, shown, all);
        return;
    }
    if (mode == VIEW_SHOW_FB) {
        view_place_fb(m, shown, all);
        return;
    }
    if (now.at == PANEL_AT_NEW) {
        if (all) {
            font_draw_text(8, VIEW_PLACE_Y + 8u, 2, "EMPTY", VIEW_YELLOW);
            font_draw_text(8, VIEW_PLACE_Y + 40u, 1, "HOLD OCT- AND TURN SELECT", VIEW_WHITE);
            font_draw_text(8, VIEW_PLACE_Y + 54u, 1, "TO PUT A BLOCK HERE", VIEW_WHITE);
        }
        return;
    }
    if (all)
        font_draw_text(8, VIEW_PLACE_Y + 8u, 2, view_cell_name(&now), VIEW_YELLOW);
    if (mode == VIEW_SHOW_AMOUNTS && all) {     /* whose cables: the LFO's name where the kind is */
        char name[8];
        view_lfo_name(name, m->lfo_current);
        view_text(60, VIEW_PLACE_Y + 8u, 172, 2, name, VIEW_TURQUOISE, 1);
    }
    if (mode == VIEW_SHOW_PLACE && (content_new || touched_new))
        view_text(60, VIEW_PLACE_Y + 8u, 172, 2, view_kind_name(&now), m->touched == PANEL_ENC_KIND ? VIEW_WHITE : VIEW_LILAC, 1);
    if (content_new) {
        view_canvas_start(112, 62, 1, VIEW_INK_DIM);
        view_picture(&now, 10, 10, 92, 42, VIEW_INK_WHITE);
        view_canvas_send(8, VIEW_PLACE_Y + 30u);
    }
    if (mode == VIEW_SHOW_AMOUNTS && content_new)
        view_place_amounts(m, &now);
    if (mode == VIEW_SHOW_PLACE && (content_new || touched_new))
        view_place_values(m, &now);
}

static void view_patch(const view_model_t *m, const view_model_t *shown, int all, int page_new)
{
    uint32_t cell;
    for (cell = 0; cell < VIEW_CELLS; cell++) {
        view_cell_t now = view_cell(m, cell), before = view_cell(shown, cell);
        if (all || !view_same(&now, &before, sizeof now))
            view_cell_draw(&now, cell);
    }
    view_fb_cable(m, shown, all);
    if (page_new && !all)
        FONT_RECT(0, VIEW_PLACE_Y, 240, VIEW_VOICES_Y - VIEW_PLACE_Y, VIEW_NIGHT);
    view_place(m, shown, page_new);
}

/* ---- the end of the chain ----
 * A row of its modules, the mixer first, each a filled panel with no frame, the cursor's in the open fill (VIEW_OPEN); below it the module's own page. The
 * mixer's dry sound goes over the effects into the DJ filter, then the compressor */
enum { VIEW_EOC_MIX, VIEW_EOC_DUCK, VIEW_EOC_DELAY, VIEW_EOC_REVERB, VIEW_EOC_FILTER, VIEW_EOC_COMP, VIEW_EOC_OUT, VIEW_EOC_CELLS };
#define VIEW_EOC_STEP 33u               /* seven cells of 28 and the gaps between them: 8 .. 233 */
#define VIEW_EOC_X(cell) (8u + (cell) * VIEW_EOC_STEP)
#define VIEW_EOC_GAP (VIEW_EOC_STEP - VIEW_CELL_W)
static const char *const view_eoc_name[VIEW_EOC_CELLS] = { "MIX", "DUCK", "DLY", "REV", "FILT", "COMP", "OUT" };
_Static_assert(VIEW_EOC_FILTER - VIEW_EOC_DUCK == PANEL_FILTER - PANEL_DUCK && VIEW_EOC_COMP - VIEW_EOC_DUCK == PANEL_COMP - PANEL_DUCK,
               "the effects' cells in the order of their pages");
static void view_mixer(const view_model_t *m, const view_model_t *shown, int all);

static uint32_t view_delay_ms(uint32_t time)
{
    return (drone_delay_length(time) * 1000u + DRONE_DELAY_FRAMES / 2u) / DRONE_DELAY_FRAMES;
}
static uint32_t view_threshold_db(uint32_t threshold)   /* below a full sample: 3/8 dB a step */
{
    return (127u - (threshold & 127u)) * 3u / 8u;
}
static void view_ratio_text(char *to, uint32_t ratio)   /* "2.0 TO 1": of what is above the threshold, a half is left */
{
    uint32_t tenths = (ratio & 127u) < 127u ? 1270u / (127u - (ratio & 127u)) : 0u;
    if (!tenths) {
        view_put(to, "LIMIT");
        return;
    }
    to = view_put_number(to, tenths / 10u);
    if (tenths < 100u) {
        *to++ = '.';
        to = view_put_number(to, tenths % 10u);
    }
    view_put(to, " TO 1");
}

/* the delay: the sound that goes in, then its echoes: further apart with a longer time, as many as the repeats leave */
static void view_echoes(int32_t x, int32_t y, int32_t w, int32_t h, int32_t step, int32_t repeats, uint8_t ink)
{
    int32_t at, tall = h;
    for (at = x; at + 3 <= x + w && tall >= 2; at += step) {
        view_canvas_rect(at, y + h - tall, 3, tall, at == x ? VIEW_INK_WHITE : ink);
        tall = tall * repeats / 128;
        tall = tall > h ? h : tall;
    }
}
/* the compressor: what comes out (up) for what goes in (to the right). Straight up to the threshold, flatter above it
 * by the ratio, all of it higher by the gain, and flat at the top: a full sample */
static void view_knee(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *comp, uint8_t ink, int guides)
{
    int32_t right = x + w - 2, bottom = y + h - 2, lift = (h - 2) * (comp[DRONE_COMP_GAIN] & 127) / 254;
    int32_t knee_x = x + (w - 2) * (comp[DRONE_COMP_THRESHOLD] & 127) / 127, knee_y = bottom - (knee_x - x) * (h - 2) / (w - 2);
    int32_t end_y = knee_y - (right - knee_x) * (h - 2) / (w - 2) * (127 - (comp[DRONE_COMP_RATIO] & 127)) / 127;
    int32_t from_x[2] = { x, knee_x }, from_y[2] = { bottom - lift, knee_y - lift }, to_x[2] = { knee_x, right }, to_y[2] = { knee_y - lift, end_y - lift };
    int32_t part;
    if (guides)
        for (part = x; part < x + w; part += 4)     /* the threshold */
            view_canvas_rect(part, knee_y, 2, 1, VIEW_INK_DIM);
    for (part = 0; part < 2; part++) {
        if (from_y[part] <= y) {                    /* all of it at the top */
            view_canvas_line(from_x[part], y, to_x[part], y, ink);
        } else if (to_y[part] < y) {                /* it gets to the top on its way */
            int32_t top_x = from_x[part] + (to_x[part] - from_x[part]) * (from_y[part] - y) / (from_y[part] - to_y[part]);
            view_canvas_line(from_x[part], from_y[part], top_x, y, ink);
            view_canvas_line(top_x, y, to_x[part], y, ink);
        } else {
            view_canvas_line(from_x[part], from_y[part], to_x[part], to_y[part], ink);
        }
    }
}
/* a cut's frequency in Hz for its place in 1/256 of a step: 20 Hz * 1000^(step / 127), as drone_band_g. From 100 Hz
 * to the nearest 10: a knob's step is more than that */
static uint32_t view_place_hz(int32_t place_q8)
{
    /* 1000^(1 / 127) is 2^(321.5 / 4096): a step of the place is 321.5 of the log */
    uint32_t hz = (20u * (uint32_t)drone_exp_q12((8 << 12) + ((drone_limited(place_q8 < 0 ? 0 : place_q8, DRONE_BAND_TOP) * 1286) >> 10))) >> 8;
    return hz < 100u ? hz : (hz + 5u) / 10u * 10u;
}
/* its three lines, each what its knob sets and not the knob's place: "LP 630" or "HP 1.2K", the side FILTER is on and
 * the cut in Hz ("OFF" in the middle); then each side's resonance as the height of its peak at the cut, in dB: "LPQ -3DB"
 * (none: a Butterworth's 3 dB down) to "LPQ 22DB" */
static void view_dj_text(char *to, const uint8_t *knob, uint32_t line)
{
    uint16_t dj_cut[DRONE_DJ_CUTS];
    uint8_t dj_res[DRONE_DJ_CUTS];
    drone_dj_of_knobs(knob, dj_cut, dj_res);
    if (line != DRONE_DJ_KNOB_FILTER) {
        int32_t peak = (int32_t)dj_res[line == DRONE_DJ_KNOB_LOW_RES ? DRONE_DJ_LOW : DRONE_DJ_HIGH] * 25 / 127 - 3;
        to = view_put(to, line == DRONE_DJ_KNOB_LOW_RES ? "LPQ " : "HPQ ");
        if (peak < 0)
            *to++ = '-';
        view_put(view_put_number(to, (uint32_t)(peak < 0 ? -peak : peak)), "DB");
    } else if (dj_cut[DRONE_DJ_LOW]) {
        view_hz_text(view_put(to, "LP "), view_place_hz(DRONE_BAND_TOP - dj_cut[DRONE_DJ_LOW]));
    } else if (dj_cut[DRONE_DJ_HIGH]) {
        view_hz_text(view_put(to, "HP "), view_place_hz(dj_cut[DRONE_DJ_HIGH]));
    } else {
        view_put(to, "OFF");
    }
}
/* a cut of the DJ filter's law, `past` 1/256 of a step into what it cuts (below 0: before it): how far down it is there, in 1/4 dB: 24 dB an octave down from its place,
 * with its resonance's peak there (`res` 0 .. 127: 3 dB down with none, 22 dB up with all, 10 steps wide each way) */
static int32_t view_cut_db4(int32_t past, uint32_t res)
{
    int32_t near = 10 * 256 - (past < 0 ? -past : past);
    return (past > 0 ? -(past * 15 / 2) / 256 : 0) + (near > 0 ? ((int32_t)res * 100 / 127 - 12) * near / (10 * 256) : 0);
}
/* the DJ filter: how loud each frequency comes out, 20 Hz at the left to 20 kHz at the right. As it goes in (0 dB) a
 * quarter of the way down, 88 dB from top to bottom. A straight line with no cut; a cut is 24 dB an octave down from
 * its place, with its resonance's peak there (3 dB down with none, 22 dB up with all, 10 steps wide each way). With
 * `guides`, dim dashes at 100 Hz, 1 kHz and 10 kHz */
static void view_cuts_curve(int32_t x, int32_t y, int32_t w, int32_t h, const uint16_t *dj_cut, const uint8_t *dj_res, uint8_t ink, int guides)
{
    int32_t cut[2], col, n, before = 0;
    drone_dj_places(dj_cut, cut);
    for (col = 0; guides && col < 3; col++) {   /* 0.233, 0.566 and 0.9 of the way */
        int32_t dash;
        for (dash = y; dash < y + h; dash += 8)
            view_canvas_rect(x + (w - 1) * (233 + 333 * col) / 1000, dash, 1, 4, VIEW_INK_DIM);
    }
    for (col = 0; col < w; col++) {
        int32_t place = col * DRONE_BAND_TOP / (w - 1), db4 = 0, at;
        for (n = 0; n < 2; n++) {
            if (n ? cut[1] == DRONE_BAND_TOP : !cut[0])
                continue;
            db4 += view_cut_db4(n ? place - cut[1] : cut[0] - place, dj_res[n]);       /* into what it cuts, 1/256 of a step */
        }
        at = y + h / 4 - db4 * h / (4 * 88);
        at = at < y ? y : at > y + h - 2 ? y + h - 2 : at;
        if (!col)
            before = at;
        view_canvas_rect(x + col, at < before ? at : before, 1, (at < before ? before - at : at - before) + 2, ink);
        before = at;
    }
}
static void view_dj_curve(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *knob, uint8_t ink, int guides)
{
    uint16_t dj_cut[DRONE_DJ_CUTS];
    uint8_t dj_res[DRONE_DJ_CUTS];
    drone_dj_of_knobs(knob, dj_cut, dj_res);
    view_cuts_curve(x, y, w, h, dj_cut, dj_res, ink, guides);
}
/* the duck's picture: the voices' level around one hit of the kick (the yellow mark): flat up to it, down over ATK, low for HOLD, back up over REL. Large: the times
 * share 80 % of the width in the proportion of their milliseconds, and the dip goes as far down as DEPTH says (none at 0: a straight line). In the row: the shape alone */
static void view_duck_curve(const view_model_t *m, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t ink, int large)
{
    int32_t top = y + 2, bottom = y + h - 5, hit = x + w / 10, down = hit + w * 3 / 10, low_to = x + w * 5 / 10, up = x + w * 8 / 10;
    if (large) {
        int32_t attack = (int32_t)drone_duck_attack_ms(m->duck[DRONE_DUCK_ATTACK]), hold = (int32_t)drone_duck_hold_ms(m->duck[DRONE_DUCK_HOLD]);
        int32_t release = (int32_t)drone_release_ms[m->duck[DRONE_DUCK_RELEASE] & 127u], total = attack + hold + release, span = w * 8 / 10;
        down = hit + span * attack / total;
        low_to = down + span * hold / total;
        up = low_to + span * release / total;
        bottom = top + (bottom - top) * (int32_t)drone_duck_depth_percent(m->duck[DRONE_DUCK_DEPTH]) / 100;
    }
    view_canvas_line(x, top, hit, top, ink);
    view_canvas_line(hit, top, down, bottom, ink);
    view_canvas_line(down, bottom, low_to, bottom, ink);
    view_canvas_line(low_to, bottom, up, top, ink);
    view_canvas_line(up, top, x + w - 1, top, ink);
    if (large) {
        view_canvas_rect(hit - 1, y + h - 12, 2, 12, VIEW_INK_YELLOW);   /* the kick's hit: a mark from the bottom */
        view_canvas_rect(hit - 3, y + h - 12, 6, 2, VIEW_INK_YELLOW);
    }
}
/* an effect's picture: in the row with values that show what it is, below the row with its own */
static void view_eoc_picture(const view_model_t *m, uint32_t cell, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t ink, int large)
{
    static const uint8_t comp_in_row[DRONE_COMP_NPARAM] = { [DRONE_COMP_THRESHOLD] = 64, [DRONE_COMP_RATIO] = 100 };
    static const uint8_t dj_in_row[DRONE_DJ_NKNOB] = { [DRONE_DJ_KNOB_FILTER] = 36, [DRONE_DJ_KNOB_LOW_RES] = 90 };
    view_cell_t as = { 0 };
    if (cell == VIEW_EOC_MIX) {                 /* three small faders */
        static const int32_t knob[3] = { 4, 0, 8 };
        int32_t f;
        for (f = 0; f < 3; f++) {
            view_canvas_rect(x + 3 + 6 * f, y, 1, h, ink);
            view_canvas_rect(x + 1 + 6 * f, y + knob[f] * (h - 3) / 13, 5, 3, ink);
        }
    } else if (cell == VIEW_EOC_DUCK) {         /* the voices' level around a hit: flat, down, held, back up */
        view_duck_curve(m, x, y, w, h, ink, large);
    } else if (cell == VIEW_EOC_DELAY) {
        view_echoes(x, y, w, h, large ? 5 + (int32_t)drone_delay_length(m->delay[DRONE_DELAY_TIME]) * (w / 2) / 43773 : 5,
                    large ? (m->delay[DRONE_DELAY_REPEATS] & 127) + ((m->delay[DRONE_DELAY_REPEATS] & 127) >> 5) : 90,
                    !large || (m->delay[DRONE_DELAY_TONE] & 127) >= 64 ? ink : VIEW_INK_LILAC);
    } else if (cell == VIEW_EOC_FILTER) {
        view_dj_curve(x, y, w, h, large ? m->dj : dj_in_row, ink, large);
    } else if (cell == VIEW_EOC_COMP) {
        view_knee(x, y, w, h, large ? m->comp : comp_in_row, ink, large);
    } else {                                    /* the reverb's tail, as an FX block's; OUT as a voice's */
        as.at = cell == VIEW_EOC_REVERB ? PANEL_AT_BLOCK : PANEL_AT_OUT;
        as.block.type = DRONE_BLOCK_FX;
        as.block.param[DRONE_FX_DECAY] = large ? m->reverb[DRONE_REVERB_DECAY] : 64;
        as.level = 100;
        as.fade = 60;
        view_picture(&as, x, y, w, h, ink);
    }
}

/* a cell's name under it, the cursor's in yellow. In its place while it is on, a light: under OUT a pink box with LIM, the compressor's ceiling holds the output at
 * a full sample (the sound is so loud that all of it is pulled down; it is never cut flat) */
static void view_eoc_name_draw(const view_model_t *m, uint32_t cell, uint32_t at)
{
    uint32_t x = VIEW_EOC_X(cell), y = VIEW_CELL_Y + VIEW_CELL_H + 3u;
    int lit = cell == VIEW_EOC_OUT && m->limited;
    const char *text = lit ? "LIM" : view_eoc_name[cell];
    FONT_RECT(x, y - 1u, VIEW_CELL_W, 9, lit ? VIEW_PINK : VIEW_NIGHT);
    font_draw_text(x + (VIEW_CELL_W - font_text_width(text, 1)) / 2u, y, 1, text, lit ? VIEW_NIGHT : cell == at ? VIEW_YELLOW : VIEW_LILAC);
}
/* an effect's four lines: what each knob sets, in its unit. `text` has 16 characters a line; the cell has room for 8,
 * so the TONE is "LP", the low-pass it sets, as the DJ filter's: "LP OPEN" */
static void view_eoc_texts(char (*text)[16], const view_model_t *m, uint32_t at)
{
    uint32_t n;
    if (at == VIEW_EOC_DUCK) {                  /* three letters each, so that the longest, HLD 508MS, fits the 110 pixels the lines have */
        view_short_time_text(view_put(text[DRONE_DUCK_ATTACK], "ATK "), drone_duck_attack_ms(m->duck[DRONE_DUCK_ATTACK]));
        view_short_time_text(view_put(text[DRONE_DUCK_HOLD], "HLD "), drone_duck_hold_ms(m->duck[DRONE_DUCK_HOLD]));
        view_short_time_text(view_put(text[DRONE_DUCK_RELEASE], "REL "), drone_release_ms[m->duck[DRONE_DUCK_RELEASE] & 127u]);
        view_put(view_put_number(view_put(text[DRONE_DUCK_DEPTH], "DEP "), drone_duck_depth_percent(m->duck[DRONE_DUCK_DEPTH])), "%");
    } else if (at == VIEW_EOC_DELAY) {
        view_put(view_put_number(text[DRONE_DELAY_TIME], view_delay_ms(m->delay[DRONE_DELAY_TIME])), " MS");
        view_percent_text(view_put(text[DRONE_DELAY_REPEATS], "RPT "), (m->delay[DRONE_DELAY_REPEATS] & 127u) * 33u / 32u, 128u);   /* + 1/32, as the engine */
        view_tone_text(view_put(text[DRONE_DELAY_TONE], "LP "), m->delay[DRONE_DELAY_TONE] & 127u);
        view_gain_text(view_put(text[DRONE_DELAY_LEVEL], "LVL "), m->delay[DRONE_DELAY_LEVEL] & 127u);
    } else if (at == VIEW_EOC_REVERB) {         /* the selected voice's send, then the reverb's own */
        text[0][0] = 0;                         /* KNOB1 has none here: a voice's send is the mixer's */
        view_time_text(text[1u + DRONE_REVERB_DECAY], view_decay_ms[m->reverb[DRONE_REVERB_DECAY] & 127u]);
        view_tone_text(view_put(text[1u + DRONE_REVERB_TONE], "LP "), m->reverb[DRONE_REVERB_TONE] & 127u);
        view_gain_text(view_put(text[1u + DRONE_REVERB_RETURN], "RET "), m->reverb[DRONE_REVERB_RETURN] & 127u);
    } else if (at == VIEW_EOC_FILTER) {
        for (n = 0; n < DRONE_DJ_NKNOB; n++)
            view_dj_text(text[n], m->dj, n);
        text[3][0] = 0;                         /* KNOB4 has none here */
    } else {
        uint32_t below = view_threshold_db(m->comp[DRONE_COMP_THRESHOLD]);
        view_put_number(view_put(text[DRONE_COMP_THRESHOLD], below ? "THR -" : "THR "), below);
        view_ratio_text(text[DRONE_COMP_RATIO], m->comp[DRONE_COMP_RATIO]);
        view_time_text(text[DRONE_COMP_RELEASE], drone_release_ms[m->comp[DRONE_COMP_RELEASE] & 127u]);
        view_put_number(view_put(text[DRONE_COMP_GAIN], "GAIN "), (m->comp[DRONE_COMP_GAIN] & 127u) * 24u / 127u);
    }
}
/* the DJ filter's padlock, 9 x 11 pixels, in the title's line at the right of its name (the name is 70 pixels wide, from x 8): a shackle over a solid body, in white; or the
 * place cleared. It is in no place that anything else is drawn on, so a change of the lock draws only it. Its rectangles, white then the keyhole dark violet: the kick's
 * page draws the same padlock in its picture (view_kick_picture) */
#define VIEW_LOCK_X 90u
#define VIEW_LOCK_Y (VIEW_PLACE_Y + 8u)
#define VIEW_LOCK_W 9u
#define VIEW_LOCK_H 11u
static const uint8_t view_lock_rect[5][4] = { { 2, 0, 5, 2 }, { 2, 0, 2, 5 }, { 5, 0, 2, 5 }, { 0, 5, VIEW_LOCK_W, 6 }, { 4, 7, 1, 2 } };    /* the shackle, the body, the keyhole */
static void view_lock_draw(uint32_t x, uint32_t y)      /* the padlock with its top left at x, y; it clears nothing (the ground under it is night) */
{
    uint32_t r;
    for (r = 0; r < 5u; r++)
        FONT_RECT(x + view_lock_rect[r][0], y + view_lock_rect[r][1], view_lock_rect[r][2], view_lock_rect[r][3], r < 4u ? VIEW_WHITE : VIEW_NIGHT);
}
static void view_dj_lock(int locked)
{
    FONT_RECT(VIEW_LOCK_X, VIEW_LOCK_Y, VIEW_LOCK_W, VIEW_LOCK_H, VIEW_NIGHT);
    if (locked)
        view_lock_draw(VIEW_LOCK_X, VIEW_LOCK_Y);
}
static void view_eoc(const view_model_t *m, const view_model_t *shown, int all, int page_new)
{
    uint32_t cell, at = m->page == PANEL_MIXER ? VIEW_EOC_MIX : VIEW_EOC_DUCK + m->page - PANEL_DUCK, row;
    uint32_t up = VIEW_EOC_X(VIEW_EOC_MIX) + VIEW_CELL_W / 2u, dry = VIEW_EOC_X(VIEW_EOC_DELAY) + 3u, down = VIEW_EOC_X(VIEW_EOC_FILTER) - 7u;
    char text[4][16];
    if (all) {                                  /* the mixer's dry sound: up from it, over the row with its name in the line, down before FILT */
        FONT_RECT(up, VIEW_CELL_Y - 8u, 2, 8, VIEW_LILAC);
        FONT_RECT(up, VIEW_CELL_Y - 8u, dry - 3u - up, 2, VIEW_LILAC);
        font_draw_text(dry, VIEW_CELL_Y - 11u, 1, "DRY", VIEW_LILAC);
        FONT_RECT(dry + font_text_width("DRY", 1) + 3u, VIEW_CELL_Y - 8u, down - dry - font_text_width("DRY", 1) - 3u, 2, VIEW_LILAC);
        FONT_RECT(down, VIEW_CELL_Y - 8u, 2, 20, VIEW_LILAC);
        FONT_RECT(8, VIEW_PLACE_Y, 224, 1, VIEW_DIM);
    }
    if (page_new)
        for (cell = 0; cell < VIEW_EOC_CELLS; cell++) {
            uint32_t x = VIEW_EOC_X(cell);
            if (cell)
                FONT_RECT(x - VIEW_EOC_GAP, VIEW_CELL_Y + 12u, VIEW_EOC_GAP, 2, VIEW_LILAC);
            view_canvas_panel(VIEW_CELL_W, VIEW_CELL_H, cell == at ? VIEW_INK_OPEN : VIEW_INK_PANEL);
            view_eoc_picture(m, cell, 5, 5, VIEW_CELL_W - 10, VIEW_CELL_H - 10, VIEW_INK_WHITE, 0);
            view_canvas_send(x, VIEW_CELL_Y);
            view_eoc_name_draw(m, cell, at);
        }
    else if (!m->limited != !shown->limited)    /* the light came on, or went off */
        view_eoc_name_draw(m, VIEW_EOC_OUT, at);
    if (at == VIEW_EOC_MIX) {                   /* the mixer's strips below the row */
        if (page_new)                           /* down to the load's line: the mixer has its own keys' boxes */
            FONT_RECT(0, VIEW_PLACE_Y + 2u, 240, 236u - VIEW_PLACE_Y - 2u, VIEW_NIGHT);
        view_mixer(m, shown, page_new);
        return;
    }
    if (!page_new && view_same(m->delay, shown->delay, sizeof m->delay) && view_same(m->comp, shown->comp, sizeof m->comp)
        && view_same(m->duck, shown->duck, sizeof m->duck) && view_same(m->dj, shown->dj, sizeof m->dj) && view_same(m->reverb, shown->reverb, sizeof m->reverb) && m->send == shown->send
        && m->touched == shown->touched) {
        if (at == VIEW_EOC_FILTER && !m->dj_locked != !shown->dj_locked)      /* only the padlock came or went */
            view_dj_lock(m->dj_locked);
        return;
    }
    if (page_new) {
        FONT_RECT(0, VIEW_PLACE_Y + 2u, 240, VIEW_VOICES_Y - VIEW_PLACE_Y - 2u, VIEW_NIGHT);
        font_draw_text(8, VIEW_PLACE_Y + 8u, 2, panel_page_name[m->page], VIEW_YELLOW);
    }
    if (at == VIEW_EOC_FILTER && (page_new || !m->dj_locked != !shown->dj_locked))
        view_dj_lock(m->dj_locked);
    view_canvas_start(112, 62, 1, VIEW_INK_DIM);
    view_eoc_picture(m, at, 8, 8, 96, 46, VIEW_INK_WHITE, 1);
    view_canvas_send(8, VIEW_PLACE_Y + 30u);
    view_eoc_texts(text, m, at);
    for (row = 0; row < 4u; row++)
        view_text(at == VIEW_EOC_DUCK ? 122 : 128, VIEW_PLACE_Y + 32u + row * 18u, at == VIEW_EOC_DUCK ? 110 : 104, 2, text[row],
                  row + PANEL_ENC_VALUES == m->touched ? VIEW_WHITE : VIEW_LILAC, 0);     /* the duck's lines start 6 pixels earlier: HLD 508MS is 106 wide */
}

/* ---- the play page ----
 * The selected voice's sound as it is now, over 9.4 ms; below it a dial for each right encoder with its knob's name,
 * and the name and the value of the knob turned last. In the second layer: the knobs' second set. A BOW's fourth layer has
 * its SOURCE, SELF or a voice (OP2), in lilac at the right of the knob's value. In the band's layer, while
 * its knobs are turned and a second after: the band's graph in the sound's place. Over the voices' boxes the band is empty, but for the row of the twelve LFOs
 * while the LFO key is held */
#define VIEW_LINKS_Y 190u               /* the band over the voices' boxes: 22 high, down to them */
#define VIEW_DIAL_X(n) (36u + (n) * 56u)
#define VIEW_DIAL_Y 132u               /* the dials' centre: as big as four fit across, with a gap */
#define VIEW_DIAL_NAME_Y 150u          /* their names, from the open bottom of their rings down: 14 high (font.h's tall font) */
#define VIEW_DIAL_NAME_W 40u            /* a name's place, round its dial's centre: any four letters fit (10 pixels each at most, with their spacing) */
#define VIEW_DIAL_VALUE_Y 174u         /* the line under them: the name and the value turned last */
#define VIEW_DIAL_VALUE_W 130u         /* its width: "BOUNCE 100%" and "BOUNCE -100" (130 px) fit */
#define VIEW_SOURCE_W 46u               /* a BOW's SOURCE at the right of the value line, right-aligned to 232: SELF is the widest, 46 px at the large size */
static const char *const view_knob_name[PLAY_NKNOB] = {
    [PLAY_TONE] = "TONE", [PLAY_STYLE] = "STYLE", [PLAY_GRIT] = "GRIT", [PLAY_SPEED] = "SPEED",
    [PLAY_HP] = "HP", [PLAY_POS] = "POSITION", [PLAY_LP] = "LP", [PLAY_RING] = "RING", [PLAY_BRIGHT] = "BRIGHT", [PLAY_BOUNCE] = "BOUNCE",
    [PLAY_STRUCTURE] = "STRUCT", [PLAY_FEEDBACK] = "FEEDBACK", [PLAY_COMB] = "COMB", [PLAY_COMB_FREQ] = "C.FREQ", [PLAY_CUTOFF] = "CUTOFF", [PLAY_RESONANCE] = "RESO",
};
/* what a BOW calls the knobs that are not what the others call them: its TONE is the bow's PRESS, its GRIT where the bow touches */
static const char *const view_bow_knob_name[PLAY_NKNOB] = { [PLAY_TONE] = "PRESS", [PLAY_GRIT] = "POINT" };
/* GLASS's feedback cable's knobs under their dials (PANEL_PLAY_FB + DRONE_FB_KNOB_...: CUTOFF is CUT there, labels.h), and their full names, on the amount line */
static const char *const view_fb_name[DRONE_FB_NKNOB] = { "TIME", "CUTOFF", "RES", "POL", "FILT" };
static const char *const view_fb_full_name[DRONE_FB_NKNOB] = { "TIME", "CUTOFF", "RESONANCE", "POLARITY", "FILTER" };
/* the howl's seven values under their dials (PANEL_PLAY_HOWL + DRONE_HOWL_...): FEEDBACK, CUTOFF and RESO as a BOW's loop calls its own */
static const char *const view_howl_name[DRONE_HOWL_NPARAM] = { "MIX", "PITCH", "FEEDBACK", "DETUNE", "CUTOFF", "RESO", "FOLD" };
/* what RUNGLER, METAL and FORMULA call their four SOURCE knobs (drone.h's DRONE_SOURCE_...): each engine's own four. RUNGLER's TONE is XOR here, as TONE is the first layer's */
static const char *const view_source_name[DRONE_NSOURCE][DRONE_SOURCE_NCTL] = {
    { "RATE", "RUNG", "LOOP", "XOR" }, { "SHAPE", "RING", "DUST", "HIT" }, { "FORM", "A", "B", "LOOP" },
};
static uint32_t view_source_of(uint32_t style)          /* the style's place in view_source_name: RUNGLER's for any other */
{
    return style_source(style) ? style - STYLE_RUNGLER : 0u;
}

static void view_freq_text(char *to, uint32_t freq)     /* "92.5 HZ"; from 1 kHz: "1047 HZ" */
{
    uint32_t hz10 = style_freq_hz10(freq);
    if (hz10 < 10000u) {
        to = view_put_number(to, hz10 / 10u);
        *to++ = '.';
        to = view_put_number(to, hz10 % 10u);
    } else {
        to = view_put_number(to, (hz10 + 5u) / 10u);
    }
    view_put(to, " HZ");
}

/* a pitch that is one of the seven notes of the global key (drone_scale_notes), in any octave; every pitch is with SCALE OFF */
static int view_pitch_in_key(const view_model_t *m, uint32_t pitch)
{
    const drone_key_t key = { m->key_root, m->key_scale, m->key_mode };
    int32_t note[7];
    uint32_t n;
    drone_scale_notes(&key, note);
    for (n = 0; n < 7u; n++)
        if ((uint32_t)note[n] % 12u == pitch % 12u)
            return 1;
    return key.scale >= DRONE_NSCALE;
}
/* a frequency that is on a note: the note's name, "A4" (pitch 69, 440 Hz); 0 when it is between two notes */
static int view_freq_note_text(char *to, uint32_t freq)
{
    if (freq % 128u)
        return 0;
    view_note_text(to, freq / 128u);
    return 1;
}

/* ---- a dial: a round knob with a line where it is, in a ring ----
 * The ring goes three quarters of a circle, from the bottom left over the top to the bottom right. On it: a lit arc,
 * the range LFOs move the value over (as each one's RANGE, LEVEL and OFFSET are set: an LFO that goes up only moves it
 * to one side of the knob's line only), and a lit dot, the value as the LFOs have it now. A position on the dial is one of VIEW_DIAL_STEPS + 1, 0 at the bottom left. Both are drawn in a block of
 * pixels that is sent at once: smooth edges (each edge pixel takes its share of the colour), and no flicker.
 * Each of the four knobs on the row has its own colour (violet, turquoise, yellow, pink, by its place), for its face, lighter to the top left, and its
 * contour; its line is dark (the ground's colour: white would not read on the yellow face).
 * The sizes are in 1/16 of a pixel. */
#define VIEW_DIAL_STEPS 192u
#define VIEW_NO_DOT 0xFFu               /* a dial without a dot, or a knob without its line */
#define VIEW_DIAL_HALF 25               /* the block: 51 pixels wide, the dial's centre in its middle */
#define VIEW_DIAL_SIZE (2u * VIEW_DIAL_HALF + 1u)
#define VIEW_DIAL_ROWS (VIEW_DIAL_HALF + (int32_t)(VIEW_DIAL_NAME_Y - VIEW_DIAL_Y))    /* of it, down to the name: what is below is the name's, so a dial that moves does not wipe it */
#define VIEW_RING_R 336                 /* 21 pixels: the dot and its glow end in the block */
#define VIEW_RING_LINE 12               /* half its line: the contour */
#define VIEW_RING_ARC 28                /* half the lit arc */
#define VIEW_RING_DOT 40                /* the dot's radius; its glow goes 1.5 pixels more */
#define VIEW_RING_GLOW 24
#define VIEW_KNOB_R 240                 /* the knob: 15 pixels */
#define VIEW_KNOB_LINE_FROM 64          /* its line, from 4 pixels out of the centre to 12 */
#define VIEW_KNOB_LINE_TO 192
#define VIEW_KNOB_LINE 18               /* half the line */
#define VIEW_TURN 4096                  /* an angle: 1/4096 of a turn, clockwise from straight down */
typedef struct { uint8_t knob, from, to, dot; uint16_t ink; } view_dial_t;     /* from > to: no arc */
typedef uint16_t view_dial_block_t[VIEW_DIAL_SIZE * VIEW_DIAL_ROWS];

static uint32_t view_root(uint32_t n)           /* the whole square root */
{
    uint32_t root = 0, bit = 1u << 30;
    while (bit > n)
        bit >>= 2;
    for (; bit; bit >>= 2) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
    }
    return root;
}
static int32_t view_sin(uint32_t angle)         /* in 1/4096; within 0.2 % (Bhaskara's) */
{
    int32_t half = (int32_t)(angle % VIEW_TURN) & (VIEW_TURN / 2 - 1), q = half * (VIEW_TURN / 2 - half);
    int32_t s = q * 1024 / (327680 - q / 16);
    return angle % VIEW_TURN >= VIEW_TURN / 2u ? -s : s;
}
/* the angle of a point (x, y) from the centre, y down the screen: clockwise from straight down; within 0.1 degree */
static uint32_t view_angle(int32_t x, int32_t y)
{
    int32_t across = -x, along = y, a = across < 0 ? -across : across, b = along < 0 ? -along : along, t, base;
    if (!a && !b)
        return 0;
    t = (a < b ? a : b) * 4096 / (a > b ? a : b);
    base = (512 * t + (int32_t)(178u * (uint32_t)t * (uint32_t)(4096 - t) / 4096u)) / 4096;  /* atan, to 1/8 of a turn */
    base = a > b ? VIEW_TURN / 4 - base : base;
    if (along < 0)
        base = VIEW_TURN / 2 - base;
    return (uint32_t)(across < 0 ? VIEW_TURN - base : base) % VIEW_TURN;
}
static uint32_t view_dial_angle(uint32_t at)    /* a position on the dial: 45 degrees from straight down, then 270 */
{
    return VIEW_TURN / 8u + at * (VIEW_TURN * 3u / 4u) / VIEW_DIAL_STEPS;
}
static uint32_t view_cover(int32_t inside)      /* how much of a pixel a shape covers, 0 .. 256: `inside` its edge */
{
    inside += 8;
    return inside <= 0 ? 0u : inside >= 16 ? 256u : (uint32_t)inside * 16u;
}
static uint16_t view_mix(uint16_t under, uint16_t over, uint32_t cover)        /* `over` on `under`, cover 0 .. 256 */
{
    int32_t r = under >> 11, g = under >> 5 & 63, b = under & 31;
    r += ((over >> 11) - r) * (int32_t)cover / 256;
    g += ((over >> 5 & 63) - g) * (int32_t)cover / 256;
    b += ((over & 31) - b) * (int32_t)cover / 256;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static uint16_t view_glow(uint16_t under, uint16_t light, uint32_t much)       /* light added, much 0 .. 256 */
{
    uint32_t r = (under >> 11) + (light >> 11) * much / 256u, g = (under >> 5 & 63) + (light >> 5 & 63) * much / 256u;
    uint32_t b = (under & 31) + (light & 31) * much / 256u;
    return (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b));
}
/* the four knobs' own colours, by the knob's place on the row (RGB888): violet, turquoise, yellow, pink. They are not palette roles */
static const uint8_t view_knob_face[4][3] = { { 0x8A, 0x66, 0xE0 }, { 0x39, 0xC5, 0xC7 }, { 0xEB, 0xCD, 0x31 }, { 0xE8, 0x1B, 0x86 } };
static uint16_t view_knob_colour(uint32_t knob, int32_t much)  /* knob's colour, each channel * much / 255; much 0 .. 255 */
{
    uint32_t r = view_knob_face[knob][0] * (uint32_t)much / 255u, g = view_knob_face[knob][1] * (uint32_t)much / 255u, b = view_knob_face[knob][2] * (uint32_t)much / 255u;
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}

/* the ring: its contour, the lit arc from `from` to `to` in `ink`, and the lit dot at `dot` */
static void view_ring(view_dial_block_t block, uint32_t knob, uint32_t from, uint32_t to, uint32_t dot, uint16_t ink)
{
    int32_t dot_x = 0, dot_y = 0, i, j;
    uint32_t arc_from = view_dial_angle(from), arc_to = view_dial_angle(to);
    if (dot != VIEW_NO_DOT) {
        uint32_t angle = view_dial_angle(dot);
        dot_x = -view_sin(angle) * VIEW_RING_R / 4096;
        dot_y = view_sin(angle + VIEW_TURN / 4u) * VIEW_RING_R / 4096;
    }
    for (j = 0; j < VIEW_DIAL_ROWS; j++)
        for (i = 0; i < (int32_t)VIEW_DIAL_SIZE; i++) {
            int32_t x = (i - VIEW_DIAL_HALF) * 16, y = (j - VIEW_DIAL_HALF) * 16, r = (int32_t)view_root((uint32_t)(x * x + y * y));
            int32_t off = r > VIEW_RING_R ? r - VIEW_RING_R : VIEW_RING_R - r;
            uint32_t angle = view_angle(x, y);
            uint16_t *pixel = &block[j * (int32_t)VIEW_DIAL_SIZE + i];
            if (angle >= VIEW_TURN / 8u && angle <= VIEW_TURN * 7u / 8u) {
                int32_t to_end = (int32_t)(angle - VIEW_TURN / 8u < VIEW_TURN * 7u / 8u - angle ? angle - VIEW_TURN / 8u : VIEW_TURN * 7u / 8u - angle);
                uint32_t contour = view_cover(VIEW_RING_LINE - off), end = view_cover(to_end * r * 201 / 131072);   /* 2 pi / 4096 */
                *pixel = view_mix(*pixel, view_knob_colour(knob, 210), contour < end ? contour : end);
                if (from <= to && angle + 1u >= arc_from && angle <= arc_to + 1u) {
                    int32_t in = (int32_t)(angle - arc_from < arc_to - angle ? angle - arc_from : arc_to - angle);
                    uint32_t arc = view_cover(VIEW_RING_ARC - off);
                    end = view_cover(in * r * 201 / 131072 + 8);
                    *pixel = view_mix(*pixel, ink, arc < end ? arc : end);
                }
            }
            if (dot != VIEW_NO_DOT) {
                int32_t far = (int32_t)view_root((uint32_t)((x - dot_x) * (x - dot_x) + (y - dot_y) * (y - dot_y)));
                if (far < VIEW_RING_DOT + VIEW_RING_GLOW) {
                    int32_t fade = VIEW_RING_DOT + VIEW_RING_GLOW - far;   /* the glow: brighter to the dot */
                    *pixel = view_glow(*pixel, ink, (uint32_t)(fade * fade * 400 / ((VIEW_RING_DOT + VIEW_RING_GLOW) * (VIEW_RING_DOT + VIEW_RING_GLOW))));
                    *pixel = view_mix(*pixel, VIEW_WHITE, view_cover(VIEW_RING_DOT - far));
                }
            }
        }
}

/* the knob: round, lit from the top left, with a line to `at`; VIEW_NO_DOT: no line. `dim`: a knob that does nothing now, its face dark */
static void view_knob(view_dial_block_t block, uint32_t knob, uint32_t at, int dim)
{
    int32_t line_x = 0, line_y = 0, i, j;
    if (at != VIEW_NO_DOT) {
        uint32_t angle = view_dial_angle(at);
        line_x = -view_sin(angle);
        line_y = view_sin(angle + VIEW_TURN / 4u);
    }
    for (j = 0; j < VIEW_DIAL_ROWS; j++)
        for (i = 0; i < (int32_t)VIEW_DIAL_SIZE; i++) {
            int32_t x = (i - VIEW_DIAL_HALF) * 16, y = (j - VIEW_DIAL_HALF) * 16, r = (int32_t)view_root((uint32_t)(x * x + y * y));
            uint16_t *pixel = &block[j * (int32_t)VIEW_DIAL_SIZE + i];
            int32_t light, rim;
            if (r > VIEW_KNOB_R + 8)
                continue;
            /* the face: lighter to the top left, darker to its edge; the rim: a light edge at the top left */
            light = 58 + (-x - y) * 22 / (2 * VIEW_KNOB_R) - r * r * 18 / (VIEW_KNOB_R * VIEW_KNOB_R);
            rim = view_cover(r - (VIEW_KNOB_R - 20));
            light += (int32_t)rim * ((-x - y) * 40 / (2 * VIEW_KNOB_R)) / 256;
            light = light < 20 ? 0 : light > 80 ? 60 : light - 20;      /* 0 .. 60 */
            *pixel = view_mix(*pixel, view_knob_colour(knob, dim ? 40 + 30 * light / 60 : 120 + 135 * light / 60), view_cover(VIEW_KNOB_R - r));
            if (at != VIEW_NO_DOT) {
                int32_t along = (x * line_x + y * line_y) / 4096, far;
                along = along < VIEW_KNOB_LINE_FROM ? VIEW_KNOB_LINE_FROM : along > VIEW_KNOB_LINE_TO ? VIEW_KNOB_LINE_TO : along;
                far = (int32_t)view_root((uint32_t)((x - along * line_x / 4096) * (x - along * line_x / 4096)
                                                    + (y - along * line_y / 4096) * (y - along * line_y / 4096)));
                *pixel = view_mix(*pixel, VIEW_NIGHT, view_cover(VIEW_KNOB_LINE - far));
            }
        }
}

static void view_dial(uint32_t n, const view_dial_t *d)     /* the dial of the knob n (0 .. 3) on the row: its x, and its colour; in VIEW_DIM, a knob that does nothing now (view_play_dial) */
{
    static view_dial_block_t block;
    uint32_t k;
    for (k = 0; k < VIEW_DIAL_SIZE * VIEW_DIAL_ROWS; k++)
        block[k] = VIEW_NIGHT;
    view_knob(block, n, d->knob, d->ink == VIEW_DIM);
    view_ring(block, n, d->from, d->to, d->dot, d->ink);
    VIEW_BLIT(VIEW_DIAL_X(n) - VIEW_DIAL_HALF, VIEW_DIAL_Y - VIEW_DIAL_HALF, VIEW_DIAL_SIZE, (uint32_t)VIEW_DIAL_ROWS, block);
}
/* no dial at all in knob n's place (a designed voice's knob that its design does not have: Kevin, 2026-12-07, "if not done in craft, it's not showing"): the ground */
static void view_dial_blank(uint32_t n)
{
    FONT_RECT(VIEW_DIAL_X(n) - VIEW_DIAL_HALF, VIEW_DIAL_Y - VIEW_DIAL_HALF, VIEW_DIAL_SIZE, (uint32_t)VIEW_DIAL_ROWS, VIEW_NIGHT);   /* a rect: no block of its own in the RAM */
}
/* its name under it, as its short word (labels.h), in the tall font: white for the knob turned last, lilac for the others. A block of pixels too, sent at once.
 * A word wider than its place (a designed knob's name, as Kevin wrote it in Macro Craft) is cut to its first letters that fit */
static void view_dial_name_in(uint32_t n, const char *name, uint16_t ink)
{
    static uint16_t block[VIEW_DIAL_NAME_W * FONT_TALL_H];
    char word_fit[16];
    const char *word = label_of(name);
    uint32_t w, at, k, row, col;
    for (k = 0; k < sizeof word_fit - 1u && word[k]; k++)
        word_fit[k] = word[k];
    word_fit[k] = 0;
    while (k && font_tall_width(word_fit) > VIEW_DIAL_NAME_W)
        word_fit[--k] = 0;
    word = word_fit;
    w = font_tall_width(word);
    at = VIEW_DIAL_NAME_W / 2u - w / 2u;
    for (k = 0; k < VIEW_DIAL_NAME_W * FONT_TALL_H; k++)
        block[k] = VIEW_NIGHT;
    for (; *word; word++) {
        const font_tall_glyph_t *glyph = font_tall_glyph(*word);
        for (row = 0; row < FONT_TALL_H; row++)
            for (col = 0; col < glyph->w; col++)
                if (glyph->row[row] >> (15u - col) & 1u)
                    block[row * VIEW_DIAL_NAME_W + at + col] = ink;
        at += glyph->w;
    }
    VIEW_BLIT(VIEW_DIAL_X(n) - VIEW_DIAL_NAME_W / 2u, VIEW_DIAL_NAME_Y, VIEW_DIAL_NAME_W, FONT_TALL_H, block);
}
static void view_dial_name(uint32_t n, const char *name, int bright)
{
    view_dial_name_in(n, name, bright ? VIEW_WHITE : VIEW_LILAC);
}
/* a dial's position for a value in 1/256 of a step, 0 .. top * 256 */
static uint8_t view_dial_at(int32_t value_q8, uint32_t top)
{
    int32_t full = (int32_t)top * 256;
    value_q8 = value_q8 < 0 ? 0 : value_q8 > full ? full : value_q8;
    return (uint8_t)(((uint32_t)value_q8 * VIEW_DIAL_STEPS + (uint32_t)full / 2u) / (uint32_t)full);
}
/* what LFOs add to a value, in 1/256 of its step: the least and the most they can, and what they add now; `any`: one
 * of them has an amount on it */
typedef struct { int32_t low, high, now; int any; } view_moved_t;
/* a value set by its knob (q8, of `top`): the knob's line there. With LFOs on it (`moved`; 0: none): an arc in `ink`
 * over the range they move it, and the dot where they have it now */
static view_dial_t view_dial_of(int32_t value_q8, const view_moved_t *moved, uint32_t top, uint16_t ink)
{
    view_dial_t d = { view_dial_at(value_q8, top), 1, 0, VIEW_NO_DOT, ink };
    if (moved && moved->any) {
        d.from = view_dial_at(value_q8 + moved->low, top);
        d.to = view_dial_at(value_q8 + moved->high, top);
        d.dot = view_dial_at(value_q8 + moved->now, top);
    }
    return d;
}

/* ---- the bank (V0.33) ----
 * Its page. The top line: the shown LFO's number, the three sets of values the knobs hold (WAVE, STEPS, LOOP) with a
 * line under the one in hand, FREE or SYNC and the clock's tempo at the right, with a square that is lit in the
 * first quarter of each beat. Its wave: the step before, this step and the next ones to the right end, drawn with the
 * engine's own functions from what the engine gave of the LFO, so as it plays them (a step that plays or not by its
 * pattern, its chance and its loop, the random heights and the one a random shape holds, its loop starting again, the
 * slew, the range, LEVEL and OFFSET), a dim line between two steps; the yellow mark where the LFO is now stays a step in
 * from the left and the wave goes left under it; a synced LFO slower than a beat has a tick for each beat. Then the name and the value turned last, large, with the shape's name at the right when there is
 * room; a dial for each value the knobs hold now, with the range the cables move it over and its value now, and under it
 * twelve marks: the LFOs with an amount on that value. The bottom row, with the WAVE set: the twelve LFOs, each one's
 * bar follows its output, the shown one has the yellow frame, a brighter number when a voice has an amount of it, a
 * short line under a synced one. With STEPS: the pattern, a cell for each step (white a trig, lilac a random trig, a
 * dot a pad, a dim frame an empty cell), the yellow frame on the cell it is on. With LOOP: the loop as a bar with a
 * mark for each beat (a free LFO: each cycle) and the yellow place where it is; under it the loops it plays (white)
 * and rests (framed), the yellow frame on the one it is in.
 * The LFO key held there: the top line is the path from the source LFO (turquoise) to the shown one (yellow), the dials
 * have in turquoise the range the source alone moves each value over, its marks turquoise, and the bottom row the twelve LFOs with the
 * source in the turquoise frame. */
#define VIEW_BANK_POINTS 56             /* a step of a slow LFO's picture: four fill the canvas. A faster LFO's steps are
                                         * narrower (view_bank_points): more of them, so the wave does not go by too fast to see */
#define VIEW_BANK_NOW 56u               /* the yellow mark, in the canvas: no more than a step before it, as the engine's
                                         * picture gives no more (view_bank_before) */
#define VIEW_BANK_STEPS 34              /* the most steps drawn, with the narrowest: 9 before the one it is in, it, 24 after */
#define VIEW_BANK_Y 26u                 /* the picture: 64 high */
#define VIEW_BANK_MID 32                /* its middle, in the canvas */
#define VIEW_BANK_REACH 27              /* a full output, up or down from the middle */
#define VIEW_BANK_VALUE_Y 92u           /* down to 105: the dials start at 107 */
#define VIEW_BANK_ROW_Y 176u            /* the row of the twelve LFOs: the play page has it in the band over the voices' boxes */
#define VIEW_ROW_H 21u                  /* a pixel less than that band: its frame does not touch the voices' boxes */
#define VIEW_ROW_BAR 3                  /* a bar's most, up or down from its middle: it stays clear of the number */
#define VIEW_ROW_STEP 19u
#define VIEW_BANK_ROW_X 7u              /* the pattern's and the loop's rows, in the canvas: their frames go a pixel left of 8 */
#define VIEW_BANK_ROW_W 226
#define VIEW_BANK_ROW_H 30
#define VIEW_BANK_CELLS 24u             /* the most cells a pattern has: 16 steps and 8 pads */
enum { VIEW_FRAME_NONE, VIEW_FRAME_YELLOW, VIEW_FRAME_TURQUOISE };
static const char *const view_bank_shape_name[DRONE_BANK_NSHAPE] = {
    "GATE", "RATCHET 2", "RATCHET 4", "SOFT GATE", "TRIANGLE", "TRAPEZOID", "SINE", "HUMP", "EXP", "SOFT EXP", "LOG", "SOFT LOG",
    "RANDOM", "SOFT RANDOM",
};
static const char *const view_bank_param_name[DRONE_BANK_NPARAM] = {
    [DRONE_BANK_RATE] = "RATE", [DRONE_BANK_RATIO] = "RATE", [DRONE_BANK_SHAPE] = "SHAPE", [DRONE_BANK_WIDTH] = "WIDTH",
    [DRONE_BANK_LEVEL] = "LEVEL", [DRONE_BANK_OFFSET] = "OFFSET", [DRONE_BANK_PHASE] = "PHASE", [DRONE_BANK_SLEW] = "SLEW",
    [DRONE_BANK_RANGE] = "RANGE", [DRONE_BANK_SYNC] = "SYNC", [DRONE_BANK_PROB] = "PROB", [DRONE_BANK_STEPS] = "STEPS",
    [DRONE_BANK_TRIGS] = "TRIGS", [DRONE_BANK_PAD] = "PAD", [DRONE_BANK_RAND] = "RAND", [DRONE_BANK_SHIFT] = "SHIFT",
    [DRONE_BANK_LOOP] = "LOOP", [DRONE_BANK_NAP] = "NAP", [DRONE_BANK_WAKE] = "WAKE", [DRONE_BANK_LSHIFT] = "L SHIFT",
    [DRONE_BANK_TRIGGER] = "TRIGGER", [DRONE_BANK_THRESH] = "THRESH", [DRONE_BANK_SLOPE] = "SLOPE",
};

static uint32_t view_bank_lfo(const view_model_t *m)
{
    return m->bank_lfo < DRONE_BANK_LFOS ? m->bank_lfo : DRONE_BANK_LFOS - 1u;
}
static uint32_t view_bank_source(const view_model_t *m)
{
    return m->bank_source < DRONE_BANK_LFOS ? m->bank_source : DRONE_BANK_LFOS - 1u;
}
/* ---- a knob's cables (knob.h) as the screen shows them: its marks and its dial's range, as the rows of twelve amounts were (the twelve LFOs, and the VCA's twelve envelopes) ---- */
static uint32_t view_env_shown(const view_model_t *m);
static int view_held(const view_model_t *m)     /* the LFO key or the ENV key held: the knobs are cables */
{
    return m->lfo_held || m->env_held;
}
static uint32_t view_env_source(const view_model_t *m)
{
    return m->env_source < DRONE_ENVS ? m->env_source : DRONE_ENVS - 1u;
}
/* the source the held key's cables are of, as a cable's `from`: the LFO key's (first, as the panel takes it) or the ENV key's; 0: neither is held. `own`: the bank's page, the ENV page and the
 * SEL page, whose source SELECT chooses with the key held (bank_source, env_source); on the others the bank's LFO and the envelope shown (bank_lfo, env_shown) */
static uint32_t view_held_from(const view_model_t *m, int own)
{
    return m->lfo_held ? KNOB_FROM_LFO + (own ? view_bank_source(m) : view_bank_lfo(m))
         : m->env_held ? KNOB_FROM_ENV + (own ? view_env_source(m) : view_env_shown(m)) : 0u;
}
/* a knob's cables as two rows: each LFO's amount on it, each envelope's; 0 where it has no cable of it (`mod` 0: none) */
static void view_cable_rows(const knob_mod_t *mod, int8_t lfo_amount[DRONE_BANK_LFOS], int8_t env_amount[DRONE_ENVS])
{
    uint32_t k;
    for (k = 0; k < DRONE_BANK_LFOS; k++)
        lfo_amount[k] = 0;
    for (k = 0; k < DRONE_ENVS; k++)
        env_amount[k] = 0;
    for (k = 0; mod && k < KNOB_MODS; k++) {
        if (!knob_mod_on(&mod[k]))
            continue;
        if (mod[k].from < KNOB_FROM_ENV)
            lfo_amount[mod[k].from - KNOB_FROM_LFO] = mod[k].amount;
        else
            env_amount[mod[k].from - KNOB_FROM_ENV] = mod[k].amount;
    }
}
/* the source a value line with a key held is of: view_held_from's, or with neither key held the LFO's, as the line was before the ENV key took every knob */
static uint32_t view_line_from(const view_model_t *m, int own)
{
    return view_held_from(m, own) ? view_held_from(m, own) : KNOB_FROM_LFO + (own ? view_bank_source(m) : view_bank_lfo(m));
}
/* the value line with a key held: the knob's name and the source's amount on it, "TONE +38", or "TONE 3 MAX" when it has its three cables and none of the source (knob.h: a turn is refused) */
static void view_cable_text(char *to, const char *name, const knob_mod_t *mod, uint32_t from)
{
    static const knob_mod_t none[KNOB_MODS];
    mod = mod ? mod : none;
    if (knob_mod_full(mod, from))
        view_put(view_put(view_put(to, name), " "), KNOB_FULL_TEXT);
    else
        view_amount_text(to, name, knob_mod_amount(mod, from));
}
static uint32_t view_bank_set(const view_model_t *m)
{
    return m->bank_set < PANEL_BANK_NSET ? m->bank_set : PANEL_BANK_WAVE;
}
/* a bank LFO's value as the engine keeps it: the PHASE goes round, the others stop at their top, TRIGS and WAKE are
 * 1 or more. The engine's functions index tables with them */
static uint32_t view_bank_kept(uint32_t param, uint32_t value)
{
    if (param == DRONE_BANK_PHASE)
        return value & 127u;
    value = value > drone_bank_spec[param].top ? drone_bank_spec[param].top : value;
    return !value && (param == DRONE_BANK_TRIGS || param == DRONE_BANK_WAKE) ? 1u : value;
}
static uint32_t view_bank_own(const view_model_t *m, uint32_t param)   /* the shown LFO's own value, as its knob sets it */
{
    return view_bank_kept(param, m->bank_knob[param]);
}
static void view_bank_values(const view_model_t *m, uint8_t *value)    /* its values as the engine takes them */
{
    uint32_t p;
    for (p = 0; p < DRONE_BANK_NPARAM; p++)
        value[p] = (uint8_t)view_bank_kept(p, m->bank_value[p]);
}
static int view_bank_sync(const view_model_t *m)
{
    return view_bank_own(m, DRONE_BANK_SYNC) != 0;
}
static uint32_t view_tempo(const view_model_t *m)
{
    return m->tempo < DRONE_TEMPO_LOW ? DRONE_TEMPO_LOW : m->tempo > DRONE_TEMPO_HIGH ? DRONE_TEMPO_HIGH : m->tempo;
}

/* the bank in the model: LFO `lfo`'s own values (`c`, the controls) and what the engine gave of it (`engine`, its
 * picture of the bank: its values with the cables, where it is), each LFO's output and SYNC, the tempo, and the
 * cables onto the values the knobs of `set` hold: from which LFOs; each LFO's amount onto the tempo, and the global key */
static void view_bank_take(view_model_t *m, const volatile drone_controls_t *c, const drone_bank_view_t *engine, uint32_t lfo, uint32_t source,
                           uint32_t set)
{
    uint32_t p, l, n;
    lfo %= DRONE_BANK_LFOS;
    source %= DRONE_BANK_LFOS;
    m->bank_lfo = (uint8_t)lfo;
    m->bank_source = (uint8_t)source;
    m->bank_set = (uint8_t)set;
    m->tempo = c->tempo;
    m->key_root = c->key.root;
    m->key_scale = c->key.scale;
    m->key_mode = c->key.mode;
    m->bank_synced = 0;
    for (l = 0; l < DRONE_BANK_LFOS; l++) {
        uint8_t value[DRONE_BANK_NPARAM];
        for (p = 0; p < DRONE_BANK_NPARAM; p++)
            value[p] = (uint8_t)view_bank_kept(p, c->bank[l][p]);
        m->bank_out[l] = engine->out[l];
        m->bank_low[l] = (int16_t)drone_bank_out(value[DRONE_BANK_RANGE] ? 0 : -32767, value);
        m->bank_high[l] = (int16_t)drone_bank_out(32767, value);
        m->bank_synced |= (uint16_t)((c->bank[l][DRONE_BANK_SYNC] != 0) << l);
        m->lfo_trigger[l] = (uint8_t)view_bank_kept(DRONE_BANK_TRIGGER, engine->value[l][DRONE_BANK_TRIGGER]);
    }
    for (p = 0; p < DRONE_BANK_NPARAM; p++) {
        m->bank_knob[p] = c->bank[lfo][p];
        m->bank_value[p] = engine->value[lfo][p];
        m->bank_source_knob[p] = c->bank[source][p];
    }
    for (n = 0; n < 4u * KNOB_MODS; n++)
        m->bank_cables[n / KNOB_MODS][n % KNOB_MODS] = panel_bank_cable(set, n / KNOB_MODS) < DRONE_BANK_NCABLED
                                                       ? (knob_mod_t){ c->bank_mod[lfo][panel_bank_cable(set, n / KNOB_MODS)][n % KNOB_MODS].from,
                                                                       c->bank_mod[lfo][panel_bank_cable(set, n / KNOB_MODS)][n % KNOB_MODS].amount } : (knob_mod_t){ 0, 0 };
    for (n = 0; n < KNOB_MODS; n++)
        m->tempo_mod[n] = (knob_mod_t){ c->tempo_mod[n].from, c->tempo_mod[n].amount };
    m->bank_held = engine->held[lfo];
    m->bank_phase = engine->phase[lfo];
    m->bank_step = engine->step[lfo];
    m->bank_loop = engine->loop[lfo];
    m->bank_loop_at = engine->loop_at[lfo];
}

/* a free LFO's cycle at that RATE, in frames (44118 a second): from the engine's step a frame */
static uint32_t view_bank_cycle_frames(uint32_t rate)
{
    uint32_t step = drone_step_q8((int32_t)(rate > 127u ? 127u : rate) * 256) >> 9;
    return 0xFFFFFFFFu / (step ? step : 1u);
}
/* "6.2 S" a cycle from a second; below it, "24.4 HZ": cycles a second. One decimal */
static void view_bank_rate_text(char *to, uint32_t rate)
{
    uint32_t frames = view_bank_cycle_frames(rate), tenths = (frames * 10u + 22059u) / 44118u;
    int seconds = tenths >= 10u;
    if (!seconds)
        tenths = (441180u + frames / 2u) / frames;
    to = view_put_number(to, tenths / 10u);
    *to++ = '.';
    view_put(view_put_number(to, tenths % 10u), seconds ? " S" : " HZ");
}
/* a synced LFO's: "32 BEATS" .. "1 BEAT" a cycle, "X2" .. "X16" cycles a beat, "2 IN 3 BEATS": 2 cycles in 3 beats */
static void view_bank_ratio_text(char *to, uint32_t ratio)
{
    uint32_t per, times;
    ratio = ratio < DRONE_BANK_RATIOS ? ratio : DRONE_BANK_RATIOS - 1u;
    per = drone_bank_beats[ratio];
    times = drone_bank_times[ratio];
    if (per == 1u && times > 1u) {
        view_put_number(view_put(to, "X"), times);
        return;
    }
    if (times > 1u)
        to = view_put(view_put_number(to, times), " IN ");
    view_put(view_put_number(to, per), per > 1u ? " BEATS" : " BEAT");
}
static char *view_bank_counted(char *to, uint32_t count, const char *unit)     /* "1 LOOP", "4 LOOPS" */
{
    to = view_put(view_put(view_put_number(to, count), " "), unit);
    return count > 1u ? view_put(to, "S") : to;
}
/* a TRIGGER's source as the screen names it: "OFF", "LFO 3", "SEQ 4", "KICK" */
static void view_trigger_text(char *to, uint32_t source)
{
    if (source >= DRONE_TRIG_KICK)
        view_put(to, "KICK");
    else if (source >= DRONE_TRIG_SEQ)
        view_put_number(view_put(to, "SEQ "), source - DRONE_TRIG_SEQ + 1u);
    else if (source >= DRONE_TRIG_LFO)
        view_put_number(view_put(to, "LFO "), source - DRONE_TRIG_LFO + 1u);
    else
        view_put(to, "OFF");
}
/* a THRESH (0 .. 200) as the screen says it: "+40%", "0%", "-100%" */
static void view_thresh_text(char *to, uint32_t value)
{
    value = value > 200u ? 200u : value;
    if (value != DRONE_THRESH_ZERO)
        *to++ = value < DRONE_THRESH_ZERO ? '-' : '+';
    view_put(view_put_number(to, value < DRONE_THRESH_ZERO ? DRONE_THRESH_ZERO - value : value - DRONE_THRESH_ZERO), "%");
}
static void view_bank_trigger_text(char *to, uint32_t param, uint32_t value)    /* its TRIGGER "SEQ 4", THRESH "+40%", SLOPE "RISE" or "FALL" */
{
    if (param == DRONE_BANK_TRIGGER)
        view_trigger_text(to, value);
    else if (param == DRONE_BANK_THRESH)
        view_thresh_text(to, value);
    else
        view_put(to, value == DRONE_SLOPE_FALL ? "FALL" : "RISE");
}
/* a value of the shown LFO as the value line says it: "50%", "+20%", "OFF", "4 BEATS" */
static void view_bank_param_text(char *to, const view_model_t *m, uint32_t param)
{
    uint32_t value = view_bank_own(m, param);
    switch (param) {
    case DRONE_BANK_RATE:
    case DRONE_BANK_RATIO:                      /* the same knob: what it is now */
        if (view_bank_sync(m))
            view_bank_ratio_text(to, view_bank_own(m, DRONE_BANK_RATIO));
        else
            view_bank_rate_text(to, view_bank_own(m, DRONE_BANK_RATE));
        break;
    case DRONE_BANK_SHAPE:
        view_put(to, view_bank_shape_name[value]);
        break;
    case DRONE_BANK_WIDTH:
    case DRONE_BANK_LEVEL:
    case DRONE_BANK_PROB:
        view_put(view_put_number(to, value), "%");
        break;
    case DRONE_BANK_OFFSET:                     /* 0 .. 200: -100 % .. +100 % */
        if (value != DRONE_BANK_OFFSET_ZERO)
            *to++ = value < DRONE_BANK_OFFSET_ZERO ? '-' : '+';
        view_put(view_put_number(to, value < DRONE_BANK_OFFSET_ZERO ? DRONE_BANK_OFFSET_ZERO - value : value - DRONE_BANK_OFFSET_ZERO), "%");
        break;
    case DRONE_BANK_SLEW:                       /* a full swing takes SLEW / 127 of a cycle (drone_bank_slew_limit) */
        view_percent_text(to, value, 127u);
        break;
    case DRONE_BANK_PHASE:                      /* in degrees: PHASE / 128 of a cycle */
        view_put_number(to, value * 45u / 16u);
        break;
    case DRONE_BANK_RANGE:
        view_put(to, value ? "UP" : "BOTH");
        break;
    case DRONE_BANK_SYNC:
        view_put(to, value ? "ON" : "OFF");
        break;
    case DRONE_BANK_STEPS:
    case DRONE_BANK_NAP:
    case DRONE_BANK_LOOP:                       /* 0: none */
        if (!value)
            view_put(to, "OFF");
        else if (param == DRONE_BANK_STEPS)
            view_put_number(to, value);
        else
            view_bank_counted(to, value, param == DRONE_BANK_NAP ? "LOOP" : view_bank_sync(m) ? "BEAT" : "CYCLE");
        break;
    case DRONE_BANK_WAKE:
        view_bank_counted(to, value, "LOOP");
        break;
    case DRONE_BANK_TRIGGER:
    case DRONE_BANK_THRESH:
    case DRONE_BANK_SLOPE:
        view_bank_trigger_text(to, param, value);
        break;
    default:
        view_put_number(to, value);
        break;
    }
}
/* the LFO key or the ENV key held: the name of the value the knob turned last holds, and the source's amount on it, "WIDTH +40" (or "WIDTH 3 MAX", view_cable_text) */
static void view_bank_amount_text(char *to, const view_model_t *m)
{
    panel_bank_holds_t holds = panel_bank_holds(view_bank_set(m), m->amount_touched, 1, 0);
    *to = 0;
    if (holds.kind == PANEL_HOLDS_AMOUNT)
        view_cable_text(to, view_bank_param_name[drone_bank_cabled_param[holds.which]], m->bank_cables[(m->amount_touched - PANEL_ENC_VALUES) & 3u], view_line_from(m, 1));
}
/* the value line: the name and the value of what was turned last; the LFO key or the ENV key held, the amount turned last */
static void view_bank_value_text(char *to, const view_model_t *m)
{
    *to = 0;
    if (m->lfo_held || m->env_held)
        view_bank_amount_text(to, m);
    else if (m->touched < DRONE_BANK_NPARAM)
        view_bank_param_text(view_put(view_put(to, view_bank_param_name[m->touched]), " "), m, m->touched);
}
/* the shape's name at the right of the value line, when there is room: not the SHAPE's line, not the amounts'; 0: none */
static const char *view_bank_value_right(const view_model_t *m, const char *text)
{
    const char *shape = view_bank_shape_name[view_bank_own(m, DRONE_BANK_SHAPE)];
    return m->lfo_held || m->env_held || m->touched == DRONE_BANK_SHAPE || font_text_width(text, 2) + 12u + font_text_width(shape, 2) > 224u ? 0 : shape;
}

/* the top line: the LFO's number, FREE or SYNC, the tempo; then the beat's square, at the left of the tempo. The
 * layer in hand is not here: view_layers */
static void view_bank_top(const view_model_t *m)
{
    char text[12];
    int sync = view_bank_sync(m);
    view_put_number(view_put(text, "LFO "), view_bank_lfo(m) + 1u);
    font_draw_text(8, 6, 2, text, VIEW_YELLOW);
    font_draw_text(232u - font_text_width(sync ? "SYNC" : "FREE", 1), 5, 1, sync ? "SYNC" : "FREE", sync ? VIEW_WHITE : VIEW_LILAC);
    view_put(view_put_number(text, view_tempo(m)), " BPM");
    font_draw_text(232u - font_text_width(text, 1), 14, 1, text, VIEW_LILAC);
}
/* the name of a held key's source, "LFO 2" or "ENV 2" (view_held_from) */
static void view_held_name(char *to, uint32_t from)
{
    view_put_number(view_put(to, from >= KNOB_FROM_ENV ? "ENV " : "LFO "), from >= KNOB_FROM_ENV ? from - KNOB_FROM_ENV + 1u : from - KNOB_FROM_LFO + 1u);
}
/* the LFO key or the ENV key held: the path from the source to the shown LFO, "LFO 2 > LFO 5", "ENV 2 > LFO 5" */
static void view_bank_path(const view_model_t *m)
{
    char from[8], to[8];
    uint32_t x;
    view_held_name(from, view_held_from(m, 1));
    view_put_number(view_put(to, "LFO "), view_bank_lfo(m) + 1u);
    x = 8u + font_text_width(from, 2) + 14u;    /* a space, and 2 */
    font_draw_text(8, 6, 2, from, VIEW_TURQUOISE);
    font_draw_text(x, 6, 2, ">", VIEW_LILAC);
    font_draw_text(x + 24u, 6, 2, to, VIEW_YELLOW);
}
static int view_bank_beat_lit(const view_model_t *m)
{
    return m->clock_phase < 0x40000000u;
}
static void view_bank_beat(const view_model_t *m)
{
    char text[12];
    view_put(view_put_number(text, view_tempo(m)), " BPM");
    FONT_RECT(232u - font_text_width(text, 1) - 10u, 15, 5, 5, view_bank_beat_lit(m) ? VIEW_WHITE : VIEW_NIGHT);
}
static int view_bank_top_new(const view_model_t *m, const view_model_t *shown)
{
    return view_bank_lfo(m) != view_bank_lfo(shown) || view_tempo(m) != view_tempo(shown) || view_bank_sync(m) != view_bank_sync(shown)
        || view_held_from(m, 1) != view_held_from(shown, 1);
}

/* ---- the picture: the engine's functions, step by step ---- */
typedef struct { uint32_t step, loop; int32_t held; } view_bank_at_t;  /* a step, its loop, the height it holds if it does not play */
/* the step before: in a loop, at its first step, the last one of the loop before. Only the slew comes from it, so the
 * very first step is its own. Its `held` is this one's: a new height is held only after a step that
 * plays, and then that step draws its own shape, not what it holds */
static view_bank_at_t view_bank_before(const uint8_t *value, view_bank_at_t at)
{
    uint32_t steps = drone_bank_loop_steps(value);
    if (at.step) {
        at.step--;
    } else if (steps && at.loop) {
        at.step = steps - 1u;
        at.loop--;
    }
    return at;
}
static view_bank_at_t view_bank_after(uint32_t lfo, const uint8_t *value, view_bank_at_t at)   /* the step after: a loop starts again */
{
    view_bank_at_t next = at;
    drone_bank_step_after(value, &next.step, &next.loop);
    next.held = drone_bank_held_after(lfo, value, at.step, at.loop, at.held);
    return next;
}
static int32_t view_bank_y(int32_t out)        /* in the canvas */
{
    return VIEW_BANK_MID - drone_limited(out, 32767) * VIEW_BANK_REACH / 32767;
}
/* how wide a step of the shown LFO's picture is: 56 pixels while a step takes half a second or more, then a half of
 * that each time the LFO is twice as fast, down to 7: the wave goes left at 112 pixels a second at most, until a step
 * is shorter than 1/8 s. A synced LFO's step from the tempo and its ratio, a free one's from its RATE */
static uint32_t view_lfo_step_frames(const uint8_t *value, uint32_t tempo)     /* a step in frames, from an LFO's values (view_bank_kept) */
{
    uint32_t ratio = value[DRONE_BANK_RATIO] < DRONE_BANK_RATIOS ? value[DRONE_BANK_RATIO] : DRONE_BANK_RATIOS - 1u;
    return value[DRONE_BANK_SYNC] ? 44118u * 60u / tempo * drone_bank_beats[ratio] / drone_bank_times[ratio] : view_bank_cycle_frames(value[DRONE_BANK_RATE]);
}
static int32_t view_step_points(const uint8_t *value, uint32_t tempo)  /* from an LFO's values (view_bank_kept) */
{
    uint32_t frames = view_lfo_step_frames(value, tempo);
    int32_t points = VIEW_BANK_POINTS;
    for (; points > 7 && frames < 22000u; frames *= 2u)     /* half a second, less what the divisions above lose */
        points /= 2;
    return points;
}
static int32_t view_bank_points(const view_model_t *m)
{
    uint8_t value[DRONE_BANK_NPARAM];
    view_bank_values(m, value);
    return view_step_points(value, view_tempo(m));
}
/* the steps of the picture before the one the LFO is in: enough to fill it from its left edge to the yellow mark */
static int32_t view_bank_steps_before(int32_t points)
{
    return ((int32_t)VIEW_BANK_NOW + points - 1) / points + 1;
}
typedef struct { uint8_t x, y; } view_bank_mark_t;     /* where the LFO is now: its column in its step, and its output */
static view_bank_mark_t view_bank_mark(const view_model_t *m)
{
    view_bank_mark_t mark = { (uint8_t)(((m->bank_phase >> 16) * (uint32_t)view_bank_points(m)) >> 16), (uint8_t)view_bank_y(m->bank_out[view_bank_lfo(m)]) };
    return mark;
}
static int view_bank_wave_new(const view_model_t *m, const view_model_t *shown)     /* what the wave is drawn from has changed */
{
    return view_bank_lfo(m) != view_bank_lfo(shown) || !view_same(m->bank_value, shown->bank_value, sizeof m->bank_value)
        || view_bank_points(m) != view_bank_points(shown)
        || m->bank_step != shown->bank_step || m->bank_loop != shown->bank_loop || m->bank_held != shown->bank_held;
}

/* a column of the picture: the wave's height in the canvas, and the step's line or the beat's tick there */
typedef struct { int8_t y; uint8_t lines; } view_bank_col_t;
#define VIEW_BANK_LINE 1u
#define VIEW_BANK_TICK 2u
#define VIEW_BANK_COLS (4 * VIEW_BANK_POINTS + 1)       /* the canvas's columns and one at its left: the wave's line comes from it */
static view_bank_col_t view_bank_drawn[VIEW_BANK_COLS];  /* the picture on the screen: [0] is the column at its left */

/* the picture as the engine plays it, from what it gave now. `start`: the column where the step two before the one it
 * is in starts (so that one starts at `start` and two steps) */
static void view_bank_ahead(const view_model_t *m, int32_t start, view_bank_col_t *col)
{
    uint32_t lfo = view_bank_lfo(m);
    uint8_t value[DRONE_BANK_NPARAM];
    view_bank_at_t at[VIEW_BANK_STEPS];
    int32_t points = view_bank_points(m), before = view_bank_steps_before(points);
    int32_t steps = before + 1 + (4 * VIEW_BANK_POINTS - (int32_t)VIEW_BANK_NOW + points - 1) / points;
    int32_t i, k, x, height, most;
    view_bank_values(m, value);
    steps = steps > VIEW_BANK_STEPS ? VIEW_BANK_STEPS : steps;
    start -= (before - 2) * points;             /* the first step drawn */
    most = drone_bank_slew_limit(0xFFFFFFFFu / (uint32_t)points, value[DRONE_BANK_SLEW]);
    at[before] = (view_bank_at_t){ m->bank_step, m->bank_loop, m->bank_held };
    for (k = before - 1; k >= 0; k--)
        at[k] = view_bank_before(value, at[k + 1]);
    for (k = before + 1; k < steps; k++)
        at[k] = view_bank_after(lfo, value, at[k - 1]);
    for (x = 0; x < VIEW_BANK_COLS; x++)
        col[x] = (view_bank_col_t){ 0, 0 };
    for (k = 1; k < steps; k++)
        if ((x = start + k * points + 1) >= 0 && x < VIEW_BANK_COLS)
            col[x].lines |= VIEW_BANK_LINE;
    if (value[DRONE_BANK_SYNC] && drone_bank_beats[value[DRONE_BANK_RATIO]] > 1u) {   /* a tick for each beat; PHASE moves the step against them */
        int32_t per = drone_bank_beats[value[DRONE_BANK_RATIO]], times = drone_bank_times[value[DRONE_BANK_RATIO]];
        /* its `times` cycles start on a beat: from the first of them, before the step it is in, and from as many such
         * rounds earlier as go off the left */
        int32_t rounds = (before + times - 1) / times;
        int32_t offset = start + (int32_t)value[DRONE_BANK_PHASE] * points / 128
                       + (before - (int32_t)(at[before].step % (uint32_t)times) - rounds * times) * points;
        for (k = 0; k < (steps + rounds * times) * per; k++)
            if ((x = offset + k * points * times / per + 1) >= 0 && x < VIEW_BANK_COLS)
                col[x].lines |= VIEW_BANK_TICK;
    }
    /* from the start of the first step, off the left: the slew comes into the ones drawn from where it was */
    height = drone_bank_height(lfo, value, at[0].step, at[0].loop, 0, at[0].held);
    for (i = 0; i < steps * points && (x = start + i + 1) < VIEW_BANK_COLS; i++) {
        const view_bank_at_t *in = &at[i / points];
        uint32_t phase = (uint32_t)(i % points) * (0xFFFFFFFFu / (uint32_t)points);
        height += drone_limited(drone_bank_height(lfo, value, in->step, in->loop, phase, in->held) - height, most);
        if (x >= 0)
            col[x].y = (int8_t)view_bank_y(drone_bank_out(height, value));
    }
}
/* the columns the wave went left since it was drawn: by the steps from the one shown to this one. -1: not known (another
 * LFO, steps of another width, or more steps than the picture has gone by) */
static int32_t view_bank_moved(const view_model_t *m, const view_model_t *shown, view_bank_mark_t mark, view_bank_mark_t was)
{
    uint32_t lfo = view_bank_lfo(shown);
    uint8_t value[DRONE_BANK_NPARAM];
    view_bank_at_t at = { shown->bank_step, shown->bank_loop, shown->bank_held };
    int32_t k, by, points = view_bank_points(m);
    if (view_bank_lfo(m) != lfo || points != view_bank_points(shown))
        return -1;
    view_bank_values(shown, value);
    for (k = 0; k < VIEW_BANK_STEPS; k++) {
        if (at.step == m->bank_step && at.loop == m->bank_loop) {
            by = k * points + mark.x - was.x;
            return by < 0 ? 0 : by;             /* PHASE turned back: the past stays where it is */
        }
        at = view_bank_after(lfo, value, at);
    }
    return -1;
}

#define VIEW_SEQ_STEP 13                /* a step's pixels in the picture: 16 of them are 208 */
/* ---- the pictures of a TRIGGER (Kevin, 2026-12-18): what trigs, and what it does, in columns of a pixel ----
 * A picture of a trigger is VIEW_TRIG_COLS columns, time going right, a column `fpp` frames. A `mark` of a column says a trig falls in it (VIEW_MARK_TRIG) or the gate lets go
 * (VIEW_MARK_OFF). They come from the source's own values by the engine's own functions: a sequencer's hits from kickseq.h, an LFO's crossings of THRESH from drone_trig_cross (one column
 * at a time, the Schmitt trigger the engine has). The pictures stand still: the source from its start, as PLAY starts it, as the preview of the LFO key does */
#define VIEW_TRIG_COLS (4 * VIEW_BANK_POINTS)
enum { VIEW_MARK_TRIG = 1, VIEW_MARK_OFF = 2 };
static void view_mark_put(uint8_t *mark, int32_t x, uint8_t what)      /* a mark in a column, if it is in the picture */
{
    if (x >= 0 && x < (int32_t)VIEW_TRIG_COLS)
        mark[x] |= what;
}
/* an LFO's output (-32767 .. 32767) in each column, from a start at its PHASE (`value`: view_bank_values; `points`: the columns of a step, view_step_points), as the preview walks it */
static void view_lfo_wave(uint32_t lfo, const uint8_t *value, int32_t points, int16_t *out)
{
    int32_t on = (int32_t)value[DRONE_BANK_PHASE] * points / 128, i, height, most = drone_bank_slew_limit(0xFFFFFFFFu / (uint32_t)points, value[DRONE_BANK_SLEW]);
    view_bank_at_t at = { 0, 0, 0 };
    height = drone_bank_height(lfo, value, 0, 0, 0, 0);
    for (i = 0; i < on + (int32_t)VIEW_TRIG_COLS; i++) {
        if (i > 0 && i % points == 0)
            at = view_bank_after(lfo, value, at);
        height += drone_limited(drone_bank_height(lfo, value, at.step, at.loop, (uint32_t)(i % points) * (0xFFFFFFFFu / (uint32_t)points), at.held) - height, most);
        if (i >= on)
            out[i - on] = (int16_t)drone_bank_out(height, value);
    }
}
/* the frames a column of an LFO's picture is: its step over the columns a step has (view_step_points) */
static uint32_t view_lfo_fpp(const uint8_t *value, uint32_t tempo)
{
    uint32_t fpp = view_lfo_step_frames(value, tempo) / (uint32_t)view_step_points(value, tempo);
    return fpp ? fpp : 1u;
}
/* where an LFO's wave (`wave`, columns of `from_fpp` frames) trigs and lets go on THRESH `thresh` (0 .. 200) and SLOPE `slope` (DRONE_SLOPE_...), as marks in columns of `to_fpp` frames */
static void view_lfo_marks(const int16_t *wave, uint32_t thresh, uint32_t slope, uint32_t from_fpp, uint32_t to_fpp, uint8_t *mark)
{
    uint8_t crossed = 0;
    uint32_t x, at, kind;
    for (x = 0; x < VIEW_TRIG_COLS; x++) {
        kind = drone_trig_cross(x ? wave[x - 1u] : wave[0], wave[x], drone_trig_thresh(thresh), slope, &crossed, 1u, &at);
        if (kind != DRONE_CROSS_NONE)
            view_mark_put(mark, (int32_t)(x * from_fpp / to_fpp), kind == DRONE_CROSS_ON ? VIEW_MARK_TRIG : VIEW_MARK_OFF);
    }
}
/* a sequencer's step in frames, at the tempo and its LENGTH */
static uint32_t view_seq_step_frames(const uint8_t *value, uint32_t tempo)
{
    return 44118u * 60u / tempo / kickseq_per_beat[kickseq_value(value, KICKSEQ_LENGTH)];
}
/* where a sequencer's hits fall (seqlaw_loop: loop 0 at column `x0`, then loop 1, 2 ..., each from its own branch and, PER BAR, its own gate curve; before it, one loop in from the left,
 * the last of the chain's) and where each lets go (its gate, seqlaw_gate; none for GATE OFF: a trig only), a step `step_q8` columns (1/256 of one) wide; at most one loop a column. A time
 * or a gate in 1/65536 of a step, times step_q8: seqlaw_frames (no product past 32 bits) */
static void view_seq_marks(const uint8_t *value, uint32_t step_q8, int32_t x0, uint8_t *mark)
{
    static int32_t t[KICKSEQ_HITS_TOP];
    uint32_t steps = kickseq_steps(value), branches = seqlaw_branches(value), n = 0, k = 0, j, branch = branches;       /* `branch`: past the chain, so the first loop is made */
    int32_t loop_q8 = (int32_t)(steps * step_q8), start;
    for (start = x0 * 256 - loop_q8; start < (int32_t)VIEW_TRIG_COLS * 256; start += loop_q8, k++) {
        uint32_t loop = k ? k - 1u : branches - 1u;
        if (loop % branches != branch) {
            branch = loop % branches;
            n = seqlaw_loop(value, loop, t);
        }
        for (j = 0; j < n; j++) {
            int32_t at = start + (int32_t)seqlaw_frames((uint32_t)t[j], step_q8);
            uint32_t gate = seqlaw_gate(value, t[j], loop);
            view_mark_put(mark, at >= 0 ? at / 256 : -1, VIEW_MARK_TRIG);
            if (gate)
                view_mark_put(mark, (at + (int32_t)seqlaw_frames(gate, step_q8)) / 256, VIEW_MARK_OFF);
        }
    }
}
/* the ADSR as the engine runs it (drone_env_run), a column a step: `value` the envelope's values (kept), `mark` its trigs and where its gate lets go, `hold` its GATE is OPEN (a trig only
 * if 0: the RELEASE follows the ATTACK). The level in each column, 0 .. 32768 of the top. A stage is at least a column long */
typedef struct { int32_t level, from, to; uint32_t stage, t, cols, curve; } view_env_run_t;
static void view_env_begin(view_env_run_t *run, uint32_t stage, int32_t to, uint32_t frames, uint32_t fpp, uint32_t curve)
{
    run->stage = stage;
    run->from = run->level;
    run->to = to;
    run->t = 0;
    run->cols = frames / fpp ? frames / fpp : 1u;
    run->curve = curve;
}
static void view_env_step(view_env_run_t *run, const uint8_t *value, uint32_t fpp, int gate)
{
    int32_t sustain = (int32_t)(value[DRONE_ENV_SUSTAIN] > 100u ? 100u : value[DRONE_ENV_SUSTAIN]) * 32768 / 100;
    uint32_t share;
    if (run->stage != DRONE_ENV_IDLE && run->stage != DRONE_ENV_ATTACK_STAGE && run->stage != DRONE_ENV_RELEASE_STAGE && !gate)     /* the gate lets go: the RELEASE from where the level is */
        view_env_begin(run, DRONE_ENV_RELEASE_STAGE, 0, drone_env_frames[value[DRONE_ENV_RELEASE] & 127u], fpp, value[DRONE_ENV_RELEASE_CURVE]);
    if (run->stage == DRONE_ENV_IDLE)
        return;
    if (run->stage == DRONE_ENV_SUSTAIN_STAGE) {
        run->level = sustain;
        return;
    }
    run->t++;
    share = run->t >= run->cols ? 32768u : drone_env_curve_q15(run->curve, run->to > run->from, run->t * 65536u / run->cols);
    run->level = run->from + (run->to - run->from) * (int32_t)share / 32768;
    if (run->t < run->cols)
        return;
    if (run->stage == DRONE_ENV_ATTACK_STAGE && gate)
        view_env_begin(run, DRONE_ENV_DECAY_STAGE, sustain, drone_env_frames[value[DRONE_ENV_DECAY] & 127u], fpp, value[DRONE_ENV_DECAY_CURVE]);
    else if (run->stage == DRONE_ENV_ATTACK_STAGE)
        view_env_begin(run, DRONE_ENV_RELEASE_STAGE, 0, drone_env_frames[value[DRONE_ENV_RELEASE] & 127u], fpp, value[DRONE_ENV_RELEASE_CURVE]);
    else
        run->stage = run->stage == DRONE_ENV_DECAY_STAGE ? DRONE_ENV_SUSTAIN_STAGE : DRONE_ENV_IDLE;
}
static void view_env_levels(const uint8_t *value, const uint8_t *mark, uint32_t fpp, int hold, uint16_t *level)
{
    view_env_run_t run = { 0 };
    int gate = 0;
    uint32_t x;
    for (x = 0; x < VIEW_TRIG_COLS; x++) {
        if (mark[x] & VIEW_MARK_TRIG) {         /* from where the level is, in the ATTACK's time */
            view_env_begin(&run, DRONE_ENV_ATTACK_STAGE, 32768, drone_env_frames[value[DRONE_ENV_ATTACK] & 127u], fpp, value[DRONE_ENV_ATTACK_CURVE]);
            gate = hold;
        }
        if (mark[x] & VIEW_MARK_OFF)
            gate = 0;
        view_env_step(&run, value, fpp, gate);
        level[x] = (uint16_t)(run.level < 0 ? 0 : run.level);
    }
}
/* a line of columns, one pixel wide, joined to the column before it (`before`: its y, -1 for the first) */
static void view_canvas_join(int32_t x, int32_t y, int32_t *before, uint8_t ink)
{
    int32_t from = *before < 0 ? y : *before;
    view_canvas_rect(x, y < from ? y : from, 1, (y < from ? from - y : y - from) + 2, ink);
    *before = y;
}
static void view_canvas_level(const uint16_t *level, int32_t zero_y, int32_t peak_y, uint8_t ink)      /* a level line, 0 .. 32768 between two rows */
{
    int32_t x, before = -1;
    for (x = 0; x < (int32_t)VIEW_TRIG_COLS; x++)
        view_canvas_join(x, zero_y - (zero_y - peak_y) * (int32_t)level[x] / 32768, &before, ink);
}

/* a bank LFO with a TRIGGER: its wave, started again at its PHASE at each trig and going on at its rate (Kevin's D2), with a dim line and a white mark at each trig, and the yellow mark
 * where the picture stands (the mark and the wave's height as drawn: it stands still, it is not the output now). The source is a sequencer or the kick's (`trig_seq`: its loop from the
 * column VIEW_BANK_RESTART, repeated) or an LFO (`trig_lfo`: its wave from the start, where it goes past THRESH and SLOPE). A key is all it is drawn from, bytes only */
#define VIEW_BANK_RESTART 30            /* the column a sequencer's first loop starts at: a loop before it comes in from the left */
typedef struct {
    uint8_t value[DRONE_BANK_NPARAM], trig_lfo[DRONE_BANK_NPARAM], trig_seq[KICKSEQ_NVALUE];
    uint8_t lfo, tempo_lo, tempo_hi;
} view_bank_restart_t;
static uint32_t view_bank_trigger(const view_model_t *m)       /* the shown LFO's TRIGGER as the engine takes it */
{
    return view_bank_kept(DRONE_BANK_TRIGGER, m->bank_value[DRONE_BANK_TRIGGER]);
}
static void view_bank_restart_key(const view_model_t *m, view_bank_restart_t *key)
{
    uint32_t p, source = view_bank_trigger(m);
    *key = (view_bank_restart_t){ .lfo = 0 };
    view_bank_values(m, key->value);
    key->lfo = (uint8_t)view_bank_lfo(m);
    key->tempo_lo = (uint8_t)view_tempo(m), key->tempo_hi = (uint8_t)(view_tempo(m) >> 8);
    for (p = 0; p < DRONE_BANK_NPARAM && panel_trigger_is_lfo(source); p++)
        key->trig_lfo[p] = (uint8_t)view_bank_kept(p, m->trig_lfo[p]);
    for (p = 0; p < KICKSEQ_NVALUE && source >= DRONE_TRIG_SEQ; p++)
        key->trig_seq[p] = m->trig_seq[p];
}
static void view_bank_restart_draw(const view_bank_restart_t *key)
{
    uint8_t mark[VIEW_TRIG_COLS] = { 0 };
    int16_t wave[VIEW_TRIG_COLS], source_wave[VIEW_TRIG_COLS];
    uint32_t tempo = key->tempo_lo | (uint32_t)key->tempo_hi << 8, fpp = view_lfo_fpp(key->value, tempo), source = key->value[DRONE_BANK_TRIGGER], x, k;
    int32_t points = view_step_points(key->value, tempo), before = -1, last = -1, now_y = 0;
    if (panel_trigger_is_lfo(source)) {         /* the source LFO's wave, its crossings in this picture's columns */
        uint32_t source_fpp = view_lfo_fpp(key->trig_lfo, tempo);
        view_lfo_wave(source - DRONE_TRIG_LFO, key->trig_lfo, view_step_points(key->trig_lfo, tempo), source_wave);
        view_lfo_marks(source_wave, key->value[DRONE_BANK_THRESH], key->value[DRONE_BANK_SLOPE], source_fpp, fpp, mark);
    } else {
        uint32_t step_q8 = view_seq_step_frames(key->trig_seq, tempo) * 256u / fpp;
        view_seq_marks(key->trig_seq, step_q8 < 1u ? 1u : step_q8 > VIEW_TRIG_COLS * 256u ? VIEW_TRIG_COLS * 256u : step_q8, VIEW_BANK_RESTART, mark);
    }
    view_lfo_wave(key->lfo, key->value, points, wave);
    view_canvas_start(4 * VIEW_BANK_POINTS, 64, 0, VIEW_INK_NIGHT);
    for (x = 0; x < VIEW_TRIG_COLS; x += 8)
        view_canvas_rect((int32_t)x, VIEW_BANK_MID, 4, 1, VIEW_INK_DIM);
    for (x = 0; x < VIEW_TRIG_COLS; x++) {
        int32_t y;
        if (mark[x] & VIEW_MARK_TRIG) {
            last = (int32_t)x;
            view_canvas_rect((int32_t)x, 0, 1, 64, VIEW_INK_DIM);
            view_canvas_rect((int32_t)x - 1, 59, 3, 5, VIEW_INK_WHITE);
        }
        k = (uint32_t)((int32_t)x - (last < 0 ? 0 : last));         /* the columns since the last trig: the wave from its start (before the first, from the left edge) */
        y = view_bank_y(wave[k]);
        view_canvas_join((int32_t)x, y, &before, VIEW_INK_WHITE);
        if (x == VIEW_BANK_NOW)
            now_y = y;
    }
    view_canvas_rect(VIEW_BANK_NOW, 0, 1, 64, VIEW_INK_YELLOW);
    view_canvas_rect(VIEW_BANK_NOW - 2, now_y - 2, 5, 5, VIEW_INK_YELLOW);
    view_canvas_send(8, VIEW_BANK_Y);
}
/* drawn when it is new, or again when what it is drawn from has changed */
static void view_bank_restart(const view_model_t *m, int all)
{
    static view_bank_restart_t drawn;
    view_bank_restart_t now;
    view_bank_restart_key(m, &now);
    if (!all && view_same(&now, &drawn, sizeof now))
        return;
    drawn = now;
    view_bank_restart_draw(&now);
}

/* the picture: what is left of the mark stays as it was drawn and goes left with the wave; from the mark on, the
 * wave as the engine will play it. All of it is sent when it changed; only the output moved: the mark's columns */
static void view_bank_picture(const view_model_t *m, const view_model_t *shown, int all)
{
    view_bank_mark_t mark = view_bank_mark(m), was = view_bank_mark(shown);
    view_bank_col_t col[VIEW_BANK_COLS];
    int32_t x, by, start = (int32_t)VIEW_BANK_NOW - mark.x - 2 * view_bank_points(m);  /* the first column of the step two before the one it is in */
    int same;
    if (view_bank_trigger(m)) {                 /* a TRIGGER starts its cycle again: the picture of that, not of the wave as it comes */
        view_bank_restart(m, all || !view_bank_trigger(shown));
        return;
    }
    all = all || view_bank_trigger(shown);      /* the wave as it comes again, in full, after the picture of the restarts */
    if (!all && !view_bank_wave_new(m, shown) && mark.x == was.x && mark.y == was.y)
        return;
    view_bank_ahead(m, start, col);
    by = all ? -1 : view_bank_moved(m, shown, mark, was);
    for (x = 0; by >= 0 && x <= (int32_t)VIEW_BANK_NOW && x + by < VIEW_BANK_COLS; x++)
        col[x] = view_bank_drawn[x + by];
    same = !all && view_same(col, view_bank_drawn, sizeof col);
    if (same && mark.y == was.y)
        return;
    for (x = 0; x < VIEW_BANK_COLS; x++)
        view_bank_drawn[x] = col[x];
    view_canvas_start(4 * VIEW_BANK_POINTS, 64, 0, VIEW_INK_NIGHT);
    for (x = start % 8 - 8; x < 4 * VIEW_BANK_POINTS; x += 8)   /* the middle's dashes go with the wave */
        view_canvas_rect(x, VIEW_BANK_MID, 4, 1, VIEW_INK_DIM);
    for (x = 0; x < 4 * VIEW_BANK_POINTS; x++) {
        int32_t y = col[x + 1].y, before_y = col[x].y;
        if (col[x + 1].lines & VIEW_BANK_LINE)
            view_canvas_rect(x, 0, 1, 64, VIEW_INK_DIM);
        if (col[x + 1].lines & VIEW_BANK_TICK)
            view_canvas_rect(x, 61, 1, 3, VIEW_INK_LILAC);
        view_canvas_rect(x, y < before_y ? y : before_y, 1, (y < before_y ? before_y - y : y - before_y) + 2, VIEW_INK_WHITE);
    }
    view_canvas_rect(VIEW_BANK_NOW, 0, 1, 64, VIEW_INK_YELLOW);
    view_canvas_rect(VIEW_BANK_NOW - 2, mark.y - 2, 5, 5, VIEW_INK_YELLOW);
    if (same)
        view_canvas_send_part(8, VIEW_BANK_Y, VIEW_BANK_NOW - 2, 5);
    else
        view_canvas_send(8, VIEW_BANK_Y);
}

/* ---- the preview: the LFO key held and SELECT turned, the wave of the LFO it chose, at the top line's right for a second ----
 * As its own knobs set it (no cable moves it) and from its start, as PLAY starts it: so it stands still. Its steps are as wide as the
 * bank's picture's, in small: a fast LFO's are narrower. On the play page, the kick's and its sequencer's it takes the place of the wave's name; the paths
 * of the bank's page and the SEL page leave it less room */
#define VIEW_PREVIEW_Y 4u
#define VIEW_PREVIEW_H 18
#define VIEW_PREVIEW_REACH 7            /* a full output, up or down from its middle */
static int view_preview_voice(const view_model_t *m)   /* the chosen LFO is the shown one; on the two other pages it is the source */
{
    return m->page == PANEL_PLAY || m->page == PANEL_KICK || m->page == PANEL_SEQ;
}
static int view_preview_on(const view_model_t *m)
{
    return m->lfo_preview && m->lfo_held && (view_preview_voice(m) || m->page == PANEL_BANK || m->page == PANEL_SEL);
}
static uint32_t view_preview_lfo(const view_model_t *m)
{
    return view_preview_voice(m) ? view_bank_lfo(m) : view_bank_source(m);
}
static const uint8_t *view_preview_knob(const view_model_t *m)
{
    return view_preview_voice(m) ? m->bank_knob : m->bank_source_knob;
}
static int view_preview_new(const view_model_t *m, const view_model_t *shown)
{
    int on = view_preview_on(m);
    return on != view_preview_on(shown)
        || (on && (view_preview_lfo(m) != view_preview_lfo(shown) || view_tempo(m) != view_tempo(shown)
                   || !view_same(view_preview_knob(m), view_preview_knob(shown), DRONE_BANK_NPARAM)));
}
static void view_preview(const view_model_t *m)
{
    uint32_t lfo = view_preview_lfo(m), p;
    int32_t w = view_preview_voice(m) ? 96 : 40, points, on, i, height, most, before = 0;
    uint8_t value[DRONE_BANK_NPARAM];
    view_bank_at_t at = { 0, 0, 0 };
    for (p = 0; p < DRONE_BANK_NPARAM; p++)
        value[p] = (uint8_t)view_bank_kept(p, view_preview_knob(m)[p]);
    points = view_step_points(value, view_tempo(m)) * 5 / 7;    /* 40, 20, 10 or 5: a slow LFO's whole cycle in the least room */
    on = (int32_t)value[DRONE_BANK_PHASE] * points / 128;
    most = drone_bank_slew_limit(0xFFFFFFFFu / (uint32_t)points, value[DRONE_BANK_SLEW]);
    height = drone_bank_height(lfo, value, 0, 0, 0, 0);
    view_canvas_start(w, VIEW_PREVIEW_H, 0, VIEW_INK_NIGHT);
    for (i = 0; i < w; i += 8)
        view_canvas_rect(i, VIEW_PREVIEW_H / 2, 4, 1, VIEW_INK_DIM);
    for (i = -points; i < on + w; i++) {        /* from a step before its first, not drawn: the slew comes from there */
        int32_t y;
        if (i > 0 && i % points == 0)
            at = view_bank_after(lfo, value, at);
        height += drone_limited(drone_bank_height(lfo, value, at.step, at.loop, (uint32_t)((i + points) % points) * (0xFFFFFFFFu / (uint32_t)points), at.held) - height, most);
        y = VIEW_PREVIEW_H / 2 - 1 - drone_bank_out(height, value) * VIEW_PREVIEW_REACH / 32767;
        if (i >= on)
            view_canvas_rect(i - on, y < before ? y : before, 1, (y < before ? before - y : y - before) + 2, VIEW_INK_TURQUOISE);
        before = y;
    }
    view_canvas_send(232u - (uint32_t)w, VIEW_PREVIEW_Y);
}

static void view_bank_value_line(const view_model_t *m, const view_model_t *shown, int all)
{
    char text[24] = "", was[24] = "";
    const char *right;
    view_bank_value_text(text, m);
    view_bank_value_text(was, shown);
    right = view_bank_value_right(m, text);
    if (!all && view_same(text, was, sizeof text) && right == view_bank_value_right(shown, was))
        return;
    view_text(8, VIEW_BANK_VALUE_Y, 224, 2, text, VIEW_WHITE, 0);
    if (right)
        font_draw_text(232u - font_text_width(right, 2), VIEW_BANK_VALUE_Y, 2, right, VIEW_LILAC);
}

/* ---- the dials ---- */
/* under a dial, twelve marks: the LFOs with an amount (`amount`, one for each) on its value; `turquoise`: the one in turquoise,
 * or DRONE_BANK_LFOS: none. `amount` 0: the value takes no LFO, no marks */
#define VIEW_MARKS_Y 171u               /* their bottom: between the dials' names and the play page's value line */
/* a page's layers (a set, bit l for layer l: panel_layer_of_keys), at the left of the dials: a square for each, the first at the top as the layers' keys go from
 * the left, and the one in hand in yellow. No names: each layer has its square at its own place, and the
 * places of the layers a page has not are cleared (a voice that stops being a BOW leaves its fourth and fifth, and the howl's two keep theirs).
 * Seven squares fit there, 5 pixels each, 8 apart: a set with a layer past the seventh (a design's key 8 to 16) has its sixteen places at half the size, 3 pixels 4 apart, in the same column */
#define VIEW_LAYER_X 4u
#define VIEW_LAYER_Y 117u
#define VIEW_LAYER_BIG 7u               /* the layers the big squares have room for */
#define VIEW_LAYER_SMALL_Y 106u         /* the small squares' first: the sixteenth ends at 169, over the value line */
static void view_layers(uint32_t layers, uint32_t in_hand)
{
    uint32_t l, small = layers >> VIEW_LAYER_BIG != 0, size = small ? 3u : 5u, pitch = small ? 4u : 8u, top = small ? VIEW_LAYER_SMALL_Y : VIEW_LAYER_Y;
    FONT_RECT(VIEW_LAYER_X, VIEW_LAYER_SMALL_Y, 5, VIEW_LAYER_Y + 8u * (VIEW_LAYER_BIG - 1u) + 5u - VIEW_LAYER_SMALL_Y, VIEW_NIGHT);   /* either size's places */
    for (l = 0; l < (small ? PANEL_LAYER_KEYS : VIEW_LAYER_BIG); l++) {
        if (!(layers >> l & 1u))
            continue;
        FONT_RECT(VIEW_LAYER_X, top + pitch * l, size, size, l == in_hand ? VIEW_YELLOW : VIEW_LILAC);
        if (l != in_hand)
            FONT_RECT(VIEW_LAYER_X + 1u, top + pitch * l + 1u, size - 2u, size - 2u, VIEW_NIGHT);
    }
}

static void view_marks(uint32_t n, const int8_t *amount, uint32_t turquoise)
{
    uint32_t l, x = VIEW_DIAL_X(n) - 23u;
    FONT_RECT(x, VIEW_MARKS_Y - 5u, 4u * DRONE_BANK_LFOS - 1u, 5, VIEW_NIGHT);
    for (l = 0; amount && l < DRONE_BANK_LFOS; l++) {
        uint32_t high = amount[l] ? 5u : 2u;
        FONT_RECT(x + 4u * l, VIEW_MARKS_Y - high, 3, high, l == turquoise ? VIEW_TURQUOISE : amount[l] ? VIEW_LILAC : VIEW_FAINT);
    }
}
/* the twelve marks under a dial: the LFOs that a cable takes, the held key's in turquoise; the ENV key held, the envelopes' (`from`: view_held_from; `mod` 0: the knob takes none) */
static void view_cable_marks(uint32_t n, const knob_mod_t *mod, uint32_t from)
{
    int8_t lfo_amount[DRONE_BANK_LFOS], env_amount[DRONE_ENVS];
    int env = from >= KNOB_FROM_ENV;
    view_cable_rows(mod, lfo_amount, env_amount);
    view_marks(n, !mod ? 0 : env ? env_amount : lfo_amount, !from ? DRONE_BANK_LFOS : env ? from - KNOB_FROM_ENV : from - KNOB_FROM_LFO);
}
/* what the bank's LFOs add to a value through their amounts (`reach`: as knob.h's knob_cabled_q8's): the least and the
 * most, each LFO over what it gives (bank_low .. bank_high; an amount below 0 turns it over), and now. `only`: that
 * LFO alone, or DRONE_BANK_LFOS: all of them */
static view_moved_t view_moved(const view_model_t *m, const int8_t *amount, int32_t reach, uint32_t only)
{
    int32_t low[DRONE_BANK_LFOS], high[DRONE_BANK_LFOS], now[DRONE_BANK_LFOS];
    int8_t taken[DRONE_BANK_LFOS];
    view_moved_t moved = { 0, 0, 0, 0 };
    uint32_t l;
    for (l = 0; l < DRONE_BANK_LFOS; l++) {
        taken[l] = only == DRONE_BANK_LFOS || only == l ? amount[l] : 0;
        low[l] = taken[l] < 0 ? m->bank_high[l] : m->bank_low[l];
        high[l] = taken[l] < 0 ? m->bank_low[l] : m->bank_high[l];
        now[l] = m->bank_out[l];
        moved.any |= taken[l] != 0;
    }
    for (l = 0; l < DRONE_BANK_LFOS; l++) {     /* the law of every knob (knob.h's knob_cabled_q8), a row of twelve as before step 2 */
        int32_t amount = drone_limited(taken[l], DRONE_AMOUNT_TOP);
        moved.low += ((low[l] * amount / DRONE_AMOUNT_TOP) * reach) >> 7;
        moved.high += ((high[l] * amount / DRONE_AMOUNT_TOP) * reach) >> 7;
        moved.now += ((now[l] * amount / DRONE_AMOUNT_TOP) * reach) >> 7;
    }
    return moved;
}
/* the same of a knob's cables, the envelopes too (each from 0 to its top, its level now: env_level): all of them, or `only` that source (view_held_from; 0: all) */
static view_moved_t view_moved_cables(const view_model_t *m, const knob_mod_t *mod, int32_t reach, uint32_t only)
{
    int8_t lfo_amount[DRONE_BANK_LFOS], env_amount[DRONE_ENVS];
    view_moved_t moved;
    uint32_t e;
    view_cable_rows(mod, lfo_amount, env_amount);
    moved = view_moved(m, lfo_amount, reach, !only ? DRONE_BANK_LFOS : only < KNOB_FROM_ENV ? only - KNOB_FROM_LFO : DRONE_BANK_LFOS + 1u);
    for (e = 0; e < DRONE_ENVS; e++) {          /* an envelope gives 0 .. its top: its amount times that */
        int32_t amount = drone_limited(env_amount[e], DRONE_AMOUNT_TOP), most = amount * reach * 256 / DRONE_AMOUNT_TOP;
        if (!amount || (only && only != KNOB_FROM_ENV + e))
            continue;
        moved.low += most < 0 ? most : 0;
        moved.high += most > 0 ? most : 0;
        moved.now += most * (m->env_level[e] < 0 ? 0 : m->env_level[e]) / 32767;
        moved.any = 1;
    }
    return moved;
}
typedef struct { view_dial_t dial; uint8_t bright, param, dim, spare; } view_bank_dial_t;  /* what a dial shows: no gap between its bytes; `param` DRONE_BANK_NPARAM: an empty place */
static view_bank_dial_t view_bank_dial(const view_model_t *m, uint32_t n)
{
    int held = m->lfo_held || m->env_held;
    uint32_t cable = panel_bank_cable(view_bank_set(m), n);
    int cabled;
    view_bank_dial_t d = { { VIEW_NO_DOT, 1, 0, VIEW_NO_DOT, VIEW_YELLOW }, 0, DRONE_BANK_NPARAM, 0, 0 };
    view_moved_t moved;
    if (panel_bank_knob[view_bank_set(m)][n] >= DRONE_BANK_NPARAM)      /* the TRIG layer's fourth place holds nothing */
        return d;
    /* the value the knob holds; the LFO key or the ENV key held: the value the source's amount is on (a synced LFO: its RATE, not
     * its RATIO), and in turquoise the range the source alone moves it over */
    d.param = held && cable < DRONE_BANK_NCABLED ? (uint8_t)drone_bank_cabled_param[cable]
                                                 : panel_bank_holds(view_bank_set(m), PANEL_ENC_VALUES + n, 0, view_bank_sync(m)).which;
    d.bright = held ? m->amount_touched == PANEL_ENC_VALUES + n
                    : m->touched == d.param || (m->touched <= DRONE_BANK_RATIO && d.param <= DRONE_BANK_RATIO);    /* RATE and RATIO: one knob */
    /* no cable moves it: a value of the MORE layer, or a synced LFO's RATIO */
    cabled = cable < DRONE_BANK_NCABLED && d.param == drone_bank_cabled_param[cable];
    moved = view_moved_cables(m, m->bank_cables[n], cabled ? drone_bank_cable_reach[cable] : 0, view_held_from(m, 1));
    moved.any = moved.any && cabled;
    d.dim = (uint8_t)(!held && panel_bank_dim(d.param, view_bank_trigger(m)));        /* THRESH and SLOPE of an LFO that no LFO trigs: they do nothing now */
    d.dial = view_dial_of((int32_t)view_bank_own(m, d.param) * 256, &moved, drone_bank_spec[d.param].top, held ? VIEW_TURQUOISE : d.dim ? VIEW_DIM : VIEW_YELLOW);
    return d;
}
static void view_bank_dials(const view_model_t *m, const view_model_t *shown, int all)
{
    uint32_t n;
    if (all || view_bank_set(m) != view_bank_set(shown))
        view_layers(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), view_bank_set(m));
    for (n = 0; n < 4u; n++) {
        view_bank_dial_t now = view_bank_dial(m, n), before = view_bank_dial(shown, n);
        if (all || view_held_from(m, 1) != view_held_from(shown, 1) || view_bank_set(m) != view_bank_set(shown)
            || !view_same(m->bank_cables[n], shown->bank_cables[n], sizeof m->bank_cables[n]))
            view_cable_marks(n, panel_bank_cable(view_bank_set(m), n) < DRONE_BANK_NCABLED ? m->bank_cables[n] : 0, view_held_from(m, 1));
        if (!all && view_same(&now, &before, sizeof now))
            continue;
        if (now.param >= DRONE_BANK_NPARAM) {   /* an empty place */
            view_dial_blank(n);
            view_dial_name(n, "", 0);
            continue;
        }
        view_dial(n, &now.dial);
        if (now.dim)
            view_dial_name_in(n, view_bank_param_name[now.param], VIEW_DIM);
        else
            view_dial_name(n, view_bank_param_name[now.param], now.bright);
    }
}

/* ---- the bottom row ---- */
/* the row of the twelve LFOs, at `y`. The bank's page: the shown LFO has the yellow frame, the LFO key held the source
 * the turquoise one; the SEL page (the LFO key held): the source has the turquoise frame; the play page (the LFO key held): the LFO the amounts are of has the turquoise frame */
typedef struct { uint8_t frame, used, sync; int8_t bar; } view_row_cell_t;
static view_row_cell_t view_row_cell(const view_model_t *m, uint32_t n)
{
    view_row_cell_t c;
    int bank = m->page == PANEL_BANK, sel = m->page == PANEL_SEL || m->page == PANEL_ENV;   /* the ENV page's row of LFOs (the LFO key held): as the SEL page's, the source framed */
    c.frame = (uint8_t)((bank || sel) && m->lfo_held && n == view_bank_source(m) ? VIEW_FRAME_TURQUOISE : sel || n != view_bank_lfo(m) ? VIEW_FRAME_NONE
                        : bank ? VIEW_FRAME_YELLOW : VIEW_FRAME_TURQUOISE);
    c.used = (uint8_t)(m->bank_used >> n & 1u);
    c.sync = (uint8_t)(m->bank_synced >> n & 1u);
    c.bar = (int8_t)(drone_limited(m->bank_out[n], 32767) * VIEW_ROW_BAR / 32767);
    return c;
}
/* the row of the twelve envelopes, as the LFOs' (view_bank_row): each one's bar follows its level, up from the middle; the shown one has the yellow frame on the ENV page, and the turquoise one on
 * the play page, the kick's and the sequencer's (the ENV key held); on the bank's page, the ENV page and the SEL page the ENV key held frames the source turquoise; a brighter number when a cable
 * takes it, a short line under a synced one */
static uint32_t view_env_shown(const view_model_t *m)
{
    return m->env_shown < DRONE_ENVS ? m->env_shown : DRONE_ENVS - 1u;
}
static view_row_cell_t view_env_row_cell(const view_model_t *m, uint32_t n)
{
    view_row_cell_t c;
    int own = m->page == PANEL_ENV || m->page == PANEL_BANK || m->page == PANEL_SEL;     /* the ENV key held there: the source envelope framed, as the LFOs' row frames the source LFO */
    c.frame = (uint8_t)(own && m->env_held && n == view_env_source(m) ? VIEW_FRAME_TURQUOISE : n != view_env_shown(m) || (own && m->page != PANEL_ENV) ? VIEW_FRAME_NONE
                        : m->page == PANEL_ENV ? VIEW_FRAME_YELLOW : VIEW_FRAME_TURQUOISE);
    c.used = (uint8_t)(m->env_used >> n & 1u);
    c.sync = 0;                                 /* an envelope has no clock of its own: its TRIGGER trigs it */
    c.bar = (int8_t)((m->env_level[n] < 0 ? 0 : m->env_level[n]) * VIEW_ROW_BAR / 32767);
    return c;
}
static void view_row(const view_model_t *m, const view_model_t *shown, uint32_t y, int all, view_row_cell_t (*cell_of)(const view_model_t *, uint32_t))
{
    uint32_t n;
    for (n = 0; n < DRONE_BANK_LFOS; n++) {
        view_row_cell_t now = cell_of(m, n), before = cell_of(shown, n);
        uint32_t x = 8u + n * VIEW_ROW_STEP, bar = (uint32_t)(now.bar < 0 ? -now.bar : now.bar);
        uint16_t colour = now.used ? VIEW_WHITE : VIEW_LILAC;
        char number[4];
        if (!all && view_same(&now, &before, sizeof now))
            continue;
        view_put_number(number, n + 1u);
        FONT_RECT(x - 1u, y, VIEW_ROW_STEP, VIEW_ROW_H, VIEW_NIGHT);
        if (now.frame)
            view_frame(x - 1u, y, VIEW_ROW_STEP, VIEW_ROW_H, 1, now.frame == VIEW_FRAME_TURQUOISE ? VIEW_TURQUOISE : VIEW_YELLOW);
        font_draw_text(x + 8u - font_text_width(number, 1) / 2u, y + 2u, 1, number, colour);
        FONT_RECT(x + 3u, y + 13u, 11, 1, VIEW_DIM);                    /* the middle; the bar up or down from it */
        FONT_RECT(x + 5u, now.bar > 0 ? y + 13u - bar : y + 13u, 7, bar + 1u, colour);
        if (now.sync)
            FONT_RECT(x + 6u, y + 18u, 5, 2, VIEW_WHITE);
    }
}
static void view_bank_row(const view_model_t *m, const view_model_t *shown, uint32_t y, int all)
{
    view_row(m, shown, y, all, view_row_cell);
}
static void view_env_row(const view_model_t *m, const view_model_t *shown, uint32_t y, int all)
{
    _Static_assert(DRONE_ENVS == DRONE_BANK_LFOS, "the two rows have twelve cells each");
    view_row(m, shown, y, all, view_env_row_cell);
}

/* the STEPS row and the LOOP row: all that one shows, bytes only, so that two compare byte by byte */
enum { VIEW_ROW_PATTERN = 1, VIEW_ROW_LOOP };
#define VIEW_BANK_PAD 3u                /* a cell of the pattern: after DRONE_BANK_EMPTY .. DRONE_BANK_RANDOM_TRIG, an empty pad */
typedef struct {
    uint8_t row;                        /* VIEW_ROW_PATTERN or VIEW_ROW_LOOP */
    uint8_t count, here;                /* the pattern's cells and the one it is on; the loop's beats or cycles (0: none) */
    uint8_t place;                      /* the loop: where it is in it, 0 .. 222 */
    uint8_t wake, nap, round;           /* the loops it plays and rests, and the one it is in, from 0 */
    uint8_t cell[VIEW_BANK_CELLS];      /* each cell of the pattern: DRONE_BANK_EMPTY .. or VIEW_BANK_PAD */
} view_bank_steps_t;
static view_bank_steps_t view_bank_steps_of(const view_model_t *m)
{
    view_bank_steps_t s = { 0 };
    uint8_t value[DRONE_BANK_NPARAM];
    uint32_t lfo = view_bank_lfo(m), i;
    view_bank_values(m, value);
    if (view_bank_set(m) == PANEL_BANK_STEPS) {
        s.row = VIEW_ROW_PATTERN;
        s.count = (uint8_t)drone_bank_cells(value);
        s.here = (uint8_t)(s.count ? m->bank_step % s.count : 0u);
        for (i = 0; i < s.count; i++) {
            uint32_t cell = drone_bank_cell(lfo, value, i);
            s.cell[i] = (uint8_t)(cell == DRONE_BANK_EMPTY && i >= value[DRONE_BANK_STEPS] ? VIEW_BANK_PAD : cell);
        }
        return s;
    }
    s.row = VIEW_ROW_LOOP;
    s.count = value[DRONE_BANK_LOOP];
    if (s.count) {                              /* loop_at: beats or cycles, 65536 each */
        uint32_t whole = (uint32_t)s.count << 16, at = m->bank_loop_at < whole ? m->bank_loop_at : whole;
        s.place = (uint8_t)((at >> 8) * 222u / (whole >> 8));
        s.wake = value[DRONE_BANK_WAKE];
        s.nap = value[DRONE_BANK_NAP];
        s.round = (uint8_t)(s.nap ? (m->bank_loop + value[DRONE_BANK_LSHIFT]) % (uint32_t)(s.wake + s.nap) : 0u);
    }
    return s;
}
static void view_canvas_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t ink)
{
    view_canvas_rect(x, y, w, 1, ink);
    view_canvas_rect(x, y + h - 1, w, 1, ink);
    view_canvas_rect(x, y, 1, h, ink);
    view_canvas_rect(x + w - 1, y, 1, h, ink);
}
/* the row from what it shows, in the canvas from (VIEW_BANK_ROW_X, VIEW_BANK_ROW_Y): one pass, so it does not flicker */
static void view_bank_steps_draw(const view_bank_steps_t *s)
{
    int32_t i, x0 = 8 - (int32_t)VIEW_BANK_ROW_X;              /* the screen's x 8 */
    view_canvas_start(VIEW_BANK_ROW_W, VIEW_BANK_ROW_H, 0, VIEW_INK_NIGHT);
    if (s->row == VIEW_ROW_PATTERN && s->count) {
        int32_t cell = 224 / s->count < 13 ? 224 / s->count : 13;
        for (i = 0; i < s->count; i++) {
            int32_t x = x0 + i * cell;
            if (s->cell[i] == DRONE_BANK_TRIG || s->cell[i] == DRONE_BANK_RANDOM_TRIG)
                view_canvas_rect(x + 1, 4, cell - 3, 16, s->cell[i] == DRONE_BANK_TRIG ? VIEW_INK_WHITE : VIEW_INK_LILAC);
            else if (s->cell[i] == VIEW_BANK_PAD)
                view_canvas_rect(x + cell / 2 - 1, 11, 2, 2, VIEW_INK_LILAC);
            else
                view_canvas_frame(x + 1, 4, cell - 3, 16, VIEW_INK_DIM);
            if (i == s->here)
                view_canvas_frame(x - 1, 2, cell + 1, 20, VIEW_INK_YELLOW);
        }
    } else if (s->row == VIEW_ROW_LOOP && s->count) {
        int32_t total = s->wake + s->nap, cell = total && 224 / total < 24 ? 224 / total : 24;
        view_canvas_frame(x0, 2, 224, 10, VIEW_INK_DIM);
        for (i = 1; i < s->count; i++)          /* a mark for each beat, or cycle */
            view_canvas_rect(x0 + (i * 224 + s->count / 2) / s->count, 2, 1, 10, VIEW_INK_LILAC);
        view_canvas_rect(x0 + s->place, 0, 2, 14, VIEW_INK_YELLOW);
        for (i = 0; i < total && s->nap; i++) {
            if (i < s->wake)
                view_canvas_rect(x0 + i * cell + 1, 18, cell - 3, 8, VIEW_INK_WHITE);
            else
                view_canvas_frame(x0 + i * cell + 1, 18, cell - 3, 8, VIEW_INK_LILAC);
            if (i == s->round)
                view_canvas_frame(x0 + i * cell - 1, 16, cell + 1, 12, VIEW_INK_YELLOW);
        }
    }
    view_canvas_send(VIEW_BANK_ROW_X, VIEW_BANK_ROW_Y);
    if (!s->count)
        font_draw_text(8, VIEW_BANK_ROW_Y + 8u, 1, s->row == VIEW_ROW_PATTERN ? "STEPS OFF. EVERY STEP PLAYS" : "LOOP OFF. IT NEVER STARTS AGAIN", VIEW_LILAC);
    else if (s->row == VIEW_ROW_LOOP && !s->nap)
        font_draw_text(8, VIEW_BANK_ROW_Y + 19u, 1, "NAP OFF", VIEW_LILAC);
}
/* drawn again only when what it shows has changed; it is worked out only when what it is made of has changed */
static void view_bank_steps(const view_model_t *m, const view_model_t *shown, int all)
{
    static view_bank_steps_t drawn;
    view_bank_steps_t now;
    if (!all && view_bank_lfo(m) == view_bank_lfo(shown) && view_bank_set(m) == view_bank_set(shown)
        && view_same(m->bank_value, shown->bank_value, sizeof m->bank_value) && m->bank_step == shown->bank_step
        && m->bank_loop == shown->bank_loop && m->bank_loop_at == shown->bank_loop_at)
        return;
    now = view_bank_steps_of(m);
    if (!all && view_same(&now, &drawn, sizeof now))
        return;
    drawn = now;
    view_bank_steps_draw(&now);
}

static void view_bank(const view_model_t *m, const view_model_t *shown, int all)
{
    /* the row of the twelve LFOs: with every layer but STEPS and LOOP (their own rows), and while the LFO key is held; the ENV key held, the twelve envelopes' */
    int strip = m->lfo_held || m->env_held || (view_bank_set(m) != PANEL_BANK_STEPS && view_bank_set(m) != PANEL_BANK_LOOP);
    int was_strip = shown->lfo_held || shown->env_held || (view_bank_set(shown) != PANEL_BANK_STEPS && view_bank_set(shown) != PANEL_BANK_LOOP);
    int envs = m->env_held && !m->lfo_held, row_new = all || strip != was_strip || envs != (shown->env_held && !shown->lfo_held);
    view_bank_picture(m, shown, all);
    view_bank_value_line(m, shown, all);
    view_bank_dials(m, shown, all);
    if (!all && row_new)
        FONT_RECT(0, VIEW_BANK_ROW_Y, 240, VIEW_VOICES_Y - VIEW_BANK_ROW_Y, VIEW_NIGHT);
    if (strip && envs)
        view_env_row(m, shown, VIEW_BANK_ROW_Y, row_new);
    else if (strip)
        view_bank_row(m, shown, VIEW_BANK_ROW_Y, row_new);
    else
        view_bank_steps(m, shown, all || strip != was_strip);
}

/* ---- the ENV page (Kevin's D27 and D28, 2026-12-07; the mock-up local/env_mockups.png; its sequencer gone, 2026-12-18) ----
 * As the bank's page: the shown envelope's number in yellow, its TRIGGER and the tempo at the right, with the beat's square; then its shape, one trig from its start: its ATTACK, DECAY,
 * SUSTAIN (dashed) held to the gate's end (a lilac tick: GATE OPEN, a DECAY's time after it; TRIG, none), and its RELEASE, each segment as long as its time, a dim line at the trig, and the
 * yellow mark where it is now (the frames since its trig, its level now). Then the name and the value turned last; a dial for each value the knobs hold in the layer in hand (ATK DCY SUS REL,
 * ACRV DCRV RCRV, TRGR THRS SLP GATE), with the range the LFOs move it over and twelve marks under it; the bottom row: the twelve envelopes, each one's bar following its level.
 * The LFO key held: the top line is the path from the source LFO to the envelope, the dials in turquoise with the source's range, the row of the twelve LFOs with the source framed */
static const char *const view_env_param_name[DRONE_ENV_NPARAM] = {
    [DRONE_ENV_ATTACK] = "ATTACK", [DRONE_ENV_DECAY] = "DECAY", [DRONE_ENV_SUSTAIN] = "SUSTAIN", [DRONE_ENV_RELEASE] = "RELEASE", [DRONE_ENV_ATTACK_CURVE] = "ATK CURVE",
    [DRONE_ENV_DECAY_CURVE] = "DCY CURVE", [DRONE_ENV_RELEASE_CURVE] = "REL CURVE", [DRONE_ENV_TRIGGER] = "TRIGGER", [DRONE_ENV_THRESH] = "THRESH", [DRONE_ENV_SLOPE] = "SLOPE",
    [DRONE_ENV_GATE] = "GATE",
};
static uint32_t view_env_set(const view_model_t *m)
{
    return m->env_set < PANEL_ENV_NSET ? m->env_set : PANEL_ENV_ADSR;
}
static uint32_t view_env_kept(uint32_t param, uint32_t value)  /* an envelope's value as the engine keeps it (drone_env_values): within its top */
{
    return value > drone_env_spec[param % DRONE_ENV_NPARAM].top ? drone_env_spec[param % DRONE_ENV_NPARAM].top : value;
}
/* the envelopes in the model: envelope `env`'s own values (`c`, the controls) and what the engine gave of them (`engine`), each one's level, and the cables onto the values the knobs of
 * `set` hold. The VCA's (vca_less ..) and env_used are the main loop's */
static void view_env_take(view_model_t *m, const volatile drone_controls_t *c, const drone_env_view_t *engine, uint32_t env, uint32_t set)
{
    uint32_t p, e, n;
    env %= DRONE_ENVS;
    m->env_shown = (uint8_t)env;
    m->env_set = (uint8_t)set;
    for (e = 0; e < DRONE_ENVS; e++) {
        m->env_level[e] = engine->level[e];
        m->env_trigger[e] = (uint8_t)view_env_kept(DRONE_ENV_TRIGGER, engine->value[e][DRONE_ENV_TRIGGER]);
    }
    for (p = 0; p < DRONE_ENV_NPARAM; p++) {
        m->env_knob[p] = c->env[env][p];
        m->env_value[p] = engine->value[env][p];
    }
    for (n = 0; n < 4u; n++)
        for (e = 0; e < KNOB_MODS; e++) {
            uint32_t cable = panel_env_cable(set < PANEL_ENV_NSET ? set : PANEL_ENV_ADSR, n);
            const volatile knob_mod_t *mod = &c->env_mod[env][cable % DRONE_ENV_NCABLED][e];
            m->env_cables[n][e] = cable < DRONE_ENV_NCABLED ? (knob_mod_t){ mod->from, mod->amount } : (knob_mod_t){ 0, 0 };
        }
    m->env_since = engine->since[env];
}
/* the SEQ page's sequencer in the model (`which`: 0 the kick's, whose values main.c has put in seq_knob, seq_value, seq_mod and seq_count; 1 .. 12 SEQ n: its own values (`c`, the controls),
 * as the engine has them (`seqs`, its picture), its cables and its step) */
static void view_seq_take(view_model_t *m, const volatile drone_controls_t *c, const drone_seqs_view_t *seqs, uint32_t which)
{
    uint32_t k, n;
    which = which > DRONE_SEQS ? DRONE_SEQS : which;
    m->seq_which = (uint8_t)which;
    if (!which)
        return;
    for (k = 0; k < KICKSEQ_NVALUE; k++) {
        m->seq_knob[k] = c->seq[which - 1u][k];
        m->seq_value[k] = seqs->value[which - 1u][k];
    }
    for (k = 0; k < KICKSEQ_NKNOB; k++)
        for (n = 0; n < KNOB_MODS; n++)
            m->seq_mod[k][n] = (knob_mod_t){ c->seq_mod[which - 1u][k][n].from, c->seq_mod[which - 1u][k][n].amount };
    m->seq_count = seqs->count[which - 1u];
}
/* the source of the TRIGGER of the shown envelope (the ENV page) or LFO (the bank's page), as the engine takes it, in the model: an LFO's values from the engine's picture of the bank (`bank`),
 * a SEQ's from its picture of them (`seqs`), the kick's sequencer's (`kick_value`) as main.c has them; for the pictures of the ENV page's third layer and the bank's fifth */
static void view_trigger_take(view_model_t *m, const drone_bank_view_t *bank, const drone_seqs_view_t *seqs, const uint8_t *kick_value)
{
    uint32_t source = m->page == PANEL_ENV ? view_env_kept(DRONE_ENV_TRIGGER, m->env_value[DRONE_ENV_TRIGGER])
                    : m->page == PANEL_BANK ? view_bank_kept(DRONE_BANK_TRIGGER, m->bank_value[DRONE_BANK_TRIGGER]) : DRONE_TRIG_OFF;
    uint32_t k;
    for (k = 0; k < DRONE_BANK_NPARAM && panel_trigger_is_lfo(source); k++)
        m->trig_lfo[k] = bank->value[source - DRONE_TRIG_LFO][k];
    for (k = 0; k < KICKSEQ_NVALUE && source >= DRONE_TRIG_SEQ; k++)
        m->trig_seq[k] = source >= DRONE_TRIG_KICK ? kick_value[k] : seqs->value[source - DRONE_TRIG_SEQ][k];
}
static uint32_t view_env_ms(uint32_t knob)      /* a time's knob in ms, to the nearest (drone_env_frames) */
{
    return (drone_env_frames[knob & 127u] * 1000u + 22059u) / 44118u;
}
/* a CURVE (0 .. 127, LIN at 64), an envelope's stage's or a sequencer's: "LIN", "EXP 50%", "LOG 30%" (the share of its way from LIN to its end) */
static char *view_curve_text(char *to, uint32_t value)
{
    if (value == DRONE_ENV_LIN)
        return view_put(to, "LIN");
    return view_put(view_put_number(view_put(to, value > DRONE_ENV_LIN ? "EXP " : "LOG "), value > DRONE_ENV_LIN ? ((value - DRONE_ENV_LIN) * 100u + 31u) / (127u - DRONE_ENV_LIN)
                                                                                                                : ((DRONE_ENV_LIN - value) * 100u + 32u) / DRONE_ENV_LIN), "%");
}
/* a value of the shown envelope as the value line says it: "12 MS", "1.2 S", "60%"; a CURVE (view_curve_text); "SEQ 4"; "+40%"; "RISE"; "OPEN". A switch says its name, never a % */
static void view_env_param_text(char *to, const view_model_t *m, uint32_t param)
{
    uint32_t value = view_env_kept(param, m->env_knob[param % DRONE_ENV_NPARAM]);
    if (param == DRONE_ENV_ATTACK || param == DRONE_ENV_DECAY || param == DRONE_ENV_RELEASE)
        view_time_text(to, view_env_ms(value));
    else if (param == DRONE_ENV_SUSTAIN)
        view_put(view_put_number(to, value), "%");
    else if (param == DRONE_ENV_TRIGGER)
        view_trigger_text(to, value);
    else if (param == DRONE_ENV_SLOPE)
        view_put(to, value == DRONE_SLOPE_FALL ? "FALL" : "RISE");
    else if (param == DRONE_ENV_GATE)
        view_put(to, value == DRONE_GATE_TRIG ? "TRIG" : "OPEN");
    else if (param == DRONE_ENV_THRESH)
        view_thresh_text(to, value);
    else                                        /* a CURVE */
        view_curve_text(to, value);
}
/* the value line: the name and the value of what was turned last; the LFO key or the ENV key held, the source's amount turned last, "ATTACK +40" (or "ATTACK 3 MAX") */
static void view_env_value_text(char *to, const view_model_t *m)
{
    panel_bank_holds_t holds = panel_env_holds(view_env_set(m), m->amount_touched, 1);
    *to = 0;
    if (view_held_from(m, 1) && holds.kind == PANEL_HOLDS_AMOUNT)
        view_cable_text(to, view_env_param_name[holds.which % DRONE_ENV_NPARAM], m->env_cables[(m->amount_touched - PANEL_ENC_VALUES) & 3u], view_held_from(m, 1));
    else if (!view_held_from(m, 1) && m->touched < DRONE_ENV_NPARAM)
        view_env_param_text(view_put(view_put(to, view_env_param_name[m->touched]), " "), m, m->touched);
}
static void view_env_value_line(const view_model_t *m, const view_model_t *shown, int all)
{
    char text[24] = "", was[24] = "";
    view_env_value_text(text, m);
    view_env_value_text(was, shown);
    if (all || !view_same(text, was, sizeof text))
        view_text(8, VIEW_BANK_VALUE_Y, 224, 2, text, VIEW_WHITE, 0);
}
/* the top line: "ENV 3", its TRIGGER ("SEQ 3": white, "OFF": lilac) and the tempo (the beat's square: view_bank_beat); the LFO key or the ENV key held, the path from the source, "LFO 2 > ENV 3",
 * "ENV 1 > ENV 3" */
static uint32_t view_env_trigger(const view_model_t *m)
{
    return view_env_kept(DRONE_ENV_TRIGGER, m->env_knob[DRONE_ENV_TRIGGER]);
}
static void view_env_top(const view_model_t *m)
{
    char text[12], from[8], trigger[8];
    view_put_number(view_put(text, "ENV "), view_env_shown(m) + 1u);
    if (view_held_from(m, 1)) {
        uint32_t x;
        view_held_name(from, view_held_from(m, 1));
        x = 8u + font_text_width(from, 2) + 14u;
        font_draw_text(8, 6, 2, from, VIEW_TURQUOISE);
        font_draw_text(x, 6, 2, ">", VIEW_LILAC);
        font_draw_text(x + 24u, 6, 2, text, VIEW_YELLOW);
        return;
    }
    font_draw_text(8, 6, 2, text, VIEW_YELLOW);
    view_trigger_text(trigger, view_env_trigger(m));
    font_draw_text(232u - font_text_width(trigger, 1), 5, 1, trigger, view_env_trigger(m) != DRONE_TRIG_OFF ? VIEW_WHITE : VIEW_LILAC);
    view_put(view_put_number(text, view_tempo(m)), " BPM");
    font_draw_text(232u - font_text_width(text, 1), 14, 1, text, VIEW_LILAC);
}
static int view_env_top_new(const view_model_t *m, const view_model_t *shown)
{
    return view_env_shown(m) != view_env_shown(shown) || view_tempo(m) != view_tempo(shown) || view_env_trigger(m) != view_env_trigger(shown)
        || view_held_from(m, 1) != view_held_from(shown, 1);
}
/* ---- the ENV page's picture (Kevin's mock-up local/trig_mockups.png, A to D) ----
 * Layers 1 and 2, and layer 3 with no source to draw (OFF): the envelope from one trig, a dim line at the trig, each stage as its CURVE bends it (view_env_levels: the engine's stages, a
 * column a step; layer 2 names each curve, EXP, LIN or LOG, in lilac), the sustain dashed, a lilac tick where the gate lets go, the yellow mark where it is now. The gate is the source's: a
 * SEQ's or the kick's GATE at the tempo, an LFO's until its wave goes back past THRESH, with none an ATTACK and two DECAYs; GATE TRIG: a trig only, no tick. The time is as wide as it is long:
 * the trig to the end of the RELEASE fills the picture. Layer 3 with an LFO as the source: its wave (turquoise), THRESH a dashed lilac line, a white mark where it trigs, and below it the
 * envelope (yellow) from each trig, a lilac tick where the gate lets go. With a SEQ or the kick's sequencer: its hits as ticks on a time line, a line every four steps, and the envelope
 * below, from each hit at its GATE. Both stand still, from the source's start. A key is all they are drawn from, bytes only (view_env_pic_t) */
#define VIEW_ENV_TRIG_X 20
#define VIEW_ENV_END_X 210              /* the release ends here at the latest: a flat line after it */
#define VIEW_ENV_PEAK_Y 6
#define VIEW_ENV_ZERO_Y 58
#define VIEW_LANE_WAVE_MID 17           /* layer 3 with an LFO: the wave's middle, how far it reaches, the envelope's lane */
#define VIEW_LANE_WAVE_REACH 15
#define VIEW_LANE_ZERO 61
#define VIEW_LANE_PEAK 40
#define VIEW_LANE_SEQ_PEAK 24           /* with a sequencer the envelope's lane goes up to just under the hits' ticks */
enum { VIEW_PIC_SHAPE, VIEW_PIC_CURVES, VIEW_PIC_LFO, VIEW_PIC_SEQ };
typedef struct {
    uint8_t kind, tempo_lo, tempo_hi, now_x, now_y, lfo_index;
    uint8_t value[DRONE_ENV_NPARAM], lfo[DRONE_BANK_NPARAM], seq[KICKSEQ_NVALUE];      /* the envelope's values and its source's, as the engine takes them */
} view_env_pic_t;
typedef struct { uint32_t gate, end, total, fpp; } view_env_time_t;     /* the shape's times in frames: the gate (0: a trig only), the RELEASE's start, the end, a column */
static int32_t view_env_y(int32_t level_q15)    /* a level, 0 .. 32768, in the canvas */
{
    return VIEW_ENV_ZERO_Y - (VIEW_ENV_ZERO_Y - VIEW_ENV_PEAK_Y) * (level_q15 < 0 ? 0 : level_q15 > 32768 ? 32768 : level_q15) / 32768;
}
static uint32_t view_pic_tempo(const view_env_pic_t *k)
{
    return k->tempo_lo | (uint32_t)k->tempo_hi << 8;
}
/* how long an LFO as the source holds the gate open: from where its wave first trigs to where it lets go (view_lfo_marks), in frames; 0: its wave does not do both in the picture. Kept
 * while what it comes from is the same: the wave is worked out column by column */
typedef struct { uint8_t lfo[DRONE_BANK_NPARAM], index, thresh, slope, tempo_lo, tempo_hi; } view_env_gate_key_t;
static uint32_t view_env_lfo_gate_of(const view_env_pic_t *k)
{
    uint8_t mark[VIEW_TRIG_COLS] = { 0 };
    int16_t wave[VIEW_TRIG_COLS];
    uint32_t fpp = view_lfo_fpp(k->lfo, view_pic_tempo(k)), on = VIEW_TRIG_COLS, x;
    view_lfo_wave(k->lfo_index, k->lfo, view_step_points(k->lfo, view_pic_tempo(k)), wave);
    view_lfo_marks(wave, k->value[DRONE_ENV_THRESH], k->value[DRONE_ENV_SLOPE], fpp, fpp, mark);
    for (x = 0; x < VIEW_TRIG_COLS; x++) {
        if (mark[x] & VIEW_MARK_TRIG)
            on = x;
        if (mark[x] & VIEW_MARK_OFF && on < x)
            return (x - on) * fpp;
    }
    return 0;
}
static uint32_t view_env_lfo_gate(const view_env_pic_t *k)
{
    static view_env_gate_key_t cached;
    static uint32_t frames;
    static int have;
    view_env_gate_key_t now;
    uint32_t p;
    for (p = 0; p < DRONE_BANK_NPARAM; p++)
        now.lfo[p] = k->lfo[p];
    now.index = k->lfo_index, now.thresh = k->value[DRONE_ENV_THRESH], now.slope = k->value[DRONE_ENV_SLOPE], now.tempo_lo = k->tempo_lo, now.tempo_hi = k->tempo_hi;
    if (!have || !view_same(&now, &cached, sizeof now)) {
        frames = view_env_lfo_gate_of(k);
        cached = now;
        have = 1;
    }
    return frames;
}
static uint32_t view_env_gate_frames(const view_env_pic_t *k)
{
    uint32_t source = k->value[DRONE_ENV_TRIGGER], held;
    if (k->value[DRONE_ENV_GATE] == DRONE_GATE_TRIG)
        return 0;
    if (source >= DRONE_TRIG_SEQ)               /* a SEQ's or the kick's: GATE's own length, in steps, at the tempo (GATE OFF: a trig only) */
        return seqlaw_frames(seqlaw_gate_length(k->seq), view_seq_step_frames(k->seq, view_pic_tempo(k)));
    held = panel_trigger_is_lfo(source) ? view_env_lfo_gate(k) : 0u;
    return held ? held : drone_env_frames[k->value[DRONE_ENV_ATTACK] & 127u] + 2u * drone_env_frames[k->value[DRONE_ENV_DECAY] & 127u];
}
static view_env_time_t view_env_time(const view_env_pic_t *k)
{
    view_env_time_t t;
    uint32_t attack = drone_env_frames[k->value[DRONE_ENV_ATTACK] & 127u];
    t.gate = view_env_gate_frames(k);
    t.end = t.gate > attack ? t.gate : attack;  /* the release starts here: never before the attack's top */
    t.total = t.end + drone_env_frames[k->value[DRONE_ENV_RELEASE] & 127u];
    t.fpp = (t.total + (VIEW_ENV_END_X - VIEW_ENV_TRIG_X) - 1u) / (VIEW_ENV_END_X - VIEW_ENV_TRIG_X);
    return t;
}
static void view_env_pic_of(const view_model_t *m, view_env_pic_t *k)
{
    uint32_t p, source, layer = view_env_set(m);
    *k = (view_env_pic_t){ .kind = VIEW_PIC_SHAPE };
    for (p = 0; p < DRONE_ENV_NPARAM; p++)
        k->value[p] = (uint8_t)view_env_kept(p, m->env_value[p]);
    source = k->value[DRONE_ENV_TRIGGER];
    k->tempo_lo = (uint8_t)view_tempo(m), k->tempo_hi = (uint8_t)(view_tempo(m) >> 8);
    if (panel_trigger_is_lfo(source)) {
        k->lfo_index = (uint8_t)(source - DRONE_TRIG_LFO);
        for (p = 0; p < DRONE_BANK_NPARAM; p++)
            k->lfo[p] = (uint8_t)view_bank_kept(p, m->trig_lfo[p]);
    } else if (source >= DRONE_TRIG_SEQ) {
        for (p = 0; p < KICKSEQ_NVALUE; p++)
            k->seq[p] = m->trig_seq[p];
    }
    if (layer == PANEL_ENV_CURVES) {
        k->kind = VIEW_PIC_CURVES;
    } else if (layer == PANEL_ENV_TRIG && source >= DRONE_TRIG_LFO) {
        k->kind = panel_trigger_is_lfo(source) ? VIEW_PIC_LFO : VIEW_PIC_SEQ;
    }
    if (k->kind == VIEW_PIC_SHAPE || k->kind == VIEW_PIC_CURVES) {      /* the mark where it is now: the frames since its trig, its level now */
        view_env_time_t t = view_env_time(k);
        uint32_t since = m->env_since < t.total ? m->env_since : t.total;
        k->now_x = (uint8_t)(VIEW_ENV_TRIG_X + since / t.fpp);
        k->now_y = (uint8_t)view_env_y(m->env_level[view_env_shown(m)]);
    }
}
static void view_env_curve_label(int32_t x, int32_t y, uint32_t curve)     /* a stage's curve in small lilac letters, inside the picture's width */
{
    const char *name = curve == DRONE_ENV_LIN ? "LIN" : curve > DRONE_ENV_LIN ? "EXP" : "LOG";
    x = x < 8 ? 8 : x > 232 - (int32_t)font_text_width(name, 1) ? 232 - (int32_t)font_text_width(name, 1) : x;
    font_draw_text((uint32_t)x, (uint32_t)y, 1, name, VIEW_LILAC);
}
static void view_env_shape_draw(const view_env_pic_t *k)
{
    view_env_time_t t = view_env_time(k);
    uint8_t mark[VIEW_TRIG_COLS] = { 0 };
    uint16_t level[VIEW_TRIG_COLS];
    uint32_t attack = drone_env_frames[k->value[DRONE_ENV_ATTACK] & 127u], decay = drone_env_frames[k->value[DRONE_ENV_DECAY] & 127u];
    int32_t x, gate_x = VIEW_ENV_TRIG_X + (int32_t)(t.end / t.fpp), sus_y = view_env_y((int32_t)k->value[DRONE_ENV_SUSTAIN] * 32768 / 100);
    mark[VIEW_ENV_TRIG_X] |= VIEW_MARK_TRIG;
    if (t.gate)
        view_mark_put(mark, VIEW_ENV_TRIG_X + (int32_t)(t.gate / t.fpp), VIEW_MARK_OFF);
    view_env_levels(k->value, mark, t.fpp, t.gate != 0, level);
    view_canvas_start(4 * VIEW_BANK_POINTS, 64, 0, VIEW_INK_NIGHT);
    for (x = VIEW_ENV_TRIG_X + (int32_t)((attack + decay) / t.fpp); x < gate_x; x += 8)     /* the sustain, dashed as an LFO's middle */
        view_canvas_rect(x, sus_y, 4, 1, VIEW_INK_DIM);
    view_canvas_rect(VIEW_ENV_TRIG_X, 0, 1, 64, VIEW_INK_DIM);     /* the trig, as a step's line */
    if (t.gate)
        view_canvas_rect(gate_x, 61, 1, 3, VIEW_INK_LILAC);         /* where the gate lets go, as a beat's tick */
    view_canvas_level(level, VIEW_ENV_ZERO_Y, VIEW_ENV_PEAK_Y, VIEW_INK_WHITE);
    view_canvas_rect(k->now_x, 0, 1, 64, VIEW_INK_YELLOW);
    view_canvas_rect(k->now_x - 2, k->now_y - 2, 5, 5, VIEW_INK_YELLOW);
    view_canvas_send(8, VIEW_BANK_Y);
    if (k->kind == VIEW_PIC_CURVES) {
        int32_t attack_x = VIEW_ENV_TRIG_X + (int32_t)(attack / t.fpp), decay_x = attack_x + (int32_t)(decay / t.fpp), release_x = (int32_t)(drone_env_frames[k->value[DRONE_ENV_RELEASE] & 127u] / t.fpp);
        view_env_curve_label(8 + VIEW_ENV_TRIG_X + (attack_x - VIEW_ENV_TRIG_X) / 2 - 24, VIEW_BANK_Y + 30, k->value[DRONE_ENV_ATTACK_CURVE]);
        view_env_curve_label(8 + attack_x + (decay_x - attack_x) / 2 + 10, VIEW_BANK_Y + 4, k->value[DRONE_ENV_DECAY_CURVE]);
        view_env_curve_label(8 + gate_x + release_x / 2 + 8, VIEW_BANK_Y + 30, k->value[DRONE_ENV_RELEASE_CURVE]);
    }
}
static void view_env_lfo_draw(const view_env_pic_t *k)
{
    uint8_t mark[VIEW_TRIG_COLS] = { 0 };
    uint16_t level[VIEW_TRIG_COLS];
    int16_t wave[VIEW_TRIG_COLS];
    uint32_t tempo = view_pic_tempo(k), fpp = view_lfo_fpp(k->lfo, tempo), x;
    int32_t percent = (int32_t)k->value[DRONE_ENV_THRESH] - (int32_t)DRONE_THRESH_ZERO, thresh_y = VIEW_LANE_WAVE_MID - percent * VIEW_LANE_WAVE_REACH / 100, before = -1, y;
    char text[8];
    view_lfo_wave(k->lfo_index, k->lfo, view_step_points(k->lfo, tempo), wave);
    view_lfo_marks(wave, k->value[DRONE_ENV_THRESH], k->value[DRONE_ENV_SLOPE], fpp, fpp, mark);
    view_env_levels(k->value, mark, fpp, k->value[DRONE_ENV_GATE] == DRONE_GATE_OPEN, level);
    view_canvas_start(4 * VIEW_BANK_POINTS, 64, 0, VIEW_INK_NIGHT);
    view_canvas_rect(0, VIEW_LANE_ZERO + 1, VIEW_TRIG_COLS, 1, VIEW_INK_DIM);
    for (x = 0; x < VIEW_TRIG_COLS; x += 8) {
        view_canvas_rect((int32_t)x, VIEW_LANE_WAVE_MID, 4, 1, VIEW_INK_DIM);       /* the wave's middle, and THRESH a longer dash of its own */
        view_canvas_rect((int32_t)x + 2, thresh_y, 4, 1, VIEW_INK_LILAC);
    }
    for (x = 0; x < VIEW_TRIG_COLS; x++)
        view_canvas_join((int32_t)x, VIEW_LANE_WAVE_MID - (int32_t)wave[x] * VIEW_LANE_WAVE_REACH / 32767, &before, VIEW_INK_TURQUOISE);
    for (x = 0; x < VIEW_TRIG_COLS; x++) {
        if (mark[x] & VIEW_MARK_TRIG) {
            for (y = thresh_y + 4; y < VIEW_LANE_ZERO; y += 4)      /* from the crossing down to where the envelope starts */
                view_canvas_rect((int32_t)x, y, 1, 2, VIEW_INK_DIM);
            view_canvas_rect((int32_t)x - 2, thresh_y - 2, 5, 5, VIEW_INK_WHITE);
        }
        if (mark[x] & VIEW_MARK_OFF && k->value[DRONE_ENV_GATE] == DRONE_GATE_OPEN)
            view_canvas_rect((int32_t)x, VIEW_LANE_ZERO - 2, 1, 4, VIEW_INK_LILAC);     /* the gate lets go */
    }
    view_canvas_level(level, VIEW_LANE_ZERO, VIEW_LANE_PEAK, VIEW_INK_YELLOW);
    view_canvas_send(8, VIEW_BANK_Y);
    view_thresh_text(text, k->value[DRONE_ENV_THRESH]);
    font_draw_text(10, VIEW_BANK_Y + 3u, 1, text, VIEW_LILAC);
}
static void view_env_seq_draw(const view_env_pic_t *k)
{
    uint8_t mark[VIEW_TRIG_COLS] = { 0 };
    uint16_t level[VIEW_TRIG_COLS];
    uint32_t steps = kickseq_steps(k->seq), tempo = view_pic_tempo(k), fpp = view_seq_step_frames(k->seq, tempo) / VIEW_SEQ_STEP, n;
    int32_t x, y;
    fpp = fpp ? fpp : 1u;
    view_seq_marks(k->seq, VIEW_SEQ_STEP * 256u, 8, mark);
    view_env_levels(k->value, mark, fpp, k->value[DRONE_ENV_GATE] == DRONE_GATE_OPEN, level);
    view_canvas_start(4 * VIEW_BANK_POINTS, 64, 0, VIEW_INK_NIGHT);
    view_canvas_rect(0, 21, VIEW_TRIG_COLS, 1, VIEW_INK_DIM);
    view_canvas_rect(0, VIEW_LANE_ZERO + 1, VIEW_TRIG_COLS, 1, VIEW_INK_DIM);
    for (n = 0; n <= steps; n++)                /* a line for each step, a tall one every four */
        view_canvas_rect(8 + VIEW_SEQ_STEP * (int32_t)n - (n % 4u ? 0 : 1), n % 4u ? 19 : 14, 1, n % 4u ? 3 : 8, n % 4u ? VIEW_INK_DIM : VIEW_INK_LILAC);
    for (x = 0; x < (int32_t)VIEW_TRIG_COLS; x++) {
        if (!(mark[x] & VIEW_MARK_TRIG))
            continue;
        view_canvas_rect(x, 3, 2, 19, VIEW_INK_WHITE);              /* the hit's tick, and a dim line down to where its attack starts */
        view_canvas_rect(x - 2, 1, 5, 2, VIEW_INK_WHITE);
        for (y = 24; y < VIEW_LANE_ZERO; y += 4)
            view_canvas_rect(x, y, 1, 2, VIEW_INK_DIM);
    }
    view_canvas_level(level, VIEW_LANE_ZERO, VIEW_LANE_SEQ_PEAK, VIEW_INK_YELLOW);
    view_canvas_send(8, VIEW_BANK_Y);
}
static void view_env_picture(const view_model_t *m, int all)
{
    static view_env_pic_t drawn;
    view_env_pic_t now;
    view_env_pic_of(m, &now);
    if (!all && view_same(&now, &drawn, sizeof now))
        return;
    drawn = now;
    if (now.kind == VIEW_PIC_LFO)
        view_env_lfo_draw(&now);
    else if (now.kind == VIEW_PIC_SEQ)
        view_env_seq_draw(&now);
    else
        view_env_shape_draw(&now);
}
/* a dial: the value the knob holds in the layer in hand, the range its cables move it over (the LFO key or the ENV key held: in turquoise, the source's alone) */
typedef struct { view_dial_t dial; uint8_t bright, param, dim, spare; } view_env_dial_t;      /* `dim`: it does nothing now (THRESH and SLOPE of a TRIGGER that is no LFO) */
static view_env_dial_t view_env_dial(const view_model_t *m, uint32_t n)
{
    view_env_dial_t d;
    uint32_t cable = panel_env_cable(view_env_set(m), n);
    int held = view_held_from(m, 1) != 0;
    view_moved_t moved = view_moved_cables(m, m->env_cables[n], drone_env_cable_reach[cable % DRONE_ENV_NCABLED], view_held_from(m, 1));
    d.param = (uint8_t)cable;
    d.bright = (uint8_t)(held ? m->amount_touched == PANEL_ENC_VALUES + n : m->touched == d.param);
    d.dim = (uint8_t)(!held && panel_env_dim(d.param, view_env_kept(DRONE_ENV_TRIGGER, m->env_value[DRONE_ENV_TRIGGER])));
    d.spare = 0;
    d.dial = view_dial_of((int32_t)view_env_kept(d.param, m->env_knob[d.param % DRONE_ENV_NPARAM]) * 256, &moved, drone_env_spec[d.param % DRONE_ENV_NPARAM].top,
                          held ? VIEW_TURQUOISE : d.dim ? VIEW_DIM : VIEW_YELLOW);
    return d;
}
static void view_env_dials(const view_model_t *m, const view_model_t *shown, int all)
{
    uint32_t n;
    if (all || view_env_set(m) != view_env_set(shown))
        view_layers(PANEL_LAYERS_FIRST(PANEL_ENV_NSET), view_env_set(m));
    for (n = 0; n < 4u; n++) {
        view_env_dial_t now = view_env_dial(m, n), before = view_env_dial(shown, n);
        if (all || view_held_from(m, 1) != view_held_from(shown, 1) || view_env_set(m) != view_env_set(shown)
            || !view_same(m->env_cables[n], shown->env_cables[n], sizeof m->env_cables[n]))
            view_cable_marks(n, m->env_cables[n], view_held_from(m, 1));
        if (!all && view_same(&now, &before, sizeof now))
            continue;
        if (now.param >= DRONE_ENV_NPARAM) {    /* a layer with no value on this knob */
            view_dial_blank(n);
            view_dial_name(n, "", 0);
            continue;
        }
        view_dial(n, &now.dial);
        if (now.dim)
            view_dial_name_in(n, view_env_param_name[now.param], VIEW_DIM);
        else
            view_dial_name(n, view_env_param_name[now.param], now.bright);
    }
}
static void view_env(const view_model_t *m, const view_model_t *shown, int all)
{
    /* the row of the twelve envelopes in every layer (the ENV key held: its source framed); the LFO key held, the twelve LFOs' */
    int held = m->lfo_held != 0, was_held = shown->lfo_held != 0;
    int row_new = all || held != was_held || m->env_held != shown->env_held;
    view_env_picture(m, all);
    view_env_value_line(m, shown, all);
    view_env_dials(m, shown, all);
    if (!all && row_new)
        FONT_RECT(0, VIEW_BANK_ROW_Y, 240, VIEW_VOICES_Y - VIEW_BANK_ROW_Y, VIEW_NIGHT);
    if (held)
        view_bank_row(m, shown, VIEW_BANK_ROW_Y, row_new);
    else
        view_env_row(m, shown, VIEW_BANK_ROW_Y, row_new);
}

/* the bank on the play page. Under each dial, twelve marks: the LFOs with an amount on what its knob holds in the
 * layer in hand (TONE, SPEED, GRIT, a FLOOR's FREQ, MOV, GRIT; in the second layer FREQ, GAIN and a BOW's RING and BOUNCE; in the third
 * the band's HP, POSITION, LP and a BOW's BRIGHT; in the fourth, a BOW's STRUCTURE and FEEDBACK, in the fifth its COMB, COMB FREQ, CUTOFF and RESONANCE; in the
 * fourth, a RUNGLER's, METAL's or FORMULA's four, by their own names (view_source_name); a BOW's TONE and GRIT are called PRESS and POINT), the
 * current one's turquoise while the LFO key is held. On a dial: the range the bank moves its value over, and its value
 * now, with what the bank adds */
static const char *const view_banked_name[PLAY_NBANKED] = {
    [PLAY_BANKED_FREQ] = "FREQ", [PLAY_BANKED_TONE] = "TONE", [PLAY_BANKED_STYLE] = "STYLE", [PLAY_BANKED_GRIT] = "GRIT", [PLAY_BANKED_SPEED] = "SPEED",
    [PLAY_BANKED_GAIN] = "GAIN", [PLAY_BANKED_HP] = "HP", [PLAY_BANKED_POS] = "POSITION",
    [PLAY_BANKED_LP] = "LP", [PLAY_BANKED_RING] = "RING", [PLAY_BANKED_BRIGHT] = "BRIGHT", [PLAY_BANKED_BOUNCE] = "BOUNCE",
    [PLAY_BANKED_STRUCTURE] = "STRUCT", [PLAY_BANKED_FEEDBACK] = "FEEDBACK", [PLAY_BANKED_COMB] = "COMB", [PLAY_BANKED_COMB_FREQ] = "COMB FREQ",
    [PLAY_BANKED_CUTOFF] = "CUTOFF", [PLAY_BANKED_RESONANCE] = "RESONANCE",
};
static const char *const view_bow_banked_name[PLAY_NBANKED] = { [PLAY_BANKED_TONE] = "PRESS", [PLAY_BANKED_GRIT] = "POINT" };
static void view_level_text(char *to, uint32_t level)   /* a level (or a send) in dB on the SQUARE curve: "OFF" at the bottom, "-12" at 64, "0" at 0 dB, "+12" up to "+24" (rounded: a place or two over 0 dB is "0") */
{
    if (!level)
        view_put(to, "OFF");
    else if (level > DRONE_FADER_UNITY)
        view_put_number(view_put(to, mixer_level_up_db(level) ? "+" : ""), mixer_level_up_db(level));
    else
        view_put_number(view_put(to, mixer_level_db(level) ? "-" : ""), mixer_level_db(level));
}
/* what panel_voice_knob gave: a knob's name, FREQ, GAIN, a BOW's SOURCE, a howl's value, a GLASS's cable's knob, a designed knob's (its design's name), or none; a RUNGLER's knob's is the style's */
static const char *view_play_name(int32_t knob, int kind, uint32_t style, const design_t *design)
{
    return knob < 0 ? "" : knob == PANEL_PLAY_FREQ ? "FREQ" : knob == PANEL_PLAY_GAIN ? "GAIN" : knob == PANEL_PLAY_BOW_SOURCE ? "SOURCE" : knob == PANEL_PLAY_VCA ? "VCA"
           : panel_play_howl(knob) >= 0 ? view_howl_name[panel_play_howl(knob)] : panel_play_fb(knob) >= 0 ? view_fb_name[panel_play_fb(knob)]
           : panel_play_design(knob) >= 0 ? (design && design->knob_name[panel_play_design(knob)] ? design->knob_name[panel_play_design(knob)] : "")
           : knob >= PLAY_SOURCE1 && knob <= PLAY_SOURCE4 ? view_source_name[view_source_of(style)][knob - PLAY_SOURCE1]
           : kind & PANEL_PLAY_BOW && view_bow_knob_name[knob] ? view_bow_knob_name[knob] : view_knob_name[knob];
}
static uint32_t view_play_gain(const view_model_t *m)   /* the selected voice's level: its channel's in the mixer */
{
    return mixer_fader_held(m->mixer[m->selected % DRONE_VOICES][MIXER_LEVEL]);
}
static uint32_t view_howl_pitch(const view_model_t *m)     /* the howl's PITCH in 1/128 semitone, 0 .. DRONE_HOWL_PITCH_TOP: no fine at the top */
{
    uint32_t whole = m->howl[DRONE_HOWL_PITCH] < drone_howl_spec[DRONE_HOWL_PITCH].top ? m->howl[DRONE_HOWL_PITCH] : drone_howl_spec[DRONE_HOWL_PITCH].top;
    return whole * 128u + (whole < drone_howl_spec[DRONE_HOWL_PITCH].top ? m->howl_fine & 127u : 0u);
}
/* a switch's value by the value it moves, as the page says it (local/voice_test/engine.c): a name of its own, a VCO's wave, a filter's type or an LFO's wave; a value with no
 * name here is its number, "1", "2" .. (Kevin, 2026-12-11: "value 1, value 2"; 2026-12-16: "don'T use percentage when it's discreet values for the knobs") */
static const char *view_switch_text(const view_model_t *m, int32_t slot)
{
    static const struct { uint16_t at; const char *text[5]; } named[] = {
        { (uint16_t)offsetof(drone_voice_controls_t, howl_invert), { "+", "- INVERTED" } }, { (uint16_t)offsetof(drone_voice_controls_t, howl_low_last), { "LP > FOLD", "FOLD > LP" } },
        { (uint16_t)offsetof(drone_voice_controls_t, pd_back), { "FORWARD", "BACKWARD" } }, { (uint16_t)offsetof(drone_voice_controls_t, mod_sync), { "SYNC OFF", "SYNC RATIO", "SYNC HARD" } },
        { (uint16_t)offsetof(drone_voice_controls_t, fb_invert), { "+", "- INVERTED" } },      /* a designed GLASS's Feedback Polarity and Filter, as its white keys 3 and 4 say them */
        { (uint16_t)offsetof(drone_voice_controls_t, fb_filter), { "FILTER OFF", "LADDER", "MS-20", "POLIVOKS", "WASP" } } };
    static const char *const number[8] = { "1", "2", "3", "4", "5", "6", "7", "8" };
    const uint32_t blocks = offsetof(drone_voice_controls_t, block), lfos = offsetof(drone_voice_controls_t, lfo);
    uint32_t state = design_switch_state(m->design, (uint32_t)slot, m->design_place, m->freq), n, at, value;
    int32_t target = design_switch_target(m->design, (uint32_t)slot);
    if (target < 0)
        return number[0];
    at = m->design->target[target].at, value = (uint32_t)m->design->target[target].low + state;
    for (n = 0; n < sizeof named / sizeof named[0]; n++)
        if (named[n].at == at && state < 5u && named[n].text[state])
            return named[n].text[state];
    if (at >= blocks && at < blocks + DRONE_SLOTS * sizeof(drone_block_controls_t)
        && (at - blocks) % sizeof(drone_block_controls_t) == offsetof(drone_block_controls_t, kind)) {     /* a block's kind: by the block's type in the voice's style */
        uint32_t type = style_list[m->style < STYLE_NSTYLE ? m->style : 0u].patch.block[(at - blocks) / sizeof(drone_block_controls_t)].type;
        if (type == DRONE_BLOCK_VCO && value < DRONE_NWAVE && view_wave_name[value])
            return view_wave_name[value];
        if (type == DRONE_BLOCK_VCF && value < DRONE_NFILTER)
            return panel_filter_name[value];
    }
    if (at >= lfos && at < lfos + DRONE_LFOS * DRONE_LFO_NPARAM && (at - lfos) % DRONE_LFO_NPARAM == DRONE_LFO_WAVE && value < DRONE_LFO_NWAVE)
        return view_lfo_wave_name[value];
    return number[state < 8u ? state : 7u];
}
static int view_design_switch(const view_model_t *m, int32_t slot)     /* the knob is a switch: its dial is on a value's stop (the nearest to its place: a click goes a stop), its line the value's name */
{
    return design_is_switch(m->design, (uint32_t)slot);
}
static uint32_t view_design_place(const view_model_t *m, int32_t slot)    /* a designed knob's place, held to 127 */
{
    return m->design_place[slot] < 127u ? m->design_place[slot] : 127u;
}
/* the selected voice's VCA level, 0 .. DRONE_VCA_TOP */
static uint32_t view_vca(const view_model_t *m)
{
    return m->vca_less < DRONE_VCA_TOP ? DRONE_VCA_TOP - m->vca_less : 0u;
}
/* the ENV key held on the play page (and not the LFO key, which goes first): the knobs are the shown envelope's cables */
static int view_env_amounts(const view_model_t *m)
{
    return m->env_held && !m->lfo_held;
}
/* the cables of what the play page's encoder holds in the layer in hand (as main.c's voice_cables): the VCA's, a GLASS's cable's knob's, a designed knob's (KNOB1 .. KNOB4: `encoder` is one of
 * them), what the bank moves of the voice (panel_voice_banked); 0: it takes none */
static const knob_mod_t *view_play_cables(const view_model_t *m, uint32_t encoder)
{
    int kind = panel_play_kind(m->style);
    int32_t knob = panel_voice_knob(encoder, m->layer, kind, m->design), banked = panel_voice_banked(encoder, m->layer, kind, m->design);
    if (knob == PANEL_PLAY_VCA)
        return m->vca_mod;
    if (panel_play_fb(knob) >= 0)
        return m->fb_mod[panel_play_fb(knob)];
    if (panel_banked_design(banked) >= 0)
        return encoder >= PANEL_ENC_VALUES && encoder < PANEL_ENC_VALUES + 4u ? m->design_mod[encoder - PANEL_ENC_VALUES] : 0;
    return banked >= 0 && banked < PLAY_NBANKED ? m->banked_mod[banked] : 0;
}
/* a GLASS's cable's knob `k` (DRONE_FB_KNOB_...) of the selected voice, held to its top: TIME in 1/16 frame, 0 .. DRONE_FB_TIME_TOP, the others 0 .. their top */
static uint32_t view_fb_value(const view_model_t *m, uint32_t k)
{
    uint32_t value = k == DRONE_FB_KNOB_TIME ? m->fb_time : k == DRONE_FB_KNOB_CUTOFF ? m->fb_cutoff : k == DRONE_FB_KNOB_RESONANCE ? m->fb_resonance
                   : k == DRONE_FB_KNOB_FILTER ? m->fb_filter : m->fb_polarity;
    uint32_t top = k == DRONE_FB_KNOB_TIME ? DRONE_FB_TIME_TOP : drone_fb_knob_spec[k < DRONE_FB_NKNOB ? k : DRONE_FB_KNOB_POLARITY].top;
    return value < top ? value : top;
}
/* CUTOFF or RESONANCE with FILTER OFF: it does nothing (as POSITION with no band-pass), its value kept */
static int view_fb_idle(const view_model_t *m, uint32_t k)
{
    return (k == DRONE_FB_KNOB_CUTOFF || k == DRONE_FB_KNOB_RESONANCE) && view_fb_value(m, DRONE_FB_KNOB_FILTER) == DRONE_FB_FILTER_OFF;
}
/* its dial: its value, and the range its cables move it over (the LFOs and the envelopes, their whole range each way); the LFO key or the ENV key held, in turquoise. TIME's dial is in whole
 * frames (0 .. 256, its value in 1/256 frame: its 1/16 times 16) and its cables' reach 255 frames, not 255 15/16: the envelopes' term of view_moved_cables stays in 32 bits */
static view_dial_t view_fb_dial(const view_model_t *m, uint32_t k)
{
    static const view_dial_t idle = { VIEW_NO_DOT, 1, 0, VIEW_NO_DOT, VIEW_DIM };       /* FILTER OFF: CUTOFF and RESONANCE dim, no line, no arc */
    int time = k == DRONE_FB_KNOB_TIME;
    view_moved_t moved = view_moved_cables(m, m->fb_mod[k], time ? 255 : (int32_t)drone_fb_knob_reach[k], view_held_from(m, 0));
    if (view_fb_idle(m, k))
        return idle;
    return view_dial_of((int32_t)view_fb_value(m, k) * (time ? 16 : 256), &moved, time ? 256u : drone_fb_knob_spec[k].top, view_held_from(m, 0) ? VIEW_TURQUOISE : VIEW_YELLOW);
}
/* the VCA's dial: its level, and the range its cables move it over (the LFOs and the envelopes); the LFO key or the ENV key held, in turquoise */
static view_dial_t view_vca_dial(const view_model_t *m)
{
    view_moved_t moved = view_moved_cables(m, m->vca_mod, (int32_t)DRONE_VCA_TOP, view_held_from(m, 0));
    return view_dial_of((int32_t)view_vca(m) * 256, &moved, DRONE_VCA_TOP, view_held_from(m, 0) ? VIEW_TURQUOISE : VIEW_YELLOW);
}
/* the GAIN's cables on its dial (T-032 part 1): `moved` holds what they add to the engine's fader place (1/256 of a place: 127 places each way at an amount of 100), from the place the knob's
 * `level` gives it (mixer_level_engine_q8), up to drone_fader_room; each is made what it adds to the knob's place, at the knob's place of where the engine is taken (mixer_level_place_q8):
 * under 0 dB the SQUARE curve's places, not the fader's */
static void view_gain_moved(uint32_t level, view_moved_t *moved)
{
    int32_t at = (int32_t)mixer_level_engine_q8(level), room = (int32_t)drone_fader_room(level) * 256, place = (int32_t)level * 256;
    int32_t *end[3] = { &moved->low, &moved->high, &moved->now };
    uint32_t n;
    for (n = 0; n < 3u; n++) {
        int32_t to = at + *end[n];
        *end[n] = (int32_t)mixer_level_place_q8(to > room ? room : to) - place;
    }
}
static view_dial_t view_play_dial(const view_model_t *m, uint32_t n, int kind)
{
    int32_t knob = panel_voice_knob(PANEL_ENC_VALUES + n, m->layer, kind, m->design), banked = panel_voice_banked(PANEL_ENC_VALUES + n, m->layer, kind, m->design);
    int32_t howl = panel_play_howl(knob), slot = panel_play_design(knob);
    uint32_t low, high;                         /* the FREQ knob's range: a design's own (Kevin's D19), else the whole */
    uint32_t top, freq;
    int32_t value;
    panel_freq_range(m->design, &low, &high);
    freq = m->freq < low ? low : m->freq > high ? high : m->freq;
    top = knob == PANEL_PLAY_FREQ ? high - low : knob == PANEL_PLAY_GAIN ? DRONE_FADER_TOP : knob >= 0 && knob < PLAY_NKNOB ? play_knob_spec[knob].top
        : howl >= 0 ? drone_howl_spec[howl].top : 127u;
    value = knob == PANEL_PLAY_FREQ ? (m->design ? (int32_t)(freq - low) : (int32_t)m->freq) * 256 : knob == PANEL_PLAY_GAIN ? (int32_t)view_play_gain(m) * 256
                  : howl == DRONE_HOWL_PITCH ? (int32_t)view_howl_pitch(m) * 2     /* the dial's 1/256 of a semitone: its fine place is shown too */
                  : slot >= 0 && view_design_switch(m, slot) ? design_stepped(m->design, (uint32_t)slot, view_design_place(m, slot), 0) * 256
                  : slot >= 0 ? (int32_t)view_design_place(m, slot) * 256
                  : howl >= 0 ? (int32_t)(m->howl[howl] < top ? m->howl[howl] : top) * 256 : knob < 0 || knob >= PLAY_NKNOB ? 0 : (m->knob[knob] & 127) * 256;    /* the VCA's: view_vca_dial */
    view_dial_t none = { VIEW_NO_DOT, 1, 0, VIEW_NO_DOT, VIEW_YELLOW };
    view_moved_t moved;
    if (knob < 0)
        return none;
    if (knob == PLAY_POS && !drone_band_pass(m->knob[PLAY_HP] & 127u, m->knob[PLAY_LP] & 127u)) {
        view_dial_t off = { VIEW_NO_DOT, 1, 0, VIEW_NO_DOT, VIEW_DIM };      /* POSITION with no band-pass does nothing (Kevin, 2026-12-10): a dim knob, no line, no arc */
        return off;
    }
    if (knob == PANEL_PLAY_VCA)
        return view_vca_dial(m);
    if (panel_play_fb(knob) >= 0)
        return view_fb_dial(m, (uint32_t)panel_play_fb(knob));
    if (panel_banked_design(banked) >= 0) {     /* a designed knob: the range its cables move it over (its whole travel each way at 100, as any knob), the LFO key or the ENV key held in turquoise */
        moved = view_moved_cables(m, m->design_mod[n & 3u], (int32_t)top, view_held_from(m, 0));
        return view_dial_of(value, &moved, top, view_held_from(m, 0) ? VIEW_TURQUOISE : VIEW_YELLOW);
    }
    if (banked < 0)                             /* it holds nothing */
        return view_dial_of(value, 0, top, VIEW_YELLOW);
    /* the range its cables move it over; the LFO key or the ENV key held: in turquoise, the range the current LFO or envelope alone moves it over.
     * A knob: as if it went its whole range each way (127). The FREQ: an octave each
     * way, in 1/256 of a semitone, and its dial is in 1/128 of one. The GAIN: 127 of the engine's fader places each way as well, but not over what drone_fader_room allows: 0 dB, or its knob when
     * that is higher; the dial shows them at the knob's places of where the engine is taken (view_gain_moved) */
    moved = view_moved_cables(m, m->banked_mod[banked], knob == PANEL_PLAY_FREQ ? drone_banked_reach[DRONE_BANKED_PITCH] : knob == PANEL_PLAY_GAIN ? (int32_t)DRONE_FADER_UNITY : (int32_t)top,
                              view_held_from(m, 0));
    if (knob == PANEL_PLAY_FREQ) {
        moved.low *= 128;
        moved.high *= 128;
        moved.now *= 128;
    } else if (knob == PANEL_PLAY_GAIN) {
        view_gain_moved(view_play_gain(m), &moved);
    }
    return view_dial_of(value, &moved, top, view_held_from(m, 0) ? VIEW_TURQUOISE : VIEW_YELLOW);
}
/* the LFO key or the ENV key held: the value line is the knob's name and the current LFO's or envelope's amount on it, "TONE +38", a designed knob's "MOV +40", the VCA's "VCA +38", and
 * "TONE 3 MAX" when the knob has its three cables and none of that source (knob.h: a turn is refused) */
static void view_amount_line_text(char *to, const view_model_t *m)
{
    int kind = panel_play_kind(m->style);
    int32_t knob = panel_voice_knob(m->amount_touched, m->layer, kind, m->design), banked = panel_voice_banked(m->amount_touched, m->layer, kind, m->design);
    const knob_mod_t *mod = view_play_cables(m, m->amount_touched);
    *to = 0;
    if (!mod)
        return;
    view_cable_text(to, knob == PANEL_PLAY_VCA ? "VCA" : panel_play_fb(knob) >= 0 ? view_fb_full_name[panel_play_fb(knob)]
                        : panel_play_design(knob) >= 0 ? view_play_name(knob, kind, m->style, m->design)
                        : banked >= PLAY_BANKED_SOURCE1 && banked <= PLAY_BANKED_SOURCE4 ? view_source_name[view_source_of(m->style)][banked - PLAY_BANKED_SOURCE1]
                        : kind & PANEL_PLAY_BOW && view_bow_banked_name[banked] ? view_bow_banked_name[banked] : view_banked_name[banked],
                    mod, view_line_from(m, 0));
}
/* the value line: the name and the value of the knob turned last, "TONE 50%", "SPEED X1.5", a designed knob's "MOV 50%" (its place in percent: it moves more than one value); the FREQ in hertz, "FREQ 92.5"; the
 * GAIN as the mixer has the level, in dB, "GAIN -12"; the STYLE that ALGORITHM is on, its name alone, "GROWL": the
 * line has no room for the two. The STYLE has no dial: this line alone shows where ALGORITHM is and, with the LFO
 * key held, an LFO's amount onto it; the top line has the style the voice sounds in now */
static void view_band_cuts(const view_model_t *m, int lfos, int32_t *cut);
/* a band knob's value: what it sets, not its place. HP and LP: the cut's frequency, "170 HZ", "3.5 KHZ", or "OFF"
 * with no cut; POSITION: the band it puts the two at, "170-3.5K", or "OFF" with no band-pass */
static void view_band_text(char *to, const view_model_t *m, int32_t knob)
{
    int32_t cut[2];
    char hz[2][8];
    int n;
    view_band_cuts(m, 0, cut);
    for (n = 0; n < 2; n++)
        if (n ? cut[1] == DRONE_BAND_TOP : !cut[0])
            view_put(hz[n], "OFF");
        else
            view_hz_text(hz[n], view_place_hz(cut[n]));
    if (knob == PLAY_POS && !drone_band_pass(m->knob[PLAY_HP] & 127u, m->knob[PLAY_LP] & 127u)) {
        view_put(to, "OFF");                    /* no band-pass: POSITION does nothing */
        return;
    }
    if (knob == PLAY_POS) {
        view_put(view_put(view_put(to, hz[0]), "-"), hz[1]);
        return;
    }
    n = knob == PLAY_LP;
    to = view_put(to, hz[n]);
    if (to[-1] == 'K')                          /* "3.5K" is "3.5 KHZ" */
        view_put(to - 1, " KHZ");
    else if (to[-1] != 'F')
        view_put(to, " HZ");
}
/* a BOW's BRIGHT in hertz: drone.h's bridge low-pass, 500 Hz * 24 ^ (value / 127) */
static const uint16_t view_bright_hz[128] = {
    500, 513, 526, 539, 553, 567, 581, 596, 611, 626, 642, 658, 675, 692, 710, 728,
    746, 765, 784, 804, 825, 846, 867, 889, 912, 935, 958, 983, 1008, 1033, 1059, 1086,
    1114, 1142, 1171, 1200, 1231, 1262, 1294, 1327, 1360, 1395, 1430, 1467, 1504, 1542, 1581, 1621,
    1662, 1704, 1747, 1792, 1837, 1883, 1931, 1980, 2030, 2082, 2135, 2189, 2244, 2301, 2359, 2419,
    2480, 2543, 2608, 2674, 2741, 2811, 2882, 2955, 3030, 3107, 3186, 3266, 3349, 3434, 3521, 3610,
    3702, 3795, 3892, 3990, 4091, 4195, 4301, 4410, 4522, 4637, 4754, 4875, 4998, 5125, 5255, 5388,
    5524, 5664, 5808, 5955, 6106, 6261, 6419, 6582, 6749, 6920, 7095, 7275, 7459, 7648, 7842, 8041,
    8244, 8453, 8668, 8887, 9112, 9343, 9580, 9823, 10072, 10327, 10589, 10857, 11132, 11414, 11703, 12000,
};
/* a BOW's POINT: how far from the bridge the bow touches, in percent of the string, "12%" (an eighth: half down, so it does not read 13) */
static void view_point_text(char *to, uint32_t value)
{
    view_put(view_put_number(to, ((uint32_t)drone_string_point_q16[value > 127u ? 127u : value] * 100u + 32767u) >> 16), "%");
}
/* a BOW's PRESS: the force of the bow on the string, "PRESS 50%" (0 at 32, all of it at 127); under 32 the bow is in the air, and the line says how high, "AIR 60%"
 * (the top is 100). The engine's own arm (drone_string_arm): -1 .. 0 the air, 0 .. 1 the force */
static void view_press_text(char *to, uint32_t value)
{
    int32_t arm = drone_string_arm((int32_t)(value > 127u ? 127u : value) * 256);
    if (arm < 0)
        view_percent_text(view_put(to, "AIR "), (uint32_t)((-arm * 100 + (1 << 23)) >> 24), 100u);
    else
        view_percent_text(view_put(to, "PRESS "), (uint32_t)((arm * 100 + (1 << 23)) >> 24), 100u);
}
/* a BOW's STRUCTURE: the second partial as a multiple of the pitch, "2ND X2.53" (the engine's table: 2.00 in tune, a bell above, a gong below) */
static void view_structure_text(char *to, uint32_t value)
{
    uint32_t hundredths = ((uint32_t)drone_string_structure_second_q12[value > 127u ? 127u : value] * 100u + 2048u) >> 12;
    to = view_put_number(view_put(to, "2ND X"), hundredths / 100u);
    *to++ = '.';
    if (hundredths % 100u < 10u)
        *to++ = '0';
    view_put_number(to, hundredths % 100u);
}
/* a frequency with its unit, "262 HZ", "1.2 KHZ" */
static void view_hz_unit_text(char *to, uint32_t hz)
{
    view_hz_text(to, hz);
    while (*to)
        to++;
    if (to[-1] == 'K')
        view_put(to - 1, " KHZ");
    else
        view_put(to, " HZ");
}
static void view_hz10_text(char *to, uint32_t hz10);
/* a rate from tenths of a hertz, with its unit: "0.2 HZ", "20.7 HZ", "207 HZ", "2.0 KHZ" */
static void view_rate_hz10_text(char *to, uint32_t hz10)
{
    if (hz10 < 10000u)
        view_hz10_text(to, hz10);
    else
        view_hz_unit_text(to, (hz10 + 5u) / 10u);
}
/* a BOW's loop's knob (PLAY_FEEDBACK .. PLAY_RESONANCE) on the value line, its name and what it sets: "FEEDBACK 100%" (with SELF as its SOURCE, `voice` 0, the feedback cable's law: 64 is as loud as
 * it came, 127 nearly twice; with a voice, 0 to 100 % of that voice's sound), "COMB 80%" (of its top, peaks of 24 dB), "COMB FREQ 262 HZ" (the engine's comb delay at 44118 frames a second), "CUTOFF 520 HZ" or "CUTOFF OFF" (no cut,
 * at its top), "RESONANCE 3 DB" (the height of its peak, as the FILT page's: -3 .. 22) */
static void view_loop_text(char *to, int32_t knob, uint32_t value, uint32_t voice)
{
    value = value > 127u ? 127u : value;
    if (knob == PLAY_FEEDBACK) {
        view_percent_text(view_put(to, "FEEDBACK "), value, voice ? 127u : 64u);
    } else if (knob == PLAY_COMB) {
        view_percent_text(view_put(to, "COMB "), value, 127u);
    } else if (knob == PLAY_COMB_FREQ) {
        uint32_t delay = (uint32_t)drone_comb_delay[value];
        view_hz_unit_text(view_put(to, "COMB FREQ "), (44118u * 65536u + delay / 2u) / delay);
    } else if (knob == PLAY_CUTOFF) {
        to = view_put(to, "CUTOFF ");
        if (value == 127u)
            view_put(to, "OFF");
        else
            view_hz_unit_text(to, view_place_hz((int32_t)value * 256));
    } else {
        int32_t peak = (int32_t)value * 25 / 127 - 3;
        to = view_put(to, "RESONANCE ");
        if (peak < 0)
            *to++ = '-';
        view_put(view_put_number(to, (uint32_t)(peak < 0 ? -peak : peak)), " DB");
    }
}
/* a RUNGLER's, METAL's or FORMULA's SOURCE knob `n` at `value` on the value line, its name and what it sets, as the engine says it (x_shown): RUNGLER's RATE in hertz,
 * "RATE 20.7 HZ"; its RUNG in semitones, how far a full rung bends A and B, "RUNG 18.1 ST" ("RUNG OFF" at 0); LOOP and XOR in percent. METAL's SHAPE, "SHAPE STRING", "SHAPE BAR"
 * and "SHAPE BELL" at its three places (0, 64, 127) and the part of the way from the string to the bell between, "SHAPE 25%"; RING to -60 dB, "RING 3.0 S"; DUST in hits a
 * second, "DUST 42.4 HZ"; HIT in percent. FORMULA's FORM: the formula's own text alone, "t*(t>>A|t>>B)" (it has no room for its name); A and B, 0 .. 15, "A 10"; LOOP in
 * steps of t, "LOOP 65536", or "LOOP ENDLESS" */
static void view_source_text(char *to, uint32_t style, uint32_t n, uint32_t value)
{
    char *at = view_put(view_put(to, view_source_name[view_source_of(style)][n % DRONE_SOURCE_NCTL]), " ");
    int32_t shown;
    value = value > 127u ? 127u : value;
    if (style == STYLE_METAL) {
        shown = metal_shown(n, value);
        if (n == METAL_SHAPE)
            view_put(at, value == 0u ? "STRING" : value == 64u ? "BAR" : value == 127u ? "BELL" : "");      /* metal_mix's three places */
        if (n == METAL_SHAPE && !*at)
            view_put(view_put_number(at, (uint32_t)shown), "%");
        else if (n == METAL_RING)
            view_time_text(at, (uint32_t)shown);
        else if (n == METAL_DUST)
            view_rate_hz10_text(at, (uint32_t)shown);
        else if (n == METAL_HIT)
            view_put(view_put_number(at, (uint32_t)shown), "%");
    } else if (style == STYLE_FORMULA) {
        shown = formula_shown(n, value);
        if (n == FORMULA_WHICH)
            view_put(to, formula_text((uint32_t)shown));
        else if (n == FORMULA_LOOP && !shown)
            view_put(at, "ENDLESS");
        else
            view_put_number(at, (uint32_t)shown);
    } else {
        shown = rungler_shown(n, value);
        if (n == RUNGLER_RATE) {
            view_rate_hz10_text(at, ((uint32_t)shown + 50u) / 100u);      /* millihertz to tenths */
        } else if (n == RUNGLER_RUNG && !shown) {
            view_put(at, "OFF");
        } else if (n == RUNGLER_RUNG) {
            uint32_t tenths = ((uint32_t)shown + 5u) / 10u;             /* cents to tenths of a semitone */
            at = view_put_number(at, tenths / 10u);
            *at++ = '.';
            view_put(view_put_number(at, tenths % 10u), " ST");
        } else {
            view_put(view_put_number(at, (uint32_t)shown), "%");
        }
    }
}
/* the voice a BOW's SOURCE is, 1 .. DRONE_VOICES (OP1 .. OP5), or 0: SELF. The engine takes the voice's own number, or one past the last voice, as SELF, and so does this */
static uint32_t view_bow_voice(const view_model_t *m)
{
    uint32_t voice = m->bow_source;
    return voice > DRONE_VOICES || voice == m->selected % DRONE_VOICES + 1u ? 0u : voice;
}
static void view_bow_source_text(char *to, const view_model_t *m)      /* "SELF" or "OP2" */
{
    uint32_t voice = view_bow_voice(m);
    if (!voice)
        view_put(to, "SELF");
    else
        view_put_number(view_put(to, "OP"), voice);
}
/* a howl's value `n` (DRONE_HOWL_...) at `value` on the value line, its name and what it sets: "MIX OFF" (0: no howl) or "MIX 50%"; "PITCH +12 ST" (from the voice's FREQ, -24 .. +24,
 * "PITCH 0 ST" on it; `fine`, the 1/128 semitone above a whole one, is for PITCH alone, and none at its top: between two semitones, hundredths of one from the nearest, "PITCH +7.25 ST",
 * "PITCH -0.50 ST", the sign that of the way from the voice's FREQ); "FEEDBACK 90%" (the percent itself: over 100 it sings on); "DETUNE OFF" or "DETUNE +20 CENTS" (the second read, 0.4 .. 50 cents higher); "CUTOFF 2.0 KHZ" (the
 * filters' law); "RESONANCE 50%"; "FOLD OFF" or "FOLD X5.0" (how many times higher the wave goes before it is folded back) */
static void view_semitones_text(char *to, int32_t away)     /* `away` from the voice's FREQ, in 1/128 semitone: "+12 ST", "0 ST", "-0.50 ST" (see view_howl_text) */
{
    uint32_t whole = (uint32_t)(away < 0 ? -away : away) / 128u, part = (uint32_t)(away < 0 ? -away : away) % 128u, hundredths = (part * 100u + 64u) / 128u;
    to = view_put(to, away > 0 ? "+" : away < 0 ? "-" : "");
    to = view_put_number(to, whole);
    if (part) {                                 /* never a round up to a whole semitone: 127 / 128 is 99 hundredths */
        to = view_put(to, ".");
        to = view_put_number(view_put(to, hundredths < 10u ? "0" : ""), hundredths);
    }
    view_put(to, " ST");
}
static void view_howl_text(char *to, uint32_t n, uint32_t value, uint32_t fine)
{
    static const char *const name[DRONE_HOWL_NPARAM] = { "MIX ", "PITCH ", "FEEDBACK ", "DETUNE ", "CUTOFF ", "RESONANCE ", "FOLD " };
    n = n < DRONE_HOWL_NPARAM ? n : DRONE_HOWL_MIX;
    value = value > drone_howl_spec[n].top ? drone_howl_spec[n].top : value;
    to = view_put(to, name[n]);
    if (!value && (n == DRONE_HOWL_MIX || n == DRONE_HOWL_DETUNE || n == DRONE_HOWL_FOLD)) {
        view_put(to, "OFF");
    } else if (n == DRONE_HOWL_PITCH) {
        view_semitones_text(to, ((int32_t)value - DRONE_HOWL_PITCH_MIDDLE) * 128 + (int32_t)(value < drone_howl_spec[n].top ? fine & 127u : 0u));     /* from the voice's FREQ, in 1/128 semitone */
    } else if (n == DRONE_HOWL_FEEDBACK) {
        view_put(view_put_number(to, value), "%");
    } else if (n == DRONE_HOWL_DETUNE) {
        view_put(view_put_number(view_put(to, "+"), (value * 50u + 63u) / 127u), " CENTS");
    } else if (n == DRONE_HOWL_CUTOFF) {
        view_hz_unit_text(to, view_cutoff_hz(value));
    } else if (n == DRONE_HOWL_FOLD) {          /* as drone_folded: 1 + value / 16 times, in tenths */
        uint32_t tenths = ((16u + value) * 10u + 8u) / 16u;
        view_put_number(view_put(view_put_number(view_put(to, "X"), tenths / 10u), "."), tenths % 10u);
    } else {
        view_percent_text(to, value, 127u);
    }
}
/* a GLASS's cable's knob `k` on the value line: "TIME 0.73 MS", its real time, (16 + TIME / 16) frames at 44118 a second, two decimals on a whole frame and three between two, so that each fine step
 * has a line of its own ("TIME 0.727 MS"); "FILTER OFF" or the filter's name, "FILTER WASP"; "CUTOFF 2.0 KHZ" and "RESONANCE 50%", as the howl's (view_howl_text); POLARITY its value's name alone,
 * "+" or "- INVERTED", as Macro Craft's Loop Polarity (view_switch_text) */
static void view_fb_text(char *to, uint32_t k, uint32_t value)
{
    if (k == DRONE_FB_KNOB_TIME) {              /* 1/44118 s a frame: 31250 / 22059 us a sixteenth; (256 + 4095) * 31250 is under 2^32 */
        uint32_t us = ((256u + value) * 31250u + 11029u) / 22059u, fine = value % DRONE_FB_FINE != 0u;
        uint32_t shown = fine ? us : (us + 5u) / 10u, scale = fine ? 1000u : 100u, part = shown % scale;
        to = view_put(view_put_number(view_put(to, "TIME "), shown / scale), ".");
        to = view_put(to, part < scale / 10u ? "0" : "");
        to = view_put(to, fine && part < 10u ? "0" : "");
        view_put(view_put_number(to, part), " MS");
    } else if (k == DRONE_FB_KNOB_FILTER) {
        view_put(view_put(to, "FILTER "), value == DRONE_FB_FILTER_OFF ? "OFF" : panel_filter_name[(value - DRONE_FB_FILTER_OF(0u)) % DRONE_NFILTER]);
    } else if (k == DRONE_FB_KNOB_CUTOFF) {
        view_howl_text(to, DRONE_HOWL_CUTOFF, value, 0);
    } else if (k == DRONE_FB_KNOB_RESONANCE) {
        view_howl_text(to, DRONE_HOWL_RESONANCE, value, 0);
    } else {
        view_put(to, value ? "- INVERTED" : "+");
    }
}
static void view_play_value_text(char *to, const view_model_t *m, int32_t touched)
{
    int bow = m->style == STYLE_BOW;            /* the voice's style now: its TONE is PRESS, its GRIT is POINT, and it has RING and BRIGHT */
    int kind = panel_play_kind(m->style);
    char *value = view_put(view_put(to, view_play_name(touched, kind, m->style, m->design)), " ");
    if (touched >= PLAY_SOURCE1 && touched <= PLAY_SOURCE4 && style_source(m->style)) {
        view_source_text(to, m->style, (uint32_t)(touched - PLAY_SOURCE1), m->knob[touched]);
    } else if (panel_play_design(touched) >= 0 && view_design_switch(m, panel_play_design(touched))) {
        view_put(to, view_switch_text(m, panel_play_design(touched)));      /* "FOLD > LP": the value's name, no knob name, no percent */
    } else if (panel_play_design(touched) >= 0) {
        view_percent_text(value, view_design_place(m, panel_play_design(touched)), 127u);     /* "MOV 50%" */
    } else if (panel_play_howl(touched) == DRONE_HOWL_MIX && m->howl[DRONE_HOWL_MIX] && m->howl_full) {
        view_put(to, "MIX FULL: 2 LOOPS");      /* its MIX is up, but the two howls are other voices': it has none */
    } else if (panel_play_howl(touched) >= 0) {
        view_howl_text(to, (uint32_t)panel_play_howl(touched), m->howl[panel_play_howl(touched)], m->howl_fine);
    } else if (panel_play_fb(touched) >= 0) {
        if (view_fb_idle(m, (uint32_t)panel_play_fb(touched)))     /* "CUTOFF OFF", "RESONANCE OFF": with FILTER OFF they do nothing */
            view_put(view_put(view_put(to, view_fb_full_name[panel_play_fb(touched)]), " "), "OFF");
        else
            view_fb_text(to, (uint32_t)panel_play_fb(touched), view_fb_value(m, (uint32_t)panel_play_fb(touched)));
    } else if (touched == PLAY_STYLE) {
        view_put(to, style_list[m->knob[PLAY_STYLE] < STYLE_NSTYLE ? m->knob[PLAY_STYLE] : STYLE_NSTYLE - 1u].name);
    } else if (touched == PANEL_PLAY_FREQ) {
        view_freq_text(value, m->freq);         /* "92.5 HZ": the line has no room for the unit */
        while (*value && *value != ' ')
            value++;
        *value = 0;
    } else if (touched == PANEL_PLAY_GAIN) {
        view_level_text(value, view_play_gain(m));
    } else if (touched == PANEL_PLAY_VCA) {
        view_put(view_put_number(value, view_vca(m)), "%");    /* "VCA 100%" */
    } else if (touched == PANEL_PLAY_BOW_SOURCE) {
        view_bow_source_text(value, m);         /* "SOURCE SELF", "SOURCE OP2" */
    } else if (touched == PLAY_HP || touched == PLAY_POS || touched == PLAY_LP) {
        view_band_text(value, m, touched);
    } else if (bow && touched == PLAY_TONE) {
        view_press_text(to, m->knob[PLAY_TONE]);
    } else if (bow && touched == PLAY_STRUCTURE) {
        view_structure_text(to, m->knob[PLAY_STRUCTURE]);
    } else if (bow && touched >= PLAY_FEEDBACK && touched <= PLAY_RESONANCE) {
        view_loop_text(to, touched, m->knob[touched], view_bow_voice(m));
    } else if (bow && touched == PLAY_GRIT) {
        view_point_text(value, m->knob[PLAY_GRIT]);
    } else if (bow && touched == PLAY_RING) {
        view_time_text(value, drone_string_ring_ms[m->knob[PLAY_RING] & 127u]);
    } else if (bow && touched == PLAY_BRIGHT) {
        view_hz_text(value, view_bright_hz[m->knob[PLAY_BRIGHT] & 127u]);
    } else if (touched == PLAY_TONE || touched == PLAY_GRIT || (bow && (touched == PLAY_SPEED || touched == PLAY_BOUNCE))) {
        view_percent_text(value, m->knob[touched] & 127u, 127u);    /* each moves more than one value, and a style's own: a part of the whole knob; a BOW's SPEED and BOUNCE */
    } else if (touched == PLAY_SPEED) {
        view_speed_text(value, m->knob[PLAY_SPEED]);
    } else {
        *to = 0;
    }
}

/* the band's graph: how far down each frequency comes out of it, 20 Hz at the left to 20 kHz at the right (as its
 * knobs' 127 steps), 0 dB at the top to 48 dB down at the bottom; dim dashes at 100 Hz, 1 kHz and 10 kHz. In yellow
 * the band as the knobs put it, what the hand sets; in lilac under it the band now, where the LFOs move it (as the
 * engine took them last) */
#define VIEW_GRAPH_TOP 6                /* 0 dB, in the canvas; a pixel a dB down from there */
/* a four-pole cut's way down (drone_band), in 1/4 dB, from 8 steps before it to 34 after: 10 log10(1 + 2^(8 octaves)),
 * 1000^(1/127) a step */
static const uint8_t view_cut_down[43] = {
    1, 1, 1, 2, 3, 4, 6, 9, 12, 16, 21, 27, 33, 40, 47, 54, 61, 68, 76, 83, 91, 98,
    106, 113, 121, 129, 136, 144, 151, 159, 166, 174, 181, 189, 197, 204, 212, 219, 227, 234, 242, 249, 255,
};
static int32_t view_cut_down_at(int32_t past_q8)        /* so many steps past the cut, in 1/256 of a step */
{
    int32_t at = past_q8 + 8 * 256, step = at >> 8, part = at & 255;
    if (at < 0)
        return 0;
    if (step >= 42)
        return view_cut_down[42];
    return view_cut_down[step] + (((view_cut_down[step + 1] - view_cut_down[step]) * part) >> 8);
}
/* the band's cuts (drone_band_places): as the knobs put them, or with `lfos` with what the LFOs add, as drone_band */
static void view_band_cuts(const view_model_t *m, int lfos, int32_t *cut)
{
    static const uint8_t knob[3] = { PLAY_HP, PLAY_POS, PLAY_LP }, banked[3] = { PLAY_BANKED_HP, PLAY_BANKED_POS, PLAY_BANKED_LP };
    static const uint8_t reach[3] = { DRONE_BANKED_BAND_LOW, DRONE_BANKED_BAND_SHIFT, DRONE_BANKED_BAND_HIGH };
    int32_t at[3];
    uint32_t i;
    for (i = 0; i < 3u; i++)
        at[i] = drone_moved_q8(&drone_band_spec, m->knob[knob[i]] & 127u,
                               lfos ? view_moved_cables(m, m->banked_mod[banked[i]], drone_banked_reach[reach[i]], 0).now : 0);
    drone_band_places(at[0], at[2], drone_band_shift_of(at[1] - PLAY_KNOB_MIDDLE * 256, m->knob[PLAY_HP] & 127u, m->knob[PLAY_LP] & 127u), cut);
}
static void view_band_curve(const int32_t *cut, uint8_t ink)
{
    int32_t x, y, before = 0;
    for (x = 1; x < 223; x++) {
        int32_t at = (x - 1) * DRONE_BAND_TOP / 221;
        int32_t down = (cut[0] > 0 ? view_cut_down_at(cut[0] - at) : 0) + (cut[1] < DRONE_BAND_TOP ? view_cut_down_at(at - cut[1]) : 0);
        y = VIEW_GRAPH_TOP + (down > 4 * 52 ? 52 : down / 4);
        if (x == 1)
            before = y;
        view_canvas_rect(x, y < before ? y : before, 1, (y < before ? before - y : y - before) + 2, ink);
        before = y;
    }
}
static void view_band_graph(const view_model_t *m)
{
    static const uint8_t decade_x[3] = { 52, 126, 200 };
    int32_t hand[2], now[2], y, i;
    view_band_cuts(m, 0, hand);
    view_band_cuts(m, 1, now);
    view_canvas_start(224, 62, 1, VIEW_INK_DIM);
    for (i = 0; i < 3; i++)
        for (y = 2; y < 60; y += 8)
            view_canvas_rect(decade_x[i], y, 1, 4, VIEW_INK_DIM);
    if (hand[0] != now[0] || hand[1] != now[1])
        view_band_curve(now, VIEW_INK_LILAC);
    view_band_curve(hand, VIEW_INK_YELLOW);
    view_canvas_send(8, 30);
}
static int view_band_new(const view_model_t *m, const view_model_t *shown)     /* the graph is not as it was drawn */
{
    int32_t cut[4][2];
    view_band_cuts(m, 0, cut[0]);
    view_band_cuts(m, 1, cut[1]);
    view_band_cuts(shown, 0, cut[2]);
    view_band_cuts(shown, 1, cut[3]);
    return !view_same(cut[0], cut[2], sizeof cut[0] * 2);
}

/* ---- a BOW's fifth layer: what its own loop lets through, in the sound's place ----
 * How loud each frequency comes back through the comb (COMB, COMB FREQ) and the low-pass (CUTOFF, RESONANCE), 20 Hz at the left to 20 kHz at the right (the band graph's
 * axis), 0 dB at VIEW_LOOP_ZERO and 0.8 pixel a dB. The comb y = x + g y[n - D] is 1 / (1 - 2 g cos(2 pi f D) + g^2) in power: a tooth of 1 / (1 - g) at each multiple of
 * its frequency; a column shows the least and the most of it over the frequencies it covers, and where a column covers most of a tooth or more, their mean, 1 / (1 - g^2).
 * The low-pass is the DJ filter's law (view_cut_db4). Dim dashes at 100 Hz, 1 kHz, 10 kHz and at 0 dB; lilac dots at the voice's FREQ and its multiples, the partials the loop
 * takes back. In yellow the loop as the knobs set it; in lilac under it the loop now, as the LFOs move it (as the engine took them last). Whole numbers, a table for the log */
#define VIEW_LOOP_ZERO 26               /* 0 dB, in the canvas */
#define VIEW_LOOP_LOW 58                /* the lowest the curve goes: 40 dB down */
#define VIEW_LOOP_COLS 222              /* the canvas's columns inside its frame, 1 .. 222 */
static int32_t view_log2_q12(uint32_t x)        /* log2(x), 1/4096: drone_log_q12's, from any x of 1 or more */
{
    int32_t shift = 0;
    for (; x > 0x7FFFFu; x >>= 1)
        shift++;
    return drone_log_q12(x) + shift * 4096;
}
static int32_t view_power_db4(uint32_t den_q28)   /* -10 log10 of a power's divisor (in 1/2^28), in 1/4 dB: 12.04 times its log2 */
{
    int32_t l = view_log2_q12(den_q28) - 28 * 4096;
    return -((l * 3083 + (1 << 19)) >> 20);
}
/* the comb at `d` of a turn (1/4096) from its nearest tooth, `g` in 1/32768, in 1/4 dB: (1 - g)^2 + 4 g sin^2(pi d) is the divisor (the cosine's form would lose the tooth's
 * top to the sine's 0.2 %) */
static int32_t view_comb_db4(int32_t g, int32_t d)
{
    int32_t s = view_sin((uint32_t)d >> 1), below = 32768 - g;
    return view_power_db4((uint32_t)((below * below) >> 2) + 8u * (uint32_t)(((g * s) >> 12) * s));
}
static int32_t view_loop_y(int32_t db4)         /* a level in 1/4 dB to its row in the canvas: 5 of them a pixel, to the nearest */
{
    int32_t y = VIEW_LOOP_ZERO - (db4 >= 0 ? (db4 + 2) / 5 : -((-db4 + 2) / 5));
    return y < 2 ? 2 : y > VIEW_LOOP_LOW ? VIEW_LOOP_LOW : y;
}
static int32_t view_loop_ratio_q12(int32_t log)   /* 2^(log / 4096) in 1/4096, for a log of -12 .. 8 octaves */
{
    return drone_exp_q12(log + 12 * 4096);
}
static int32_t view_tooth_d(int32_t r)          /* how far a ratio (1/4096) is from its nearest whole one, 0 .. 2048 */
{
    return (r & 4095) < 2048 ? r & 4095 : 4096 - (r & 4095);
}
/* the loop's four values the picture is drawn from: COMB, COMB FREQ, CUTOFF and RESONANCE in 1/256 of a step, as the knobs put them, or with `lfos` with what the LFOs add
 * now, as drone_loop_values */
static void view_loop_values(const view_model_t *m, int lfos, int32_t *at)
{
    static const uint8_t knob[4] = { PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE };
    static const uint8_t banked[4] = { PLAY_BANKED_COMB, PLAY_BANKED_COMB_FREQ, PLAY_BANKED_CUTOFF, PLAY_BANKED_RESONANCE };
    uint32_t i;
    for (i = 0; i < 4u; i++)
        at[i] = drone_moved_q8(&drone_loop_spec[DRONE_LOOP_COMB + i], m->knob[knob[i]] & 127u,
                               lfos ? view_moved_cables(m, m->banked_mod[banked[i]], drone_banked_reach[DRONE_BANKED_LOOP + DRONE_LOOP_COMB + i], 0).now : 0);
}
static void view_loop_curve(const int32_t *at, uint8_t ink)
{
    int32_t g = drone_comb_gain_of(at[0]), lc = (at[1] * 32885) >> 15;     /* COMB FREQ: log2 of its frequency over 20 Hz, 1/4096 (250^(1/127) a step) */
    int32_t mean = g ? view_power_db4((uint32_t)((32768 * 32768 - g * g) >> 2)) : 0;     /* many teeth in a column */
    uint32_t res = (uint32_t)(at[3] + 128) >> 8;        /* the low-pass takes whole steps */
    int32_t col, before = 0;
    for (col = 0; col < VIEW_LOOP_COLS; col++) {
        int32_t place = col * DRONE_BAND_TOP / (VIEW_LOOP_COLS - 1);       /* 1/256 of a step of 1000^(1/127): 2^(1286 / 1024 / 4096) */
        int32_t l0 = (((2 * col - 1) * DRONE_BAND_TOP / (2 * (VIEW_LOOP_COLS - 1))) * 1286 >> 10) - lc;
        int32_t l1 = (((2 * col + 1) * DRONE_BAND_TOP / (2 * (VIEW_LOOP_COLS - 1))) * 1286 >> 10) - lc;
        int32_t cut = at[2] == DRONE_BAND_TOP ? 0 : view_cut_db4(place - at[2], res);
        int32_t hi = 0, lo = 0, mid = 0, top, bottom;
        if (g && l1 > 7 * 4096) {
            hi = lo = mid = mean;
        } else if (g) {
            int32_t r0 = view_loop_ratio_q12(l0), r1 = view_loop_ratio_q12(l1), rm = view_loop_ratio_q12(((place * 1286) >> 10) - lc);
            int32_t d0 = view_tooth_d(r0), d1 = view_tooth_d(r1);
            if (r1 - r0 > 2867) {               /* 0.7 of a tooth or more */
                hi = lo = mid = mean;
            } else {
                hi = view_comb_db4(g, r1 >> 12 != r0 >> 12 ? 0 : d0 < d1 ? d0 : d1);
                lo = view_comb_db4(g, (r1 + 2048) >> 12 != (r0 + 2048) >> 12 ? 2048 : d0 > d1 ? d0 : d1);
                mid = view_comb_db4(g, view_tooth_d(rm));
            }
        }
        top = view_loop_y(hi + cut);
        bottom = view_loop_y(lo + cut);
        if (!col)
            before = view_loop_y(mid + cut);
        top = before < top ? before : top;
        bottom = before > bottom ? before : bottom;
        view_canvas_rect(1 + col, top, 1, bottom - top + 2, ink);
        before = view_loop_y(mid + cut);
    }
}
static void view_loop_graph(const view_model_t *m)
{
    static const uint8_t decade_x[3] = { 52, 126, 200 };
    int32_t hand[4], now[4], y, i, n;
    view_loop_values(m, 0, hand);
    view_loop_values(m, 1, now);
    view_canvas_start(224, 62, 1, VIEW_INK_DIM);
    for (i = 0; i < 3; i++)
        for (y = 2; y < 60; y += 8)
            view_canvas_rect(decade_x[i], y, 1, 4, VIEW_INK_DIM);
    for (i = 1; i < VIEW_LOOP_COLS; i += 6)
        view_canvas_rect(1 + i, VIEW_LOOP_ZERO, 3, 1, VIEW_INK_DIM);
    for (n = 1; n <= 8; n++) {                  /* FREQ, 1/128 of a semitone from 8.18 Hz: log2 of it over 20 Hz is FREQ / 1536 - 1.29 */
        int32_t log = (int32_t)m->freq * 8 / 3 - 5286 + view_log2_q12((uint32_t)n), x = 1 + (log * (VIEW_LOOP_COLS - 1) + 20410) / 40820;
        if (log < 0)
            continue;
        if (x > VIEW_LOOP_COLS)
            break;
        for (y = 2; y < 60; y += 3)
            view_canvas_rect(x, y, 1, 1, VIEW_INK_LILAC);
    }
    if (!view_same(hand, now, sizeof hand))
        view_loop_curve(now, VIEW_INK_LILAC);
    view_loop_curve(hand, VIEW_INK_YELLOW);
    view_canvas_send(8, 30);
}
static int view_loop_new(const view_model_t *m, const view_model_t *shown)     /* the picture is not as it was drawn */
{
    int32_t at[4][4];
    view_loop_values(m, 0, at[0]);
    view_loop_values(m, 1, at[1]);
    view_loop_values(shown, 0, at[2]);
    view_loop_values(shown, 1, at[3]);
    return m->freq != shown->freq || !view_same(at[0], at[2], sizeof at[0] * 2);
}

static void view_play(const view_model_t *m, const view_model_t *shown, int all)
{
    /* the voice's kind (panel_play_kind): a BOW has RING, BOUNCE, BRIGHT and a fourth and fifth layer, a RUNGLER, METAL or FORMULA a
     * fourth (its source's four, by its own names), a FLOOR its FREQ and MOV in the first; the dials change with them */
    int kind = panel_play_kind(m->style);
    int was_kind = panel_play_kind(shown->style);
    int32_t touched = panel_voice_knob(m->touched, m->layer, kind, m->design);
    int band = m->layer == PANEL_PLAY_BAND_LAYER;      /* white key 9 (main.c sets band_graph there alone) */
    int wide = m->layer >= 2;                   /* the third layer and up (the band's, the fourth and fifth, the defaults): the value line has the whole width ("POSITION 127") */
    int source = m->layer == 3 && kind & PANEL_PLAY_BOW;        /* a BOW's SOURCE is shown at the right of that line */
    int loop = m->layer == 4 && kind & PANEL_PLAY_BOW, was_loop = shown->layer == 4 && was_kind & PANEL_PLAY_BOW;     /* the loop's picture in the sound's place */
    int value_new = touched == PANEL_PLAY_FREQ ? m->freq != shown->freq : touched == PANEL_PLAY_GAIN ? view_play_gain(m) != view_play_gain(shown)
                  : touched == PANEL_PLAY_BOW_SOURCE ? view_bow_voice(m) != view_bow_voice(shown)
                  : touched == PANEL_PLAY_VCA ? view_vca(m) != view_vca(shown)
                  : panel_play_howl(touched) >= 0 ? m->howl[panel_play_howl(touched)] != shown->howl[panel_play_howl(touched)] || m->howl_fine != shown->howl_fine || m->howl_full != shown->howl_full
                  : panel_play_fb(touched) >= 0 ? view_fb_value(m, (uint32_t)panel_play_fb(touched)) != view_fb_value(shown, (uint32_t)panel_play_fb(touched))
                                                  || view_fb_idle(m, (uint32_t)panel_play_fb(touched)) != view_fb_idle(shown, (uint32_t)panel_play_fb(touched))
                  : panel_play_design(touched) >= 0 ? m->design_place[panel_play_design(touched)] != shown->design_place[panel_play_design(touched)]
                  : touched == PLAY_POS ? m->knob[PLAY_POS] != shown->knob[PLAY_POS] || m->knob[PLAY_HP] != shown->knob[PLAY_HP] || m->knob[PLAY_LP] != shown->knob[PLAY_LP]   /* its band, or OFF, from all three */
                  : touched >= 0 && touched < PLAY_NKNOB && m->knob[touched] != shown->knob[touched];
    /* `held`: the LFO key held or the ENV key (envs: the knobs are its envelope's cables, the row of the twelve envelopes) */
    int envs = view_env_amounts(m), was_envs = view_env_amounts(shown), held = m->lfo_held || envs, held_new = all || held != (shown->lfo_held || was_envs) || envs != was_envs;
    int amounts_new = held_new || view_held_from(m, 0) != view_held_from(shown, 0) || !view_same(m->banked_mod, shown->banked_mod, sizeof m->banked_mod)
                   || !view_same(m->vca_mod, shown->vca_mod, sizeof m->vca_mod) || !view_same(m->design_mod, shown->design_mod, sizeof m->design_mod)
                   || !view_same(m->fb_mod, shown->fb_mod, sizeof m->fb_mod);
    int graph = band && m->band_graph, was_graph = shown->layer == PANEL_PLAY_BAND_LAYER && shown->band_graph, line_new;
    uint32_t n;
    if (loop) {
        if (all || !was_loop || view_loop_new(m, shown))
            view_loop_graph(m);
    } else if (graph && (all || !was_graph || view_band_new(m, shown))) {
        view_band_graph(m);
    } else if (!graph && (all || was_graph || was_loop || m->style != shown->style)) {
        view_scene(m->style);
    }
    if (all || m->layer != shown->layer || panel_voice_layers(kind, m->design) != panel_voice_layers(was_kind, shown->design))      /* a BOW has five layers, the others three, all of them the howl's two; a designed voice its design's */
        view_layers(panel_voice_layers(kind, m->design), m->layer);
    for (n = 0; n < 4u; n++) {
        int32_t knob = panel_voice_knob(PANEL_ENC_VALUES + n, m->layer, kind, m->design);
        view_dial_t now = view_play_dial(m, n, kind), before = view_play_dial(shown, n, was_kind);
        const char *name = view_play_name(knob, kind, m->style, m->design);
        /* the LFO key or the ENV key held: the knob the amount turned last is on */
        const knob_mod_t *mod = view_play_cables(m, PANEL_ENC_VALUES + n);
        int bright = held ? mod && m->amount_touched == PANEL_ENC_VALUES + n : knob >= 0 && knob == touched;
        if (amounts_new || all || m->layer != shown->layer || kind != was_kind || m->design != shown->design)      /* what the dial holds changed: its marks too (the LFOs', or the envelopes' with ENV held) */
            view_cable_marks(n, mod, view_held_from(m, 0));
        if (!all && !held_new && m->layer == shown->layer && m->touched == shown->touched && kind == was_kind && m->style == shown->style
            && m->amount_touched == shown->amount_touched && view_same(&now, &before, sizeof now))
            continue;
        if ((m->design || (kind & PANEL_PLAY_CABLE && m->layer == PANEL_PLAY_CABLE_LAYER + 1)) && knob < 0)     /* a design's empty place, GLASS's white key 4's three: blank */
            view_dial_blank(n);
        else
            view_dial(n, &now);
        if (now.ink == VIEW_DIM)                /* a knob that does nothing now: its name dim too, turned or not */
            view_dial_name_in(n, name, VIEW_DIM);
        else
            view_dial_name(n, name, bright);
    }
    line_new = all || held_new || m->layer != shown->layer || m->touched != shown->touched || kind != was_kind || m->style != shown->style || m->design != shown->design
            || value_new || view_bow_voice(m) != view_bow_voice(shown) || (held && (amounts_new || m->amount_touched != shown->amount_touched));    /* FEEDBACK's line says the voice's law */
    if (line_new) {
        char text[24] = "";                     /* "POSITION 1.2K-12K" */
        if (held)
            view_amount_line_text(text, m);
        else
            view_play_value_text(text, m, touched);
        if (wide && font_text_width(text, 2) > 224u) {     /* a formula's own text too long for the line (19 to 21 characters): at half the size, in the line's middle */
            FONT_RECT(8, VIEW_DIAL_VALUE_Y, 224, 14, VIEW_NIGHT);
            font_draw_text(8, VIEW_DIAL_VALUE_Y + 3u, 1, text, VIEW_WHITE);
        } else {
            view_text(8, VIEW_DIAL_VALUE_Y, wide ? 224 : VIEW_DIAL_VALUE_W, 2, text, VIEW_WHITE, 0);
        }
        if (!wide && (all || shown->layer >= 2))   /* the line's right end is empty here: from a wide line's layer it had more there */
            FONT_RECT(8 + VIEW_DIAL_VALUE_W, VIEW_DIAL_VALUE_Y, 224 - VIEW_DIAL_VALUE_W, 14, VIEW_NIGHT);
    }
    if (source && (line_new || m->selected != shown->selected)) {       /* after the line: its widest text ends 24 px short of it */
        char name[8];
        view_bow_source_text(name, m);
        view_text(232u - VIEW_SOURCE_W, VIEW_DIAL_VALUE_Y, VIEW_SOURCE_W, 2, name, VIEW_LILAC, 1);
    }
    if (held) {                                 /* the row of the twelve LFOs over the voices' boxes, or of the twelve envelopes */
        if (held_new)
            FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
        if (envs)
            view_env_row(m, shown, VIEW_LINKS_Y, held_new);
        else
            view_bank_row(m, shown, VIEW_LINKS_Y, held_new);
    } else if (held_new) {
        FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
    }
}

/* ---- the kick's page (OP6) ----
 * As the play page: OP6 KICK in the top line, and SEQ at its right in lilac, where its hits are set (the SEQ key); the picture; a dial for each right encoder with its name, the layers' squares
 * at their left, the marks of the LFOs with an amount on each; the value line, the whole width. Layer 1's picture is the kick's scene
 * (view_scene); layer 2's the curve of both cuts, as the DJ filter page draws it; layer 3's the scene again, and it has a dial for TAIL alone: the three other places are empty
 * (view_dial_blank: no ring, no name, no marks, as a designed voice's empty knob on the play page). The LFO
 * key held: in turquoise the range the current LFO moves each value over, its amount on the value line, and the row of the twelve LFOs in the place over the voices' boxes */
static const char *const view_kick_name[DRONE_KICK_NKNOB] = {
    [DRONE_KICK_CLICK] = "CLICK", [DRONE_KICK_BODY] = "BODY", [DRONE_KICK_TEXTURE] = "TEXTURE",
    [DRONE_KICK_DRIVE] = "DRIVE", [DRONE_KICK_HP] = "HP", [DRONE_KICK_LP] = "LP", [DRONE_KICK_HPQ] = "HPQ", [DRONE_KICK_LPQ] = "LPQ", [DRONE_KICK_TAIL] = "TAIL",
};
static uint32_t view_kick_layer(const view_model_t *m)
{
    return m->kick_layer < PANEL_KICK_LAYERS ? m->kick_layer : 0u;
}
static int view_kick_curve(const view_model_t *m)       /* the picture is the curve of both cuts: layer 2's; the scene is layer 1's and layer 3's */
{
    return view_kick_layer(m) == 1u;
}
static uint32_t view_kick_held(const view_model_t *m, uint32_t knob)    /* a knob's value, within its range */
{
    return m->kick_knob[knob] > drone_kick_spec[knob].top ? drone_kick_spec[knob].top : m->kick_knob[knob];
}
static void view_kick_cuts(const view_model_t *m, uint16_t *dj_cut, uint8_t *dj_res)   /* its HP, LP and their resonances as the DJ filter's cuts: LP 127 is no cut; LPQ as the engine takes it */
{
    dj_cut[DRONE_DJ_HIGH] = (uint16_t)(view_kick_held(m, DRONE_KICK_HP) * 256u);
    dj_cut[DRONE_DJ_LOW] = (uint16_t)((drone_kick_spec[DRONE_KICK_LP].top - view_kick_held(m, DRONE_KICK_LP)) * 256u);
    dj_res[DRONE_DJ_HIGH] = m->kick_knob[DRONE_KICK_HPQ] & 127u;
    dj_res[DRONE_DJ_LOW] = (uint8_t)drone_kick_lpq(m->kick_knob[DRONE_KICK_LPQ] & 127u, view_kick_held(m, DRONE_KICK_LP) * 256, view_kick_held(m, DRONE_KICK_LP) * 256);   /* the engine takes less of LPQ near LP's open end: the curve shows what is heard */
}
/* the value line: what the knob turned last sets, "BODY 50%" (kick.h's own percent), "DRIVE 40%", "HP 120 HZ" or "HP OFF", "LP 8 KHZ" or "LP OFF", "HPQ 3DB" and "LPQ 3DB" (the DJ filter's), "TAIL 100%"
 * (a step of it is 2 % of the gate); the LFO key or the ENV key held: that knob's name and the current LFO's or envelope's amount on it, "BODY +65" (view_cable_text). A place with no knob (an empty
 * place of the third layer, ALGORITHM): an empty line */
static void view_kick_value_text(char *to, const view_model_t *m)
{
    int32_t knob = panel_kick_knob(view_held(m) ? m->amount_touched : m->touched, (int)view_kick_layer(m));
    uint16_t dj_cut[DRONE_DJ_CUTS];
    uint8_t dj_res[DRONE_DJ_CUTS];
    uint8_t dj[DRONE_DJ_NKNOB] = { 0 };        /* a knob set that holds only a resonance, for the DJ filter's text */
    *to = 0;
    if (knob < 0)
        return;
    if (view_held(m)) {
        view_cable_text(to, view_kick_name[knob], m->kick_mod[knob], view_held_from(m, 0));
        return;
    }
    view_kick_cuts(m, dj_cut, dj_res);
    if (knob <= DRONE_KICK_TEXTURE) {
        view_put(view_put_number(view_put(view_put(to, view_kick_name[knob]), " "), kick_mod_percent(m->kick_knob[knob])), "%");
    } else if (knob == DRONE_KICK_DRIVE) {
        view_percent_text(view_put(to, "DRIVE "), m->kick_knob[knob] & 127u, 127u);
    } else if (knob == DRONE_KICK_TAIL) {
        view_put(view_put_number(view_put(to, "TAIL "), view_kick_held(m, knob) * 2u), "%");
    } else if (knob == DRONE_KICK_HP) {
        if (dj_cut[DRONE_DJ_HIGH])
            view_hz_unit_text(view_put(to, "HP "), view_place_hz(dj_cut[DRONE_DJ_HIGH]));
        else
            view_put(to, "HP OFF");
    } else if (knob == DRONE_KICK_LP) {
        if (dj_cut[DRONE_DJ_LOW])
            view_hz_unit_text(view_put(to, "LP "), view_place_hz(DRONE_BAND_TOP - dj_cut[DRONE_DJ_LOW]));
        else
            view_put(to, "LP OFF");
    } else if (knob == DRONE_KICK_HPQ) {
        dj[DRONE_DJ_KNOB_HIGH_RES] = dj_res[DRONE_DJ_HIGH];
        view_dj_text(to, dj, DRONE_DJ_KNOB_HIGH_RES);
    } else {
        dj[DRONE_DJ_KNOB_LOW_RES] = m->kick_knob[DRONE_KICK_LPQ] & 127u;      /* the knob's own value, not the curve's */
        view_dj_text(to, dj, DRONE_DJ_KNOB_LOW_RES);
    }
}
static view_dial_t view_kick_dial(const view_model_t *m, uint32_t n)   /* an empty place (the third layer's last three): all 0 */
{
    int32_t place = panel_kick_knob(PANEL_ENC_VALUES + n, (int)view_kick_layer(m));
    uint32_t knob, top;
    view_moved_t moved;
    if (place < 0)
        return (view_dial_t){ 0, 0, 0, 0, 0 };
    knob = (uint32_t)place, top = drone_kick_spec[knob].top;
    moved = view_moved_cables(m, m->kick_mod[knob], (int32_t)top, view_held_from(m, 0));
    return view_dial_of((int32_t)view_kick_held(m, knob) * 256, &moved, top, view_held(m) ? VIEW_TURQUOISE : VIEW_YELLOW);
}
static int view_kick_picture_new(const view_model_t *m, const view_model_t *shown)
{
    uint16_t dj_cut[DRONE_DJ_CUTS], cut_was[DRONE_DJ_CUTS];
    uint8_t dj_res[DRONE_DJ_CUTS], res_was[DRONE_DJ_CUTS];
    if (view_kick_curve(m) != view_kick_curve(shown))
        return 1;
    if (!view_kick_curve(m))                    /* the scene is still */
        return 0;
    view_kick_cuts(m, dj_cut, dj_res);
    view_kick_cuts(shown, cut_was, res_was);
    return !view_same(dj_cut, cut_was, sizeof dj_cut) || !view_same(dj_res, res_was, sizeof dj_res);
}
static void view_kick_picture(const view_model_t *m)
{
    uint16_t dj_cut[DRONE_DJ_CUTS];
    uint8_t dj_res[DRONE_DJ_CUTS];
    if (!view_kick_curve(m)) {
        view_scene(SCENE_KICK);
        return;
    }
    view_canvas_start(224, 62, 1, VIEW_INK_DIM);        /* the curve of both cuts: flat at HP 0 with LP open */
    view_kick_cuts(m, dj_cut, dj_res);
    view_cuts_curve(8, 8, 208, 46, dj_cut, dj_res, VIEW_INK_YELLOW, 1);
    view_canvas_send(8, 30);
}
static void view_kick(const view_model_t *m, const view_model_t *shown, int all)
{
    uint32_t layer = view_kick_layer(m), n;
    int held = view_held(m), envs = view_env_amounts(m), layer_new = all || layer != view_kick_layer(shown);
    int held_new = all || held != view_held(shown) || envs != view_env_amounts(shown);
    int amounts_new = held_new || layer_new || view_held_from(m, 0) != view_held_from(shown, 0) || !view_same(m->kick_mod, shown->kick_mod, sizeof m->kick_mod);
    char text[24] = "", was[24] = "";             /* all of each is compared: no byte is left as it was */
    if (all || view_kick_picture_new(m, shown))
        view_kick_picture(m);
    if (layer_new)
        view_layers(PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS), layer);
    for (n = 0; n < 4u; n++) {
        int32_t knob = panel_kick_knob(PANEL_ENC_VALUES + n, (int)layer);       /* -1: an empty place: no dial, no name, no marks */
        view_dial_t now = view_kick_dial(m, n), before = view_kick_dial(shown, n);
        const char *name = knob < 0 ? "" : view_kick_name[knob];
        int bright = held ? m->amount_touched == PANEL_ENC_VALUES + n : m->touched == PANEL_ENC_VALUES + n;
        int bright_was = view_held(shown) ? shown->amount_touched == PANEL_ENC_VALUES + n : shown->touched == PANEL_ENC_VALUES + n;
        if (amounts_new)
            view_cable_marks(n, knob < 0 ? 0 : m->kick_mod[knob], view_held_from(m, 0));
        if (!held_new && !layer_new && bright == bright_was && view_same(&now, &before, sizeof now))
            continue;
        if (knob < 0)
            view_dial_blank(n);
        else
            view_dial(n, &now);
        view_dial_name(n, name, bright);
    }
    view_kick_value_text(text, m);
    view_kick_value_text(was, shown);
    if (all || held_new || !view_same(text, was, sizeof text))
        view_text(8, VIEW_DIAL_VALUE_Y, 224, 2, text, VIEW_WHITE, 0);
    if (held) {                                 /* the row of the twelve LFOs in the place over the voices' boxes, or of the twelve envelopes, as on the play page */
        if (held_new)
            FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
        if (envs)
            view_env_row(m, shown, VIEW_LINKS_Y, held_new);
        else
            view_bank_row(m, shown, VIEW_LINKS_Y, held_new);
    } else if (held_new) {
        FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
    }
}

/* ---- the kick's sequencer's page (SEQ) (Kevin's D5, D6 and D8, 2026-12-19: local/specs/seq_branches_mapping.md, the mock-up local/seq_mockups.png) ----
 * As the kick's page: OP6 SEQ, the DICE (#1 .. #128) in lilac, and at the right LENGTH (ALGORITHM's, 1/16; on the third layer with PER, 1/16 LOOP); the picture; four dials with their names
 * (the second layer's KNOB4 PHASE: Kevin, 2026-12-20), the layers' squares, the LFOs' marks; the value line; then the branches in the place over the voices' boxes. The picture is the box: the loop
 * that plays now, as the engine has its values (with the cables) and as seqlaw.h makes it (its branch): 16 steps a row of 14 pixels, always 4 rows (a loop is 64 steps at most: a loop of 16 fills the first, the rows past the loop stay night), a dash under each step (a dot for a
 * rest, white for the step now), and each hit a bar from its time as wide as its gate (view_seq_bars: it stops before the next hit, goes on at the next row, GATE OFF is a thin bar), white on the step now; on every layer the bars stop 1 pixel above the dashes; on the second and third layer the gate curve over the bars in turquoise, a part on each row. The branches,
 * only when BRANCHES is above 1: one cell a loop of the chain, the trunk white, the branches lilac, the loop now in the yellow frame. The LFO key held: the LFO on the top line, the arcs
 * and marks in turquoise, its amount on the value line, the twelve LFOs in the branches' place */
static const char *const view_seq_name[KICKSEQ_NKNOB] = {
    [KICKSEQ_STEPS] = "STEPS", [KICKSEQ_HITS] = "HITS", [KICKSEQ_ROT] = "ROT", [KICKSEQ_REST] = "REST", [KICKSEQ_CURVE] = "CURVE", [KICKSEQ_GRID] = "GRID",
    [KICKSEQ_BRANCHES] = "BRANCHES", [KICKSEQ_PHASE] = "PHASE", [KICKSEQ_SHAPE] = "SHAPE", [KICKSEQ_CYCLES] = "CYCLES", [KICKSEQ_GATE] = "GATE", [KICKSEQ_DEPTH] = "DEPTH",
};
static const char *const view_seq_length_name[KICKSEQ_LENGTHS] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
static const char *const view_seq_shape_name[KICKSEQ_SHAPES] = { "FLAT", "RISE", "HILL", "FALL", "DIP", "SINE", "SQUARE" };
static const char *const view_seq_cycles_name[KICKSEQ_CYCLES_N] = { "1/4", "1/2", "3/4", "1", "3/2", "2", "3", "4" };
static uint32_t view_seq_layer(const view_model_t *m)
{
    return m->seq_layer < PANEL_SEQ_LAYERS ? m->seq_layer : 0u;
}
/* what ALGORITHM holds, as the top line says it: LENGTH, "1/16"; on the third layer, where PER is, with it: "1/16 LOOP" or "1/16 BAR" (`to`: 16 characters) */
static void view_seq_algorithm(char *to, const view_model_t *m)
{
    to = view_put(to, view_seq_length_name[kickseq_value(m->seq_knob, KICKSEQ_LENGTH)]);
    if (view_seq_layer(m) == 2u)
        view_put(view_put(to, " "), kickseq_value(m->seq_knob, KICKSEQ_PER) ? "LOOP" : "BAR");
}
/* `n` / 10^decimals (1 to 3) with its decimals: "2.0", "1.49", "0.031" */
static char *view_seq_fixed(char *to, uint32_t n, uint32_t decimals)
{
    uint32_t unit = decimals >= 3u ? 1000u : decimals == 2u ? 100u : 10u, part = n % unit, d;
    to = view_put_number(to, n / unit);
    *to++ = '.';
    for (d = unit / 10u; d > 1u && part < d; d /= 10u)  /* the zeros after the point: two at most */
        *to++ = '0';
    return view_put_number(to, part);
}
/* GATE's length (1/65536 of a step, up to 2^19) as the demo says it: "OFF", "0.031 STEP" (three decimals under a tenth of a step), "1.49 STEPS", to the nearest */
static char *view_seq_gate_text(char *to, uint32_t gate_q16)
{
    if (!gate_q16)
        return view_put(to, "OFF");
    if (gate_q16 < 65536u / 10u)
        to = view_seq_fixed(to, (gate_q16 * 1000u + 32768u) >> 16, 3u);
    else
        to = view_seq_fixed(to, (gate_q16 * 100u + 32768u) >> 16, 2u);
    return view_put(to, gate_q16 > 65536u ? " STEPS" : " STEP");
}
/* SHAPE: "SHAPE SINE" on a preset's place, else "SINE>SQUARE 48%" (the share of the way from one to the next): with the name before it, that one is 250 pixels, past the line's 224 */
static void view_seq_shape_text(char *to, uint32_t shape)
{
    uint32_t k = 0, j;
    for (j = 0; j + 2u < KICKSEQ_SHAPES; j++)
        if (shape >= seqlaw_shape_at[j + 1u])
            k = j + 1u;
    if (shape == seqlaw_shape_at[k] || shape >= seqlaw_shape_at[KICKSEQ_SHAPES - 1u]) {
        view_put(view_put(to, "SHAPE "), view_seq_shape_name[shape >= seqlaw_shape_at[KICKSEQ_SHAPES - 1u] ? KICKSEQ_SHAPES - 1u : k]);
        return;
    }
    to = view_put(view_put(view_put(to, view_seq_shape_name[k]), ">"), view_seq_shape_name[k + 1u]);
    view_percent_text(view_put(to, " "), shape - seqlaw_shape_at[k], (uint32_t)(seqlaw_shape_at[k + 1u] - seqlaw_shape_at[k]));
}
/* the value line: what the knob turned last sets, never its place: STEPS 16, HITS 8 OF 16 (of the steps before the rests), ROT 3, REST 8, CURVE LIN / EXP 57% / LOG 30%, GRID OFF / 128,
 * BRANCHES 3, PHASE 90 (degrees), SHAPE SINE / SINE>SQUARE 48% (view_seq_shape_text), CYCLES 2 A BAR / 1/4 A LOOP, GATE OFF / 0.031 STEP / 1.49 STEPS, DEPTH X2.0 (the most the curve multiplies the gate by), LENGTH 1/16, DICE 12.
 * The LFO key held: the knob's name and the current LFO's amount on it, HITS +40 */
static void view_seq_value_text(char *to, const view_model_t *m)
{
    uint32_t encoder = view_held(m) ? m->amount_touched : m->touched;
    int32_t which = view_held(m) ? panel_seq_banked(encoder, (int)view_seq_layer(m)) : panel_seq_knob(encoder, (int)view_seq_layer(m));
    const uint8_t *v = m->seq_knob;
    uint32_t value = which < 0 ? 0u : kickseq_value(v, (uint32_t)which);
    *to = 0;
    if (which < 0)
        return;
    if (view_held(m)) {
        view_cable_text(to, view_seq_name[which], m->seq_mod[which], view_held_from(m, 0));
        return;
    }
    if (which == KICKSEQ_HITS)
        view_put_number(view_put(view_put_number(view_put(to, "HITS "), value), " OF "), seqlaw_zone(v));
    else if (which == KICKSEQ_STEPS)
        view_put_number(view_put(to, "STEPS "), kickseq_steps(v));
    else if (which == KICKSEQ_CURVE)
        view_curve_text(view_put(to, "CURVE "), value);
    else if (which == KICKSEQ_GRID && !value)
        view_put(to, "GRID OFF");
    else if (which == KICKSEQ_GRID)
        view_put_number(view_put(to, "GRID "), seqlaw_grid(v));
    else if (which == KICKSEQ_BRANCHES)
        view_put_number(view_put(to, "BRANCHES "), seqlaw_branches(v));
    else if (which == KICKSEQ_SHAPE)
        view_seq_shape_text(to, value);
    else if (which == KICKSEQ_CYCLES)
        view_put(view_put(view_put(to, "CYCLES "), view_seq_cycles_name[value]), kickseq_value(v, KICKSEQ_PER) ? " A LOOP" : " A BAR");
    else if (which == KICKSEQ_GATE)
        view_seq_gate_text(view_put(to, "GATE "), seqlaw_gate_length(v));
    else if (which == KICKSEQ_DEPTH)            /* 2^(2 DEPTH / 127), to a tenth: seqlaw_gate_pow2 is 1024 times it */
        view_seq_fixed(view_put(to, "DEPTH X"), (seqlaw_gate_pow2((int32_t)(2u * value * 32768u / 127u)) * 10u + 512u) >> 10, 1u);
    else if (which == KICKSEQ_PHASE)            /* in degrees: PHASE / 128 of a turn, as an LFO's */
        view_put_number(view_put(to, "PHASE "), value * 45u / 16u);
    else if (which == KICKSEQ_LENGTH)
        view_put(view_put(to, "LENGTH "), view_seq_length_name[value]);
    else if (which == KICKSEQ_DICE)
        view_put_number(view_put(to, "DICE "), value + 1u);
    else                                        /* ROT, REST */
        view_put_number(view_put(view_put(to, view_seq_name[which]), " "), value);
}
static view_dial_t view_seq_dial(const view_model_t *m, uint32_t n)     /* a knob's dial */
{
    uint32_t which = (uint32_t)panel_seq_knob(PANEL_ENC_VALUES + n, (int)view_seq_layer(m)), top = kickseq_spec[which].top;
    view_moved_t moved = view_moved_cables(m, m->seq_mod[which], (int32_t)top, view_held_from(m, 0));
    return view_dial_of((int32_t)kickseq_value(m->seq_knob, which) * 256, &moved, top, view_held(m) ? VIEW_TURQUOISE : VIEW_YELLOW);
}
static uint32_t view_seq_loop(const view_model_t *m)            /* the loop it is in, counted from PLAY */
{
    return m->seq_count / kickseq_steps(m->seq_value);
}
static int view_seq_curved(const view_model_t *m)              /* the gate curve is over the bars on the second and the third layer, the two that hold its values */
{
    return view_seq_layer(m) >= 1u;
}
static int view_seq_picture_new(const view_model_t *m, const view_model_t *shown)       /* what the picture shows: the values, the loop, the step now, and on the second and third layer the curve */
{
    return !view_same(m->seq_value, shown->seq_value, sizeof m->seq_value) || m->seq_count != shown->seq_count || view_seq_curved(m) != view_seq_curved(shown);
}
/* the box: 16 steps a row of 14 pixels, always 4 rows down the 62 pixels, whatever STEPS (Kevin, 2026-12-20: "make the seq height always the same", his D8 "B: four rows"): a loop of 64 steps fills them
 * and a shorter one the first rows, the rows past the loop stay night. A row is `pitch` high (15, the box's 62 less the last 2), its bars and its dashes `high` (a step's dash `dash` high at its foot,
 * and the bars, 10 high, stop 1 pixel above it) */
typedef struct { int32_t rows, pitch, high, dash; } view_seq_box_t;
static view_seq_box_t view_seq_box(void)
{
    view_seq_box_t box;
    box.rows = 4;
    box.pitch = 15;
    box.high = 13;
    box.dash = 2;
    return box;
}
/* a dash for each step (white: the step now), a 2 pixel dot for each rest (a step past the zone) */
static void view_seq_dashes(const view_seq_box_t *box, uint32_t steps, uint32_t zone, uint32_t now)
{
    uint32_t i;
    for (i = 0; i < steps; i++) {
        int32_t x = (int32_t)(i % 16u) * 14 + 2, y = (int32_t)(i / 16u) * box->pitch + box->high - box->dash;
        uint8_t ink = i == now ? VIEW_INK_WHITE : VIEW_INK_DIM;
        if (i >= zone)
            view_canvas_rect(x + 4, y, 2, box->dash, ink);
        else
            view_canvas_rect(x, y, 10, box->dash, ink);
    }
}
/* a pixel along the rows laid end to end, as one line of 224 pixels a row (16 steps of 14): time t (1/65536 of a step from the loop's start) at 14 pixels a step, rounded. A row's x is 2 + this less its start */
static int32_t view_seq_px(int32_t t)
{
    return (int32_t)(((uint32_t)t * 14u + 32768u) >> 16);
}
/* a bar from pixel `from` to `to` along the rows laid end to end, a piece on each row it crosses, going on at x 2 of the next row. The bars stop 1 pixel above the dashes, so the dashes and the
 * dots stay under a long gate. At most `rows` pieces: the loop's end */
static void view_seq_bar(const view_seq_box_t *box, int32_t from, int32_t to, uint8_t ink)
{
    int32_t row, stop;
    for (row = from / 224; from < to && row < box->rows; row++) {
        stop = to < (row + 1) * 224 ? to : (row + 1) * 224;
        view_canvas_rect(2 + from - row * 224, row * box->pitch, stop - from, box->high - box->dash - 1, ink);
        from = stop;
    }
}
/* each hit a bar as wide as its gate as it plays (Kevin, 2026-12-20: "the width of the gate icon should reflect the reality"): from the hit's pixel to 1 pixel before the pixel of the end of its gate (the
 * last pixel is the space after, as a step's dash is 13 of its 14), the end of the gate cut by the next hit's time (the engine cuts the hold at the next hit that plays) and the last hit's by the loop's
 * end, over the rests. The gate is seqlaw_gate's, the call view_seq_marks makes: GATE OFF (0) is a trig, and a bar is 2 pixels wide at least. White when its hit is on the step now, else yellow, as
 * before the bars took their gate's width. The curve puts hit k of h up to 4/65536 of a step before k / h of the zone: that is step k's (t + 64) for the white; its pixel (rounded) is the step's, as
 * 14/65536 of 64 is far under half a pixel */
static void view_seq_bars(const view_seq_box_t *box, const uint8_t *v, const int32_t *t, uint32_t n, uint32_t steps, uint32_t loop, uint32_t now)
{
    uint32_t j;
    for (j = 0; j < n; j++) {
        uint32_t step = ((uint32_t)t[j] + 64u) >> 16, gate = seqlaw_gate(v, t[j], loop);
        int32_t cut = j + 1u < n ? t[j + 1u] : (int32_t)(steps * SEQLAW_Q), end = (int32_t)gate < cut - t[j] ? t[j] + (int32_t)gate : cut;
        int32_t from = view_seq_px(t[j]), to = view_seq_px(end) - 1;
        view_seq_bar(box, from, gate && to >= from + 2 ? to : from + 2, step == now ? VIEW_INK_WHITE : VIEW_INK_YELLOW);
    }
}
/* the gate curve over the bars (layers 2 and 3, turquoise): on each row its part of the loop, the row's middle at the curve's middle, its reach `high / 2 - 1` pixels, the curve times
 * DEPTH / 127, a column a pixel joined to the one before it. GATE OFF: none */
static void view_seq_curve(const view_seq_box_t *box, const uint8_t *v, uint32_t steps, uint32_t loop)
{
    int32_t row, x, reach = box->high / 2 - 1, depth = (int32_t)kickseq_value(v, KICKSEQ_DEPTH);
    if (!kickseq_value(v, KICKSEQ_GATE))
        return;
    for (row = 0; row < box->rows; row++) {
        int32_t before = -1, last = (int32_t)(steps - (uint32_t)row * 16u) * 14;
        for (x = 0; x < 224 && x < last; x++) {
            int32_t at = (int32_t)((uint32_t)row * 16u * SEQLAW_Q + (uint32_t)x * SEQLAW_Q / 14u);
            int32_t high = seqlaw_shape_q15(v, seqlaw_place(v, at, loop)) * depth / 127 * reach;      /* 1/32768 of a pixel, rounded to the nearest, away from 0 at a half */
            int32_t y = row * box->pitch + box->high / 2 - (high + (high < 0 ? -16384 : 16384)) / 32768, from = before < 0 ? y : before;
            view_canvas_rect(x, y < from ? y : from, 1, (y < from ? from - y : y - from) + 1, VIEW_INK_TURQUOISE);
            before = y;
        }
    }
}
/* the loop that plays now (seqlaw_loop, its branch) in the box: the dashes, the bars, and on the second and third layer the gate curve */
static void view_seq_picture(const view_model_t *m)
{
    static int32_t t[KICKSEQ_HITS_TOP];
    const uint8_t *v = m->seq_value;
    uint32_t steps = kickseq_steps(v), loop = view_seq_loop(m), zone = seqlaw_zone(v), n = seqlaw_loop(v, loop, t);
    view_seq_box_t box = view_seq_box();
    view_canvas_start(224, 62, 0, VIEW_INK_NIGHT);
    view_seq_dashes(&box, steps, zone, m->seq_count % steps);
    view_seq_bars(&box, v, t, n, steps, loop, m->seq_count % steps);
    if (view_seq_curved(m))
        view_seq_curve(&box, v, steps, loop);
    view_canvas_send(8, 30);
}
/* the branches, in the band over the voices' boxes, when BRANCHES (as the engine has it, with its cables) is above 1: one cell a loop of the chain, the trunk white, the branches
 * lilac, the loop now in the yellow frame; with one, the band stays night */
static void view_seq_loops(const view_model_t *m)
{
    uint32_t i, chain = seqlaw_branches(m->seq_value), now = view_seq_loop(m) % chain;
    FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
    if (chain < 2u)
        return;
    for (i = 0; i < chain; i++) {
        uint32_t x = 8u + 56u * i;
        FONT_RECT(x + 2u, VIEW_LINKS_Y + 5u, 50, 10, i ? VIEW_LILAC : VIEW_WHITE);
        if (i == now)
            view_frame(x, VIEW_LINKS_Y + 3u, 54, 14, 1, VIEW_YELLOW);
    }
}
static int view_seq_loops_new(const view_model_t *m, const view_model_t *shown)
{
    uint32_t chain = seqlaw_branches(m->seq_value);
    return chain != seqlaw_branches(shown->seq_value) || (chain > 1u && view_seq_loop(m) % chain != view_seq_loop(shown) % chain);
}
/* the top line of SEQ n (the kick's has its own: OP6's box, SEQ in white, the dice, ALGORITHM's word): "SEQ 4" in yellow, the dice "#12" in lilac, and at the right in small letters what takes it
 * as its TRIGGER, "ENV 2 LFO 5" (the envelopes first), with "+3" for those that do not fit, and under it what ALGORITHM holds, LENGTH */
#define VIEW_SEQ_USERS_Y 5u
static uint32_t view_seq_dice_x(const view_model_t *m)         /* the dice's place after "SEQ 4" */
{
    char name[8];
    view_put_number(view_put(name, "SEQ "), m->seq_which);
    return 8u + font_text_width(name, 2) + 12u;
}
static void view_seq_dice_text(char *to, const view_model_t *m)       /* "#12": the DICE, from 1 */
{
    view_put_number(view_put(to, "#"), kickseq_value(m->seq_knob, KICKSEQ_DICE) + 1u);
}
static uint32_t view_seq_users_room(const view_model_t *m)     /* the pixels between the dice and the right edge, less a gap */
{
    char dice[8];
    view_seq_dice_text(dice, m);
    return 232u - (view_seq_dice_x(m) + font_text_width(dice, 2) + 8u);
}
static void view_seq_users_text(char *to, const view_model_t *m, uint32_t room)     /* `to`: 64 characters; `room`: pixels, at the small size */
{
    uint32_t take[DRONE_ENVS + DRONE_BANK_LFOS], n = 0, at, e, l;
    *to = 0;
    for (e = 0; e < DRONE_ENVS; e++)
        if (m->env_trigger[e] == DRONE_TRIG_SEQ + m->seq_which - 1u)
            take[n++] = e;
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        if (m->lfo_trigger[l] == DRONE_TRIG_SEQ + m->seq_which - 1u)
            take[n++] = DRONE_ENVS + l;
    for (at = 0; at < n; at++) {
        char line[64], full[64];
        char *end = view_put(line, to);
        end = view_put_number(view_put(at ? view_put(end, " ") : end, take[at] < DRONE_ENVS ? "ENV " : "LFO "), take[at] < DRONE_ENVS ? take[at] + 1u : take[at] - DRONE_ENVS + 1u);
        end = view_put(full, line);
        if (n - at - 1u)
            view_put_number(view_put(end, " +"), n - at - 1u);
        if (font_text_width(full, 1) > room) {  /* this one does not fit: "+" and how many are left */
            end = to;
            while (*end)
                end++;
            view_put_number(view_put(end, at ? " +" : "+"), n - at);
            return;
        }
        view_put(to, line);
    }
}
static void view_seq_top(const view_model_t *m)
{
    char dice[8], name[8], users[64], algorithm[16];
    view_seq_dice_text(dice, m);
    view_seq_algorithm(algorithm, m);
    if (!m->seq_which) {                        /* the kick's: SEQ, the dice and what ALGORITHM holds, after OP6's box; with PER it would run into the dice, so in small letters */
        font_draw_text(56, 6, 2, panel_page_name[PANEL_SEQ], VIEW_WHITE);
        font_draw_text(100, 6, 2, dice, VIEW_LILAC);
        if (view_seq_layer(m) == 2u)
            font_draw_text(232u - font_text_width(algorithm, 1), 9, 1, algorithm, VIEW_WHITE);
        else
            font_draw_text(232u - font_text_width(algorithm, 2), 6, 2, algorithm, VIEW_WHITE);
        return;
    }
    view_put_number(view_put(name, "SEQ "), m->seq_which);
    font_draw_text(8, 6, 2, name, VIEW_YELLOW);
    font_draw_text(view_seq_dice_x(m), 6, 2, dice, VIEW_LILAC);
    view_seq_users_text(users, m, view_seq_users_room(m));
    font_draw_text(232u - font_text_width(users, 1), VIEW_SEQ_USERS_Y, 1, users, VIEW_WHITE);
    font_draw_text(232u - font_text_width(algorithm, 1), 14, 1, algorithm, VIEW_LILAC);
}
static int view_seq_top_new(const view_model_t *m, const view_model_t *shown)
{
    char users[64] = "", was[64] = "", algorithm[16] = "", algorithm_was[16] = "";     /* all of each is compared: no byte is left as it was */
    view_seq_algorithm(algorithm, m);
    view_seq_algorithm(algorithm_was, shown);
    if (m->lfo_held != shown->lfo_held || m->seq_which != shown->seq_which || !view_same(algorithm, algorithm_was, sizeof algorithm)
        || kickseq_value(m->seq_knob, KICKSEQ_DICE) != kickseq_value(shown->seq_knob, KICKSEQ_DICE))
        return 1;
    if (!m->seq_which)
        return (view_seq_layer(m) == 2u) != (view_seq_layer(shown) == 2u);       /* the kick's word is in small letters on the third layer */
    view_seq_users_text(users, m, view_seq_users_room(m));
    view_seq_users_text(was, shown, view_seq_users_room(shown));
    return !view_same(users, was, sizeof users);
}
static void view_seq(const view_model_t *m, const view_model_t *shown, int all)
{
    uint32_t layer = view_seq_layer(m), n;
    int held = view_held(m), envs = view_env_amounts(m), layer_new = all || layer != view_seq_layer(shown);
    int held_new = all || held != view_held(shown) || envs != view_env_amounts(shown);
    int amounts_new = held_new || layer_new || view_held_from(m, 0) != view_held_from(shown, 0) || !view_same(m->seq_mod, shown->seq_mod, sizeof m->seq_mod);
    char text[24] = "", was[24] = "";             /* all of each is compared: no byte is left as it was */
    if (all || view_seq_picture_new(m, shown))
        view_seq_picture(m);
    if (layer_new)
        view_layers(PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS), layer);
    for (n = 0; n < 4u; n++) {
        int32_t which = panel_seq_knob(PANEL_ENC_VALUES + n, (int)layer);
        view_dial_t now = view_seq_dial(m, n), before = view_seq_dial(shown, n);
        int bright = held ? m->amount_touched == PANEL_ENC_VALUES + n : m->touched == PANEL_ENC_VALUES + n;
        int bright_was = view_held(shown) ? shown->amount_touched == PANEL_ENC_VALUES + n : shown->touched == PANEL_ENC_VALUES + n;
        if (amounts_new)
            view_cable_marks(n, m->seq_mod[which], view_held_from(m, 0));
        if (!held_new && !layer_new && bright == bright_was && view_same(&now, &before, sizeof now))
            continue;
        view_dial(n, &now);
        view_dial_name(n, view_seq_name[which], bright);
    }
    view_seq_value_text(text, m);
    view_seq_value_text(was, shown);
    if (all || held_new || !view_same(text, was, sizeof text))
        view_text(8, VIEW_DIAL_VALUE_Y, 224, 2, text, VIEW_WHITE, 0);
    if (held) {                                 /* the row of the twelve LFOs in the branches' place, or of the twelve envelopes, as on the play page */
        if (held_new)
            FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
        if (envs)
            view_env_row(m, shown, VIEW_LINKS_Y, held_new);
        else
            view_bank_row(m, shown, VIEW_LINKS_Y, held_new);
    } else if (held_new || view_seq_loops_new(m, shown)) {
        view_seq_loops(m);
    }
}

/* ---- the mixer: the end of the chain's first module ----
 * Below the chain's row, a strip for each of the six channels: its pan as a mark on a line, its level as a fader,
 * its two sends as two thin bars, and PRE or POST for where its sends are taken. OP1 to OP5's are the voices', OP6's the kick's.
 * Strips and keys are filled panels with no frame (the look: view_strip_fill and the others below); the open channel's is in the open fill, a muted one's is dim. Below the strips, a
 * row for the four right encoders: the selected channel's four values, or the levels of the selection (mixer_pick: at a start OP1, OP2, OP3 and the kick; KICK is the kick's name). At the bottom,
 * as the keys are: a box for each OP key, pink while its voice is muted, in the open fill while its channel is open. */
#define VIEW_STRIP_Y 76u
#define VIEW_STRIP_H 86u
#define VIEW_STRIP_X(c) (8u + (c) * 38u)
#define VIEW_STRIP_W 34u
#define VIEW_MIXER_ROW_Y 166u
#define VIEW_MIXER_OP_Y 195u

static void view_pan_text(char *to, uint32_t pan)       /* "L 64" .. "0" .. "R 64" */
{
    if (pan == MIXER_PAN_CENTRE)
        view_put(to, "0");
    else
        view_put_number(view_put(to, pan < MIXER_PAN_CENTRE ? "L " : "R "), pan < MIXER_PAN_CENTRE ? MIXER_PAN_CENTRE - pan : pan - MIXER_PAN_CENTRE);
}

/* the fader's line: a place of the level (a voice's 0 .. DRONE_FADER_TOP, the kick's 0 .. 127) in pixels up from its foot, on one scale for all six strips, so the kick's handle stops at the mark of 0 dB */
static uint32_t view_strip_rise(uint32_t place, uint32_t line)
{
    return place * (line - 4u) / DRONE_FADER_TOP;
}
/* the same for a place in 1/256 of one (T-032 part 1: the DUCK's bar ends at the handle's place of the ducked level, the knob's place of the engine's fader place less the DUCK's, which the
 * engine moves 0.39 dB a place: under 0 dB a place of the SQUARE curve between two whole ones) */
static uint32_t view_strip_rise_q8(uint32_t place_q8, uint32_t line)
{
    return place_q8 * (line - 4u) / (DRONE_FADER_TOP * 256u);
}
/* ---- a strip's look (T-032 part 3; Kevin, 2026-12-22: "change the color of the controls, the handles, to the same color as the buttons I set, the same color as the knobs in the background,
 * in all the channels. That way it's easy to link the color with the handle"; "in normal, set a background color and remove the contour, that will make less lines", his D9 "FULL, with my two fixes"):
 * a strip is a filled panel, never a frame. With no channel open each strip that a knob holds (the selection) is filled in that knob's colour, its controls night; the others keep the calm fill and
 * white controls. With a channel open its strip has the open fill, and in every strip the level handle, send bars and pan mark are the colours of the knobs that hold those values. A muted strip is
 * dim, but its PRE / POST text is not (his fix 2: it was almost invisible) ---- */
#define VIEW_KNOB_TURQUOISE 1u                  /* KNOB2: its colour is the palette's turquoise, which is the DUCK bar's, so the bar is white on a strip filled with it */
#define VIEW_MUTED_FILL 120u                    /* how much of its fill a muted strip keeps, of 256 (view_mix) */
#define VIEW_MUTED_INK 115u                     /* how much of its colour a muted strip's control keeps over its fill */
#define VIEW_SOFT_LINE 170u                     /* the thin lines on a full strip (pan, fader, the mark of 0 dB): this much night over the fill, so they stay seen without the weight of a night control */
#define VIEW_SLOT_FULL 70u                      /* a send bar's empty slot: this much night over the fill of a full strip (not more: a night bar must not merge with its slot) */
#define VIEW_SLOT_CALM 120u                     /* ... over the calm or open fill, whose white bars stand out of a darker slot */
#define VIEW_MUTED_TEXT 200u                    /* PRE / POST on a muted strip: this much white over the dim fill, so that it stays readable on the dimmest of the four knobs' colours */
static uint32_t view_mixer_channel(const view_model_t *m)       /* the channel open: 1 .. DRONE_VOICES, MIXER_KICK + 1 the kick's, 0 none (or a byte that is no channel) */
{
    return m->channel <= DRONE_VOICES || m->channel == MIXER_KICK + 1u ? m->channel : 0u;
}
/* the knob (0 .. 3) that holds `control` of strip c now, or -1. With a channel open: the knob of that control (panel_mixer_knob), the same in every strip. With none: only a level, of the strips
 * of the selection (mixer_pick), left to right */
static int view_strip_knob(const view_model_t *m, uint32_t c, uint32_t control)
{
    uint32_t knob;
    for (knob = 0; knob < MIXER_PICK_KNOBS; knob++)
        if (view_mixer_channel(m) ? panel_mixer_knob[knob] == control : control == MIXER_LEVEL && mixer_pick_strip(m->mixer_pick, knob) == c)
            return (int)knob;
    return -1;
}
static int view_strip_muted(const view_model_t *m, uint32_t c)
{
    return !(m->voices_heard >> c & 1u);
}
static int view_strip_full(const view_model_t *m, uint32_t c)  /* no channel open and a knob holds this strip: its whole fill is that knob's colour */
{
    return !view_mixer_channel(m) && view_strip_knob(m, c, MIXER_LEVEL) >= 0;
}
static uint16_t view_strip_fill(const view_model_t *m, uint32_t c)
{
    int knob = view_strip_knob(m, c, MIXER_LEVEL);
    uint16_t fill = view_mixer_channel(m) ? (view_mixer_channel(m) == c + 1u ? VIEW_OPEN : VIEW_FAINT) : knob < 0 ? VIEW_FAINT : view_knob_colour((uint32_t)knob, 255);
    return view_strip_muted(m, c) ? view_mix(VIEW_NIGHT, fill, VIEW_MUTED_FILL) : fill;
}
static uint16_t view_strip_ink(const view_model_t *m, uint32_t c, uint32_t control)    /* a control's colour: its knob's with a channel open, else night on a full strip, white */
{
    int knob = view_strip_knob(m, c, control);
    uint16_t ink = view_mixer_channel(m) && knob >= 0 ? view_knob_colour((uint32_t)knob, 255) : view_strip_full(m, c) ? VIEW_NIGHT : VIEW_WHITE;
    if (view_strip_muted(m, c))
        return view_mix(view_strip_fill(m, c), view_mixer_channel(m) ? ink : VIEW_WHITE, VIEW_MUTED_INK);
    return ink;
}
static uint16_t view_strip_line(const view_model_t *m, uint32_t c)     /* the thin lines (pan, fader, the mark of 0 dB): soft on a full strip */
{
    uint16_t line = view_strip_full(m, c) ? view_mix(view_strip_fill(m, c), VIEW_NIGHT, VIEW_SOFT_LINE) : VIEW_LILAC;
    return view_strip_muted(m, c) ? view_mix(view_strip_fill(m, c), line, VIEW_MUTED_FILL) : line;
}
static uint16_t view_strip_text(const view_model_t *m, uint32_t c)     /* PRE and POST */
{
    if (view_strip_muted(m, c))
        return view_mix(view_strip_fill(m, c), VIEW_WHITE, VIEW_MUTED_TEXT);
    return view_strip_full(m, c) ? VIEW_NIGHT : view_mixer_channel(m) == c + 1u ? VIEW_WHITE : VIEW_LILAC;
}
static uint16_t view_strip_slot(const view_model_t *m, uint32_t c)     /* the empty part of a send bar: a darker slot in the fill, lighter than a night bar so that it does not merge with it */
{
    return view_mix(view_strip_fill(m, c), VIEW_NIGHT, view_strip_full(m, c) ? VIEW_SLOT_FULL : VIEW_SLOT_CALM);
}
/* how far a hit of the kick pulls a voice down: from the handle's foot down to where the handle of the ducked level would be (on the same scale), cut at the line's end. Turquoise, but white on a
 * strip that is filled with that turquoise (KNOB2's) */
static void view_strip_duck(const view_model_t *m, uint32_t c, uint32_t level, uint32_t line)
{
    uint32_t x = VIEW_STRIP_X(c), amount = c < DRONE_VOICES ? m->duck_amount[c] & 127u : 0u;
    int32_t top = (int32_t)(VIEW_STRIP_Y + 17u + line - view_strip_rise(level, line)), end = (int32_t)(VIEW_STRIP_Y + 16u + line), tall, cap;
    uint16_t ink = view_strip_full(m, c) && view_strip_knob(m, c, MIXER_LEVEL) == (int)VIEW_KNOB_TURQUOISE ? VIEW_WHITE : VIEW_TURQUOISE;
    if (!amount)
        return;
    tall = (int32_t)view_strip_rise(level, line) - (int32_t)view_strip_rise_q8(mixer_level_place_q8((int32_t)mixer_level_engine_q8(level) - (int32_t)amount * 256), line);
    tall = tall < 1 ? 1 : tall;                 /* a DUCK is a pixel at least */
    tall = top + tall > end ? end - top : tall;
    if (tall <= 0)
        return;
    if (view_strip_muted(m, c))
        ink = view_mix(view_strip_fill(m, c), ink, VIEW_MUTED_INK);
    cap = tall > 1 ? 2 : 1;
    FONT_RECT(x + 10u, (uint32_t)top, 3, (uint32_t)tall, ink);
    FONT_RECT(x + 7u, (uint32_t)(top + tall - cap), 9, (uint32_t)cap, ink);
}
static void view_strip(const view_model_t *m, uint32_t c)
{
    uint32_t x = VIEW_STRIP_X(c), send, line = VIEW_STRIP_H - 30u;
    const uint8_t *value = m->mixer[c];
    uint32_t pan = value[MIXER_PAN] > mixer_spec[MIXER_PAN].top ? mixer_spec[MIXER_PAN].top : value[MIXER_PAN];
    uint32_t level = c == MIXER_KICK ? value[MIXER_LEVEL] & 127u : mixer_fader_held(value[MIXER_LEVEL]);
    uint16_t edge = view_strip_line(m, c);
    FONT_RECT(x, VIEW_STRIP_Y, VIEW_STRIP_W, VIEW_STRIP_H, view_strip_fill(m, c));
    FONT_RECT(x + 4u, VIEW_STRIP_Y + 7u, VIEW_STRIP_W - 8u, 1, edge);                       /* the pan: a line, left to right */
    FONT_RECT(x + 4u + pan * (VIEW_STRIP_W - 12u) / mixer_spec[MIXER_PAN].top, VIEW_STRIP_Y + 4u, 4, 7, view_strip_ink(m, c, MIXER_PAN));
    FONT_RECT(x + 11u, VIEW_STRIP_Y + 16u, 1, line, edge);                                  /* the level: a fader, up is louder */
    FONT_RECT(x + 1u, VIEW_STRIP_Y + 14u + line - view_strip_rise(DRONE_FADER_UNITY, line), 4, 1, edge);   /* the mark of 0 dB: above it, a voice has up to 24 dB more */
    FONT_RECT(x + 5u, VIEW_STRIP_Y + 12u + line - view_strip_rise(level, line), 13, 5, view_strip_ink(m, c, MIXER_LEVEL));
    view_strip_duck(m, c, level, line);
    for (send = 0; send < 2u; send++) {         /* the sends: a thin bar each, up is more */
        uint32_t bx = x + 22u + send * 5u, high = (value[MIXER_SEND_DELAY + send] & 127u) * line / 127u;
        FONT_RECT(bx, VIEW_STRIP_Y + 16u, 3, line - high, view_strip_slot(m, c));
        FONT_RECT(bx, VIEW_STRIP_Y + 16u + line - high, 3, high, view_strip_ink(m, c, MIXER_SEND_DELAY + send));
    }
    font_draw_text(x + (VIEW_STRIP_W - font_text_width(m->post[c] ? "POST" : "PRE", 1)) / 2u, VIEW_STRIP_Y + VIEW_STRIP_H - 10u, 1, m->post[c] ? "POST" : "PRE", view_strip_text(m, c));
}

static void view_mixer_keys(const view_model_t *m)     /* the OP keys' boxes, fills only: white, a muted voice's pink, the open one's in the open fill */
{
    uint32_t c;
    for (c = 0; c < PANEL_CHANNELS; c++) {
        uint32_t x = VIEW_STRIP_X(c), on = view_mixer_channel(m) == c + 1u, heard = m->voices_heard >> c & 1u;
        char digit[2] = { (char)('1' + c), 0 };
        FONT_RECT(x, VIEW_MIXER_OP_Y, VIEW_STRIP_W, 16, on ? VIEW_OPEN : heard ? VIEW_WHITE : VIEW_PINK);
        font_draw_text(x + (VIEW_STRIP_W - font_text_width(digit, 2)) / 2u, VIEW_MIXER_OP_Y + 1u, 2, digit, !on ? VIEW_NIGHT : heard ? VIEW_WHITE : VIEW_PINK);
    }
}

static void view_duck_text(char *to, uint32_t amount)       /* a voice's DUCK in dB down, "-12", "OFF" with none */
{
    uint32_t down = drone_duck_db(amount);
    if (!(amount & 127u))
        view_put(to, "OFF");
    else
        view_put_number(view_put(to, down ? "-" : ""), down);
}
static void view_mixer_text(char *to, const view_model_t *m, uint32_t voice, uint32_t value)
{
    uint32_t at = m->mixer[voice][value];
    if (value == MIXER_PAN)
        view_pan_text(to, at > mixer_spec[MIXER_PAN].top ? mixer_spec[MIXER_PAN].top : at);
    else if (value == MIXER_LEVEL)
        view_level_text(to, voice == MIXER_KICK ? at & 127u : mixer_fader_held(at));
    else
        view_level_text(to, at & 127u);         /* a send is on the SQUARE curve, as a level up to 0 dB (T-032 part 1) */
}
/* the name and the value of right encoder n (a knob that holds nothing leaves its place empty): the name in the knob's colour (a DUCK's in turquoise), the value white, after a value in dB a small
 * DB (not after a pan or OFF), and by a voice's level locked on 0 dB the DJ filter's padlock. That the padlock is drawn only while a knob of this page holds that level is panel_mixer_value's
 * answer: with a channel open its KNOB1, with none the selection's knob; OCT- held, the knob holds the DUCK instead */
static void view_mixer_knob(const view_model_t *m, uint32_t channel, uint32_t n)
{
    static const char *const value_name[MIXER_NVALUE] = { "LEVEL", "PAN", "SEND 1", "SEND 2" };
    char name[8] = "OP1", text[8] = "";
    uint32_t voice = 0, value = 0, x = 8u + n * 58u;     /* a knob that holds nothing leaves them as they are */
    int held = panel_mixer_value(channel, m->mixer_pick, PANEL_ENC_VALUES + n, m->duck_held, &voice, &value);
    int duck = held && value == MIXER_DUCK;     /* OCT- held: the level is the voice's DUCK, in dB down, or OFF */
    if (voice == MIXER_KICK)                    /* with no channel: the selection's names, OP1 to OP5 and KICK (a knob with no strip holds nothing, and has no name) */
        view_put(name, "KICK");
    else
        name[2] = (char)('1' + voice);
    if (duck)
        view_duck_text(text, m->duck_amount[voice]);
    else if (held)
        view_mixer_text(text, m, voice, value);
    view_text(x, VIEW_MIXER_ROW_Y, 56, 1, !held ? "" : duck && channel ? "DUCK" : channel ? value_name[value] : name, duck ? VIEW_TURQUOISE : view_knob_colour(n, 255), 0);
    view_text(x, VIEW_MIXER_ROW_Y + 11u, 56, 2, text, VIEW_WHITE, 0);
    if (held && value != MIXER_PAN && text[0] != 'O') {     /* "-12" is 34 pixels wide: the unit, small, after it ("OFF" has none: no dB text starts with an O) */
        uint32_t at = x + font_text_width(text, 2) + 4u;
        font_draw_text(at, VIEW_MIXER_ROW_Y + 18u, 1, "DB", VIEW_LILAC);
        if (value == MIXER_LEVEL && voice < DRONE_VOICES && m->level_locked >> voice & 1u)      /* 16 pixels after the unit; a text that is not "0" (a lock the model says and the level does not) stays in the cell */
            view_lock_draw(at + 16u + VIEW_LOCK_W > x + 56u ? x + 56u - VIEW_LOCK_W : at + 16u, VIEW_MIXER_ROW_Y + 12u);
    }
}
static void view_mixer(const view_model_t *m, const view_model_t *shown, int all)
{
    uint32_t v, n, channel = view_mixer_channel(m);
    for (v = 0; v < PANEL_CHANNELS; v++)
        if (all || m->channel != shown->channel || m->post[v] != shown->post[v] || (m->voices_heard ^ shown->voices_heard) >> v & 1u
            || m->duck_amount[v] != shown->duck_amount[v] || !view_same(m->mixer[v], shown->mixer[v], sizeof m->mixer[v])
            || view_strip_knob(m, v, MIXER_LEVEL) != view_strip_knob(shown, v, MIXER_LEVEL))      /* the selection moved: this strip's fill is another knob's, or none */
            view_strip(m, v);
    if (all || m->channel != shown->channel || m->voices_heard != shown->voices_heard)
        view_mixer_keys(m);
    if (!all && m->channel == shown->channel && view_same(m->mixer, shown->mixer, sizeof m->mixer) && m->mixer_pick == shown->mixer_pick && m->level_locked == shown->level_locked
        && m->duck_held == shown->duck_held && view_same(m->duck_amount, shown->duck_amount, sizeof m->duck_amount))
        return;
    for (n = 0; n < MIXER_NVALUE; n++)
        view_mixer_knob(m, channel, n);
}

/* ---- the disruptors' pages ----
 * The disruptor as its values make it (not to a scale of time), yellow while a voice that is on takes some, lilac while
 * it is off:
 *   the noise   a step for each new value, longer as the RATE is lower, its heights by the BITS, its gaps by the DUST
 *   the pulse   closer as the RATE is higher, as wide as the WIDTH; a pulse SKIP leaves out is a dim outline
 *   the sine    more cycles as the FREQ is higher, bent over by FOLD, and with DRIFT its cycles are not all as long
 * Below it a dial for each right encoder, and the name and the value of the one turned last, with where the selected
 * voice takes the disruptor at the right. Over each voice's box: a bar as long as its amount, and an arrow down into
 * the box when it has some; yellow for the selected voice's. */
static void view_hz10_text(char *to, uint32_t hz10)     /* tenths of a hertz: "0.7 HZ", "172 HZ", "44K" */
{
    if (hz10 >= 10000u) {
        view_hz_text(to, (hz10 + 5u) / 10u);
    } else if (hz10 >= 1000u) {
        view_put(view_put_number(to, (hz10 + 5u) / 10u), " HZ");
    } else {
        to = view_put_number(to, hz10 / 10u);
        *to++ = '.';
        view_put(view_put_number(to, hz10 % 10u), " HZ");
    }
}
static void view_noise_rate_text(char *to, uint32_t rate)       /* new values a second */
{
    uint32_t step = drone_noise_step(rate);
    /* 43 Hz and more: 16 bits of the step times 44118 stays in 32; below: the step times 1000 does */
    view_hz10_text(to, step >> 22 ? (((step >> 16) * 44118u + 32768u) >> 16) * 10u : (((step * 1000u) >> 16) * 441u + 32768u) >> 16);
}
/* a disruptor's value as the screen says it: a rate or a frequency in hertz, the noise's bits, the pulse's width in
 * percent of its cycle, the DUST and the SKIP in percent of the values and the pulses left out (of 128, as the
 * engine takes them), the FOLD as how many times higher the sine goes (128 + 3 FOLD of 128), the DRIFT in semitones
 * each way (DRONE_RING_REACH at the top). 9735 of a phase step is a tenth of a hertz */
static void view_dis_fold_text(char *to, uint32_t fold)         /* "X2.0" */
{
    uint32_t tenths = ((128u + (fold & 127u) * 3u) * 10u + 64u) / 128u;
    to = view_put_number(view_put(to, "X"), tenths / 10u);
    *to++ = '.';
    view_put_number(to, tenths % 10u);
}
static void view_dis_text(char *to, uint32_t dis, uint32_t param, uint32_t value)
{
    const param_spec_t *spec = &drone_dis_spec[dis % DRONE_DISRUPTORS][param % DRONE_DIS_NPARAM];
    value = value > spec->top ? spec->top : value;
    if (dis == DRONE_DIS_NOISE && param == DRONE_NOISE_RATE)
        view_noise_rate_text(to, value);
    else if (dis == DRONE_DIS_CHOP && param == DRONE_CHOP_RATE)
        view_hz10_text(to, (drone_chop_step(value) + 4867u) / 9735u);
    else if (dis == DRONE_DIS_RING && param == DRONE_RING_FREQ)
        view_hz10_text(to, (drone_step_q8((int32_t)value * 256) + 4867u) / 9735u);
    else if (dis == DRONE_DIS_CHOP && param == DRONE_CHOP_WIDTH)
        view_put(view_put_number(to, ((value + 1u) * 100u + 64u) / 128u), "%");
    else if ((dis == DRONE_DIS_NOISE && param == DRONE_NOISE_DUST) || (dis == DRONE_DIS_CHOP && param == DRONE_CHOP_SKIP))
        view_percent_text(to, value, 128u);
    else if (dis == DRONE_DIS_RING && param == DRONE_RING_FOLD)
        view_dis_fold_text(to, value);
    else if (dis == DRONE_DIS_RING && param == DRONE_RING_DRIFT)
        view_put(view_put_number(to, (value * DRONE_RING_REACH + 63u) / 127u), " ST");
    else
        view_put_number(to, dis == DRONE_DIS_NOISE && param == DRONE_NOISE_BITS ? value + 1u : value);
}
/* the voice's line below the dials: the name and the value of the knob turned last (a disruptor's own three, then
 * the amount the selected voice takes), "DRIFT 12 ST", "TO OP1 100%" */
static void view_dis_line_text(char *text, const view_model_t *m, uint32_t dis, uint32_t touched, const char *to_voice)
{
    *text = 0;
    if (touched < DRONE_DIS_NPARAM)
        view_dis_text(view_put(view_put(text, panel_dis_knob_name[dis][touched]), " "), dis, touched, m->dis[dis][touched]);
    else if (touched == DRONE_DIS_NPARAM)       /* a gain for the noise, a depth for the others and for pitch and cutoff: a part of the whole */
        view_percent_text(view_put(view_put(text, to_voice), " "), m->dis_send[dis][m->selected % DRONE_VOICES] & 127u, 127u);
}

static int view_dis_on(const view_model_t *m, uint32_t dis)     /* a voice that is on takes some: the disruptor runs */
{
    uint32_t v, on = 0;
    for (v = 0; v < DRONE_VOICES; v++)
        on |= (m->voices_heard >> v & 1u) && (m->dis_send[dis % DRONE_DISRUPTORS][v] & 127u);
    return on != 0;
}

/* the picture: 104 points, two pixels each */
#define VIEW_DIS_POINTS 104
static void view_dis_picture(uint32_t dis, const uint8_t *value, uint8_t ink)
{
    uint32_t seed = 12345u, left = 0, phase = 0;
    int32_t i, y = 31, before = 31;
    view_canvas_start(224, 62, 1, VIEW_INK_DIM);
    for (i = 8; i < 216; i += 8)
        view_canvas_rect(i, 31, 4, 1, VIEW_INK_DIM);
    for (i = 0; i < VIEW_DIS_POINTS; i++) {
        if (dis == DRONE_DIS_NOISE) {
            uint32_t down = 127u - (value[DRONE_NOISE_RATE] & 127u);
            if (!left) {
                y = 31 - drone_noise_value(&seed, value[DRONE_NOISE_BITS], value[DRONE_NOISE_DUST]) * 27 / 32767;
                left = 1u + down * down / 400u;
            }
            left--;
        } else if (dis == DRONE_DIS_CHOP) {
            uint32_t down = 127u - (value[DRONE_CHOP_RATE] & 127u), cycle = 3u + down * down / 160u;
            uint32_t open = cycle * ((value[DRONE_CHOP_WIDTH] & 127u) + 1u) / 128u, at = (uint32_t)i % cycle;
            open = open ? open : 1u;
            if (!at) {                          /* a new cycle: a pulse left out is a dim outline */
                seed = seed * 1664525u + 1013904223u;
                left = (seed >> 8 & 127u) < (value[DRONE_CHOP_SKIP] & 127u);
                if (left) {
                    view_canvas_rect(8 + 2 * i, 8, 2, 46, VIEW_INK_DIM);
                    view_canvas_rect(8 + 2 * i, 8, 2 * (int32_t)open, 2, VIEW_INK_DIM);
                    view_canvas_rect(8 + 2 * (i + (int32_t)open), 8, 2, 46, VIEW_INK_DIM);
                }
            }
            y = !left && at < open ? 8 : 52;
            if (!i)
                before = y;
        } else {
            uint32_t step = 5162220u * (8u + (value[DRONE_RING_FREQ] & 127u));  /* 1 to 17 cycles across the picture */
            int32_t wander = (drone_lfo_wave(DRONE_LFO_SINE, (uint32_t)i * 82595524u) * (int32_t)(value[DRONE_RING_DRIFT] & 127u)) >> 15;
            y = 31 - drone_ring_fold(drone_lfo_wave(DRONE_LFO_SINE, phase), value[DRONE_RING_FOLD]) * 27 / 32767;
            phase += step + (uint32_t)((int32_t)(step >> 8) * wander);
            if (!i)
                before = y;
        }
        view_canvas_rect(8 + 2 * i, y < before ? y : before, 2, (y < before ? before - y : y - before) + 2, ink);
        before = y;
    }
    view_canvas_send(8, 30);
}

static void view_dis(const view_model_t *m, const view_model_t *shown, int all, uint32_t dis)
{
    const uint8_t *value = m->dis[dis], *send = m->dis_send[dis], *to = m->dis_to[dis];
    uint32_t selected = m->selected % DRONE_VOICES, touched = m->touched - PANEL_ENC_VALUES, n, v;
    int on = view_dis_on(m, dis), values_new = all || !view_same(value, shown->dis[dis], sizeof m->dis[dis]);
    int sends_new = all || m->selected != shown->selected || !view_same(send, shown->dis_send[dis], sizeof m->dis_send[dis]);
    char to_voice[8] = "TO OP1";
    to_voice[5] = (char)('1' + selected);
    if (values_new || on != view_dis_on(shown, dis))
        view_dis_picture(dis, value, on ? VIEW_INK_YELLOW : VIEW_INK_LILAC);
    for (n = 0; n < 4u; n++) {
        const param_spec_t *spec = panel_dis_spec(dis, PANEL_ENC_VALUES + n);
        uint32_t now = n < DRONE_DIS_NPARAM ? value[n] : send[selected] & 127u;
        const char *knob = n < DRONE_DIS_NPARAM ? panel_dis_knob_name[dis][n] : to_voice + 3;     /* under the dial OP1, on the value line TO OP1 */
        if (!values_new && !sends_new && m->touched == shown->touched)
            continue;
        now = now > spec->top ? spec->top : now;
        {
            view_dial_t dial = view_dial_of((int32_t)now * 256, 0, spec->top, VIEW_YELLOW);
            view_dial(n, &dial);
        }
        view_dial_name(n, knob, n == touched);
    }
    if (values_new || sends_new || m->touched != shown->touched) {
        char text[24];
        view_dis_line_text(text, m, dis, touched, to_voice);
        view_text(8, VIEW_DIAL_VALUE_Y, 136, 2, text, VIEW_WHITE, 0);
    }
    if (all || m->selected != shown->selected || !view_same(to, shown->dis_to[dis], sizeof m->dis_to[dis]))
        view_text(148, VIEW_DIAL_VALUE_Y, 84, 2, panel_to_name(dis, to[selected]), VIEW_LILAC, 1);
    if (sends_new) {
        FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
        for (v = 0; v < DRONE_VOICES; v++) {
            uint32_t x = 8u + v * VIEW_VOICE_STEP, amount = send[v] & 127u, w = amount * (VIEW_VOICE_W - 16u) / 127u;
            uint32_t middle = x + VIEW_VOICE_W - 6u;
            uint16_t colour = v == m->selected ? VIEW_YELLOW : VIEW_LILAC;
            FONT_RECT(x, VIEW_LINKS_Y + 6u, VIEW_VOICE_W - 16u, 5, VIEW_FAINT);
            if (!amount)
                continue;
            FONT_RECT(x, VIEW_LINKS_Y + 6u, w ? w : 1u, 5, colour);
            FONT_RECT(middle - 1u, VIEW_LINKS_Y + 2u, 3, 12, colour);
            FONT_RECT(middle - 5u, VIEW_LINKS_Y + 14u, 11, 2, colour);
            FONT_RECT(middle - 3u, VIEW_LINKS_Y + 16u, 7, 2, colour);
            FONT_RECT(middle - 1u, VIEW_LINKS_Y + 18u, 3, 2, colour);
        }
    }
}

/* ---- EDIT's menu ----
 * A box in the middle of the screen over the page: the title, the actions one to a line (the chosen one yellow with a
 * marker, the others lilac) and a last line for the two keys. The page is not drawn while it is open (nothing could
 * draw over it), and the whole page is drawn when it closes (view_show) */
#define VIEW_EDIT_W 192u
#define VIEW_EDIT_H 144u
#define VIEW_EDIT_X ((240u - VIEW_EDIT_W) / 2u)
#define VIEW_EDIT_Y ((240u - VIEW_EDIT_H) / 2u)
#define VIEW_EDIT_ROWS_Y (VIEW_EDIT_Y + 34u)
#define VIEW_EDIT_ROW_STEP 20u
#define VIEW_EDIT_HINT_Y (VIEW_EDIT_Y + VIEW_EDIT_H - 16u)
static void view_edit_menu(const view_model_t *m)
{
    char title[9] = "EDIT OP1";
    uint32_t row;
    title[7] = (char)('1' + m->edit_voice % DRONE_VOICES);
    FONT_RECT(VIEW_EDIT_X, VIEW_EDIT_Y, VIEW_EDIT_W, VIEW_EDIT_H, VIEW_NIGHT);
    view_frame(VIEW_EDIT_X, VIEW_EDIT_Y, VIEW_EDIT_W, VIEW_EDIT_H, 1, VIEW_LILAC);
    font_draw_text(VIEW_EDIT_X + 8u, VIEW_EDIT_Y + 8u, 2, title, VIEW_WHITE);
    for (row = 0; row < PANEL_EDIT_NACTION; row++) {
        uint32_t y = VIEW_EDIT_ROWS_Y + row * VIEW_EDIT_ROW_STEP, chosen = row == m->edit_choice;
        if (chosen)
            FONT_RECT(VIEW_EDIT_X + 8u, y + 3u, 8, 8, VIEW_YELLOW);
        font_draw_text(VIEW_EDIT_X + 24u, y, 2, panel_edit_name[row], chosen ? VIEW_YELLOW : VIEW_LILAC);
    }
    font_draw_text(VIEW_EDIT_X + 8u, VIEW_EDIT_HINT_Y, 1, PANEL_EDIT_HINT, VIEW_LILAC);
}

/* ---- the SEL page ----
 * KNOB1 is the clock's tempo, a dial (10 .. 300 BPM) with its BPM under it, and the marks of the LFOs that have an amount on it; KNOB2 to KNOB4 are the global key's ROOT, SCALE and MODE, each a name
 * where its dial would be (a list, as the STYLE is), the knob's name under it. The value line is the one turned last. The page's top line has SEL, the version and the
 * processor's load; the LFO key held, the path from the source LFO to the tempo, and in the band over the voices' boxes the row of the twelve LFOs */
static const char *const view_sel_name[PANEL_SEL_NKNOB] = { "TEMPO", "ROOT", "SCALE", "MODE" };
static const char *const view_root_name[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const char *const view_scale_name[DRONE_NSCALE] = { "MAJOR", "HARM MIN", "MELO MIN" };
static const char *const view_mode_name[7] = { "IONIAN", "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYD", "AEOLIAN", "LOCRIAN" };
/* the text of a list's value (`knob`: PANEL_SEL_ROOT .. MODE), in a column's 52 px: ROOT's note, SCALE's name, MODE's name on the major scale and its number on the others; a
 * value past its list's end is the end. Nothing for the tempo */
static void view_sel_list_text(char *to, const view_model_t *m, uint32_t knob)
{
    uint32_t scale = m->key_scale, mode = m->key_mode < 1u ? 1u : m->key_mode > 7u ? 7u : m->key_mode;
    *to = 0;
    if (knob == PANEL_SEL_ROOT)
        view_put(to, view_root_name[m->key_root < 12u ? m->key_root : 11u]);
    else if (knob == PANEL_SEL_SCALE)
        view_put(to, scale < DRONE_NSCALE ? view_scale_name[scale] : "OFF");
    else if (knob == PANEL_SEL_MODE && scale == DRONE_SCALE_MAJOR)
        view_put(to, view_mode_name[mode - 1u]);
    else if (knob == PANEL_SEL_MODE)
        view_put_number(to, mode);
}
/* the value line: the name and the value of what was turned last, "TEMPO 120 BPM", "ROOT C#", "MODE DORIAN" (the LFO key or the ENV key held: the source's amount onto the tempo, "TEMPO +40") */
static void view_sel_value_text(char *to, const view_model_t *m)
{
    uint32_t knob = (uint32_t)m->touched - PANEL_ENC_VALUES;
    *to = 0;
    if (view_held(m))
        view_cable_text(to, view_sel_name[PANEL_SEL_TEMPO], m->tempo_mod, view_held_from(m, 1));
    else if (knob == PANEL_SEL_TEMPO)
        view_put(view_put_number(view_put(to, "TEMPO "), view_tempo(m)), " BPM");
    else if (knob < PANEL_SEL_NKNOB)
        view_sel_list_text(view_put(view_put(to, view_sel_name[knob]), " "), m, knob);
}
/* a column's dial: the tempo's place in its range, a list's place in its list (ROOT, SCALE, MODE); the LFO key held: the tempo's is the turquoise one */
static view_dial_t view_sel_dial(const view_model_t *m, uint32_t n)
{
    uint32_t mode = m->key_mode < 1u ? 1u : m->key_mode > 7u ? 7u : m->key_mode;
    if (n == PANEL_SEL_TEMPO)
        return view_dial_of(((int32_t)view_tempo(m) - (int32_t)DRONE_TEMPO_LOW) * 256, 0, DRONE_TEMPO_HIGH - DRONE_TEMPO_LOW, view_held(m) ? VIEW_TURQUOISE : VIEW_YELLOW);
    return view_dial_of((int32_t)(n == PANEL_SEL_ROOT ? (m->key_root < 12u ? m->key_root : 11u) : n == PANEL_SEL_SCALE ? panel_scale_place(m->key_scale) : mode - 1u) * 256, 0,
                        n == PANEL_SEL_ROOT ? 11u : n == PANEL_SEL_SCALE ? DRONE_NSCALE : 6u, VIEW_YELLOW);
}
static int view_sel_bright(const view_model_t *m, uint32_t n)     /* the name of the knob turned last is the white one; the LFO key held: the tempo's */
{
    return view_held(m) ? n == PANEL_SEL_TEMPO : m->touched == PANEL_ENC_VALUES + n;
}
/* the large lines above the dials, so that the tempo and the key are read at a glance: "120 BPM", "G HARM MIN", "MODE 3" (on MAJOR the mode's name); "SCALE OFF" alone with no scale */
static void view_sel_lines(char line[3][16], const view_model_t *m)
{
    char *end;
    view_put(view_put_number(line[0], view_tempo(m)), " BPM");
    if (m->key_scale >= DRONE_NSCALE) {
        view_put(line[1], "SCALE OFF");
        return;
    }
    end = view_put(line[1], view_root_name[m->key_root < 12u ? m->key_root : 11u]);
    view_sel_list_text(view_put(end, " "), m, PANEL_SEL_SCALE);
    view_sel_list_text(view_put(line[2], "MODE "), m, PANEL_SEL_MODE);
}
static void view_sel_top(const view_model_t *m)
{
    if (view_held(m)) {                         /* the path, as the bank's: the source in turquoise, then the tempo */
        char from[8];
        uint32_t x;
        view_held_name(from, view_held_from(m, 1));
        x = 8u + font_text_width(from, 2) + 14u;
        font_draw_text(8, 6, 2, from, VIEW_TURQUOISE);
        font_draw_text(x, 6, 2, ">", VIEW_LILAC);
        font_draw_text(x + 24u, 6, 2, view_sel_name[PANEL_SEL_TEMPO], VIEW_LILAC);
    } else {
        font_draw_text(8, 6, 2, panel_page_name[PANEL_SEL], VIEW_YELLOW);        /* the load is view_sel's: it changes four times a second, and only its own place is drawn again */
        font_draw_text(56, 6, 2, APP_VERSION, VIEW_WHITE);
    }
}
static void view_sel(const view_model_t *m, const view_model_t *shown, int all)
{
    int held = view_held(m), envs = view_env_amounts(m), held_new = all || held != view_held(shown) || envs != view_env_amounts(shown);
    char text[24] = "", was[24] = "", line[3][16] = { "", "", "" }, line_was[3][16] = { "", "", "" };   /* all of each is compared: no byte is left as it was */
    uint32_t n;
    view_sel_lines(line, m);
    view_sel_lines(line_was, shown);
    for (n = 0; n < 3u; n++)
        if (all || !view_same(line[n], line_was[n], sizeof line[n]))
            view_text(8, n ? 36u + n * 22u : 30u, 224, n ? 2 : 3, line[n], n ? VIEW_LILAC : VIEW_WHITE, 0);     /* 30, 58 and 80: above the dials' rings */
    for (n = 0; n < PANEL_SEL_NKNOB; n++) {
        view_dial_t now = view_sel_dial(m, n), before = view_sel_dial(shown, n);
        if (n == PANEL_SEL_TEMPO && (held_new || !view_same(m->tempo_mod, shown->tempo_mod, sizeof m->tempo_mod) || view_held_from(m, 1) != view_held_from(shown, 1)))
            view_cable_marks(n, m->tempo_mod, view_held_from(m, 1));
        if (held_new || !view_same(&now, &before, sizeof now))
            view_dial(n, &now);
        if (held_new || view_sel_bright(m, n) != view_sel_bright(shown, n))
            view_dial_name(n, view_sel_name[n], view_sel_bright(m, n));
    }
    view_sel_value_text(text, m);
    view_sel_value_text(was, shown);
    if (held_new || !view_same(text, was, sizeof text)) {
        FONT_RECT(8, VIEW_DIAL_VALUE_Y, 224, 14, VIEW_NIGHT);
        view_text(8, VIEW_DIAL_VALUE_Y, 224, 2, text, VIEW_WHITE, 0);
    }
    if (!held && (held_new || m->load_percent != shown->load_percent)) {        /* the load, at the top's right: its own place only */
        char load[8] = "";
        view_put(view_put_number(load, m->load_percent), "%");
        view_text(176, 6, 56, 2, load, VIEW_WHITE, 1);
    }
    if (held) {                                 /* the row of the twelve LFOs in the place over the voices' boxes, or of the twelve envelopes */
        if (held_new)
            FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
        if (envs)
            view_env_row(m, shown, VIEW_LINKS_Y, held_new);
        else
            view_bank_row(m, shown, VIEW_LINKS_Y, held_new);
    } else if (held_new) {
        FONT_RECT(0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y, VIEW_NIGHT);
    }
}

/* ---- all of it ---- */
static view_model_t view_shown;
static uint8_t view_all = 1;

static void view_reset(void)                    /* the next view_show draws everything */
{
    view_all = 1;
}

static void view_show(const view_model_t *m)
{
    const view_model_t *shown = &view_shown;
    int all = view_all || (shown->edit_open && !m->edit_open), page_new = all || m->page != shown->page;
    int eoc = panel_page_eoc(m->page), play = m->page == PANEL_PLAY, mixer = m->page == PANEL_MIXER, dis = panel_page_dis(m->page);
    int kick = m->page == PANEL_KICK, seq = m->page == PANEL_SEQ;
    int bank = m->page == PANEL_BANK, sel = m->page == PANEL_SEL, envp = m->page == PANEL_ENV, bare = bank || sel || envp || (seq && m->seq_which);     /* the bank's page, the SEL page, the ENV page and SEQ n's have no voice's box */
    int row_new = all || eoc != panel_page_eoc(shown->page) || play != (shown->page == PANEL_PLAY)
               || dis != panel_page_dis(shown->page) || bank != (shown->page == PANEL_BANK) || sel != (shown->page == PANEL_SEL) || kick != (shown->page == PANEL_KICK)
               || seq != (shown->page == PANEL_SEQ) || envp != (shown->page == PANEL_ENV) || (seq && (m->seq_which != 0) != (shown->seq_which != 0));
    int top_new = page_new || (sel && view_held_from(m, 1) != view_held_from(shown, 1))
               || (play && (m->style != shown->style || m->freq != shown->freq || m->lfo_held != shown->lfo_held))
               || (play && (view_env_amounts(m) != view_env_amounts(shown) || (view_env_amounts(m) && view_env_shown(m) != view_env_shown(shown))))
               || (envp && view_env_top_new(m, shown))
               || (play && m->lfo_held && (view_bank_lfo(m) != view_bank_lfo(shown)
                                           || view_bank_own(m, DRONE_BANK_SHAPE) != view_bank_own(shown, DRONE_BANK_SHAPE)))
               || (mixer && (m->channel != shown->channel || !view_same(m->post, shown->post, sizeof m->post)))
               || (dis >= 0 && view_dis_on(m, (uint32_t)dis) != view_dis_on(shown, (uint32_t)dis))
               || (bank && view_bank_top_new(m, shown))
               || ((kick || seq) && (m->lfo_held != shown->lfo_held || (view_env_amounts(m) ? view_held_from(m, 0) : 0u) != (view_env_amounts(shown) ? view_held_from(shown, 0) : 0u)))
               || (seq && view_seq_top_new(m, shown))
               || view_preview_new(m, shown)
               || ((kick || seq) && m->lfo_held && (view_bank_lfo(m) != view_bank_lfo(shown)
                                           || view_bank_own(m, DRONE_BANK_SHAPE) != view_bank_own(shown, DRONE_BANK_SHAPE)));
    uint32_t i;

    if (m->edit_open) {                         /* the menu over the page as it is: only the menu changes */
        if (!shown->edit_open || m->edit_choice != shown->edit_choice || m->edit_voice != shown->edit_voice || view_all)
            view_edit_menu(m);
        view_shown = *m;
        view_all = 0;
        return;
    }
    if (all)
        FONT_RECT(0, 0, 240, 240, VIEW_NIGHT);
    if (all || m->faults != shown->faults) {    /* a crash before this start; the audio hardware did not start */
        FONT_RECT(0, 0, 120, 2, m->faults & VIEW_CRASHED ? VIEW_YELLOW : VIEW_NIGHT);
        FONT_RECT(120, 0, 120, 2, m->faults & VIEW_NO_AUDIO ? VIEW_PINK : VIEW_NIGHT);
    }

    if (!bare && (row_new || m->selected != shown->selected)) {        /* the voice, or the end of the chain in its place */
        char name[4] = "OP1", dis_name[4] = "DS1";
        name[2] = (char)(kick || seq ? '1' + MIXER_KICK : '1' + m->selected);
        dis_name[2] = (char)('1' + dis);
        FONT_RECT(8, 4, 40, 18, VIEW_WHITE);
        font_draw_text(11, 6, 2, eoc ? "EOC" : dis >= 0 ? dis_name : name, VIEW_NIGHT);
    }
    if (row_new && !all)                        /* a patch gives way to the end of the chain, or the other way */
        FONT_RECT(0, 23, 240, VIEW_VOICES_Y - 23u, VIEW_NIGHT);
    if (top_new) {
        FONT_RECT(bare ? 8 : 56, 4, bare ? 224 : 176, 18, VIEW_NIGHT);      /* the bank's page and the SEL page have no voice's box */
        if (sel) {                              /* SEL, the version and the load; the LFO key held: the path to the tempo */
            view_sel_top(m);
        } else if (mixer) {                     /* MIX, the selected channel, and where its sends are taken */
            char channel[16] = "MIX OP1 ";
            channel[6] = (char)('0' + m->channel);
            view_put(channel + 8, m->post[(m->channel - 1u) % PANEL_CHANNELS] ? "POST" : "PRE");
            if (!m->channel || (m->channel > DRONE_VOICES && m->channel != MIXER_KICK + 1u))
                channel[3] = 0;
            font_draw_text(232u - font_text_width(channel, 2), 6, 2, channel, VIEW_LILAC);
        } else if (dis >= 0) {                  /* which disruptor, and if it runs */
            const char *state = view_dis_on(m, (uint32_t)dis) ? "ON" : "OFF";
            font_draw_text(56, 6, 2, panel_dis_name[dis], VIEW_WHITE);
            font_draw_text(232u - font_text_width(state, 2), 6, 2, state, view_dis_on(m, (uint32_t)dis) ? VIEW_VIOLET : VIEW_LILAC);
        } else if (bank && view_held(m)) {      /* the LFO key or the ENV key held: from the source to the shown LFO */
            view_bank_path(m);
        } else if (bank) {
            view_bank_top(m);
        } else if (envp) {
            view_env_top(m);
        } else if ((play || kick || seq) && view_env_amounts(m)) {     /* the ENV key held: the envelope its cables are of */
            char env[8];
            view_put_number(view_put(env, "ENV "), view_env_shown(m) + 1u);
            font_draw_text(bare ? 8 : 56, 6, 2, env, VIEW_TURQUOISE);
        } else if ((play || kick || seq) && m->lfo_held) {     /* the LFO key held: the current LFO, and its wave's name, or just chosen the wave itself */
            char lfo[8];
            const char *wave = view_bank_shape_name[view_bank_own(m, DRONE_BANK_SHAPE)];
            view_put_number(view_put(lfo, "LFO "), view_bank_lfo(m) + 1u);
            font_draw_text(bare ? 8 : 56, 6, 2, lfo, VIEW_TURQUOISE);
            if (!view_preview_on(m)) {          /* no room for the name after the number and a space (SOFT RANDOM): at half the size, in the line's middle */
                uint32_t scale = (bare ? 8u : 56u) + font_text_width(lfo, 2) + 12u + font_text_width(wave, 2) > 232u ? 1u : 2u;
                font_draw_text(232u - font_text_width(wave, scale), scale == 1u ? 9u : 6u, scale, wave, VIEW_LILAC);
            }
        } else if (kick) {                      /* KICK, and SEQ in lilac: the page that hits it */
            font_draw_text(56, 6, 2, panel_page_name[PANEL_KICK], VIEW_WHITE);
            font_draw_text(232u - font_text_width(panel_page_name[PANEL_SEQ], 2), 6, 2, panel_page_name[PANEL_SEQ], VIEW_LILAC);
        } else if (seq) {                       /* SEQ, the DICE in lilac, and what ALGORITHM holds; SEQ n: its number, the DICE, what takes it */
            view_seq_top(m);
        } else if (play) {                      /* the voice's style and its frequency */
            char hz[12];
            int on_note = view_freq_note_text(hz, m->freq);  /* on a note: its name in the place of the hertz, in white when the global key has the note: a note out of the key is lilac, and is taken as any other */
            if (!on_note)
                view_freq_text(hz, m->freq);
            font_draw_text(56, 6, 2, style_list[m->style < STYLE_NSTYLE ? m->style : 0u].name, VIEW_WHITE);
            font_draw_text(232u - font_text_width(hz, 2), 6, 2, hz, on_note && view_pitch_in_key(m, m->freq / 128u) ? VIEW_WHITE : VIEW_LILAC);
        } else {
            const char *page_name = m->page == PANEL_VOICE ? "PATCH" : panel_page_name[m->page < PANEL_NPAGE ? m->page : PANEL_VOICE];
            font_draw_text(232u - font_text_width(page_name, 2), 6, 2, page_name, VIEW_LILAC);
        }
        if (view_preview_on(m))
            view_preview(m);
    }

    if ((bank || envp) && !view_held(m) && (top_new || view_bank_beat_lit(m) != view_bank_beat_lit(shown)))
        view_bank_beat(m);

    if (eoc)
        view_eoc(m, shown, row_new, page_new);
    else if (play)
        view_play(m, shown, row_new);
    else if (kick)
        view_kick(m, shown, row_new);
    else if (seq)
        view_seq(m, shown, row_new);
    else if (dis >= 0)
        view_dis(m, shown, row_new, (uint32_t)dis);
    else if (bank)
        view_bank(m, shown, row_new);
    else if (envp)
        view_env(m, shown, row_new);
    else if (sel)
        view_sel(m, shown, row_new);
    else
        view_patch(m, shown, row_new, page_new || row_new);

    if (!mixer && (all || m->voices_heard != shown->voices_heard || m->selected != shown->selected || shown->page == PANEL_MIXER))
        for (i = 0; i < VIEW_BOXES; i++) {      /* filled: heard; an outline: muted; the yellow mark: the knobs are this one's. The last one is the kick's, "6" */
            uint32_t box = i < DRONE_VOICES ? i : MIXER_KICK, x = 8u + i * VIEW_VOICE_STEP, on = m->voices_heard >> box & 1u;
            char digit[2] = { (char)('1' + box), 0 };
            FONT_RECT(x, VIEW_VOICES_Y, VIEW_VOICE_W, 18, on ? VIEW_WHITE : VIEW_NIGHT);
            if (!on)
                view_frame(x, VIEW_VOICES_Y, VIEW_VOICE_W, 18, 2, VIEW_DIM);
            font_draw_text(x + (VIEW_VOICE_W - font_text_width(digit, 2)) / 2u, VIEW_VOICES_Y + 2u, 2, digit, on ? VIEW_NIGHT : VIEW_LILAC);
            FONT_RECT(x, VIEW_VOICES_Y + 20u, VIEW_VOICE_W, 4, i == m->selected ? VIEW_YELLOW : VIEW_NIGHT);
        }

    if (all || m->load_percent != shown->load_percent) {        /* the load: a thin line; pink when the sound is near breaking up */
        uint32_t w = (m->load_percent > 100u ? 100u : m->load_percent) * 240u / 100u;
        FONT_RECT(0, 238, w, 2, m->load_percent > 80u ? VIEW_PINK : VIEW_DIM);
        FONT_RECT(w, 238, 240u - w, 2, VIEW_NIGHT);
    }
    view_shown = *m;
    view_all = 0;
}

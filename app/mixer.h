/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The mixer: a channel for each voice, after its patch, and one for the kick (OP6's, the sixth strip: MIXER_KICK). A channel has the voice's level, its pan, and two sends:
 * send 1 into the delay, send 2 into the reverb (the delay's echoes go into the reverb too). A channel's sends are
 * taken before its level (PRE: the voice can be out of the mix and still in the effects) or after it (POST).
 * A knob's place p of a level or a send is on the SQUARE curve up to 0 dB (T-032 part 1; Kevin, 2026-12-22: the sends "are too reactive, I don't have enough control", "make the db curve less
 * EXP", his D6 "SQUARE", D7 "Sends and LEVEL"): a gain of (p / 127)^2, 0 OFF, 127 0 dB, 64 -12 dB. A voice's level goes on above 0 dB to DRONE_FADER_TOP as it did, 0.39 dB a place to +24 dB
 * (the SQUARE curve would stop at +6.8 dB there); the kick's stops at 0 dB, at 127. The curve is a map in front of the engine (mixer_apply), which works as ever in its own units: a level as
 * the fader's place (0.39 dB a place, drone_fader_q8; what a cable, a design and the DUCK move), a send as a straight gain, each now with a fine part of 1/256 of a place so that no click is
 * dead. A DUCK amount is not on the curve: 0 .. 127, 0.39 dB a place (drone_duck_db).
 * A channel can be muted: the voice still runs, its level and its sends go to nothing (the engine's `muted`).
 * A voice's channel has a DUCK too: how far a hit of the kick pulls it down, 0 OFF .. 127 (drone_duck_db). It is not one of the four values (loops over them draw
 * the row's four): the instrument keeps it beside the channel, and the kick's channel has none.
 * mixer_apply() puts a channel and its DUCK into the engine's controls for its voice, mixer_apply_kick() for the kick. */
#pragma once
#include <stdint.h>
#include "drone.h"

enum { MIXER_LEVEL, MIXER_PAN, MIXER_SEND_DELAY, MIXER_SEND_REVERB, MIXER_NVALUE };
#define MIXER_DUCK MIXER_NVALUE         /* what panel_mixer_value gives for a channel's DUCK: after its four values, which it is not one of */
#define MIXER_PAN_CENTRE 64             /* 0: all to the left; 128: all to the right, as far */
#define MIXER_FADER_DB 50               /* the fader's 0.39 dB a place: 50 dB over 127 places, as a voice's level goes above 0 dB (DRONE_FADER_UNITY) up to DRONE_FADER_TOP */
static const param_spec_t mixer_spec[MIXER_NVALUE] = {
    [MIXER_LEVEL] = { 127, 4, 64 },             /* 12 dB down, a quarter, as 96 was on the fader's curve: all the voices at once stay below the sum's flat top. Its top is the kick's and the DUCK's: see mixer_fader_turned for a voice's */
    [MIXER_PAN] = { 2 * MIXER_PAN_CENTRE, 4, MIXER_PAN_CENTRE },
    [MIXER_SEND_DELAY] = { 127, 4, 64 }, [MIXER_SEND_REVERB] = { 127, 4, 64 },        /* 12 dB down, as 32 was on the straight gain */
};

typedef struct {
    uint8_t value[MIXER_NVALUE];
    uint8_t post;                       /* the two sends are taken after the level */
} mixer_channel_t;

static mixer_channel_t mixer_channel_new(void)
{
    mixer_channel_t channel = { .post = 0 };
    uint32_t n;
    for (n = 0; n < MIXER_NVALUE; n++)
        channel.value[n] = mixer_spec[n].start;
    return channel;
}

/* ---- the SQUARE curve (made by tools/mixer_curves.py from drone_fader_q8; tests/panel_test.c checks them against their laws) ----
 * mixer_level_q8: for each place p of a level up to 0 dB, the engine's fader place, in 1/256 of a place, whose gain (drone_between on drone_fader_q8) is nearest to (p / 127)^2: the engine's own
 * curve turned round, so below the fader's place 1 (-50 dB), where the engine goes in a straight line to 0, places 1 to 7 are heard too (the formula of the spec, 127 * 256 - 256 * 40 * log10(127 / p)
 * / 0.3937, has them under 0 and silent). mixer_square_db: 40 * log10(127 / p), rounded, the dB the screen says */
static const uint16_t mixer_level_q8[128] = {
    0, 5, 19, 43, 76, 119, 174, 235, 1280, 2597, 3812, 4886, 5849, 6768, 7605, 8388,
    9110, 9797, 10444, 11055, 11631, 12182, 12707, 13208, 13689, 14152, 14597, 15019, 15432, 15829, 16212, 16582,
    16940, 17287, 17625, 17952, 18269, 18581, 18882, 19176, 19462, 19740, 20012, 20278, 20538, 20792, 21040, 21283,
    21521, 21755, 21982, 22206, 22425, 22640, 22851, 23059, 23262, 23461, 23658, 23852, 24042, 24228, 24412, 24593,
    24771, 24945, 25118, 25288, 25455, 25620, 25783, 25943, 26102, 26256, 26410, 26562, 26711, 26860, 27004, 27150,
    27290, 27431, 27569, 27707, 27842, 27976, 28108, 28238, 28367, 28495, 28621, 28746, 28869, 28991, 29112, 29232,
    29350, 29468, 29583, 29699, 29811, 29924, 30035, 30145, 30254, 30362, 30470, 30575, 30681, 30785, 30888, 30991,
    31091, 31192, 31291, 31390, 31489, 31584, 31681, 31777, 31870, 31965, 32057, 32149, 32242, 32332, 32422, 32512,
};
static const uint8_t mixer_square_db[128] = {
    0, 84, 72, 65, 60, 56, 53, 50, 48, 46, 44, 42, 41, 40, 38, 37, 36, 35, 34, 33, 32, 31, 30, 30, 29, 28, 28, 27, 26, 26, 25, 24,
    24, 23, 23, 22, 22, 21, 21, 21, 20, 20, 19, 19, 18, 18, 18, 17, 17, 17, 16, 16, 16, 15, 15, 15, 14, 14, 14, 13, 13, 13, 12, 12,
    12, 12, 11, 11, 11, 11, 10, 10, 10, 10, 9, 9, 9, 9, 8, 8, 8, 8, 8, 7, 7, 7, 7, 7, 6, 6, 6, 6, 6, 5, 5, 5,
    5, 5, 5, 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0,
};

static uint32_t mixer_send_q8(uint32_t send)    /* a send's place as the engine's straight gain, 1/256 of a place: (p / 127)^2 of its top, 127 * 256, rounded; a byte over 127 is its low seven bits */
{
    send &= 127u;
    return (send * send * 256u + 63u) / 127u;
}
static uint32_t mixer_level_engine_q8(uint32_t level)   /* a level's place (a voice's to DRONE_FADER_TOP, held) as the engine's fader place, 1/256 of a place: the curve, or over 0 dB the place itself */
{
    level = level > DRONE_FADER_TOP ? DRONE_FADER_TOP : level;
    return level <= DRONE_FADER_UNITY ? mixer_level_q8[level] : level * 256u;
}
/* the way back, for the screen and for a saved value of before: the knob's place, in 1/256 of a place, of a straight gain in 1/256 of a place (0 .. 127 * 256, 0 dB at the top): 127 * sqrt(gain /
 * (127 * 256)) places, which is sqrt(gain * 127 * 256) in 1/256 of one, its integer square root, rounded down (a bit at a time: 16 steps, no divide) */
static uint32_t mixer_place_of_gain_q8(uint32_t gain_q8)
{
    uint32_t rest = (gain_q8 > 127u * 256u ? 127u * 256u : gain_q8) * 127u * 256u, root = 0, bit = 1u << 30, n;
    for (n = 0; n < 16u; n++, bit >>= 2) {      /* 127 * 256 * 127 * 256 is under 2^30 */
        if (rest >= root + bit) {
            rest -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
    }
    return root;
}
static uint32_t mixer_level_place_q8(int32_t level_q8)  /* the knob's place, 1/256 of a place, of the engine's fader place `level_q8` (0 at 0 and under it; over 0 dB the place itself) */
{
    return level_q8 <= 0 ? 0u : level_q8 >= 127 * 256 ? (uint32_t)level_q8 : mixer_place_of_gain_q8((uint32_t)drone_between(drone_fader_q8, level_q8));
}
/* a saved level of before the curve (layout 32 or older: a fader's place) as the nearest place of the curve, round(127 * sqrt(gain)), of the same loudness; above 0 dB as it is (store.h) */
static uint32_t mixer_level_place(uint32_t level)
{
    return level > DRONE_FADER_UNITY ? level : (mixer_place_of_gain_q8(drone_fader_q8[level]) + 128u) >> 8;
}
static uint32_t mixer_send_place(uint32_t send)         /* the same for a saved send of before (a straight gain, 0 .. 127; a byte over 127 is its low seven bits) */
{
    return (mixer_place_of_gain_q8((send & 127u) * 256u) + 128u) >> 8;
}

#define MIXER_ALL_MUTED ((1u << DRONE_VOICES) - 1u)     /* the mutes' bits: bit n is voice n */
#define MIXER_KICK 5u                   /* the kick's channel: OP6's, the sixth strip; its mute is bit 5 of the mutes */
#define MIXER_KICK_MUTED (1u << MIXER_KICK)
/* the mutes of a first start, with nothing saved, and of a record of a layout that had no mutes: voice 1 heard, the others muted, the kick heard */
#define MIXER_MUTED_FRESH (MIXER_ALL_MUTED & ~1u)
/* the mixer's selection (T-032 part 4; Kevin, 2026-12-22: with no channel open the four knobs "already select the mixer levels; I want that to stay", "By default, select the first three plus
 * the kick", "I press the four pads I want", his D3 "Any four of the six", D4 "Left to right as on the screen", D5 "One selection"): which of the six strips (the voices, then the kick) the
 * four knobs hold, as a mask of six bits, bit n the strip n. One to four bits are set; knob n holds the n-th strip of the mask, the lowest first, so the order is the screen's, left to right,
 * with no twin and no disorder possible. SAVE keeps it as the mask XOR MIXER_PICK_START (store_pick_save), so a record that has none says 0 and loads the start one. */
#define MIXER_PICK_START (1u | 1u << 1 | 1u << 2 | 1u << MIXER_KICK)      /* a first start, and an older record's: OP1, OP2, OP3 and the kick (bit MIXER_KICK) */
#define MIXER_PICK_KNOBS MIXER_NVALUE   /* the four right knobs */
#define MIXER_PICK_NONE (MIXER_KICK + 1u)       /* what mixer_pick_strip gives a knob that holds no strip */
static uint32_t mixer_pick_strip(uint32_t pick, uint32_t knob)      /* the strip (0 .. MIXER_KICK) knob `knob` holds in the selection `pick`, or MIXER_PICK_NONE */
{
    uint32_t strip;
    for (strip = 0; strip < MIXER_PICK_NONE; strip++)
        if (pick >> strip & 1u && !knob--)
            return strip;
    return MIXER_PICK_NONE;
}
static int mixer_pick_valid(uint32_t pick)      /* a selection: no bit past the sixth strip, one to four bits set (a stored one that is not is the start one) */
{
    uint32_t strip, count = 0;
    for (strip = 0; strip < MIXER_PICK_NONE; strip++)
        count += pick >> strip & 1u;
    return !(pick >> MIXER_PICK_NONE) && count >= 1u && count <= MIXER_PICK_KNOBS;
}

/* the mutes a start takes from a record (`saved`: bit n, voice n is muted, bit MIXER_KICK the kick; the other bits are dropped): exactly as saved, every voice
 * muted too, so a start can be silent (Kevin, 2026-12-20, his D12: "Start exactly as saved"; until then a start unmuted voice 1 when all five were muted) */
static uint32_t mixer_muted_at_start(uint32_t saved)
{
    return saved & (MIXER_ALL_MUTED | MIXER_KICK_MUTED);
}

/* a value after its knob's steps (its smallest ones: panel_knob_steps), or with `snap` after its clicks to the next
 * of its places (param_snapped). The pan stops in the centre when a turn goes over it, so the centre is there from
 * any place; the next turn leaves it */
static uint32_t mixer_turned(uint32_t value_of, uint32_t value, int32_t steps, int snap)
{
    param_spec_t spec = mixer_spec[value_of % MIXER_NVALUE];
    int32_t to;
    spec.per_click = 1;
    to = snap ? param_snapped(&spec, (int32_t)value, steps) : param_turned(&spec, (int32_t)value, steps);
    if (value_of == MIXER_PAN && ((value < MIXER_PAN_CENTRE && to > MIXER_PAN_CENTRE) || (value > MIXER_PAN_CENTRE && to < MIXER_PAN_CENTRE)))
        to = MIXER_PAN_CENTRE;
    return (uint32_t)to;
}

static uint32_t mixer_fader_held(uint32_t level)        /* a voice's level within the fader: a byte over DRONE_FADER_TOP is its top */
{
    return level > DRONE_FADER_TOP ? DRONE_FADER_TOP : level;
}
/* a voice's level after its knob's steps, or with `snap` after its clicks to the next of its places: silent, the start (12 dB down), 0 dB and the top (+24 dB). As the pan
 * does at its centre, a turn that goes over 0 dB from either side stops on it, so 0 dB is there from any place; the next turn goes on */
static uint32_t mixer_fader_turned(uint32_t level, int32_t steps, int snap)
{
    static const int32_t place[4] = { 0, 64, DRONE_FADER_UNITY, DRONE_FADER_TOP };
    int32_t from = (int32_t)mixer_fader_held(level), to;
    if (snap)
        return (uint32_t)param_snapped_among(place, 4, from, steps);
    to = from + (steps > place[3] ? place[3] : steps < -place[3] ? -place[3] : steps);
    to = to < place[0] ? place[0] : to > place[3] ? place[3] : to;
    return (uint32_t)((from < place[2] && to > place[2]) || (from > place[2] && to < place[2]) ? place[2] : to);
}
/* a level of a channel (MIXER_KICK is the kick's) after its knob's steps: the kick's is 0 .. 127, a voice's the fader's */
static uint32_t mixer_level_turned(uint32_t strip, uint32_t level, int32_t steps, int snap)
{
    return strip == MIXER_KICK ? mixer_turned(MIXER_LEVEL, level, steps, snap) : mixer_fader_turned(level, steps, snap);
}

/* a channel's DUCK after its knob's steps: the level's, as a fader's, and it never snaps (the snap key is what holds the DUCK on the level's knob) */
static uint32_t mixer_duck_turned(uint32_t duck, int32_t steps)
{
    return mixer_turned(MIXER_LEVEL, duck, steps, 0);
}

static uint32_t mixer_level_db(uint32_t level)          /* how far below 0 dB a level's (or a send's) place is on the SQUARE curve, in dB (rounded): 0 at 0 dB and above; not for place 0 */
{
    return mixer_square_db[level > DRONE_FADER_UNITY ? DRONE_FADER_UNITY : level];
}
static uint32_t mixer_level_up_db(uint32_t level)       /* how far above 0 dB it is, in dB (rounded): 0 at 0 dB and below, 24 at DRONE_FADER_TOP */
{
    level = level > DRONE_FADER_TOP ? DRONE_FADER_TOP : level;
    return level > DRONE_FADER_UNITY ? ((level - DRONE_FADER_UNITY) * MIXER_FADER_DB + 63u) / 127u : 0u;
}

static int8_t mixer_pan(const mixer_channel_t *channel)     /* the engine's pan: -64 .. 64 */
{
    uint32_t pan = channel->value[MIXER_PAN] > mixer_spec[MIXER_PAN].top ? mixer_spec[MIXER_PAN].top : channel->value[MIXER_PAN];
    return (int8_t)((int32_t)pan - MIXER_PAN_CENTRE);
}
/* a channel into a voice's controls with the engine's values of its level and its sends as they come (`level_q8` a fader's place, the sends straight gains, all in 1/256 of a place: the whole
 * place and its fine part), its pan, PRE or POST, its DUCK and its mute. mixer_apply gives it the SQUARE curve's; the tests give it the places of before (their seam onto the engine) */
static void mixer_apply_q8(const mixer_channel_t *channel, uint32_t level_q8, uint32_t send_q8, uint32_t send_reverb_q8, uint32_t duck, int muted, drone_voice_controls_t *patch)
{
    patch->duck = (uint8_t)(duck & 127u);
    patch->param[DRONE_LEVEL] = (uint8_t)(level_q8 >> 8), patch->level_fine = (uint8_t)(level_q8 & 255u);
    patch->level_log = 1;
    patch->pan = mixer_pan(channel);
    patch->send = (uint8_t)(send_q8 >> 8), patch->send_fine = (uint8_t)(send_q8 & 255u);
    patch->send_reverb = (uint8_t)(send_reverb_q8 >> 8), patch->send_reverb_fine = (uint8_t)(send_reverb_q8 & 255u);
    patch->post = channel->post != 0;
    patch->muted = muted != 0;
}
static void mixer_apply(const mixer_channel_t *channel, uint32_t duck, int muted, drone_voice_controls_t *patch)
{
    mixer_apply_q8(channel, mixer_level_engine_q8(channel->value[MIXER_LEVEL]), mixer_send_q8(channel->value[MIXER_SEND_DELAY]), mixer_send_q8(channel->value[MIXER_SEND_REVERB]),
                   duck, muted, patch);
}
static void mixer_apply_kick(const mixer_channel_t *channel, int muted, volatile drone_kick_controls_t *kick)  /* the same for the kick: its level stops at 0 dB (a byte over 127 is its low seven bits) */
{
    uint32_t level_q8 = mixer_level_q8[channel->value[MIXER_LEVEL] & 127u], send_q8 = mixer_send_q8(channel->value[MIXER_SEND_DELAY]);
    uint32_t send_reverb_q8 = mixer_send_q8(channel->value[MIXER_SEND_REVERB]);
    kick->level = (uint8_t)(level_q8 >> 8), kick->level_fine = (uint8_t)(level_q8 & 255u);
    kick->pan = mixer_pan(channel);
    kick->send = (uint8_t)(send_q8 >> 8), kick->send_fine = (uint8_t)(send_q8 & 255u);
    kick->send_reverb = (uint8_t)(send_reverb_q8 >> 8), kick->send_reverb_fine = (uint8_t)(send_reverb_q8 & 255u);
    kick->post = channel->post != 0;
    kick->muted = muted != 0;
}

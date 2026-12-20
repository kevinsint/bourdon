/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The mixer: a channel for each voice, after its patch, and one for the kick (OP6's, the sixth strip: MIXER_KICK). A channel has the voice's level, its pan, and two sends:
 * send 1 into the delay, send 2 into the reverb (the delay's echoes go into the reverb too). A channel's sends are
 * taken before its level (PRE: the voice can be out of the mix and still in the effects) or after it (POST).
 * The level is a fader: a log curve, 0.39 dB a place (the engine's drone_fader_q8). A voice's goes 0 .. DRONE_FADER_TOP: 0 silent, DRONE_FADER_UNITY 0 dB, and on to 24 dB
 * above it; the kick's stays 0 .. 127 (0 dB at the top), as a DUCK amount does.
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
#define MIXER_FADER_DB 50               /* from 0 dB (DRONE_FADER_UNITY) down to place 1; the same 0.39 dB a place goes up to DRONE_FADER_TOP */
static const param_spec_t mixer_spec[MIXER_NVALUE] = {
    [MIXER_LEVEL] = { 127, 4, 96 },             /* 12 dB down, a quarter: all the voices at once stay below the sum's flat top. Its top is the kick's and the DUCK's: see mixer_fader_turned for a voice's */
    [MIXER_PAN] = { 2 * MIXER_PAN_CENTRE, 4, MIXER_PAN_CENTRE },
    [MIXER_SEND_DELAY] = { 127, 4, 32 }, [MIXER_SEND_REVERB] = { 127, 4, 32 },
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

#define MIXER_ALL_MUTED ((1u << DRONE_VOICES) - 1u)     /* the mutes' bits: bit n is voice n */
#define MIXER_KICK 5u                   /* the kick's channel: OP6's, the sixth strip; its mute is bit 5 of the mutes */
#define MIXER_KICK_MUTED (1u << MIXER_KICK)
/* the mutes of a first start, with nothing saved, and of a record of a layout that had no mutes: voice 1 heard, the others muted, the kick heard */
#define MIXER_MUTED_FRESH (MIXER_ALL_MUTED & ~1u)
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
/* a voice's level after its knob's steps, or with `snap` after its clicks to the next of its places: silent, 12 dB down, the start, 0 dB and the top (+24 dB). As the pan
 * does at its centre, a turn that goes over 0 dB from either side stops on it, so 0 dB is there from any place; the next turn goes on */
static uint32_t mixer_fader_turned(uint32_t level, int32_t steps, int snap)
{
    static const int32_t place[5] = { 0, 64, 96, DRONE_FADER_UNITY, DRONE_FADER_TOP };
    int32_t from = (int32_t)mixer_fader_held(level), to;
    if (snap)
        return (uint32_t)param_snapped_among(place, 5, from, steps);
    to = from + (steps > place[4] ? place[4] : steps < -place[4] ? -place[4] : steps);
    to = to < place[0] ? place[0] : to > place[4] ? place[4] : to;
    return (uint32_t)((from < place[3] && to > place[3]) || (from > place[3] && to < place[3]) ? place[3] : to);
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

static uint32_t mixer_level_db(uint32_t level)          /* how far below 0 dB the fader is, in dB (rounded); not for place 0 */
{
    return ((DRONE_FADER_UNITY - (level > DRONE_FADER_UNITY ? DRONE_FADER_UNITY : level)) * MIXER_FADER_DB + 63u) / 127u;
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
static void mixer_apply(const mixer_channel_t *channel, uint32_t duck, int muted, drone_voice_controls_t *patch)
{
    patch->duck = (uint8_t)(duck & 127u);
    patch->param[DRONE_LEVEL] = (uint8_t)mixer_fader_held(channel->value[MIXER_LEVEL]);
    patch->level_log = 1;
    patch->pan = mixer_pan(channel);
    patch->send = channel->value[MIXER_SEND_DELAY] & 127u;
    patch->send_reverb = channel->value[MIXER_SEND_REVERB] & 127u;
    patch->post = channel->post != 0;
    patch->muted = muted != 0;
}
static void mixer_apply_kick(const mixer_channel_t *channel, int muted, volatile drone_kick_controls_t *kick)  /* the same for the kick: its level is always a fader's */
{
    kick->level = channel->value[MIXER_LEVEL] & 127u;
    kick->pan = mixer_pan(channel);
    kick->send = channel->value[MIXER_SEND_DELAY] & 127u;
    kick->send_reverb = channel->value[MIXER_SEND_REVERB] & 127u;
    kick->post = channel->post != 0;
    kick->muted = muted != 0;
}

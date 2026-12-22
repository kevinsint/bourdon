/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The styles: each one is a patch the engine plays; the frequency is free; the knobs move the patch and keep every
 * value in its range. */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "style.h"
#include "voice_cases.h"
#include "voice_patch_golden.h"
#include "design_params.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

/* a knob's cables (knob.h) as the rows of twelve amounts were read and set before step 2 (Kevin, 2026-12-17): the amount of LFO l, of envelope e */
static int32_t amount_of(const knob_mod_t mod[KNOB_MODS], uint32_t l)
{
    return knob_mod_amount(mod, KNOB_FROM_LFO + l);
}
static int32_t env_amount_of(const knob_mod_t mod[KNOB_MODS], uint32_t e)
{
    return knob_mod_amount(mod, KNOB_FROM_ENV + e);
}
static void set_amount(knob_mod_t mod[KNOB_MODS], uint32_t l, int32_t amount)     /* a fourth source fails the test: no test here sets one */
{
    check("a test's cable has room on its knob", knob_mod_set(mod, KNOB_FROM_LFO + l, amount));
}
static void set_env_amount(knob_mod_t mod[KNOB_MODS], uint32_t e, int32_t amount)
{
    check("a test's cable has room on its knob", knob_mod_set(mod, KNOB_FROM_ENV + e, amount));
}
static const uint32_t lfo_sources = ((1u << DRONE_BANK_LFOS) - 1u) << KNOB_FROM_LFO;     /* knob_sources' bits of the twelve LFOs */
static uint32_t bits_in(uint32_t bits)          /* how many bits are set */
{
    uint32_t n;
    for (n = 0; bits; bits &= bits - 1u)
        n++;
    return n;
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
    play.fb_time = PLAY_FB_TIME_START, play.fb_cutoff = drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].start;     /* the feedback cable's at their start (FILTER OFF, RESONANCE 0, POLARITY +) */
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

/* play_voice_patch with the design that `design_of` gives the style the voice has now: with style_design it is play_voice_patch itself (checked in main, every byte of every style's voices at
 * random); with glass_undesigned a GLASS is played as a style with no design, the code a GLASS has when its design is 0 (its routes, its feedback cable's five on white keys 3 and 4), which
 * the FM-1 does not play since Kevin designed GLASS (2026-12-21, tools/designs/glass.json): the 6aa3319 pins of the cable's code are on that GLASS */
static const design_t *glass_undesigned(uint32_t style)
{
    return style == STYLE_GLASS ? 0 : style_design(style);
}
/* the mixer of before T-032 part 1 (Kevin, 2026-12-22, his D6 "SQUARE", D7 "Sends and LEVEL"), the tests' seam onto the engine: a level's place was the engine's fader place and a send's place
 * its straight gain, with no fine part (mixer_apply_q8 takes the engine's values as they come). The pins of this file and tests/voice_patch_golden.h were made with it: fed through it, the voices
 * are heard as before to the bit, so the curve changed nothing after the mixer. mixer_channel_old is a channel at that mixer's start (LEVEL 96, the sends 32) */
typedef void mixer_apply_t(const mixer_channel_t *channel, uint32_t duck, int muted, drone_voice_controls_t *patch);
static void mixer_apply_old(const mixer_channel_t *channel, uint32_t duck, int muted, drone_voice_controls_t *patch)
{
    mixer_apply_q8(channel, mixer_fader_held(channel->value[MIXER_LEVEL]) * 256u, (channel->value[MIXER_SEND_DELAY] & 127u) * 256u, (channel->value[MIXER_SEND_REVERB] & 127u) * 256u,
                   duck, muted, patch);
}
static mixer_channel_t mixer_channel_old(void)
{
    mixer_channel_t channel = mixer_channel_new();
    channel.value[MIXER_LEVEL] = 96, channel.value[MIXER_SEND_DELAY] = channel.value[MIXER_SEND_REVERB] = 32;
    return channel;
}
static void voice_patch_of(const design_t *(*design_of)(uint32_t), mixer_apply_t *mixer_of, const play_voice_t *play, const mixer_channel_t *channel, uint32_t duck, int muted,
                           drone_voice_controls_t *patch)
{
    const design_t *design = design_of(style_now(play));
    style_patch_with(play, design, patch);
    mixer_of(channel, duck, muted, patch);
    patch->on = 1;
    if (design)
        design_apply(design, play->design_place, play->freq, patch);
}
/* voice_case_heard (tests/voice_cases.h) by voice_patch_of and a mixer (`mixer_of`: mixer_apply_old for the golden's voices): the hash of the controls in 5b26461's form */
static uint64_t voice_case_heard_by(const design_t *(*design_of)(uint32_t), mixer_apply_t *mixer_of, const play_voice_t *play, const mixer_channel_t *channel, uint32_t duck, int muted)
{
    drone_voice_controls_t patch;
    voice_controls_v27_t was;
    memset(&patch, 0, sizeof patch);
    voice_patch_of(design_of, mixer_of, play, channel, duck, muted, &patch);
    voice_controls_to_v27(&patch, &was);
    return voice_cases_hash(&was, sizeof was);
}
/* the seam is the instrument's path: voice_patch_of with style_design and mixer_apply is play_voice_patch, every byte, on every style's voices at random; with glass_undesigned too, on every
 * style but GLASS */
static void voice_patch_of_tests(void)
{
    static drone_voice_controls_t played, of, undesigned;
    uint32_t st, n, same = 1, others_same = 1, glass_apart = 0;
    for (st = 0; st < STYLE_NSTYLE; st++)
        for (n = 0; n < VOICE_CASES; n++) {
            play_voice_t voice;
            mixer_channel_t channel;
            uint32_t duck;
            int muted;
            voice_case(st, n, &voice, &channel, &duck, &muted);
            memset(&played, 0, sizeof played), memset(&of, 0, sizeof of), memset(&undesigned, 0, sizeof undesigned);
            play_voice_patch(&voice, &channel, duck, muted, &played);
            voice_patch_of(style_design, mixer_apply, &voice, &channel, duck, muted, &of);
            voice_patch_of(glass_undesigned, mixer_apply, &voice, &channel, duck, muted, &undesigned);
            same &= !memcmp(&played, &of, sizeof of);
            if (st == STYLE_GLASS)
                glass_apart += (uint32_t)(memcmp(&played, &undesigned, sizeof played) != 0);
            else
                others_same &= !memcmp(&played, &undesigned, sizeof played);
        }
    check("the tests' seam: voice_patch_of with style_design is play_voice_patch, every byte of every style's voices at random", same);
    check("... and a GLASS with no design differs from the GLASS the FM-1 plays, the other styles not at all", others_same && glass_apart == VOICE_CASES);
}

/* a voice as the instrument plays it (play_voice_patch, its channel at its start; a GLASS with no design: glass_undesigned) on OP1 for `calls` calls, with the master's end at its start: the hash of
 * every byte of the sound (FNV-1a); voice_heard_peak, the largest sample of it */
static uint32_t voice_heard_peak;
static uint32_t voice_heard_hash(const play_voice_t *voice, uint32_t on, uint32_t calls)      /* on OP `on` + 1 */
{
    mixer_channel_t channel = mixer_channel_old();     /* the pins' mixer: before T-032 part 1 (mixer_apply_old) */
    uint32_t n, i, b, hash = 2166136261u;
    drone_controls_t fresh = { .master = DRONE_MASTER_MAX, .tempo = 120 };
    controls = fresh;
    for (i = 0; i < DRONE_REVERB_NPARAM; i++)
        controls.reverb[i] = drone_reverb_spec[i].start;
    for (i = 0; i < DRONE_DELAY_NPARAM; i++)
        controls.delay[i] = drone_delay_spec[i].start;
    for (i = 0; i < DRONE_COMP_NPARAM; i++)
        controls.comp[i] = drone_comp_spec[i].start;
    voice_patch_of(glass_undesigned, mixer_apply_old, voice, &channel, 0, 0, &controls.voice[on % DRONE_VOICES]);
    drone_init(&engine);
    voice_heard_peak = 0;
    for (n = 0; n < calls; n++) {
        drone_render(&engine, &controls, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++) {
            uint32_t size = (uint32_t)(out[i] < 0 ? -out[i] : out[i]);
            voice_heard_peak = size > voice_heard_peak ? size : voice_heard_peak;
            for (b = 0; b < 32u; b += 8u)
                hash = (hash ^ ((uint32_t)out[i] >> b & 255u)) * 16777619u;
        }
    }
    return hash;
}
/* a voice of style `from` on OP1 for `n` calls, then of style `to` (its knobs at their start, MIX 0) for `m` calls, the master's end at its start: the hash of every byte of the sound. `push`: the
 * STYLE knob stays on `from` and an LFO pushes it to `to` (style_push), else the knob is turned. A GLASS has no design here (glass_undesigned), a FLOOR has its own, as on 6aa3319 */
static uint32_t voice_switch_hash(uint32_t from, uint32_t to, uint32_t n, uint32_t m, int push)
{
    mixer_channel_t channel = mixer_channel_old();     /* the pins' mixer: before T-032 part 1 (mixer_apply_old) */
    play_voice_t voice = plain(from);
    uint32_t c, i, b, hash = 2166136261u;
    drone_controls_t fresh = { .master = DRONE_MASTER_MAX, .tempo = 120 };
    controls = fresh;
    for (i = 0; i < DRONE_REVERB_NPARAM; i++)
        controls.reverb[i] = drone_reverb_spec[i].start;
    for (i = 0; i < DRONE_DELAY_NPARAM; i++)
        controls.delay[i] = drone_delay_spec[i].start;
    for (i = 0; i < DRONE_COMP_NPARAM; i++)
        controls.comp[i] = drone_comp_spec[i].start;
    voice_patch_of(glass_undesigned, mixer_apply_old, &voice, &channel, 0, 0, &controls.voice[0]);
    drone_init(&engine);
    for (c = 0; c < n + m; c++) {
        if (c == n) {
            if (push)
                voice.style_push = (int8_t)(style_stop(to) - style_stop(from));
            else
                voice = plain(to);
            voice_patch_of(glass_undesigned, mixer_apply_old, &voice, &channel, 0, 0, &controls.voice[0]);
        }
        drone_render(&engine, &controls, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++)
            for (b = 0; b < 32u; b += 8u)
                hash = (hash ^ ((uint32_t)out[i] >> b & 255u)) * 16777619u;
    }
    return hash;
}
/* GLASS pinned (Kevin, 2026-12-21: "remove the howl loop, but keep add a phase adjuster to the loop, so i can fine tune it. and the filter and the polarity"): a GLASS voice with the four new knobs
 * of its feedback cable at their start and its HOWL's MIX at 0 sounds as on 6aa3319, to the sample. The hashes are 6aa3319's. Its design (2026-12-21) is put aside (glass_undesigned): these pin
 * the code a GLASS with no design plays, which 6aa3319 had */
static void glass_pin_tests(void)
{
    play_voice_t voice = plain(STYLE_GLASS);
    check("a GLASS at its start, its HOWL's MIX 0: as on 6aa3319, to the sample", voice_heard_hash(&voice, 0, 300u) == 0x3DAA2478u);
    check("the pin is of a sound: it is loud", voice_heard_peak > 1000000u);
    voice.knob[PLAY_TONE] = 20, voice.knob[PLAY_GRIT] = 120, voice.knob[PLAY_SPEED] = 100, voice.freq = 57u * 128u + 40u;
    check("a GLASS with its TONE, GRIT (its cable's level) and SPEED turned: as on 6aa3319, to the sample", voice_heard_hash(&voice, 0, 300u) == 0x6FC4BD1Cu);
    /* a voice that becomes a GLASS from a style with no cable (its STYLE turned, or pushed by an LFO): the cable's time is at its place at once, as on 6aa3319 (the hashes of a copy of this
     * function built on 6aa3319) */
    check("a FLOOR, then a GLASS: as on 6aa3319, to the sample", voice_switch_hash(STYLE_FLOOR, STYLE_GLASS, 100u, 200u, 0) == 0x790A5D49u);
    check("a TIDE, then a GLASS: as on 6aa3319, to the sample", voice_switch_hash(STYLE_TIDE, STYLE_GLASS, 100u, 200u, 0) == 0xA212A9A2u);
    check("a GLASS, then a TIDE: as on 6aa3319, to the sample", voice_switch_hash(STYLE_GLASS, STYLE_TIDE, 100u, 100u, 0) == 0x26B29CF9u);
    /* GROWL and GLASS both have a cable, from block 1 to block 0 and to block 1: a style change is not a knob turn, the cable whose ends moved takes its time at once (the hashes of a 6aa3319
     * copy with GLASS out of style_has_howl, MIX 0 here) */
    check("a GROWL, then a GLASS, by the STYLE knob: as on 6aa3319, to the sample", voice_switch_hash(STYLE_GROWL, STYLE_GLASS, 100u, 200u, 0) == 0x51DCDC37u);
    check("a GLASS, then a GROWL, by the STYLE knob: as on 6aa3319, to the sample", voice_switch_hash(STYLE_GLASS, STYLE_GROWL, 100u, 200u, 0) == 0x2A5D7FE1u);
    check("a GROWL pushed to GLASS by an LFO: as on 6aa3319, to the sample", voice_switch_hash(STYLE_GROWL, STYLE_GLASS, 100u, 200u, 1) == 0x51DCDC37u);
    check("a GLASS pushed to GROWL by an LFO: as on 6aa3319, to the sample", voice_switch_hash(STYLE_GLASS, STYLE_GROWL, 100u, 200u, 1) == 0x2A5D7FE1u);
}

/* GLASS's feedback cable (Kevin, 2026-12-21): no HOWL on GLASS (his D2: "GLASS alone"), and its cable's five knobs, the voice's own whatever the style (as its howl and its VCA), heard on GLASS alone */
static void glass_cable_tests(void)
{
    static const uint8_t set[DRONE_HOWL_NPARAM] = { 100, 31, 127, 60, 20, 90, 3 };
    drone_voice_controls_t patch;
    play_voice_t voice, kept;
    uint32_t st, v, k, ok = 1;
    for (v = 0; v < DRONE_VOICES; v++) {
        play_voice_start(&voice, v);
        ok &= voice.fb_time == 256u && voice.fb_filter == DRONE_FB_FILTER_OFF && voice.fb_cutoff == 100u && voice.fb_resonance == 0u && voice.fb_polarity == 0u;
        for (k = 0; k < DRONE_FB_NKNOB; k++)
            ok &= knob_uncabled(voice.fb_mod[k]);
    }
    check("a voice starts with its cable's TIME 256 (16 frames over the first 16: 0.73 ms), FILTER OFF, CUTOFF 100 (2 kHz), RESONANCE 0, POLARITY + and no cable on them", ok);
    for (st = 0, ok = 1; st < STYLE_NSTYLE; st++)
        ok &= style_has_howl(st) == (st != STYLE_REED && st != STYLE_GLASS);
    voice = plain(STYLE_GLASS);
    memcpy(voice.howl, set, sizeof voice.howl);
    voice.howl_fine = 77;
    kept = voice;
    style_patch(&voice, &patch);
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        ok &= patch.howl[k] == drone_howl_spec[k].start;
    check("GLASS has no HOWL (Kevin, 2026-12-21), as REED: the engine gets it at its start (MIX 0), and the voice keeps its values for another style; the other styles keep theirs",
          ok && patch.howl_fine == 0 && !memcmp(&voice, &kept, sizeof voice));
    voice.knob[PLAY_STYLE] = STYLE_GROWL;
    style_patch(&voice, &patch);
    check("a GLASS's howl values heard again on a GROWL", patch.howl[DRONE_HOWL_MIX] == 100 && patch.howl[DRONE_HOWL_PITCH] == 31 && patch.howl_fine == 77);
}
/* the cable's five into the patch: on a GLASS with no design its cable's, on every other style its own cable as ever, past their ends held to them */
static void glass_cable_patch_tests(void)
{
    drone_voice_controls_t patch;
    play_voice_t voice;
    uint32_t st, k, ok = 1;
    for (st = 0; st < STYLE_NSTYLE; st++) {     /* the four set away from their start, with cables: on GLASS they are its cable's, on another style its own cable is as ever */
        voice = plain(st);
        voice.fb_time = 18u * 16u + 12u, voice.fb_filter = DRONE_FB_FILTER_OF(DRONE_MS20), voice.fb_cutoff = 60, voice.fb_resonance = 90, voice.fb_polarity = 1;
        for (k = 0; k < DRONE_FB_NKNOB; k++) {
            set_amount(voice.fb_mod[k], k, 30 + (int32_t)k);
            set_env_amount(voice.fb_mod[k], k + 4u, -20 - (int32_t)k);
        }
        style_patch_with(&voice, glass_undesigned(st), &patch);     /* a GLASS with no design: its cable's five are the voice's own */
        if (st == STYLE_GLASS) {
            ok &= patch.fb[DRONE_FB_TIME] == 18 && patch.fb_fine == 12 && patch.fb_filter == DRONE_FB_FILTER_OF(DRONE_MS20) && patch.fb_cutoff == 60 && patch.fb_resonance == 90 && patch.fb_invert == 1;
            for (k = 0; k < DRONE_FB_NKNOB; k++)
                ok &= !memcmp(patch.banked_mod[DRONE_BANKED_FB + k], voice.fb_mod[k], sizeof voice.fb_mod[k]);
            check("on GLASS, the cable's TIME (whole frames and fine), FILTER, CUTOFF, RESONANCE and POLARITY and their cables reach the engine", ok);
        } else {
            ok &= patch.fb[DRONE_FB_TIME] == style_list[st].patch.fb[DRONE_FB_TIME] && !patch.fb_fine && !patch.fb_filter && !patch.fb_cutoff && !patch.fb_resonance && !patch.fb_invert;
            for (k = 0; k < DRONE_FB_NKNOB; k++)
                ok &= knob_uncabled(patch.banked_mod[DRONE_BANKED_FB + k]) && !patch.bank_low[DRONE_BANKED_FB + k] && !patch.bank_high[DRONE_BANKED_FB + k];
        }
    }
    check("on every other style: the style's own time, fine 0, OFF, RESONANCE 0, + and no cable", ok);
    voice = plain(STYLE_GLASS);
    voice.fb_time = 9000, voice.fb_filter = 9, voice.fb_cutoff = 200, voice.fb_resonance = 200, voice.fb_polarity = 7;      /* past their ends (a record not ours) */
    style_patch_with(&voice, 0, &patch);
    check("past their ends: TIME 4095 (255 frames and 15/16), FILTER WASP, CUTOFF 127, RESONANCE 127, POLARITY -", patch.fb[DRONE_FB_TIME] == 255 && patch.fb_fine == 15
          && patch.fb_filter == DRONE_FB_FILTER_OF(DRONE_WASP) && patch.fb_cutoff == 127 && patch.fb_resonance == 127 && patch.fb_invert == 1);
    voice = plain(STYLE_GLASS);
    voice.fb_time = 0;
    style_patch_with(&voice, 0, &patch);
    check("TIME 0: the cable's 16 frames alone, 0.36 ms", patch.fb[DRONE_FB_TIME] == 0 && patch.fb_fine == 0);
    {   /* a GLASS with a design (here one that moves nothing; Kevin's own: glass_designed_tests): the voice's own four are heard at their start and with no cable, as its other hidden knobs (style_heard); the
         * design moves the controls after */
        static const design_t designed = { .freq_slot = DESIGN_NO_SLOT };
        play_voice_t heard;
        voice = plain(STYLE_GLASS);
        voice.fb_time = 700, voice.fb_filter = DRONE_FB_FILTER_OF(DRONE_LADDER), voice.fb_cutoff = 20, voice.fb_resonance = 90, voice.fb_polarity = 1;
        for (k = 0; k < DRONE_FB_NKNOB; k++)
            set_amount(voice.fb_mod[k], 1, 50);
        style_heard(&voice, &heard);
        style_patch_with(&voice, &designed, &patch);
        for (k = 0, ok = 1; k < DRONE_FB_NKNOB; k++)
            ok &= knob_uncabled(heard.fb_mod[k]) && knob_uncabled(patch.banked_mod[DRONE_BANKED_FB + k]);
        check("a designed GLASS: its cable's knobs heard at their start, with no cable (the voice keeps its own)", ok && heard.fb_time == 256 && heard.fb_cutoff == 100 && !heard.fb_filter
              && heard.fb_resonance == 0 && heard.fb_polarity == 0 && patch.fb[DRONE_FB_TIME] == 16 && !patch.fb_fine && !patch.fb_filter && patch.fb_cutoff == 100 && !patch.fb_resonance && !patch.fb_invert
              && voice.fb_time == 700 && voice.fb_polarity == 1);
    }
}
/* every other style sounds as on main whatever the four hold: side by side, at their start and set with cables, to the sample; and EDIT's actions on the four */
static void glass_cable_sound_tests(void)
{
    play_voice_t voice, kept;
    uint32_t st, k, ok = 1, seed = 11;
    {
        uint32_t same = 1, loud = 1;
        for (st = 0; st < STYLE_NSTYLE; st++) {
            uint32_t on = st == STYLE_BOW ? DRONE_STRING_VOICE : 0u, hash;
            if (st == STYLE_GLASS)
                continue;
            voice = plain(st);
            voice.howl[DRONE_HOWL_MIX] = st == STYLE_GROWL ? 80 : 0;      /* and a howl: it is not the cable */
            hash = voice_heard_hash(&voice, on, 200u);
            loud &= voice_heard_peak > 1000u;
            voice.fb_time = 3001, voice.fb_filter = DRONE_FB_FILTER_OF(DRONE_POLIVOKS), voice.fb_cutoff = 10, voice.fb_resonance = 127, voice.fb_polarity = 1;
            for (k = 0; k < DRONE_FB_NKNOB; k++)
                set_amount(voice.fb_mod[k], 0, -100);
            same &= voice_heard_hash(&voice, on, 200u) == hash;
        }
        check("every style but GLASS, its cable's five knobs set and cabled: as at their start, to the sample", same && loud);
    }

    voice = plain(STYLE_GLASS);
    for (k = 0; k < DRONE_FB_NKNOB; k++) {
        set_amount(voice.fb_mod[k], 2, 40);
        set_env_amount(voice.fb_mod[k], 6, -50);
    }
    voice.fb_time = 700, voice.fb_filter = 3, voice.fb_cutoff = 20, voice.fb_resonance = 30, voice.fb_polarity = 1;
    check("the cables onto the cable's five are the voice's sources: LFO 3 and ENV 7", (play_voice_sources(&voice) >> (KNOB_FROM_LFO + 2u) & 1u) && (play_voice_sources(&voice) >> (KNOB_FROM_ENV + 6u) & 1u));
    kept = voice;
    play_randomize(&voice, &seed);
    play_random_lfo(&voice, &seed);
    check("RANDOM VOICE and RANDOM LFO leave the cable's knobs and their cables as they are (they do not make the VCA's again)", voice.fb_time == 700 && voice.fb_cutoff == 20 && voice.fb_filter == 3
          && voice.fb_resonance == 30 && voice.fb_polarity == 1 && !memcmp(voice.fb_mod, kept.fb_mod, sizeof voice.fb_mod));
    play_reset_lfo(&voice);
    for (k = 0, ok = 1; k < DRONE_FB_NKNOB; k++)
        ok &= !amount_of(voice.fb_mod[k], 2) && env_amount_of(voice.fb_mod[k], 6) == -50;
    check("RESET LFO: the bank's cables onto the four go, the envelopes' stay; the values stay", ok && voice.fb_time == 700 && voice.fb_cutoff == 20);
    play_set_voice(&voice);
    for (k = 0, ok = 1; k < DRONE_FB_NKNOB; k++)
        ok &= knob_uncabled(voice.fb_mod[k]);
    check("SET VOICE: the cable's knobs at their start, no cable", ok && voice.fb_time == 256 && voice.fb_cutoff == 100 && !voice.fb_filter && voice.fb_resonance == 0 && voice.fb_polarity == 0);
}

/* GLASS designed (Kevin, 2026-12-21: tools/designs/glass.json, white keys 1 OSC, 2 LFO, 3 FBK): every designed knob at 0, then at its top (its FREQ knob at its ends: the FREQ at freq_left and
 * freq_right), as the instrument plays it. The values by hand from glass.json: each link's left at 0 and right at the top, from the style's own value (GLASS's cable 16 frames, level 50, its
 * filter's resonance 90, its LFO 1's cycle 50) or the voice's own band (HP 0, LP 127 at their start), and his rests whatever the knobs */
static void glass_designed_tests(void)
{
    const design_t *design = style_design(STYLE_GLASS);
    mixer_channel_t channel = mixer_channel_new();
    drone_voice_controls_t low, high;
    play_voice_t voice = plain(STYLE_GLASS);
    check("GLASS is a designed style, its FREQ knob is key 1's KNOB1", design && design->freq_slot == 0);
    if (!design)
        return;
    memset(&low, 0, sizeof low), memset(&high, 0, sizeof high);
    memset(voice.design_place, 0, sizeof voice.design_place);
    voice.freq = (uint16_t)design->freq_left;
    play_voice_patch(&voice, &channel, 0, 0, &low);
    memset(voice.design_place, 127, sizeof voice.design_place);
    voice.freq = (uint16_t)design->freq_right;
    play_voice_patch(&voice, &channel, 0, 0, &high);
    check("FBK's TIME: Feedback Time 0 at 0 (the cable's own delay alone), 4095 at its top (255 frames and 15/16)",
          low.fb[DRONE_FB_TIME] == 0 && low.fb_fine == 0 && high.fb[DRONE_FB_TIME] == 255 && high.fb_fine == 15);
    check("FBK's LP and RES: the cable's CUTOFF and RESONANCE 0 to 127; POL: + to -", low.fb_cutoff == 0 && high.fb_cutoff == 127 && low.fb_resonance == 0 && high.fb_resonance == 127
          && low.fb_invert == 0 && high.fb_invert == 1);
    check("his rests, whatever the knobs: the cable's FILTER WASP, its level 127 (Feedback Level), LFO 1 onto the VCA's level -1",
          low.fb_filter == DRONE_FB_FILTER_OF(DRONE_WASP) && high.fb_filter == DRONE_FB_FILTER_OF(DRONE_WASP) && low.fb[DRONE_FB_LEVEL] == 127 && high.fb[DRONE_FB_LEVEL] == 127
          && low.block[2].amount[DRONE_VCA_LEVEL][0] == -1 && high.block[2].amount[DRONE_VCA_LEVEL][0] == -1);
    check("OSC's LP: HIGH 45 to 127 (band_high_less 82 to 0) and LOW 0 to 90; RES: the filter's resonance 0 to 127; SHP: the wave SAW to TRIANGLE",
          low.band_high_less == 82 && high.band_high_less == 0 && low.band_low == 0 && high.band_low == 90 && low.block[1].param[DRONE_VCF_RESONANCE] == 0
          && high.block[1].param[DRONE_VCF_RESONANCE] == 127 && low.block[0].kind == DRONE_SAW && high.block[0].kind == DRONE_TRIANGLE);
    check("LFO's FRQ: LFO 1's cycle 76 to 127; its three knobs: LFO 1 onto the pitch, the cutoff and the resonance -100 to 100",
          low.lfo[0][DRONE_LFO_SPEED] == 76 && high.lfo[0][DRONE_LFO_SPEED] == 127 && low.block[0].amount[DRONE_VCO_PITCH][0] == -100 && high.block[0].amount[DRONE_VCO_PITCH][0] == 100
          && low.block[1].amount[DRONE_VCF_CUTOFF][0] == -100 && high.block[1].amount[DRONE_VCF_CUTOFF][0] == 100
          && low.block[1].amount[DRONE_VCF_RESONANCE][0] == -100 && high.block[1].amount[DRONE_VCF_RESONANCE][0] == 100);
}
/* a designed GLASS hears the voice's own five cable knobs (fb_time ..) at their start, with no cable, as its other hidden knobs (style_heard): whatever they hold, its controls are the same */
static void glass_designed_hidden_tests(void)
{
    static drone_voice_controls_t start, set, undesigned;
    mixer_channel_t channel = mixer_channel_new();
    play_voice_t voice = plain(STYLE_GLASS);
    uint32_t k;
    memset(&start, 0, sizeof start), memset(&set, 0, sizeof set), memset(&undesigned, 0, sizeof undesigned);
    voice.design_place[8] = 40, voice.design_place[9] = 90, voice.design_place[11] = 127;
    play_voice_patch(&voice, &channel, 0, 0, &start);
    voice.fb_time = 3001, voice.fb_filter = DRONE_FB_FILTER_OF(DRONE_POLIVOKS), voice.fb_cutoff = 10, voice.fb_resonance = 120, voice.fb_polarity = 1;
    for (k = 0; k < DRONE_FB_NKNOB; k++) {
        set_amount(voice.fb_mod[k], 1, -60);
        set_env_amount(voice.fb_mod[k], 3, 40);
    }
    play_voice_patch(&voice, &channel, 0, 0, &set);
    voice_patch_of(glass_undesigned, mixer_apply, &voice, &channel, 0, 0, &undesigned);
    check("a designed GLASS: the voice's five cable knobs set and cabled change nothing of its controls (heard at their start, no cable); with no design they would",
          !memcmp(&start, &set, sizeof set) && memcmp(&set, &undesigned, sizeof set) != 0);
}
/* a designed GLASS's moves on the cable's five, which are not in 5b26461's form (tests/voice_controls_v27.h): pinned over the voices at random (voice_case) as Kevin's design of 2026-12-21 makes them,
 * their hash taken from this tree once design_diff_test had proved the design plays as Macro Craft plays it */
#define GLASS_DESIGNED_FB_PIN 0x758627F414E5726Full
static void glass_designed_fb_pin_tests(void)
{
    static drone_voice_controls_t set;
    mixer_channel_t channel;
    play_voice_t voice;
    uint64_t pin = 0xCBF29CE484222325ull;
    uint32_t k, n, moved = 0;
    for (n = 0; n < VOICE_CASES; n++) {
        uint32_t duck;
        int muted;
        voice_case(STYLE_GLASS, n, &voice, &channel, &duck, &muted);
        play_voice_patch(&voice, &channel, duck, muted, &set);
        {
            const uint8_t five[5] = { set.fb_fine, set.fb_filter, set.fb_cutoff, set.fb_resonance, set.fb_invert };
            for (k = 0; k < 5u; k++)
                pin = (pin ^ five[k]) * 0x100000001B3ull;
        }
        moved += set.fb_cutoff != drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF].start && set.fb_fine != 0;
    }
    printf("style_test: a designed GLASS's cable's five over %u voices at random: %016llx\n", VOICE_CASES, (unsigned long long)pin);
    check("a designed GLASS's cable's fine time, FILTER, CUTOFF, RESONANCE and POLARITY over the voices at random: as Kevin's design of 2026-12-21 makes them (moved off their start)",
          pin == GLASS_DESIGNED_FB_PIN && moved > VOICE_CASES / 2u);
}

/* T-032 part 1 (Kevin, 2026-12-22, his D6 "SQUARE", D7 "Sends and LEVEL"; his rule of 2026-12-08: "Never transform a voice when we are making an ux ui change"): the curve is a map in front of the
 * engine. A cable on the GAIN still moves the engine's fader place, 127 places each way at an amount of 100 (50 dB), up to drone_fader_room, from where the knob's place puts it now: the bank's
 * LFO 1 at its top and at its bottom all the time (LEVEL 0, OFFSET +100 % and -100 %), a GROWL (no design), its level's glide after the first call from rest */
static int32_t gain_cabled_level(const play_voice_t *voice, uint32_t level, uint32_t offset, int32_t *boost)
{
    static drone_t d;
    static drone_controls_t c;
    mixer_channel_t channel = mixer_channel_new();
    uint32_t k, n;
    memset(&c, 0, sizeof c);
    c.master = DRONE_MASTER_MAX, c.tempo = DRONE_TEMPO_START;
    for (k = 0; k < DRONE_BANK_LFOS; k++)
        for (n = 0; n < DRONE_BANK_NPARAM; n++)
            c.bank[k][n] = drone_bank_spec[n].start;
    c.bank[0][DRONE_BANK_LEVEL] = 0, c.bank[0][DRONE_BANK_OFFSET] = (uint8_t)offset;
    channel.value[MIXER_LEVEL] = (uint8_t)level;
    play_voice_patch(voice, &channel, 0, 0, &c.voice[0]);
    drone_init(&d);
    drone_render(&d, &c, out, DRONE_BLOCK_FRAMES);
    *boost = d.voice[0].out.boost.now >> 15;
    return d.voice[0].out.level.now >> 15;
}
static void gain_cable_tests(void)
{
    static const uint8_t levels[9] = { 1, 7, 8, 40, 64, 100, 127, 150, 188 };
    play_voice_t voice = plain(STYLE_GROWL);
    uint32_t n, ok = 1;
    int32_t boost, move_up = (32767 * 127) >> 7, move_down = (-32767 * 127) >> 7;    /* knob.h's knob_cabled_q8 at the LFO's ends, amount 100, reach 127 */
    set_amount(voice.banked_mod[PLAY_BANKED_GAIN], 0, 100);
    for (n = 0; n < 9u; n++) {
        int32_t at = (int32_t)mixer_level_engine_q8(levels[n]), room = (int32_t)drone_fader_room(at >> 8) * 256, up = at + move_up, down = at + move_down;
        up = up > room ? room : up, down = down < 0 ? 0 : down;
        ok &= gain_cabled_level(&voice, levels[n], 200, &boost) == drone_level_gain(up, 1) && boost == drone_boost_q12(up);
        ok &= gain_cabled_level(&voice, levels[n], 0, &boost) == drone_level_gain(down, 1) && boost == drone_boost_q12(down);
    }
    check("a cable on the GAIN at 100 moves the engine's fader place 127 places each way (50 dB), from the knob's place on the SQUARE curve, up to drone_fader_room (0 dB, or the knob over it)",
          ok && move_up == 32511 && move_down == -32512);
}
/* the design path (Macro Craft's: design_apply after mixer_apply) takes the level in fader places, as ever: a designed voice (FLOOR, REED, GLASS) with a level saved before the curve and
 * converted to the nearest place of the SQUARE curve (mixer_level_place) has the controls of the mixer of before (mixer_apply_old) on its old place, every byte but the mixer's own (its level, its
 * sends and their fine parts); its level, moved by its design, is off the old one by what the conversion moved it alone (FLOOR's design moves its GAIN) */
static void converted_level_tests(void)
{
    static const uint8_t designed_styles[3] = { STYLE_FLOOR, STYLE_REED, STYLE_GLASS };
    static drone_voice_controls_t now, before, rest;
    play_voice_t voice;
    mixer_channel_t channel, saved;
    uint32_t i, n, duck, same = 1, near = 1, cases = 0, moved = 0;
    int muted;
    for (i = 0; i < 3u; i++)
        for (n = 0; n < VOICE_CASES; n++) {
            int32_t at, by, whole;
            voice_case(designed_styles[i], n, &voice, &saved, &duck, &muted);
            saved.value[MIXER_LEVEL] = (uint8_t)mixer_fader_held(saved.value[MIXER_LEVEL]);
            channel = saved;
            channel.value[MIXER_LEVEL] = (uint8_t)mixer_level_place(saved.value[MIXER_LEVEL]);
            channel.value[MIXER_SEND_DELAY] = (uint8_t)mixer_send_place(saved.value[MIXER_SEND_DELAY] & 127u);
            channel.value[MIXER_SEND_REVERB] = (uint8_t)mixer_send_place(saved.value[MIXER_SEND_REVERB] & 127u);
            memset(&now, 0, sizeof now), memset(&before, 0, sizeof before);
            play_voice_patch(&voice, &channel, duck, muted, &now);
            voice_patch_of(style_design, mixer_apply_old, &voice, &saved, duck, muted, &before);
            rest = now;
            rest.param[DRONE_LEVEL] = before.param[DRONE_LEVEL], rest.level_fine = before.level_fine, rest.send = before.send, rest.send_fine = before.send_fine;
            rest.send_reverb = before.send_reverb, rest.send_reverb_fine = before.send_reverb_fine;
            same &= !memcmp(&rest, &before, sizeof rest);
            at = (int32_t)mixer_level_engine_q8(channel.value[MIXER_LEVEL]);     /* the converted place in the engine, its whole and its fine part */
            by = before.param[DRONE_LEVEL] - (int32_t)saved.value[MIXER_LEVEL];      /* what the design moved the old one, in whole places (0 with no move on the GAIN) */
            whole = (at >> 8) + by;
            whole = whole < 0 ? 0 : whole > 188 ? 188 : whole;
            moved += by != 0;
            if (before.param[DRONE_LEVEL] > 0 && before.param[DRONE_LEVEL] < 188)       /* the old one held at an end moved less than the design asked */
                near &= now.param[DRONE_LEVEL] == whole && now.level_fine == (at & 255);
            else if (!saved.value[MIXER_LEVEL])         /* OFF stays OFF */
                near &= !now.param[DRONE_LEVEL] && !now.level_fine;
            cases++;
        }
    check("a designed voice with a converted level: every byte of its controls as the mixer of before had them on the saved place, but the mixer's own", same && cases == 3u * VOICE_CASES);
    check("and its level is the converted place moved by the same whole places as the old one was (FLOOR's design moves its GAIN; OFF stays OFF)", near && moved > VOICE_CASES / 2u);
}

/* the values that Macro Craft lets a design move (design_walk): each one's name, place, range and how it is shown */
typedef struct {
    char name[48];
    const uint8_t *place;
    int32_t low, high, from;
    int show;
} walked_value_t;
static walked_value_t walked[128];
static uint32_t walked_count;
static void walk_into_list(void *who, const char *group, const char *a, const char *b, uint8_t *place, int is_signed, int32_t low, int32_t high, int show, int32_t from)
{
    walked_value_t *value = &walked[walked_count < 127u ? walked_count++ : 127u];
    (void)who, (void)is_signed;
    snprintf(value->name, sizeof value->name, "%s%s%s", strcmp(group, "Knob Range") ? "" : "RANGE ", a, b);
    value->place = place, value->low = low, value->high = high, value->show = show, value->from = from;
}
static uint32_t walked_at(const char *name)     /* its place in the list, or walked_count: none */
{
    uint32_t n;
    for (n = 0; n < walked_count && strcmp(walked[n].name, name); n++)
        ;
    return n;
}
static void reed_walk_tests(void)
{
    static const char *const want[5] = { "VCO 1 PD Amount", "VCO 2 Pitch", "VCO 2 to Phase", "VCO 2 to Freq", "VCO 2 to PD Amount" };
    static style_t reed, floor_style;
    const uint8_t *place[5];
    uint32_t n, named = 0, in_order = 1, pd_named = 0;
    reed = style_list[STYLE_REED];
    place[0] = &reed.patch.block[0].param[DRONE_VCO_PD], place[1] = &reed.patch.block[1].param[DRONE_VCO_PITCH];
    place[2] = &reed.patch.source[DRONE_MOD_PHASE], place[3] = &reed.patch.source[DRONE_MOD_FREQ], place[4] = &reed.patch.source[DRONE_MOD_PD];
    walked_count = 0;
    design_walk(&reed, walk_into_list, 0);
    for (n = 0; n < walked_count; n++) {
        if (!strncmp(walked[n].name, "RANGE ", 6))
            continue;
        in_order &= named < 5u && !strcmp(walked[n].name, want[named]) && walked[n].place == place[named];
        named++;
    }
    check("REED's walk: no wave (it is PD RESO alone, Kevin 2026-12-15), VCO 1 PD Amount, VCO 2 Pitch, VCO 2 to Phase, VCO 2 to Freq, VCO 2 to PD Amount, in order, in the two blocks and the source places,"
          " and nothing more (no LFO, no level, no detune: Kevin, 2026-12-16)", in_order && named == 5u && walked_at("VCO 1 Wave") == walked_count && walked_at("VCO 2 Detune") == walked_count);
    check("the depths 0 .. 127 in percent", walked[walked_at("VCO 2 to Phase")].high == 127 && walked[walked_at("VCO 2 to PD Amount")].show == SHOW_PERCENT && walked[walked_at("VCO 1 PD Amount")].high == 127);
    check("its Pitch is free, two bytes as one number in 1/128 semitone, 24 semitones each way (Kevin, 2026-12-15: \"vco free pitch too\")",
          walked[walked_at("VCO 2 Pitch")].show == SHOW_FREE_PITCH && walked[walked_at("VCO 2 Pitch")].low == 18 * 128 + 64 && walked[walked_at("VCO 2 Pitch")].high == 66 * 128 + 64);
    check("and it has no route: its knobs are its design's (Kevin, 2026-12-16: \"REED is pretty much crafted already\")", walked_at("RANGE TONE to PD Amount") == walked_count && style_design(STYLE_REED) != 0);
    floor_style = style_list[STYLE_FLOOR];
    walked_count = 0;
    design_walk(&floor_style, walk_into_list, 0);
    for (n = 0; n < walked_count; n++)
        pd_named += strstr(walked[n].name, "PD") != 0 || strstr(walked[n].name, " to Phase") != 0;
    check("a style with no PD wave has no PD value in its walk", !pd_named && walked_at("VCO 1 Wave") < walked_count && walked[walked_at("VCO 1 Wave")].high == DRONE_TRIANGLE);
}

/* REED (Kevin, 2026-12-13: "Will redo REED voice from scratch"; 2026-12-14, his D2: "A second VCO, at audio rate, no LFO"): a PD SAW, since 2026-12-15 a PD RESO ("this voice is only reso"), and its modulator, nothing else; TONE moves the
 * PD amount 50 each way, GRIT and the SOURCE knobs nothing */
static void reed_patch_tests(void)
{
    play_voice_t play = plain(STYLE_REED);
    drone_voice_controls_t other, low, high;
    uint32_t s, k, l, vco = 0, others = 0, cabled = 0;
    style_patch(&play, &other);
    for (s = 0; s < DRONE_SLOTS; s++) {
        vco += other.block[s].type == DRONE_BLOCK_VCO;
        others += other.block[s].type != DRONE_BLOCK_VCO && other.block[s].type != DRONE_BLOCK_NONE;
        for (k = 0; k < DRONE_BLOCK_NPARAM; k++)
            for (l = 0; l < DRONE_LFOS; l++)
                cabled |= (uint32_t)(other.block[s].amount[k][l] != 0);
    }
    for (l = 0; l < DRONE_LFOS; l++)
        cabled |= (uint32_t)(other.lfo[l][DRONE_LFO_DEPTH] != 0);
    check("REED is a PD RESO at its amount 64 and a modulator 3 cents above it, its PD depth 40: no VCA, no filter, no feedback, no LFO", vco == 2 && !others && !cabled
          && other.block[0].kind == DRONE_PD_RESO && other.block[0].param[DRONE_VCO_PD] == 64 && other.block[1].kind == DRONE_MOD
          && style_vco_freq(&other.block[1]) - style_vco_freq(&other.block[0]) == 4 && other.block[1].param[DRONE_VCO_PD] == 0 && other.source[DRONE_MOD_PHASE] == 0 && other.source[DRONE_MOD_FREQ] == 0
          && other.source[DRONE_MOD_PD] == 40 && other.fb[DRONE_FB_LEVEL] == 0);
    play.knob[PLAY_TONE] = 0;
    style_patch(&play, &low);
    play.knob[PLAY_TONE] = 127;
    style_patch(&play, &high);
    check("REED's TONE at its ends moves nothing: REED is a designed style, its knobs are its design's, and the bank has no route onto it",
          low.block[0].param[DRONE_VCO_PD] == 64 && high.block[0].param[DRONE_VCO_PD] == 64 && low.bank_route[0].reach == 0 && high.bank_route[0].reach == 0);
    play.knob[PLAY_TONE] = PLAY_KNOB_MIDDLE;
    play.knob[PLAY_GRIT] = 0;
    style_patch(&play, &low);
    play.knob[PLAY_GRIT] = 127;
    set_amount(play.banked_mod[PLAY_BANKED_GRIT], 2, 60);
    for (k = 0; k < DRONE_SOURCE_NCTL; k++) {   /* the SOURCE knobs are a source style's (style_source): REED keeps its own depths */
        play.knob[PLAY_SOURCE1 + k] = (uint8_t)(10u + k);
        set_amount(play.banked_mod[PLAY_BANKED_SOURCE1 + k], 1, 70);
    }
    style_patch(&play, &high);
    for (k = 0; k < DRONE_STRING_NCTL; k++) {   /* GRIT is a BOW's POINT: the string's values follow the knobs on every style, and the engine reads them on a BOW alone */
        high.string[k] = low.string[k];
        memcpy(high.banked_mod[DRONE_BANKED_STRING + k], low.banked_mod[DRONE_BANKED_STRING + k], sizeof high.banked_mod[0]);
        high.bank_low[DRONE_BANKED_STRING + k] = low.bank_low[DRONE_BANKED_STRING + k];
        high.bank_high[DRONE_BANKED_STRING + k] = low.bank_high[DRONE_BANKED_STRING + k];
    }
    check("REED's GRIT and SOURCE knobs change nothing in its patch but a string's values (until Kevin crafts them)", !memcmp(&low, &high, sizeof low));
}

/* the designed knobs' cables in the engine (Kevin, 2026-12-17: "A knob is a global function to any parameters ... the lfo and the envelope"): play_voice_controls, what main.c's play_apply
 * gives the engine, and drone_play_start, which moves the knobs by their cables each call and applies again, from the voice's controls before its design, the values that a cabled knob
 * reaches (core 0, before the two sides) */
static void knob_engine_tests(void)
{
    static drone_t d;
    static drone_controls_t c;
    static const uint8_t designed_styles[3] = { STYLE_FLOOR, STYLE_REED, STYLE_GLASS };
    static drone_voice_controls_t whole, sent, unmoved, before;
    drone_knobs_t knobs;
    play_voice_t voice;
    mixer_channel_t channel;
    uint32_t duck, i, n, k, plain_ok = 1, forced_ok = 1, forced = 0;
    int muted;
    drone_init(&d);
    for (i = 0; i < 3u; i++)
        for (n = 0; n < VOICE_CASES; n++) {
            voice_case(designed_styles[i], n, &voice, &channel, &duck, &muted);
            memset(&whole, 0, sizeof whole), memset(&sent, 0, sizeof sent), memset(&unmoved, 0, sizeof unmoved);
            play_voice_patch(&voice, &channel, duck, muted, &whole);
            play_voice_controls(&voice, &channel, duck, muted, &sent, &before, &knobs);
            plain_ok &= !knobs.design && !memcmp(&sent, &whole, sizeof whole);
            /* through the engine with all the cables at 0, every value of the design taken again from the ones before it: the controls it plays are play_voice_patch's, to the bit */
            play_voice_unmoved(&voice, &channel, duck, muted, &unmoved);
            memset(&c, 0, sizeof c);
            c.master = DRONE_MASTER_MAX;
            c.voice[n % DRONE_STRING_VOICE] = whole;
            c.knobs[n % DRONE_STRING_VOICE] = (drone_knobs_t){ style_design(designed_styles[i]), voice.design_place, voice.design_mod, &unmoved, ~(uint32_t)0, voice.freq };
            drone_play_start(&d, &c, DRONE_BLOCK_FRAMES);
            forced_ok &= d.call.voice[n % DRONE_STRING_VOICE] == &d.knobbed[n % DRONE_STRING_VOICE] && !memcmp(&d.knobbed[n % DRONE_STRING_VOICE], &whole, sizeof whole);
            for (k = 0; k < DRONE_VOICES; k++)
                forced += k != n % DRONE_STRING_VOICE && d.call.voice[k] == &c.voice[k];
        }
    check("no cable: play_voice_controls gives play_voice_patch's controls and nothing for the engine to move (the engine does nothing more)", plain_ok);
    check("all cables at 0 but sent to the engine: drone_play_start's controls of the voice are play_voice_patch's, to the bit; the other voices' are their own",
          forced_ok && forced == 3u * VOICE_CASES * (DRONE_VOICES - 1u));
}
/* a cable on a designed knob: the controls are the voice's before its design, and the engine moves the knob. The bank's LFO 1 at its top all the time (LEVEL 0, OFFSET +100 %) */
static void knob_cable_tests(void)
{
    static drone_t d;
    static drone_controls_t c;
    static drone_voice_controls_t whole, sent, unmoved, before;
    drone_knobs_t knobs;
    uint32_t k, n;
    {
        play_voice_t floor = plain(STYLE_FLOOR), at_top;
        mixer_channel_t level = mixer_channel_new();
        memset(&c, 0, sizeof c);
        c.master = DRONE_MASTER_MAX;
        c.tempo = DRONE_TEMPO_START;
        for (k = 0; k < DRONE_BANK_LFOS; k++)
            for (n = 0; n < DRONE_BANK_NPARAM; n++)
                c.bank[k][n] = drone_bank_spec[n].start;
        c.bank[0][DRONE_BANK_LEVEL] = 0, c.bank[0][DRONE_BANK_OFFSET] = 200;
        floor.design_place[2] = 64, floor.design_place[4] = 30;
        floor.design_mod[0][0] = (knob_mod_t){ KNOB_FROM_LFO, 100 };            /* on its FREQ knob: no cable there, the FREQ has its own amounts */
        floor.design_mod[9][0] = (knob_mod_t){ KNOB_FROM_LFO, 100 };            /* on a knob FLOOR does not have */
        play_voice_controls(&floor, &level, 0, 0, &sent, &before, &knobs);
        play_voice_patch(&floor, &level, 0, 0, &whole);
        check("a cable on the FREQ knob or on a knob the design does not have is none: the whole controls, nothing to move", !knobs.design && !memcmp(&sent, &whole, sizeof whole));
        floor.design_mod[2][1] = (knob_mod_t){ KNOB_FROM_LFO, 100 };            /* MOV, from 64 */
        play_voice_controls(&floor, &level, 0, 0, &sent, &before, &knobs);
        play_voice_unmoved(&floor, &level, 0, 0, &unmoved);
        play_voice_patch(&floor, &level, 0, 0, &whole);
        check("a cable on MOV: the voice's whole controls as ever, and for the engine its controls before its design, its design, places, cables, the values MOV reaches and its FREQ",
              knobs.design == style_design(STYLE_FLOOR) && knobs.place == floor.design_place && knobs.mod == (const knob_mod_t (*)[KNOB_MODS])floor.design_mod
              && knobs.unmoved == &before && !memcmp(&before, &unmoved, sizeof unmoved) && knobs.reached == design_reached(knobs.design, knobs.mod) && knobs.reached
              && knobs.freq == floor.freq && !memcmp(&sent, &whole, sizeof sent) && sent.on == 1);
        c.voice[0] = sent, c.knobs[0] = knobs;
        drone_init(&d);
        drone_play_start(&d, &c, DRONE_BLOCK_FRAMES);
        at_top = floor;
        at_top.design_place[2] = 127;
        play_voice_patch(&at_top, &level, 0, 0, &whole);
        printf("style_test: the bank's LFO 1 at %d\n", (int)d.call.knob_now[KNOB_FROM_LFO]);
        check("the LFO at its top, amount 100: the engine plays MOV at its top, every link of it as there", d.call.knob_now[KNOB_FROM_LFO] == 32767 && d.call.voice[0] == &d.knobbed[0]
              && !memcmp(&d.knobbed[0], &whole, sizeof whole));
        c.bank[0][DRONE_BANK_OFFSET] = 0;
        drone_play_start(&d, &c, DRONE_BLOCK_FRAMES);
        drone_play_start(&d, &c, DRONE_BLOCK_FRAMES);
        at_top.design_place[2] = 0;
        play_voice_patch(&at_top, &level, 0, 0, &whole);
        check("at its bottom: MOV at 0", d.call.knob_now[KNOB_FROM_LFO] == -32767 && !memcmp(&d.knobbed[0], &whole, sizeof whole));
    }
}

/* cables at random on FLOOR, REED and GLASS (one knob, two, every knob), the bank's LFOs and the envelopes at random: the engine's controls of the voice, which recomputes the values its cabled knobs
 * reach (Kevin's D7: "Cut it now"), are design_apply's on the whole voice at the moved places, to the bit, call after call */
static void knob_random_tests(void)
{
    static drone_t d;
    static drone_controls_t c;
    static drone_voice_controls_t before, full;
    static const uint32_t cabled_knobs[3] = { 1, 2, DESIGN_SLOTS };
    static const uint8_t designed_styles[3] = { STYLE_FLOOR, STYLE_REED, STYLE_GLASS };
    play_voice_t voice;
    mixer_channel_t channel;
    uint16_t at[DESIGN_SLOTS];
    uint32_t i, k, n, call, e, duck, cases = 0, same = 1, fewer = 0, glass_cases = 0;
    int muted;
    for (i = 0; i < 3u; i++)
        for (k = 0; k < 3u; k++)
            for (n = 0; n < 100u; n++) {
                const design_t *design = style_design(designed_styles[i]);
                uint32_t m, last = 63u;
                if (!design)                    /* a style that lost its design: none of its cases count (glass_cases) */
                    continue;
                while (last && !(design->designed >> last & 1u))      /* the last designed knob: 7 on FLOOR and REED, 11 on GLASS */
                    last--;
                voice_case(designed_styles[i], n, &voice, &channel, &duck, &muted);
                for (m = 0; m < (cabled_knobs[k] < DESIGN_SLOTS ? cabled_knobs[k] : DESIGN_SLOTS); m++) {
                    uint32_t slot = cabled_knobs[k] < DESIGN_SLOTS ? 1u + voice_cases_next() % last : m;
                    voice.design_mod[slot][voice_cases_next() % KNOB_MODS] = (knob_mod_t){ (uint8_t)(KNOB_FROM_LFO + voice_cases_next() % 24u), (int8_t)((int32_t)(voice_cases_next() % 201u) - 100) };
                }
                memset(&c, 0, sizeof c);
                c.master = DRONE_MASTER_MAX;
                c.tempo = (uint16_t)(DRONE_TEMPO_LOW + voice_cases_next() % 200u);
                for (e = 0; e < DRONE_BANK_LFOS; e++)
                    for (m = 0; m < DRONE_BANK_NPARAM; m++)
                        c.bank[e][m] = (uint8_t)(m == DRONE_BANK_RATE ? 100u + voice_cases_next() % 28u : drone_bank_spec[m].start), c.env[e][m % DRONE_ENV_NPARAM] = (uint8_t)(voice_cases_next() % 64u);
                play_voice_controls(&voice, &channel, duck, muted, &c.voice[1], &before, &c.knobs[1]);
                if (!c.knobs[1].design)
                    continue;
                cases++;
                glass_cases += designed_styles[i] == STYLE_GLASS;
                fewer += k == 0u && c.knobs[1].reached != ((uint64_t)1 << design->targets) - 1u;
                drone_init(&d);
                for (call = 0; call < 6u; call++) {
                    drone_play_start(&d, &c, DRONE_BLOCK_FRAMES);
                    full = before;
                    design_moved_places(design, voice.design_place, (const knob_mod_t (*)[KNOB_MODS])voice.design_mod, d.call.knob_now, at);
                    design_apply_fine(design, at, voice.freq, &full);
                    same &= d.call.voice[1] == &d.knobbed[1] && !memcmp(&d.knobbed[1], &full, sizeof full);
                }
            }
    printf("style_test: %u voices with cables at random through the engine, %u of one cabled knob that recompute fewer values than the design has\n", cases, fewer);
    check("cables at random on FLOOR, REED and GLASS, one knob, two, all: the engine's controls are design_apply's on the whole voice at the moved places, to the bit",
          same && cases > 750u && glass_cases > 250u && fewer > 150u);
}
/* the time drone_knobs_run takes on this computer (a print, no check: the FM-1's is measured on it): FLOOR and three REEDs, one cable each (on MOV and PD1), and every designed knob of the four
 * cabled (two cables each). The bank's LFOs and the envelopes at their start, each call */
static void knob_timing_print(void)
{
    static drone_t d;
    static drone_controls_t c;
    static play_voice_t timed[4];
    static drone_voice_controls_t unmoved_of[4];
    static const uint8_t style_of[4] = { STYLE_FLOOR, STYLE_REED, STYLE_REED, STYLE_REED };
    mixer_channel_t level = mixer_channel_new();
    uint32_t all, v, s, n, calls = 20000u;
    for (all = 0; all < 2u; all++) {
        clock_t from;
        memset(&c, 0, sizeof c);
        c.master = DRONE_MASTER_MAX;
        for (v = 0; v < 4u; v++) {
            timed[v] = plain(style_of[v]);
            timed[v].design_place[2] = 40;
            for (s = 1; s < DESIGN_SLOTS; s++)
                if (all ? style_design(style_of[v])->designed >> s & 1u : s == 2u)
                    timed[v].design_mod[s][0] = (knob_mod_t){ KNOB_FROM_LFO + s % 12u, 50 }, timed[v].design_mod[s][1] = (knob_mod_t){ all ? KNOB_FROM_ENV + s % 12u : 0u, all ? -30 : 0 };
            play_voice_controls(&timed[v], &level, 0, 0, &c.voice[v], &unmoved_of[v], &c.knobs[v]);
        }
        drone_init(&d);
        from = clock();
        for (n = 0; n < calls; n++)
            drone_knobs_run(&d, &c);
        printf("style_test: drone_knobs_run, FLOOR and three REEDs, %s: %.2f us a call on this computer\n", all ? "every designed knob cabled" : "one cable each",
               (double)(clock() - from) * 1e6 / CLOCKS_PER_SEC / calls);
    }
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

        play = plain(style);                    /* TONE is brighter on every style but BOW (there it is PRESS, and there is no filter): its first filter opens, REED's PD amount goes up */
        style_patch(&play, &patch);
        play.knob[PLAY_TONE] = 127;
        style_patch(&play, &other);
        for (s = 0; s < DRONE_SLOTS && patch.block[s].type != DRONE_BLOCK_VCF; s++)
            ;
        check("a style has a filter, and TONE opens it; BOW has none, REED has none and TONE moves its PD amount up, and FLOOR's and GLASS's knobs are their designs' (TONE moves nothing)",
              style == STYLE_BOW ? s == DRONE_SLOTS
              : style == STYLE_REED ? s == DRONE_SLOTS && other.block[0].param[DRONE_VCO_PD] == patch.block[0].param[DRONE_VCO_PD]
              : style_design(style) ? s < DRONE_SLOTS && other.block[s].param[DRONE_VCF_CUTOFF] == patch.block[s].param[DRONE_VCF_CUTOFF]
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
    play.knob[PLAY_HP] = 0;                     /* LP alone: no band-pass by hand (Kevin, 2026-12-10) */
    set_amount(play.banked_mod[PLAY_BANKED_POS], 2, 50);
    style_patch(&play, &patch);
    check("no band-pass by hand: POSITION and the LFOs' amounts onto it do not go to the engine, so a design that moves HP (FLOOR's FREQ) cannot wake it",
          patch.band_shift == 0 && amount_of(patch.banked_mod[DRONE_BANKED_BAND_SHIFT], 2) == 0 && patch.band_high_less == 27);
    play.knob[PLAY_HP] = 40;
    style_patch(&play, &patch);
    check("a band-pass by hand: they go", patch.band_shift == -44 && amount_of(patch.banked_mod[DRONE_BANKED_BAND_SHIFT], 2) == 50);
    set_amount(play.banked_mod[PLAY_BANKED_POS], 2, 0);
    play.knob[PLAY_HP] = 0;
    play.knob[PLAY_POS] = PLAY_KNOB_MIDDLE;
    play.knob[PLAY_LP] = 127;

    /* STYLE is a knob: the patch is that style's. The style's LFOs go as deep as the style has them; SPEED: their speed */
    check("STYLE is a choice: a style a click, all the styles, FLOOR at power-on", play_knob_spec[PLAY_STYLE].top == STYLE_NSTYLE - 1
          && play_knob_spec[PLAY_STYLE].per_click == 1 && play_knob_spec[PLAY_STYLE].start == STYLE_FLOOR);
    play = plain(STYLE_REED);
    style_patch(&play, &other);
    check("the STYLE knob on REED: the patch is REED's, a PD RESO and its modulator", style_now(&play) == STYLE_REED
          && other.block[0].kind == DRONE_PD_RESO && other.block[1].kind == DRONE_MOD);
    reed_patch_tests();
    play = plain(STYLE_FLOOR);
    style_patch(&play, &patch);
    check("the style's LFOs go as deep as the style has them", patch.lfo[0][DRONE_LFO_DEPTH] == style_list[STYLE_FLOOR].patch.lfo[0][DRONE_LFO_DEPTH]
          && patch.lfo[1][DRONE_LFO_DEPTH] == style_list[STYLE_FLOOR].patch.lfo[1][DRONE_LFO_DEPTH] && patch.lfo[0][DRONE_LFO_DEPTH] > 0);
    {   /* the bank's LFOs move the STYLE: at 100, an LFO at its top goes the whole list; to the nearest style */
        int32_t sources[KNOB_FROM_END] = { 0 }, *lfo_out = sources + KNOB_FROM_LFO;     /* the sources' outputs by a cable's `from`, as the main loop has them */
        play = plain(STYLE_REED);
        lfo_out[4] = 32767;
        check("no amount: the bank does not push the style", style_pushed(&play, sources) == 0);
        set_amount(play.banked_mod[PLAY_BANKED_STYLE], 4, 100);
        check("an amount of 100 and the LFO at its top: the whole list up, nine stops with no BOW, so eight", style_pushed(&play, sources) == STYLE_NSTOPS - 1);
        lfo_out[4] = -32767;
        check("at its bottom: the whole list down", style_pushed(&play, sources) == -(STYLE_NSTOPS - 1));
        lfo_out[4] = 32767 / (STYLE_NSTOPS - 1) + 10;
        check("one part of the list up: one style", style_pushed(&play, sources) == 1);
        lfo_out[4] = 32767 / (2 * (STYLE_NSTOPS - 1)) - 300;
        check("less than half a style: none", style_pushed(&play, sources) == 0);
        lfo_out[4] = 32767 / (2 * (STYLE_NSTOPS - 1)) + 300;
        check("more than half a style: to the nearest, one", style_pushed(&play, sources) == 1);
        set_amount(play.banked_mod[PLAY_BANKED_STYLE], 4, -40);
        lfo_out[4] = 32767;
        check("an amount below 0: the LFO upside down, -40 is three styles down (-3.2 of the eight places, to the nearest)", style_pushed(&play, sources) == -3);
        set_amount(play.banked_mod[PLAY_BANKED_STYLE], 4, 100);
        set_amount(play.banked_mod[PLAY_BANKED_STYLE], 9, 100);
        lfo_out[4] = 32767 / (STYLE_NSTOPS - 1) + 10;
        lfo_out[9] = 2 * 32767 / (STYLE_NSTOPS - 1) + 10;
        check("two LFOs add up: one style and two styles are three", style_pushed(&play, sources) == 3);
        set_env_amount(play.banked_mod[PLAY_BANKED_STYLE], 6, -50);
        sources[KNOB_FROM_ENV + 6] = 32767;     /* the envelopes' picture: 32767 at its top */
        check("an envelope's cable adds, one way: -50 at its top is four styles down (step 2: every knob takes the envelopes too)", style_pushed(&play, sources) == 3 - 4);
        set_env_amount(play.banked_mod[PLAY_BANKED_STYLE], 6, 0);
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
        set_amount(play.banked_mod[PLAY_BANKED_STYLE], 2, 100);
        {
            int32_t sources[KNOB_FROM_END] = { 0 }, *lfo_out = sources + KNOB_FROM_LFO;     /* the sources' outputs by a cable's `from`, as the main loop has them */
            lfo_out[2] = 32767;
            play.style_push = (int8_t)style_pushed(&play, sources);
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

    /* ---- a designed style (design.h): the design's knobs alone, and what the play page does not show at its start in the sound (Kevin, 2026-12-07) ---- */
    {
        static const design_t designed = { .designed = 1u << 0 | 1u << 1 | 1u << 5, .freq_slot = 0, .knob_name = { [0] = "FREQ", [1] = "MOV", [5] = "TONE" } };
        play_voice_t moved, heard;
        uint32_t ok = 1, l;
        for (s = 0; s < STYLE_NSTYLE; s++)
            ok &= style_design(s) == design_of_style[s];
        check("style_design: the table's design of a style, none past the list", ok && style_design(STYLE_NSTYLE) == 0 && style_design(200u) == 0);
        play_voice_start(&moved, STYLE_FLOOR);
        check("a FLOOR starts as every style: SPEED and GRIT in their middle (they were MOV and GRIT at 0 until layout 26)",
              moved.knob[PLAY_STYLE] == STYLE_FLOOR && moved.knob[PLAY_SPEED] == PLAY_KNOB_MIDDLE && moved.knob[PLAY_GRIT] == PLAY_KNOB_MIDDLE && moved.knob[PLAY_TONE] == PLAY_KNOB_MIDDLE);
        for (s = 0, ok = 1; s < STYLE_NSTYLE; s++) {
            if (style_design(s))
                continue;
            moved = plain(s);
            moved.knob[PLAY_TONE] = 3, moved.knob[PLAY_SPEED] = 120, moved.knob[PLAY_HP] = 40, moved.howl[DRONE_HOWL_MIX] = 77;
            set_amount(moved.banked_mod[PLAY_BANKED_GRIT], 2, 60);
            style_patch(&moved, &patch);
            style_patch_with(&moved, 0, &other);
            ok &= !memcmp(&patch, &other, sizeof patch);
        }
        check("a style with no design: style_patch as before, every knob, the band and the howl the voice's", ok);
        for (s = 0, ok = 1; s < STYLE_NSTYLE; s++) {
            if (s == STYLE_BOW)
                continue;
            moved = plain(s);                   /* every value the play page of a designed voice does not show, away from its start */
            heard = plain(s);                   /* and what such a voice is heard with: those at their start, the rest the voice's */
            for (k = 0; k < PLAY_NKNOB; k++)
                if (k != PLAY_STYLE)
                    moved.knob[k] = (uint8_t)(k * 5u + 1u);
            for (k = 0; k < DRONE_HOWL_NPARAM; k++)
                moved.howl[k] = (uint8_t)(k + 9u);
            moved.howl_fine = 77;
            for (k = 0; k < PLAY_NBANKED; k++)
                for (l = 0; l < KNOB_MODS; l++)     /* three cables on each knob */
                    set_amount(moved.banked_mod[k], (k + l * 5u) % DRONE_BANK_LFOS, (int8_t)(k + l + 1u));
            moved.freq = heard.freq = 5000;
            moved.dis[1] = heard.dis[1] = 90, moved.dis_to[1] = heard.dis_to[1] = DRONE_TO_PITCH;
            moved.vca_less = heard.vca_less = 30;
            set_amount(moved.vca_mod, 4, -20), set_amount(heard.vca_mod, 4, -20), set_env_amount(moved.vca_mod, 2, 50), set_env_amount(heard.vca_mod, 2, 50);
            moved.design_place[1] = heard.design_place[1] = 99;
            for (k = 0; k < PLAY_NBANKED; k++)  /* the FREQ's and the STYLE's cables; the band's, every voice's (Kevin, 2026-12-08); the GAIN's too: a fixed key of every voice */
                if (k == PLAY_BANKED_FREQ || k == PLAY_BANKED_STYLE || (k >= PLAY_BANKED_HP && k <= PLAY_BANKED_LP) || k == PLAY_BANKED_GAIN)
                    memcpy(heard.banked_mod[k], moved.banked_mod[k], sizeof heard.banked_mod[k]);
            heard.knob[PLAY_HP] = moved.knob[PLAY_HP], heard.knob[PLAY_POS] = moved.knob[PLAY_POS], heard.knob[PLAY_LP] = moved.knob[PLAY_LP];
            style_patch_with(&moved, &designed, &patch);
            style_patch_with(&heard, 0, &other);
            for (k = 0; k < DRONE_DIS_NPARAM; k++)     /* and the values a design may move that no knob of the voice holds, where Macro Craft's page starts them */
                other.noise_own[k] = (uint8_t)(k == DRONE_NOISE_RATE ? style_noise_rate_top(s) : drone_dis_spec[DRONE_DIS_NOISE][k].start);
            for (k = 0; k < DRONE_HOWL_LFO_NPARAM; k++)
                other.howl_lfo[k] = (uint8_t)drone_howl_lfo_spec[k].start;
            for (k = 0; k < DRONE_COMP_NPARAM; k++)
                other.howl_comp[k] = (uint8_t)drone_comp_spec[k].start;
            ok &= !memcmp(&patch, &other, sizeof patch);
        }
        check("a designed style is heard with its knobs and its howl at their start (its loop is its design's) and no LFO on them, its own noise, its howl's LFO and compressor at Macro Craft's start; its FREQ, its band, the amounts onto FREQ, STYLE, GAIN and the band, its disruptors and its VCA the voice's", ok);
        moved = plain(STYLE_FLOOR);
        moved.knob[PLAY_SPEED] = 0, moved.howl[DRONE_HOWL_MIX] = 100, moved.knob[PLAY_HP] = 90;
        heard = moved;
        style_patch_with(&moved, &designed, &patch);
        check("and the voice's own values stay as they are, for a style with no design; its band is heard (HP 90), its raw loop not (MIX 0)", !memcmp(&moved, &heard, sizeof moved) && patch.howl[DRONE_HOWL_MIX] == 0 && patch.band_low == 90);
        {   /* the one path of a voice into the engine, the FM-1's (main.c's play_apply) and the proof's (local/voice_test/engine.c): its style, its channel, then its design's moves, on */
            mixer_channel_t channel = mixer_channel_new();
            drone_voice_controls_t by_hand;
            uint32_t st, muted;
            for (st = 0, ok = 1; st < STYLE_NSTYLE; st++)
                for (muted = 0; muted < 2u; muted++) {
                    moved = plain(st);
                    for (k = 0; k < DESIGN_SLOTS; k++)
                        moved.design_place[k] = (uint8_t)(k * 7u % 128u);
                    moved.freq = 6000;
                    channel.value[MIXER_LEVEL] = 140;
                    style_patch(&moved, &by_hand);
                    mixer_apply(&channel, 30, (int)muted, &by_hand);
                    if (style_design(st))
                        design_apply(style_design(st), moved.design_place, moved.freq, &by_hand);
                    by_hand.on = 1;
                    play_voice_patch(&moved, &channel, 30, (int)muted, &patch);
                    ok &= !memcmp(&patch, &by_hand, sizeof patch);
                }
            check("play_voice_patch: the style's patch, the channel (its level, DUCK and mute), the design's moves on a designed style, and the voice on", ok && style_design(STYLE_FLOOR));
        }
    }
    /* GRIT on a style with a feedback cable: its level */
    play = plain(STYLE_GROWL);
    style_patch(&play, &patch);
    play.knob[PLAY_GRIT] = 127;
    style_patch(&play, &other);
    check("GROWL has a feedback cable, and GRIT makes it louder", patch.fb[DRONE_FB_LEVEL] > 0
          && other.fb[DRONE_FB_LEVEL] > patch.fb[DRONE_FB_LEVEL]);

    /* the bank's cables onto a played voice: FREQ, TONE, GRIT and SPEED in the engine; STYLE is not the engine's. On GROWL, a style with no design whose routes are TONE onto its filter and GRIT
     * onto its cable and its resonance (GLASS was the example until Kevin designed it, 2026-12-21: a designed voice hears TONE, GRIT and SPEED at their start, with no cable) */
    play = plain(STYLE_GROWL);
    style_patch(&play, &patch);
    for (s = 0, k = 0; s < DRONE_NBANKED * DRONE_BANK_LFOS; s++)
        k |= (uint32_t)amount_of(patch.banked_mod[s / DRONE_BANK_LFOS], s % DRONE_BANK_LFOS);
    check("no amount on the play page: none in the patch (it sounds as it did)", k == 0 && PLAY_NBANKED == 26);
    set_amount(play.banked_mod[PLAY_BANKED_FREQ], 3, 40);
    set_amount(play.banked_mod[PLAY_BANKED_TONE], 5, -30);
    set_amount(play.banked_mod[PLAY_BANKED_STYLE], 0, 100);
    set_amount(play.banked_mod[PLAY_BANKED_GRIT], 11, -100);
    set_amount(play.banked_mod[PLAY_BANKED_GRIT], 2, 20);
    set_amount(play.banked_mod[PLAY_BANKED_SPEED], 4, -70);
    set_amount(play.banked_mod[PLAY_BANKED_GAIN], 9, 33);
    set_amount(play.banked_mod[PLAY_BANKED_HP], 2, 11);
    set_amount(play.banked_mod[PLAY_BANKED_POS], 3, -22);
    set_amount(play.banked_mod[PLAY_BANKED_LP], 5, -44);
    style_patch(&play, &patch);
    play.knob[PLAY_HP] = 10;                    /* a band-pass: POSITION's amounts go (with none, they do not: see above) */
    play.knob[PLAY_LP] = 100;
    style_patch(&play, &patch);
    check("HP, POSITION and LP: the voice's band", amount_of(patch.banked_mod[DRONE_BANKED_BAND_LOW], 2) == 11 && amount_of(patch.banked_mod[DRONE_BANKED_BAND_SHIFT], 3) == -22
          && amount_of(patch.banked_mod[DRONE_BANKED_BAND_HIGH], 5) == -44
          && amount_of(patch.banked_mod[DRONE_BANKED_BAND_HIGH], 2) == 0);
    check("GAIN and FREQ: the voice's level and its pitch", amount_of(patch.banked_mod[DRONE_BANKED_LEVEL], 9) == 33 && amount_of(patch.banked_mod[DRONE_BANKED_LEVEL], 1) == 0
          && amount_of(patch.banked_mod[DRONE_BANKED_PITCH], 3) == 40 && amount_of(patch.banked_mod[DRONE_BANKED_PITCH], 5) == 0);
    check("SPEED: the speed of the voice's own LFOs", amount_of(patch.banked_mod[DRONE_BANKED_LFO_SPEED], 4) == -70
          && amount_of(patch.banked_mod[DRONE_BANKED_LFO_SPEED], 3) == 0 && drone_banked_reach[DRONE_BANKED_LFO_SPEED] == (PLAY_SPEED_REACH * 127 + 32) / PLAY_KNOB_MIDDLE);
    for (s = 0, k = 0; s < DRONE_BANK_LFOS; s++)
        k |= (uint32_t)amount_of(patch.banked_mod[DRONE_BANKED_LFO_DEPTH], s);
    check("the amount onto STYLE is no cable of the patch: the main loop moves the style", k == 0);
    for (s = 0, k = 1; s < STYLE_ROUTES; s++) {    /* GROWL: TONE to the filter, GRIT to the feedback and the resonance */
        const style_route_t *route = &style_list[STYLE_GROWL].route[s];
        const knob_mod_t *amounts = patch.banked_mod[DRONE_BANKED_ROUTE + s];
        k &= patch.bank_route[s].block == route->block && patch.bank_route[s].param == route->param
             && patch.bank_route[s].reach == route->reach * 127 / 64;
        k &= route->knob == PLAY_TONE ? amount_of(amounts, 5) == -30 && amount_of(amounts, 11) == 0
                                      : amount_of(amounts, 11) == -100 && amount_of(amounts, 2) == 20 && amount_of(amounts, 5) == 0;
    }
    check("TONE and GRIT: each route of the knob, its whole range (127 steps of the knob) each way", k && STYLE_TO_FB == DRONE_SLOTS
          && DRONE_BANK_ROUTES == STYLE_ROUTES);
    for (s = 0, k = 1; s < STYLE_ROUTES; s++) {    /* the bank never takes a value past its knob's ends */
        int32_t reach = style_list[STYLE_GROWL].route[s].reach;
        k &= patch.bank_low[DRONE_BANKED_ROUTE + s] == -reach && patch.bank_high[DRONE_BANKED_ROUTE + s] == 63 * reach / 64;
    }
    check("the knobs at their middle: the bank has each route's reach down, and up as far as the knob's top", k
          && patch.bank_low[DRONE_BANKED_LFO_SPEED] == -PLAY_SPEED_REACH && patch.bank_high[DRONE_BANKED_LFO_SPEED] == 63 * PLAY_SPEED_REACH / 64);
    play.knob[PLAY_TONE] = 127;
    play.knob[PLAY_GRIT] = 0;
    play.knob[PLAY_SPEED] = 96;
    style_patch(&play, &patch);
    for (s = 0, k = 1; s < STYLE_ROUTES; s++) {
        const style_route_t *route = &style_list[STYLE_GROWL].route[s];
        int32_t low = patch.bank_low[DRONE_BANKED_ROUTE + s], high = patch.bank_high[DRONE_BANKED_ROUTE + s];
        k &= route->knob == PLAY_TONE ? high == 0 && low == -route->reach - 63 * route->reach / 64
                                      : low == 0 && high == route->reach + 63 * route->reach / 64;
    }
    check("a knob at its top: no room up, its whole travel down; a knob at 0: no room down, its whole travel up; the SPEED at three quarters", k
          && patch.bank_low[DRONE_BANKED_LFO_SPEED] == -PLAY_SPEED_REACH - 12 && patch.bank_high[DRONE_BANKED_LFO_SPEED] == 63 * PLAY_SPEED_REACH / 64 - 12);
    play.knob[PLAY_TONE] = play.knob[PLAY_GRIT] = play.knob[PLAY_SPEED] = PLAY_KNOB_MIDDLE;
    play = plain(STYLE_TIDE);                   /* in the engine: TONE at 0, an LFO always up on it, 100 */
    play.knob[PLAY_TONE] = 0;
    set_amount(play.banked_mod[PLAY_BANKED_TONE], DRONE_BANK_LFOS - 1u, 100);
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
                set_amount(play.banked_mod[banked_of[who]], who + 1u, (int8_t)(10 * (int)(who + 1u)));
            }
            style_patch(&play, &patch);
            for (who = 0; who < DRONE_STRING_NCTL; who++) {
                int knob = knob_at[at];
                if (who == DRONE_STRING_SYMPA) {        /* no knob: off, and no LFO lifts it from 0 */
                    ok &= patch.string[who] == 0;
                    for (l = 0; l < DRONE_BANK_LFOS; l++)
                        ok &= amount_of(patch.banked_mod[DRONE_BANKED_STRING + who], l) == 0;
                    continue;
                }
                ok &= patch.string[who] == knob;
                ok &= patch.bank_low[DRONE_BANKED_STRING + who] == -knob && patch.bank_high[DRONE_BANKED_STRING + who] == 127 - knob;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= amount_of(patch.banked_mod[DRONE_BANKED_STRING + who], l) == (l == who + 1u ? 10 * (int)(who + 1u) : 0);
            }
        }
        check("a BOW's values: the bank's amounts as the voice has them, and the room a knob has left, down and up (-knob, 127 - knob); SYMPA 0 with no amount, whatever is saved", ok);
        {   /* SYMPA saved at its top with an LFO at 100 on it: the engine's SYMPA stays 0 with the LFO at either end */
            int32_t bank_now[DRONE_BANK_LFOS] = { 0 }, value_q8[DRONE_STRING_NCTL];
            play = plain(STYLE_BOW);
            play.knob[PLAY_SYMPA] = 127;
            set_amount(play.banked_mod[PLAY_BANKED_SYMPA], 3, 100);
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
        set_amount(play.banked_mod[PLAY_BANKED_TONE], 0, 50);
        style_patch(&play, &patch);
        check("a BOW has no route: the amount onto TONE is PRESS's, and no route takes it", amount_of(patch.banked_mod[DRONE_BANKED_STRING + DRONE_STRING_PRESS], 0) == 50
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
                set_amount(play.banked_mod[loop_banked[who]], who + 1u, (int8_t)(10 * (int)(who + 1u)));
            }
            style_patch(&play, &patch);
            for (who = 0; who < DRONE_LOOP_NCTL; who++) {
                int knob = knob_at[at];
                ok &= patch.loop[who] == knob;
                ok &= patch.bank_low[DRONE_BANKED_LOOP + who] == -knob && patch.bank_high[DRONE_BANKED_LOOP + who] == 127 - knob;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= amount_of(patch.banked_mod[DRONE_BANKED_LOOP + who], l) == (l == who + 1u ? 10 * (int)(who + 1u) : 0);
            }
        }
        check("a BOW's five loop knobs: each value as it is, the bank's amounts as the voice has them, and the room the knob has left", ok);
        for (st = 0, ok = 1; st < STYLE_NSTYLE; st++) {
            if (st == STYLE_BOW)
                continue;
            play = plain(st);
            for (who = 0; who < DRONE_LOOP_NCTL; who++) {
                play.knob[loop_knob[who]] = 100;
                set_amount(play.banked_mod[loop_banked[who]], 2, 50);
            }
            style_patch(&play, &patch);
            for (who = 0; who < DRONE_LOOP_NCTL; who++) {
                ok &= patch.loop[who] == 0;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= amount_of(patch.banked_mod[DRONE_BANKED_LOOP + who], l) == 0;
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
                    set_amount(play.banked_mod[source_banked[who]], who + 1u, (int8_t)(10 * (int)(who + 1u)));
                }
                style_patch(&play, &patch);
                for (who = 0; who < DRONE_SOURCE_NCTL; who++) {
                    int knob = knob_at[at];
                    ok &= patch.source[who] == knob;
                    ok &= patch.bank_low[DRONE_BANKED_SOURCE + who] == -knob && patch.bank_high[DRONE_BANKED_SOURCE + who] == 127 - knob;
                    for (l = 0; l < DRONE_BANK_LFOS; l++)
                        ok &= amount_of(patch.banked_mod[DRONE_BANKED_SOURCE + who], l) == (l == who + 1u ? 10 * (int)(who + 1u) : 0);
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
                set_amount(play.banked_mod[source_banked[who]], 2, 50);
            }
            style_patch(&play, &patch);
            for (who = 0; who < DRONE_SOURCE_NCTL; who++) {
                ok &= patch.source[who] == style_list[st].patch.source[who];     /* 0, or REED's modulator's depths */
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= amount_of(patch.banked_mod[DRONE_BANKED_SOURCE + who], l) == 0;
            }
        }
        check("a voice of another style: the four are the style's own for the engine (0, or REED's modulator's depths), with no LFO on them, whatever the knobs hold", ok);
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
        set_amount(before.banked_mod[PLAY_BANKED_SOURCE2], 6, 41);
        set_amount(before.banked_mod[PLAY_BANKED_SOURCE3], 0, -9);
        set_amount(before.banked_mod[PLAY_BANKED_FEEDBACK], 1, 21);
        set_amount(before.banked_mod[PLAY_BANKED_RESONANCE], 11, -22);
        set_amount(before.banked_mod[PLAY_BANKED_STRUCTURE], 10, -17);
        set_amount(before.banked_mod[PLAY_BANKED_TUNE], 2, 40);
        set_amount(before.banked_mod[PLAY_BANKED_SYMPA], 3, -38);
        set_amount(before.banked_mod[PLAY_BANKED_BOUNCE], 9, 14);
        set_amount(before.banked_mod[PLAY_BANKED_RING], 7, 12);
        set_amount(before.banked_mod[PLAY_BANKED_BRIGHT], 8, -13);
        set_amount(before.banked_mod[PLAY_BANKED_LP], 6, -30);
        before.dis[1] = 50;
        before.dis_to[1] = DRONE_TO_SOUND;
        set_amount(before.banked_mod[PLAY_BANKED_FREQ], 3, 40);
        set_amount(before.banked_mod[PLAY_BANKED_GAIN], 4, -20);
        set_amount(before.banked_mod[PLAY_BANKED_OWN], 5, 10);
        set_amount(before.banked_mod[PLAY_BANKED_LINK], 2, 30);     /* no knob holds LINK now: random does not make it, and does not put an amount on it */
        set_amount(before.banked_mod[PLAY_BANKED_TONE], 0, 100);      /* an amount of before: a random voice does not keep it */
        set_amount(before.banked_mod[PLAY_BANKED_TONE], 1, 100);
        set_amount(before.banked_mod[PLAY_BANKED_TONE], 2, 100);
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
                kept &= !memcmp(play.banked_mod[kept_banked[k]], before.banked_mod[kept_banked[k]], sizeof play.banked_mod[kept_banked[k]]);
            for (k = 0; k < sizeof random_knob; k++) {
                ranged &= play.knob[random_knob[k]] <= play_knob_spec[random_knob[k]].top;
                moved += play.knob[random_knob[k]] != before.knob[random_knob[k]];
            }
            styles |= 1u << play.knob[PLAY_STYLE];
            for (k = 0; k < sizeof random_banked; k++) {
                uint32_t on_it = 0;
                for (l = 0; l < DRONE_BANK_LFOS; l++) {
                    int32_t amount = amount_of(play.banked_mod[random_banked[k]], l);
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
            set_amount(before.banked_mod[k], k % DRONE_BANK_LFOS, (int8_t)(k + 1));       /* an amount of each kind */
        set_amount(before.banked_mod[PLAY_BANKED_TONE], 5, 100);
        for (seed = 1; seed <= 200u; seed++) {
            uint32_t state = seed * 2654435761u;
            after = before;
            play_random_lfo(&after, &state);
            knobs_stay &= !memcmp(after.knob, before.knob, sizeof after.knob) && after.freq == before.freq && after.bow_source == before.bow_source
                       && after.style_push == before.style_push && !memcmp(after.dis, before.dis, sizeof after.dis)
                       && !memcmp(after.dis_to, before.dis_to, sizeof after.dis_to);
            for (k = 0; k < sizeof kept_banked; k++)
                kept &= !memcmp(after.banked_mod[kept_banked[k]], before.banked_mod[kept_banked[k]], sizeof after.banked_mod[kept_banked[k]]);
            for (k = 0; k < sizeof random_banked; k++) {
                uint32_t on_it = 0;
                for (l = 0; l < DRONE_BANK_LFOS; l++) {
                    ranged &= amount_of(after.banked_mod[random_banked[k]], l) >= -100 && amount_of(after.banked_mod[random_banked[k]], l) <= 100;
                    on_it += amount_of(after.banked_mod[random_banked[k]], l) != 0;
                }
                few &= on_it <= PLAY_RANDOM_LFOS;
                cabled += on_it;
            }
            again |= memcmp(after.banked_mod[PLAY_BANKED_TONE], before.banked_mod[PLAY_BANKED_TONE], sizeof after.banked_mod[PLAY_BANKED_TONE]) != 0;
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
                kept &= amount_of(after.banked_mod[k], l) == 0;
        check("RESET LFO: every amount onto the voice is 0, the band's, the FREQ's, STRUCTURE's, TUNE's and SYMPA's too, and the style's push",
              kept && after.style_push == 0 && amount_of(before.banked_mod[PLAY_BANKED_STRUCTURE], PLAY_BANKED_STRUCTURE % DRONE_BANK_LFOS) != 0
              && amount_of(before.banked_mod[PLAY_BANKED_TUNE], PLAY_BANKED_TUNE % DRONE_BANK_LFOS) != 0 && amount_of(before.banked_mod[PLAY_BANKED_SYMPA], PLAY_BANKED_SYMPA % DRONE_BANK_LFOS) != 0);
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
              && !memcmp(after.dis_to, before.dis_to, sizeof after.dis_to) && !memcmp(after.banked_mod, before.banked_mod, sizeof after.banked_mod)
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
        set_amount(before.banked_mod[PLAY_BANKED_RING], 3, 12);
        set_amount(before.banked_mod[PLAY_BANKED_STYLE], 1, 80);      /* a record that broke the rule: random puts it right */
        set_amount(before.banked_mod[PLAY_BANKED_TONE], 0, 100);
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
                    no_style_amount &= amount_of(after.banked_mod[PLAY_BANKED_STYLE], l) == 0;
                kept &= after.freq == before.freq && after.bow_source == before.bow_source && after.knob[PLAY_RING] == before.knob[PLAY_RING]
                     && after.knob[PLAY_FEEDBACK] == before.knob[PLAY_FEEDBACK] && !memcmp(after.banked_mod[PLAY_BANKED_RING], before.banked_mod[PLAY_BANKED_RING], sizeof after.banked_mod[PLAY_BANKED_RING]);
                if (!random_lfo)
                    for (k = 0; k < sizeof drawn; k++)
                        moved += after.knob[drawn[k]] != before.knob[drawn[k]];
                else
                    kept &= !memcmp(after.knob, before.knob, sizeof after.knob);
                for (k = 0; k < sizeof drawn_banked; k++) {
                    uint32_t on_it = 0;
                    for (l = 0; l < DRONE_BANK_LFOS; l++)
                        on_it += amount_of(after.banked_mod[drawn_banked[k]], l) != 0;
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
                plain_voice.knob[k] = k == PLAY_STYLE ? plain_voice.knob[k] : (uint8_t)play_knob_spec[k].start;
            ok &= !memcmp(&plain_voice, &voice[v], sizeof plain_voice) && voice[v].knob[PLAY_STYLE] == (v == DRONE_STRING_VOICE ? STYLE_BOW : v)
               && style_allowed(v, voice[v].knob[PLAY_STYLE]);
            ok &= (double)style_freq_hz10(voice[v].freq) > hz_at_start[v] * 10.0 - 1.0 && (double)style_freq_hz10(voice[v].freq) < hz_at_start[v] * 10.0 + 1.0;
            for (k = 0; k < PLAY_NBANKED; k++)
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    ok &= !amount_of(voice[v].banked_mod[k], l);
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
        set_amount(reed.banked_mod[PLAY_BANKED_TONE], 0, 40);
        set_amount(reed.banked_mod[PLAY_BANKED_GAIN], 4, -20);
        set_amount(reed.banked_mod[PLAY_BANKED_HP], 11, 100);
        set_amount(reed.banked_mod[PLAY_BANKED_FREQ], 3, 25);     /* the pitch's: the voice's, whatever the style */
        set_amount(reed.banked_mod[PLAY_BANKED_STYLE], 7, -60);   /* the STYLE's: the voice's */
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
                start_ok &= amount_of(voice.banked_mod[k], l) == amount_of(reed.banked_mod[k], l);
        check("REED to METAL, a style it never had: it comes with the values in hand, its knobs, its GAIN and its LFO amounts, as before", start_ok && gain == reed_gain);
        for (k = 0; k < sizeof own_banked; k++)
            stays &= !memcmp(voice.banked_mod[own_banked[k]], reed.banked_mod[own_banked[k]], sizeof voice.banked_mod[own_banked[k]]);
        check("and its FREQ, the amounts onto FREQ and STYLE, the push, its SOURCE and its disruptors stay", stays && voice.freq == 7000 && voice.bow_source == 3
              && voice.style_push == 0 && !memcmp(voice.dis, reed.dis, sizeof voice.dis) && !memcmp(voice.dis_to, reed.dis_to, sizeof voice.dis_to));
        check("REED's memory holds its values as their difference from the start: its TONE, its GAIN, its amounts; the FREQ's and the STYLE's rows are not in it",
              memory[STYLE_REED].knob[PLAY_TONE] == (11 ^ PLAY_KNOB_MIDDLE) && memory[STYLE_REED].knob[PLAY_GRIT] == PLAY_KNOB_MIDDLE && memory[STYLE_REED].knob[PLAY_STYLE] == STYLE_MEMORY_KEPT
              && memory[STYLE_REED].knob[PLAY_RING] == 0 && memory[STYLE_REED].gain == (150 ^ mixer_spec[MIXER_LEVEL].start)
              && amount_of(memory[STYLE_REED].banked_mod[PLAY_BANKED_TONE], 0) == 40 && amount_of(memory[STYLE_REED].banked_mod[PLAY_BANKED_GAIN], 4) == -20
              && amount_of(memory[STYLE_REED].banked_mod[PLAY_BANKED_FREQ], 3) == 0 && amount_of(memory[STYLE_REED].banked_mod[PLAY_BANKED_STYLE], 7) == 0);
        voice.knob[PLAY_TONE] = 120;                /* METAL played with its own values */
        voice.knob[PLAY_SOURCE1] = 7;
        set_amount(voice.banked_mod[PLAY_BANKED_SOURCE1], 2, 66);
        gain = 40;
        play_style_set(&voice, &gain, memory, STYLE_FLOOR);
        check("METAL to FLOOR, a style it never had: METAL's values in hand", voice.knob[PLAY_TONE] == 120 && voice.knob[PLAY_SOURCE1] == 7
              && gain == 40 && amount_of(voice.banked_mod[PLAY_BANKED_SOURCE1], 2) == 66);
        voice.knob[PLAY_TONE] = 3;                  /* FLOOR played: its own values from here */
        gain = 60;
        play_style_set(&voice, &gain, memory, STYLE_REED);
        check("then back to REED: every value of the voice is the one it had on REED, its GAIN too", !memcmp(&voice, &reed, sizeof voice) && gain == reed_gain);
        style_patch(&voice, &patch_after);
        check("and its patch is the one it had before the turns, byte for byte", !memcmp(&reed_patch, &patch_after, sizeof reed_patch));
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        check("and to METAL again: its values come back too (TONE 120, SOURCE1 7, the amount onto it, GAIN 40)", voice.knob[PLAY_TONE] == 120 && voice.knob[PLAY_SOURCE1] == 7
              && amount_of(voice.banked_mod[PLAY_BANKED_SOURCE1], 2) == 66 && gain == 40 && voice.freq == 7000);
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
            if (style_design(v))                /* a designed style is heard with its howl at its start (style_heard, above) */
                continue;
            voice = plain(v);
            memcpy(voice.howl, set, sizeof voice.howl);
            style_patch(&voice, &patch_now);
            for (k = 0; k < DRONE_HOWL_NPARAM && style_has_howl(v); k++)
                ok &= patch_now.howl[k] == (set[k] > drone_howl_spec[k].top ? drone_howl_spec[k].top : set[k]);
        }
        check("style_patch gives the engine the voice's howl on every style with no design but REED, each value within its top", ok);
        for (v = 0, ok = 1; v < STYLE_NSTYLE; v++)
            ok &= style_has_howl(v) == (v != STYLE_REED && v != STYLE_GLASS);
        voice = plain(STYLE_REED);
        memcpy(voice.howl, set, sizeof voice.howl);
        voice.howl_fine = 77;
        kept = voice;
        style_patch(&voice, &patch_now);
        for (k = 0; k < DRONE_HOWL_NPARAM; k++)
            ok &= patch_now.howl[k] == drone_howl_spec[k].start;
        check("a REED has no howl (Kevin, 2026-12-15), and with GLASS (2026-12-21) the two styles with none: the engine gets MIX 0, whatever the voice keeps for another style",
              ok && patch_now.howl[DRONE_HOWL_MIX] == 0 && patch_now.howl_fine == 0 && !memcmp(&voice, &kept, sizeof voice));
        voice = plain(STYLE_REED);
        memcpy(voice.howl, set, sizeof voice.howl);
        kept = voice;
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        ok = !memcmp(voice.howl, kept.howl, sizeof voice.howl);
        play_style_set(&voice, &gain, memory, STYLE_REED);
        check("a change of style keeps the howl, and back too: it is the voice's", ok && !memcmp(voice.howl, kept.howl, sizeof voice.howl));
        check("and the styles' memories keep their size: no howl in them", sizeof(style_memory_t) == PLAY_NKNOB + 1u + PLAY_NBANKED * KNOB_MODS * sizeof(knob_mod_t));
        play_randomize(&voice, &seed);
        ok = !memcmp(voice.howl, kept.howl, sizeof voice.howl);
        play_set_voice(&voice);
        check("RANDOM VOICE and SET VOICE leave the howl as it is", ok && !memcmp(voice.howl, kept.howl, sizeof voice.howl));
        /* PITCH's fine: a voice starts with none, the engine gets it held (0 at PITCH's top), the pitch helpers split and join it, and a change of style, RANDOM VOICE and SET VOICE keep it */
        play_voice_start(&voice, 3);            /* a GROWL: a REED and a GLASS have no howl */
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
        voice = plain(STYLE_REED);              /* the designed knobs' places are the voice's too */
        for (k = 0; k < DESIGN_SLOTS; k++)
            voice.design_place[k] = (uint8_t)(k * 2u);
        kept = voice;
        play_style_set(&voice, &gain, memory, STYLE_FLOOR);
        ok = !memcmp(voice.design_place, kept.design_place, sizeof voice.design_place);
        play_style_set(&voice, &gain, memory, STYLE_REED);
        ok &= !memcmp(voice.design_place, kept.design_place, sizeof voice.design_place);
        play_randomize(&voice, &seed);
        check("a change of style and RANDOM VOICE keep the designed knobs' places: they are the voice's", ok && !memcmp(voice.design_place, kept.design_place, sizeof voice.design_place));
        play_set_voice(&voice);
        for (k = 0, ok = 1; k < DESIGN_SLOTS; k++)
            ok &= voice.design_place[k] == 0;
        check("SET VOICE puts the designed knobs at 0, as the other knobs at their start", ok);
        for (v = 0, ok = 1; v < DRONE_VOICES; v++) {
            play_voice_start(&voice, v);
            for (k = 0; k < DESIGN_SLOTS; k++)
                ok &= voice.design_place[k] == 0;
        }
        check("a voice starts with its designed knobs at 0", ok);
        voice = plain(STYLE_REED);              /* and their cables (knob.h): the voice's, as the places */
        voice.design_mod[2][0] = (knob_mod_t){ KNOB_FROM_LFO + 3u, 40 }, voice.design_mod[2][1] = (knob_mod_t){ KNOB_FROM_ENV + 1u, -70 };
        voice.design_mod[5][2] = (knob_mod_t){ KNOB_FROM_LFO, 100 };
        kept = voice;
        play_style_set(&voice, &gain, memory, STYLE_FLOOR);
        ok = !memcmp(voice.design_mod, kept.design_mod, sizeof voice.design_mod);
        play_style_set(&voice, &gain, memory, STYLE_REED);
        play_randomize(&voice, &seed);
        play_random_lfo(&voice, &seed);
        check("a change of style, RANDOM VOICE and RANDOM LFO keep the designed knobs' cables", ok && !memcmp(voice.design_mod, kept.design_mod, sizeof voice.design_mod));
        play_reset_lfo(&voice);
        check("RESET LFO takes the LFOs' cables away, and keeps the envelopes', as on the VCA", !voice.design_mod[2][0].from && !voice.design_mod[2][0].amount
              && !voice.design_mod[5][2].from && !voice.design_mod[5][2].amount && voice.design_mod[2][1].from == KNOB_FROM_ENV + 1u && voice.design_mod[2][1].amount == -70);
        play_set_voice(&voice);
        for (k = 0, ok = 1; k < DESIGN_SLOTS; k++)
            ok &= knob_uncabled(voice.design_mod[k]) && !voice.design_mod[k][0].from && !voice.design_mod[k][1].from && !voice.design_mod[k][2].from;
        check("SET VOICE takes every cable away", ok);
        for (v = 0, ok = 1; v < DRONE_VOICES; v++) {
            play_voice_start(&voice, v);
            for (k = 0; k < DESIGN_SLOTS; k++)
                ok &= knob_uncabled(voice.design_mod[k]) && !voice.design_mod[k][0].from;
        }
        check("a voice starts with no cable", ok);
    }
    knob_engine_tests();
    knob_cable_tests();
    knob_random_tests();
    knob_timing_print();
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
                ok &= !amount_of(voice.vca_mod, k) && !env_amount_of(voice.vca_mod, k);
            style_patch(&voice, &patch_now);
            ok &= !patch_now.vca_less && knob_uncabled(patch_now.vca_mod);
        }
        check("a voice starts with its VCA at 100 % and no amount onto it: the engine's VCA as none", ok);
        for (s = 0, ok = 1; s < STYLE_NSTYLE; s++) {
            voice = plain(s);
            voice.vca_less = DRONE_VCA_TOP - 38u;
            set_amount(voice.vca_mod, 2, -40);
            set_env_amount(voice.vca_mod, 11, 100);
            style_patch(&voice, &patch_now);
            ok &= play_vca(&voice) == 38u && patch_now.vca_less == DRONE_VCA_TOP - 38u && amount_of(patch_now.vca_mod, 2) == -40 && env_amount_of(patch_now.vca_mod, 11) == 100 && amount_of(patch_now.vca_mod, 1) == 0;
            voice.vca_less = 250;               /* past its end (a record not ours): 0 % */
            style_patch(&voice, &patch_now);
            ok &= play_vca(&voice) == 0u && patch_now.vca_less == DRONE_VCA_TOP;
        }
        check("on every style, the engine takes the VCA's level and its amounts as they are; a level past its end is 0 %", ok);
        voice = plain(STYLE_REED);
        voice.vca_less = 80;
        set_amount(voice.vca_mod, 0, 55);
        set_env_amount(voice.vca_mod, 3, -70);
        kept = voice;
        play_style_set(&voice, &gain, memory, STYLE_METAL);
        ok = voice.vca_less == 80 && !memcmp(voice.vca_mod, kept.vca_mod, sizeof kept.vca_mod);
        play_style_set(&voice, &gain, memory, STYLE_REED);
        play_randomize(&voice, &seed);
        play_random_lfo(&voice, &seed);
        play_set_voice(&voice);
        check("a change of style, RANDOM VOICE, RANDOM LFO and SET VOICE keep the VCA, its LFOs' and its envelopes' amounts",
              ok && voice.vca_less == 80 && !memcmp(voice.vca_mod, kept.vca_mod, sizeof kept.vca_mod));
        play_reset_lfo(&voice);
        check("RESET LFO: the LFOs' amounts onto the VCA go too; its level and the envelopes' amounts stay",
              voice.vca_less == 80 && !(knob_sources(voice.vca_mod) & lfo_sources) && (knob_sources(voice.vca_mod) & ~lfo_sources) == (knob_sources(kept.vca_mod) & ~lfo_sources));
        {   /* the VCA at 100 % with an envelope's amount up (it stays at 100 %): the styles' own patches sound as with none, to the bit: a FLOOR,
             * a GROWL with its HOWL (a GLASS until 2026-12-21, when GLASS lost its HOWL), and the BOW on OP5 */
            static drone_t twin;
            static drone_controls_t twin_controls;
            static int32_t twin_out[2u * DRONE_BLOCK_FRAMES];
            static const uint8_t styles[3] = { STYLE_FLOOR, STYLE_GROWL, STYLE_BOW };
            uint32_t e, p, block;
            for (s = 0, ok = 1; s < 3u; s++) {
                voice = plain(styles[s]);
                voice.knob[PLAY_SPEED] = 90;
                voice.knob[PLAY_GRIT] = 70;
                voice.howl[DRONE_HOWL_MIX] = 90;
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
                set_env_amount(twin_controls.voice[DRONE_STRING_VOICE].vca_mod, 4, 100);
                drone_init(&engine);
                drone_init(&twin);
                for (block = 0; block < 300u; block++) {
                    drone_render(&engine, &controls, out, DRONE_BLOCK_FRAMES);
                    drone_render(&twin, &twin_controls, twin_out, DRONE_BLOCK_FRAMES);
                    ok &= !memcmp(out, twin_out, sizeof out);
                }
                ok &= loudest(&patch_now) > 0u;
            }
            check("a FLOOR, a GROWL with its HOWL and the BOW, their VCA at 100 % with an envelope's amount up: as with none, to the bit", ok);
        }
    }

    {   /* a change of the panel or the screen changes no voice's sound (Kevin, 2026-12-08: "Never transform a voice when we are making an ux ui change"): the controls of VOICE_CASES voices
         * at random of each style are 5b26461's, every byte, in its form (their hash, tests/voice_patch_golden.h): the cables of step 2 (knob.h) changed nothing of a voice's controls with three
         * sources or fewer on each knob. 5b26461's were ddaca67's on these voices with all their amounts (a designed style's raw howl at its start, its loop its design's alone, Kevin's D16; a
         * POSITION with no band-pass not heard, 2026-12-10; REED as its design makes it, 2026-12-16; GLASS with no HOWL, 2026-12-21, then as its design makes it, the same day: its row of before
         * is a GLASS with no design's) */
        uint32_t st, n, same_undesigned = 0, same_designed = 0, undesigned = 0, designed = 0, band_pass = 0, no_pass_moved = 0, no_howl = 0, glass_no_howl = 0;
        for (st = 0; st < STYLE_NSTYLE; st++)
            for (n = 0; n < VOICE_CASES; n++) {
                play_voice_t voice;
                mixer_channel_t channel;
                uint32_t duck;
                int muted, same, by_hand;
                drone_voice_controls_t patch;
                voice_case(st, n, &voice, &channel, &duck, &muted);
                by_hand = drone_band_pass(voice.knob[PLAY_HP] & 127u, voice.knob[PLAY_LP] & 127u);
                memset(&patch, 0, sizeof patch);
                play_voice_patch(&voice, &channel, duck, muted, &patch);
                band_pass += (uint32_t)by_hand;
                no_pass_moved += !by_hand && patch.band_shift == 0 && voice.knob[PLAY_POS] != PLAY_KNOB_MIDDLE;
                no_howl += st == STYLE_REED && patch.howl[DRONE_HOWL_MIX] == 0 && voice.howl[DRONE_HOWL_MIX] != 0;
                glass_no_howl += st == STYLE_GLASS && patch.howl[DRONE_HOWL_MIX] == 0 && voice.howl[DRONE_HOWL_MIX] != 0;
                same = voice_case_heard_by(style_design, mixer_apply_old, &voice, &channel, duck, muted) == voice_patch_golden[st][n];
                if (style_design(st))
                    designed++, same_designed += (uint32_t)same;
                else
                    undesigned++, same_undesigned += (uint32_t)same;
                if (st == STYLE_GLASS)          /* and a GLASS with no design (glass_undesigned), as GLASS's row was before Kevin designed it */
                    undesigned++, same_undesigned += (uint32_t)(voice_case_heard_by(glass_undesigned, mixer_apply_old, &voice, &channel, duck, muted) == voice_patch_golden_glass_undesigned[n]);
            }
        printf("style_test: %u voices of the undesigned styles as 5b26461, of %u; %u of the designed ones, of %u\n", same_undesigned, undesigned, same_designed, designed);
        printf("style_test: %u voices with a band-pass by hand; %u with none whose POSITION was off its middle, now not heard\n", band_pass, no_pass_moved);
        check("the voices at random have band-passes and voices with a POSITION that does nothing: the proof sees both", band_pass > 0 && no_pass_moved > 0);
        check("and REEDs whose MIX was up, with no howl", no_howl > 250u);
        check("and GLASSes whose MIX was up, with no howl (2026-12-21)", glass_no_howl > 250u);
        check("every voice of a style with no design (the BOW too, and a GLASS with no design) is heard as in 5b26461, byte for byte", undesigned == 8u * VOICE_CASES && same_undesigned == undesigned);
        check("a designed voice (FLOOR, REED, GLASS) is heard as its row has it, byte for byte (GLASS: Kevin's design of 2026-12-21)", designed == 3u * VOICE_CASES && same_designed == designed);
    }
    check("the voices at random have rows of more than three amounts, cut to their three largest: the proof sees them", voice_cases_cut > 1000u);
    {   /* step 2 (Kevin, 2026-12-17): RESET LFO and RANDOM LFO take the LFOs' cables, never the envelopes' (they are not the bank's), on every knob and on the VCA */
        play_voice_t voice = plain(STYLE_GLASS);
        uint32_t seed = 7u, n, kept = 1, room = 1, drawn = 0;
        set_env_amount(voice.banked_mod[PLAY_BANKED_TONE], 3, 40);
        set_amount(voice.banked_mod[PLAY_BANKED_TONE], 1, 20);
        set_env_amount(voice.vca_mod, 5, -30);
        set_amount(voice.vca_mod, 2, 10);
        play_reset_lfo(&voice);
        check("RESET LFO: the LFOs' cables go, the envelopes' stay", env_amount_of(voice.banked_mod[PLAY_BANKED_TONE], 3) == 40 && !amount_of(voice.banked_mod[PLAY_BANKED_TONE], 1)
              && env_amount_of(voice.vca_mod, 5) == -30 && !amount_of(voice.vca_mod, 2));
        set_env_amount(voice.banked_mod[PLAY_BANKED_TONE], 4, -10);      /* two envelopes on TONE: one cable left for the LFOs RANDOM LFO draws */
        for (n = 0; n < 200u; n++) {
            play_random_lfo(&voice, &seed);
            kept &= env_amount_of(voice.banked_mod[PLAY_BANKED_TONE], 3) == 40 && env_amount_of(voice.banked_mod[PLAY_BANKED_TONE], 4) == -10;
            room &= (uint32_t)(knob_mod_on(&voice.banked_mod[PLAY_BANKED_TONE][0]) + knob_mod_on(&voice.banked_mod[PLAY_BANKED_TONE][1]) + knob_mod_on(&voice.banked_mod[PLAY_BANKED_TONE][2]))
                    == bits_in(knob_sources(voice.banked_mod[PLAY_BANKED_TONE]));       /* no source twice */
            drawn += (knob_sources(voice.banked_mod[PLAY_BANKED_TONE]) & lfo_sources) != 0u;
        }
        check("RANDOM LFO: the envelopes' cables stay; its LFOs take the cable left, a draw onto a full knob is refused", kept && room && drawn > 50u);
    }

    reed_walk_tests();
    glass_pin_tests();
    glass_cable_tests();
    glass_cable_patch_tests();
    glass_cable_sound_tests();
    voice_patch_of_tests();
    glass_designed_tests();
    glass_designed_hidden_tests();
    glass_designed_fb_pin_tests();
    gain_cable_tests();
    converted_level_tests();
    printf(failed ? "style_test: FAILED\n" : "style_test: ok\n");
    return failed;
}

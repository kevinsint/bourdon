/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The saved values: what the SAVE button writes into the flash and a start reads back, so that the instrument
 * starts as it was saved. All the values the player sets are in it: each voice's style, frequency, knobs, disruptor
 * amounts and bank amounts, the mixer, the end of the chain, the disruptors, the bank's LFOs with their cables, and
 * the tempo, and which voices are muted (and a BOW's RING and BRIGHT, with their LFO amounts: layout 5; its BOUNCE: layout 6; its STRUCTURE: layout 7; its SYMPA and CHORD: layout 8; the global key, and TUNE in the place of CHORD: layout 9;
 * its loop, FEEDBACK, COMB, COMB FREQ, CUTOFF and RESONANCE: layout 10; the four SOURCE knobs of RUNGLER, METAL and FORMULA: layout 11; the kick, its eight knobs, its TRIG,
 * their amounts, its channel of the mixer and its mute: layout 12). Not in it: the open page, the MASTER
 * knob (it has its own place).
 * The flash has two slots, the two sectors of the board's autosave area (bsp/docs/FLASH.md). A save goes into the
 * slot that does not hold the newest record, so a save that the power cuts leaves the one before it whole. A record
 * is taken only when its check is right: erased flash, a write cut short or a record of another layout are left, and
 * the instrument starts with its own values. A record of before is taken too: of V0.38 (layout 1, its voices with no
 * band), of layout 2 (no DJ filter; a synced LFO's RATIO was one of twelve), of layout 3 (no mutes), of layout 4 (no RING
 * and BRIGHT), of layout 5 (no BOUNCE), of layout 6 (no STRUCTURE), of layout 7 (no SYMPA, no CHORD), of layout 8 (no key; its CHORD is dropped), of layout 9 (no loop) and
 * of layout 10 (no SOURCE knobs) and of layout 11 (no kick: it is at its start, not muted).
 * store_values_take gives its values, with each voice's band open, the DJ filter in its middle, each LFO's
 * ratio the one it was, all the voices muted, each voice's RING and BRIGHT at their start with no LFO on them, and its BOUNCE, its STRUCTURE, its loop and its four
 * SOURCE knobs at their start with no LFO on them, and the key at C major, mode 1. SYMPA and TUNE have no knob since layout 10: a record of before has them at their start (SYMPA 0: the sympathetic
 * strings off) with no LFO on them, whatever it saved.
 * A BOW's PRESS (its TONE) of layout 5 is taken as it is, with no change: layout 5 was never released, and PRESS's meaning (the air below its middle) came after it.
 * store_values_at_start then makes the values a start takes: see it.
 * A record stays below byte 0xF00 of its sector: the update loader looks for its own records above that. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "style.h"
#include "mixer.h"

#define STORE_SLOTS 2u
#define STORE_SLOT_AT(slot) (0xE5000u + (slot) * 0x1000u)      /* the flash offset of a slot */
#define STORE_SLOT_ROOM 0xF00u
#define STORE_MAGIC 0x4E445242u         /* "BRDN" */
#define STORE_LAYOUT 12u                /* a change to store_values_t, or to what one of its values means: the next
                                         * number, and a record of the old layout is left, or taken by store_values_take */
typedef struct {
    play_voice_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];        /* these: as drone_controls_t has them */
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];                /* the DJ filter's knobs (drone_dj_knob_spec). Layout 2 ended before it */
    uint8_t muted;                             /* bit n: voice n is muted. Layout 3 ended before it */
    uint8_t root, scale, mode;                 /* the global key (drone_key_t). Layout 8 ended before it */
    /* the kick: as drone_controls_t's `kick` has them (its knobs, its TRIG, its amounts), and its channel. Layout 11 ended before it; its mute is bit
     * MIXER_KICK of `muted` */
    uint8_t kick[DRONE_KICK_NKNOB];
    uint8_t kick_trig;
    int8_t kick_amount[DRONE_KICK_NKNOB][DRONE_BANK_LFOS];
    mixer_channel_t kick_mixer;
} store_values_t;
_Static_assert(DRONE_VOICES <= 8 && MIXER_KICK < 8, "the mutes are a byte");
#define STORE_VALUES_V11 offsetof(store_values_t, kick)    /* layout 11's values: all of these before the kick */

/* layout 10: a play voice had 20 knobs and 22 amounts (no SOURCE knobs); all after the voices is as now */
typedef struct {
    uint8_t link_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_RESONANCE + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_RESONANCE + 1][DRONE_BANK_LFOS];
} store_play_v10_t;
typedef struct {
    store_play_v10_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
    uint8_t root, scale, mode;
} store_values_v10_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v10_t values;
} store_record_v10_t;
_Static_assert(offsetof(store_values_v10_t, mode) - offsetof(store_values_v10_t, mixer) == offsetof(store_values_t, mode) - offsetof(store_values_t, mixer),
               "all after the voices, up to the kick, is as layout 10 has it");

/* layouts 8 and 9: a play voice had 15 knobs and 17 amounts (no loop); layout 9's values are all after the voices as now */
typedef struct {
    uint8_t link_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_SYMPA + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_SYMPA + 1][DRONE_BANK_LFOS];
} store_play_v9_t;
typedef struct {
    store_play_v9_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
    uint8_t root, scale, mode;
} store_values_v9_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v9_t values;
} store_record_v9_t;
_Static_assert(offsetof(store_values_v9_t, mode) - offsetof(store_values_v9_t, mixer) == offsetof(store_values_t, mode) - offsetof(store_values_t, mixer)
               && offsetof(store_values_v9_t, root) - offsetof(store_values_v9_t, mixer) == offsetof(store_values_t, root) - offsetof(store_values_t, mixer),
               "all after the voices, up to the kick, is as layout 9 has it");
#define STORE_VALUES_V8 offsetof(store_values_v9_t, root)   /* layout 8's values: all of layout 9's before the key */

/* layout 8: all as layout 9, but for the key (a voice's TUNE was its CHORD: 0 .. 7) */
typedef struct {
    store_play_v9_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
} store_values_v8_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v8_t values;
} store_record_v8_t;
_Static_assert(offsetof(store_values_v8_t, muted) + 1u == STORE_VALUES_V8 && offsetof(store_values_v8_t, mixer) == offsetof(store_values_v9_t, mixer),
               "all before the key is as layout 8 has it");

/* layouts 2, 3 and 4: a play voice had 9 knobs and 11 amounts (no RING, no BRIGHT); all after the voices is as the layout has it */
typedef struct {
    uint8_t link_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_HIGH + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_HIGH + 1][DRONE_BANK_LFOS];
} store_play_v4_t;
typedef struct {                               /* layouts 2 to 4's values: store_values_t with those voices */
    store_play_v4_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];                /* layout 2 ended before it */
    uint8_t muted;                             /* layout 3 ended before it */
} store_values_v4_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v4_t values;
} store_record_v4_t;
_Static_assert(sizeof(store_values_v4_t) - offsetof(store_values_v4_t, mixer) == sizeof(store_values_v8_t) - offsetof(store_values_v8_t, mixer)
               && offsetof(store_values_v4_t, dj) - offsetof(store_values_v4_t, mixer) == offsetof(store_values_v8_t, dj) - offsetof(store_values_v8_t, mixer)
               && offsetof(store_values_v4_t, muted) - offsetof(store_values_v4_t, mixer) == offsetof(store_values_v8_t, muted) - offsetof(store_values_v8_t, mixer),
               "all after the voices is as layout 4 has it");
/* layout 5: a play voice had 11 knobs and 13 amounts (no BOUNCE); all after the voices is as layout 4 has it */
typedef struct {
    uint8_t link_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_BRIGHT + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_BRIGHT + 1][DRONE_BANK_LFOS];
} store_play_v5_t;
typedef struct {
    store_play_v5_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
} store_values_v5_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v5_t values;
} store_record_v5_t;
_Static_assert(sizeof(store_values_v5_t) - offsetof(store_values_v5_t, mixer) == sizeof(store_values_v8_t) - offsetof(store_values_v8_t, mixer),
               "all after the voices is as layout 5 has it");
/* layout 6: a play voice had 12 knobs and 14 amounts (no STRUCTURE); all after the voices is as layout 5 has it */
typedef struct {
    uint8_t link_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_BOUNCE + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_BOUNCE + 1][DRONE_BANK_LFOS];
} store_play_v6_t;
typedef struct {
    store_play_v6_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
} store_values_v6_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v6_t values;
} store_record_v6_t;
_Static_assert(sizeof(store_values_v6_t) - offsetof(store_values_v6_t, mixer) == sizeof(store_values_v8_t) - offsetof(store_values_v8_t, mixer),
               "all after the voices is as layout 6 has it");
/* layout 7: a play voice had 13 knobs and 15 amounts (no SYMPA, no CHORD); all after the voices is as layout 6 has it */
typedef struct {
    uint8_t link_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_STRUCTURE + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_STRUCTURE + 1][DRONE_BANK_LFOS];
} store_play_v7_t;
typedef struct {
    store_play_v7_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
    uint8_t dj[DRONE_DJ_NKNOB];
    uint8_t muted;
} store_values_v7_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v7_t values;
} store_record_v7_t;
_Static_assert(sizeof(store_values_v7_t) - offsetof(store_values_v7_t, mixer) == sizeof(store_values_v8_t) - offsetof(store_values_v8_t, mixer),
               "all after the voices is as layout 7 has it");
#define STORE_VALUES_V2 offsetof(store_values_v4_t, dj)     /* layout 2's values: all of these before the DJ filter */
#define STORE_VALUES_V3 offsetof(store_values_v4_t, muted)  /* layout 3's: all of these before the mutes */
#define STORE_VALUES_V4 sizeof(store_values_v4_t)           /* layout 4's: all */

typedef struct {
    uint32_t magic, check;              /* the check is of all that follows it */
    uint32_t layout, count;             /* the count: one more at each save, so the highest is the newest */
    store_values_t values;
} store_record_t;
_Static_assert(sizeof(store_record_t) <= STORE_SLOT_ROOM, "a record fits in a slot");

/* layout 1, V0.38's: a play voice had 6 knobs and 8 amounts (no band); all after the voices is as now */
typedef struct {
    uint8_t link_kind;
    int8_t style_push;
    uint16_t freq;
    uint8_t knob[PLAY_OWN + 1];
    uint8_t dis[DRONE_DISRUPTORS];
    uint8_t dis_to[DRONE_DISRUPTORS];
    int8_t bank_amount[PLAY_BANKED_OWN + 1][DRONE_BANK_LFOS];
} store_play_v1_t;
typedef struct {
    store_play_v1_t play[DRONE_VOICES];
    mixer_channel_t mixer[DRONE_VOICES];
    uint8_t reverb[DRONE_REVERB_NPARAM];
    uint8_t delay[DRONE_DELAY_NPARAM];
    uint8_t comp[DRONE_COMP_NPARAM];
    uint8_t dis[DRONE_DISRUPTORS][DRONE_DIS_NPARAM];
    uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM];
    int8_t bank_amount[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][DRONE_BANK_LFOS];
    int8_t tempo_amount[DRONE_BANK_LFOS];
    uint16_t tempo;
} store_values_v1_t;
typedef struct {
    uint32_t magic, check, layout, count;
    store_values_v1_t values;
} store_record_v1_t;
_Static_assert(sizeof(store_values_v1_t) - offsetof(store_values_v1_t, mixer) == STORE_VALUES_V2 - offsetof(store_values_v4_t, mixer),
               "all after the voices, up to the DJ filter, is as layout 1 has it");
/* layout 2's record: the header and its values, 3068 bytes */
#define STORE_RECORD_V2 ((offsetof(store_record_t, values) + STORE_VALUES_V2 + 3u) & ~3u)
/* layout 3's record, and layout 4's: the header and their values */
#define STORE_RECORD_V3 ((offsetof(store_record_t, values) + STORE_VALUES_V3 + 3u) & ~3u)
#define STORE_RECORD_V4 ((offsetof(store_record_t, values) + STORE_VALUES_V4 + 3u) & ~3u)
/* layout 11's record: the header and its values, 3656 bytes */
#define STORE_RECORD_V11 ((offsetof(store_record_t, values) + STORE_VALUES_V11 + 3u) & ~3u)

/* CRC-32 (0xEDB88320) of a record of `size` bytes: of its layout, its count and its values */
static uint32_t store_crc(const void *record, uint32_t size)
{
    const uint8_t *byte = (const uint8_t *)record + 2u * sizeof(uint32_t), *end = (const uint8_t *)record + size;
    uint32_t crc = 0xFFFFFFFFu, bit;
    for (; byte < end; byte++)
        for (crc ^= *byte, bit = 0; bit < 8u; bit++)
            crc = crc >> 1 ^ (crc & 1u ? 0xEDB88320u : 0u);
    return ~crc;
}
static uint32_t store_size(uint32_t layout)     /* a record's bytes in a layout; 0: a layout not known */
{
    return layout == STORE_LAYOUT ? sizeof(store_record_t) : layout == 11u ? STORE_RECORD_V11 : layout == 10u ? sizeof(store_record_v10_t) : layout == 9u ? sizeof(store_record_v9_t) : layout == 8u ? sizeof(store_record_v8_t) : layout == 7u ? sizeof(store_record_v7_t) : layout == 6u ? sizeof(store_record_v6_t) : layout == 5u ? sizeof(store_record_v5_t) : layout == 4u ? STORE_RECORD_V4 : layout == 3u ? STORE_RECORD_V3 : layout == 2u ? STORE_RECORD_V2 : layout == 1u ? sizeof(store_record_v1_t) : 0u;
}
static uint32_t store_check(const store_record_t *record)
{
    return store_crc(record, sizeof *record);
}

/* make the record, with its values in it, the save number `count` */
static void store_seal(store_record_t *record, uint32_t count)
{
    record->magic = STORE_MAGIC;
    record->layout = STORE_LAYOUT;
    record->count = count;
    record->check = store_check(record);
}

static int store_valid(const store_record_t *record)    /* of this layout, or of layout 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 or 11 */
{
    uint32_t size = store_size(record->layout);
    return record->magic == STORE_MAGIC && size && record->check == store_crc(record, size);
}

static void store_bytes(void *to, const void *from, uint32_t count)
{
    uint8_t *t = to;
    const uint8_t *f = from;
    while (count--)
        *t++ = *f++;
}
/* what layouts 1 and 2 did not have, after their values are in: the DJ filter's knobs at their start, and each bank
 * LFO's RATIO, then one of twelve, at the same ratio's place in the list now; and all of them the mutes */
static void store_values_from_before(store_values_t *values)
{
    uint32_t n;
    for (n = 0; n < DRONE_DJ_NKNOB; n++)
        values->dj[n] = drone_dj_knob_spec[n].start;
    for (n = 0; n < DRONE_BANK_LFOS; n++)
        values->bank[n][DRONE_BANK_RATIO] = drone_bank_ratio_of_12[values->bank[n][DRONE_BANK_RATIO] < 12u ? values->bank[n][DRONE_BANK_RATIO] : 11u];
    values->muted = MIXER_ALL_MUTED;
}
/* a voice of an older layout, from its fields (`knobs` and `amounts` of them: layout 1 had 6 and 8, layouts 2 to 4 have 9 and 11, layout 5 has 11 and 13, layout 6 has 12 and 14, layout 7 has 13 and 15,
 * layouts 8 and 9 have 15 and 17, layout 10 has 20 and 22): the knobs it did not have at their start (the band open, RING, BRIGHT, BOUNCE, STRUCTURE, SYMPA, TUNE, the loop and the
 * SOURCE knobs at their start), and no LFO on what it did not have */
static void store_play_take(play_voice_t *play, uint8_t link_kind, int8_t style_push, uint16_t freq, const uint8_t *knob, uint32_t knobs,
                            const uint8_t *dis, const uint8_t *dis_to, const int8_t (*amount)[DRONE_BANK_LFOS], uint32_t amounts)
{
    uint32_t k, l;
    play->link_kind = link_kind;
    play->style_push = style_push;
    play->freq = freq;
    for (k = 0; k < PLAY_NKNOB; k++)
        play->knob[k] = k < knobs ? knob[k] : (uint8_t)play_knob_spec[k].start;
    store_bytes(play->dis, dis, sizeof play->dis);
    store_bytes(play->dis_to, dis_to, sizeof play->dis_to);
    for (k = 0; k < PLAY_NBANKED; k++)
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            play->bank_amount[k][l] = k < amounts ? amount[k][l] : 0;
}
/* the values of a valid record of an older layout into `values`: of layout 1, each voice as it was, its band open (its knobs at their start) with no LFO on it; of layouts
 * 1 to 4, RING and BRIGHT at their start with no LFO on them; of layouts 1 to 5, BOUNCE at its start with no LFO on it; of layouts 1 to 6, STRUCTURE at its start with no
 * LFO on it; of layouts 1 to 7, SYMPA and TUNE at their start with no LFO on them; of layouts 1 to 8, the global key at C major, mode 1; of layouts 1 to 9, the loop at its
 * start with no LFO on it; of layouts 1 to 10, the four SOURCE knobs at their start with no LFO on them */
static void store_values_take_old(const store_record_t *record, store_values_t *values)
{
    const uint8_t *from = (const uint8_t *)&record->values;
    uint32_t v, size;
    if (record->layout == 11u) {                /* all but the kick */
        store_bytes(values, from, STORE_VALUES_V11);
        return;
    }
    values->root = 0;                           /* layouts 1 to 8 had no key */
    values->scale = DRONE_SCALE_MAJOR;
    values->mode = 1;
    if (record->layout == 10u) {
        for (v = 0; v < DRONE_VOICES; v++) {
            store_play_v10_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.link_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_bytes(values->mixer, from + offsetof(store_values_v10_t, mixer), offsetof(store_values_v10_t, mode) + 1u - offsetof(store_values_v10_t, mixer));
        return;
    }
    if (record->layout == 9u || record->layout == 8u) {
        for (v = 0; v < DRONE_VOICES; v++) {
            store_play_v9_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.link_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        size = record->layout == 9u ? offsetof(store_values_v9_t, mode) + 1u : STORE_VALUES_V8;
        store_bytes(values->mixer, from + offsetof(store_values_v9_t, mixer), size - offsetof(store_values_v9_t, mixer));
        return;
    }
    if (record->layout == 1u) {
        for (v = 0; v < DRONE_VOICES; v++) {
            store_play_v1_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.link_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_bytes(values->mixer, from + offsetof(store_values_v1_t, mixer), STORE_VALUES_V2 - offsetof(store_values_v4_t, mixer));
        store_values_from_before(values);
        return;
    }
    if (record->layout == 7u) {
        for (v = 0; v < DRONE_VOICES; v++) {
            store_play_v7_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.link_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_bytes(values->mixer, from + offsetof(store_values_v7_t, mixer), sizeof(store_values_v7_t) - offsetof(store_values_v7_t, mixer));
        return;
    }
    if (record->layout == 6u) {
        for (v = 0; v < DRONE_VOICES; v++) {
            store_play_v6_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.link_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_bytes(values->mixer, from + offsetof(store_values_v6_t, mixer), sizeof(store_values_v6_t) - offsetof(store_values_v6_t, mixer));
        return;
    }
    if (record->layout == 5u) {
        for (v = 0; v < DRONE_VOICES; v++) {
            store_play_v5_t old;
            store_bytes(&old, from + v * sizeof old, sizeof old);
            store_play_take(&values->play[v], old.link_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                            old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
        }
        store_bytes(values->mixer, from + offsetof(store_values_v5_t, mixer), sizeof(store_values_v5_t) - offsetof(store_values_v5_t, mixer));
        return;
    }
    for (v = 0; v < DRONE_VOICES; v++) {
        store_play_v4_t old;
        store_bytes(&old, from + v * sizeof old, sizeof old);
        store_play_take(&values->play[v], old.link_kind, old.style_push, old.freq, old.knob, sizeof old.knob, old.dis, old.dis_to,
                        old.bank_amount, sizeof old.bank_amount / sizeof old.bank_amount[0]);
    }
    size = record->layout == 4u ? STORE_VALUES_V4 : record->layout == 3u ? STORE_VALUES_V3 : STORE_VALUES_V2;
    store_bytes(values->mixer, from + offsetof(store_values_v4_t, mixer), size - offsetof(store_values_v4_t, mixer));
    if (record->layout == 3u)
        values->muted = MIXER_ALL_MUTED;
    else if (record->layout == 2u)
        store_values_from_before(values);
}
/* the kick of a record of before layout 12, which had none: at its start (each knob's, TRIG OFF, no LFO on it), its channel as a voice's at the start, not muted */
static void store_kick_at_start(store_values_t *values)
{
    uint32_t k, l;
    for (k = 0; k < DRONE_KICK_NKNOB; k++) {
        values->kick[k] = drone_kick_spec[k].start;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            values->kick_amount[k][l] = 0;
    }
    values->kick_trig = DRONE_KICK_TRIG_OFF;
    values->kick_mixer = mixer_channel_new();
    values->muted &= ~MIXER_KICK_MUTED;
}
/* the values of a valid record into `values` (not in the record): of this layout as they are; of an older one, store_values_take_old, the kick at its start, and SYMPA
 * and TUNE at their start with no LFO on them (no knob holds them since layout 10: a SYMPA saved up would ring strings nobody can reach; layout 8's TUNE was its CHORD) */
static void store_values_take(const store_record_t *record, store_values_t *values)
{
    uint32_t v, l;
    if (record->layout == STORE_LAYOUT) {
        store_bytes(values, &record->values, sizeof *values);
        return;
    }
    store_values_take_old(record, values);
    store_kick_at_start(values);
    for (v = 0; v < DRONE_VOICES; v++) {
        values->play[v].knob[PLAY_SYMPA] = (uint8_t)play_knob_spec[PLAY_SYMPA].start;
        values->play[v].knob[PLAY_TUNE] = (uint8_t)play_knob_spec[PLAY_TUNE].start;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            values->play[v].bank_amount[PLAY_BANKED_SYMPA][l] = values->play[v].bank_amount[PLAY_BANKED_TUNE][l] = 0;
    }
}

/* what a start takes of the values, after store_values_take: the DJ filter's FILTER in its middle (the filter off; the
 * resonances stay as saved), and not every voice muted (mixer_muted_at_start) */
static void store_values_at_start(store_values_t *values)
{
    values->dj[DRONE_DJ_KNOB_FILTER] = DRONE_DJ_MIDDLE;
    values->muted = (uint8_t)mixer_muted_at_start(values->muted);
}

/* the slot of the record saved last, or -1: no slot has a saved record */
static int32_t store_newest(const store_record_t record[STORE_SLOTS])
{
    int32_t newest = -1;
    uint32_t slot;
    for (slot = 0; slot < STORE_SLOTS; slot++)
        if (store_valid(&record[slot]) && (newest < 0 || record[slot].count > record[newest].count))
            newest = (int32_t)slot;
    return newest;
}

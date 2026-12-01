/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The saved values: a record that is whole is taken, a record that is not (erased flash, a changed byte, another
 * layout) is left, and of two the one saved last is the one loaded. */
#include <stdio.h>
#include <string.h>
#include "store.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

static store_record_t slots[STORE_SLOTS];

int main(void)
{
    store_record_t *record = &slots[0];
    check("a record fits in a slot, below the bytes the update loader reads", sizeof(store_record_t) <= STORE_SLOT_ROOM);
    check("the two slots are the two sectors of the board's autosave area", STORE_SLOT_AT(0) == 0xE5000u && STORE_SLOT_AT(1) == 0xE6000u);

    check("a record that is all zero is not a saved one", !store_valid(record));
    memset(slots, 0xFF, sizeof slots);
    check("erased flash is not a saved record", !store_valid(record) && store_newest(slots) < 0);

    memset(slots, 0, sizeof slots);
    record->values.tempo = 120;
    record->values.play[1].freq = 6000;
    record->values.play[2].bank_amount[PLAY_BANKED_TONE][11] = -100;
    store_seal(record, 7);
    check("a sealed record is a saved one, with its count", store_valid(record) && record->count == 7);
    check("its values are as they were", record->values.tempo == 120 && record->values.play[1].freq == 6000
          && record->values.play[2].bank_amount[PLAY_BANKED_TONE][11] == -100);
    check("with one saved record, it is the newest", store_newest(slots) == 0);

    record->values.tempo = 121;
    check("a value changed after the seal: not a saved record", !store_valid(record));
    record->values.tempo = 120;
    record->count = 8;
    check("a count changed after the seal: not a saved record", !store_valid(record));
    store_seal(record, 7);
    record->layout++;
    check("a record of another layout is left", !store_valid(record));
    store_seal(record, 7);
    ((uint8_t *)record)[sizeof *record - 1] ^= 1u;
    check("a write cut short (the last byte wrong): not a saved record", !store_valid(record) && store_newest(slots) < 0);

    store_seal(&slots[0], 7);
    slots[1].values.tempo = 90;
    store_seal(&slots[1], 8);
    check("of two saved records, the one with the higher count", store_newest(slots) == 1);
    store_seal(&slots[0], 9);
    check("and the other way round", store_newest(slots) == 0);
    slots[0].check ^= 1u;
    check("the newest one broken: the one before it", store_newest(slots) == 1);

    /* ---- a record of V0.38 (layout 1): its play voices had no band. It is taken, with the band open ---- */
    {
        static store_record_v1_t old;
        static store_values_t taken;
        uint32_t v, l, band_open = 1, amounts_none = 1;
        check("V0.38's play voice: 112 bytes; its record: the one it saved", sizeof(store_play_v1_t) == 112u
              && sizeof(store_values_v1_t) - offsetof(store_values_v1_t, mixer) == STORE_VALUES_V2 - offsetof(store_values_v4_t, mixer));
        memset(&old, 0, sizeof old);
        old.values.play[1].freq = 5000;
        old.values.play[1].link_kind = DRONE_LINK_FM;
        old.values.play[1].knob[PLAY_TONE] = 99;
        old.values.play[1].knob[PLAY_OWN] = 12;
        old.values.play[2].dis[2] = 70;
        old.values.play[2].bank_amount[PLAY_BANKED_OWN][11] = -33;
        old.values.mixer[2].value[0] = 77;
        old.values.tempo = 133;
        old.values.tempo_amount[4] = 25;
        old.values.bank[3][DRONE_BANK_RATIO] = 7;       /* V0.38's x2 */
        old.values.bank[4][DRONE_BANK_RATIO] = 0;       /* 32 beats */
        old.magic = STORE_MAGIC;
        old.layout = 1;
        old.count = 12;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);    /* as the flash gives it: the record, and after it what the sector has */
        check("a record of V0.38 is a saved one", store_valid(&slots[1]) && store_newest(slots) == 1 && slots[1].count == 12);
        store_values_take(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            band_open &= taken.play[v].knob[PLAY_LOW] == 0 && taken.play[v].knob[PLAY_POS] == PLAY_KNOB_MIDDLE
                      && taken.play[v].knob[PLAY_HIGH] == 127;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                amounts_none &= !taken.play[v].bank_amount[PLAY_BANKED_LOW][l] && !taken.play[v].bank_amount[PLAY_BANKED_POS][l]
                             && !taken.play[v].bank_amount[PLAY_BANKED_HIGH][l];
        }
        check("its values are taken as they were", taken.play[1].freq == 5000 && taken.play[1].link_kind == DRONE_LINK_FM
              && taken.play[1].knob[PLAY_TONE] == 99 && taken.play[1].knob[PLAY_OWN] == 12 && taken.play[2].dis[2] == 70
              && taken.play[2].bank_amount[PLAY_BANKED_OWN][11] == -33 && taken.mixer[2].value[0] == 77 && taken.tempo == 133
              && taken.tempo_amount[4] == 25);
        check("and the band each voice did not have is open, with no LFO on it", band_open && amounts_none);
        check("and RING and BRIGHT, which a BOW has since layout 5: at their start, 78 and 79, with no LFO on them", taken.play[1].knob[PLAY_RING] == 78
              && taken.play[1].knob[PLAY_BRIGHT] == 79 && !taken.play[2].bank_amount[PLAY_BANKED_RING][11] && !taken.play[1].bank_amount[PLAY_BANKED_BRIGHT][0]
              && taken.play[1].knob[PLAY_BOUNCE] == 51 && !taken.play[2].bank_amount[PLAY_BANKED_BOUNCE][11]
              && taken.play[1].knob[PLAY_STRUCTURE] == 64 && !taken.play[2].bank_amount[PLAY_BANKED_STRUCTURE][11]
              && taken.play[1].knob[PLAY_SYMPA] == 0 && taken.play[1].knob[PLAY_TUNE] == 64 && !taken.play[2].bank_amount[PLAY_BANKED_SYMPA][11]
              && !taken.play[2].bank_amount[PLAY_BANKED_TUNE][0]);
        check("and a BOW's loop, which it has since layout 10: FEEDBACK 0 (off), COMB 0, COMB FREQ 51, CUTOFF 127, RESONANCE 0, with no LFO on them",
              taken.play[1].knob[PLAY_FEEDBACK] == 0 && taken.play[1].knob[PLAY_COMB] == 0 && taken.play[1].knob[PLAY_COMB_FREQ] == 51
              && taken.play[1].knob[PLAY_CUTOFF] == 127 && taken.play[1].knob[PLAY_RESONANCE] == 0 && !taken.play[2].bank_amount[PLAY_BANKED_FEEDBACK][11]
              && !taken.play[2].bank_amount[PLAY_BANKED_RESONANCE][0]);
        check("the DJ filter it did not have: in its middle, no resonance", taken.dj[DRONE_DJ_KNOB_FILTER] == DRONE_DJ_MIDDLE
              && !taken.dj[DRONE_DJ_KNOB_LOW_RES] && !taken.dj[DRONE_DJ_KNOB_HIGH_RES]);
        check("its LFOs' ratios, one of twelve then: each the same ratio in the list now (x2, 32 beats, 1 beat)",
              drone_bank_times[taken.bank[3][DRONE_BANK_RATIO]] == 2 && drone_bank_beats[taken.bank[3][DRONE_BANK_RATIO]] == 1
              && drone_bank_beats[taken.bank[4][DRONE_BANK_RATIO]] == 32 && drone_bank_times[taken.bank[4][DRONE_BANK_RATIO]] == 1
              && taken.bank[4][DRONE_BANK_RATIO] == 0);
        old.values.tempo = 134;
        memcpy(&slots[1], &old, sizeof old);
        check("a record of V0.38 changed after its seal: left", !store_valid(&slots[1]));
        store_seal(&slots[0], 3);
        slots[0].values.play[0].knob[PLAY_HIGH] = 40;
        store_seal(&slots[0], 3);
        store_values_take(&slots[0], &taken);
        slots[0].values.bank[5][DRONE_BANK_RATIO] = 11;
        slots[0].values.dj[DRONE_DJ_KNOB_FILTER] = 20;
        store_seal(&slots[0], 3);
        store_values_take(&slots[0], &taken);
        check("a record of this layout is taken as it is", taken.play[0].knob[PLAY_HIGH] == 40 && slots[0].layout == STORE_LAYOUT && STORE_LAYOUT == 12u
              && taken.bank[5][DRONE_BANK_RATIO] == 11 && taken.dj[DRONE_DJ_KNOB_FILTER] == 20);
    }

    /* ---- a record of layout 2 (the band, no DJ filter, twelve ratios): 3068 bytes, as that firmware saved it ---- */
    {
        static store_values_t taken;
        static store_record_v4_t old;           /* the layout's own shape: its play voices have 9 knobs and 11 amounts */
        static const uint8_t twelve[12][2] = { { 1, 32 }, { 1, 16 }, { 1, 8 }, { 1, 4 }, { 1, 3 }, { 1, 2 }, { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 8, 1 }, { 16, 1 } };
        uint32_t l, same_ratio = 1;
        memset(&old, 0, sizeof old);
        old.values.play[2].knob[PLAY_HIGH] = 55;
        old.values.play[0].bank_amount[PLAY_BANKED_LOW][3] = 44;
        old.values.comp[DRONE_COMP_RATIO] = 99;
        old.values.tempo = 141;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            old.values.bank[l][DRONE_BANK_RATIO] = (uint8_t)l;
        old.magic = STORE_MAGIC;
        old.layout = 2;
        old.count = 30;
        old.check = store_crc(&old, STORE_RECORD_V2);
        memset(slots, 0xFF, sizeof slots);      /* erased flash after the record's end */
        memcpy(&slots[0], &old, STORE_RECORD_V2);
        check("a record of layout 2 is 3068 bytes, and is a saved one", STORE_RECORD_V2 == 3068u && sizeof(store_record_t) > STORE_RECORD_V2
              && store_valid(&slots[0]) && store_newest(slots) == 0);
        store_values_take(&slots[0], &taken);
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            same_ratio &= drone_bank_times[taken.bank[l][DRONE_BANK_RATIO]] == twelve[l][0] && drone_bank_beats[taken.bank[l][DRONE_BANK_RATIO]] == twelve[l][1];
        check("its values are taken as they were, the band too", taken.play[2].knob[PLAY_HIGH] == 55 && taken.play[0].bank_amount[PLAY_BANKED_LOW][3] == 44
              && taken.comp[DRONE_COMP_RATIO] == 99 && taken.tempo == 141);
        check("each of its twelve ratios is the same ratio now; the DJ filter in its middle", same_ratio && taken.dj[DRONE_DJ_KNOB_FILTER] == DRONE_DJ_MIDDLE
              && !taken.dj[DRONE_DJ_KNOB_LOW_RES] && !taken.dj[DRONE_DJ_KNOB_HIGH_RES]);
        check("RING and BRIGHT at their start", taken.play[2].knob[PLAY_RING] == 78 && taken.play[2].knob[PLAY_BRIGHT] == 79);
        old.values.tempo = 142;
        memcpy(&slots[0], &old, STORE_RECORD_V2);
        check("changed after its seal: left", !store_valid(&slots[0]));
    }

    /* ---- a record of layout 3 (the DJ filter, no mutes): the size it was, all the voices muted ---- */
    {
        static store_values_t taken;
        static store_record_v4_t old;
        memset(&old, 0, sizeof old);
        old.values.tempo = 150;
        old.values.dj[DRONE_DJ_KNOB_FILTER] = 20;
        old.values.dj[DRONE_DJ_KNOB_LOW_RES] = 33;
        old.values.play[1].knob[PLAY_TONE] = 17;
        old.magic = STORE_MAGIC;
        old.layout = 3;
        old.count = 40;
        old.check = store_crc(&old, STORE_RECORD_V3);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[0], &old, STORE_RECORD_V3);
        check("a record of layout 3 ends before the mutes, and is a saved one", STORE_VALUES_V3 == offsetof(store_values_v4_t, dj) + DRONE_DJ_NKNOB
              && STORE_RECORD_V3 <= sizeof(store_record_t) && STORE_RECORD_V3 > STORE_RECORD_V2 && store_valid(&slots[0]) && store_newest(slots) == 0);
        store_values_take(&slots[0], &taken);
        check("its values are taken as they were, the DJ filter too", taken.tempo == 150 && taken.dj[DRONE_DJ_KNOB_FILTER] == 20
              && taken.dj[DRONE_DJ_KNOB_LOW_RES] == 33 && taken.play[1].knob[PLAY_TONE] == 17);
        check("the mutes it did not have: all the voices; RING and BRIGHT at their start", taken.muted == (1u << DRONE_VOICES) - 1u
              && taken.play[0].knob[PLAY_RING] == 78 && taken.play[0].knob[PLAY_BRIGHT] == 79);
        old.values.tempo = 151;
        memcpy(&slots[0], &old, STORE_RECORD_V3);
        check("changed after its seal: left", !store_valid(&slots[0]));
    }

    /* ---- a record of layout 4 (the mutes; V0.38 and after, no RING and BRIGHT): RING 78 and BRIGHT 79, no amounts on them, all else as saved ---- */
    {
        static store_values_t taken;
        static store_record_v4_t old;
        uint32_t v, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[0].freq = 5376;
        old.values.play[1].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[1].knob[PLAY_TONE] = 33;
        old.values.play[1].knob[PLAY_HIGH] = 101;
        old.values.play[2].link_kind = DRONE_LINK_THROUGH;
        old.values.play[2].dis_to[1] = DRONE_TO_PITCH;
        old.values.play[2].bank_amount[PLAY_BANKED_TONE][4] = 45;
        old.values.play[2].bank_amount[PLAY_BANKED_HIGH][11] = -77;
        old.values.mixer[1].value[0] = 66;
        old.values.tempo = 99;
        old.values.dj[DRONE_DJ_KNOB_FILTER] = 30;
        old.values.muted = 0x04;
        old.values.bank_amount[3][1][2] = -9;
        old.magic = STORE_MAGIC;
        old.layout = 4;
        old.count = 50;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        check("a record of layout 4 is a saved one: the size it was", store_valid(&slots[1]) && store_newest(slots) == 1 && sizeof old == STORE_RECORD_V4
              && STORE_RECORD_V4 >= STORE_RECORD_V3 && sizeof(store_record_t) > STORE_RECORD_V4);
        memset(&taken, 0x55, sizeof taken);
        store_values_take(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_RING] == 78 && taken.play[v].knob[PLAY_BRIGHT] == 79 && taken.play[v].knob[PLAY_BOUNCE] == 51;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_RING][l] && !taken.play[v].bank_amount[PLAY_BANKED_BRIGHT][l] && !taken.play[v].bank_amount[PLAY_BANKED_BOUNCE][l];
        }
        check("a layout 4 record: RING 78 and BRIGHT 79 for each voice, with no LFO on them", start_ok && none_ok);
        check("and all the rest as it was saved: the voices, the mixer, the tempo, the DJ filter, the mutes, the bank's cables",
              taken.play[0].freq == 5376 && taken.play[1].knob[PLAY_STYLE] == STYLE_BOW && taken.play[1].knob[PLAY_TONE] == 33
              && taken.play[1].knob[PLAY_HIGH] == 101 && taken.play[2].link_kind == DRONE_LINK_THROUGH && taken.play[2].dis_to[1] == DRONE_TO_PITCH
              && taken.play[2].bank_amount[PLAY_BANKED_TONE][4] == 45 && taken.play[2].bank_amount[PLAY_BANKED_HIGH][11] == -77
              && taken.mixer[1].value[0] == 66 && taken.tempo == 99 && taken.dj[DRONE_DJ_KNOB_FILTER] == 30 && taken.muted == 0x04
              && taken.bank_amount[3][1][2] == -9);
        old.values.tempo = 100;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 5 (RING and BRIGHT; no BOUNCE): BOUNCE 51 and no amount on it, a saved PRESS as it is, all else as saved ---- */
    {
        static store_values_t taken;
        static store_record_v5_t old;
        uint32_t v, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[1].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[1].knob[PLAY_TONE] = 20;               /* PRESS: the air since layout 6, as saved: layout 5 was never released */
        old.values.play[1].knob[PLAY_RING] = 12;
        old.values.play[1].knob[PLAY_BRIGHT] = 120;
        old.values.play[2].link_kind = DRONE_LINK_THROUGH;
        old.values.play[2].bank_amount[PLAY_BANKED_RING][5] = -60;
        old.values.play[2].bank_amount[PLAY_BANKED_BRIGHT][11] = 100;
        old.values.mixer[1].value[0] = 66;
        old.values.tempo = 99;
        old.values.muted = 0x03;
        old.values.bank_amount[3][1][2] = -9;
        old.magic = STORE_MAGIC;
        old.layout = 5;
        old.count = 60;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        check("a record of layout 5 is a saved one: 3148 bytes, as that firmware's store_record_t was (measured on 102bde2)", store_valid(&slots[1]) && store_newest(slots) == 1
              && sizeof old == 3148u && sizeof old < sizeof(store_record_t));
        memset(&taken, 0x55, sizeof taken);
        store_values_take(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_BOUNCE] == 51 && taken.play[v].knob[PLAY_STRUCTURE] == 64 && taken.play[v].knob[PLAY_SYMPA] == 0 && taken.play[v].knob[PLAY_TUNE] == 64;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_BOUNCE][l] && !taken.play[v].bank_amount[PLAY_BANKED_STRUCTURE][l]
                           && !taken.play[v].bank_amount[PLAY_BANKED_SYMPA][l] && !taken.play[v].bank_amount[PLAY_BANKED_TUNE][l];
        }
        check("a layout 5 record: BOUNCE 51 (40 %) and STRUCTURE 64 for each voice, with no LFO on them", start_ok && none_ok);
        check("and all the rest as it was saved, a PRESS (TONE) of 20 as it is: RING, BRIGHT, their amounts, the mixer, the tempo, the mutes, the bank's cables",
              taken.play[1].knob[PLAY_STYLE] == STYLE_BOW && taken.play[1].knob[PLAY_TONE] == 20 && taken.play[1].knob[PLAY_RING] == 12
              && taken.play[1].knob[PLAY_BRIGHT] == 120 && taken.play[2].link_kind == DRONE_LINK_THROUGH
              && taken.play[2].bank_amount[PLAY_BANKED_RING][5] == -60 && taken.play[2].bank_amount[PLAY_BANKED_BRIGHT][11] == 100
              && taken.mixer[1].value[0] == 66 && taken.tempo == 99 && taken.muted == 0x03 && taken.bank_amount[3][1][2] == -9);
        old.values.tempo = 100;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 6 (BOUNCE; no STRUCTURE): STRUCTURE 64 and no amount on it, all else as saved ---- */
    {
        static store_values_t taken;
        static store_record_v6_t old;
        uint32_t v, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[1].knob[PLAY_RING] = 12;
        old.values.play[1].knob[PLAY_BRIGHT] = 120;
        old.values.play[1].knob[PLAY_BOUNCE] = 99;
        old.values.play[2].bank_amount[PLAY_BANKED_RING][5] = -60;
        old.values.play[2].bank_amount[PLAY_BANKED_BRIGHT][11] = 100;
        old.values.play[2].bank_amount[PLAY_BANKED_BOUNCE][3] = -45;
        old.values.muted = 0x03;
        old.values.tempo = 77;
        old.magic = STORE_MAGIC;
        old.layout = 6;
        old.count = 9;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        check("a record of layout 6 is a saved one: 3184 bytes, as that firmware's store_record_t was (measured on 39e328c)", store_valid(&slots[1]) && store_newest(slots) == 1
              && sizeof old == 3184u && sizeof old < sizeof(store_record_t));
        memset(&taken, 0x55, sizeof taken);
        store_values_take(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_STRUCTURE] == 64 && taken.play[v].knob[PLAY_SYMPA] == 0 && taken.play[v].knob[PLAY_TUNE] == 64;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_STRUCTURE][l] && !taken.play[v].bank_amount[PLAY_BANKED_SYMPA][l] && !taken.play[v].bank_amount[PLAY_BANKED_TUNE][l];
        }
        check("a layout 6 record: STRUCTURE 64 (in tune), SYMPA 0 and TUNE 64 for each voice, with no LFO on them", start_ok && none_ok);
        check("and all the rest as it was saved: BOUNCE, RING, BRIGHT, their amounts, the mutes, the tempo",
              taken.play[1].knob[PLAY_RING] == 12 && taken.play[1].knob[PLAY_BRIGHT] == 120 && taken.play[1].knob[PLAY_BOUNCE] == 99
              && taken.play[2].bank_amount[PLAY_BANKED_RING][5] == -60 && taken.play[2].bank_amount[PLAY_BANKED_BRIGHT][11] == 100
              && taken.play[2].bank_amount[PLAY_BANKED_BOUNCE][3] == -45 && taken.muted == 0x03 && taken.tempo == 77);
        old.values.tempo = 78;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 7 (STRUCTURE; no SYMPA, no TUNE): SYMPA 0 and TUNE 64, no amount on them, all else as saved ---- */
    {
        static store_values_t taken;
        static store_record_v7_t old;
        uint32_t v, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[1].knob[PLAY_RING] = 12;
        old.values.play[1].knob[PLAY_STRUCTURE] = 127;
        old.values.play[2].knob[PLAY_STRUCTURE] = 3;
        old.values.play[2].bank_amount[PLAY_BANKED_BOUNCE][3] = -45;
        old.values.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] = 38;
        old.values.muted = 0x03;
        old.values.tempo = 77;
        old.magic = STORE_MAGIC;
        old.layout = 7;
        old.count = 9;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        check("a record of layout 7 is a saved one: 3228 bytes, as that firmware's store_record_t was (measured on ca353ed)", store_valid(&slots[1]) && store_newest(slots) == 1
              && sizeof old == 3228u && sizeof old < sizeof(store_record_t));
        memset(&taken, 0x55, sizeof taken);
        store_values_take(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_SYMPA] == 0 && taken.play[v].knob[PLAY_TUNE] == 64;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_SYMPA][l] && !taken.play[v].bank_amount[PLAY_BANKED_TUNE][l];
        }
        check("a layout 7 record: SYMPA 0 and TUNE 64 for each voice, with no LFO on them", start_ok && none_ok);
        check("and the global key at C major, mode 1, though the memory held something else", taken.root == 0 && taken.scale == DRONE_SCALE_MAJOR && taken.mode == 1);
        check("and all the rest as it was saved: STRUCTURE, its amount, BOUNCE's, RING, the mutes, the tempo", taken.play[1].knob[PLAY_RING] == 12
              && taken.play[1].knob[PLAY_STRUCTURE] == 127 && taken.play[2].knob[PLAY_STRUCTURE] == 3 && taken.play[2].bank_amount[PLAY_BANKED_BOUNCE][3] == -45
              && taken.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] == 38 && taken.muted == 0x03 && taken.tempo == 77);
        old.values.tempo = 78;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 8 (SYMPA and CHORD; no key): TUNE 64 in the place of its CHORD (a chord of a list of eight is nothing on TUNE's 0 .. 127), no amount on it; SYMPA 0
     * (it has no knob since layout 10), no amount on it; the global key at C major, mode 1; all else as saved ---- */
    {
        static store_values_t taken;
        static store_record_v8_t old;
        uint32_t v, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[1].knob[PLAY_RING] = 12;
        old.values.play[1].knob[PLAY_BRIGHT] = 120;
        old.values.play[1].knob[PLAY_BOUNCE] = 99;
        old.values.play[1].knob[PLAY_STRUCTURE] = 127;
        old.values.play[1].knob[PLAY_SYMPA] = 101;
        old.values.play[2].knob[PLAY_TUNE] = 7;                 /* the CHORD it was */
        old.values.play[0].knob[PLAY_TUNE] = 3;
        old.values.play[0].bank_amount[PLAY_BANKED_TUNE][11] = -40;     /* and its amount onto the chord */
        old.values.play[2].bank_amount[PLAY_BANKED_SYMPA][4] = 38;
        old.values.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] = 38;
        old.values.muted = 0x03;
        old.values.tempo = 77;
        old.values.tempo_amount[5] = -20;
        old.magic = STORE_MAGIC;
        old.layout = 8;
        old.count = 9;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        check("a record of layout 8 is a saved one: 3304 bytes, as that firmware's store_record_t was (measured on e261ce0)", store_valid(&slots[1]) && store_newest(slots) == 1
              && sizeof old == 3304u && sizeof old < sizeof(store_record_t));
        memset(&taken, 0x55, sizeof taken);
        store_values_take(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_TUNE] == 64 && taken.play[v].knob[PLAY_SYMPA] == 0 && taken.play[v].knob[PLAY_FEEDBACK] == 0 && taken.play[v].knob[PLAY_CUTOFF] == 127;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_TUNE][l] && !taken.play[v].bank_amount[PLAY_BANKED_SYMPA][l];
        }
        check("a layout 8 record: TUNE 64 for each voice (its CHORD is dropped: never released) and SYMPA 0, with no LFO on them; its loop off", start_ok && none_ok);
        check("and the global key at C major, mode 1, though the memory held something else", taken.root == 0 && taken.scale == DRONE_SCALE_MAJOR && taken.mode == 1);
        check("and all the rest as it was saved: STRUCTURE, BOUNCE, RING, BRIGHT, the amounts, the mutes, the tempo and its amount",
              taken.play[1].knob[PLAY_STRUCTURE] == 127 && taken.play[1].knob[PLAY_RING] == 12 && taken.play[1].knob[PLAY_BRIGHT] == 120
              && taken.play[1].knob[PLAY_BOUNCE] == 99 && taken.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] == 38
              && taken.muted == 0x03 && taken.tempo == 77 && taken.tempo_amount[5] == -20);
        old.values.tempo = 78;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 9 (SYMPA, TUNE and the key; no loop): SYMPA 0 and TUNE 64 with no amount on them (no knob holds them since layout 10: the sympathetic strings
     * are off), the loop at its start (FEEDBACK 0: off) with no amount on it; all else as saved ---- */
    {
        static store_values_t taken;
        static store_record_v9_t old;
        uint32_t v, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[1].knob[PLAY_RING] = 12;
        old.values.play[1].knob[PLAY_BRIGHT] = 120;
        old.values.play[1].knob[PLAY_BOUNCE] = 99;
        old.values.play[1].knob[PLAY_STRUCTURE] = 127;
        old.values.play[2].knob[PLAY_STRUCTURE] = 3;
        old.values.play[1].knob[PLAY_SYMPA] = 101;
        old.values.play[2].knob[PLAY_TUNE] = 120;
        old.values.play[2].bank_amount[PLAY_BANKED_SYMPA][4] = 38;
        old.values.play[0].bank_amount[PLAY_BANKED_TUNE][11] = -40;
        old.values.play[2].bank_amount[PLAY_BANKED_RING][5] = -60;
        old.values.play[2].bank_amount[PLAY_BANKED_BRIGHT][11] = 100;
        old.values.play[2].bank_amount[PLAY_BANKED_BOUNCE][3] = -45;
        old.values.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] = 38;
        old.values.play[2].dis[1] = 70;
        old.values.mixer[2].value[0] = 77;
        old.values.muted = 0x03;
        old.values.tempo = 77;
        old.values.root = 9;
        old.values.scale = DRONE_SCALE_MELODIC;
        old.values.mode = 6;
        old.magic = STORE_MAGIC;
        old.layout = 9;
        old.count = 9;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        check("a record of layout 9 is a saved one: 3308 bytes, as that firmware's store_record_t was (measured on 426a506)", store_valid(&slots[1]) && store_newest(slots) == 1
              && sizeof old == 3308u && sizeof old < sizeof(store_record_t));
        memset(&taken, 0x55, sizeof taken);
        store_values_take(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_SYMPA] == 0 && taken.play[v].knob[PLAY_TUNE] == 64 && taken.play[v].knob[PLAY_FEEDBACK] == 0
                     && taken.play[v].knob[PLAY_COMB] == 0 && taken.play[v].knob[PLAY_COMB_FREQ] == 51 && taken.play[v].knob[PLAY_CUTOFF] == 127
                     && taken.play[v].knob[PLAY_RESONANCE] == 0;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_SYMPA][l] && !taken.play[v].bank_amount[PLAY_BANKED_TUNE][l]
                        && !taken.play[v].bank_amount[PLAY_BANKED_FEEDBACK][l] && !taken.play[v].bank_amount[PLAY_BANKED_COMB][l]
                        && !taken.play[v].bank_amount[PLAY_BANKED_COMB_FREQ][l] && !taken.play[v].bank_amount[PLAY_BANKED_CUTOFF][l]
                        && !taken.play[v].bank_amount[PLAY_BANKED_RESONANCE][l];
        }
        check("a layout 9 record: SYMPA 0 and TUNE 64 for each voice, with no LFO on them; the loop at its start (FEEDBACK 0, CUTOFF 127, COMB FREQ 51), with no LFO on it",
              start_ok && none_ok);
        check("and all the rest as it was saved: STRUCTURE, BOUNCE, RING, BRIGHT and their amounts, the disruptors, the mixer, the mutes, the tempo, the key",
              taken.play[1].knob[PLAY_RING] == 12 && taken.play[1].knob[PLAY_BRIGHT] == 120 && taken.play[1].knob[PLAY_BOUNCE] == 99
              && taken.play[1].knob[PLAY_STRUCTURE] == 127 && taken.play[2].knob[PLAY_STRUCTURE] == 3
              && taken.play[2].bank_amount[PLAY_BANKED_RING][5] == -60 && taken.play[2].bank_amount[PLAY_BANKED_BRIGHT][11] == 100
              && taken.play[2].bank_amount[PLAY_BANKED_BOUNCE][3] == -45 && taken.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] == 38
              && taken.play[2].dis[1] == 70 && taken.mixer[2].value[0] == 77 && taken.muted == 0x03 && taken.tempo == 77
              && taken.root == 9 && taken.scale == DRONE_SCALE_MELODIC && taken.mode == 6);
        old.values.tempo = 78;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 10 (a BOW's loop; no SOURCE knobs) keeps the loop and its amounts, with STRUCTURE, BOUNCE, RING and BRIGHT, and the global key; the four SOURCE
     * knobs of RUNGLER, METAL and FORMULA come at their start, with no LFO on them ---- */
    {
        static store_values_t taken;
        static store_record_v10_t old;
        uint32_t v, k, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[1].knob[PLAY_RING] = 12;
        old.values.play[1].knob[PLAY_BRIGHT] = 120;
        old.values.play[1].knob[PLAY_BOUNCE] = 99;
        old.values.play[1].knob[PLAY_STRUCTURE] = 127;
        old.values.play[1].knob[PLAY_FEEDBACK] = 96;
        old.values.play[1].knob[PLAY_COMB] = 101;
        old.values.play[2].knob[PLAY_COMB_FREQ] = 13;
        old.values.play[2].knob[PLAY_CUTOFF] = 60;
        old.values.play[0].knob[PLAY_RESONANCE] = 31;
        old.values.play[2].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[2].bank_amount[PLAY_BANKED_FEEDBACK][4] = 38;
        old.values.play[0].bank_amount[PLAY_BANKED_COMB][11] = -40;
        old.values.play[1].bank_amount[PLAY_BANKED_COMB_FREQ][0] = 7;
        old.values.play[1].bank_amount[PLAY_BANKED_CUTOFF][6] = -100;
        old.values.play[2].bank_amount[PLAY_BANKED_RESONANCE][11] = 100;
        old.values.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] = 38;
        old.values.play[0].dis[2] = 66;
        old.values.mixer[1].value[0] = 55;
        old.values.muted = 0x03;
        old.values.tempo = 141;
        old.values.root = 9;
        old.values.scale = DRONE_SCALE_MELODIC;
        old.values.mode = 6;
        old.magic = STORE_MAGIC;
        old.layout = 10;
        old.count = 10;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        check("a record of layout 10 is a saved one: 3500 bytes, as that firmware's store_record_t was (measured on fcc427e)", store_valid(&slots[0]) && store_newest(slots) == 0
              && sizeof old == 3500u && sizeof old < sizeof(store_record_t));
        memset(&taken, 0x55, sizeof taken);
        store_values_take(&slots[0], &taken);
        check("a layout 10 record keeps the loop's five knobs and the amounts onto them, with STRUCTURE, BOUNCE, RING, BRIGHT, their amounts and the mutes",
              taken.play[1].knob[PLAY_FEEDBACK] == 96 && taken.play[1].knob[PLAY_COMB] == 101 && taken.play[2].knob[PLAY_COMB_FREQ] == 13
              && taken.play[2].knob[PLAY_CUTOFF] == 60 && taken.play[0].knob[PLAY_RESONANCE] == 31 && taken.play[2].knob[PLAY_STYLE] == STYLE_BOW
              && taken.play[2].bank_amount[PLAY_BANKED_FEEDBACK][4] == 38 && taken.play[0].bank_amount[PLAY_BANKED_COMB][11] == -40
              && taken.play[1].bank_amount[PLAY_BANKED_COMB_FREQ][0] == 7 && taken.play[1].bank_amount[PLAY_BANKED_CUTOFF][6] == -100
              && taken.play[2].bank_amount[PLAY_BANKED_RESONANCE][11] == 100
              && taken.play[1].knob[PLAY_RING] == 12 && taken.play[1].knob[PLAY_BRIGHT] == 120 && taken.play[1].knob[PLAY_BOUNCE] == 99
              && taken.play[1].knob[PLAY_STRUCTURE] == 127 && taken.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] == 38 && taken.muted == 0x03);
        check("and all after the voices as saved: the disruptors, the mixer, the tempo, the key (ROOT A, MELODIC MINOR, mode 6)", taken.play[0].dis[2] == 66
              && taken.mixer[1].value[0] == 55 && taken.tempo == 141 && taken.root == 9 && taken.scale == DRONE_SCALE_MELODIC && taken.mode == 6);
        for (v = 0; v < DRONE_VOICES; v++)
            for (k = 0; k < DRONE_SOURCE_NCTL; k++) {
                start_ok &= taken.play[v].knob[PLAY_SOURCE1 + k] == play_knob_spec[PLAY_SOURCE1 + k].start;
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_SOURCE1 + k][l];
            }
        check("its voices' four SOURCE knobs, which it did not have: at their start, with no LFO on them", start_ok && none_ok);
        old.values.tempo = 78;
        memcpy(&slots[0], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[0]));
    }

    /* ---- a record of layout 11 (the four SOURCE knobs; no kick): the size it was, all of it as saved, the kick at its start ---- */
    {
        static store_values_t taken;
        uint32_t k, l;
        int start_ok = 1;
        memset(slots, 0, sizeof slots);
        slots[0].values.play[0].knob[PLAY_SOURCE1] = 3;
        slots[0].values.play[1].knob[PLAY_SOURCE2] = 127;
        slots[0].values.play[2].knob[PLAY_SOURCE3] = 70;
        slots[0].values.play[2].knob[PLAY_SOURCE4] = 11;
        slots[0].values.play[2].knob[PLAY_STYLE] = STYLE_FORMULA;
        slots[0].values.play[0].bank_amount[PLAY_BANKED_SOURCE1][11] = -100;
        slots[0].values.play[1].bank_amount[PLAY_BANKED_SOURCE4][0] = 100;
        slots[0].values.play[1].knob[PLAY_FEEDBACK] = 96;
        slots[0].values.play[2].bank_amount[PLAY_BANKED_RESONANCE][11] = 100;
        slots[0].values.muted = 0x03 | 1u << MIXER_KICK;        /* the kick's bit: none in layout 11, and none taken */
        slots[0].values.root = 9;
        slots[0].values.kick[DRONE_KICK_BODY] = 99;             /* what follows layout 11's values in the sector: not its */
        slots[0].values.kick_mixer.value[MIXER_LEVEL] = 1;
        slots[0].magic = STORE_MAGIC;
        slots[0].layout = 11;
        slots[0].count = 9;
        slots[0].check = store_crc(&slots[0], STORE_RECORD_V11);
        memset(&taken, 0, sizeof taken);
        store_values_take(&slots[0], &taken);
        for (k = 0; k < DRONE_KICK_NKNOB; k++) {
            start_ok &= taken.kick[k] == drone_kick_spec[k].start;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                start_ok &= !taken.kick_amount[k][l];
        }
        check("a record of layout 11 is a saved one: 3656 bytes, as that firmware's store_record_t was (measured on ec7a535)",
              STORE_RECORD_V11 == 3656u && store_size(11) == 3656u && store_valid(&slots[0]) && sizeof(store_record_t) > STORE_RECORD_V11);
        check("the kick it did not have: MODs 64, FILTER in its middle, DRIVE 0, no resonance, TRIG OFF, no LFO, its channel as a voice's at the start, not muted",
              start_ok && taken.kick[DRONE_KICK_FILTER] == DRONE_DJ_MIDDLE && taken.kick[DRONE_KICK_BODY] == 64 && taken.kick[DRONE_KICK_DRIVE] == 0
              && taken.kick_trig == DRONE_KICK_TRIG_OFF && taken.kick_mixer.value[MIXER_LEVEL] == mixer_spec[MIXER_LEVEL].start
              && taken.kick_mixer.value[MIXER_PAN] == MIXER_PAN_CENTRE && !taken.kick_mixer.post && !(taken.muted >> MIXER_KICK & 1u));
        check("a layout 11 record: the four SOURCE knobs, their amounts and the style, with the loop, its amounts, the mutes and the key",
              taken.play[0].knob[PLAY_SOURCE1] == 3 && taken.play[1].knob[PLAY_SOURCE2] == 127 && taken.play[2].knob[PLAY_SOURCE3] == 70
              && taken.play[2].knob[PLAY_SOURCE4] == 11 && taken.play[2].knob[PLAY_STYLE] == STYLE_FORMULA
              && taken.play[0].bank_amount[PLAY_BANKED_SOURCE1][11] == -100 && taken.play[1].bank_amount[PLAY_BANKED_SOURCE4][0] == 100
              && taken.play[1].knob[PLAY_FEEDBACK] == 96 && taken.play[2].bank_amount[PLAY_BANKED_RESONANCE][11] == 100 && taken.muted == 0x03 && taken.root == 9);
    }
    /* ---- a record of this layout (12) keeps the kick: its eight knobs, its TRIG, its amounts, its channel and its mute ---- */
    {
        static store_values_t taken;
        memset(slots, 0, sizeof slots);
        slots[0].values.kick[DRONE_KICK_CLICK] = 3;
        slots[0].values.kick[DRONE_KICK_FILTER] = 128;
        slots[0].values.kick[DRONE_KICK_DRIVE] = 127;
        slots[0].values.kick_trig = 12;
        slots[0].values.kick_amount[DRONE_KICK_RUMBLE][11] = -100;
        slots[0].values.kick_amount[DRONE_KICK_HPQ][0] = 55;
        slots[0].values.kick_mixer.value[MIXER_PAN] = 10;
        slots[0].values.kick_mixer.value[MIXER_SEND_REVERB] = 120;
        slots[0].values.kick_mixer.post = 1;
        slots[0].values.muted = 0x01 | 1u << MIXER_KICK;
        slots[0].values.play[2].knob[PLAY_SOURCE4] = 11;
        store_seal(&slots[0], 4);
        memset(&taken, 0, sizeof taken);
        store_values_take(&slots[0], &taken);
        check("a layout 12 record round-trips the kick's knobs, TRIG, amounts, channel and mute, with the voices",
              store_valid(&slots[0]) && slots[0].layout == 12u && sizeof(store_record_t) <= STORE_SLOT_ROOM
              && taken.kick[DRONE_KICK_CLICK] == 3 && taken.kick[DRONE_KICK_FILTER] == 128 && taken.kick[DRONE_KICK_DRIVE] == 127 && taken.kick_trig == 12
              && taken.kick_amount[DRONE_KICK_RUMBLE][11] == -100 && taken.kick_amount[DRONE_KICK_HPQ][0] == 55 && taken.kick_mixer.value[MIXER_PAN] == 10
              && taken.kick_mixer.value[MIXER_SEND_REVERB] == 120 && taken.kick_mixer.post == 1 && taken.muted == (0x01 | 1u << MIXER_KICK)
              && taken.play[2].knob[PLAY_SOURCE4] == 11);
    }
    {   /* layouts 1 and 2 did not have the mutes either */
        static store_record_v1_t old;
        static store_values_t taken;
        memset(&old, 0, sizeof old);
        old.magic = STORE_MAGIC;
        old.layout = 1;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        memset(&taken, 0, sizeof taken);
        store_values_take(&slots[0], &taken);
        check("layout 1: all the voices muted", taken.muted == (1u << DRONE_VOICES) - 1u);
        memset(slots, 0, sizeof slots);
        slots[0].magic = STORE_MAGIC;
        slots[0].layout = 2;
        slots[0].check = store_crc(&slots[0], STORE_RECORD_V2);
        memset(&taken, 0, sizeof taken);
        store_values_take(&slots[0], &taken);
        check("layout 2: all the voices muted", taken.muted == (1u << DRONE_VOICES) - 1u);
    }
    {   /* a record of this layout keeps the mutes */
        static store_values_t taken;
        memset(slots, 0, sizeof slots);
        slots[0].values.muted = 0x05;
        store_seal(&slots[0], 1);
        store_values_take(&slots[0], &taken);
        check("the mutes saved are taken", store_valid(&slots[0]) && taken.muted == 0x05);
    }

    /* ---- what a start does after the values are taken ---- */
    {
        store_values_t at;
        memset(&at, 0, sizeof at);
        at.dj[DRONE_DJ_KNOB_FILTER] = 20;
        at.dj[DRONE_DJ_KNOB_LOW_RES] = 33;
        at.dj[DRONE_DJ_KNOB_HIGH_RES] = 99;
        at.muted = 0x02;
        store_values_at_start(&at);
        check("the DJ filter's FILTER starts in its middle, the filter off; the resonances as saved", at.dj[DRONE_DJ_KNOB_FILTER] == DRONE_DJ_MIDDLE
              && DRONE_DJ_MIDDLE == 64 && at.dj[DRONE_DJ_KNOB_LOW_RES] == 33 && at.dj[DRONE_DJ_KNOB_HIGH_RES] == 99);
        check("the mutes saved stay when a voice is heard", at.muted == 0x02);
        at.muted = (1u << DRONE_VOICES) - 1u;
        store_values_at_start(&at);
        check("all the voices muted: voice 1 is heard, the others stay muted", at.muted == ((1u << DRONE_VOICES) - 1u & ~1u));
        at.muted = 0xFF;
        store_values_at_start(&at);
        check("the bits above the voices are no voice: 0xFF is all the voices muted and the kick muted, the others dropped", at.muted == (0x06 | 1u << MIXER_KICK));
        at.muted = 0xF8 | 0x06;
        store_values_at_start(&at);
        check("voice 1 heard and the bits above it set: the kick's stays, the others are dropped", at.muted == (0x06 | 1u << MIXER_KICK));
        at.muted = 1u << MIXER_KICK;
        store_values_at_start(&at);
        check("the kick muted and every voice heard: as saved", at.muted == 1u << MIXER_KICK && MIXER_KICK == 5u);
    }

    printf(failed ? "store_test: FAILED\n" : "store_test: ok\n");
    return failed;
}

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
              && sizeof(store_values_v1_t) - offsetof(store_values_v1_t, mixer) == STORE_VALUES_V2 - offsetof(store_values_t, mixer));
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
        check("a record of this layout is taken as it is", taken.play[0].knob[PLAY_HIGH] == 40 && slots[0].layout == STORE_LAYOUT && STORE_LAYOUT == 4u
              && taken.bank[5][DRONE_BANK_RATIO] == 11 && taken.dj[DRONE_DJ_KNOB_FILTER] == 20);
    }

    /* ---- a record of layout 2 (the band, no DJ filter, twelve ratios): 3068 bytes, as that firmware saved it ---- */
    {
        static store_values_t taken;
        static const uint8_t twelve[12][2] = { { 1, 32 }, { 1, 16 }, { 1, 8 }, { 1, 4 }, { 1, 3 }, { 1, 2 }, { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 8, 1 }, { 16, 1 } };
        uint32_t l, same_ratio = 1;
        memset(slots, 0xFF, sizeof slots);      /* erased flash after the record's end */
        memset(&slots[0], 0, STORE_RECORD_V2);
        slots[0].values.play[2].knob[PLAY_HIGH] = 55;
        slots[0].values.play[0].bank_amount[PLAY_BANKED_LOW][3] = 44;
        slots[0].values.comp[DRONE_COMP_RATIO] = 99;
        slots[0].values.tempo = 141;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            slots[0].values.bank[l][DRONE_BANK_RATIO] = (uint8_t)l;
        slots[0].magic = STORE_MAGIC;
        slots[0].layout = 2;
        slots[0].count = 30;
        slots[0].check = store_crc(&slots[0], STORE_RECORD_V2);
        check("a record of layout 2 is 3068 bytes, and is a saved one", STORE_RECORD_V2 == 3068u && sizeof(store_record_t) > STORE_RECORD_V2
              && store_valid(&slots[0]) && store_newest(slots) == 0);
        store_values_take(&slots[0], &taken);
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            same_ratio &= drone_bank_times[taken.bank[l][DRONE_BANK_RATIO]] == twelve[l][0] && drone_bank_beats[taken.bank[l][DRONE_BANK_RATIO]] == twelve[l][1];
        check("its values are taken as they were, the band too", taken.play[2].knob[PLAY_HIGH] == 55 && taken.play[0].bank_amount[PLAY_BANKED_LOW][3] == 44
              && taken.comp[DRONE_COMP_RATIO] == 99 && taken.tempo == 141);
        check("each of its twelve ratios is the same ratio now; the DJ filter in its middle", same_ratio && taken.dj[DRONE_DJ_KNOB_FILTER] == DRONE_DJ_MIDDLE
              && !taken.dj[DRONE_DJ_KNOB_LOW_RES] && !taken.dj[DRONE_DJ_KNOB_HIGH_RES]);
        slots[0].values.tempo = 142;
        check("changed after its seal: left", !store_valid(&slots[0]));
    }

    /* ---- a record of layout 3 (the DJ filter, no mutes): the size it was, all the voices muted ---- */
    {
        static store_values_t taken;
        memset(slots, 0xFF, sizeof slots);
        memset(&slots[0], 0, STORE_RECORD_V3);
        slots[0].values.tempo = 150;
        slots[0].values.dj[DRONE_DJ_KNOB_FILTER] = 20;
        slots[0].values.dj[DRONE_DJ_KNOB_LOW_RES] = 33;
        slots[0].magic = STORE_MAGIC;
        slots[0].layout = 3;
        slots[0].count = 40;
        slots[0].check = store_crc(&slots[0], STORE_RECORD_V3);
        check("a record of layout 3 ends before the mutes, and is a saved one", STORE_VALUES_V3 == offsetof(store_values_t, dj) + DRONE_DJ_NKNOB
              && STORE_RECORD_V3 <= sizeof(store_record_t) && STORE_RECORD_V3 > STORE_RECORD_V2 && store_valid(&slots[0]) && store_newest(slots) == 0);
        store_values_take(&slots[0], &taken);
        check("its values are taken as they were, the DJ filter too", taken.tempo == 150 && taken.dj[DRONE_DJ_KNOB_FILTER] == 20
              && taken.dj[DRONE_DJ_KNOB_LOW_RES] == 33);
        check("the mutes it did not have: all the voices", taken.muted == (1u << DRONE_VOICES) - 1u);
        slots[0].values.tempo = 151;
        check("changed after its seal: left", !store_valid(&slots[0]));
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
        check("the bits above the voices are no voice: 0xFF is all the voices muted, and they are dropped", at.muted == 0x06);
        at.muted = 0xF8 | 0x06;
        store_values_at_start(&at);
        check("voice 1 heard and the bits above it set: they are dropped", at.muted == 0x06);
    }

    printf(failed ? "store_test: FAILED\n" : "store_test: ok\n");
    return failed;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The saved values: a record that is whole is taken, a record that is not (erased flash, a changed byte, another
 * layout) is left, and of two the one saved last is the one loaded. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "store.h"
#include "kickseq_reference.h"            /* the sequencers' law before layout 30 (frozen): the frozen places and starts, and his patterns' hits old against new */

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}


/* ---- step 2 of Kevin's plan (2026-12-17): the values of layout 28 have each knob's three cables (knob.h) where layout 27 had its row of twelve amounts. These tests are written in layout 27's
 * form (store_values_v27_t): a record of this layout is made from them (to28, the store's own store_values_from_27), and what a take gives is put back in that form (to27): each knob's cables
 * as its row. A row of more than three amounts comes back as its three largest (capped) ---- */
static void rows_of(const knob_mod_t *mod, uint32_t knobs, int8_t *row, int env)       /* `knobs` knobs' cables as their rows of twelve (`env`: the envelopes' row) */
{
    uint32_t k, n, first = env ? KNOB_FROM_ENV : KNOB_FROM_LFO;
    memset(row, 0, knobs * DRONE_BANK_LFOS);
    for (k = 0; k < knobs; k++)
        for (n = 0; n < KNOB_MODS; n++)
            if (knob_mod_on(&mod[k * KNOB_MODS + n]) && mod[k * KNOB_MODS + n].from >= first && mod[k * KNOB_MODS + n].from < first + DRONE_BANK_LFOS)
                row[k * DRONE_BANK_LFOS + mod[k * KNOB_MODS + n].from - first] = mod[k * KNOB_MODS + n].amount;
}
static void to28(const store_values_v27_t *was, store_values_t *now)
{
    static store_room_t room;
    room.before = *was;
    store_values_from_27(&room);
    *now = room.values;
}
static void plays_to27(const store_values_t *now, store_values_v27_t *was)
{
    uint32_t v, m;
    for (v = 0; v < DRONE_VOICES; v++) {
        memcpy(&was->play[v], &now->play[v], offsetof(store_play_t, banked_mod));
        rows_of(&now->play[v].banked_mod[0][0], PLAY_NBANKED, &was->play[v].bank_amount[0][0], 0);
        rows_of(now->vca_mod[v], 1u, was->vca_bank[v], 0);
        rows_of(now->vca_mod[v], 1u, was->vca_env[v], 1);
    }
    for (m = 0; m < DRONE_STRING_VOICE * STYLE_NSTYLE; m++) {
        const style_memory_t *memory = &now->style_memory[m / STYLE_NSTYLE][m % STYLE_NSTYLE];
        store_memory_v27_t *kept = &was->style_memory[m / STYLE_NSTYLE][m % STYLE_NSTYLE];
        memcpy(kept->knob, memory->knob, sizeof kept->knob);
        kept->gain = memory->gain;
        rows_of(&memory->banked_mod[0][0], PLAY_NBANKED, &kept->bank_amount[0][0], 0);
    }
}
#define TO27(field) memcpy(&was->field, &now->field, sizeof was->field)
static void to27(const store_values_t *now, store_values_v27_t *was)
{
    memset(was, 0, sizeof *was);
    plays_to27(now, was);
    TO27(mixer), TO27(reverb), TO27(delay), TO27(comp), TO27(dis), TO27(bank), TO27(tempo), TO27(dj), TO27(muted), TO27(root), TO27(scale), TO27(mode), TO27(kick);
    TO27(kick_hit_lfo), TO27(kick_mixer), TO27(duck_amount), TO27(duck), TO27(kick_seq), TO27(howl), TO27(howl_fine), TO27(loop_macro_gone), TO27(vca_less);
    TO27(design_place), TO27(design_mod);
    memcpy(was->env, now->env_v28, sizeof was->env);        /* layout 28's envelopes' places (layout 29's own are after all of these: the tests of layout 29 read them) */
    rows_of(&now->bank_mod[0][0][0], DRONE_BANK_LFOS * STORE_BANK_CABLED_V28, &was->bank_amount[0][0][0], 0);
    rows_of(now->tempo_mod, 1u, was->tempo_amount, 0);
    rows_of(&now->kick_mod[0][0], STORE_KICK_KNOBS, &was->kick_amount[0][0], 0);
    rows_of(&now->kick_seq_mod[0][0], KICKSEQ_NKNOB, &was->kick_seq_amount[0][0], 0);
    rows_of(&now->env_mod_v28[0][0][0], DRONE_ENVS * STORE_ENV_CABLED_V28, &was->env_amount[0][0][0], 0);
}
static store_values_v27_t capped(const store_values_v27_t *was)     /* the values as layout 28 keeps them: each row's three largest */
{
    static store_values_t now;
    store_values_v27_t back;
    to28(was, &now);
    to27(&now, &back);
    return back;
}
/* the values of an older record (layout 15 to 29) as a take makes them, in layout 27's form: the kick's sequencer in layout 30's law (store_values_from_29), and the mixer's levels and sends, and
 * each GAIN a style keeps, on the SQUARE curve of layout 33 (store_mixer_from_32; T-032 part 1: layout_33_curve_tests and panel_test prove its law) */
static void as_v33_27(store_values_v27_t *values)
{
    static store_values_t now;
    to28(values, &now);
    store_values_from_29(&now);
    store_mixer_from_32(&now);
    to27(&now, values);
}
static void as_curve_27(store_values_v27_t *values)     /* the mixer's places alone, of a record of layout 13 or 14 (it has no sequencer of layout 15's law) */
{
    static store_values_t now;
    to28(values, &now);
    store_mixer_from_32(&now);
    to27(&now, values);
}
static void take28(const store_record_t *record, store_values_t *values)       /* store_values_take, in this layout's form */
{
    static store_room_t room;
    store_values_take(record, &room);
    *values = room.values;
}
static void take27(const store_record_t *record, store_values_v27_t *values)       /* store_values_take, in layout 27's form */
{
    static store_room_t room;
    memcpy(&room.before, values, sizeof room.before);     /* what the room held before: a take of an older layout leaves some of it as it was, as it does in the instrument */
    store_values_take(record, &room);
    to27(&room.values, values);
}
static int seal28(store_record_t *record, const store_values_v27_t *values, uint32_t count)
{
    static store_values_t now;
    to28(values, &now);
    return store_seal(record, &now, count);
}
static void at_start27(store_values_v27_t *values)
{
    static store_values_t now;
    to28(values, &now);
    store_values_at_start(&now);
    to27(&now, values);
}
static void voice_save27(store_values_v27_t *values, uint32_t v, const play_voice_t *play)
{
    static store_values_t now;
    to28(values, &now);
    store_voice_save(&now, v, play);
    to27(&now, values);
}
static void voice_load27(const store_values_v27_t *values, uint32_t v, play_voice_t *play)
{
    static store_values_t now;
    to28(values, &now);
    store_voice_load(&now, v, play);
}
static void voices_swap27(store_values_v27_t *values, uint32_t a, uint32_t b)
{
    static store_values_t now;
    to28(values, &now);
    store_voices_swap(&now, a, b);
    to27(&now, values);
}
static void kick_load27(const store_values_v27_t *values, uint8_t *knob, int8_t *amount)       /* the kick's cables as the instrument has them, as rows */
{
    static store_values_t now;
    knob_mod_t mod[DRONE_KICK_NKNOB][KNOB_MODS];
    to28(values, &now);
    store_kick_load(&now, knob, mod);
    rows_of(&mod[0][0], STORE_KICK_KNOBS, amount, 0);      /* a row of twelve for each of the eight places: TAIL (the ninth knob) has none in layout 27's form */
}
static void kick_save27(store_values_v27_t *values, const uint8_t *knob, const int8_t *amount)
{
    static store_values_t now;
    knob_mod_t mod[DRONE_KICK_NKNOB][KNOB_MODS];
    uint32_t k;
    memset(mod, 0, sizeof mod);
    for (k = 0; k < STORE_KICK_KNOBS; k++)
        knob_mods_of_amounts(mod[k], amount + k * DRONE_BANK_LFOS, 0);
    to28(values, &now);
    store_kick_save(&now, knob, mod);
    to27(&now, values);
}
static void kick_at_start27(store_values_v27_t *values)
{
    static store_values_t now;
    to28(values, &now);
    store_kick_at_start(&now);
    to27(&now, values);
}
static int row_none(const int8_t *row)          /* a row of twelve amounts, all 0 */
{
    static const int8_t zero[DRONE_BANK_LFOS];
    return !memcmp(row, zero, sizeof zero);
}
static void play_start27(store_play_v27_t *saved, uint32_t v)
{
    store_play_t now;
    store_play_start(&now, v);
    memcpy(saved, &now, offsetof(store_play_t, banked_mod));
    rows_of(&now.banked_mod[0][0], PLAY_NBANKED, &saved->bank_amount[0][0], 0);
}

#define OLD_FM 2u                       /* what the link's kind byte held in a record of layout 15 or before: FOLLOW 0, THROUGH 1 (STORE_V15_THROUGH), FM 2 */

static store_record_t slots[STORE_SLOTS];
static store_values_v27_t values_in, values_out;
static store_values_t now_in, now_out;          /* the same in this layout's own form, for the tests of its record itself */
#define NEW_MUTED (1u << 3 | 1u << 4)           /* OP4 and OP5: a record of three voices (layout 12 and before) has them muted */

/* the packed size of `size` bytes by the rule, counted here apart from store_pack: a byte that is not zero is one byte; a run of zeros is two for each 255 of it */
static uint32_t packed_size(const uint8_t *byte, uint32_t size)
{
    uint32_t i = 0, count = 0, run;
    while (i < size) {
        if (byte[i]) {
            count++;
            i++;
            continue;
        }
        for (run = 0; i < size && !byte[i]; i++)
            run++;
        count += 2u * ((run + 254u) / 255u);
    }
    return count;
}
/* a record of `layout`, 15 to 20 (or one not known), as that firmware wrote it: its values were all of these before the styles' memories (STORE_VALUES_V20), packed, then zeros.
 * 0: they do not pack into the room */
static int seal_old(store_record_t *record, const store_values_v27_t *values, uint32_t count, uint32_t layout)
{
    memset(record, 0, sizeof *record);
    if (!store_pack(values, STORE_VALUES_V20, record->values, sizeof record->values))
        return 0;
    record->magic = STORE_MAGIC;
    record->layout = layout;
    record->count = count;
    record->check = store_crc(record, sizeof *record);
    return 1;
}
/* each style's memory of OP1 to OP4 filled as a player who used every style would leave it: `knobs` knobs of its own (TONE, GRIT, SPEED, HP, LP, POS, then the SOURCE knobs) off their
 * start, its GAIN off its start, and `amounts` LFO amounts onto its knobs */
static void memories_used(store_values_v27_t *values, uint32_t knobs, uint32_t amounts)
{
    static const uint8_t knob_of[] = { PLAY_TONE, PLAY_GRIT, PLAY_SPEED, PLAY_HP, PLAY_LP, PLAY_POS, PLAY_SOURCE1, PLAY_SOURCE2, PLAY_SOURCE3, PLAY_SOURCE4 };
    static const uint8_t banked_of[] = { PLAY_BANKED_TONE, PLAY_BANKED_GRIT, PLAY_BANKED_SPEED, PLAY_BANKED_HP, PLAY_BANKED_LP, PLAY_BANKED_POS, PLAY_BANKED_GAIN };
    uint32_t v, s, n;
    for (v = 0; v < DRONE_STRING_VOICE; v++)
        for (s = 0; s < STYLE_NSTYLE; s++) {
            store_memory_v27_t *memory = &values->style_memory[v][s];
            if (s == STYLE_BOW)
                continue;
            for (n = 0; n < knobs && n < sizeof knob_of; n++)
                memory->knob[knob_of[n]] = (uint8_t)(1u + (v + s + n) % 120u);
            memory->gain = (uint8_t)(3u + v + s);
            for (n = 0; n < amounts; n++)
                memory->bank_amount[banked_of[n % sizeof banked_of]][(n * 5u + s) % DRONE_BANK_LFOS] = (int8_t)(10 + (int)n);
        }
}
/* OP4 and OP5 of values taken from a record of three voices: each as a voice at a start (play_voice_start), its channel as a new one, both muted */
static int new_voices_at_start(const store_values_v27_t *taken)
{
    store_play_v27_t fresh;
    mixer_channel_t channel = mixer_channel_new();
    uint32_t v;
    int ok = 1;
    for (v = 3; v < DRONE_VOICES; v++) {
        play_start27(&fresh, v);
        ok &= !memcmp(&fresh, &taken->play[v], sizeof taken->play[v]) && !memcmp(&channel, &taken->mixer[v], sizeof channel) && (taken->muted >> v & 1u);
    }
    return ok && DRONE_VOICES == 5u;
}
/* the duck of values taken from a record of before layout 14: every voice's amount 0, its four values at their start */
static int duck_at_start(const store_values_v27_t *taken)
{
    uint32_t n;
    int ok = 1;
    for (n = 0; n < DRONE_VOICES; n++)
        ok &= taken->duck_amount[n] == 0;
    for (n = 0; n < DRONE_DUCK_NPARAM; n++)
        ok &= taken->duck[n] == drone_duck_spec[n].start;
    return ok;
}
/* the kick's sequencer of values taken from a record of before layout 15: layout 15's power-on start, no LFO on any, and HITS `hits`: 4 when the kick had a TRIG LFO (1 .. 12), 0
 * when it had none (OFF, or no kick at all); as layout 30 has it: each value at its start (kickseq_spec), but HITS, and GRID 16 (the old 16 steps, one point a step) */
static int seq_from_before(const store_values_v27_t *taken, uint32_t hits)
{
    uint32_t n, l;
    int ok = taken->kick_seq[KICKSEQ_HITS] == hits && taken->kick_hit_lfo == 0 && taken->kick_seq[KICKSEQ_GRID] == STORE_GRID_16 && seqlaw_grid_count[STORE_GRID_16] == 16u;
    for (n = 0; n < KICKSEQ_NVALUE; n++)
        ok &= n == KICKSEQ_HITS || n == KICKSEQ_GRID || taken->kick_seq[n] == kickseq_spec[n].start;
    for (n = 0; n < KICKSEQ_NKNOB; n++)
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            ok &= taken->kick_seq_amount[n][l] == 0;
    return ok;
}
/* the values a save at the start makes (main.c's app_main): the five voices and their channels, the end of the chain, the disruptors, the bank, the tempo, the key and
 * the kick at their start, and a few LFO amounts */
static void real_values(store_values_v27_t *values)
{
    uint32_t v, i;
    memset(values, 0, sizeof *values);
    for (v = 0; v < DRONE_VOICES; v++) {
        play_start27(&values->play[v], v);
        values->mixer[v] = mixer_channel_new();
    }
    for (i = 0; i < DRONE_REVERB_NPARAM; i++)
        values->reverb[i] = drone_reverb_spec[i].start;
    for (i = 0; i < DRONE_DELAY_NPARAM; i++)
        values->delay[i] = drone_delay_spec[i].start;
    for (i = 0; i < DRONE_COMP_NPARAM; i++)
        values->comp[i] = drone_comp_spec[i].start;
    for (i = 0; i < DRONE_DJ_NKNOB; i++)
        values->dj[i] = drone_dj_knob_spec[i].start;
    for (i = 0; i < DRONE_DISRUPTORS * DRONE_DIS_NPARAM; i++)
        values->dis[i / DRONE_DIS_NPARAM][i % DRONE_DIS_NPARAM] = drone_dis_spec[i / DRONE_DIS_NPARAM][i % DRONE_DIS_NPARAM].start;
    for (i = 0; i < DRONE_BANK_LFOS * DRONE_BANK_NPARAM; i++)
        values->bank[i / DRONE_BANK_NPARAM][i % DRONE_BANK_NPARAM] = drone_bank_spec[i % DRONE_BANK_NPARAM].start;
    values->tempo = DRONE_TEMPO_START;
    values->mode = 1;
    for (i = 0; i < STORE_KICK_KNOBS; i++)
        values->kick[store_kick_place_of(i)] = drone_kick_spec[i].start;
    values->kick_mixer = mixer_channel_new();
    for (i = 0; i < DRONE_DUCK_NPARAM; i++)
        values->duck[i] = drone_duck_spec[i].start;
    for (i = 0; i < STORE_V29_NVALUE; i++)      /* as layout 29 and older keep it: most of the records made from these are of those layouts */
        values->kick_seq[i] = store_seq_v29_spec[i].start;
    values->muted = 0x1E;
    values->play[0].bank_amount[PLAY_BANKED_TONE][2] = 40;
    values->play[3].bank_amount[PLAY_BANKED_FREQ][0] = -15;
    values->bank_amount[1][DRONE_BANK_TO_RATE][0] = 25;
}

/* the kick of a record, by places: value 20 + place and amount (7 * place + lfo - 30) on each of the eight places, from LFOs 1, 4 and 12 (three, the cables a knob has: KICK_LFOS); with `old`, a
 * record of layouts 12 to 17, whose place 3 is the rumble (99, and -100 on LFO 11) and whose place 5 is the low-pass resonance LPQ (127, and 40 on LFO 0) */
#define KICK_LFOS(l) ((l) == 0u || (l) == 3u || (l) == 11u)
static void kick_by_places(store_values_v27_t *values, int old)
{
    uint32_t place, l;
    for (place = 0; place < STORE_KICK_KNOBS; place++) {
        values->kick[place] = (uint8_t)(20u + place);
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            values->kick_amount[place][l] = (int8_t)(KICK_LFOS(l) ? 7u * place + l - 30u : 0u);
    }
    if (old) {
        values->kick[STORE_KICK_RUMBLE_PLACE] = 99;
        values->kick_amount[STORE_KICK_RUMBLE_PLACE][11] = -100;
        values->kick[store_kick_place_of(DRONE_KICK_LPQ)] = 127;
        values->kick_amount[store_kick_place_of(DRONE_KICK_LPQ)][0] = 40;
    }
}
/* `was` as a record of layouts 12 to 17 has it: its FILTER (place 4) in the middle and no rumble (place 3); `expected` is what a take gives of it: HP 0, LP open, the rest as it is */
static void kick_filter_in_the_middle(store_values_v27_t *was, store_values_v27_t *expected)
{
    was->kick[STORE_KICK_FILTER_PLACE] = 64;
    was->kick[STORE_KICK_RUMBLE_PLACE] = 0;
    *expected = *was;
    expected->kick[store_kick_place_of(DRONE_KICK_HP)] = 0;
    expected->kick[store_kick_place_of(DRONE_KICK_LP)] = 127;
}
/* a taken record's kick, loaded into the instrument's arrays: each knob but HP and LP is what `saved` had on its own place, value and twelve amounts (HP and LP are checked by themselves: the
 * record's FILTER is converted) */
static int kick_each_on_own_knob(const store_values_v27_t *taken, const store_values_v27_t *saved)
{
    uint8_t knob[DRONE_KICK_NKNOB];
    int8_t amount[STORE_KICK_KNOBS][DRONE_BANK_LFOS];
    uint32_t k, place;
    int ok = 1;
    memset(knob, 0xAA, sizeof knob);
    memset(amount, 0x55, sizeof amount);
    kick_load27(taken, knob, &amount[0][0]);
    for (k = 0; k < STORE_KICK_KNOBS; k++) {
        place = store_kick_place_of(k);
        if (k == DRONE_KICK_HP || k == DRONE_KICK_LP)
            continue;
        ok &= knob[k] == saved->kick[place] && !memcmp(amount[k], saved->kick_amount[place], DRONE_BANK_LFOS);
    }
    return ok;
}
/* a record of `layout` (12, 14, 17 or 18) whose kick has, by places, FILTER `f` (place 4) with the amount `amount` on LFO 3, the rumble (place 3) with amounts, LPQ (place 5) with amounts, and each
 * other place set (kick_by_places): after the take, HP is `hp` with `hp_amount` on LFO 3 and none on the others, LP is `lp` with `lp_amount` on LFO 3 and none on the others (the rumble's amount on
 * LFO 11 is gone), and every other knob is as saved. Not for layout 18: its record has no FILTER (see below) */
static int kick_filter_taken(uint32_t layout, uint8_t f, int8_t amount, uint8_t hp, int8_t hp_amount, uint8_t lp, int8_t lp_amount)
{
    static store_values_v27_t saved, taken;
    static store_record_t record;
    static store_record_v12_t record12;
    uint32_t l;
    int ok = 1;
    memset(&saved, 0, sizeof saved);
    saved.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
    kick_by_places(&saved, 1);
    saved.kick[STORE_KICK_FILTER_PLACE] = f;
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        saved.kick_amount[STORE_KICK_FILTER_PLACE][l] = l == 3u ? amount : (int8_t)0;
    memset(slots, 0xFF, sizeof slots);
    if (layout == 12u) {
        memset(&record12, 0, sizeof record12);
        memcpy(record12.values.kick, saved.kick, sizeof saved.kick);
        memcpy(record12.values.kick_amount, saved.kick_amount, sizeof saved.kick_amount);
        record12.magic = STORE_MAGIC;
        record12.layout = 12;
        record12.count = 2;
        record12.check = store_crc(&record12, sizeof record12);
        memcpy(&slots[0], &record12, sizeof record12);
    } else {
        memset(&record, 0, sizeof record);
        if (layout == 14u) {
            ok &= store_pack(&saved, STORE_VALUES_V14, record.values, sizeof record.values) > 0u;
            record.magic = STORE_MAGIC;
            record.count = 5;
            record.layout = layout;
            record.check = store_crc(&record, sizeof record);
        } else {
            ok &= seal_old(&record, &saved, 5, layout);
        }
        memcpy(&slots[0], &record, sizeof record);
    }
    memset(&taken, 0x55, sizeof taken);
    ok &= store_valid(&slots[0]);
    take27(&slots[0], &taken);
    ok &= taken.kick[store_kick_place_of(DRONE_KICK_HP)] == hp && taken.kick[store_kick_place_of(DRONE_KICK_LP)] == lp && kick_each_on_own_knob(&taken, &saved);
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        ok &= taken.kick_amount[store_kick_place_of(DRONE_KICK_HP)][l] == (l == 3u ? hp_amount : (int8_t)0)
              && taken.kick_amount[store_kick_place_of(DRONE_KICK_LP)][l] == (l == 3u ? lp_amount : (int8_t)0);
    return ok;
}
/* the same for each of layouts 12, 14 and 17, which have it by one rule */
static int kick_filter_taken_in_three(uint8_t f, int8_t amount, uint8_t hp, int8_t hp_amount, uint8_t lp, int8_t lp_amount)
{
    return kick_filter_taken(17, f, amount, hp, hp_amount, lp, lp_amount) && kick_filter_taken(14, f, amount, hp, hp_amount, lp, lp_amount)
           && kick_filter_taken(12, f, amount, hp, hp_amount, lp, lp_amount);
}

/* Kevin's patch of 2026-12-19 (layout 29, read over serial V from his FM-1): taken as layout 30, each of his thirteen sequencers (the kick's, SEQ 1 .. 12) by the table of store_values_from_29,
 * and the steps of loop 0's hits by the old law (tests/kickseq_reference.h) against the new (seqlaw_loop): listed, each the same step or one off */
/* ---- T-032 part 1 (Kevin, 2026-12-22, his D1 "Yes": saved sends "converted to the same loudness"; D6 "SQUARE", D7 "Sends and LEVEL"): a level of a record of layout 32 or older is a fader place
 * (0.39 dB each), a send a straight gain; each loads as the nearest place of the SQUARE curve. Their gains in the engine in dB, and how far a loaded one is off its saved one: half a place of
 * the curve at most and the table's 0.1 dB (panel_test checks every place: under 0.3 dB from -30 dB up, 1.2 dB at most at the bottom, where a place of the curve is wider) ---- */
static double saved_level_db(uint32_t level)    /* the engine's gain of a saved level, up to 0 dB */
{
    return 20.0 * log10(drone_fader_q8[level & 127u] / (127.0 * 256.0));
}
static double loaded_level_db(uint32_t place)   /* and of a place of the curve */
{
    return 20.0 * log10(drone_between(drone_fader_q8, (int32_t)mixer_level_q8[place & 127u]) / (127.0 * 256.0));
}
static int converted_near(double saved_db, double loaded_db, uint32_t place, double *worst)
{
    double off = fabs(loaded_db - saved_db);
    *worst = off > *worst ? off : *worst;
    return place && off <= 40.0 * log10(place / (place - 0.5)) + 0.1;
}
/* a saved channel (`saved`: its level a fader place, a voice's to 188 or the kick's to 127, its sends straight gains) and the channel it loads as: each within the bound, a level over 0 dB as it was,
 * OFF as OFF, the pan and PRE or POST as they were; its line printed */
static int channel_converted(const char *name, const mixer_channel_t *saved, const mixer_channel_t *loaded, int kick, double *worst)
{
    uint32_t level = kick ? saved->value[MIXER_LEVEL] & 127u : mixer_fader_held(saved->value[MIXER_LEVEL]), k;
    int ok = loaded->value[MIXER_PAN] == saved->value[MIXER_PAN] && loaded->post == saved->post;
    ok &= level > DRONE_FADER_UNITY ? loaded->value[MIXER_LEVEL] == level : !level ? !loaded->value[MIXER_LEVEL]
          : converted_near(saved_level_db(level), loaded_level_db(loaded->value[MIXER_LEVEL]), loaded->value[MIXER_LEVEL], worst);
    for (k = MIXER_SEND_DELAY; k <= MIXER_SEND_REVERB; k++) {
        uint32_t send = saved->value[k] & 127u;
        ok &= !send ? !loaded->value[k] : converted_near(20.0 * log10(send / 127.0), 20.0 * log10(mixer_send_q8(loaded->value[k]) / (127.0 * 256.0)), loaded->value[k], worst);
    }
    printf("store_test:   %s: LEVEL %u (%.2f dB) loads as %u (%.2f dB), SEND 1 %u as %u, SEND 2 %u as %u\n", name, level, level && level <= DRONE_FADER_UNITY ? saved_level_db(level) : 0.0,
           loaded->value[MIXER_LEVEL], level && level <= DRONE_FADER_UNITY ? loaded_level_db(loaded->value[MIXER_LEVEL]) : 0.0, saved->value[MIXER_SEND_DELAY] & 127u,
           loaded->value[MIXER_SEND_DELAY], saved->value[MIXER_SEND_REVERB] & 127u, loaded->value[MIXER_SEND_REVERB]);
    return ok;
}
/* his patch's six channels and the style memories he left, saved (`raw`, a record's values of layout 28 or 29: the mixer's places are this layout's) against `taken` */
static void his_channels_converted(const char *which, const uint8_t *raw, const store_values_t *taken)
{
    const store_values_t *saved = (const store_values_t *)raw;
    char name[16];
    double worst = 0.0;
    uint32_t v, s, ok = 1, kept = 0;
    printf("store_test: %s, the mixer of before as the SQUARE curve (T-032 part 1):\n", which);
    for (v = 0; v < DRONE_VOICES; v++) {
        snprintf(name, sizeof name, "OP%u", v + 1u);
        ok &= channel_converted(name, &saved->mixer[v], &taken->mixer[v], 0, &worst);
    }
    ok &= channel_converted("KICK", &saved->kick_mixer, &taken->kick_mixer, 1, &worst);
    for (v = 0; v < DRONE_STRING_VOICE; v++)
        for (s = 0; s < STYLE_NSTYLE; s++) {
            uint32_t gain = mixer_fader_held(saved->style_memory[v][s].gain ^ 96u), now = taken->style_memory[v][s].gain ^ mixer_spec[MIXER_LEVEL].start;
            if (saved->style_memory[v][s].knob[PLAY_STYLE] != STYLE_MEMORY_KEPT) {
                ok &= taken->style_memory[v][s].gain == saved->style_memory[v][s].gain;
                continue;
            }
            kept++;
            ok &= gain > DRONE_FADER_UNITY ? now == gain : !gain ? !now : converted_near(saved_level_db(gain), loaded_level_db(now), now, &worst);
        }
    printf("store_test:   %u style memories kept; the most a loaded gain is off its saved one: %.3f dB\n", kept, worst);
    check(which, ok);
}

static void his_patch_29(void)
{
    static uint8_t raw[STORE_VALUES_V30];     /* layout 29's values: the 15758 bytes before TAIL */
    static store_values_t taken;
    static store_record_t record;
    static int32_t t[KICKSEQ_HITS_TOP];
    uint8_t seqs[DRONE_SEQS][KICKSEQ_NVALUE];
    uint32_t at = 0, q, table = 1, near = 1, same = 0;
    unsigned byte;
    char path[1024];
    FILE *hex;
    snprintf(path, sizeof path, "%.*s%s", (int)(strlen(__FILE__) - strlen("store_test.c")), __FILE__, "patch_kevin_2026-12-19_layout29.hex");     /* beside this file */
    hex = fopen(path, "r");
    check("Kevin's patch of 2026-12-19 (layout 29, read over serial V): the fixture is there", hex != 0);
    while (hex && at < sizeof raw && fscanf(hex, "%2x", &byte) == 1)
        raw[at++] = (uint8_t)byte;
    if (hex)
        fclose(hex);
    check("and it is layout 29's values whole: 15758 bytes", at == sizeof raw && sizeof raw == 15758u && STORE_VALUES_V30 == 15758u);
    memset(&record, 0, sizeof record);
    record.magic = STORE_MAGIC, record.layout = 29, record.count = 77;
    check("sealed as layout 29's firmware did: a saved record", store_pack(raw, sizeof raw, record.values, sizeof record.values) > 0u
          && (record.check = store_crc(&record, sizeof record), store_valid(&record)));
    take28(&record, &taken);
    his_channels_converted("his patch of 2026-12-19 (layout 29): each level, each send and each GAIN he left in a style loads within the spec's bound, at the same loudness", raw, &taken);
    store_seqs_load(&taken, seqs);
    for (q = 0; q <= DRONE_SEQS; q++) {         /* the kick's first, then SEQ 1 .. 12 */
        uint8_t old[KICKSEQ_REF_NVALUE];
        const uint8_t *now = q ? seqs[q - 1u] : taken.kick_seq;
        kickseq_ref_hit_t hit[KICKSEQ_REF_ROLL_TOP];
        uint32_t k, n, j, m = 0, steps_old[16], hits_new;
        char text[200], *to = text;
        for (k = 0; k < KICKSEQ_REF_NVALUE; k++)
            old[k] = (uint8_t)(q ? ((const store_values_t *)raw)->seq[q - 1u][k] ^ store_seq_v29_start(k) : ((const store_values_t *)raw)->kick_seq[k]);
        table &= now[KICKSEQ_STEPS] == old[KICKSEQ_REF_STEPS] && now[KICKSEQ_HITS] == old[KICKSEQ_REF_HITS] && now[KICKSEQ_ROT] == old[KICKSEQ_REF_SHIFT]
                 && now[KICKSEQ_LENGTH] == old[KICKSEQ_REF_DIVISION] && now[KICKSEQ_DICE] == old[KICKSEQ_REF_DICE] && now[KICKSEQ_GATE] == store_gate_v29[old[KICKSEQ_REF_GATE] & 127u];
        for (k = 0; k < kickseq_ref_steps(old); k++)
            for (n = kickseq_ref_step_hits(old, k, hit), j = 0; j < n && m < 16u; j++)
                steps_old[m++] = k;
        hits_new = seqlaw_loop(now, 0, t);
        to += snprintf(to, (size_t)(text + sizeof text - to), q ? "  his SEQ %u: STEPS %u" : "  his KICK%.0u:  STEPS %u", q, now[KICKSEQ_STEPS]);
        to += snprintf(to, (size_t)(text + sizeof text - to), " HITS %u ROT %u GATE %u (old %u) LENGTH %u; old steps", now[KICKSEQ_HITS], now[KICKSEQ_ROT], now[KICKSEQ_GATE], old[KICKSEQ_REF_GATE],
                      now[KICKSEQ_LENGTH]);
        for (k = 0; k < m; k++)
            to += snprintf(to, (size_t)(text + sizeof text - to), " %u", steps_old[k]);
        to += snprintf(to, (size_t)(text + sizeof text - to), "; new");
        for (k = 0; k < hits_new; k++)
            to += snprintf(to, (size_t)(text + sizeof text - to), " %u.%02u", (unsigned)t[k] >> 16, (((unsigned)t[k] & 65535u) * 100u) >> 16);
        printf("%s\n", text);
        near &= hits_new == m;
        for (k = 0; k < m && k < hits_new; k++) {
            int32_t off = (int32_t)((uint32_t)t[k] >> 16) - (int32_t)steps_old[k];
            near &= off >= -1 && off <= 1 && ((uint32_t)t[k] & 65535u) == 0u;      /* on a step (GRID 16, or HITS dividing STEPS) */
            same += off == 0;
        }
    }
    check("his thirteen sequencers as the table says: STEPS, HITS, ROT its SHIFT, LENGTH its DIVISION, the DICE, GATE the same length", table);
    check("and loop 0's hits: as many, each on the step it was or one off (listed above)", near && same > 0u);
    {   /* layout 32 (2026-12-21): his patch loads with each voice's feedback cable's five at their start and no cable, his GLASS's cable as it was */
        play_voice_t voice, start;
        uint32_t v, ok = 1;
        for (v = 0; v < DRONE_VOICES; v++) {
            play_voice_start(&start, v);
            memset(&voice, 0x33, sizeof voice);
            store_voice_load(&taken, v, &voice);
            ok &= voice.fb_time == start.fb_time && voice.fb_filter == start.fb_filter && voice.fb_cutoff == start.fb_cutoff && voice.fb_resonance == start.fb_resonance && voice.fb_polarity == start.fb_polarity
                  && !memcmp(voice.fb_mod, start.fb_mod, sizeof voice.fb_mod);
        }
        check("his patch of 2026-12-19 (layout 29): every voice's cable's five at their start, no cable", ok);
    }
}

/* ---- layout 32 (Kevin, 2026-12-21: GLASS's feedback cable, "keep add a phase adjuster to the loop, so i can fine tune it. and the filter and the polarity"): each voice's cable's TIME,
 * CUTOFF, RESONANCE and POLARITY as their differences from their start, and their cables, after all of layout 31's values (STORE_VALUES_V31, 15764 bytes): a record of layout 31 or older loads
 * with the four at their start and no cable, its TAIL as it was saved ---- */
static void fb_voice_set(play_voice_t *play, uint32_t v)      /* voice v's cable's five away from their start, each voice its own, with cables of LFOs and envelopes */
{
    uint32_t k;
    play_voice_start(play, v);
    play->fb_time = (uint16_t)(100u + 777u * v), play->fb_cutoff = (uint8_t)(10u + 20u * v), play->fb_resonance = (uint8_t)(5u + 30u * v), play->fb_polarity = (uint8_t)(v & 1u);
    play->fb_filter = (uint8_t)(v % (DRONE_NFILTER + 1u));
    for (k = 0; k < DRONE_FB_NKNOB; k++) {
        play->fb_mod[k][0] = (knob_mod_t){ (uint8_t)(KNOB_FROM_LFO + (k + v) % DRONE_BANK_LFOS), (int8_t)(10u * v + k + 1u) };
        play->fb_mod[k][2] = (knob_mod_t){ (uint8_t)(KNOB_FROM_ENV + (k * 3u + v) % DRONE_ENVS), (int8_t)-(int32_t)(20u + k + v) };
    }
}
static int fb_same(const play_voice_t *a, const play_voice_t *b)        /* the two voices' cable's five and their cables are the same */
{
    return a->fb_time == b->fb_time && a->fb_filter == b->fb_filter && a->fb_cutoff == b->fb_cutoff && a->fb_resonance == b->fb_resonance && a->fb_polarity == b->fb_polarity && !memcmp(a->fb_mod, b->fb_mod, sizeof a->fb_mod);
}
static void layout_32_tests(void)
{
    static store_values_t now_in, now_out;
    static store_record_t slots[STORE_SLOTS];
    play_voice_t voice[DRONE_VOICES], back, start;
    uint32_t v, ok = 1;
    check("layout 32's fields end the values, after layout 31's 15764 bytes; a record of layout 31 and of 32 is as long as the others, 33 is none; the room is the same",
          STORE_LAYOUT == 33u && STORE_VALUES_V31 == 15764u && offsetof(store_values_t, fb_time) == STORE_VALUES_V31 && store_size(31) == sizeof(store_record_t)
          && store_size(32) == sizeof(store_record_t) && store_size(33) == sizeof(store_record_t) && store_size(34) == 0u && sizeof(store_room_t) == sizeof(store_values_v27_t));
    memset(&now_in, 0, sizeof now_in);
    now_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
    play_voice_start(&start, 2);
    store_voice_save(&now_in, 2, &start);
    check("the five at their start and no cable: all zeros in the record", !now_in.fb_time[2] && !now_in.fb_filter[2] && !now_in.fb_cutoff[2] && !now_in.fb_resonance[2] && !now_in.fb_polarity[2]
          && knob_uncabled(now_in.fb_mod[2][0]) && knob_uncabled(now_in.fb_mod[2][3]));
    for (v = 0; v < DRONE_VOICES; v++) {
        fb_voice_set(&voice[v], v);
        store_voice_save(&now_in, v, &voice[v]);
    }
    check("a save keeps each as its difference from its start (TIME XOR 256, CUTOFF XOR 127, RESONANCE, POLARITY) and the cables as they are",
          now_in.fb_time[3] == ((100u + 777u * 3u) ^ 256u) && now_in.fb_cutoff[3] == ((10u + 60u) ^ 100u) && now_in.fb_resonance[3] == 95u && now_in.fb_polarity[3] == 1u && now_in.fb_filter[3] == 3u
          && !memcmp(now_in.fb_mod[3], voice[3].fb_mod, sizeof voice[3].fb_mod));
    memset(slots, 0xFF, sizeof slots);
    ok = store_seal(&slots[1], &now_in, 80) && store_valid(&slots[1]) && store_newest(slots) == 1 && slots[1].layout == STORE_LAYOUT;
    memset(&now_out, 0x55, sizeof now_out);
    take28(&slots[1], &now_out);
    ok &= !memcmp(&now_in, &now_out, sizeof now_in);
    for (v = 0; v < DRONE_VOICES; v++) {
        play_voice_start(&back, (v + 1u) % DRONE_VOICES);
        store_voice_load(&now_out, v, &back);
        ok &= fb_same(&back, &voice[v]);
    }
    check("a save and load: every voice's four and their cables come back, the values byte for byte", ok);
    now_in.fb_time[1] = 0xFFFFu, now_in.fb_cutoff[1] = 0xFFu, now_in.fb_resonance[1] = 0xFFu, now_in.fb_polarity[1] = 0xFFu, now_in.fb_filter[1] = 0xFFu;     /* a flash that is not ours */
    now_in.fb_mod[1][2][0] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 120 }, now_in.fb_mod[1][2][1] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 90 };
    ok = store_seal(&slots[1], &now_in, 81) && store_valid(&slots[1]);
    take28(&slots[1], &now_out);
    store_voice_load(&now_out, 1, &back);
    check("each held within its top: TIME 4095, CUTOFF 127, RESONANCE 127, POLARITY 1, FILTER WASP; the cables whole as every knob's (an amount within 100, one cable of a source)",
          ok && back.fb_time == DRONE_FB_TIME_TOP && back.fb_cutoff == 127u && back.fb_resonance == 127u && back.fb_polarity == 1u && back.fb_filter == DRONE_FB_FILTER_OF(DRONE_WASP)
          && back.fb_mod[2][0].amount == 100
          && !knob_mod_on(&back.fb_mod[2][1]));
    store_voices_swap(&now_out, 0, 4);
    store_voice_load(&now_out, 0, &back);
    ok = fb_same(&back, &voice[4]);
    store_voice_load(&now_out, 4, &back);
    check("a swap of two voices swaps their four and their cables", ok && fb_same(&back, &voice[0]));
}
/* a record of layout 31 (its 15764 bytes) or 30, into a room that held other values: the four at their start, no cable; TAIL as the record has it (layout 31) */
static void layout_31_to_32_tests(void)
{
    static store_values_t now_in, now_out;
    static store_record_t record;
    play_voice_t voice[DRONE_VOICES], back, start;
    uint32_t v, k, ok = 1, layout;
    memset(&now_in, 0, sizeof now_in);
    now_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
    for (v = 0; v < DRONE_VOICES; v++) {
        fb_voice_set(&voice[v], v);
        store_voice_save(&now_in, v, &voice[v]);
    }
    now_in.kick_tail = 12u ^ 50u, now_in.kick_tail_mod[1] = (knob_mod_t){ KNOB_FROM_LFO + 4u, 44 };
    for (layout = 31u, ok = 1; layout >= 30u; layout--) {
        memset(&record, 0, sizeof record);
        record.magic = STORE_MAGIC, record.layout = layout, record.count = 90;
        ok &= store_pack(&now_in, layout == 31u ? STORE_VALUES_V31 : STORE_VALUES_V30, record.values, sizeof record.values) > 0u;
        record.check = store_crc(&record, sizeof record);
        ok &= store_valid(&record);
        now_out = now_in;                       /* the room held this layout's values */
        take28(&record, &now_out);
        for (v = 0; v < DRONE_VOICES; v++) {
            play_voice_start(&start, v);
            fb_voice_set(&back, v);
            store_voice_load(&now_out, v, &back);
            ok &= fb_same(&back, &start);
        }
        if (layout == 31u)
            check("a record of layout 31: every voice's four at their start and no cable; its TAIL and TAIL's cables as it saved them", ok && now_out.kick_tail == (12u ^ 50u)
                  && now_out.kick_tail_mod[1].amount == 44 && !memcmp(&now_out, &now_in, offsetof(store_values_t, kick_seq)));
        else
            check("a record of layout 30: the four at their start too", ok);
    }
    for (k = 0, ok = 1; k < DRONE_VOICES; k++)
        ok &= !now_out.fb_time[k] && !now_out.fb_filter[k] && !now_out.fb_cutoff[k] && !now_out.fb_resonance[k] && !now_out.fb_polarity[k];
    check("and their bytes in the values are zeros", ok);
}

/* ---- layout 33 (Kevin, 2026-12-22, T-032 part 4: "every time I want to change, I always have to redo the four I want"): the mixer's selection, the mask of the channels the four knobs hold with
 * no channel open, as its difference from its start (the mask XOR MIXER_PICK_START: at its start it is 0), after all of layout 32's values (STORE_VALUES_V32, 15944 bytes). A record of layout
 * 32 or older loads the start one (OP1, OP2, OP3, the kick); a stored one that is no selection loads it too ---- */
static void layout_33_tests(void)
{
    static store_values_t now_in, now_out;
    static store_record_t record;
    uint32_t pick, layout, ok = 1;
    check("layout 33's byte ends the values, after layout 32's 15944 bytes: the room is the same, a record of layout 32 and of 33 is as long as the others",
          STORE_LAYOUT == 33u && STORE_VALUES_V32 == 15944u && offsetof(store_values_t, mixer_pick) == STORE_VALUES_V32 && STORE_VALUES_V32 == offsetof(store_values_t, fb_mod) + sizeof now_in.fb_mod
          && store_size(32) == sizeof(store_record_t) && store_size(33) == sizeof(store_record_t) && sizeof(store_room_t) == sizeof(store_values_v27_t));
    memset(&now_in, 0, sizeof now_in);
    now_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;       /* the rule: OP5 is the BOW, so that a record comes back byte for byte */
    store_pick_save(&now_in, MIXER_PICK_START);
    check("the start selection is a 0 in the record (so every older layout's zero is the start one)", !now_in.mixer_pick && store_pick_load(&now_in) == MIXER_PICK_START);
    for (pick = 1, ok = 1; pick < 64u; pick++) {
        if (!mixer_pick_valid(pick))
            continue;
        store_pick_save(&now_in, pick);
        ok &= now_in.mixer_pick == (pick ^ MIXER_PICK_START) && store_pick_load(&now_in) == pick;
    }
    check("every selection comes back as it went", ok);
    store_pick_save(&now_in, 1u << 0 | 1u << 2 | 1u << 3 | 1u << 5);
    memset(&record, 0xFF, sizeof record);
    ok = store_seal(&record, &now_in, 91) && store_valid(&record) && record.layout == STORE_LAYOUT;
    memset(&now_out, 0x55, sizeof now_out);
    take28(&record, &now_out);
    check("a save and load of layout 33: the selection OP1, OP3, OP4, the kick comes back, the values byte for byte", ok && store_pick_load(&now_out) == (1u << 0 | 1u << 2 | 1u << 3 | 1u << 5)
          && !memcmp(&now_in, &now_out, sizeof now_in));
    for (layout = 32u; layout >= 30u; layout--) {       /* a record of an older layout: the values it had, the selection at its start */
        memset(&record, 0, sizeof record);
        record.magic = STORE_MAGIC, record.layout = layout, record.count = 92;
        ok = store_pack(&now_in, layout == 32u ? STORE_VALUES_V32 : layout == 31u ? STORE_VALUES_V31 : STORE_VALUES_V30, record.values, sizeof record.values) > 0u;
        record.check = store_crc(&record, sizeof record);
        ok &= store_valid(&record);
        memset(&now_out, 0x55, sizeof now_out);
        take28(&record, &now_out);
        check(layout == 32u ? "a record of layout 32 loads the start selection: OP1, OP2, OP3, the kick" : layout == 31u ? "a record of layout 31 too" : "a record of layout 30 too",
              ok && store_pick_load(&now_out) == MIXER_PICK_START && !now_out.mixer_pick);
    }
    for (layout = 29u, ok = 1; layout >= 28u; layout--) {
        memset(&record, 0, sizeof record);
        record.magic = STORE_MAGIC, record.layout = layout, record.count = 93;
        ok &= store_pack(&now_in, layout == 29u ? STORE_VALUES_V30 : STORE_VALUES_V28, record.values, sizeof record.values) > 0u;
        record.check = store_crc(&record, sizeof record);
        memset(&now_out, 0x55, sizeof now_out);
        take28(&record, &now_out);
        ok &= store_valid(&record) && store_pick_load(&now_out) == MIXER_PICK_START;
    }
    check("and of layouts 29 and 28", ok);
    {   /* a stored selection that is no selection (a flash that is not ours): no strip over the sixth, none at all, five or six strips, a bit past the sixth */
        static const uint8_t bad[] = { 0x00 ^ 0x27, 0x40 ^ 0x27, 0xFF, 0x1F ^ 0x27, 0x3F ^ 0x27, 0x80 ^ 0x27, 0x41 ^ 0x27 };
        uint32_t k;
        for (k = 0, ok = 1; k < sizeof bad; k++) {
            now_in.mixer_pick = bad[k];
            ok &= store_pick_load(&now_in) == MIXER_PICK_START;
        }
        check("a stored selection that is none (empty, past the sixth strip, five or six strips) loads the start one", ok);
        now_in.mixer_pick = (uint8_t)(0x24u ^ 0x27u);
        ok = store_seal(&record, &now_in, 94) && store_valid(&record);
        take28(&record, &now_out);
        check("and a good one through a sealed record: OP3 and the kick", ok && store_pick_load(&now_out) == 0x24u);
    }
}

/* ---- layout 33 too (T-032 part 1): a record of layout 32 or older has its levels and sends in the places of before, and loads them converted (store_mixer_from_32); a record of layout 33 has
 * them in the places of the SQUARE curve, and loads them as they are ---- */
static void layout_33_curve_tests(void)
{
    static store_values_t now_in, now_out;
    static store_record_t record;
    static const uint8_t level[DRONE_VOICES] = { 96, 1, 127, 160, 0 }, send[DRONE_VOICES] = { 32, 1, 127, 77, 0 };
    uint32_t v, ok = 1;
    memset(&now_in, 0, sizeof now_in);
    now_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
    for (v = 0; v < DRONE_VOICES; v++) {
        now_in.mixer[v].value[MIXER_LEVEL] = level[v], now_in.mixer[v].value[MIXER_PAN] = (uint8_t)(10u + v);
        now_in.mixer[v].value[MIXER_SEND_DELAY] = send[v], now_in.mixer[v].value[MIXER_SEND_REVERB] = send[(v + 1u) % DRONE_VOICES], now_in.mixer[v].post = (uint8_t)(v & 1u);
    }
    now_in.kick_mixer.value[MIXER_LEVEL] = 100, now_in.kick_mixer.value[MIXER_SEND_DELAY] = 32, now_in.kick_mixer.value[MIXER_SEND_REVERB] = 127;
    now_in.style_memory[0][STYLE_GLASS].knob[PLAY_STYLE] = STYLE_MEMORY_KEPT;  /* left at the old start, 96: 0 in the record */
    now_in.style_memory[1][STYLE_REED].knob[PLAY_STYLE] = STYLE_MEMORY_KEPT, now_in.style_memory[1][STYLE_REED].gain = 150u ^ 96u;
    now_in.style_memory[2][STYLE_TIDE].knob[PLAY_STYLE] = STYLE_MEMORY_KEPT, now_in.style_memory[2][STYLE_TIDE].gain = 1u ^ 96u;
    memset(&record, 0, sizeof record);
    record.magic = STORE_MAGIC, record.layout = 32, record.count = 95;
    ok &= store_pack(&now_in, STORE_VALUES_V32, record.values, sizeof record.values) > 0u;
    record.check = store_crc(&record, sizeof record);
    ok &= store_valid(&record);
    take28(&record, &now_out);
    check("a record of layout 32: each voice's LEVEL at the same loudness, its old start 96 (-12.2 dB) as 63, 1 (-49.6 dB) as 7, 0 dB as 127, over 0 dB as it was, OFF as OFF", ok
          && now_out.mixer[0].value[MIXER_LEVEL] == 63 && now_out.mixer[1].value[MIXER_LEVEL] == 7 && now_out.mixer[2].value[MIXER_LEVEL] == 127
          && now_out.mixer[3].value[MIXER_LEVEL] == 160 && now_out.mixer[4].value[MIXER_LEVEL] == 0);
    check("each send too: 32 (the old start) as 64, 1 as 11, its top as 127, 77 as 99, OFF as OFF; the pans and PRE or POST as they were",
          now_out.mixer[0].value[MIXER_SEND_DELAY] == 64 && now_out.mixer[1].value[MIXER_SEND_DELAY] == 11 && now_out.mixer[2].value[MIXER_SEND_DELAY] == 127
          && now_out.mixer[3].value[MIXER_SEND_DELAY] == 99 && now_out.mixer[4].value[MIXER_SEND_DELAY] == 0 && now_out.mixer[4].value[MIXER_SEND_REVERB] == 64
          && now_out.mixer[3].value[MIXER_PAN] == 13 && now_out.mixer[3].post == 1 && now_out.mixer[2].post == 0);
    check("the kick's channel: its level 100 and its sends the same way", now_out.kick_mixer.value[MIXER_LEVEL] == mixer_level_place(100) && now_out.kick_mixer.value[MIXER_SEND_DELAY] == 64
          && now_out.kick_mixer.value[MIXER_SEND_REVERB] == 127);
    check("a style's GAIN it keeps: the old start (a 0 in the record) as 63, 150 as it was, 1 as 7, each kept as its difference from the new start, 64; a memory not kept stays all zeros",
          (now_out.style_memory[0][STYLE_GLASS].gain ^ 64u) == 63u && (now_out.style_memory[1][STYLE_REED].gain ^ 64u) == 150u && (now_out.style_memory[2][STYLE_TIDE].gain ^ 64u) == 7u
          && now_out.style_memory[0][STYLE_FLOOR].gain == 0 && now_out.style_memory[3][STYLE_GLASS].gain == 0 && mixer_spec[MIXER_LEVEL].start == 64);
    ok = store_seal(&record, &now_out, 96) && store_valid(&record) && record.layout == 33u;
    take28(&record, &now_in);
    check("a record of layout 33: the places as saved, not converted again", ok && !memcmp(&now_in, &now_out, sizeof now_in));
}

int main(void)
{
    store_record_t *record = &slots[0];
    check("a record fits in a slot, below the bytes the update loader reads", sizeof(store_record_t) <= STORE_SLOT_ROOM);
    check("the two slots are the two sectors of the board's autosave area", STORE_SLOT_AT(0) == 0xE5000u && STORE_SLOT_AT(1) == 0xE6000u);

    check("a record that is all zero is not a saved one", !store_valid(record));
    memset(slots, 0xFF, sizeof slots);
    check("erased flash is not a saved record", !store_valid(record) && store_newest(slots) < 0);

    memset(slots, 0, sizeof slots);
    memset(&values_in, 0, sizeof values_in);
    values_in.tempo = 120;
    values_in.play[1].freq = 6000;
    values_in.play[2].bank_amount[PLAY_BANKED_TONE][11] = -100;
    values_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;     /* the rule: OP5 is the BOW, so that a record of this layout comes back byte for byte */
    values_in.play[4].knob[PLAY_TONE] = 9;
    values_in.mixer[4].value[MIXER_PAN] = 3;
    values_in.duck_amount[0] = 127;
    values_in.duck_amount[3] = 31;
    values_in.duck[DRONE_DUCK_ATTACK] = 99;
    values_in.duck[DRONE_DUCK_DEPTH] = 64;
    values_in.muted = 0x12 | 1u << MIXER_KICK;
    values_in.kick_seq[KICKSEQ_HITS] = 5;
    values_in.kick_seq[KICKSEQ_GATE] = 33;
    values_in.kick_seq[KICKSEQ_SHAPE] = 127;
    values_in.kick_seq[KICKSEQ_LENGTH] = 2;
    values_in.kick_seq[KICKSEQ_PER] = 1;
    values_in.kick_seq[KICKSEQ_DICE] = 99;
    values_in.kick_seq_amount[KICKSEQ_HITS][0] = 100;
    values_in.kick_seq_amount[KICKSEQ_SHAPE][11] = -100;
    values_in.kick_seq_amount[KICKSEQ_DEPTH][6] = 35;
    values_in.style_memory[0][STYLE_GLASS].knob[PLAY_TONE] = 3;
    values_in.style_memory[3][STYLE_FORMULA].gain = 7;
    values_in.style_memory[2][STYLE_REED].bank_amount[PLAY_BANKED_HP][5] = -9;
    values_in.howl[1][DRONE_HOWL_MIX] = 100 ^ drone_howl_spec[DRONE_HOWL_MIX].start;
    values_in.howl[4][DRONE_HOWL_FOLD] = 77 ^ drone_howl_spec[DRONE_HOWL_FOLD].start;
    values_in.howl_fine[0] = 1;
    values_in.howl_fine[3] = 127;
    values_in.design_place[0][1] = 127;
    values_in.design_place[3][63] = 40;
    values_in.env[3][DRONE_ENV_ATTACK] = 90 ^ drone_env_spec[DRONE_ENV_ATTACK].start;
    values_in.env_amount[11][DRONE_ENV_GATE - DRONE_ENV_ATTACK][4] = -60;
    values_in.vca_less[2] = 62;
    values_in.vca_bank[4][7] = 100;
    values_in.vca_env[0][11] = -100;
    check("a record of this layout is sealed", seal28(record, &values_in, 7));
    values_in.design_mod[1][2][0] = (knob_mod_t){ KNOB_FROM_LFO + 4u, -35 };
    values_in.design_mod[4][7][2] = (knob_mod_t){ KNOB_FROM_ENV + 11u, 100 };
    check("a record of this layout is sealed, with the designed knobs' cables", seal28(record, &values_in, 7));
    check("a sealed record is a saved one, with its count, of layout 33", store_valid(record) && record->count == 7 && record->layout == STORE_LAYOUT && STORE_LAYOUT == 33u);
    memset(&values_out, 0x55, sizeof values_out);
    take27(record, &values_out);
    check("its values are taken as they were, every byte of them: five voices, five channels, the mutes, the duck's five amounts and four values, the styles' memories, the howls, their fine pitch, FLOOR's loop macros, the envelopes and the VCAs", !memcmp(&values_in, &values_out, sizeof values_in)
          && values_out.duck_amount[0] == 127 && values_out.duck_amount[3] == 31 && values_out.duck[DRONE_DUCK_ATTACK] == 99 && values_out.duck[DRONE_DUCK_DEPTH] == 64);
    check("and the kick's sequencer: its fifteen values and the LFOs' amounts onto its twelve knobs", values_out.kick_seq[KICKSEQ_HITS] == 5 && values_out.kick_seq[KICKSEQ_GATE] == 33
          && values_out.kick_seq[KICKSEQ_SHAPE] == 127 && values_out.kick_seq[KICKSEQ_LENGTH] == 2 && values_out.kick_seq[KICKSEQ_PER] == 1
          && values_out.kick_seq[KICKSEQ_DICE] == 99 && values_out.kick_seq_amount[KICKSEQ_HITS][0] == 100 && values_out.kick_seq_amount[KICKSEQ_SHAPE][11] == -100
          && values_out.kick_seq_amount[KICKSEQ_DEPTH][6] == 35);
    check("with one saved record, it is the newest", store_newest(slots) == 0);

    record->values[5] ^= 1u;
    check("a byte of its values changed after the seal: not a saved record", !store_valid(record));
    record->values[5] ^= 1u;
    record->count = 8;
    check("a count changed after the seal: not a saved record", !store_valid(record));
    seal28(record, &values_in, 7);
    record->layout++;
    check("a record of another layout is left", !store_valid(record));
    seal28(record, &values_in, 7);
    ((uint8_t *)record)[sizeof *record - 1] ^= 1u;
    check("a write cut short (the last byte wrong): not a saved record", !store_valid(record) && store_newest(slots) < 0);

    seal28(&slots[0], &values_in, 7);
    values_in.tempo = 90;
    seal28(&slots[1], &values_in, 8);
    check("of two saved records, the one with the higher count", store_newest(slots) == 1);
    seal28(&slots[0], &values_in, 9);
    check("and the other way round", store_newest(slots) == 0);
    slots[0].check ^= 1u;
    check("the newest one broken: the one before it", store_newest(slots) == 1);

    /* ---- a record of V0.38 (layout 1): its play voices had no band. It is taken, with the band open ---- */
    {
        static store_record_v1_t old;
        static store_values_v27_t taken;
        uint32_t v, l, band_open = 1, amounts_none = 1;
        check("V0.38's play voice: 112 bytes; its record: the one it saved", sizeof(store_play_v1_t) == 112u
              && sizeof(store_values_v1_t) - offsetof(store_values_v1_t, mixer) == STORE_VALUES_V2 - offsetof(store_values_v4_t, mixer));
        memset(&old, 0, sizeof old);
        old.values.play[1].freq = 5000;
        old.values.play[1].old_kind = OLD_FM;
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
        take27(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            band_open &= taken.play[v].knob[PLAY_HP] == 0 && taken.play[v].knob[PLAY_POS] == PLAY_KNOB_MIDDLE
                      && taken.play[v].knob[PLAY_LP] == 127;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                amounts_none &= !taken.play[v].bank_amount[PLAY_BANKED_HP][l] && !taken.play[v].bank_amount[PLAY_BANKED_POS][l]
                             && !taken.play[v].bank_amount[PLAY_BANKED_LP][l];
        }
        check("its values are taken as they were", taken.play[1].freq == 5000 && taken.play[1].knob[PLAY_TONE] == 99 && taken.play[2].dis[2] == 70
              && taken.mixer[2].value[0] == mixer_level_place(77) && taken.tempo == 133 && taken.tempo_amount[4] == 25);    /* its level on the curve (T-032 part 1) */
        check("but its link: a FM link on a voice that is no BOW is gone, SOURCE SELF; OWN and its amount at their start, as no knob holds them now",
              taken.play[1].bow_source == DRONE_LOOP_SELF && taken.play[1].knob[PLAY_OWN] == 127 && taken.play[1].knob[PLAY_LINK] == 0
              && taken.play[2].bank_amount[PLAY_BANKED_OWN][11] == 0);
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
        memset(&values_in, 0, sizeof values_in);
        values_in.play[0].knob[PLAY_LP] = 40;
        values_in.bank[5][DRONE_BANK_RATIO] = 11;
        values_in.dj[DRONE_DJ_KNOB_FILTER] = 20;
        seal28(&slots[0], &values_in, 3);
        take27(&slots[0], &taken);
        check("a record of this layout is taken as it is", taken.play[0].knob[PLAY_LP] == 40 && slots[0].layout == STORE_LAYOUT
              && taken.bank[5][DRONE_BANK_RATIO] == 11 && taken.dj[DRONE_DJ_KNOB_FILTER] == 20);
    }

    /* ---- a record of layout 2 (the band, no DJ filter, twelve ratios): 3068 bytes, as that firmware saved it ---- */
    {
        static store_values_v27_t taken;
        static store_record_v4_t old;           /* the layout's own shape: its play voices have 9 knobs and 11 amounts */
        static const uint8_t twelve[12][2] = { { 1, 32 }, { 1, 16 }, { 1, 8 }, { 1, 4 }, { 1, 3 }, { 1, 2 }, { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 8, 1 }, { 16, 1 } };
        uint32_t l, same_ratio = 1;
        memset(&old, 0, sizeof old);
        old.values.play[2].knob[PLAY_LP] = 55;
        old.values.play[0].bank_amount[PLAY_BANKED_HP][3] = 44;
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
        take27(&slots[0], &taken);
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            same_ratio &= drone_bank_times[taken.bank[l][DRONE_BANK_RATIO]] == twelve[l][0] && drone_bank_beats[taken.bank[l][DRONE_BANK_RATIO]] == twelve[l][1];
        check("its values are taken as they were, the band too", taken.play[2].knob[PLAY_LP] == 55 && taken.play[0].bank_amount[PLAY_BANKED_HP][3] == 44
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
        static store_values_v27_t taken;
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
        take27(&slots[0], &taken);
        check("its values are taken as they were, the DJ filter too", taken.tempo == 150 && taken.dj[DRONE_DJ_KNOB_FILTER] == 20
              && taken.dj[DRONE_DJ_KNOB_LOW_RES] == 33 && taken.play[1].knob[PLAY_TONE] == 17);
        check("the mutes it did not have: as a first start, voice 1 heard and the others muted; RING and BRIGHT at their start", taken.muted == MIXER_MUTED_FRESH && DRONE_VOICES == 5u
              && taken.play[0].knob[PLAY_RING] == 78 && taken.play[0].knob[PLAY_BRIGHT] == 79);
        old.values.tempo = 151;
        memcpy(&slots[0], &old, STORE_RECORD_V3);
        check("changed after its seal: left", !store_valid(&slots[0]));
    }

    /* ---- a record of layout 4 (the mutes; V0.38 and after, no RING and BRIGHT): RING 78 and BRIGHT 79, no amounts on them, all else as saved ---- */
    {
        static store_values_v27_t taken;
        static store_record_v4_t old;
        uint32_t v, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[0].freq = 5376;
        old.values.play[1].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[1].knob[PLAY_TONE] = 33;
        old.values.play[1].knob[PLAY_LP] = 101;
        old.values.play[2].old_kind = STORE_V15_THROUGH;
        old.values.play[2].dis_to[1] = DRONE_TO_PITCH;
        old.values.play[2].bank_amount[PLAY_BANKED_TONE][4] = 45;
        old.values.play[2].bank_amount[PLAY_BANKED_LP][11] = -77;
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
        take27(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_RING] == 78 && taken.play[v].knob[PLAY_BRIGHT] == 79 && taken.play[v].knob[PLAY_BOUNCE] == 51;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_RING][l] && !taken.play[v].bank_amount[PLAY_BANKED_BRIGHT][l] && !taken.play[v].bank_amount[PLAY_BANKED_BOUNCE][l];
        }
        check("a layout 4 record: RING 78 and BRIGHT 79 for each voice, with no LFO on them", start_ok && none_ok);
        check("and all the rest as it was saved: the voices, the mixer, the tempo, the DJ filter, the mutes, the bank's cables",
              taken.play[0].freq == 5376 && taken.play[4].knob[PLAY_STYLE] == STYLE_BOW && taken.play[4].knob[PLAY_TONE] == 33
              && taken.play[4].knob[PLAY_LP] == 101 && taken.play[2].bow_source == DRONE_LOOP_SELF && taken.play[2].dis_to[1] == DRONE_TO_PITCH
              && taken.play[2].bank_amount[PLAY_BANKED_TONE][4] == 45 && taken.play[2].bank_amount[PLAY_BANKED_LP][11] == -77
              && taken.mixer[4].value[0] == mixer_level_place(66) && taken.tempo == 99 && taken.dj[DRONE_DJ_KNOB_FILTER] == 30
              && taken.bank_amount[3][1][2] == -9);
        check("a layout 4 record's BOW, on OP2, swaps with OP5, which the record did not have: its channel and its mute go with it (OP2 was heard, OP5 is a new muted voice), and OP2 is a FLOOR",
              taken.play[1].knob[PLAY_STYLE] == STYLE_FLOOR && taken.mixer[1].value[0] == mixer_channel_new().value[0] && taken.muted == (0x04 | 1u << 1 | 1u << 3));
        old.values.tempo = 100;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 5 (RING and BRIGHT; no BOUNCE): BOUNCE 51 and no amount on it, a saved PRESS as it is, all else as saved ---- */
    {
        static store_values_v27_t taken;
        static store_record_v5_t old;
        uint32_t v, l, start_ok = 1, none_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[1].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[1].knob[PLAY_TONE] = 20;               /* PRESS: the air since layout 6, as saved: layout 5 was never released */
        old.values.play[1].knob[PLAY_RING] = 12;
        old.values.play[1].knob[PLAY_BRIGHT] = 120;
        old.values.play[2].old_kind = STORE_V15_THROUGH;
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
        take27(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_BOUNCE] == 51 && taken.play[v].knob[PLAY_STRUCTURE] == 64 && taken.play[v].knob[PLAY_SYMPA] == 0 && taken.play[v].knob[PLAY_TUNE] == 64;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_BOUNCE][l] && !taken.play[v].bank_amount[PLAY_BANKED_STRUCTURE][l]
                           && !taken.play[v].bank_amount[PLAY_BANKED_SYMPA][l] && !taken.play[v].bank_amount[PLAY_BANKED_TUNE][l];
        }
        check("a layout 5 record: BOUNCE 51 (40 %) and STRUCTURE 64 for each voice, with no LFO on them", start_ok && none_ok);
        check("and all the rest as it was saved, a PRESS (TONE) of 20 as it is: RING, BRIGHT, their amounts, the mixer, the tempo, the mutes, the bank's cables",
              taken.play[4].knob[PLAY_STYLE] == STYLE_BOW && taken.play[4].knob[PLAY_TONE] == 20 && taken.play[4].knob[PLAY_RING] == 12
              && taken.play[4].knob[PLAY_BRIGHT] == 120 && taken.play[2].bow_source == DRONE_LOOP_SELF
              && taken.play[2].bank_amount[PLAY_BANKED_RING][5] == -60 && taken.play[2].bank_amount[PLAY_BANKED_BRIGHT][11] == 100
              && taken.mixer[4].value[0] == mixer_level_place(66) && taken.tempo == 99 && taken.muted == (0x03 | NEW_MUTED) && taken.bank_amount[3][1][2] == -9 && taken.play[1].knob[PLAY_STYLE] == STYLE_FLOOR);
        old.values.tempo = 100;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 6 (BOUNCE; no STRUCTURE): STRUCTURE 64 and no amount on it, all else as saved ---- */
    {
        static store_values_v27_t taken;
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
        take27(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_STRUCTURE] == 64 && taken.play[v].knob[PLAY_SYMPA] == 0 && taken.play[v].knob[PLAY_TUNE] == 64;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_STRUCTURE][l] && !taken.play[v].bank_amount[PLAY_BANKED_SYMPA][l] && !taken.play[v].bank_amount[PLAY_BANKED_TUNE][l];
        }
        check("a layout 6 record: STRUCTURE 64 (in tune), SYMPA 0 and TUNE 64 for each voice, with no LFO on them", start_ok && none_ok);
        check("and all the rest as it was saved: BOUNCE, RING, BRIGHT, their amounts, the mutes, the tempo",
              taken.play[1].knob[PLAY_RING] == 12 && taken.play[1].knob[PLAY_BRIGHT] == 120 && taken.play[1].knob[PLAY_BOUNCE] == 99
              && taken.play[2].bank_amount[PLAY_BANKED_RING][5] == -60 && taken.play[2].bank_amount[PLAY_BANKED_BRIGHT][11] == 100
              && taken.play[2].bank_amount[PLAY_BANKED_BOUNCE][3] == -45 && taken.muted == (0x03 | NEW_MUTED) && taken.tempo == 77);
        old.values.tempo = 78;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 7 (STRUCTURE; no SYMPA, no TUNE): SYMPA 0 and TUNE 64, no amount on them, all else as saved ---- */
    {
        static store_values_v27_t taken;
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
        take27(&slots[1], &taken);
        for (v = 0; v < DRONE_VOICES; v++) {
            start_ok &= taken.play[v].knob[PLAY_SYMPA] == 0 && taken.play[v].knob[PLAY_TUNE] == 64;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                none_ok &= !taken.play[v].bank_amount[PLAY_BANKED_SYMPA][l] && !taken.play[v].bank_amount[PLAY_BANKED_TUNE][l];
        }
        check("a layout 7 record: SYMPA 0 and TUNE 64 for each voice, with no LFO on them", start_ok && none_ok);
        check("and the global key at C major, mode 1, though the memory held something else", taken.root == 0 && taken.scale == DRONE_SCALE_MAJOR && taken.mode == 1);
        check("and all the rest as it was saved: STRUCTURE, its amount, BOUNCE's, RING, the mutes, the tempo", taken.play[1].knob[PLAY_RING] == 12
              && taken.play[1].knob[PLAY_STRUCTURE] == 127 && taken.play[2].knob[PLAY_STRUCTURE] == 3 && taken.play[2].bank_amount[PLAY_BANKED_BOUNCE][3] == -45
              && taken.play[2].bank_amount[PLAY_BANKED_STRUCTURE][7] == 38 && taken.muted == (0x03 | NEW_MUTED) && taken.tempo == 77);
        old.values.tempo = 78;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 8 (SYMPA and CHORD; no key): TUNE 64 in the place of its CHORD (a chord of a list of eight is nothing on TUNE's 0 .. 127), no amount on it; SYMPA 0
     * (it has no knob since layout 10), no amount on it; the global key at C major, mode 1; all else as saved ---- */
    {
        static store_values_v27_t taken;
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
        take27(&slots[1], &taken);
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
              && taken.muted == (0x03 | NEW_MUTED) && taken.tempo == 77 && taken.tempo_amount[5] == -20);
        old.values.tempo = 78;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 9 (SYMPA, TUNE and the key; no loop): SYMPA 0 and TUNE 64 with no amount on them (no knob holds them since layout 10: the sympathetic strings
     * are off), the loop at its start (FEEDBACK 0: off) with no amount on it; all else as saved ---- */
    {
        static store_values_v27_t taken;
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
        take27(&slots[1], &taken);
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
              && taken.play[2].dis[1] == 70 && taken.mixer[2].value[0] == mixer_level_place(77) && taken.muted == (0x03 | NEW_MUTED) && taken.tempo == 77
              && taken.root == 9 && taken.scale == DRONE_SCALE_MELODIC && taken.mode == 6);
        old.values.tempo = 78;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }

    /* ---- a record of layout 10 (a BOW's loop; no SOURCE knobs) keeps the loop and its amounts, with STRUCTURE, BOUNCE, RING and BRIGHT, and the global key; the four SOURCE
     * knobs of RUNGLER, METAL and FORMULA come at their start, with no LFO on them ---- */
    {
        static store_values_v27_t taken;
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
        take27(&slots[0], &taken);
        check("a layout 10 record keeps the loop's five knobs and the amounts onto them, with STRUCTURE, BOUNCE, RING, BRIGHT, their amounts and the mutes",
              taken.play[1].knob[PLAY_FEEDBACK] == 96 && taken.play[1].knob[PLAY_COMB] == 101 && taken.play[4].knob[PLAY_COMB_FREQ] == 13
              && taken.play[4].knob[PLAY_CUTOFF] == 60 && taken.play[0].knob[PLAY_RESONANCE] == 31 && taken.play[4].knob[PLAY_STYLE] == STYLE_BOW
              && taken.play[4].bank_amount[PLAY_BANKED_FEEDBACK][4] == 38 && taken.play[0].bank_amount[PLAY_BANKED_COMB][11] == -40
              && taken.play[1].bank_amount[PLAY_BANKED_COMB_FREQ][0] == 7 && taken.play[1].bank_amount[PLAY_BANKED_CUTOFF][6] == -100
              && taken.play[4].bank_amount[PLAY_BANKED_RESONANCE][11] == 100
              && taken.play[1].knob[PLAY_RING] == 12 && taken.play[1].knob[PLAY_BRIGHT] == 120 && taken.play[1].knob[PLAY_BOUNCE] == 99
              && taken.play[1].knob[PLAY_STRUCTURE] == 127 && taken.play[4].bank_amount[PLAY_BANKED_STRUCTURE][7] == 38 && taken.muted == (0x03 | 1u << 3 | 1u << 2));
        check("its BOW, on OP3, swapped with OP5, which the record did not have: OP3 is a FLOOR, a new voice, and the mutes of the two went with them", taken.play[2].knob[PLAY_STYLE] == STYLE_FLOOR);
        check("and all after the voices as saved: the disruptors, the mixer, the tempo, the key (ROOT A, MELODIC MINOR, mode 6)", taken.play[0].dis[2] == 66
              && taken.mixer[1].value[0] == mixer_level_place(55) && taken.tempo == 141 && taken.root == 9 && taken.scale == DRONE_SCALE_MELODIC && taken.mode == 6);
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

    /* ---- a record of layout 11 (the four SOURCE knobs; no kick): the size it was, all of it as saved, the kick at its start, OP4 and OP5 as at a start, muted ---- */
    {
        static store_values_v27_t taken;
        static store_record_v12_t old;          /* layout 11's values are all of layout 12's before the kick */
        uint32_t k, l;
        int start_ok = 1;
        memset(&old, 0, sizeof old);
        old.values.play[0].knob[PLAY_SOURCE1] = 3;
        old.values.play[1].knob[PLAY_SOURCE2] = 127;
        old.values.play[2].knob[PLAY_SOURCE3] = 70;
        old.values.play[2].knob[PLAY_SOURCE4] = 11;
        old.values.play[2].knob[PLAY_STYLE] = STYLE_FORMULA;
        old.values.play[0].bank_amount[PLAY_BANKED_SOURCE1][11] = -100;
        old.values.play[1].bank_amount[PLAY_BANKED_SOURCE4][0] = 100;
        old.values.play[1].knob[PLAY_FEEDBACK] = 96;
        old.values.play[2].bank_amount[PLAY_BANKED_RESONANCE][11] = 100;
        old.values.mixer[2].value[MIXER_PAN] = 20;
        old.values.muted = 0x03 | 1u << MIXER_KICK;        /* the kick's bit: none in layout 11, and none taken */
        old.values.root = 9;
        old.values.kick[DRONE_KICK_BODY] = 99;             /* what follows layout 11's values in the sector: not its */
        old.values.kick_mixer.value[MIXER_LEVEL] = 1;
        old.magic = STORE_MAGIC;
        old.layout = 11;
        old.count = 9;
        old.check = store_crc(&old, STORE_RECORD_V11);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        memset(&taken, 0, sizeof taken);
        take27(&slots[0], &taken);
        for (k = 0; k < STORE_KICK_KNOBS; k++) {      /* each knob at its start, on its place */
            start_ok &= taken.kick[store_kick_place_of(k)] == drone_kick_spec[k].start;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                start_ok &= !taken.kick_amount[store_kick_place_of(k)][l];
        }
        check("a record of layout 11 is a saved one: 3656 bytes, as that firmware's store_record_t was (measured on ec7a535)",
              STORE_RECORD_V11 == 3656u && store_size(11) == 3656u && store_valid(&slots[0]) && sizeof(store_record_t) > STORE_RECORD_V11);
        check("the kick it did not have: MODs 64, no high-pass and the low-pass open (the starts, not a conversion of the FILTER's), DRIVE 0, no resonance, no LFO, its channel as a voice's at the start, not muted",
              start_ok && taken.kick[store_kick_place_of(DRONE_KICK_HP)] == 0 && taken.kick[store_kick_place_of(DRONE_KICK_LP)] == 127 && taken.kick[store_kick_place_of(DRONE_KICK_BODY)] == 64
              && taken.kick[store_kick_place_of(DRONE_KICK_DRIVE)] == 0
              && taken.kick_mixer.value[MIXER_LEVEL] == mixer_spec[MIXER_LEVEL].start
              && taken.kick_mixer.value[MIXER_PAN] == MIXER_PAN_CENTRE && !taken.kick_mixer.post && !(taken.muted >> MIXER_KICK & 1u));
        check("and its sequencer at its start, HITS 0: silent, as a kick that no LFO hit", seq_from_before(&taken, 0));
        check("a layout 11 record: the four SOURCE knobs, their amounts and the style, with the loop, its amounts, the mixer, the mutes and the key",
              taken.play[0].knob[PLAY_SOURCE1] == 3 && taken.play[1].knob[PLAY_SOURCE2] == 127 && taken.play[2].knob[PLAY_SOURCE3] == 70
              && taken.play[2].knob[PLAY_SOURCE4] == 11 && taken.play[2].knob[PLAY_STYLE] == STYLE_FORMULA
              && taken.play[0].bank_amount[PLAY_BANKED_SOURCE1][11] == -100 && taken.play[1].bank_amount[PLAY_BANKED_SOURCE4][0] == 100
              && taken.play[1].knob[PLAY_FEEDBACK] == 96 && taken.play[2].bank_amount[PLAY_BANKED_RESONANCE][11] == 100 && taken.mixer[2].value[MIXER_PAN] == 20
              && taken.muted == (0x03 | NEW_MUTED) && taken.root == 9);
        check("and OP4 and OP5, which it did not have: each as at a start (its style, its frequency, its knobs, no LFO), its channel as at a start, muted",
              new_voices_at_start(&taken));
    }
    /* ---- a record of layout 12 (the kick; three voices): the size it was, its three voices, the kick and all the rest as saved; OP4 and OP5 as at a start, muted ---- */
    {
        static store_values_v27_t taken;
        static store_record_v12_t old;
        memset(&old, 0, sizeof old);
        old.values.kick[store_kick_place_of(DRONE_KICK_CLICK)] = 3;
        old.values.kick[STORE_KICK_FILTER_PLACE] = 128;
        old.values.kick[store_kick_place_of(DRONE_KICK_LPQ)] = 127;
        old.values.kick_amount[store_kick_place_of(DRONE_KICK_LPQ)][2] = 33;
        old.values.kick[store_kick_place_of(DRONE_KICK_DRIVE)] = 127;
        old.values.kick_hit_lfo = 12;
        old.values.kick_amount[STORE_KICK_RUMBLE_PLACE][11] = -100;
        old.values.kick_amount[store_kick_place_of(DRONE_KICK_HPQ)][0] = 55;
        old.values.kick_mixer.value[MIXER_PAN] = 10;
        old.values.kick_mixer.value[MIXER_SEND_REVERB] = 120;
        old.values.kick_mixer.post = 1;
        old.values.muted = 0x01 | 1u << MIXER_KICK;
        old.values.play[2].knob[PLAY_SOURCE4] = 11;
        old.values.play[0].freq = 4000;
        old.values.mixer[1].value[MIXER_SEND_DELAY] = 99;
        old.values.mixer[2].post = 1;
        old.values.tempo = 133;
        old.values.dj[DRONE_DJ_KNOB_HIGH_RES] = 44;
        old.values.bank_amount[11][DRONE_BANK_TO_RAND][0] = -7;
        old.values.scale = DRONE_SCALE_MELODIC;
        old.magic = STORE_MAGIC;
        old.layout = 12;
        old.count = 4;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        memset(&taken, 0, sizeof taken);
        check("a record of layout 12 is a saved one: 3768 bytes, as that firmware's store_record_t was (measured on 74d0c82)",
              sizeof old == 3768u && store_size(12) == 3768u && store_valid(&slots[1]) && store_newest(slots) == 1);
        take27(&slots[1], &taken);
        check("a layout 12 record: the kick's knobs (its FILTER 128 is HP 127 with the low-pass open, its LPQ and its amounts kept, its rumble gone), channel and mute, with its three voices, their channels and all the rest as saved",
              taken.kick[store_kick_place_of(DRONE_KICK_CLICK)] == 3 && taken.kick[store_kick_place_of(DRONE_KICK_HP)] == 127
              && taken.kick[store_kick_place_of(DRONE_KICK_LP)] == 127 && !taken.kick_amount[store_kick_place_of(DRONE_KICK_LP)][11]
              && taken.kick[store_kick_place_of(DRONE_KICK_LPQ)] == 127 && taken.kick_amount[store_kick_place_of(DRONE_KICK_LPQ)][2] == 33
              && taken.kick[store_kick_place_of(DRONE_KICK_DRIVE)] == 127
              && taken.kick_amount[store_kick_place_of(DRONE_KICK_HPQ)][0] == 55 && taken.kick_mixer.value[MIXER_PAN] == 10
              && taken.kick_mixer.value[MIXER_SEND_REVERB] == mixer_send_place(120) && taken.kick_mixer.post == 1 && taken.muted == (0x01 | NEW_MUTED | 1u << MIXER_KICK)
              && taken.play[2].knob[PLAY_SOURCE4] == 11 && taken.play[0].freq == 4000 && taken.mixer[1].value[MIXER_SEND_DELAY] == mixer_send_place(99) && taken.mixer[2].post == 1
              && taken.tempo == 133 && taken.dj[DRONE_DJ_KNOB_HIGH_RES] == 44 && taken.bank_amount[11][DRONE_BANK_TO_RAND][0] == -7
              && taken.scale == DRONE_SCALE_MELODIC);
        check("and OP4 and OP5, which it did not have: each as at a start, its channel as at a start, muted", new_voices_at_start(&taken));
        check("and no duck: every amount 0, its four values at their start", duck_at_start(&taken));
        check("and its TRIG on LFO 12: the sequencer at its start with HITS 4, four on the floor", seq_from_before(&taken, 4));
        old.values.tempo = 134;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }
    /* ---- a record of layout 13 (five voices, no duck): the values packed as they were, before the duck's bytes; the duck is off, at its start ---- */
    {
        static store_values_v27_t was, expected, taken;
        static store_record_t old;
        uint32_t size;
        real_values(&was);
        was.mixer[2].value[MIXER_PAN] = 17;
        was.kick_mixer.post = 1;
        was.tempo = 141;
        was.duck_amount[1] = 90;                        /* what layout 13 held in these bytes: nothing, the padding of its values (zero); here set, so that a take that kept them shows */
        was.duck[DRONE_DUCK_HOLD] = 77;
        was.kick_hit_lfo = 1;                           /* its kick hit by LFO 1 */
        kick_filter_in_the_middle(&was, &expected);
        as_curve_27(&expected);                         /* its mixer on the curve (T-032 part 1) */
        memset(&old, 0, sizeof old);
        size = store_pack(&was, STORE_VALUES_V13, old.values, sizeof old.values);
        old.magic = STORE_MAGIC;
        old.layout = 13;
        old.count = 5;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        check("a record of layout 13 is a saved one, as long as this layout's", size > 0 && store_size(13) == sizeof(store_record_t) && store_valid(&slots[0]) && store_newest(slots) == 0
              && STORE_VALUES_V13 == 2u * ((offsetof(store_values_v27_t, duck_amount) + 1u) / 2u));
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[0], &taken);
        check("its values as saved: the channels, the tempo, the kick's channel, the mutes", taken.mixer[2].value[MIXER_PAN] == 17 && taken.kick_mixer.post == 1 && taken.tempo == 141
              && taken.muted == was.muted && !memcmp(&taken, &expected, offsetof(store_values_v27_t, kick_hit_lfo))
              && !memcmp(&taken.kick_amount, &expected.kick_amount, offsetof(store_values_v27_t, duck_amount) - offsetof(store_values_v27_t, kick_amount)));
        check("and no duck: every voice's amount 0, its four values at their start", duck_at_start(&taken));
        check("and its TRIG on LFO 1: the sequencer at its start with HITS 4", seq_from_before(&taken, 4));
        old.values[3] ^= 1u;
        memcpy(&slots[0], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[0]));
    }
    /* ---- a record of layout 14 (the duck; the kick hit by a TRIG LFO or by hand): the values packed as they were, before the sequencer's bytes. The sequencer is at its
     * start, with HITS 4 when the kick had a TRIG LFO (1 .. 12) and HITS 0 when it had none; all else as saved ---- */
    {
        static store_values_v27_t was, expected, taken;
        static store_record_t old;
        static const uint8_t trig[] = { 3, 0, 12, 13 }, hits[] = { 4, 0, 4, 0 };      /* 13: no LFO, a byte that is not ours */
        uint32_t size = 0, t;
        int ok = 1, as_saved = 1;
        for (t = 0; t < sizeof trig; t++) {
            real_values(&was);
            was.mixer[2].value[MIXER_PAN] = 17;
            was.duck_amount[3] = 90;
            was.duck[DRONE_DUCK_HOLD] = 77;
            was.tempo = 141;
            was.kick_hit_lfo = trig[t];
            was.kick_seq[STORE_V29_GATE] = 99;          /* what layout 14 held in these bytes: nothing (the padding of its values, then none); here set, so that a take that kept them shows */
            was.kick_seq_amount[STORE_V29_HITS][2] = 50;
            kick_filter_in_the_middle(&was, &expected);
            as_curve_27(&expected);                     /* its mixer on the curve (T-032 part 1) */
            memset(&old, 0, sizeof old);
            size = store_pack(&was, STORE_VALUES_V14, old.values, sizeof old.values);
            old.magic = STORE_MAGIC;
            old.layout = 14;
            old.count = 6;
            old.check = store_crc(&old, sizeof old);
            memset(slots, 0xFF, sizeof slots);
            memcpy(&slots[1], &old, sizeof old);
            ok &= size > 0 && store_size(14) == sizeof(store_record_t) && store_valid(&slots[1]) && store_newest(slots) == 1;
            memset(&taken, 0x55, sizeof taken);
            take27(&slots[1], &taken);
            as_saved &= taken.mixer[2].value[MIXER_PAN] == 17 && taken.duck_amount[3] == 90 && taken.duck[DRONE_DUCK_HOLD] == 77 && taken.tempo == 141
                        && !memcmp(&taken, &expected, offsetof(store_values_v27_t, kick_hit_lfo))
                        && !memcmp(&taken.kick_amount, &expected.kick_amount, offsetof(store_values_v27_t, kick_seq) - offsetof(store_values_v27_t, kick_amount));
            check(t == 0 ? "a layout 14 record with TRIG on LFO 3: the sequencer at its start, HITS 4"
                  : t == 1 ? "with TRIG OFF: HITS 0" : t == 2 ? "with TRIG on LFO 12: HITS 4" : "with a TRIG byte past LFO 12 (not a record of ours): HITS 0",
                  seq_from_before(&taken, hits[t]));
        }
        check("a record of layout 14 is a saved one, as long as this layout's", ok && STORE_VALUES_V14 == 2u * ((offsetof(store_values_v27_t, kick_seq) + 1u) / 2u));
        check("and all its values before the sequencer as saved: the channels, the duck, the tempo, the kick", as_saved);
        old.values[3] ^= 1u;
        memcpy(&slots[1], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[1]));
    }
    /* ---- a record of layout 15 (the link between voices, its kinds, OWN): the link stays only as a BOW's SOURCE. A BOW whose link was THROUGH and open (its LINK above 0, or an LFO on
     * it) takes the voice before it as its SOURCE, with its LINK as its FEEDBACK and the LFO amounts with it; every other voice has SOURCE SELF and its FEEDBACK as saved; LINK and OWN
     * at their start in every case. Then the style rule: the BOW is OP5's, so the link is told on OP5 here (the others of OP1 to OP4 are FLOORs, with SOURCE SELF) ---- */
    {
        static store_values_v27_t was, taken;
        static store_record_t old;
        uint32_t v, l, k, others_ok = 1, reset_ok = 1;
        real_values(&was);
        was.tempo = 141;
        was.kick_seq[STORE_V29_HITS] = 9;               /* layout 15 has the sequencer: the take must keep it (it is not a layout before 15), in layout 30's law */
        was.kick_seq_amount[STORE_V29_HITS][4] = -50;
        was.kick_seq_amount[STORE_V29_SPREAD][5] = -50;
        was.duck_amount[2] = 44;
        was.play[4].knob[PLAY_STYLE] = STYLE_BOW;       /* OP5: THROUGH, LINK 80, an LFO on LINK, a FEEDBACK of its own and an LFO on it */
        was.play[4].bow_source = STORE_V15_THROUGH;
        was.play[4].knob[PLAY_LINK] = 80;
        was.play[4].bank_amount[PLAY_BANKED_LINK][3] = 40;
        was.play[4].bank_amount[PLAY_BANKED_LINK][9] = -25;
        was.play[4].knob[PLAY_FEEDBACK] = 20;
        was.play[4].bank_amount[PLAY_BANKED_FEEDBACK][5] = 7;
        for (v = 0; v < 4u; v++) {                      /* OP1 to OP4: FLOORs here; THROUGH with LINK and FM with LINK: no link on a voice that is no BOW, SOURCE SELF, FEEDBACK as saved */
            was.play[v].knob[PLAY_STYLE] = STYLE_FLOOR;
            was.play[v].bow_source = v & 1u ? OLD_FM : STORE_V15_THROUGH;
            was.play[v].knob[PLAY_LINK] = (uint8_t)(70 + v);
            was.play[v].knob[PLAY_FEEDBACK] = (uint8_t)(61 + v);
            was.play[v].bank_amount[PLAY_BANKED_FEEDBACK][2] = 12;
        }
        for (v = 0; v < DRONE_VOICES; v++) {
            was.play[v].knob[PLAY_OWN] = (uint8_t)(10 + v);
            was.play[v].bank_amount[PLAY_BANKED_OWN][v] = (int8_t)(20 + v);
        }
        seal_old(&old, &was, 5, 15);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        check("a record of layout 15 is a saved one, as long as this layout's", store_size(15) == sizeof(store_record_t) && store_valid(&slots[0]) && store_newest(slots) == 0);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[0], &taken);
        check("a BOW that was THROUGH with LINK 80 and an LFO on it, OP5: SOURCE OP4 (the voice before it), FEEDBACK 80, the LFO amounts on LINK now on FEEDBACK (its own are gone)",
              taken.play[4].bow_source == 4 && taken.play[4].knob[PLAY_FEEDBACK] == 80 && taken.play[4].bank_amount[PLAY_BANKED_FEEDBACK][3] == 40
              && taken.play[4].bank_amount[PLAY_BANKED_FEEDBACK][9] == -25 && taken.play[4].bank_amount[PLAY_BANKED_FEEDBACK][5] == 0 && taken.play[4].knob[PLAY_STYLE] == STYLE_BOW);
        check("OP1 to OP4, no BOW, THROUGH or FM with a LINK: no link, SOURCE SELF, FEEDBACK and its amounts as saved",
              taken.play[0].bow_source == DRONE_LOOP_SELF && taken.play[0].knob[PLAY_FEEDBACK] == 61 && taken.play[1].bow_source == DRONE_LOOP_SELF && taken.play[1].knob[PLAY_FEEDBACK] == 62
              && taken.play[2].bow_source == DRONE_LOOP_SELF && taken.play[3].bow_source == DRONE_LOOP_SELF && taken.play[3].bank_amount[PLAY_BANKED_FEEDBACK][2] == 12);
        for (v = 0; v < DRONE_VOICES; v++) {
            reset_ok &= taken.play[v].knob[PLAY_LINK] == play_knob_spec[PLAY_LINK].start && taken.play[v].knob[PLAY_OWN] == play_knob_spec[PLAY_OWN].start;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                reset_ok &= taken.play[v].bank_amount[PLAY_BANKED_LINK][l] == 0 && taken.play[v].bank_amount[PLAY_BANKED_OWN][l] == 0;
        }
        check("LINK and OWN at their start, and the LFOs on them 0, on every voice", reset_ok && play_knob_spec[PLAY_LINK].start == 0 && play_knob_spec[PLAY_OWN].start == 127);
        check("the sequencer and the duck of a layout 15 record stay as saved: HITS 9, the cable onto HITS scaled to its longer travel (-50 x 16 / 64), SPREAD's gone",
              taken.kick_seq[KICKSEQ_HITS] == 9 && taken.kick_seq_amount[KICKSEQ_HITS][4] == -13 && !taken.kick_seq_amount[KICKSEQ_HITS][5] && !taken.kick_seq_amount[KICKSEQ_SHAPE][5]
              && taken.duck_amount[2] == 44 && taken.tempo == 141);
        for (v = 0; v < DRONE_VOICES; v++)              /* all else of the voices as saved: the style, the frequency, the other knobs and amounts */
            others_ok &= taken.play[v].freq == was.play[v].freq && taken.play[v].knob[PLAY_STYLE] == (v == DRONE_STRING_VOICE ? STYLE_BOW : STYLE_FLOOR)
                         && !memcmp(taken.play[v].dis, was.play[v].dis, sizeof taken.play[v].dis);
        for (k = 0; k < PLAY_NKNOB; k++)
            others_ok &= k == PLAY_LINK || k == PLAY_OWN || k == PLAY_FEEDBACK || taken.play[3].knob[k] == (k == PLAY_SPEED || k == PLAY_GRIT ? PLAY_KNOB_MIDDLE : was.play[3].knob[k]);       /* an old FLOOR's SPEED and GRIT: at their start */
        check("and all else of the voices as saved, but a FLOOR's SPEED and GRIT, at their start", others_ok);
        was.play[4].knob[PLAY_LINK] = 0;                /* OP5: THROUGH, LINK 0 and an LFO on it: still a link, FEEDBACK 0 and the amount on FEEDBACK */
        was.play[4].bank_amount[PLAY_BANKED_LINK][3] = 0;
        was.play[4].bank_amount[PLAY_BANKED_LINK][9] = -100;
        seal_old(&old, &was, 5, 15);
        memcpy(&slots[0], &old, sizeof old);
        take27(&slots[0], &taken);
        check("OP5, THROUGH, LINK 0 with an LFO on it: still a link, SOURCE OP4, FEEDBACK 0 and the amount on FEEDBACK",
              taken.play[4].bow_source == 4 && taken.play[4].knob[PLAY_FEEDBACK] == 0 && taken.play[4].bank_amount[PLAY_BANKED_FEEDBACK][9] == -100);
        was.play[4].bank_amount[PLAY_BANKED_LINK][9] = 0;       /* LINK 0 and no LFO: no link, FEEDBACK as saved */
        seal_old(&old, &was, 5, 15);
        memcpy(&slots[0], &old, sizeof old);
        take27(&slots[0], &taken);
        check("OP5, THROUGH, LINK 0 and no LFO: no link, SOURCE SELF, FEEDBACK as saved", taken.play[4].bow_source == DRONE_LOOP_SELF && taken.play[4].knob[PLAY_FEEDBACK] == 20);
        was.play[4].bow_source = OLD_FM;                /* FM, LINK 99: not a THROUGH link */
        was.play[4].knob[PLAY_LINK] = 99;
        seal_old(&old, &was, 5, 15);
        memcpy(&slots[0], &old, sizeof old);
        take27(&slots[0], &taken);
        check("OP5, FM and LINK 99: not a THROUGH link, SOURCE SELF, FEEDBACK as saved", taken.play[4].bow_source == DRONE_LOOP_SELF && taken.play[4].knob[PLAY_FEEDBACK] == 20);
        old.values[3] ^= 1u;
        memcpy(&slots[0], &old, sizeof old);
        check("changed after its seal: left", !store_valid(&slots[0]));
    }
    /* ---- a record of before layout 15 is a layout 15 voice first (the older steps), then the same: a BOW that was THROUGH and open takes the voice before it ---- */
    {
        static store_values_v27_t taken;
        static store_record_v4_t old;
        memset(&old, 0, sizeof old);
        old.values.play[0].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[0].old_kind = STORE_V15_THROUGH;
        old.values.play[0].knob[PLAY_LINK] = 90;
        old.values.play[1].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[1].old_kind = STORE_V15_THROUGH;                 /* LINK 0, no LFO: no link */
        old.values.play[2].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[2].old_kind = STORE_V15_THROUGH;
        old.values.play[2].bank_amount[PLAY_BANKED_LINK][6] = 60;
        old.values.play[2].knob[PLAY_OWN] = 3;
        old.magic = STORE_MAGIC;
        old.layout = 4;
        old.count = 50;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[1], &taken);
        check("a layout 4 record, BOW voices that were THROUGH: the link is made first (OP1 takes OP5 with FEEDBACK 90, OP3 takes OP2 with the LFO amount on FEEDBACK, LINK and OWN at their start), then the rule:"
              " OP1's BOW swaps with OP5, which the record had not (so its SOURCE, OP5, is the voice that went to OP1: OP1), OP2 and OP3 are FLOORs with SOURCE SELF and their FEEDBACK as it was made",
              taken.play[4].knob[PLAY_STYLE] == STYLE_BOW && taken.play[4].bow_source == 1 && taken.play[4].knob[PLAY_FEEDBACK] == 90 && taken.play[4].knob[PLAY_LINK] == 0
              && taken.play[0].knob[PLAY_STYLE] == STYLE_FLOOR && taken.play[0].bow_source == DRONE_LOOP_SELF && taken.play[0].freq == play_freq_at_start[4]
              && taken.play[1].knob[PLAY_STYLE] == STYLE_FLOOR && taken.play[1].bow_source == DRONE_LOOP_SELF && taken.play[1].knob[PLAY_FEEDBACK] == 0
              && taken.play[2].knob[PLAY_STYLE] == STYLE_FLOOR && taken.play[2].bow_source == DRONE_LOOP_SELF && taken.play[2].bank_amount[PLAY_BANKED_FEEDBACK][6] == 60
              && taken.play[2].knob[PLAY_OWN] == 127 && taken.play[2].bank_amount[PLAY_BANKED_LINK][6] == 0 && taken.play[3].bow_source == DRONE_LOOP_SELF);
    }
    {   /* layout 16: a BOW's SOURCE is saved and comes back as it was, through the record */
        static store_values_v27_t taken;
        int ok = 1;
        real_values(&values_in);
        values_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
        values_in.play[DRONE_STRING_VOICE].bow_source = 3;
        seal28(&slots[0], &values_in, 4);
        take27(&slots[0], &taken);
        ok &= taken.play[DRONE_STRING_VOICE].bow_source == 3u;
        check("layout 20: OP5's SOURCE comes back as saved, and nothing of a record of this layout is taken as a link", ok && !memcmp(&values_in, &taken, sizeof taken));
    }
    /* ---- the style rule (store_styles_by_rule): OP5 is the BOW and no other voice is. A record of layout 16 (the bytes of this layout), or a record of this layout that broke the rule, is put right ---- */
    {
        static store_values_v27_t was, taken;
        static store_record_t old;
        uint32_t v, l, k, ok;
        real_values(&was);
        for (v = 0; v < DRONE_VOICES; v++) {
            was.play[v].knob[PLAY_STYLE] = (uint8_t)(v == 2 ? STYLE_BOW : v == 4 ? STYLE_TIDE : STYLE_REED + v % 2);
            was.play[v].knob[PLAY_TONE] = (uint8_t)(10 + v);
            was.play[v].bow_source = (uint8_t)(v + 1u);                 /* v names the voice after... */
            was.mixer[v].value[MIXER_PAN] = (uint8_t)(30 + v);
            was.duck_amount[v] = (uint8_t)(50 + v);
        }
        was.play[0].bow_source = 2;                                     /* OP1 names OP2 */
        was.play[1].bow_source = 5;                                     /* OP2 names OP5 */
        was.play[2].bow_source = 5;                                     /* the BOW (OP3) names OP5 */
        was.play[3].bow_source = 3;                                     /* OP4 names the BOW, OP3 */
        was.play[4].bow_source = 1;                                     /* OP5 names OP1 */
        was.muted = 0x04 | 1u << MIXER_KICK | 0x02;                     /* OP2 and OP3 muted, OP5 heard */
        was.play[4].style_push = 3;
        was.play[4].bank_amount[PLAY_BANKED_STYLE][5] = 60;
        was.play[4].bank_amount[PLAY_BANKED_TONE][1] = 20;
        seal_old(&old, &was, 5, 16);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        check("a record of layout 16 is a saved one, as long as this layout's", store_size(16) == sizeof(store_record_t) && store_valid(&slots[0]) && store_newest(slots) == 0);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[0], &taken);
        check("layout 16, BOW on OP3 and TIDE on OP5: the BOW is OP5's, with its knobs, channel, duck amount; the TIDE is OP3's, with its own",
              taken.play[4].knob[PLAY_STYLE] == STYLE_BOW && taken.play[4].knob[PLAY_TONE] == 12 && taken.mixer[4].value[MIXER_PAN] == 32 && taken.duck_amount[4] == 52
              && taken.play[2].knob[PLAY_STYLE] == STYLE_TIDE && taken.play[2].knob[PLAY_TONE] == 14 && taken.mixer[2].value[MIXER_PAN] == 34 && taken.duck_amount[2] == 54
              && taken.play[4].freq == was.play[2].freq && taken.play[2].freq == was.play[4].freq);
        check("and their mutes: OP3 was muted, so OP5 is; OP5 was heard, so OP3 is; the others, the kick's too, as they were", taken.muted == (0x10 | 0x02 | 1u << MIXER_KICK));
        check("the BOW (was OP3, SOURCE OP5) is on OP5 with SOURCE OP3 (the TIDE's place now), a value the engine takes (<= OP5); OP1 to OP4 have SOURCE SELF whatever they named",
              taken.play[4].bow_source == 3 && taken.play[4].bow_source <= DRONE_VOICES && taken.play[0].bow_source == DRONE_LOOP_SELF && taken.play[1].bow_source == DRONE_LOOP_SELF
              && taken.play[3].bow_source == DRONE_LOOP_SELF);
        for (k = 0, ok = 1; k < 6u; k++) {          /* the numbers follow the voices: the BOW of OP3 on OP5 names, for each SOURCE it had, the same voice after the swap */
            static const uint8_t after[6] = { 0, 1, 2, 5, 4, 3 };     /* SELF, OP1, OP2 stay; OP3 (itself) is OP5 (itself: SELF to the engine); OP4 stays; OP5 is OP3 */
            was.play[2].bow_source = (uint8_t)k;
            seal_old(&old, &was, 5, 16);
            memcpy(&slots[0], &old, sizeof old);
            take27(&slots[0], &taken);
            ok &= taken.play[4].bow_source == after[k] && taken.play[4].knob[PLAY_STYLE] == STYLE_BOW;
        }
        check("a SOURCE that named OP2 still names OP2, OP5 names OP3, OP3 (its own) names OP5 (its own: the engine takes it as SELF), OP4 and SELF stay", ok);
        check("OP5's push and its amounts onto STYLE are 0 (the BOW's, the TIDE's pushed 3 and its amount 60 went with it, to OP3, where they are kept), its other amounts stay",
              taken.play[4].style_push == 0 && taken.play[4].bank_amount[PLAY_BANKED_STYLE][5] == 0 && taken.play[2].style_push == 3 && taken.play[2].bank_amount[PLAY_BANKED_STYLE][5] == 60
              && taken.play[4].bank_amount[PLAY_BANKED_TONE][1] == 0 && taken.play[2].bank_amount[PLAY_BANKED_TONE][1] == 20);
        for (v = 0, ok = 1; v < DRONE_STRING_VOICE; v++)
            ok &= taken.play[v].knob[PLAY_STYLE] != STYLE_BOW && taken.play[v].bow_source == DRONE_LOOP_SELF && style_allowed(v, taken.play[v].knob[PLAY_STYLE]);
        check("OP1 to OP4 have no BOW and SOURCE SELF", ok && style_allowed(DRONE_STRING_VOICE, taken.play[DRONE_STRING_VOICE].knob[PLAY_STYLE]));

        /* BOW on OP2 and on OP4, REED on OP5: OP2's BOW goes to OP5, OP4's becomes a FLOOR, its other values as they are */
        real_values(&was);
        for (v = 0; v < DRONE_VOICES; v++) {
            was.play[v].knob[PLAY_STYLE] = (uint8_t)(v == 1 || v == 3 ? STYLE_BOW : STYLE_REED);
            was.play[v].knob[PLAY_TONE] = (uint8_t)(10 + v);
        }
        was.play[3].knob[PLAY_FEEDBACK] = 77;
        was.play[3].bow_source = 5;
        was.play[3].bank_amount[PLAY_BANKED_FEEDBACK][4] = 12;
        was.muted = 0;
        seal_old(&old, &was, 5, 16);
        memcpy(&slots[0], &old, sizeof old);
        take27(&slots[0], &taken);
        check("layout 16, BOW on OP2 and OP4, REED on OP5: the BOW of OP2 is on OP5; OP2 has the REED; OP4 is a FLOOR with its other values and a SOURCE SELF",
              taken.play[4].knob[PLAY_STYLE] == STYLE_BOW && taken.play[4].knob[PLAY_TONE] == 11 && taken.play[1].knob[PLAY_STYLE] == STYLE_REED && taken.play[1].knob[PLAY_TONE] == 14
              && taken.play[3].knob[PLAY_STYLE] == STYLE_FLOOR && taken.play[3].knob[PLAY_TONE] == 13 && taken.play[3].knob[PLAY_FEEDBACK] == 77
              && taken.play[3].bank_amount[PLAY_BANKED_FEEDBACK][4] == 12 && taken.play[3].bow_source == DRONE_LOOP_SELF);

        /* no BOW at all: OP5 becomes one, its other values as they are, no swap */
        real_values(&was);
        for (v = 0; v < DRONE_VOICES; v++) {
            was.play[v].knob[PLAY_STYLE] = (uint8_t)STYLE_REED;
            was.mixer[v].value[MIXER_PAN] = (uint8_t)(40 + v);
        }
        was.play[4].knob[PLAY_TONE] = 99;
        was.play[4].knob[PLAY_RING] = 44;
        was.play[4].freq = 4321;
        was.play[3].bow_source = 4;                                     /* a voice's SOURCE: SELF for OP1 to OP4 */
        was.muted = 0x04;
        seal_old(&old, &was, 5, 16);
        memcpy(&slots[0], &old, sizeof old);
        take27(&slots[0], &taken);
        check("layout 16, no BOW: OP5 is a BOW with its other values, its channel and its mute as they are; OP1 to OP4 as they were but for SOURCE SELF",
              taken.play[4].knob[PLAY_STYLE] == STYLE_BOW && taken.play[4].knob[PLAY_TONE] == 99 && taken.play[4].knob[PLAY_RING] == 44 && taken.play[4].freq == 4321
              && taken.mixer[4].value[MIXER_PAN] == 44 && taken.muted == 0x04 && taken.play[3].bow_source == DRONE_LOOP_SELF);
        for (v = 0, ok = 1; v < DRONE_STRING_VOICE; v++)
            ok &= taken.play[v].knob[PLAY_STYLE] == STYLE_REED && taken.mixer[v].value[MIXER_PAN] == 40 + v;
        check("and OP1 to OP4 keep their style and their channels", ok);

        /* the BOW already on OP5 and another on OP1: OP1 is a FLOOR; nothing swaps */
        real_values(&was);
        was.play[0].knob[PLAY_STYLE] = STYLE_BOW;
        was.play[0].knob[PLAY_TONE] = 5;
        was.play[4].knob[PLAY_STYLE] = STYLE_BOW;
        was.play[4].knob[PLAY_TONE] = 6;
        was.play[4].bow_source = 2;
        was.play[1].bow_source = 1;
        was.mixer[0].value[MIXER_PAN] = 11;
        was.mixer[4].value[MIXER_PAN] = 22;
        seal_old(&old, &was, 5, 16);
        memcpy(&slots[0], &old, sizeof old);
        take27(&slots[0], &taken);
        check("layout 16, a BOW on OP1 and the BOW on OP5: OP1 is a FLOOR (its other values stay), OP5 keeps its own with its SOURCE, no swap, no SOURCE renumbered",
              taken.play[0].knob[PLAY_STYLE] == STYLE_FLOOR && taken.play[0].knob[PLAY_TONE] == 5 && taken.mixer[0].value[MIXER_PAN] == 11
              && taken.play[4].knob[PLAY_STYLE] == STYLE_BOW && taken.play[4].knob[PLAY_TONE] == 6 && taken.mixer[4].value[MIXER_PAN] == 22
              && taken.play[4].bow_source == 2 && taken.play[1].bow_source == DRONE_LOOP_SELF);

        /* a record of this layout that broke the rule (it cannot come from this firmware): put right the same way */
        seal28(&slots[0], &was, 5);
        check("a record of this layout that breaks the rule is a saved one", store_valid(&slots[0]) && slots[0].layout == STORE_LAYOUT);
        take27(&slots[0], &taken);
        check("and is put right when taken: OP1 a FLOOR, OP5 the BOW", taken.play[0].knob[PLAY_STYLE] == STYLE_FLOOR && taken.play[4].knob[PLAY_STYLE] == STYLE_BOW);
        was.play[4].knob[PLAY_STYLE] = STYLE_GLASS;
        was.play[4].bank_amount[PLAY_BANKED_STYLE][0] = -7;
        seal28(&slots[0], &was, 5);
        take27(&slots[0], &taken);
        check("a BOW on OP1 and a GLASS on OP5 in a record of this layout: they swap, the amount onto STYLE goes with the GLASS", taken.play[4].knob[PLAY_STYLE] == STYLE_BOW
              && taken.play[4].knob[PLAY_TONE] == 5 && taken.play[0].knob[PLAY_STYLE] == STYLE_GLASS && taken.play[0].bank_amount[PLAY_BANKED_STYLE][0] == -7
              && !taken.play[4].bank_amount[PLAY_BANKED_STYLE][0]);
        k = 12345u;     /* the rule, whatever the bytes: every layout from 16 on, on 300 records of random bytes */
        for (v = 0, ok = 1; v < 300u; v++) {
            uint8_t *byte = (uint8_t *)&was;
            uint32_t i;
            for (i = 0; i < sizeof was; i++) {     /* the styles' memories all zero: so many bytes at random would not fit */
                k = k * 1664525u + 1013904223u;
                byte[i] = (uint8_t)(i < STORE_VALUES_V20 && (k >> 8) % 7u == 0u ? k >> 24 : 0u);
            }
            if (v & 1u)
                for (i = 0; i < DRONE_VOICES; i++)
                    was.play[i].knob[PLAY_STYLE] = (uint8_t)(k >> (i + 3u) & 1u ? STYLE_BOW : was.play[i].knob[PLAY_STYLE] % STYLE_NSTYLE);
            if (!(v % 3u == 0u ? seal_old(&slots[0], &was, 5, 16) : seal28(&slots[0], &was, 5)))
                continue;
            take27(&slots[0], &taken);
            for (i = 0; i < DRONE_VOICES; i++) {
                ok &= (i == DRONE_STRING_VOICE ? taken.play[i].knob[PLAY_STYLE] == STYLE_BOW && taken.play[i].style_push == 0 : taken.play[i].knob[PLAY_STYLE] != STYLE_BOW
                       && taken.play[i].bow_source == DRONE_LOOP_SELF);
                for (l = 0; i == DRONE_STRING_VOICE && l < DRONE_BANK_LFOS; l++)
                    ok &= taken.play[i].bank_amount[PLAY_BANKED_STYLE][l] == 0;
            }
        }
        check("300 records of random bytes, of this layout and of layout 16: OP5 is the BOW with no push and no amount onto STYLE; no BOW on OP1 to OP4, whose SOURCE is SELF", ok);
    }
    {   /* a record of layout 12 (three voices) with a BOW on OP2: the record had no OP5, so OP2's BOW goes to OP5 anyway, unmuted as it was saved; OP2 has a new voice, muted, a FLOOR */
        static store_record_v12_t old;
        static store_values_v27_t taken;
        memset(&old, 0, sizeof old);
        old.values.play[0].knob[PLAY_STYLE] = STYLE_REED;
        old.values.play[1].knob[PLAY_STYLE] = STYLE_BOW;
        old.values.play[1].knob[PLAY_TONE] = 77;
        old.values.play[1].freq = 4444;
        old.values.mixer[1].value[MIXER_PAN] = 66;
        old.values.muted = 0x01;                                        /* OP1 muted; OP2 heard; OP3 heard */
        old.values.kick_mixer = mixer_channel_new();
        old.magic = STORE_MAGIC;
        old.layout = 12;
        old.count = 4;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[1], &taken);
        check("a layout 12 record with a BOW on OP2: the BOW is OP5's, with its knobs and its channel, heard as saved (the mutes: OP1, the new OP2 and OP4)",
              taken.play[4].knob[PLAY_STYLE] == STYLE_BOW && taken.play[4].knob[PLAY_TONE] == 77 && taken.play[4].freq == 4444 && taken.mixer[4].value[MIXER_PAN] == 66
              && taken.muted == (0x01 | 0x02 | 0x08));
        {
            store_play_v27_t fresh;
            mixer_channel_t channel = mixer_channel_new();
            play_start27(&fresh, 4);
            fresh.knob[PLAY_STYLE] = STYLE_FLOOR;
            check("and OP2 is the new OP5, as at a start but a FLOOR, with its channel as at a start, muted", !memcmp(&fresh, &taken.play[1], sizeof taken.play[1])
                  && !memcmp(&channel, &taken.mixer[1], sizeof channel) && taken.play[3].knob[PLAY_STYLE] == STYLE_GROWL && taken.play[0].knob[PLAY_STYLE] == STYLE_REED);
        }
    }
    {   /* layouts 1 and 2 did not have the mutes either */
        static store_record_v1_t old;
        static store_values_v27_t taken;
        memset(&old, 0, sizeof old);
        old.magic = STORE_MAGIC;
        old.layout = 1;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        memset(&taken, 0, sizeof taken);
        take27(&slots[0], &taken);
        check("layout 1 (no mutes): as a first start, voice 1 heard", taken.muted == MIXER_MUTED_FRESH);
        memset(slots, 0, sizeof slots);
        slots[0].magic = STORE_MAGIC;
        slots[0].layout = 2;
        slots[0].check = store_crc(&slots[0], STORE_RECORD_V2);
        memset(&taken, 0, sizeof taken);
        take27(&slots[0], &taken);
        check("layout 2 (no mutes): as a first start, voice 1 heard", taken.muted == MIXER_MUTED_FRESH);
    }
    {   /* a record of this layout keeps the mutes, OP4's and OP5's too */
        static store_values_v27_t taken;
        memset(&values_in, 0, sizeof values_in);
        values_in.muted = 0x15;
        seal28(&slots[0], &values_in, 1);
        take27(&slots[0], &taken);
        check("the mutes saved are taken", store_valid(&slots[0]) && taken.muted == 0x15);
    }

    /* ---- what a start does after the values are taken ---- */
    {
        store_values_v27_t at;
        memset(&at, 0, sizeof at);
        at.dj[DRONE_DJ_KNOB_FILTER] = 20;
        at.dj[DRONE_DJ_KNOB_LOW_RES] = 33;
        at.dj[DRONE_DJ_KNOB_HIGH_RES] = 99;
        at.muted = 0x02;
        at_start27(&at);
        check("the DJ filter's FILTER starts in its middle, the filter off; the resonances as saved", at.dj[DRONE_DJ_KNOB_FILTER] == DRONE_DJ_MIDDLE
              && DRONE_DJ_MIDDLE == 64 && at.dj[DRONE_DJ_KNOB_LOW_RES] == 33 && at.dj[DRONE_DJ_KNOB_HIGH_RES] == 99);
        check("the mutes saved stay when a voice is heard", at.muted == 0x02);
        at.muted = (1u << DRONE_VOICES) - 1u;
        at_start27(&at);
        check("all the voices muted: they stay muted, as saved (Kevin, 2026-12-20, his D12: \"Start exactly as saved\")", at.muted == (1u << DRONE_VOICES) - 1u);
        at.muted = 0xFF;
        at_start27(&at);
        check("the bits above the kick's are no voice: 0xFF is all five voices muted and the kick muted, the others dropped", at.muted == (0x1F | 1u << MIXER_KICK));
        at.muted = 0xC0 | 0x1E;
        at_start27(&at);
        check("voice 1 heard and the bits above the kick's set: they are dropped", at.muted == 0x1E);
        at.muted = 1u << MIXER_KICK;
        at_start27(&at);
        check("the kick muted and every voice heard: as saved", at.muted == 1u << MIXER_KICK && MIXER_KICK == 5u);
        at.muted = 0x1F | 1u << MIXER_KICK;
        at_start27(&at);
        check("his case of 2026-12-20: every voice and the kick muted, the start is silent, as saved", at.muted == (0x1F | 1u << MIXER_KICK));
        check("with nothing saved, the instrument starts with OP1 heard and OP2 to OP5 muted, the kick heard (main.c: MIXER_MUTED_FRESH)",
              MIXER_MUTED_FRESH == 0x1Eu && MIXER_ALL_MUTED == 0x1Fu);
    }

    /* ---- the packing of this layout's values: a zero byte and a count stand for that many zeros, any other byte is itself ---- */
    {
        static uint8_t packed[STORE_PACKED_ROOM + 600u];
        static store_values_t random_values;
        uint32_t seed = 12345u, n, i, size, ok = 1, round_ok = 1;
        /* all zeros: two bytes for each 255 zeros, and they come back */
        memset(&now_in, 0, sizeof now_in);
        size = store_pack(&now_in, sizeof now_in, packed, STORE_PACKED_ROOM);
        check("values that are all zero pack into two bytes a run of 255", size == 2u * ((sizeof now_in + 254u) / 255u)
              && store_unpack(packed, size, &now_out, sizeof now_out) && !memcmp(&now_in, &now_out, sizeof now_in));
        /* random values, from nearly all zeros to one byte in three not zero: each comes back as it was, through the record too */
        for (n = 0; n < 300u; n++) {
            uint32_t one_in = 1u + n % 60u;
            uint8_t *byte = (uint8_t *)&random_values;
            for (i = 0; i < sizeof random_values; i++) {    /* the values before the styles' memories the denser, the sparser the rest: so many bytes would not fit */
                seed = seed * 1664525u + 1013904223u;
                byte[i] = (uint8_t)((seed >> 8) % ((i < STORE_VALUES_V20 ? one_in + 1u : 2000u / one_in) + 2u) == 0u ? seed >> 24 : 0u);
            }
            for (i = 0; i < DRONE_VOICES; i++) {            /* the style rule holds in the values (a record that broke it would be put right at the take: tested below) */
                store_play_t *voice = &random_values.play[i];
                voice->knob[PLAY_STYLE] = (uint8_t)(i == DRONE_STRING_VOICE ? STYLE_BOW : voice->knob[PLAY_STYLE] == STYLE_BOW ? STYLE_FLOOR : voice->knob[PLAY_STYLE]);
                if (i == DRONE_STRING_VOICE) {
                    voice->style_push = 0;
                    memset(voice->banked_mod[PLAY_BANKED_STYLE], 0, sizeof voice->banked_mod[PLAY_BANKED_STYLE]);
                } else {
                    voice->bow_source = DRONE_LOOP_SELF;
                }
            }
            for (i = 0; i < DRONE_VOICES; i++)              /* a take holds a voice's level within the fader: tested below */
                random_values.mixer[i].value[MIXER_LEVEL] = (uint8_t)mixer_fader_held(random_values.mixer[i].value[MIXER_LEVEL]);
            store_cables_taken(&random_values);             /* and takes each cable whole (a source of the 24, an amount within 100, no source twice on a knob): tested below */
            size = store_pack(&random_values, sizeof random_values, packed, STORE_PACKED_ROOM);
            memset(&now_out, 0x55, sizeof now_out);
            ok &= size == packed_size(byte, sizeof random_values) && store_unpack(packed, size, &now_out, sizeof now_out)
                  && !memcmp(&random_values, &now_out, sizeof now_out);
            memset(&now_out, 0x55, sizeof now_out);
            round_ok &= store_seal(&slots[0], &random_values, n) && store_valid(&slots[0]);
            take28(&slots[0], &now_out);
            round_ok &= !memcmp(&random_values, &now_out, sizeof now_out);
        }
        check("300 records at random, from all but zeros to a quarter of their first bytes: each packs to the size the rule gives and comes back as it was", ok);
        check("and each one sealed in a record is a saved one whose values are taken as they were", round_ok);
        /* a real save: the five voices as at a start, the end of the chain, the bank and the kick at theirs, some LFO amounts */
        real_values(&values_in);
        to28(&values_in, &now_in);
        size = store_pack(&now_in, sizeof now_in, packed, STORE_PACKED_ROOM);
        printf("store_test: the values are %u bytes; a save at the start packs into %u (room %u); the non-zero bytes that always fit: %u\n",
               (unsigned)sizeof now_in, size, (unsigned)STORE_PACKED_ROOM, (unsigned)STORE_NONZERO_FIT);
        check("a real save packs into well under the room, and comes back as it was", size > 0u && size < STORE_PACKED_ROOM / 2u
              && store_unpack(packed, size, &now_out, sizeof now_out) && !memcmp(&now_in, &now_out, sizeof now_in));
        /* the worst case: each non-zero byte alone between zeros. STORE_NONZERO_FIT of them fit, one more does not */
        for (n = STORE_NONZERO_FIT; n <= STORE_NONZERO_FIT + 1u; n++) {
            uint8_t *byte = (uint8_t *)&now_in;
            memset(&now_in, 0, sizeof now_in);
            for (i = 0; i < n; i++)
                byte[2u * i + 1u] = 0x5A;
            size = store_pack(&now_in, sizeof now_in, packed, STORE_PACKED_ROOM);
            if (n == STORE_NONZERO_FIT)
                check("the worst case, STORE_NONZERO_FIT non-zero bytes each alone, fits, and comes back as it was", size > 0u && size <= STORE_PACKED_ROOM
                      && packed_size(byte, sizeof now_in) == size && store_seal(&slots[0], &now_in, 1) && store_valid(&slots[0]));
            else
                check("one more such byte: it does not fit (no record is made)", size == 0u && packed_size(byte, sizeof now_in) > STORE_PACKED_ROOM
                      && !store_seal(&slots[1], &now_in, 1) && !store_valid(&slots[1]));
        }
        /* exactly the room fits; one byte more does not: the zeros of the last run made non-zero one at a time, until the packed size is the room, then one more */
        {
            uint8_t *byte = (uint8_t *)&now_in;
            uint32_t at = 2u * STORE_NONZERO_FIT;
            memset(&now_in, 0, sizeof now_in);
            for (i = 0; i < STORE_NONZERO_FIT; i++)
                byte[2u * i + 1u] = 0x5A;
            while (packed_size(byte, sizeof now_in) < STORE_PACKED_ROOM)
                byte[at++] = 0x33;
            check("a record that packs into its room exactly fits", packed_size(byte, sizeof now_in) == STORE_PACKED_ROOM
                  && store_pack(&now_in, sizeof now_in, packed, STORE_PACKED_ROOM) == STORE_PACKED_ROOM && store_seal(&slots[0], &now_in, 2) && store_valid(&slots[0]));
            byte[at] = 0x33;
            check("one byte longer: it does not fit, the seal fails and makes no saved record", packed_size(byte, sizeof now_in) == STORE_PACKED_ROOM + 1u
                  && store_pack(&now_in, sizeof now_in, packed, STORE_PACKED_ROOM) == 0u && !store_seal(&slots[0], &now_in, 3) && !store_valid(&slots[0]));
        }
        /* a stream that is not whole is never read past its ends: cut short, a run past the values' end, a count of 0 */
        memset(&now_in, 0, sizeof now_in);
        now_in.tempo = 77;
        size = store_pack(&now_in, sizeof now_in, packed, STORE_PACKED_ROOM);
        check("a stream cut short (its last byte not there) is not taken", size > 1u && !store_unpack(packed, size - 1u, &now_out, sizeof now_out));
        memset(packed, 0, sizeof packed);
        for (i = 0; i < 40u; i++)
            packed[2u * i + 1u] = 255u;         /* 40 runs of 255 zeros: more than the values hold */
        check("a run of zeros past the values' end is not taken", !store_unpack(packed, 80u, &now_out, sizeof now_out)
              && !store_unpack(packed, 80u, 0, sizeof now_out));
        packed[1] = 0u;
        check("a run of 0 zeros is not taken", !store_unpack(packed, 80u, &now_out, sizeof now_out));
    }

    /* ---- the kick has eight knobs on eight places: CLICK, BODY, TEXTURE on 0 to 2, LP on 3 (the old rumble's), HP on 4 (the old FILTER's), LPQ on 5, HPQ on 6, DRIVE on 7 ---- */
    {
        static store_values_v27_t saved, taken;
        uint8_t knob[DRONE_KICK_NKNOB];
        int8_t amount[STORE_KICK_KNOBS][DRONE_BANK_LFOS];
        uint32_t k, l, place, map_ok = 1, seen = 0;
        int own_ok = 1;
        for (k = 0; k < STORE_KICK_KNOBS; k++) {
            map_ok &= store_kick_place_of(k) < STORE_KICK_KNOBS;
            seen |= 1u << store_kick_place_of(k);
        }
        check("the map: eight knobs on the eight places, CLICK, BODY, TEXTURE on 0 to 2, LP on the old rumble's (3), HP on the old FILTER's (4), LPQ on 5, HPQ on 6, DRIVE on 7, each place once",
              map_ok && seen == 0xFFu && STORE_KICK_KNOBS == 8u && STORE_KICK_RUMBLE_PLACE == 3u && STORE_KICK_FILTER_PLACE == 4u && DRONE_KICK_NKNOB == STORE_KICK_KNOBS + 1u && DRONE_KICK_TAIL == STORE_KICK_KNOBS
              && store_kick_place_of(DRONE_KICK_CLICK) == 0u && store_kick_place_of(DRONE_KICK_BODY) == 1u && store_kick_place_of(DRONE_KICK_TEXTURE) == 2u
              && store_kick_place_of(DRONE_KICK_LP) == 3u && store_kick_place_of(DRONE_KICK_HP) == 4u && store_kick_place_of(DRONE_KICK_LPQ) == 5u
              && store_kick_place_of(DRONE_KICK_HPQ) == 6u && store_kick_place_of(DRONE_KICK_DRIVE) == 7u);
        memset(knob, 0, sizeof knob);
        for (k = 0; k < STORE_KICK_KNOBS; k++) {
            knob[k] = (uint8_t)(20u + store_kick_place_of(k));
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                amount[k][l] = (int8_t)(KICK_LFOS(l) ? 7u * store_kick_place_of(k) + l - 30u : 0u);
        }
        memset(&saved, 0, sizeof saved);                /* a 0x77 fill would not pack into the room */
        saved.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
        kick_save27(&saved, knob, &amount[0][0]);
        for (k = 0; k < STORE_KICK_KNOBS; k++) {
            place = store_kick_place_of(k);
            own_ok &= saved.kick[place] == knob[k] && !memcmp(saved.kick_amount[place], amount[k], DRONE_BANK_LFOS);
        }
        check("a save puts each knob and its twelve amounts on its own place, and every place has a knob", own_ok);
        memset(&taken, 0x55, sizeof taken);
        check("a layout 24 round trip: sealed, taken, loaded: the eight knobs and their amounts as they were (HP and LP too, not converted)",
              seal28(&slots[0], &saved, 3) && store_valid(&slots[0]) && (take27(&slots[0], &taken), 1) && !memcmp(taken.kick, saved.kick, sizeof saved.kick)
              && !memcmp(taken.kick_amount, saved.kick_amount, sizeof saved.kick_amount) && taken.kick[store_kick_place_of(DRONE_KICK_HP)] == 24u
              && taken.kick[store_kick_place_of(DRONE_KICK_LP)] == 23u && taken.kick_amount[store_kick_place_of(DRONE_KICK_LP)][3] == amount[DRONE_KICK_LP][3] && amount[DRONE_KICK_LP][3] != 0
              && kick_each_on_own_knob(&taken, &saved));

        /* layout 18: its places 3 and 5 held 0 (and whatever the bytes are, they are not LP and LPQ): LP open, LPQ 0, no amount on either; HP and the others as saved */
        kick_by_places(&saved, 1);
        saved.kick[STORE_KICK_FILTER_PLACE] = 15;
        saved.kick_amount[STORE_KICK_FILTER_PLACE][3] = -77;
        memset(slots, 0xFF, sizeof slots);
        memset(&taken, 0x55, sizeof taken);
        {
            static store_record_t record18;
            int ok = seal_old(&record18, &saved, 4, 18);
            memcpy(&slots[0], &record18, sizeof record18);
            ok &= store_valid(&slots[0]) && store_size(18) == sizeof(store_record_t) && store_newest(slots) == 0;
            take27(&slots[0], &taken);
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                ok &= !taken.kick_amount[store_kick_place_of(DRONE_KICK_LP)][l] && !taken.kick_amount[store_kick_place_of(DRONE_KICK_LPQ)][l];
            saved.kick[store_kick_place_of(DRONE_KICK_LPQ)] = 0;                  /* what its place held is not LPQ: the test's own values, 127 and 40, are gone */
            memset(saved.kick_amount[store_kick_place_of(DRONE_KICK_LPQ)], 0, DRONE_BANK_LFOS);
            check("a layout 18 record is a saved one: its HP 15 and its amount stay as they are, LP is open (127), LPQ 0, no amount on either, every other knob as saved",
                  ok && taken.kick[store_kick_place_of(DRONE_KICK_HP)] == 15 && taken.kick_amount[STORE_KICK_FILTER_PLACE][3] == -77
                  && taken.kick[store_kick_place_of(DRONE_KICK_LP)] == 127 && taken.kick[store_kick_place_of(DRONE_KICK_LPQ)] == 0 && kick_each_on_own_knob(&taken, &saved));
        }

        /* layouts 12 to 17: FILTER f is HP (f <= 64 none; above, twice the turn from the middle, at most 127) and LP (f >= 64 open; below, 127 less twice the turn, at least 0). Its amounts, doubled and
         * held within -100 .. 100, go to the cut or cuts it is on: both in the middle. The rumble's value and amounts are gone, LPQ and HPQ as they were */
        check("a layout 17 record, FILTER 15, +4 on it, LPQ 127: HP 0, no amount; LP 29 (127 less twice 49), +8; LPQ kept, the rumble gone",
              kick_filter_taken(17, 15, 4, 0, 0, 29, 8));
        check("a layout 17 record, FILTER 64 (the middle), +4: HP 0, +8 and LP 127, +8", kick_filter_taken(17, 64, 4, 0, 8, 127, 8));
        check("a layout 17 record, FILTER 100, -60: HP 72, -100 (held); LP open with no amount, and none of the rumble's", kick_filter_taken(17, 100, -60, 72, -100, 127, 0));
        check("a layout 17 record, FILTER 128: HP 127, LP open", kick_filter_taken(17, 128, 4, 127, 8, 127, 0));
        check("FILTER 0 is LP 0 (not below it), with the amount doubled; FILTER 1 is LP 1; FILTER 63 is LP 125; FILTER 60, -60 is LP 119 and -100 held",
              kick_filter_taken(17, 0, 4, 0, 0, 0, 8) && kick_filter_taken(17, 1, 4, 0, 0, 1, 8) && kick_filter_taken(17, 63, 4, 0, 0, 125, 8) && kick_filter_taken(17, 60, -60, 0, 0, 119, -100));
        check("a layout 14 and a layout 12 record by the same rule", kick_filter_taken_in_three(15, 4, 0, 0, 29, 8) && kick_filter_taken_in_three(64, 4, 0, 8, 127, 8)
              && kick_filter_taken_in_three(100, -60, 72, -100, 127, 0) && kick_filter_taken_in_three(128, 4, 127, 8, 127, 0) && kick_filter_taken_in_three(0, 4, 0, 0, 0, 8));

        kick_at_start27(&taken);
        memset(knob, 0xAA, sizeof knob);
        kick_load27(&taken, knob, &amount[0][0]);
        for (k = 0; k < STORE_KICK_KNOBS; k++) {
            own_ok &= knob[k] == drone_kick_spec[k].start;
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                own_ok &= !amount[k][l] && !taken.kick_amount[store_kick_place_of(k)][l];
        }
        check("the kick at its start: the eight knobs at their start (HP 0, LP 127, no resonance), no amount; TAIL at 100 % (50), no cable", own_ok && knob[DRONE_KICK_LP] == 127 && knob[DRONE_KICK_HP] == 0
              && knob[DRONE_KICK_TAIL] == 50);
    }

    /* ---- a FLOOR's MOV and GRIT (layout 20): until layout 19 their places were its SPEED and its old GRIT. A FLOOR of such a record has both at 0 with no LFO on them; all else is as it was ---- */
    {
        static store_values_v27_t saved, expected, taken;
        static const uint8_t layouts[4] = { 19, 18, 17, 16 };
        uint32_t v, l, i, ok = 1;
        real_values(&saved);
        for (v = 0; v < DRONE_VOICES; v++) {
            saved.play[v].knob[PLAY_STYLE] = (uint8_t)(v == 4 ? STYLE_BOW : v % 2 ? STYLE_REED : STYLE_FLOOR);      /* OP1 and OP3 are FLOORs */
            for (i = 0; i < PLAY_NKNOB; i++)
                if (i != PLAY_STYLE)
                    saved.play[v].knob[i] = (uint8_t)(20u + i + v);
            for (i = 0; i < PLAY_NBANKED; i++)
                for (l = 0; l < DRONE_BANK_LFOS; l++)
                    saved.play[v].bank_amount[i][l] = (int8_t)(v == 4 && i == PLAY_BANKED_STYLE ? 0 : (i + l) % 5u ? 0 : 1 + (int)(i + l + v));
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                saved.play[v].bank_amount[PLAY_BANKED_SPEED][l] = (int8_t)(30 + l), saved.play[v].bank_amount[PLAY_BANKED_GRIT][l] = (int8_t)(-50 - (int)l);
        }
        saved = capped(&saved);                 /* each knob's three largest amounts, as layout 28 keeps them */
        memset(slots, 0xFF, sizeof slots);
        memset(&taken, 0x55, sizeof taken);
        check("a record of this layout with two FLOORs, each knob and each amount set: a saved one, taken byte for byte", seal28(&slots[0], &saved, 3) && slots[0].layout == STORE_LAYOUT
              && store_valid(&slots[0]) && (take27(&slots[0], &taken), 1) && !memcmp(&taken, &saved, sizeof taken));
        expected = saved;
        for (v = 0; v < 3u; v += 2u) {
            expected.play[v].knob[PLAY_SPEED] = expected.play[v].knob[PLAY_GRIT] = PLAY_KNOB_MIDDLE;
            memset(expected.play[v].bank_amount[PLAY_BANKED_SPEED], 0, DRONE_BANK_LFOS);
            memset(expected.play[v].bank_amount[PLAY_BANKED_GRIT], 0, DRONE_BANK_LFOS);
        }
        as_v33_27(&expected);                   /* and its sequencer in layout 30's law, its mixer on the curve */
        for (i = 0; i < 4u; i++) {
            static store_record_t old;
            ok &= seal_old(&old, &saved, 3, layouts[i]);
            memset(slots, 0xFF, sizeof slots);
            memcpy(&slots[1], &old, sizeof old);
            memset(&taken, 0x55, sizeof taken);
            ok &= store_size(layouts[i]) == sizeof(store_record_t) && store_valid(&slots[1]) && store_newest(slots) == 1;
            take27(&slots[1], &taken);
            ok &= !memcmp(taken.play, expected.play, sizeof taken.play);
            if (layouts[i] == 19u)              /* the kick too: layout 19 had it as it is now */
                check("a layout 19 record: OP1 and OP3, FLOORs, have SPEED and GRIT at their start (64) and no amount onto them; every other byte is as saved", !memcmp(&taken, &expected, sizeof taken));
        }
        check("layouts 19, 18, 17 and 16: the same for the five voices; the REEDs and the BOW keep their SPEED, their GRIT and the amounts onto them", ok);
        {   /* a layout 19 record whose values are not whole is no saved one */
            static store_record_t cut;
            seal_old(&cut, &saved, 3, 19);
            memset(cut.values + 100, 0, sizeof cut.values - 100u);
            cut.check = store_crc(&cut, sizeof cut);
            check("a layout 19 record whose packed values end before they are whole: not a saved one", !store_valid(&cut));
            seal_old(&cut, &saved, 3, 23);
            check("a layout that is not known yet: not a saved one", !store_valid(&cut));
        }
        {   /* a voice that the style rule makes a FLOOR is one too: the BOW of OP4 beside OP5's */
            static store_record_t old;
            saved.play[3].knob[PLAY_STYLE] = STYLE_BOW;
            seal_old(&old, &saved, 3, 16);
            take27(&old, &taken);
            for (l = 0, ok = 1; l < DRONE_BANK_LFOS; l++)
                ok &= !taken.play[3].bank_amount[PLAY_BANKED_SPEED][l] && !taken.play[3].bank_amount[PLAY_BANKED_GRIT][l];
            check("a BOW on OP4 in a layout 16 record is a FLOOR with SPEED and GRIT at their start and no amount onto them, its other knobs as saved", ok && taken.play[3].knob[PLAY_STYLE] == STYLE_FLOOR
                  && taken.play[3].knob[PLAY_SPEED] == PLAY_KNOB_MIDDLE && taken.play[3].knob[PLAY_GRIT] == PLAY_KNOB_MIDDLE && taken.play[3].knob[PLAY_TONE] == saved.play[3].knob[PLAY_TONE]
                  && taken.play[3].knob[PLAY_HP] == saved.play[3].knob[PLAY_HP]);
        }
        {   /* a record of three voices, with bytes of its own: OP1 a FLOOR, OP2 and OP3 REEDs */
            static store_record_v12_t old;
            memset(&old, 0, sizeof old);
            for (v = 0; v < 3u; v++) {
                old.values.play[v].knob[PLAY_STYLE] = (uint8_t)(v ? STYLE_REED : STYLE_FLOOR);
                old.values.play[v].knob[PLAY_TONE] = 33;
                old.values.play[v].knob[PLAY_SPEED] = 100;
                old.values.play[v].knob[PLAY_GRIT] = 101;
                old.values.play[v].bank_amount[PLAY_BANKED_SPEED][1] = 12;
                old.values.play[v].bank_amount[PLAY_BANKED_GRIT][11] = -13;
                old.values.play[v].bank_amount[PLAY_BANKED_FREQ][2] = 14;
            }
            old.magic = STORE_MAGIC;
            old.layout = 12;
            old.check = store_crc(&old, sizeof old);
            memset(slots, 0xFF, sizeof slots);
            memcpy(&slots[0], &old, sizeof old);
            take27(&slots[0], &taken);
            check("a layout 12 record: the FLOOR has SPEED and GRIT at their start and no amount onto them, the REEDs keep theirs", store_valid(&slots[0])
                  && taken.play[0].knob[PLAY_SPEED] == PLAY_KNOB_MIDDLE && taken.play[0].knob[PLAY_GRIT] == PLAY_KNOB_MIDDLE && !taken.play[0].bank_amount[PLAY_BANKED_SPEED][1] && !taken.play[0].bank_amount[PLAY_BANKED_GRIT][11]
                  && taken.play[0].knob[PLAY_TONE] == 33 && taken.play[0].bank_amount[PLAY_BANKED_FREQ][2] == 14
                  && taken.play[1].knob[PLAY_SPEED] == 100 && taken.play[2].knob[PLAY_GRIT] == 101 && taken.play[1].bank_amount[PLAY_BANKED_SPEED][1] == 12
                  && taken.play[2].bank_amount[PLAY_BANKED_GRIT][11] == -13);
        }
    }

    /* ---- a voice's level above 0 dB: a record of any layout holds it within the fader (188 at most) ---- */
    {
        static store_values_v27_t saved, taken;
        static store_record_t record17;
        int ok;
        memset(&saved, 0, sizeof saved);
        saved.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
        saved.mixer[0].value[MIXER_LEVEL] = 200;
        saved.mixer[1].value[MIXER_LEVEL] = 188;
        saved.mixer[2].value[MIXER_LEVEL] = 150;
        saved.mixer[3].value[MIXER_LEVEL] = 255;
        saved.mixer[4].value[MIXER_LEVEL] = 96;
        saved.kick_mixer.value[MIXER_LEVEL] = 100;
        memset(&taken, 0x55, sizeof taken);
        ok = seal28(&slots[0], &saved, 3) && store_valid(&slots[0]);
        take27(&slots[0], &taken);
        check("a layout 24 record: a level of 200 or 255 is 188, 188 and 150 as saved, 96 as saved; the kick's channel as it was",
              ok && taken.mixer[0].value[MIXER_LEVEL] == 188 && taken.mixer[1].value[MIXER_LEVEL] == 188 && taken.mixer[2].value[MIXER_LEVEL] == 150
              && taken.mixer[3].value[MIXER_LEVEL] == 188 && taken.mixer[4].value[MIXER_LEVEL] == 96 && taken.kick_mixer.value[MIXER_LEVEL] == 100);
        seal_old(&record17, &saved, 3, 17);
        memcpy(&slots[1], &record17, sizeof record17);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[1], &taken);
        check("and a layout 17 record the same (it had its levels to 127: a byte over is not ours)", store_valid(&slots[1]) && taken.mixer[0].value[MIXER_LEVEL] == 188 && taken.mixer[3].value[MIXER_LEVEL] == 188
              && taken.mixer[2].value[MIXER_LEVEL] == 150);
    }

    /* ---- the styles' memories (layout 21): each style's values of OP1 to OP4, kept when the STYLE knob leaves it (style.h: play_style_set). A record of layout 15 to 20 has the values
     * before them, packed: they are all zero (every style at its start; the style in hand has the voice's own values), and every other value is as before ---- */
    {
        static store_values_v27_t was, expected, taken;
        static store_record_t old;
        static const store_memory_v27_t none[DRONE_STRING_VOICE][STYLE_NSTYLE];
        static const uint8_t layouts[3] = { 20, 19, 15 };
        uint32_t i, n, size;
        check("layout 20's values are the 4620 bytes before the memories, the padding byte at their end in them", STORE_VALUES_V20 == 4620u
              && STORE_VALUES_V20 == 2u * ((offsetof(store_values_v27_t, style_memory) + 1u) / 2u) && offsetof(store_values_v27_t, style_memory) + sizeof none <= sizeof(store_values_v27_t));
        for (i = 0; i < sizeof layouts; i++) {
            real_values(&was);
            was.play[1].knob[PLAY_TONE] = 9;
            was.play[2].bank_amount[PLAY_BANKED_GRIT][4] = -33;
            was.mixer[3].value[MIXER_LEVEL] = 150;
            was.kick_seq[STORE_V29_HITS] = 6;
            expected = was;
            as_v33_27(&expected);                       /* its sequencer in layout 30's law, its mixer on the curve */
            memories_used(&was, 4, 2);                  /* what follows the values in these bytes: not the record's, and not taken */
            check("a record of layout 20, 19 or 15 sealed as that firmware did", seal_old(&old, &was, 4, layouts[i]));
            memset(slots, 0xFF, sizeof slots);
            memcpy(&slots[1], &old, sizeof old);
            memset(&taken, 0x55, sizeof taken);
            take27(&slots[1], &taken);
            if (layouts[i] == 15u)                      /* layout 15 had the kick's FILTER: the voices and the channels */
                check("a layout 15 record: every style's memory zero, its voices and their channels as saved", store_valid(&slots[1]) && store_newest(slots) == 1
                      && !memcmp(taken.style_memory, none, sizeof none) && !memcmp(taken.play, expected.play, sizeof taken.play)
                      && !memcmp(taken.mixer, expected.mixer, sizeof taken.mixer) && taken.kick_seq[KICKSEQ_HITS] == 6 && taken.kick_seq[KICKSEQ_STEPS] == 16u);
            else
                check(layouts[i] == 20u ? "a layout 20 record is a saved one: every style's memory zero, every other value as saved, byte for byte"
                      : "a layout 19 record: the same", store_valid(&slots[1]) && store_newest(slots) == 1 && !memcmp(&taken, &expected, sizeof taken));
        }
        memset(&old, 0, sizeof old);                    /* a layout 20 record whose zeros run past its values' end (into the memories): no saved one */
        for (n = 1, size = 0; size + 255u <= STORE_VALUES_V20; size += 255u, n += 2u)
            old.values[n] = 255u;
        old.values[n] = 255u;
        old.magic = STORE_MAGIC;
        old.layout = 20;
        old.check = store_crc(&old, sizeof old);
        check("a layout 20 record whose zeros say more than its values hold: not a saved one", !store_valid(&old));
        /* the memories in a save: a player who used all nine styles on each of OP1 to OP4 (the record of this layout: each cable two bytes) */
        {
            static uint8_t packed[STORE_PACKED_ROOM];
            static store_values_t now;
            uint32_t typical, more;
            real_values(&was);
            memories_used(&was, 4, 2);
            to28(&was, &now);
            typical = store_pack(&now, sizeof now, packed, sizeof packed);
            check("36 memories, each with four knobs, its GAIN and two LFO amounts of its own: the save fits, and comes back byte for byte", typical > 0u && seal28(&slots[0], &was, 9)
                  && store_valid(&slots[0]) && (take27(&slots[0], &taken), 1) && !memcmp(&taken, &was, sizeof was));
            real_values(&was);
            memories_used(&was, 10, 7);
            to28(&was, &now);
            more = store_pack(&now, sizeof now, packed, sizeof packed);
            check("each with ten knobs, its GAIN and seven LFO amounts: it still fits", more > 0u && seal28(&slots[0], &was, 10) && store_valid(&slots[0]));
            memset(now.style_memory, 0x11, sizeof now.style_memory);
            check("every byte of every memory not zero: more than STORE_NONZERO_FIT, it does not pack, the seal fails as a full save does", sizeof now.style_memory > STORE_NONZERO_FIT
                  && !store_pack(&now, sizeof now, packed, sizeof packed) && !store_seal(&slots[1], &now, 11) && !store_valid(&slots[1]));
            printf("store_test: the values are %u bytes, %u of them the memories; 36 memories of 4 knobs, the GAIN and 2 amounts pack into %u, of 10 knobs and 7 amounts into %u (room %u)\n",
                   (unsigned)sizeof now, (unsigned)sizeof now.style_memory, typical, more, (unsigned)STORE_PACKED_ROOM);
        }
    }

    /* ---- the howls (layout 22): each voice's seven values, at the values' end, each kept as its difference from its start. A record of layout 21, 20 or 15 has the values before
     * them: every howl is at its start (MIX 0, no howl), and every other value as before ---- */
    {
        static store_values_v27_t was, expected, taken;
        static store_record_t old;
        static const uint8_t layouts[3] = { 21, 20, 15 }, none[DRONE_VOICES][DRONE_HOWL_NPARAM];
        static uint8_t packed[STORE_PACKED_ROOM];
        play_voice_t voice, back;
        uint32_t i, v, k;
        int ok = 1;
        check("layout 21's values are the 18100 bytes before the howls, the padding byte at their end in them", STORE_VALUES_V21 == 18100u
              && STORE_VALUES_V21 == 2u * ((offsetof(store_values_v27_t, howl) + 1u) / 2u) && offsetof(store_values_v27_t, howl) + sizeof none <= sizeof(store_values_v27_t));
        check("a saved voice is the voice up to its howl, byte for byte", sizeof(store_play_t) == offsetof(play_voice_t, howl));
        for (v = 0; v < DRONE_VOICES; v++) {     /* a voice at its start: its howl is zeros in the values; one with its howl set comes back as it was */
            static store_values_t now;
            memset(&was, 0x55, sizeof was);
            play_voice_start(&voice, v);
            voice_save27(&was, v, &voice);
            to28(&was, &now);
            ok &= !memcmp(was.howl[v], none[v], sizeof none[v]) && !memcmp(&now.play[v], &voice, sizeof now.play[v]);
            for (k = 0; k < DRONE_HOWL_NPARAM; k++)
                voice.howl[k] = (uint8_t)(drone_howl_spec[k].top - k - v);
            voice_save27(&was, v, &voice);
            memset(&back, 0x33, sizeof back);
            voice_load27(&was, v, &back);
            ok &= !memcmp(&back, &voice, offsetof(play_voice_t, howl) + DRONE_HOWL_NPARAM);
        }
        check("a voice's howl at its start is all zeros in the values, and a howl that is set comes back as it was", ok);
        memset(was.howl[2], 0xFF, sizeof was.howl[2]);
        voice_load27(&was, 2, &back);
        for (k = 0, ok = 1; k < DRONE_HOWL_NPARAM; k++)
            ok &= back.howl[k] <= drone_howl_spec[k].top;
        check("a howl value past its top in the flash comes back at most at its top", ok);
        for (i = 0; i < sizeof layouts; i++) {
            real_values(&was);
            was.play[1].knob[PLAY_TONE] = 9;
            was.mixer[3].value[MIXER_LEVEL] = 150;
            if (layouts[i] == 21u)
                memories_used(&was, 4, 2);
            expected = was;
            as_v33_27(&expected);                   /* its sequencer in layout 30's law, its mixer on the curve */
            for (v = 0; v < DRONE_VOICES; v++)  /* what follows the values in these bytes: not the record's, and not taken */
                for (k = 0; k < DRONE_HOWL_NPARAM; k++)
                    was.howl[v][k] = (uint8_t)(1u + v + k);
            if (layouts[i] == 21u) {             /* sealed as layout 21's firmware did: its values packed, then zeros */
                memset(&old, 0, sizeof old);
                ok = store_pack(&was, STORE_VALUES_V21, old.values, sizeof old.values) > 0;
                old.magic = STORE_MAGIC;
                old.layout = 21;
                old.count = 4;
                old.check = store_crc(&old, sizeof old);
            } else {
                ok = seal_old(&old, &was, 4, layouts[i]);
            }
            memset(slots, 0xFF, sizeof slots);
            memcpy(&slots[1], &old, sizeof old);
            memset(&taken, 0x55, sizeof taken);
            take27(&slots[1], &taken);
            ok &= store_valid(&slots[1]) && store_newest(slots) == 1 && !memcmp(taken.howl, none, sizeof none);
            if (layouts[i] == 15u)
                check("a layout 15 record: every howl at its start, its voices and their channels as saved", ok && !memcmp(taken.play, expected.play, sizeof taken.play)
                      && !memcmp(taken.mixer, expected.mixer, sizeof taken.mixer));
            else
                check(layouts[i] == 21u ? "a layout 21 record is a saved one: every howl at its start (MIX 0), every other value as saved, the memories too, byte for byte"
                      : "a layout 20 record: the same, its memories zero", ok && !memcmp(&taken, &expected, sizeof taken));
        }
        real_values(&was);                      /* a save with a howl on every voice, every value off its start, and the 36 memories in use: it fits and comes back */
        memories_used(&was, 4, 2);
        for (v = 0; v < DRONE_VOICES; v++)
            for (k = 0; k < DRONE_HOWL_NPARAM; k++)
                was.howl[v][k] = (uint8_t)((5u + v + k) ^ drone_howl_spec[k].start);
        check("five howls with every value set and 36 memories in use: the save fits, and comes back byte for byte", store_pack(&was, sizeof was, packed, sizeof packed) > 0u
              && seal28(&slots[0], &was, 12) && store_valid(&slots[0]) && (take27(&slots[0], &taken), 1) && !memcmp(&taken, &was, sizeof was));
        check("the non-zero bytes that always fit: STORE_NONZERO_FIT, and not one more", STORE_PACKED_WORST(STORE_NONZERO_FIT) <= STORE_PACKED_ROOM
              && STORE_PACKED_WORST(STORE_NONZERO_FIT + 1u) > STORE_PACKED_ROOM);
        memset(&old, 0, sizeof old);            /* a layout 21 record whose zeros run past its values' end (into the howls): no saved one */
        for (i = 1, k = 0; k + 255u <= STORE_VALUES_V21; k += 255u, i += 2u)
            old.values[i] = 255u;
        old.values[i] = 255u;
        old.magic = STORE_MAGIC;
        old.layout = 21;
        old.check = store_crc(&old, sizeof old);
        check("a layout 21 record whose zeros say more than its values hold: not a saved one", !store_valid(&old));
    }

    /* ---- the howls' fine pitch (layout 23): each voice's PITCH part of a semitone, 1/128 of one, in the byte after the howls. A record of layout 22 has the values before it (its one byte
     * of padding is the first fine's place): every fine is 0, PITCH as it was, and every other value as saved ---- */
    {
        static store_values_v27_t was, expected, taken;
        static store_record_t old;
        static const uint8_t no_fine[DRONE_VOICES];
        play_voice_t voice, back;
        uint32_t v;
        int ok = 1;
        check("layout 22's values are the 18134 bytes before the fines, the padding byte at their end in them", STORE_VALUES_V22 == 18134u
              && STORE_VALUES_V22 == 2u * ((offsetof(store_values_v27_t, howl_fine) + 1u) / 2u) && offsetof(store_values_v27_t, howl_fine) + sizeof no_fine <= sizeof(store_values_v27_t)
              && offsetof(store_values_v27_t, howl_fine) == offsetof(store_values_v27_t, howl) + sizeof was.howl);
        check("a saved voice is still the voice up to its howl: the fine is after the howl in a voice, and apart in the values", sizeof(store_play_t) == offsetof(play_voice_t, howl)
              && offsetof(play_voice_t, howl_fine) == offsetof(play_voice_t, howl) + DRONE_HOWL_NPARAM);
        for (v = 0; v < DRONE_VOICES; v++) {     /* a voice's fine goes into the values as itself and comes back; at PITCH's top it comes back 0, and past 127 it keeps its low seven bits */
            memset(&was, 0x55, sizeof was);
            play_voice_start(&voice, v);
            voice_save27(&was, v, &voice);
            ok &= was.howl_fine[v] == 0;
            voice.howl[DRONE_HOWL_PITCH] = (uint8_t)(10u + v);
            voice.howl_fine = (uint8_t)(1u + 31u * v);
            voice_save27(&was, v, &voice);
            ok &= was.howl_fine[v] == voice.howl_fine;
            memset(&back, 0x33, sizeof back);
            voice_load27(&was, v, &back);
            ok &= back.howl_fine == voice.howl_fine && back.howl[DRONE_HOWL_PITCH] == voice.howl[DRONE_HOWL_PITCH];
            was.howl_fine[v] = (uint8_t)(0x80u | (1u + v));
            voice_load27(&was, v, &back);
            ok &= back.howl_fine == 1u + v;
            was.howl[v][DRONE_HOWL_PITCH] = (uint8_t)(drone_howl_spec[DRONE_HOWL_PITCH].top ^ drone_howl_spec[DRONE_HOWL_PITCH].start);
            was.howl_fine[v] = 77;
            voice_load27(&was, v, &back);
            ok &= back.howl[DRONE_HOWL_PITCH] == drone_howl_spec[DRONE_HOWL_PITCH].top && back.howl_fine == 0;
        }
        check("a voice's fine is saved as itself and comes back; past 127 its low seven bits; with PITCH at its top, 0", ok);
        real_values(&was);                      /* a save with a fine on every voice, the howls set too: it fits and comes back byte for byte */
        memories_used(&was, 4, 2);
        for (v = 0; v < DRONE_VOICES; v++) {
            was.howl[v][DRONE_HOWL_PITCH] = (uint8_t)(v + 20u) ^ drone_howl_spec[DRONE_HOWL_PITCH].start;
            was.howl_fine[v] = (uint8_t)(3u + 25u * v);
        }
        check("a fine on every voice: the save fits, and comes back byte for byte", seal28(&slots[0], &was, 12) && store_valid(&slots[0])
              && (take27(&slots[0], &taken), 1) && !memcmp(&taken, &was, sizeof was));
        real_values(&was);                      /* a record of layout 22, sealed as its firmware did: its values packed, and the byte after the howls whatever it was (the padding) */
        was.howl[2][DRONE_HOWL_PITCH] = 31u ^ drone_howl_spec[DRONE_HOWL_PITCH].start;
        was.howl[4][DRONE_HOWL_MIX] = 100u ^ drone_howl_spec[DRONE_HOWL_MIX].start;
        was.play[1].knob[PLAY_TONE] = 9;
        memories_used(&was, 4, 2);
        expected = was;
        as_v33_27(&expected);                   /* its sequencer in layout 30's law, its mixer on the curve */
        memset(was.howl_fine, 0x6B, sizeof was.howl_fine);
        memset(&old, 0, sizeof old);
        ok = store_pack(&was, STORE_VALUES_V22, old.values, sizeof old.values) > 0;
        old.magic = STORE_MAGIC;
        old.layout = 22;
        old.count = 4;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[1], &taken);
        ok &= store_valid(&slots[1]) && store_newest(slots) == 1 && !memcmp(taken.howl_fine, no_fine, sizeof no_fine);
        check("a layout 22 record is a saved one: every fine 0 (PITCH as it was), every other value as saved, the howls too, byte for byte", ok && !memcmp(&taken, &expected, sizeof taken));
        memset(&old, 0, sizeof old);            /* a layout 22 record whose zeros run past its values' end (into the fines): no saved one */
        for (v = 1, ok = 0; ok + 255u <= STORE_VALUES_V22; ok += 255u, v += 2u)
            old.values[v] = 255u;
        old.values[v] = 255u;
        old.magic = STORE_MAGIC;
        old.layout = 22;
        old.check = store_crc(&old, sizeof old);
        check("a layout 22 record whose zeros say more than its values hold: not a saved one", !store_valid(&old));
        real_values(&was);                      /* the swap of two voices takes their fines with them */
        for (v = 0; v < DRONE_VOICES; v++)
            was.howl_fine[v] = (uint8_t)(10u + v);
        voices_swap27(&was, 1, 4);
        check("the swap of two voices moves their fines, and no other's", was.howl_fine[1] == 14 && was.howl_fine[4] == 11 && was.howl_fine[0] == 10 && was.howl_fine[2] == 12
              && was.howl_fine[3] == 13);
    }

    /* ---- the loop macros' places (layouts 24 and 25: a FLOOR's FBK, PTCH, GRIT and FLD, which a design does since layout 26): they stay in the values so that the bytes after them are
     * where those layouts have them; a save writes 0 there, a load does not read them. A record of layout 23 has the values before them (its one byte of padding is the first place's) ---- */
    {
        static store_values_v27_t was, expected, taken;
        static store_record_t old;
        static const uint16_t no_macro[DRONE_VOICES][STORE_LOOP_MACROS_GONE];
        play_voice_t voice, back;
        uint32_t v, k;
        int ok = 1;
        check("layout 23's values are the 18140 bytes before the loop macros, the padding byte at their end in them", STORE_VALUES_V23 == 18140u && STORE_VALUES_V23 == 2u * ((offsetof(store_values_v27_t, howl_fine) + DRONE_VOICES + 1u) / 2u)
              && STORE_VALUES_V23 == offsetof(store_values_v27_t, loop_macro_gone) && offsetof(store_values_v27_t, loop_macro_gone) + sizeof no_macro <= sizeof(store_values_v27_t));
        for (v = 0; v < DRONE_VOICES; v++) {     /* a save writes the gone places 0; a load leaves the voice as it would be without them */
            memset(&was, 0x55, sizeof was);
            play_voice_start(&voice, v);
            voice_save27(&was, v, &voice);
            for (k = 0; k < STORE_LOOP_MACROS_GONE; k++)
                ok &= was.loop_macro_gone[v][k] == 0;
            memset(&back, 0x33, sizeof back);
            voice_load27(&was, v, &back);
            for (k = 0; k < STORE_LOOP_MACROS_GONE; k++)
                was.loop_macro_gone[v][k] = 0x6B6B;
            memset(&voice, 0x33, sizeof voice);
            voice_load27(&was, v, &voice);
            ok &= !memcmp(&back, &voice, sizeof voice);
        }
        check("the loop macros' places: a save writes 0 there, a load does not read them", ok);
        real_values(&was);                      /* a record of layout 23, sealed as its firmware did: its values packed, and the byte after the fines whatever it was (the padding) */
        was.howl[2][DRONE_HOWL_PITCH] = 31u ^ drone_howl_spec[DRONE_HOWL_PITCH].start;
        was.howl[0][DRONE_HOWL_MIX] = 100u ^ drone_howl_spec[DRONE_HOWL_MIX].start;
        was.howl_fine[3] = 77;
        was.play[1].knob[PLAY_TONE] = 9;
        memories_used(&was, 4, 2);
        expected = was;
        as_v33_27(&expected);                   /* its sequencer in layout 30's law, its mixer on the curve */
        memset(was.loop_macro_gone, 0x6B, sizeof was.loop_macro_gone);
        memset(&old, 0, sizeof old);
        ok = store_pack(&was, STORE_VALUES_V23, old.values, sizeof old.values) > 0;
        old.magic = STORE_MAGIC;
        old.layout = 23;
        old.count = 4;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[1], &taken);
        ok &= store_valid(&slots[1]) && store_newest(slots) == 1 && !memcmp(taken.loop_macro_gone, no_macro, sizeof no_macro);
        check("a layout 23 record is a saved one: every loop macro's place 0, every other value as saved, the howls and fines too, byte for byte", ok && !memcmp(&taken, &expected, sizeof taken));
        memset(&old, 0, sizeof old);            /* a layout 23 record whose zeros run past its values' end (into the loop macros): no saved one */
        for (v = 1, k = 0; k + 255u <= STORE_VALUES_V23; k += 255u, v += 2u)
            old.values[v] = 255u;
        old.values[v] = 255u;
        old.magic = STORE_MAGIC;
        old.layout = 23;
        old.check = store_crc(&old, sizeof old);
        check("a layout 23 record whose zeros say more than its values hold: not a saved one", !store_valid(&old));
    }

    /* ---- the envelopes and the VCA (layout 25): the twelve envelopes' values, each as its difference from its start, the LFOs' amounts onto their sixteen knobs, then each voice's VCA, its
     * level (100 less it), the LFOs' and the envelopes' amounts onto it, after the loop macros. A record of layout 24 has the values before them: every envelope at its start, every VCA at
     * 100 % with no amount (it sounds as before), every other value as saved ---- */
    {
        static store_values_v27_t was, expected, taken;
        static store_record_t old;
        static const uint8_t no_env[DRONE_ENVS][DRONE_ENV_NPARAM];
        static uint8_t knob[DRONE_ENVS][DRONE_ENV_NPARAM], back_knob[DRONE_ENVS][DRONE_ENV_NPARAM];
        play_voice_t voice, back;
        uint32_t v, k, e;
        int ok = 1;
        check("layout 24's values are the 18180 bytes before the envelopes", STORE_VALUES_V24 == 18180u && STORE_VALUES_V24 == offsetof(store_values_v27_t, env)
              && STORE_VALUES_V24 == offsetof(store_values_v27_t, loop_macro_gone) + sizeof was.loop_macro_gone);
        static const uint8_t no_env_now[DRONE_ENVS][DRONE_ENV_NPARAM];
        for (e = 0; e < DRONE_ENVS; e++)        /* layout 29's envelopes at their start are all zeros in the values; set, each comes back; a value past its top comes back at its top */
            for (k = 0; k < DRONE_ENV_NPARAM; k++)
                knob[e][k] = (uint8_t)drone_env_start(e, k);
        memset(&now_in, 0x55, sizeof now_in);
        store_envs_save(&now_in, knob);
        ok &= !memcmp(now_in.env, no_env_now, sizeof no_env_now) && !memcmp(now_in.env_v28, no_env, sizeof no_env);     /* layout 28's places 0 */
        for (e = 0; e < DRONE_ENVS; e++)
            for (k = 0; k < DRONE_ENV_NPARAM; k++)
                knob[e][k] = (uint8_t)((e * 7u + k * 3u) % (drone_env_spec[k].top + 1u));
        store_envs_save(&now_in, knob);
        store_envs_load(&now_in, back_knob);
        ok &= !memcmp(back_knob, knob, sizeof knob);
        now_in.env[5][DRONE_ENV_SUSTAIN] = (uint8_t)(200u ^ drone_env_spec[DRONE_ENV_SUSTAIN].start);
        store_envs_load(&now_in, back_knob);
        ok &= back_knob[5][DRONE_ENV_SUSTAIN] == 100u;
        check("the envelopes: at their start all zeros in the values; set, each value comes back; past its top, at its top", ok);
        for (v = 0, ok = 1; v < DRONE_VOICES; v++) {   /* a voice's VCA goes into the values as it is and comes back; a level past its end comes back at 0 % */
            memset(&was, 0x55, sizeof was);
            play_voice_start(&voice, v);
            voice_save27(&was, v, &voice);
            ok &= !was.vca_less[v] && row_none(was.vca_bank[v]) && row_none(was.vca_env[v]);
            voice.vca_less = (uint8_t)(10u * v);
            ok &= knob_mod_set(voice.vca_mod, KNOB_FROM_LFO + v, -100) && knob_mod_set(voice.vca_mod, KNOB_FROM_ENV + 11u - v, 37);
            voice_save27(&was, v, &voice);
            memset(&back, 0x33, sizeof back);
            voice_load27(&was, v, &back);
            ok &= back.vca_less == voice.vca_less && !memcmp(back.vca_mod, voice.vca_mod, sizeof voice.vca_mod);
            was.vca_less[v] = 230;
            voice_load27(&was, v, &back);
            ok &= back.vca_less == DRONE_VCA_TOP;
        }
        check("a voice's VCA: at its start all zeros in the values; set, it comes back; a level past its end comes back at 0 %", ok);
        real_values(&was);                      /* a save with every envelope's value and every VCA set: it fits and comes back byte for byte */
        memories_used(&was, 4, 2);
        for (e = 0; e < DRONE_ENVS; e++)
            for (k = 0; k < DRONE_ENV_NPARAM; k++)
                was.env[e][k] = (uint8_t)(1u + e + k);
        for (e = 0; e < DRONE_ENVS; e++)
            was.env_amount[e][e % DRONE_ENV_NCABLED][(e + 3u) % DRONE_BANK_LFOS] = (int8_t)(e * 9u) - 50;
        for (v = 0; v < DRONE_VOICES; v++) {
            was.vca_less[v] = (uint8_t)(20u * v);
            for (k = 0; k < DRONE_BANK_LFOS; k++)
                was.vca_bank[v][k] = (int8_t)(k % 3u ? 0 : 10 + (int32_t)k), was.vca_env[v][k] = (int8_t)(k % 4u ? 0 : -20 - (int32_t)v);
        }
        was = capped(&was);                     /* each VCA's three largest of its seven, as layout 28 keeps them */
        check("every envelope and every VCA set: the save fits, and comes back byte for byte", seal28(&slots[0], &was, 12) && store_valid(&slots[0])
              && (take27(&slots[0], &taken), 1) && !memcmp(&taken, &was, sizeof was));
        real_values(&was);                      /* a record of layout 24, sealed as its firmware did: its values packed, nothing after its loop macros */
        was.howl_fine[3] = 77;
        was.play[1].knob[PLAY_TONE] = 9;
        memories_used(&was, 4, 2);
        expected = was;
        as_v33_27(&expected);                   /* its sequencer in layout 30's law, its mixer on the curve */
        memset(was.env, 0x6B, (size_t)(sizeof was - offsetof(store_values_v27_t, env)));
        memset(&old, 0, sizeof old);
        ok = store_pack(&was, STORE_VALUES_V24, old.values, sizeof old.values) > 0;
        old.magic = STORE_MAGIC;
        old.layout = 24;
        old.count = 4;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[1], &taken);
        ok &= store_valid(&slots[1]) && store_newest(slots) == 1 && !memcmp(taken.env, no_env, sizeof no_env);
        for (v = 0; v < DRONE_VOICES; v++)
            ok &= !taken.vca_less[v] && row_none(taken.vca_bank[v]) && row_none(taken.vca_env[v]);
        check("a layout 24 record is a saved one: every envelope at its start, every VCA at 100 % with no amount, every other value as saved, byte for byte", ok && !memcmp(&taken, &expected, sizeof taken));
        memset(&old, 0, sizeof old);            /* a layout 24 record whose zeros run past its values' end (into the envelopes): no saved one */
        for (v = 1, k = 0; k + 255u <= STORE_VALUES_V24; k += 255u, v += 2u)
            old.values[v] = 255u;
        old.values[v] = 255u;
        old.magic = STORE_MAGIC;
        old.layout = 24;
        old.check = store_crc(&old, sizeof old);
        check("a layout 24 record whose zeros say more than its values hold: not a saved one", !store_valid(&old));
        real_values(&was);                      /* the swap of two voices takes their VCA with them */
        for (v = 0; v < DRONE_VOICES; v++) {
            was.vca_less[v] = (uint8_t)(10u * v);
            was.vca_bank[v][0] = (int8_t)(v + 1u);
            was.vca_env[v][5] = (int8_t)(-1 - (int32_t)v);
        }
        voices_swap27(&was, 1, 4);
        check("the swap of two voices moves their VCA, its level and its amounts, and no other's", was.vca_less[1] == 40 && was.vca_less[4] == 10 && was.vca_bank[1][0] == 5
              && was.vca_bank[4][0] == 2 && was.vca_env[1][5] == -5 && was.vca_env[4][5] == -2 && was.vca_less[0] == 0 && was.vca_less[2] == 20 && was.vca_bank[3][0] == 4);
    }

    /* ---- the designed knobs (layout 26): each voice's 64 places at the values' end. A record of layout 25 has the values before them (its one byte of padding is the first place's):
     * every place 0 (a FLOOR, designed now, is dialed again), and a memory of FLOOR keeps its SPEED and GRIT from their start of now, so they come back as they were kept ---- */
    {
        static store_values_v27_t was, expected, taken;
        static store_record_t old;
        static const uint8_t no_place[DRONE_VOICES][DESIGN_SLOTS];
        play_voice_t voice, back;
        uint32_t v, k;
        int ok = 1;
        check("layout 25's values are the 20838 bytes before the designed knobs, the padding byte at their end in them (as its firmware wrote them)", STORE_VALUES_V25 == 20838u
              && STORE_VALUES_V25 == 2u * ((offsetof(store_values_v27_t, design_place) + 1u) / 2u) && offsetof(store_values_v27_t, design_place) + sizeof no_place <= sizeof(store_values_v27_t));
        for (v = 0; v < DRONE_VOICES; v++) {     /* a voice's places go into the values as they are and come back; a place past 127 comes back at 127 */
            memset(&was, 0x55, sizeof was);
            play_voice_start(&voice, v);
            voice_save27(&was, v, &voice);
            ok &= !memcmp(was.design_place[v], no_place[v], sizeof no_place[v]);
            for (k = 0; k < DESIGN_SLOTS; k++)
                voice.design_place[k] = (uint8_t)((k * 2u + v) % 128u);
            voice_save27(&was, v, &voice);
            memset(&back, 0x33, sizeof back);
            voice_load27(&was, v, &back);
            ok &= !memcmp(back.design_place, voice.design_place, sizeof voice.design_place);
            was.design_place[v][9] = 200;
            voice_load27(&was, v, &back);
            ok &= back.design_place[9] == 127;
        }
        check("a voice's designed knobs: at their start all zeros in the values; set, they come back; past 127, at 127", ok);
        real_values(&was);                      /* every place of every voice set: it fits and comes back byte for byte */
        memories_used(&was, 4, 2);
        for (v = 0; v < DRONE_VOICES; v++)
            for (k = 0; k < DESIGN_SLOTS; k++)
                was.design_place[v][k] = (uint8_t)(1u + (k + v) % 127u);
        check("every designed knob of every voice set: the save fits, and comes back byte for byte", seal28(&slots[0], &was, 12) && store_valid(&slots[0])
              && (take27(&slots[0], &taken), 1) && !memcmp(&taken, &was, sizeof was));
        real_values(&was);                      /* a record of layout 25, sealed as its firmware did: its values packed, the byte after the VCAs whatever it was (the padding) */
        was.vca_less[2] = 40;
        was.env[1][DRONE_ENV_DECAY] = 9;
        was.play[0].knob[PLAY_SPEED] = 12;     /* a FLOOR's MOV place then: left as it is */
        was.style_memory[1][STYLE_FLOOR].knob[PLAY_STYLE] = STYLE_MEMORY_KEPT;    /* OP2's FLOOR left once: its MOV 10 and GRIT 0 kept as their difference from 0 */
        was.style_memory[1][STYLE_FLOOR].knob[PLAY_SPEED] = 10;
        was.style_memory[1][STYLE_FLOOR].knob[PLAY_TONE] = 5;
        was.style_memory[2][STYLE_FLOOR].knob[PLAY_SPEED] = 10;   /* never left: nothing kept, left as it is */
        expected = was;
        as_v33_27(&expected);                   /* its sequencer in layout 30's law, its mixer on the curve */
        expected.style_memory[1][STYLE_FLOOR].knob[PLAY_SPEED] = (uint8_t)(was.style_memory[1][STYLE_FLOOR].knob[PLAY_SPEED] ^ PLAY_KNOB_MIDDLE);
        expected.style_memory[1][STYLE_FLOOR].knob[PLAY_GRIT] = PLAY_KNOB_MIDDLE;
        memset(was.design_place, 0x6B, sizeof was.design_place);
        memset(&old, 0, sizeof old);
        ok = store_pack(&was, STORE_VALUES_V25, old.values, sizeof old.values) > 0;
        old.magic = STORE_MAGIC;
        old.layout = 25;
        old.count = 4;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[1], &taken);
        ok &= store_valid(&slots[1]) && store_newest(slots) == 1 && !memcmp(taken.design_place, no_place, sizeof no_place);
        check("a layout 25 record is a saved one: every designed knob 0, every other value as saved, byte for byte, but FLOOR's kept memories", ok && !memcmp(&taken, &expected, sizeof taken));
        {
            play_voice_t floor_voice = { .knob = { [PLAY_STYLE] = STYLE_REED } };
            style_memory_t memory[STYLE_NSTYLE];
            static store_values_t now;
            uint8_t gain = 100;
            to28(&taken, &now);
            memcpy(memory, now.style_memory[1], sizeof memory);
            play_style_set(&floor_voice, &gain, memory, STYLE_FLOOR);
            check("and a FLOOR kept by layout 25 comes back as it was kept: MOV 10 as SPEED 10, GRIT 0, TONE 5", floor_voice.knob[PLAY_SPEED] == 10 && floor_voice.knob[PLAY_GRIT] == 0
                  && floor_voice.knob[PLAY_TONE] == (5 ^ PLAY_KNOB_MIDDLE));
        }
        memset(&old, 0, sizeof old);            /* a layout 25 record whose zeros run past its values' end (into the designed knobs): no saved one */
        for (v = 1, k = 0; k + 255u <= STORE_VALUES_V25; k += 255u, v += 2u)
            old.values[v] = 255u;
        old.values[v] = 255u;
        old.magic = STORE_MAGIC;
        old.layout = 25;
        old.check = store_crc(&old, sizeof old);
        check("a layout 25 record whose zeros say more than its values hold: not a saved one", !store_valid(&old));
        real_values(&was);                      /* the swap of two voices takes their places with them */
        for (v = 0; v < DRONE_VOICES; v++)
            was.design_place[v][0] = (uint8_t)(v + 1u), was.design_place[v][63] = (uint8_t)(100u + v);
        voices_swap27(&was, 1, 4);
        check("the swap of two voices moves their designed knobs, and no other's", was.design_place[1][0] == 5 && was.design_place[4][0] == 2 && was.design_place[1][63] == 104
              && was.design_place[4][63] == 101 && was.design_place[0][0] == 1 && was.design_place[2][63] == 102 && was.design_place[3][0] == 4);
    }

    /* ---- the designed knobs' cables (layout 27; knob.h, Kevin 2026-12-17: "A knob is a global function to any parameters ... the lfo and the envelope"): each voice's three cables of each of
     * its 64 knobs at the values' end. A record of layout 26 has the values before them: every cable empty, so no saved patch changes its sound ---- */
    {
        static store_values_v27_t was, taken, expected;
        static store_record_t old;
        static const knob_mod_t no_cable[DRONE_VOICES][DESIGN_SLOTS][KNOB_MODS];
        play_voice_t voice, back;
        uint32_t v, k, m;
        int ok = 1;
        check("layout 26's values are the 21158 bytes before the cables, the padding byte at their end in them (as its firmware wrote them: the first cable's source now)", STORE_VALUES_V26 == 21158u
              && STORE_VALUES_V26 == 2u * ((offsetof(store_values_v27_t, design_mod) + 1u) / 2u) && offsetof(store_values_v27_t, design_mod) + sizeof no_cable <= sizeof(store_values_v27_t));
        for (v = 0; v < DRONE_VOICES; v++) {     /* a voice's cables go into the values as they are and come back; one that is none or not ours comes back empty */
            memset(&was, 0x55, sizeof was);
            play_voice_start(&voice, v);
            voice_save27(&was, v, &voice);
            ok &= !memcmp(was.design_mod[v], no_cable[v], sizeof no_cable[v]);
            for (k = 0; k < DESIGN_SLOTS; k++)
                for (m = 0; m < KNOB_MODS; m++)
                    voice.design_mod[k][m] = (knob_mod_t){ (uint8_t)(KNOB_FROM_LFO + (k + m + v) % (KNOB_FROM_END - 1u)), (int8_t)((int32_t)((k * 7u + m + v) % 200u) - 100) };
            for (k = 0; k < DESIGN_SLOTS; k++)
                for (m = 0; m < KNOB_MODS; m++)
                    if (!voice.design_mod[k][m].amount)
                        voice.design_mod[k][m].from = 0;
            voice_save27(&was, v, &voice);
            memset(&back, 0x33, sizeof back);
            voice_load27(&was, v, &back);
            ok &= !memcmp(back.design_mod, voice.design_mod, sizeof voice.design_mod);
        }
        for (v = 0; v < DRONE_VOICES; v++) {     /* cables that are not whole, in a record: the take makes them whole (store_cables_taken), a voice loads them so */
            memset(&was, 0, sizeof was);
            was.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
            was.design_mod[v][9][0] = (knob_mod_t){ KNOB_FROM_END, 50 };
            was.design_mod[v][9][1] = (knob_mod_t){ KNOB_FROM_LFO, 0 };
            was.design_mod[v][9][2] = (knob_mod_t){ KNOB_FROM_ENV, 120 };
            was.design_mod[v][10][0] = (knob_mod_t){ KNOB_FROM_ENV, -128 };
            was.design_mod[v][11][0] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 30 };
            was.design_mod[v][11][2] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 40 };      /* a source twice on a knob: the second goes */
            ok &= seal28(&slots[0], &was, 9) && store_valid(&slots[0]);
            take27(&slots[0], &was);
            voice_load27(&was, v, &back);
            ok &= !back.design_mod[9][0].from && !back.design_mod[9][0].amount && !back.design_mod[9][1].from && !back.design_mod[9][1].amount
                  && back.design_mod[9][2].from == KNOB_FROM_ENV && back.design_mod[9][2].amount == 100 && back.design_mod[10][0].amount == -100
                  && back.design_mod[11][0].amount == 30 && !back.design_mod[11][2].from && !back.design_mod[11][2].amount;
        }
        check("a voice's cables: none at its start, all zeros in the values; set, they come back; from nothing or past the 24 sources, or no amount: empty; an amount past 100: 100", ok);
        real_values(&was);                      /* three cables on each of the eight knobs of every voice (Kevin's FLOOR has eight), with memories in use: it fits, and comes back */
        memories_used(&was, 4, 2);
        for (v = 0; v < DRONE_VOICES; v++)
            for (k = 0; k < 8u; k++)
                for (m = 0; m < KNOB_MODS; m++)
                    was.design_mod[v][k][m] = (knob_mod_t){ (uint8_t)(KNOB_FROM_LFO + (k * 3u + m) % 24u), (int8_t)(10 + (int32_t)(v + k + m)) };
        check("three cables on each of eight knobs of every voice: the save fits, and comes back byte for byte", seal28(&slots[0], &was, 13) && store_valid(&slots[0])
              && (take27(&slots[0], &taken), 1) && !memcmp(&taken, &was, sizeof was));
        real_values(&was);                      /* a record of layout 26, sealed as its firmware did: its values packed */
        was.design_place[2][5] = 99;
        was.vca_env[1][3] = -40;
        memset(&old, 0, sizeof old);
        ok = store_pack(&was, STORE_VALUES_V26, old.values, sizeof old.values) > 0;
        old.magic = STORE_MAGIC;
        old.layout = 26;
        old.count = 5;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        memset(&taken, 0x55, sizeof taken);
        take27(&slots[1], &taken);
        ok &= store_valid(&slots[1]) && store_newest(slots) == 1 && !memcmp(taken.design_mod, no_cable, sizeof no_cable);
        expected = was;
        as_v33_27(&expected);                   /* its sequencer in layout 30's law, its mixer on the curve */
        check("a layout 26 record is a saved one: every cable empty, every other value as saved, byte for byte", ok && !memcmp(&taken, &expected, STORE_VALUES_V26));
        memset(&old, 0, sizeof old);            /* a layout 26 record whose zeros run past its values' end (into the cables): no saved one */
        for (v = 1, k = 0; k + 255u <= STORE_VALUES_V26; k += 255u, v += 2u)
            old.values[v] = 255u;
        old.values[v] = 255u;
        old.magic = STORE_MAGIC;
        old.layout = 26;
        old.check = store_crc(&old, sizeof old);
        check("a layout 26 record whose zeros say more than its values hold: not a saved one", !store_valid(&old));
        real_values(&was);                      /* the swap of two voices takes their cables with them */
        for (v = 0; v < DRONE_VOICES; v++)
            was.design_mod[v][0][0] = (knob_mod_t){ (uint8_t)(v + 1u), 10 }, was.design_mod[v][63][2] = (knob_mod_t){ (uint8_t)(13u + v), -10 };
        voices_swap27(&was, 1, 4);
        check("the swap of two voices moves their cables, and no other's", was.design_mod[1][0][0].from == 5 && was.design_mod[4][0][0].from == 2 && was.design_mod[1][63][2].from == 17
              && was.design_mod[4][63][2].from == 14 && was.design_mod[0][0][0].from == 1 && was.design_mod[2][63][2].from == 15 && was.design_mod[3][0][0].from == 4);
    }

    /* ---- step 2 of Kevin's plan (2026-12-17): layout 28 has each knob's three cables (knob.h) where layout 27 had its row of twelve amounts. A record of layout 27 is taken with each row as
     * its knob's cables: three sources or fewer, the same amounts, so the same sound; more, its three largest (each held within -100 .. 100 first; a tie: the lower source, an LFO before an
     * envelope), in the order of the sources. Every other value as it was ---- */
    {
        static store_values_v27_t was, back, want;
        static store_values_t taken, expected;
        static store_record_t old;
        uint32_t ok;
        real_values(&was);                      /* a few amounts, one on a knob (real_values) */
        memories_used(&was, 4, 2);
        was.play[2].bank_amount[PLAY_BANKED_GRIT][0] = 7, was.play[2].bank_amount[PLAY_BANKED_GRIT][5] = -70, was.play[2].bank_amount[PLAY_BANKED_GRIT][11] = 100;
        was.tempo_amount[9] = -33;
        was.kick_amount[store_kick_place_of(DRONE_KICK_DRIVE)][1] = 12, was.kick_amount[store_kick_place_of(DRONE_KICK_DRIVE)][2] = 13;
        was.env_amount[11][DRONE_ENV_GATE - DRONE_ENV_ATTACK][4] = -60;
        was.vca_less[3] = 40, was.vca_bank[3][2] = 25, was.vca_env[3][7] = -25;
        memset(&old, 0, sizeof old);            /* sealed as layout 27's firmware did: all its values packed, then zeros */
        ok = store_pack(&was, STORE_VALUES_V27, old.values, sizeof old.values) > 0u;
        old.magic = STORE_MAGIC, old.layout = 27, old.count = 6;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[1], &old, sizeof old);
        ok &= store_valid(&slots[1]) && store_newest(slots) == 1 && store_size(27) == sizeof(store_record_t);
        take27(&slots[1], &back);
        want = was;
        as_v33_27(&want);                       /* its sequencer in layout 30's law, its mixer on the curve */
        check("a layout 27 record with three amounts or fewer on each knob: a saved one, and every value comes back as it was, each row of amounts as its cables, byte for byte",
              ok && !memcmp(&back, &want, sizeof was));
        take28(&slots[1], &taken);
        check("and as cables: GRIT's three, in the order of the LFOs; the VCA's LFO and envelope on one knob", taken.play[2].banked_mod[PLAY_BANKED_GRIT][0].from == KNOB_FROM_LFO
              && taken.play[2].banked_mod[PLAY_BANKED_GRIT][0].amount == 7 && taken.play[2].banked_mod[PLAY_BANKED_GRIT][1].from == KNOB_FROM_LFO + 5u
              && taken.play[2].banked_mod[PLAY_BANKED_GRIT][2].from == KNOB_FROM_LFO + 11u && taken.play[2].banked_mod[PLAY_BANKED_GRIT][2].amount == 100
              && taken.vca_mod[3][0].from == KNOB_FROM_LFO + 2u && taken.vca_mod[3][0].amount == 25 && taken.vca_mod[3][1].from == KNOB_FROM_ENV + 7u
              && taken.vca_mod[3][1].amount == -25 && !taken.vca_mod[3][2].from && !taken.vca_mod[3][2].amount);

        /* more than three: the three largest stay */
        was.play[0].bank_amount[PLAY_BANKED_TONE][2] = 0;     /* real_values' one: the row is these five */
        was.play[0].bank_amount[PLAY_BANKED_TONE][1] = 10, was.play[0].bank_amount[PLAY_BANKED_TONE][4] = -90, was.play[0].bank_amount[PLAY_BANKED_TONE][6] = 30;
        was.play[0].bank_amount[PLAY_BANKED_TONE][8] = 90, was.play[0].bank_amount[PLAY_BANKED_TONE][11] = -5;
        was.style_memory[1][STYLE_GLASS].bank_amount[PLAY_BANKED_HP][0] = 127, was.style_memory[1][STYLE_GLASS].bank_amount[PLAY_BANKED_HP][3] = 100;
        was.style_memory[1][STYLE_GLASS].bank_amount[PLAY_BANKED_HP][9] = -100, was.style_memory[1][STYLE_GLASS].bank_amount[PLAY_BANKED_HP][10] = 99;
        was.bank_amount[3][DRONE_BANK_TO_LEVEL][2] = 40, was.bank_amount[3][DRONE_BANK_TO_LEVEL][3] = -40, was.bank_amount[3][DRONE_BANK_TO_LEVEL][7] = 40;
        was.bank_amount[3][DRONE_BANK_TO_LEVEL][9] = 40;
        was.kick_seq_amount[STORE_V29_GATE][0] = 1, was.kick_seq_amount[STORE_V29_GATE][1] = 2, was.kick_seq_amount[STORE_V29_GATE][2] = 3, was.kick_seq_amount[STORE_V29_GATE][3] = 4;
        was.vca_bank[3][11] = 50, was.vca_env[3][0] = 50, was.vca_env[3][5] = -60;
        memset(&old, 0, sizeof old);
        ok = store_pack(&was, STORE_VALUES_V27, old.values, sizeof old.values) > 0u;
        old.magic = STORE_MAGIC, old.layout = 27, old.count = 7;
        old.check = store_crc(&old, sizeof old);
        memcpy(&slots[1], &old, sizeof old);
        take28(&slots[1], &taken);
        to28(&was, &expected);
        store_values_from_28(&expected);        /* and the envelopes' sequencers as SEQs (layout 29: below) */
        store_values_from_29(&expected);        /* and the sequencers' new law (layout 30: below) */
        store_mixer_from_32(&expected);         /* and the mixer on the curve (layout 33) */
        ok &= !memcmp(&taken, &expected, sizeof taken);     /* every value but the cut rows as it was (store_values_from_27 is the store's own: below, the cuts themselves) */
        check("a row of five: its three largest, -90, 30 and 90, in the order of the LFOs", ok && taken.play[0].banked_mod[PLAY_BANKED_TONE][0].from == KNOB_FROM_LFO + 4u
              && taken.play[0].banked_mod[PLAY_BANKED_TONE][0].amount == -90 && taken.play[0].banked_mod[PLAY_BANKED_TONE][1].from == KNOB_FROM_LFO + 6u
              && taken.play[0].banked_mod[PLAY_BANKED_TONE][2].from == KNOB_FROM_LFO + 8u && taken.play[0].banked_mod[PLAY_BANKED_TONE][2].amount == 90);
        check("a style's memory: 127 is 100 before the ranking, so LFOs 1, 4 and 10 at 100 stay, 99 goes; 127 is held to 100",
              taken.style_memory[1][STYLE_GLASS].banked_mod[PLAY_BANKED_HP][0].from == KNOB_FROM_LFO && taken.style_memory[1][STYLE_GLASS].banked_mod[PLAY_BANKED_HP][0].amount == 100
              && taken.style_memory[1][STYLE_GLASS].banked_mod[PLAY_BANKED_HP][1].from == KNOB_FROM_LFO + 3u
              && taken.style_memory[1][STYLE_GLASS].banked_mod[PLAY_BANKED_HP][2].from == KNOB_FROM_LFO + 9u);
        check("the bank's own knob: four at 40, the three lower LFOs stay", taken.bank_mod[3][DRONE_BANK_TO_LEVEL][0].from == KNOB_FROM_LFO + 2u
              && taken.bank_mod[3][DRONE_BANK_TO_LEVEL][1].from == KNOB_FROM_LFO + 3u && taken.bank_mod[3][DRONE_BANK_TO_LEVEL][2].from == KNOB_FROM_LFO + 7u);
        check("the sequencer's knob: 1 2 3 4, the three largest", taken.kick_seq_mod[KICKSEQ_GATE][0].amount == 2 && taken.kick_seq_mod[KICKSEQ_GATE][2].amount == 4);
        check("the VCA: its LFOs and envelopes ranked together, an LFO before an envelope at a tie: -60 on ENV 6, then 50 on LFO 12 and 50 on ENV 1; 25 and -25 go",
              taken.vca_mod[3][0].from == KNOB_FROM_LFO + 11u && taken.vca_mod[3][0].amount == 50 && taken.vca_mod[3][1].from == KNOB_FROM_ENV
              && taken.vca_mod[3][2].from == KNOB_FROM_ENV + 5u && taken.vca_mod[3][2].amount == -60);
        check("layout 28's values are smaller: 13538 bytes, of 23078 (store_values_from_27 makes them in the same RAM); layout 29's 15758, in the same room",
              STORE_VALUES_V28 == 13538u && STORE_VALUES_V30 == 15758u && sizeof(store_values_v27_t) == 23078u && sizeof(store_room_t) == sizeof(store_values_v27_t));
    }


    /* ---- layout 29 (Kevin, 2026-12-18: "I no longer want an integrated sequencer inside the envelopes. The envelopes will be triggered either by LFOs or by sequencers"): SEQ 1 .. 12, each
     * envelope's ADSR, curves and TRIGGER, each bank LFO's TRIGGER, after all of layout 28's values. A record of layout 28 or older: each ENV n's sequencer as SEQ n, its TRIGGER SEQ n ---- */
    {
        static store_values_t taken, saved;
        static uint8_t old_values[STORE_VALUES_V28], seq[KICKSEQ_NVALUE], seq_back[DRONE_SEQS][KICKSEQ_NVALUE], env_back[DRONE_ENVS][DRONE_ENV_NPARAM];
        static uint8_t bank[DRONE_BANK_LFOS][DRONE_BANK_NPARAM], bank_back[DRONE_BANK_LFOS][DRONE_BANK_NPARAM], seqs[DRONE_SEQS][KICKSEQ_NVALUE], envs[DRONE_ENVS][DRONE_ENV_NPARAM];
        static knob_mod_t bank_mod[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][KNOB_MODS], bank_mod_back[DRONE_BANK_LFOS][DRONE_BANK_NCABLED][KNOB_MODS];
        static store_record_t old;
        uint8_t was_env[STORE_ENV_V28];
        uint32_t e, k, l, n, at = 0, zeros = 1, others = 1;
        unsigned byte;
        int ok = 1;
        char path[1024];
        FILE *hex;
        snprintf(path, sizeof path, "%.*s%s", (int)(strlen(__FILE__) - strlen("store_test.c")), __FILE__, "patch_kevin_2026-12-18_layout28.hex");     /* beside this file */
        hex = fopen(path, "r");
        check("Kevin's patch of 2026-12-18 (layout 28, read over serial V): the fixture is there", hex != 0);
        while (hex && at < STORE_VALUES_V28 && fscanf(hex, "%2x", &byte) == 1)
            old_values[at++] = (uint8_t)byte;
        if (hex)
            fclose(hex);
        check("and it is layout 28's values whole: 13538 bytes", at == STORE_VALUES_V28 && STORE_VALUES_V28 == 13538u);
        memset(&old, 0, sizeof old);            /* sealed as layout 28's firmware did: its values packed, then zeros */
        ok &= store_pack(old_values, STORE_VALUES_V28, old.values, sizeof old.values) > 0u;
        old.magic = STORE_MAGIC, old.layout = 28, old.count = 41;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        ok &= store_valid(&slots[0]) && store_newest(slots) == 0 && store_size(28) == sizeof(store_record_t);
        take28(&slots[0], &taken);
        his_channels_converted("his patch of 2026-12-18 (layout 28): each level, each send and each GAIN he left in a style loads within the spec's bound, at the same loudness", old_values, &taken);
        store_seqs_load(&taken, seq_back);
        store_envs_load(&taken, env_back);
        store_bank_load(&taken, bank_back, bank_mod_back);
        store_seq_from_29(old_values + offsetof(store_values_t, kick_seq), seq);
        memcpy(&saved, old_values, sizeof old_values);  /* and his mixer on the curve (T-032 part 1: his_channels_converted above checks each value's loudness) */
        store_mixer_from_32(&saved);
        check("Kevin's patch: a saved record of layout 28, taken (its kick's sequencer in layout 30's law, its mixer on the curve)", ok && !memcmp(&taken, &saved, offsetof(store_values_t, kick_seq))
              && !memcmp(taken.kick_seq, seq, sizeof seq) && !memcmp(&taken.style_memory, (const uint8_t *)&saved + offsetof(store_values_t, style_memory),
                                                                       offsetof(store_values_t, env_v28) - offsetof(store_values_t, style_memory)) && taken.tempo == 120);
        check("his ENV 1: its ADSR as it was (ATK 4, DCY 60, SUS 40, REL 50), its curves LIN, its TRIGGER SEQ 1, THRESH 0 %, SLOPE RISE, GATE OPEN",
              env_back[0][DRONE_ENV_ATTACK] == 4 && env_back[0][DRONE_ENV_DECAY] == 60 && env_back[0][DRONE_ENV_SUSTAIN] == 40 && env_back[0][DRONE_ENV_RELEASE] == 50
              && env_back[0][DRONE_ENV_ATTACK_CURVE] == DRONE_ENV_LIN && env_back[0][DRONE_ENV_DECAY_CURVE] == DRONE_ENV_LIN && env_back[0][DRONE_ENV_RELEASE_CURVE] == DRONE_ENV_LIN
              && env_back[0][DRONE_ENV_TRIGGER] == DRONE_TRIG_SEQ && env_back[0][DRONE_ENV_THRESH] == DRONE_THRESH_ZERO && env_back[0][DRONE_ENV_SLOPE] == DRONE_SLOPE_RISE
              && env_back[0][DRONE_ENV_GATE] == DRONE_GATE_OPEN);
        /* its sequencer (synced, a step a beat, no pattern, PHASE 112: a trig 1/8 of a beat after each beat, GATE 100 %): 1/32, 8 steps a beat, one hit on step 1; then layout 30's law */
        check("his ENV 1's sequencer as SEQ 1 (28 to 29 to 30): 1/32, STEPS 8, HITS 1, ROT 1 (PHASE 112 put its step 7/8 earlier: a trig 1/8 after the beat), GATE 127 (8 steps), LIN, no GRID",
              seq_back[0][KICKSEQ_LENGTH] == 5 && seq_back[0][KICKSEQ_STEPS] == 8 && seq_back[0][KICKSEQ_HITS] == 1 && seq_back[0][KICKSEQ_ROT] == 1
              && seq_back[0][KICKSEQ_GATE] == 127 && seq_back[0][KICKSEQ_CURVE] == 64 && seq_back[0][KICKSEQ_GRID] == 0 && seq_back[0][KICKSEQ_SHAPE] == 0
              && seq_back[0][KICKSEQ_CYCLES] == kickseq_spec[KICKSEQ_CYCLES].start && seq_back[0][KICKSEQ_DEPTH] == 0 && seq_back[0][KICKSEQ_DICE] == 0);
        for (e = 1; e < DRONE_ENVS; e++)        /* the others at the old start: a trig a beat, GATE 50 %: 4 steps of 1/32, 113 */
            others &= env_back[e][DRONE_ENV_TRIGGER] == DRONE_TRIG_SEQ + e && env_back[e][DRONE_ENV_ATTACK] == 34 && seq_back[e][KICKSEQ_LENGTH] == 5
                      && seq_back[e][KICKSEQ_STEPS] == 8 && seq_back[e][KICKSEQ_HITS] == 1 && seq_back[e][KICKSEQ_ROT] == 0 && seq_back[e][KICKSEQ_GATE] == 113;
        check("the other envelopes, at the old start: each from its SEQ, a trig on the beat, its GATE half the beat", others);
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            zeros &= bank_back[l][DRONE_BANK_TRIGGER] == DRONE_TRIG_OFF && bank_back[l][DRONE_BANK_THRESH] == DRONE_THRESH_ZERO && !knob_mod_on(&bank_mod_back[l][DRONE_BANK_TO_TRIGGER][0]);
        check("every LFO's TRIGGER OFF, and the cables from ENV 1 that he had (OP2's designed knob 5 +50, OP3's -33, the kick's CLICK +36) as they were", zeros
              && knob_mod_amount(taken.design_mod[1][4], KNOB_FROM_ENV) == 50 && knob_mod_amount(taken.play[2].banked_mod[5], KNOB_FROM_ENV) == -33
              && knob_mod_amount(taken.kick_mod[store_kick_place_of(DRONE_KICK_CLICK)], KNOB_FROM_ENV) == 36);

        memset(was_env, 0, sizeof was_env);     /* the law, case by case: an old sequencer's values (as they are) */
        for (k = 0; k < STORE_ENV_V28; k++)
            was_env[k] = store_env_v28_start[k];
        was_env[STORE_V28_RATIO] = 17, was_env[STORE_V28_STEPS] = 4, was_env[STORE_V28_TRIGS] = 3, was_env[STORE_V28_SHIFT] = 1, was_env[STORE_V28_GATE] = 25;    /* 2 a beat */
        store_seq_of_env(was_env, 120, seq);
        ok = seq[STORE_V29_DIVISION] == 5 && seq[STORE_V29_STEPS] == 16 && seq[STORE_V29_HITS] == 3 && seq[STORE_V29_SHIFT] == 4 && seq[STORE_V29_GATE] == 16;
        was_env[STORE_V28_RATIO] = 0, was_env[STORE_V28_PHASE] = 64;   /* a step of 32 beats, 4 cells: no DIVISION has 128 beats of 16 steps or fewer */
        store_seq_of_env(was_env, 120, seq);
        ok &= seq[STORE_V29_DIVISION] == 0 && seq[STORE_V29_STEPS] == 16 && seq[STORE_V29_HITS] == 3 && seq[STORE_V29_SHIFT] == 2 && seq[STORE_V29_GATE] == 16;
        was_env[STORE_V28_SYNC] = 0, was_env[STORE_V28_STEPS] = 0, was_env[STORE_V28_PHASE] = 0, was_env[STORE_V28_RATE] = 52;     /* free, 52: a step of 3 s, 3 beats at 60 BPM */
        store_seq_of_env(was_env, 60, seq);
        ok &= seq[STORE_V29_DIVISION] == 3 && seq[STORE_V29_STEPS] == 12 && seq[STORE_V29_HITS] == 1 && seq[STORE_V29_GATE] == 48 && seq[STORE_V29_PROB] == 127;
        check("an old sequencer as a SEQ of layout 29: the finest DIVISION that fits; with none, 16 steps; a free RATE at the nearest ratio of its tempo", ok);

        memset(&saved, 0, sizeof saved);        /* the cables of the same meaning go onto the SEQ's knobs, the ADSR's stay on it, the others go */
        saved.env_mod_v28[2][STORE_V28_DECAY - STORE_V28_ATTACK][0] = (knob_mod_t){ KNOB_FROM_LFO + 1u, 40 };
        saved.env_mod_v28[2][STORE_V28_TRIGS - STORE_V28_ATTACK][1] = (knob_mod_t){ KNOB_FROM_ENV + 4u, -20 };
        saved.env_mod_v28[2][STORE_V28_PHASE - STORE_V28_ATTACK][0] = (knob_mod_t){ KNOB_FROM_LFO + 6u, 70 };
        saved.env_mod_v28[2][STORE_V28_GATE - STORE_V28_ATTACK][2] = (knob_mod_t){ KNOB_FROM_LFO + 9u, 11 };
        saved.tempo = 90;
        store_values_from_28(&saved);
        for (k = 0, n = 0; k < STORE_V29_NKNOB; k++)
            n += knob_mod_on(&saved.seq_mod[2][k][0]) + knob_mod_on(&saved.seq_mod[2][k][1]) + knob_mod_on(&saved.seq_mod[2][k][2]);
        check("an old sequencer's cables (layout 29): DECAY's on the DECAY, TRIGS' on HITS, GATE's on GATE; PHASE's go", saved.env_mod[2][DRONE_ENV_DECAY][0].from == KNOB_FROM_LFO + 1u
              && saved.seq_mod[2][STORE_V29_HITS][1].from == KNOB_FROM_ENV + 4u && saved.seq_mod[2][STORE_V29_HITS][1].amount == -20
              && saved.seq_mod[2][STORE_V29_GATE][2].amount == 11 && n == 2u);

        for (l = 0; l < DRONE_BANK_LFOS; l++)   /* a record of this layout: every new value set, and its cables, comes back byte for byte */
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                bank[l][k] = (uint8_t)((l * 5u + k * 3u) % (drone_bank_spec[k].top + 1u));
        memset(bank_mod, 0, sizeof bank_mod);
        bank_mod[3][DRONE_BANK_TO_THRESH][1] = (knob_mod_t){ KNOB_FROM_LFO + 7u, -45 };
        bank_mod[11][DRONE_BANK_TO_RATE][0] = (knob_mod_t){ KNOB_FROM_ENV + 2u, 12 };
        for (e = 0; e < DRONE_ENVS; e++)
            for (k = 0; k < DRONE_ENV_NPARAM; k++)
                envs[e][k] = (uint8_t)((e * 11u + k * 7u) % (drone_env_spec[k].top + 1u));
        for (e = 0; e < DRONE_SEQS; e++)
            for (k = 0; k < KICKSEQ_NVALUE; k++)
                seqs[e][k] = (uint8_t)((e * 13u + k * 5u) % (kickseq_spec[k].top + 1u));
        memset(&now_in, 0, sizeof now_in);
        now_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
        store_bank_save(&now_in, bank, bank_mod);
        store_envs_save(&now_in, envs);
        store_seqs_save(&now_in, seqs);
        now_in.env_mod[4][DRONE_ENV_TRIGGER][0] = (knob_mod_t){ KNOB_FROM_LFO + 3u, 100 };
        now_in.seq_mod[9][KICKSEQ_DEPTH][2] = (knob_mod_t){ KNOB_FROM_ENV + 9u, -100 };
        ok = store_seal(&slots[1], &now_in, 50) && store_valid(&slots[1]) && store_newest(slots) == 1;
        memset(&now_out, 0x55, sizeof now_out);
        take28(&slots[1], &now_out);
        store_bank_load(&now_out, bank_back, bank_mod_back);
        store_envs_load(&now_out, env_back);
        store_seqs_load(&now_out, seq_back);
        check("a record of layout 30: the bank's TRIGGERs, the envelopes, the SEQs and their cables come back byte for byte", ok && !memcmp(&now_in, &now_out, sizeof now_in)
              && !memcmp(bank, bank_back, sizeof bank) && !memcmp(bank_mod, bank_mod_back, sizeof bank_mod) && !memcmp(envs, env_back, sizeof envs) && !memcmp(seqs, seq_back, sizeof seqs));
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                bank[l][k] = (uint8_t)drone_bank_spec[k].start;
        for (e = 0; e < DRONE_SEQS; e++)
            for (k = 0; k < KICKSEQ_NVALUE; k++)
                seqs[e][k] = (uint8_t)drone_seq_start(k);
        store_bank_save(&now_in, bank, bank_mod);
        store_seqs_save(&now_in, seqs);
        for (k = 0, zeros = 1; k < sizeof now_in.bank_trig; k++)
            zeros &= !(&now_in.bank_trig[0][0])[k];
        for (k = 0; k < sizeof now_in.seq; k++)
            zeros &= !(&now_in.seq[0][0])[k];
        check("at their start, the bank's TRIGGERs and the SEQs are all zeros in the values", zeros);
    }

    /* ---- layout 30 (Kevin's D5, D6 and D10 of 2026-12-19): the sequencers' new law (seqlaw.h). The same bytes as layout 29, what they mean changed: a record of layout 29 or older has each
     * sequencer by the old law (its places and starts frozen as STORE_V29_...), made layout 30's by store_values_from_29 ---- */
    {
        static const uint8_t v29_place[STORE_V29_NVALUE] = { STORE_V29_HITS, STORE_V29_BREAK, STORE_V29_ROLL, STORE_V29_GATE, STORE_V29_VARY, STORE_V29_PROB, STORE_V29_JITTER,
                                                             STORE_V29_SWING, STORE_V29_STEPS, STORE_V29_SHIFT, STORE_V29_CURVE, STORE_V29_SPREAD, STORE_V29_DIVISION, STORE_V29_EVERY, STORE_V29_DICE };
        static const uint8_t ref_place[KICKSEQ_REF_NVALUE] = { KICKSEQ_REF_HITS, KICKSEQ_REF_BREAK, KICKSEQ_REF_ROLL, KICKSEQ_REF_GATE, KICKSEQ_REF_VARY, KICKSEQ_REF_PROB,
                                                               KICKSEQ_REF_JITTER, KICKSEQ_REF_SWING, KICKSEQ_REF_STEPS, KICKSEQ_REF_SHIFT, KICKSEQ_REF_CURVE, KICKSEQ_REF_SPREAD,
                                                               KICKSEQ_REF_DIVISION, KICKSEQ_REF_EVERY, KICKSEQ_REF_DICE };
        static store_values_t now_in, now_out;
        static store_record_t old;
        uint8_t was[STORE_V29_NVALUE], seq[KICKSEQ_NVALUE], seq_back[DRONE_SEQS][KICKSEQ_NVALUE];
        knob_mod_t mod[KICKSEQ_NKNOB][KNOB_MODS];
        uint32_t k, n, s, frozen = 1, gates = 1, others = 1;
        int ok;
        for (k = 0; k < STORE_V29_NVALUE; k++)  /* the frozen places and starts are the old law's own (tests/kickseq_reference.h, frozen at e9a0703) */
            frozen &= v29_place[k] == ref_place[k] && store_seq_v29_spec[k].top == kickseq_ref_spec[k].top && store_seq_v29_spec[k].per_click == kickseq_ref_spec[k].per_click
                      && store_seq_v29_spec[k].start == kickseq_ref_spec[k].start
                      && store_seq_v29_start(k) == (k == KICKSEQ_REF_HITS ? 4u : k == KICKSEQ_REF_GATE ? 32u : kickseq_ref_spec[k].start);
        check("layout 29's sequencer, frozen: the old law's places, tops and starts (SEQ n: HITS 4, GATE 32)", frozen && STORE_V29_NVALUE == KICKSEQ_REF_NVALUE);
        for (k = 0; k < 128u; k++)              /* the web demo's gateExp: old > 0 ? min(127, max(1, round(1 + 14 log2(4 old)))) : 0 */
            gates &= store_gate_v29[k] == (k ? (uint8_t)fmin(127.0, fmax(1.0, floor(1.0 + 14.0 * log2(4.0 * k) + 0.5))) : 0u);
        check("an old GATE as the new place of the same length: the demo's gateExp, every place; 32 (two steps) is 99, the new start", gates && store_gate_v29[32] == DRONE_SEQ_GATE_START
              && seqlaw_gate_length(&(uint8_t[KICKSEQ_NVALUE]){ [KICKSEQ_GATE] = 99 }[0]) == 2u * 65536u);

        for (k = 0; k < STORE_V29_NVALUE; k++)  /* the table, value by value */
            was[k] = (uint8_t)(90u + k);
        was[STORE_V29_STEPS] = 16, was[STORE_V29_HITS] = 5, was[STORE_V29_SHIFT] = 3, was[STORE_V29_GATE] = 16, was[STORE_V29_DIVISION] = 2, was[STORE_V29_DICE] = 77;
        store_seq_from_29(was, seq);
        ok = seq[KICKSEQ_STEPS] == 16 && seq[KICKSEQ_HITS] == 5 && seq[KICKSEQ_ROT] == 3 && seq[KICKSEQ_REST] == 0 && seq[KICKSEQ_CURVE] == 64 && seq[KICKSEQ_GRID] == STORE_GRID_16
             && seq[KICKSEQ_BRANCHES] == 0 && seq[KICKSEQ_PHASE] == 0 && seq[KICKSEQ_SHAPE] == 0 && seq[KICKSEQ_CYCLES] == 3 && seq[KICKSEQ_GATE] == 85 && seq[KICKSEQ_DEPTH] == 0
             && seq[KICKSEQ_LENGTH] == 2 && seq[KICKSEQ_PER] == 0 && seq[KICKSEQ_DICE] == 77;
        check("29 to 30: STEPS, HITS, ROT its SHIFT, LENGTH its DIVISION, the DICE; GATE 16 (a step) 85; GRID 16 at STEPS 16; LIN, BRANCHES 1, a flat gate curve, PHASE 0; BREAK .. EVERY gone", ok);
        was[STORE_V29_STEPS] = 12, was[STORE_V29_GATE] = 0, was[STORE_V29_HITS] = 200, was[STORE_V29_SHIFT] = 99, was[STORE_V29_DIVISION] = 9;
        store_seq_from_29(was, seq);
        check("STEPS 12: no GRID (16 is the only one an old STEPS can equal); GATE 0 stays OFF; values past their old tops held there", seq[KICKSEQ_STEPS] == 12 && seq[KICKSEQ_GRID] == 0
              && seq[KICKSEQ_GATE] == 0 && seq[KICKSEQ_HITS] == 16 && seq[KICKSEQ_ROT] == 15 && seq[KICKSEQ_LENGTH] == 5);
        {   /* every value of an old STEPS and HITS comes out inside STEPS and HITS' tops (64 since 2026-12-20: Kevin, "Limit seq length at 64") */
            uint32_t value, in_range = 1u;
            for (value = 0; value < 256u; value++) {
                was[STORE_V29_STEPS] = (uint8_t)value, was[STORE_V29_HITS] = (uint8_t)(255u - value);
                store_seq_from_29(was, seq);
                in_range &= seq[KICKSEQ_STEPS] <= kickseq_spec[KICKSEQ_STEPS].top && seq[KICKSEQ_HITS] <= kickseq_spec[KICKSEQ_HITS].top && kickseq_spec[KICKSEQ_STEPS].top == 64u;
            }
            check("29 to 30: whatever the old STEPS and HITS, the new are within 64", in_range);
        }

        memset(mod, 0, sizeof mod);             /* the cables: HITS, STEPS, SHIFT, GATE stay, the counts scaled to their longer travels, never to 0; the others go */
        mod[STORE_V29_HITS][0] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 100 }, mod[STORE_V29_HITS][1] = (knob_mod_t){ KNOB_FROM_ENV, -1 }, mod[STORE_V29_HITS][2] = (knob_mod_t){ KNOB_FROM_LFO, 4 };
        mod[STORE_V29_STEPS][0] = (knob_mod_t){ KNOB_FROM_LFO + 5u, -100 }, mod[STORE_V29_STEPS][2] = (knob_mod_t){ KNOB_FROM_LFO + 6u, 3 };
        mod[STORE_V29_SHIFT][1] = (knob_mod_t){ KNOB_FROM_ENV + 3u, 100 };
        mod[STORE_V29_GATE][0] = (knob_mod_t){ KNOB_FROM_LFO + 7u, -37 };
        mod[STORE_V29_SWING][1] = (knob_mod_t){ KNOB_FROM_ENV + 1u, 60 };    /* the old SWING's place is PHASE's now: its cable does not come with it */
        mod[STORE_V29_SPREAD][0] = (knob_mod_t){ KNOB_FROM_LFO + 8u, 50 }, mod[STORE_V29_CURVE][1] = (knob_mod_t){ KNOB_FROM_LFO + 9u, 50 }, mod[STORE_V29_DIVISION - 1u][2] = (knob_mod_t){ 3, 9 };
        store_seq_cables_from_29(mod);
        ok = mod[KICKSEQ_HITS][0].from == KNOB_FROM_LFO + 2u && mod[KICKSEQ_HITS][0].amount == 25 && mod[KICKSEQ_HITS][1].from == KNOB_FROM_ENV && mod[KICKSEQ_HITS][1].amount == -1
             && mod[KICKSEQ_HITS][2].amount == 1 && mod[KICKSEQ_STEPS][0].from == KNOB_FROM_LFO + 5u && mod[KICKSEQ_STEPS][0].amount == -25 && mod[KICKSEQ_STEPS][2].amount == 1
             && mod[KICKSEQ_ROT][1].from == KNOB_FROM_ENV + 3u && mod[KICKSEQ_ROT][1].amount == 12 && mod[KICKSEQ_GATE][0].from == KNOB_FROM_LFO + 7u && mod[KICKSEQ_GATE][0].amount == -37;
        for (k = 0, n = 0; k < KICKSEQ_NKNOB; k++)
            for (s = 0; s < KNOB_MODS; s++)
                n += knob_mod_on(&mod[k][s]);
        check("29 to 30, the cables: HITS' and STEPS' x 16 / 64 (100 is 25, 4 and 3 are 1, never 0: the travel is 64 steps since STEPS and HITS stop at 64), SHIFT's onto ROT x 15 / 127 (100 is 12), GATE's as they were; SPREAD's, CURVE's, SWING's gone",
              ok && n == 7u && knob_still(mod[KICKSEQ_PHASE]));

        memset(&now_in, 0, sizeof now_in);      /* a record of layout 29: the kick's sequencer as it is, SEQ n as its difference from layout 29's starts */
        now_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
        for (k = 0; k < STORE_V29_NVALUE; k++)
            now_in.kick_seq[k] = (uint8_t)store_seq_v29_spec[k].start;
        now_in.kick_seq[STORE_V29_HITS] = 4, now_in.kick_seq[STORE_V29_GATE] = 24;
        now_in.seq[3][STORE_V29_HITS] = 7 ^ 4, now_in.seq[3][STORE_V29_STEPS] = 8 ^ 16, now_in.seq[3][STORE_V29_SHIFT] = 2;
        now_in.seq_mod[3][STORE_V29_STEPS][0] = (knob_mod_t){ KNOB_FROM_LFO + 1u, 40 };
        memset(&old, 0, sizeof old);
        ok = store_pack(&now_in, STORE_VALUES_V30, old.values, sizeof old.values) > 0u;     /* layout 29's firmware: its 15758 bytes */
        old.magic = STORE_MAGIC, old.layout = 29, old.count = 9;
        old.check = store_crc(&old, sizeof old);
        memset(slots, 0xFF, sizeof slots);
        memcpy(&slots[0], &old, sizeof old);
        ok &= store_valid(&slots[0]) && store_newest(slots) == 0 && store_size(29) == sizeof(store_record_t);
        take28(&slots[0], &now_out);
        store_seqs_load(&now_out, seq_back);
        for (s = 0; s < DRONE_SEQS; s++)        /* SEQ n at layout 29's start: layout 30's, but GRID 16 (its 16 steps) */
            for (k = 0; s != 3u && k < KICKSEQ_NVALUE; k++)
                others &= seq_back[s][k] == (k == KICKSEQ_GRID ? STORE_GRID_16 : drone_seq_start(k));
        check("a record of layout 29: a saved one, taken; the SEQs at its start at this layout's start (HITS 4, GATE 99: two steps), but GRID 16", ok && others);
        check("its kick's sequencer: HITS 4 of 16 at 1/16, GATE 24 (1.5 steps) 93, GRID 16", now_out.kick_seq[KICKSEQ_HITS] == 4 && now_out.kick_seq[KICKSEQ_STEPS] == 16
              && now_out.kick_seq[KICKSEQ_GATE] == 93 && now_out.kick_seq[KICKSEQ_GRID] == STORE_GRID_16 && now_out.kick_seq[KICKSEQ_LENGTH] == 3 && now_out.kick_seq[KICKSEQ_CURVE] == 64);
        check("SEQ 4: HITS 7, STEPS 8, ROT 2, GATE 99, no GRID; the cable onto STEPS scaled (40 x 16 / 64 = 10)", seq_back[3][KICKSEQ_HITS] == 7 && seq_back[3][KICKSEQ_STEPS] == 8
              && seq_back[3][KICKSEQ_ROT] == 2 && seq_back[3][KICKSEQ_GATE] == 99 && seq_back[3][KICKSEQ_GRID] == 0 && now_out.seq_mod[3][KICKSEQ_STEPS][0].from == KNOB_FROM_LFO + 1u
              && now_out.seq_mod[3][KICKSEQ_STEPS][0].amount == 10);
        {   /* every old loop with no BREAK, ROLL, VARY, JITTER or SWING (STEPS 1 .. 16, HITS 1 .. STEPS, SHIFT 0): its hit steps by the old law against the new, the cases that move listed */
            static int32_t t[KICKSEQ_HITS_TOP];
            uint32_t steps, hits, moved = 0, off_grid = 0, short_of = 0, kept = 1;
            char text[1600], *to = text;
            to += snprintf(to, (size_t)(text + sizeof text - to), "  29 to 30, the loops whose hits move one step later (GRID 16, STEPS 16: hit k at round(16 k / h), was floor): HITS");
            for (steps = 1; steps <= STORE_V29_STEPS_TOP; steps++)
                for (hits = 1; hits <= steps; hits++) {
                    uint8_t was29[STORE_V29_NVALUE], now30[KICKSEQ_NVALUE];
                    kickseq_ref_hit_t hit[KICKSEQ_REF_ROLL_TOP];
                    uint32_t k, n, j, i = 0, moves = 0;
                    for (k = 0; k < STORE_V29_NVALUE; k++)
                        was29[k] = (uint8_t)store_seq_v29_spec[k].start;
                    was29[STORE_V29_STEPS] = (uint8_t)steps, was29[STORE_V29_HITS] = (uint8_t)hits;
                    store_seq_from_29(was29, now30);
                    n = seqlaw_loop(now30, 0, t);
                    kept &= n == hits;
                    for (k = 0; k < steps; k++)
                        for (j = kickseq_ref_step_hits(was29, k, hit); j > 0u && i < n; j--, i++) {
                            uint32_t step = (uint32_t)t[i] >> 16, part = (uint32_t)t[i] & 65535u;
                            if (steps == STORE_V29_STEPS_TOP)       /* on the grid: on a step, the old one or the next */
                                kept &= !part && (step == k || step == k + 1u), moves += step != k;
                            else {                                  /* LIN off the grid: inside its old step, or a hair before it (the curve's 1/32768: under 0.001 step) */
                                uint32_t from = k * 65536u, now = (uint32_t)t[i];
                                kept &= now + 64u >= from && now < from + 65536u;
                                off_grid += part != 0u && now >= from, short_of += now < from;
                            }
                        }
                    if (moves)
                        to += snprintf(to, (size_t)(text + sizeof text - to), " %u", hits), moved++;
                }
            printf("%s\n  (and of the other STEPS, %u hits fall inside their old step, off the grid: LIN at k / h of the zone; %u a hair before it, under 0.001 step)\n", text, off_grid,
                   short_of);
            check("every old loop of STEPS 1 .. 16, HITS 1 .. STEPS: as many hits; STEPS 16 each on its old step or the next, the others inside their old step or under 0.001 step before", kept && moved > 0u);
        }
        his_patch_29();
    }

    /* ---- layout 31 (Kevin, 2026-12-21: the kick's TAIL, "can i have a knob to set that in the kick voice ?"): two fields after all of layout 30's, so a record of layout 29 or 30 is the
     * start of one of this layout (STORE_VALUES_V30, 15758 bytes) and ends with TAIL at its start (100 %, 50) and no cable ---- */
    {
        static store_values_t now_in, now_out;
        static store_record_t record;
        uint8_t knob[DRONE_KICK_NKNOB], back[DRONE_KICK_NKNOB];
        knob_mod_t mod[DRONE_KICK_NKNOB][KNOB_MODS], mod_back[DRONE_KICK_NKNOB][KNOB_MODS];
        uint32_t k;
        int ok;
        check("layout 31's two fields end its values: TAIL's byte is layout 30's padding byte (the 15758th), its cables follow, 15764 bytes (layout 32's follow them) in the same room",
              STORE_VALUES_V30 == 15758u && offsetof(store_values_t, kick_tail) == STORE_VALUES_V30 - 1u && offsetof(store_values_t, kick_tail_mod) == STORE_VALUES_V30
              && STORE_VALUES_V31 == STORE_VALUES_V30 + sizeof now_in.kick_tail_mod && sizeof(store_room_t) == sizeof(store_values_v27_t));
        check("a record of layout 31 is as long as the others", store_size(31) == sizeof(store_record_t));
        memset(&now_in, 0, sizeof now_in);      /* a record of this layout: TAIL 12 (12 of 100 steps: 24 %) and its three cables, the kick's other knobs, all as they were */
        now_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
        for (k = 0; k < DRONE_KICK_NKNOB; k++) {
            knob[k] = (uint8_t)(k == DRONE_KICK_TAIL ? 12u : 30u + k);
            memset(mod[k], 0, sizeof mod[k]);
        }
        mod[DRONE_KICK_TAIL][0] = (knob_mod_t){ KNOB_FROM_LFO + 3u, 40 }, mod[DRONE_KICK_TAIL][1] = (knob_mod_t){ KNOB_FROM_ENV + 7u, -100 }, mod[DRONE_KICK_TAIL][2] = (knob_mod_t){ KNOB_FROM_LFO + 11u, 1 };
        mod[DRONE_KICK_BODY][1] = (knob_mod_t){ KNOB_FROM_LFO + 5u, 70 };
        store_kick_save(&now_in, knob, mod);
        check("a save keeps TAIL as its difference from its start (12 and 50: 62), its cables beside it, and the eight others on their places",
              now_in.kick_tail == (12u ^ 50u) && !memcmp(now_in.kick_tail_mod, mod[DRONE_KICK_TAIL], sizeof now_in.kick_tail_mod)
              && now_in.kick[store_kick_place_of(DRONE_KICK_BODY)] == 31u && now_in.kick_mod[store_kick_place_of(DRONE_KICK_BODY)][1].amount == 70);
        ok = store_seal(&slots[1], &now_in, 60) && store_valid(&slots[1]) && store_newest(slots) == 1 && slots[1].layout == STORE_LAYOUT;
        memset(&now_out, 0x55, sizeof now_out);
        take28(&slots[1], &now_out);
        memset(back, 0xAA, sizeof back);
        memset(mod_back, 0xAA, sizeof mod_back);
        store_kick_load(&now_out, back, mod_back);
        check("a save and load of this layout: TAIL 12 and its three cables come back, the other knobs and cables too, the values byte for byte",
              ok && !memcmp(&now_in, &now_out, sizeof now_in) && !memcmp(knob, back, sizeof knob) && !memcmp(mod, mod_back, sizeof mod));
        for (k = 0; k < DRONE_KICK_NKNOB; k++) {
            knob[k] = drone_kick_spec[k].start;
            memset(mod[k], 0, sizeof mod[k]);
        }
        store_kick_save(&now_in, knob, mod);
        check("TAIL at its start (50) and no cable: all zeros in the record, as every value at its start", now_in.kick_tail == 0u && knob_still(now_in.kick_tail_mod));
        now_in.kick_tail = 255u;                /* a flash that is not ours: 255 ^ 50 is past TAIL's top, a cable with an amount past 100, and a second one of the same source */
        now_in.kick_tail_mod[0] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 120 };
        now_in.kick_tail_mod[1] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 90 };
        now_in.kick_tail_mod[2] = (knob_mod_t){ KNOB_FROM_ENV + 1u, -90 };
        ok = store_seal(&slots[1], &now_in, 61) && store_valid(&slots[1]);
        take28(&slots[1], &now_out);
        store_kick_load(&now_out, back, mod_back);
        check("a TAIL past its top is held at it (100: 200 %); its cables are whole as every knob's: an amount held within -100 .. 100, a second cable of the same source none", ok
              && back[DRONE_KICK_TAIL] == drone_kick_spec[DRONE_KICK_TAIL].top && mod_back[DRONE_KICK_TAIL][0].from == KNOB_FROM_LFO + 2u && mod_back[DRONE_KICK_TAIL][0].amount == 100
              && !knob_mod_on(&mod_back[DRONE_KICK_TAIL][1]) && mod_back[DRONE_KICK_TAIL][2].from == KNOB_FROM_ENV + 1u && mod_back[DRONE_KICK_TAIL][2].amount == -90);

        /* a record of layout 30, 29 or 28, or of 27 or older: its bytes end before TAIL's, and a take (into a room that held TAIL 12 and cables) leaves TAIL at 50 with no cable */
        memset(&now_in, 0, sizeof now_in);
        now_in.play[DRONE_STRING_VOICE].knob[PLAY_STYLE] = STYLE_BOW;
        now_in.tempo = 90;
        now_in.kick[store_kick_place_of(DRONE_KICK_BODY)] = 77;
        now_in.kick_mod[store_kick_place_of(DRONE_KICK_BODY)][0] = (knob_mod_t){ KNOB_FROM_LFO + 1u, 25 };
        now_in.kick_tail = 0xFFu;               /* the byte that was the struct's padding: in the 15758 bytes of a record of layout 30, and not TAIL there (a take makes it 0) */
        now_in.kick_tail_mod[2] = (knob_mod_t){ KNOB_FROM_LFO + 9u, 33 };     /* after the 15758 bytes: not in a record of layout 30 */
        for (k = 29; k <= 30u; k++) {
            memset(&record, 0, sizeof record);
            record.magic = STORE_MAGIC, record.layout = k, record.count = 70 + k;
            ok = store_pack(&now_in, STORE_VALUES_V30, record.values, sizeof record.values) > 0u;
            record.check = store_crc(&record, sizeof record);
            ok &= store_valid(&record);
            memset(&now_out, 0x55, sizeof now_out);
            now_out.kick_tail = 12u ^ 50u, now_out.kick_tail_mod[0] = (knob_mod_t){ KNOB_FROM_LFO + 9u, 33 };
            take28(&record, &now_out);
            store_kick_load(&now_out, back, mod_back);
            check(k == 30u ? "a record of layout 30 (its 15758 bytes): a saved one; TAIL 50 (100 %) and no cable, every other value as it was" : "a record of layout 29: the same",
                  ok && back[DRONE_KICK_TAIL] == 50u && knob_still(mod_back[DRONE_KICK_TAIL]) && !now_out.kick_tail && knob_still(now_out.kick_tail_mod) && back[DRONE_KICK_BODY] == 77u
                  && mod_back[DRONE_KICK_BODY][0].amount == 25 && now_out.tempo == 90 && !memcmp(&now_out, &now_in, offsetof(store_values_t, kick_seq)));
        }
        memset(&record, 0, sizeof record);
        record.magic = STORE_MAGIC, record.layout = 28, record.count = 90;
        ok = store_pack(&now_in, STORE_VALUES_V28, record.values, sizeof record.values) > 0u;
        record.check = store_crc(&record, sizeof record);
        ok &= store_valid(&record);
        now_out.kick_tail = 12u ^ 50u, now_out.kick_tail_mod[0] = (knob_mod_t){ KNOB_FROM_LFO + 9u, 33 };
        take28(&record, &now_out);
        store_kick_load(&now_out, back, mod_back);
        check("a record of layout 28: TAIL 50 and no cable", ok && back[DRONE_KICK_TAIL] == 50u && knob_still(mod_back[DRONE_KICK_TAIL]) && !now_out.kick_tail && knob_still(now_out.kick_tail_mod));
        {   /* layout 27, and 15 (an older kick: its eight places and no TAIL) */
            static store_values_v27_t was;
            real_values(&was);
            for (k = 27; k >= 15u; k -= 12u) {
                memset(&record, 0, sizeof record);
                record.magic = STORE_MAGIC, record.layout = k, record.count = 91;
                ok = store_pack(&was, k == 27u ? STORE_VALUES_V27 : STORE_VALUES_V20, record.values, sizeof record.values) > 0u;
                record.check = store_crc(&record, sizeof record);
                ok &= store_valid(&record);
                now_out.kick_tail = 12u ^ 50u, now_out.kick_tail_mod[0] = (knob_mod_t){ KNOB_FROM_LFO + 9u, 33 };
                take28(&record, &now_out);
                store_kick_load(&now_out, back, mod_back);
                check(k == 27u ? "a record of layout 27: TAIL 50 and no cable" : "a record of layout 15: TAIL 50 and no cable", ok && back[DRONE_KICK_TAIL] == 50u
                      && knob_still(mod_back[DRONE_KICK_TAIL]) && !now_out.kick_tail && knob_still(now_out.kick_tail_mod));
            }
        }
    }

    layout_32_tests();
    layout_31_to_32_tests();
    layout_33_tests();
    layout_33_curve_tests();
    printf(failed ? "store_test: FAILED\n" : "store_test: ok\n");
    return failed;
}

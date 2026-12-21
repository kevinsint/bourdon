/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The sequencers' loop work under one cap a call (app/kickseq.h, local/specs/seq_branches_spread.md), in the engine (drone_render: SEQ 1 .. 12 and the kick's, the glue of
 * app/drone.h): every seqlaw_loop the engine makes is counted here by a hook, apart from the engine's own budget, and no call after the first of a start has lists of more than
 * 128 hits in all. Side by side with 4654538's sequencer (tests/kickseq_4654538.h), fed with the values the engine has in each call (its views), each call's frame and hold
 * for each of the 13 is the same when the values do not move: the worst case, BRANCHES 2 to 4, STEPS 1 to 64, every LENGTH, tempos 20 to 300, Kevin's patch. Values that
 * move take effect within the worker's reach, and a STEPS or LENGTH change while the cap is spent plays no hit of a list of another STEPS or LENGTH. Build it as
 * tests/run_host_tests.sh does. */
#include <stdio.h>
#include <string.h>
static unsigned loop_hits, loop_lists;  /* every list the engine works out (kickseq.h's KICKSEQ_LOOP_HOOK), its hits as the law gives them, counted apart from its budget */
#define KICKSEQ_LOOP_HOOK(value) (loop_hits += seqlaw_hits(value), loop_lists++)
#include "store.h"
#include "kickseq_4654538.h"

#define SEQS (DRONE_SEQS + 1u)          /* SEQ 1 .. 12, then the kick's */
#define CAP 128u                        /* the spec's cap, written here so that a change of the engine's is seen */
#define CALLS_A_STEP_FAST 5u            /* a step of 1/32 at 300 BPM: 25 ms, 4.3 calls of 256 frames */

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}
static uint32_t seed = 20261219u;
static uint32_t below(uint32_t n)
{
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return seed % n;
}

static drone_t engine;
static int32_t out[2u * DRONE_BLOCK_FRAMES];
static kickseq_was_t was[SEQS];         /* 4654538's sequencers, beside the engine's */

static uint8_t *seq_of(drone_controls_t *c, uint32_t e)
{
    return e < DRONE_SEQS ? c->seq[e] : c->kick.seq;
}
static kickseq_t *engine_seq(uint32_t e)
{
    return e < DRONE_SEQS ? &engine.bank.seq[e] : &engine.kick.seq;
}
static const uint8_t *engine_value(uint32_t e)  /* the values the engine had for it in the last call (its views, asked each call) */
{
    return e < DRONE_SEQS ? engine.bank.seq_view.value[e] : engine.kick.seq_view.value;
}
/* the bank's LFOs and the envelopes at their starts, every sequencer at its own start (the kick's: kickseq_spec), the tempo */
static void at_start(drone_controls_t *c, uint32_t bpm)
{
    uint32_t i;
    memset(c, 0, sizeof *c);
    for (i = 0; i < DRONE_BANK_LFOS * DRONE_BANK_NPARAM; i++)
        c->bank[i / DRONE_BANK_NPARAM][i % DRONE_BANK_NPARAM] = drone_bank_spec[i % DRONE_BANK_NPARAM].start;
    for (i = 0; i < DRONE_ENVS * DRONE_ENV_NPARAM; i++)
        c->env[i / DRONE_ENV_NPARAM][i % DRONE_ENV_NPARAM] = (uint8_t)drone_env_start(i / DRONE_ENV_NPARAM, i % DRONE_ENV_NPARAM);
    for (i = 0; i < DRONE_SEQS * KICKSEQ_NVALUE; i++)
        c->seq[i / KICKSEQ_NVALUE][i % KICKSEQ_NVALUE] = (uint8_t)drone_seq_start(i % KICKSEQ_NVALUE);
    for (i = 0; i < KICKSEQ_NVALUE; i++)
        c->kick.seq[i] = kickseq_spec[i].start;
    c->tempo = (uint16_t)bpm;
    c->master = DRONE_MASTER_MAX;
}
/* the worst case: 64 steps, 64 hits (the most STEPS and HITS go since 2026-12-20), 1/32, CURVE 7F, GRID 512, BRANCHES `branches`, a gate curve (a sine, GATE 2 steps, DEPTH 64), each its own DICE */
static void worst(drone_controls_t *c, uint32_t e, uint32_t branches)
{
    uint8_t *v = seq_of(c, e);
    v[KICKSEQ_STEPS] = 64, v[KICKSEQ_HITS] = 64, v[KICKSEQ_ROT] = 0, v[KICKSEQ_REST] = 0, v[KICKSEQ_CURVE] = 127, v[KICKSEQ_GRID] = 11;
    v[KICKSEQ_BRANCHES] = (uint8_t)(branches - 1u), v[KICKSEQ_LENGTH] = 5, v[KICKSEQ_SHAPE] = 106, v[KICKSEQ_GATE] = 99, v[KICKSEQ_DEPTH] = 64, v[KICKSEQ_DICE] = (uint8_t)e;
}

typedef struct { uint32_t calls, hits, held, differ, over, most, lists, frames_bad, differ_seq[SEQS]; } tally_t;

static void start_both(void)                    /* a start: the engine's (power-on) and the reference's */
{
    uint32_t e;
    drone_init(&engine);
    for (e = 0; e < SEQS; e++)
        kickseq_was_rest(&was[e]);
}
/* one call of `frames` frames: the engine, its views asked, and its seqlaw_loop hits counted (`first`: the first call after a start, out of the cap); then each of the 13 of
 * the reference with the values the engine had. Returns 1 when every hit's frame and hold are the reference's. A hit's frame is always within the call */
static int call_both(const drone_controls_t *c, uint32_t frames, int first, tally_t *tally)
{
    uint32_t e;
    int same = 1;
    engine.bank.seq_view.wanted = 1;
    engine.kick.seq_view.wanted = 1;
    loop_hits = loop_lists = 0;
    drone_render(&engine, c, out, frames);
    if (!first) {
        tally->over += loop_hits > CAP;
        tally->most = loop_hits > tally->most ? loop_hits : tally->most;
    }
    tally->lists += loop_lists;
    for (e = 0; e < SEQS; e++) {
        uint32_t hold = 0, want;
        int32_t at = kickseq_was_run(&was[e], engine_value(e), engine.bank.beats, engine.bank.clock_phase, frames, &hold);
        want = at == KICKSEQ_WAS_NO_HIT ? 0u : (uint32_t)at + 1u;
        tally->frames_bad += engine.bank.seq_at[e] > frames;
        if (engine.bank.seq_at[e] != want || (want && engine.bank.seq_hold[e] != hold))
            same = 0, tally->differ_seq[e]++;
        tally->hits += want != 0u, tally->held += want && hold;
    }
    tally->frames_bad += engine.call.kick_hit_at != KICK_NO_HIT && (engine.call.kick_hit_at < 0 || engine.call.kick_hit_at >= (int32_t)frames);
    tally->calls++;
    tally->differ += !same;
    return same;
}
/* `calls` calls from a start, all of 256 frames or, `uneven`, some shorter */
static void run_both(const drone_controls_t *c, uint32_t calls, int uneven, tally_t *tally)
{
    uint32_t k;
    start_both();
    for (k = 0; k < calls; k++)
        call_both(c, !uneven || below(5u) ? DRONE_BLOCK_FRAMES : 1u + below(DRONE_BLOCK_FRAMES), k == 0u, tally);
}
static void tally_print(const char *name, const tally_t *t)
{
    printf("  %-52s %6u calls %6u hits %6u held, %u calls differ, most hits worked out in a call %u (%u lists)\n", name, t->calls, t->hits, t->held, t->differ, t->most, t->lists);
}

/* ---- 1. the cap, and the same hits as 4654538 at the worst case: 13 x 64 hits at 300 BPM, BRANCHES 4, over 8 loops (a loop is 276 calls: the same number of calls as the 4 loops of 128 steps it had) ---- */
static void worst_case(void)
{
    static drone_controls_t c;
    uint32_t e, branches;
    for (branches = 2u; branches <= 4u; branches++) {
        tally_t t = { 0 };
        char name[80];
        at_start(&c, 300u);
        for (e = 0; e < SEQS; e++)
            worst(&c, e, branches);
        run_both(&c, 8u * 276u + 40u, 0, &t);
        snprintf(name, sizeof name, "13 x 64 hits, GRID 512, BRANCHES %u, 300 BPM:", branches);
        tally_print(name, &t);
        check("the worst case: no call after the start works out lists of more than 128 hits", !t.over && t.most > 0u && t.most <= CAP);
        check("the worst case: each call's frame and hold the same as 4654538's, for the 13, over 8 loops", !t.differ && !t.frames_bad && t.hits > 4000u);
    }
}

/* ---- 2. the same hits as 4654538 in a sweep: STEPS 1, 3, 16 or 64 for the 13 (HITS up to STEPS), BRANCHES 1 to 4, PER BAR and LOOP, gates past the loop's end, every LENGTH,
 * tempos 20 to 300 (no slower than a loop in 1800 calls), calls now and then short. Each run lasts 4 loops of full calls (3 and more with the short ones): the spare lists
 * matter at the loop changes ---- */
static void sweep_values(drone_controls_t *c, uint32_t steps, uint32_t length)
{
    uint32_t e, k;
    for (e = 0; e < SEQS; e++) {
        uint8_t *v = seq_of(c, e);
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            v[k] = (uint8_t)below(kickseq_spec[k].top + 1u);
        v[KICKSEQ_STEPS] = (uint8_t)steps, v[KICKSEQ_HITS] = (uint8_t)(below(4u) ? steps - below(steps < 4u ? steps : 4u) : below(steps + 1u));
        v[KICKSEQ_REST] = (uint8_t)(below(4u) ? 0u : below(steps));
        v[KICKSEQ_BRANCHES] = (uint8_t)(below(5u) ? 1u + below(3u) : 0u);
        v[KICKSEQ_GATE] = (uint8_t)(below(3u) ? 100u + below(28u) : below(128u));      /* 4 to 8 steps: past the loop's end on short loops */
        v[KICKSEQ_LENGTH] = (uint8_t)length;
    }
}
static void sweep(void)
{
    static const uint8_t steps_of[] = { 1, 3, 16, 64 };
    static drone_controls_t c;
    tally_t t = { 0 };
    uint32_t run, bad = 0, e, k, branched = 0, short_runs = 0;
    for (run = 0; run < 48u; run++) {
        uint32_t steps = steps_of[run % 4u], length = run / 4u % KICKSEQ_LENGTHS, slowest, bpm, calls;
        uint32_t differ_before = t.differ;
        if (steps == 64u)                       /* a loop of 64 steps: fast, so that it changes in the run */
            length = 4u + below(2u);
        slowest = (uint32_t)(steps * 60.0 * 44117.6 / 256.0 / kickseq_per_beat[length] / 1800.0) + 1u;     /* a loop in 1800 calls at most */
        slowest = slowest < 20u ? 20u : slowest;
        bpm = slowest + below(301u - slowest);
        at_start(&c, bpm);
        sweep_values(&c, steps, length);
        calls = (uint32_t)(4.0 * steps * 60.0 / bpm / kickseq_per_beat[length] * 44117.6 / 256.0) + 20u;
        run_both(&c, calls, 1, &t);
        for (e = 0, k = 0; e < SEQS; e++) {     /* the loop changes it went through with branches: where the spare lists matter */
            uint32_t loops = seqlaw_branches(engine_value(e)) > 1u && seqlaw_hits(engine_value(e)) ? engine_seq(e)->count / kickseq_steps(engine_value(e)) : 0u;
            branched += loops, k = loops > k ? loops : k;
        }
        short_runs += k < 3u;                   /* no sequencer with branches went through 3 loops */
        if (t.differ != differ_before && !bad++)
            printf("  first sweep run that differs: %u (STEPS %u, LENGTH %u, %u BPM)\n", run, steps, length, bpm);
    }
    tally_print("the sweep (48 runs):", &t);
    printf("  in it, %u loop changes of sequencers with hits and BRANCHES 2 or more; %u runs where none went through 3 loops\n", branched, short_runs);
    check("the sweep: no call after a start works out lists of more than 128 hits", !t.over);
    check("the sweep: STEPS 1, 3, 16, 64, BRANCHES 1 to 4, PER BAR and LOOP, long gates, every LENGTH, 20 to 300 BPM: the same frames and holds as 4654538", !t.differ
          && !t.frames_bad && t.hits > 20000u && t.held > 10000u && !short_runs);
}

/* Kevin's patch of 2026-12-19 (layout 29, read over serial V), as main.c plays it after a start (store_values_take converts it to layout 30): the sequencers, their cables, the
 * bank's LFOs and the envelopes that move them, the tempo and its cable. The voices are left out: they take the sequencers' hits, they give them nothing */
static void his_controls(drone_controls_t *c)
{
    static uint8_t raw[STORE_VALUES_V30];     /* layout 29's values, 15758 bytes: the record's TAIL, after them, is 0 */
    static store_record_t record;
    static store_room_t room;
    store_values_t *v = &room.values;
    char path[1024];
    unsigned byte;
    size_t at = 0;
    FILE *hex;
    snprintf(path, sizeof path, "%.*s%s", (int)(strlen(__FILE__) - strlen("kickseq_cap_test.c")), __FILE__, "patch_kevin_2026-12-19_layout29.hex");
    hex = fopen(path, "r");
    while (hex && at < sizeof raw && fscanf(hex, "%2x", &byte) == 1)
        raw[at++] = (uint8_t)byte;
    if (hex)
        fclose(hex);
    check("Kevin's patch of 2026-12-19: the fixture is there, whole", at == sizeof raw);
    memset(&record, 0, sizeof record);
    record.magic = STORE_MAGIC, record.layout = 29, record.count = 1;
    check("and sealed as layout 29's firmware did", store_pack(raw, sizeof raw, record.values, sizeof record.values) > 0u
          && (record.check = store_crc(&record, sizeof record), store_valid(&record)));
    store_values_take(&record, &room);
    store_values_at_start(v);
    at_start(c, v->tempo);
    memcpy(c->tempo_mod, v->tempo_mod, sizeof c->tempo_mod);
    store_bank_load(v, c->bank, c->bank_mod);
    store_seqs_load(v, c->seq);
    memcpy(c->seq_mod, v->seq_mod, sizeof c->seq_mod);
    memcpy(c->kick.seq, v->kick_seq, sizeof c->kick.seq);
    memcpy(c->kick.seq_mod, v->kick_seq_mod, sizeof c->kick.seq_mod);
    store_envs_load(v, c->env);
    memcpy(c->env_mod, v->env_mod, sizeof c->env_mod);
}
static void his_patch(void)
{
    static drone_controls_t c;
    tally_t t = { 0 };
    uint32_t e, k, cables = 0;
    his_controls(&c);
    for (e = 0; e < SEQS; e++)
        for (k = 0; k < KICKSEQ_NKNOB; k++)
            cables += !knob_still(e < DRONE_SEQS ? c.seq_mod[e][k] : c.kick.seq_mod[k]);
    printf("  his patch: %u BPM, %u knobs of his sequencers with a cable\n", c.tempo, cables);
    run_both(&c, 6000u, 0, &t);
    tally_print("Kevin's patch (2026-12-19), 6000 calls:", &t);
    check("his patch: no call after the start works out lists of more than 128 hits", !t.over);
    check("his patch: every hit's frame and hold the same as 4654538's, for his 13 sequencers", !t.differ && !t.frames_bad && t.hits > 100u);
}

/* STOP, then PLAY: the first call of the new start works out loop 0 for each, as 4654538 did (out of the cap), and from there the same hits again */
static void stop_and_play(void)
{
    static drone_controls_t c;
    tally_t t = { 0 };
    uint32_t e, k, first_lists = 0;
    at_start(&c, 300u);
    for (e = 0; e < SEQS; e++)
        worst(&c, e, 4u);
    run_both(&c, 700u, 0, &t);
    c.stopped = 1;
    for (k = 0; k < 200u; k++) {                /* the fade, the quiet calls and the engine's reset (drone_stopping): the sequencers run in the fade only */
        if (engine.stop.state == DRONE_STOP_NONE || engine.stop.state == DRONE_STOP_FADING)
            call_both(&c, DRONE_BLOCK_FRAMES, 0, &t);
        else
            drone_render(&engine, &c, out, DRONE_BLOCK_FRAMES);
    }
    check("the engine at its start again after STOP's quiet calls", engine.stop.state == DRONE_STOP_CLEAN);
    c.stopped = 0;
    for (e = 0; e < SEQS; e++)
        kickseq_was_rest(&was[e]);
    for (k = 0; k < 700u; k++) {
        call_both(&c, DRONE_BLOCK_FRAMES, k == 0u, &t);
        first_lists += k == 0u ? loop_lists : 0u;
    }
    tally_print("STOP and PLAY, worst case:", &t);
    check("STOP and PLAY: PLAY's first call works out loop 0 of each of the 13, and no call after it more than 128 hits", first_lists == SEQS && !t.over);
    check("and the hits are 4654538's, before the STOP, in its fade and after PLAY", !t.differ && !t.frames_bad);
}

/* ---- the only case allowed to differ: a short loop behind long lists. 12 at the worst case, and the kick at STEPS 3 with a gate past its loop's end: after each loop change
 * of the 12, their next lists take 12 calls, while the kick's loop (13 calls) changes and its holds want its next loop's first hit. The spec's example, 128 hits on STEPS 2 (the cap's size: a list has 64 at most now), the
 * law does not allow (HITS stays within STEPS), and a short loop's list is small: the worker's turn (the first it refuses goes first in the next call) serves it within two
 * calls, so this case does not differ either. It may: no hit is played twice (a hit's frame within its call), the cap holds ---- */
static void short_behind_long(void)
{
    static drone_controls_t c;
    tally_t t = { 0 };
    uint32_t e;
    at_start(&c, 300u);
    for (e = 0; e < SEQS; e++)
        worst(&c, e, 4u);
    c.kick.seq[KICKSEQ_STEPS] = 3, c.kick.seq[KICKSEQ_HITS] = 3, c.kick.seq[KICKSEQ_ROT] = 1, c.kick.seq[KICKSEQ_CURVE] = 100, c.kick.seq[KICKSEQ_GATE] = 127;
    run_both(&c, 6u * 276u, 0, &t);
    tally_print("12 x 64 hits and a loop of 3 steps (may differ):", &t);
    check("a short loop behind long lists: the cap holds in every call, no hit's frame out of its call", !t.over && !t.frames_bad && t.hits > 3000u);
}

/* ---- 3. values that move ---- */
static uint32_t curve_age(uint32_t now, uint32_t e, const kickseq_list_t *list)  /* the calls since the call whose CURVE the list was worked out of (CURVE = (call + 9 e) % 128) */
{
    uint32_t k;
    for (k = 0; k < KICKSEQ_LOOP_OF && kickseq_loop_of[k] != KICKSEQ_CURVE; k++)
        ;
    return (now + 9u * e - list->loop_of[k] + 256u) % 128u;
}
/* all 13 at the worst case with CURVE changed in every call: each gets a list worked out at least once every 13 calls, and the list it plays is never older than 13 calls
 * and the step that takes it in; no call above the cap */
static void all_moving(void)
{
    static drone_controls_t c;
    tally_t t = { 0 };
    uint32_t e, k, newest = 0, playing = 0;
    at_start(&c, 300u);
    for (e = 0; e < SEQS; e++)
        worst(&c, e, 4u);
    start_both();
    for (k = 0; k < 1500u; k++) {
        for (e = 0; e < SEQS; e++)
            seq_of(&c, e)[KICKSEQ_CURVE] = (uint8_t)((k + 9u * e) % 128u);
        call_both(&c, DRONE_BLOCK_FRAMES, k == 0u, &t);
        for (e = 0; e < SEQS && k >= 40u; e++) {
            const kickseq_t *seq = engine_seq(e);
            uint32_t now_age = curve_age(k, e, &seq->list[seq->play]), spare_age = curve_age(k, e, &seq->list[!seq->play]);
            newest = (now_age < spare_age ? now_age : spare_age) > newest ? (now_age < spare_age ? now_age : spare_age) : newest;
            playing = now_age > playing ? now_age : playing;
        }
    }
    printf("  all 13 moving in every call: a list at most %u calls old, the one that plays at most %u; most hits worked out in a call %u\n", newest, playing, t.most);
    check("all 13 moving: no call works out lists of more than 128 hits, and no hit's frame is out of its call", !t.over && !t.frames_bad);
    check("all 13 moving: each gets a new list at least once every 13 calls", newest < SEQS);
    check("and plays it from the first step entry after it: never a list older than 13 calls and a step", playing < SEQS + CALLS_A_STEP_FAST);
}

/* 12 moving in every call (their next lists keep the cap spent), the kick fixed at 16 steps: its STEPS (or its LENGTH) changes. Each later hit comes from a list of its STEPS and
 * LENGTH now (none of another plays, so none lands past the loop or twice), and within the worker's reach its list is right again */
static int kick_list_right(void)                /* the kick's list is of its values now and of the branch of the step it is in */
{
    const kickseq_t *kick = &engine.kick.seq;
    const uint8_t *value = engine.kick.seq_view.value;
    return kickseq_same(&kick->list[kick->play], value, kick->count / kickseq_steps(value) % seqlaw_branches(value));
}
static int kick_list_fits(void)                 /* or, stale, of its STEPS and LENGTH now */
{
    const kickseq_list_t *list = &engine.kick.seq.list[engine.kick.seq.play];
    return list->steps == kickseq_steps(engine.kick.seq_view.value) && list->length == engine.kick.seq_view.value[KICKSEQ_LENGTH];
}
static void moved_while_spent(uint32_t which, uint32_t to, const char *what)
{
    static drone_controls_t c;
    tally_t t = { 0 };
    uint32_t e, k, change = 600u, count_before = 0, unfit = 0, right_at = 0, spent = 0, checked = 0, kick_differ = 0;
    int entered = 0;
    at_start(&c, 300u);
    for (e = 0; e < SEQS; e++)
        worst(&c, e, 4u);
    c.kick.seq[KICKSEQ_STEPS] = 16, c.kick.seq[KICKSEQ_HITS] = 16, c.kick.seq[KICKSEQ_CURVE] = 64, c.kick.seq[KICKSEQ_GRID] = 0;
    start_both();
    for (k = 0; k < 900u; k++) {
        for (e = 0; e < DRONE_SEQS; e++)
            c.seq[e][KICKSEQ_CURVE] = (uint8_t)((k + 9u * e) % 128u);
        if (k == change)
            c.kick.seq[which] = (uint8_t)to, count_before = engine.kick.seq.count, kick_differ = t.differ_seq[DRONE_SEQS];
        if (entered) {                          /* after the call where it entered a step with the new value (or counted its steps in the new LENGTH): each hit from a right list, or one
                                                 * that fits */
            call_both(&c, DRONE_BLOCK_FRAMES, 0, &t);
            unfit += engine.bank.seq_at[DRONE_SEQS] && !kick_list_right() && !kick_list_fits();
            checked += engine.bank.seq_at[DRONE_SEQS] != 0;
        } else {
            call_both(&c, DRONE_BLOCK_FRAMES, k == 0u, &t);
        }
        entered |= k >= change && engine.kick.seq.count != count_before;
        spent += k >= change && k < change + 20u && loop_hits >= CAP;
        if (k > change && !right_at && kick_list_right())
            right_at = k;
    }
    printf("  the kick's %s changed in call %u, the cap spent in %u of the 20 calls after it: its list right again in call %u, %u hits after; before the change, the kick\n"
           "    (fixed, 12 moving) differed from 4654538 in %u calls\n", what, change, spent, right_at, checked, kick_differ);
    check("a change while the cap is spent: the cap holds, no hit's frame out of its call", !t.over && !t.frames_bad && spent >= 10u);
    check("and no hit from a stale list of another STEPS or LENGTH after the change's step", !unfit && checked > 20u);
    check("and its list right again within the worker's reach (13 calls and a step)", right_at && right_at <= change + SEQS + CALLS_A_STEP_FAST);
}

/* a sequencer whose values do not move plays 4654538's hits whatever the others do. All 13 at the worst case (BRANCHES 4, 300 BPM, 1/32), CURVE LIN; the ones in `moving` (bit e) have
 * their CURVE changed in every call, as a cable does. Over 8 loops of 276 calls: every call of every steady one the same as 4654538's; and the oldest the newest list of a moving
 * one gets (calls since the values it was worked out of), the delay the header of kickseq.h states */
static uint32_t steady_among_moving(uint32_t moving, const char *what)
{
    static drone_controls_t c;
    tally_t t = { 0 };
    uint32_t e, k, steady = 0, oldest = 0;
    at_start(&c, 300u);
    for (e = 0; e < SEQS; e++) {               /* the steady ones at CURVE LIN: a hit a step, 4 points apart, so a branch moves hits (EXP packs them on next points, which no branch moves) */
        worst(&c, e, 4u);
        seq_of(&c, e)[KICKSEQ_CURVE] = 64;
    }
    start_both();
    for (k = 0; k < 8u * 276u + 40u; k++) {
        for (e = 0; e < SEQS; e++)
            if (moving >> e & 1u)
                seq_of(&c, e)[KICKSEQ_CURVE] = (uint8_t)((k + 9u * e) % 128u);
        call_both(&c, DRONE_BLOCK_FRAMES, k == 0u, &t);
        for (e = 0; e < SEQS && k >= 40u; e++) {
            const kickseq_t *seq = engine_seq(e);
            uint32_t now_age = curve_age(k, e, &seq->list[seq->play]), spare_age = curve_age(k, e, &seq->list[!seq->play]);
            uint32_t newest = now_age < spare_age ? now_age : spare_age;
            if (moving >> e & 1u)
                oldest = newest > oldest ? newest : oldest;
        }
    }
    for (e = 0; e < SEQS; e++)
        steady += moving >> e & 1u ? 0u : t.differ_seq[e];
    printf("  %s: %u calls of a steady one differ from 4654538; a moving one's newest list at most %u calls old; most hits a call %u\n", what, steady, oldest, t.most);
    check("steady among moving ones: the cap holds, no hit's frame out of its call", !t.over && !t.frames_bad);
    check(what, !steady && t.hits > 4000u);
    return oldest;
}
static void steady_ones(void)
{
    uint32_t delay = steady_among_moving((1u << DRONE_SEQS) - 1u, "the kick steady, SEQ 1 .. 12 moving: the kick's hits 4654538's in every call");
    uint32_t other = steady_among_moving(1u << DRONE_SEQS, "SEQ 1 .. 12 steady, the kick moving: their hits 4654538's in every call");
    delay = other > delay ? other : delay;
    check("a moving one gets a list worked out at least once every 13 calls, the steady ones' next lists served first (kickseq.h's header)", delay < SEQS);
}

/* one moving, the others fixed, of mixed sizes. SEQ 1's CURVE moves in every call and wants a list in every call, but the fixed ones' next lists (BRANCHES 4) come first in the
 * worker: how many calls of the fixed ones differ from 4654538 (none: steady_ones checks it) */
static void one_moving(void)
{
    static drone_controls_t c;
    tally_t t = { 0 };
    uint32_t e, k, fixed = 0, fixed_hits = 0;
    at_start(&c, 300u);
    for (e = 0; e < SEQS; e++)
        worst(&c, e, 4u);
    for (e = 1; e < SEQS; e++)                  /* mixed sizes: 16 to 64 steps, as many hits */
        seq_of(&c, e)[KICKSEQ_STEPS] = seq_of(&c, e)[KICKSEQ_HITS] = (uint8_t)(16u << e % 3u), seq_of(&c, e)[KICKSEQ_CURVE] = 64, seq_of(&c, e)[KICKSEQ_GRID] = 0;
    start_both();
    for (k = 0; k < 2000u; k++) {
        c.seq[0][KICKSEQ_CURVE] = (uint8_t)(k % 128u);
        call_both(&c, DRONE_BLOCK_FRAMES, k == 0u, &t);
    }
    for (e = 1; e < SEQS; e++)
        fixed += t.differ_seq[e];
    fixed_hits = t.hits;
    printf("  one moving (SEQ 1's CURVE each call), 12 fixed (BRANCHES 4, 16 to 64 steps): %u calls of a fixed one differ from 4654538, of %u hits in all; most hits a call %u\n",
           fixed, fixed_hits, t.most);
    check("one moving: the cap holds", !t.over);
}

int main(void)
{
    printf("sizeof(kickseq_t) %u bytes, sizeof(kickseq_was_t) %u, the bank's sequencers %u bytes more than 4654538's\n", (unsigned)sizeof(kickseq_t), (unsigned)sizeof(kickseq_was_t),
           (unsigned)(SEQS * (sizeof(kickseq_t) - sizeof(kickseq_was_t)) + sizeof(kickseq_budget_t)));
    worst_case();
    sweep();
    his_patch();
    stop_and_play();
    short_behind_long();
    all_moving();
    one_moving();
    steady_ones();
    moved_while_spent(KICKSEQ_STEPS, 12u, "STEPS (16 to 12)");
    moved_while_spent(KICKSEQ_LENGTH, 3u, "LENGTH (1/32 to 1/16)");
    printf("kickseq_cap_test: %s\n", failed ? "FAIL" : "ok");
    return failed;
}

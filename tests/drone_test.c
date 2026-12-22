/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The voices on this computer: pitch, the three waves and their smooth edges, the four filters, the LFOs, the glide
 * of a changed value, the fade to silence, the output range, the blocks of a patch, and V0.16's sound to the bit. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* the stage clock (DRONE_STAGE_NOW): a counter that goes up by 1 at each read, and from read `stage_jump_at` on by 1000 more; off, it reads 0 and counts nothing,
 * so that every other test here runs as with no clock. -DSTAGE_NO_CLOCK builds the suite with the macro not defined at all (the engine's default) */
#ifndef STAGE_NO_CLOCK
static uint32_t stage_clock_on, stage_reads, stage_jump_at;
static uint32_t stage_clock(void)
{
    uint32_t now;
    if (!stage_clock_on)
        return 0u;
    now = stage_reads + (stage_reads >= stage_jump_at ? 1000u : 0u);
    stage_reads++;
    return now;
}
#define DRONE_STAGE_NOW() stage_clock()
#endif
#include "drone.h"
#include "design_table.h"                       /* Kevin's FLOOR and REED, for the designed knobs in the two sides' proof */

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}
/* a knob's cable of `from` (knob.h: KNOB_FROM_LFO + l, KNOB_FROM_ENV + e) at `amount`, where a row of twelve amounts had amount l before step 2 (Kevin, 2026-12-17): 0 frees it. A fourth
 * source on a full knob fails the test: a test here never sets one */
static void cable(knob_mod_t mod[KNOB_MODS], uint32_t from, int32_t amount)
{
    check("a test's cable has room on its knob", knob_mod_set(mod, from, amount));
}

#define RATE (24000000.0 / 544.0)               /* the FM-1's real sample rate */
#define SECOND 44118u
static drone_t engine;
static int32_t out[2u * DRONE_BLOCK_FRAMES];
static const int32_t *kick_wave(const drone_t *d)  /* the kick's sound after the call: in its side's room */
{
    return d->side[d->call.kick_side].source_wave;
}
static int32_t mono[SECOND + DRONE_BLOCK_FRAMES], kept[SECOND], side[SECOND + DRONE_BLOCK_FRAMES];    /* side: left less right */

/* the first voice: a saw at F3 (the oscillator), the filter open with no resonance, a level all open, then loud,
 * a fast fade. Its LFOs at their slowest, all there: their cables say how far they move a value */
enum { OSC, FILTER, AMP };                      /* the places of its blocks */
static drone_controls_t plain(void)
{
    drone_controls_t c;
    memset(&c, 0, sizeof c);
    c.voice[0].block[OSC] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_SAW, .param = { 53, 64 } };
    c.voice[0].block[FILTER] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCF, .kind = DRONE_LADDER, .param = { 127, 0 } };
    c.voice[0].block[AMP] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCA, .kind = 0, .param = { 127, 0 } };
    c.voice[0].lfo[0][DRONE_LFO_DEPTH] = c.voice[0].lfo[1][DRONE_LFO_DEPTH] = c.voice[0].lfo[2][DRONE_LFO_DEPTH] = 127;
    c.voice[0].param[DRONE_LEVEL] = 127;
    c.master = DRONE_MASTER_MAX;
    return c;
}
#define PITCH(c, n) ((c).voice[n].block[OSC].param[DRONE_VCO_PITCH])
#define WAVE(c, n) ((c).voice[n].block[OSC].kind)
#define CUTOFF(c, n) ((c).voice[n].block[FILTER].param[DRONE_VCF_CUTOFF])
#define RESONANCE(c, n) ((c).voice[n].block[FILTER].param[DRONE_VCF_RESONANCE])
#define FILTER_KIND(c, n) ((c).voice[n].block[FILTER].kind)

static int range_ok, stereo_same;

/* ---- the end of the chain as it was before 2026-12-08, for the tests written with it. Then the voices' and the kick's sum was bent softly to a full sample
 * (drone_soft) and went out in the same frame; now it goes on as it is, and out DRONE_AHEAD frames later, through the compressor's ceiling. Most tests here pin
 * or measure a voice's sound through `out`, some to the bit against commits from V0.16 on. render_bent renders a call with the engine and then gives them that
 * same `out`, made from what the engine keeps of the call: its sum, its echoes, its reverb and the return's glide. So their pins stand, and say that the clean
 * end changed no voice, no kick, no delay and no reverb. Only where nothing else in the end changes the sound (no DJ filter, RATIO 0 and GAIN 0): if not, `out`
 * is the engine's. STOP's fade is drone_stopping's. The end itself has its own tests on drone_render ("the end of the chain never clips") ---- */
static void render_bent(drone_t *e, const drone_controls_t *c, int32_t *o, uint32_t frames)
{
    uint32_t state = e->stop.state, left = state == DRONE_STOP_NONE ? DRONE_STOP_FRAMES : e->stop.fade_left, fading = frames < left ? frames : left, i, s;
    int from_start = !c->stopped && state != DRONE_STOP_NONE;       /* PLAY after a STOP: the engine starts again in this call, nothing of its end is left */
    int plain_end = !(c->comp[DRONE_COMP_RATIO] & 127) && !(c->comp[DRONE_COMP_GAIN] & 127) && !c->dj_cut[0] && !c->dj_cut[1]
                    && (from_start || (!e->dj.in_was[0] && !e->dj.in_was[1] && (!e->comp.moving || e->comp.gain.now == 256 * 32768)));
    int32_t master = c->master > DRONE_MASTER_MAX ? (int32_t)DRONE_MASTER_MAX : (int32_t)c->master;
    drone_render(e, c, o, frames);
    if (!plain_end || (c->stopped && state != DRONE_STOP_NONE && state != DRONE_STOP_FADING))      /* or stopped and past its fade: 0 */
        return;
    for (i = 0; i < frames; i++) {
        int32_t back = (e->reverb.back.now - e->reverb.back.step * (int32_t)(frames - 1u - i)) >> 15;
        for (s = 0; s < 2u; s++) {
            int32_t sound = drone_limited(drone_soft(e->side[0].mix[2u * i + s]) + e->echo[i] + ((e->wet[2u * i + s] * back) >> 15), 32767) * master;
            if (c->stopped)
                sound = i < fading ? (sound * (int32_t)(((left - i - 1u) * 257u) >> 9)) >> 8 : 0;
            o[2u * i + s] = sound;
        }
    }
}

static void render(const drone_controls_t *c, uint32_t n)   /* into mono[]; every frame checked */
{
    uint32_t at, i;
    for (at = 0; at < n; at += DRONE_BLOCK_FRAMES) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            if (out[2 * i] < -8388608 || out[2 * i] > 8388607)
                range_ok = 0;
            if (out[2 * i] != out[2 * i + 1])
                stereo_same = 0;
            mono[at + i] = out[2 * i];
        }
    }
}
static void render_out(const drone_controls_t *c, uint32_t n)   /* into mono[], the engine's own `out`: the end of the chain as it is */
{
    uint32_t at, i;
    for (at = 0; at < n; at += DRONE_BLOCK_FRAMES) {
        drone_render(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            if (out[2 * i] < -8388608 || out[2 * i] > 8388607)
                range_ok = 0;
            mono[at + i] = out[2 * i];
        }
    }
}
static void render_from(const drone_controls_t *c, uint32_t from, uint32_t n)      /* into mono[from ..]: whole blocks */
{
    uint32_t at, i;
    for (at = from; at < from + n; at += DRONE_BLOCK_FRAMES) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            if (out[2 * i] < -8388608 || out[2 * i] > 8388607)
                range_ok = 0;
            mono[at + i] = out[2 * i];
            side[at + i] = out[2 * i] - out[2 * i + 1];
        }
    }
}
static int32_t peak_in(const int32_t *sound, uint32_t from, uint32_t n)
{
    uint32_t i;
    int32_t p = 0;
    for (i = from; i < from + n; i++)
        if (sound[i] > p || -sound[i] > p)
            p = sound[i] < 0 ? -sound[i] : sound[i];
    return p;
}
/* a voice for the end of the chain's tests: the first one, with the EOC effects out of the way (no delay heard, no
 * reverb back, a compressor that does nothing) */
#define BURST (16u * DRONE_BLOCK_FRAMES)        /* 93 ms of sound */
static void burst_then(drone_controls_t *c, uint32_t n)     /* from rest: the voice on for a burst, then off; n frames in mono[] */
{
    drone_init(&engine);
    c->voice[0].on = 1;
    render_from(c, 0, BURST);
    c->voice[0].on = 0;
    render_from(c, BURST, n - BURST);
}
static int silent(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (mono[i])
            return 0;
    return 1;
}
static int32_t peak(uint32_t n)
{
    uint32_t i;
    int32_t p = 0;
    for (i = 0; i < n; i++)
        if (mono[i] > p || -mono[i] > p)
            p = mono[i] < 0 ? -mono[i] : mono[i];
    return p;
}
static uint32_t cycles(uint32_t n)              /* times it goes up through zero, from well below to well above */
{
    uint32_t i, count = 0;
    int below = 0;
    int32_t well = peak(n) / 4;
    for (i = 0; i < n; i++) {
        if (mono[i] < -well)
            below = 1;
        if (mono[i] > well && below) {
            below = 0;
            count++;
        }
    }
    return count;
}
/* how much of the signal is at this frequency. The signal is faded in and out (a Hann window), so that a strong
 * tone at another frequency does not count */
static double part_at(uint32_t n, double hz)
{
    double re = 0, im = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double faded = mono[i] * (1.0 - cos(2.0 * M_PI * i / n));
        re += faded * cos(2.0 * M_PI * hz * i / RATE);
        im += faded * sin(2.0 * M_PI * hz * i / RATE);
    }
    return sqrt(re * re + im * im) / n;
}

static uint32_t swells(uint32_t n)              /* times the loudness, block by block, comes up through its middle */
{
    uint32_t at, i, count = 0;
    int32_t middle = peak(n) / 2;
    int below = 0;
    for (at = 0; at + DRONE_BLOCK_FRAMES <= n; at += DRONE_BLOCK_FRAMES) {
        int32_t loud = 0;
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
            if (mono[at + i] > loud)
                loud = mono[at + i];
        if (loud < middle / 2)
            below = 1;
        if (loud > middle && below) {
            below = 0;
            count++;
        }
    }
    return count;
}

/* the oscillator alone, a second of it: how much of what is above half the sample rate comes back down as a false
 * tone at `false_hz`, against the note itself */
static double false_tone(uint32_t wave, uint32_t pitch, double false_hz)
{
    static drone_block_t voice;
    uint32_t at;
    memset(&voice, 0, sizeof voice);
    memset(mono, 0, sizeof mono);               /* the oscillator adds to what is there */
    voice.phase_step = drone_pitch_step(pitch, 64);
    for (at = 0; at < SECOND; at += DRONE_BLOCK_FRAMES)
        drone_oscillator(&voice, wave, drone_pitch_step(pitch, 64), mono + at, DRONE_BLOCK_FRAMES, 0, 0);
    return part_at(SECOND, false_hz) / part_at(SECOND, 440.0 * pow(2.0, ((double)pitch - 69.0) / 12.0));
}

/* ---- the sound of V0.16 (92b3a57), pinned: a hash of every sample it rendered for a few patches. V0.17 took the
 * voices that were not patches away; the patches must sound the same, to the bit ---- */
static uint32_t heard(const drone_controls_t *c, uint32_t calls, uint32_t frames, uint32_t hash)
{
    uint32_t n, i, b;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, frames);
        for (i = 0; i < 2u * frames; i++)
            for (b = 0; b < 32u; b += 8u)               /* FNV-1a, a byte at a time */
                hash = (hash ^ ((uint32_t)out[i] >> b & 255u)) * 16777619u;
    }
    return hash;
}
static void check_pinned(const char *what, uint32_t got, uint32_t want)
{
    if (got != want) {
        printf("FAIL: %s: the sound is not V0.16's (0x%08X)\n", what, got);
        failed = 1;
    }
}
static drone_block_controls_t block_of(uint32_t type, uint32_t kind, uint32_t p0, uint32_t p1, uint32_t p2)
{
    return (drone_block_controls_t){ .type = (uint8_t)type, .kind = (uint8_t)kind, .param = { (uint8_t)p0, (uint8_t)p1, (uint8_t)p2 } };
}
static drone_controls_t three_on(void)          /* the three voices on, with the values the FM-1 starts them with */
{
    drone_controls_t c;
    uint32_t v, l;
    memset(&c, 0, sizeof c);
    for (v = 0; v < 3u; v++) {
        c.voice[v].on = 1;
        c.voice[v].param[DRONE_LEVEL] = 32;
        c.voice[v].param[DRONE_FADE] = 96;
        c.voice[v].send = c.voice[v].send_reverb = 32;
        for (l = 0; l < DRONE_LFOS; l++) {
            c.voice[v].lfo[l][DRONE_LFO_SPEED] = 40;
            c.voice[v].lfo[l][DRONE_LFO_DEPTH] = 127;
        }
    }
    c.reverb[DRONE_REVERB_DECAY] = c.reverb[DRONE_REVERB_TONE] = 64;
    c.reverb[DRONE_REVERB_RETURN] = 127;
    c.master = DRONE_MASTER_MAX;
    return c;
}

static const char *const filter_called[DRONE_NFILTER] = { "ladder", "MS-20", "Polivoks", "Wasp" };
static void check_filter(uint32_t filter, const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s: %s\n", filter_called[filter], what);
        failed = 1;
    }
}

/* ---- the bank of LFOs: the controls at their start, the voices silent ---- */
static drone_controls_t banked(void)
{
    drone_controls_t c;
    uint32_t l, p;
    memset(&c, 0, sizeof c);
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        for (p = 0; p < DRONE_BANK_NPARAM; p++)
            c.bank[l][p] = drone_bank_spec[p].start;
    c.tempo = DRONE_TEMPO_START;
    c.master = DRONE_MASTER_MAX;
    return c;
}
static void bank_calls(const drone_controls_t *c, uint32_t calls)
{
    uint32_t n;
    for (n = 0; n < calls; n++)
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
}
#define CALLS_A_SECOND ((double)SECOND / DRONE_BLOCK_FRAMES)
/* how many cycles a bank LFO goes in so many calls: the times its phase goes round, and where it is */
static double bank_cycles(const drone_controls_t *c, uint32_t lfo, uint32_t calls)
{
    uint32_t n, rounds = 0, first = engine.bank.lfo[lfo].phase, was = first;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        rounds += engine.bank.lfo[lfo].phase < was;
        was = engine.bank.lfo[lfo].phase;
    }
    return rounds + (double)was / 4294967296.0 - (double)first / 4294967296.0;
}
static double beats_in(const drone_controls_t *c, uint32_t calls)    /* the clock's beats in so many calls */
{
    uint32_t n, beats = 0, was = engine.bank.clock_phase, first = was;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        beats += engine.bank.clock_phase < was;
        was = engine.bank.clock_phase;
    }
    return beats + (double)was / 4294967296.0 - (double)first / 4294967296.0;
}
static uint32_t apart(uint32_t a, uint32_t b)   /* how far two phases are, the short way round */
{
    uint32_t d = a - b;
    return d < 0x80000000u ? d : 0u - d;
}
#define BANK_UP 11u                             /* a bank LFO that is always up: no LEVEL, all the OFFSET up */
#define BANK_DOWN 10u                           /* and one always down */
static void bank_steady(drone_controls_t *c)
{
    c->bank[BANK_UP][DRONE_BANK_LEVEL] = c->bank[BANK_DOWN][DRONE_BANK_LEVEL] = 0;
    c->bank[BANK_UP][DRONE_BANK_OFFSET] = 200;
    c->bank[BANK_DOWN][DRONE_BANK_OFFSET] = 0;
}
static uint8_t ratio_of(uint32_t times, uint32_t beats)      /* a synced LFO's RATIO: so many cycles in so many beats */
{
    uint32_t r;
    for (r = 0; r < DRONE_BANK_RATIOS; r++)
        if (drone_bank_times[r] == times && drone_bank_beats[r] == beats)
            return (uint8_t)r;
    printf("FAIL: no ratio of %u in %u beats\n", (unsigned)times, (unsigned)beats);
    failed = 1;
    return 0;
}
static void bank_start(uint8_t *value)          /* a bank LFO's values at their start */
{
    uint32_t p;
    for (p = 0; p < DRONE_BANK_NPARAM; p++)
        value[p] = drone_bank_spec[p].start;
}
#define AT(where) ((uint32_t)((where) * 4294967296.0))      /* a place in a step, 0 .. 1, as a phase */
/* the approved draft's shapes, in floating point: a shape's height, 0 .. 1, at `where` (0 .. 1) of its step for a
 * WIDTH 0 .. 100; `now`, `next`: this step's random number and the next one's, 0 .. 1 */
static double shape_want(uint32_t shape, double where, double width, double now, double next)
{
    double w = width / 100.0, x, lean;
    uint32_t slots;
    switch (shape) {
    case DRONE_BANK_GATE:
        return where < w ? 1 : 0;
    case DRONE_BANK_RATCHET2:
    case DRONE_BANK_RATCHET4:
        slots = shape == DRONE_BANK_RATCHET2 ? 4u : 8u;
        x = where * slots;
        return floor(x) < floor(w * slots + 0.5) && x - floor(x) < 0.5 ? 1 : 0;
    case DRONE_BANK_SOFT_GATE:
        return where < w ? fmin(1, where / 0.04) : w > 0 ? fmax(0, 1 - (where - w) / 0.04) : 0;
    case DRONE_BANK_TRIANGLE:
        return where < w ? where / w : 1 - (where - w) / (1 - w);
    case DRONE_BANK_TRAPEZOID:
        x = (1 - w) / 2;
        return x <= 0 ? 1 : where < x ? where / x : where > 1 - x ? (1 - where) / x : 1;
    case DRONE_BANK_SINE:
    case DRONE_BANK_HUMP:
        lean = where < w ? 0.5 * where / w : 0.5 + 0.5 * (where - w) / (1 - w);
        return shape == DRONE_BANK_SINE ? 0.5 - 0.5 * cos(2 * M_PI * lean) : sin(M_PI * lean);
    case DRONE_BANK_EXP:
    case DRONE_BANK_SOFT_EXP:
        x = exp(-where / (0.03 + 0.4 * w));
        return shape == DRONE_BANK_SOFT_EXP ? x * fmin(1, where / 0.04) : x;
    case DRONE_BANK_LOG:
    case DRONE_BANK_SOFT_LOG:
        x = 0.25 + 0.75 * w;
        x = where < x ? 1 - pow(where / x, 3) : 0;
        return shape == DRONE_BANK_SOFT_LOG ? x * fmin(1, where / 0.04) : x;
    case DRONE_BANK_RANDOM:
        return fmin(1, fmax(0, 0.5 + (now - 0.5) * 2 * w));
    default:
        return now + (next - now) * (where * (1 - w) + w * (0.5 - 0.5 * cos(M_PI * where)));
    }
}

/* ---- the string: a bowed string of two delay lines, a voice that sounds by itself. Ten seconds of it fit here ---- */
static int32_t string_wave[10u * SECOND + DRONE_BLOCK_FRAMES];
static void render_string(const drone_controls_t *c, uint32_t from, uint32_t n)    /* into string_wave[from ..], 1 = a full sample; every frame checked */
{
    uint32_t at, i;
    for (at = from; at < from + n; at += DRONE_BLOCK_FRAMES) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            if (out[2 * i] < -8388608 || out[2 * i] > 8388607)
                range_ok = 0;
            string_wave[at + i] = out[2 * i] / 256;
        }
    }
}
static int32_t string_peak(uint32_t from, uint32_t n)
{
    uint32_t i;
    int32_t top = 0;
    for (i = from; i < from + n; i++)
        top = abs(string_wave[i]) > top ? abs(string_wave[i]) : top;
    return top;
}
static int32_t string_jump(uint32_t from, uint32_t n)      /* the largest step from one frame to the next */
{
    uint32_t i;
    int32_t top = 0;
    for (i = from + 1; i < from + n; i++)
        top = abs(string_wave[i] - string_wave[i - 1]) > top ? abs(string_wave[i] - string_wave[i - 1]) : top;
    return top;
}
static double string_mean(uint32_t from, uint32_t n)
{
    uint32_t i;
    double sum = 0;
    for (i = from; i < from + n; i++)
        sum += string_wave[i];
    return sum / n;
}
/* the period in frames: the time from the first to the last time it goes up through zero after being well below, over the cycles between */
static double string_period(uint32_t from, uint32_t n)
{
    uint32_t i, cycles_seen = 0;
    int below = 0;
    int32_t well = string_peak(from, n) / 4;
    double first = 0, last = 0;
    for (i = from + 1; i < from + n; i++) {
        if (string_wave[i] < -well)
            below = 1;
        if (below && string_wave[i - 1] <= 0 && string_wave[i] > 0) {
            last = i - 1 + (double)(-string_wave[i - 1]) / (string_wave[i] - string_wave[i - 1]);
            if (!cycles_seen++)
                first = last;
            below = 0;
        }
    }
    return cycles_seen > 1u ? (last - first) / (cycles_seen - 1u) : 0.0;
}
/* the period in frames near `want`, from the wave's own autocorrelation (a peak between 0.9 and 1.1 of `want`, its top by a parabola):
 * steadier than the zero crossings when the wave is dark or changes with the pitch */
static double string_period_near(uint32_t from, uint32_t n, double want)
{
    uint32_t low = (uint32_t)(want * 0.9), high = (uint32_t)(want * 1.1) + 1u, lag, best = low, i;
    double sum, top = -1e300, before, after;
    for (lag = low; lag <= high; lag++) {
        sum = 0;
        for (i = from; i + high < from + n; i++)
            sum += (double)string_wave[i] * string_wave[i + lag];
        if (sum > top) {
            top = sum;
            best = lag;
        }
    }
    for (before = after = 0, i = from; i + high < from + n; i++) {
        before += (double)string_wave[i] * string_wave[i + best - 1u];
        after += (double)string_wave[i] * string_wave[i + best + 1u];
    }
    return best + 0.5 * (before - after) / (before - 2.0 * top + after);
}
/* what the string's drone_soft gives at its flat top (a wave of 1.5 full samples and more), after the VCA at 127 (4064 / 4096), the level at 127
 * (32512 / 32768) and the mix's soft: a wave "at the rails" is there; and what a full sample before that soft becomes: the string's ceiling */
static int32_t string_rails(void)
{
    return drone_soft(((32767 * 4064 >> 12) * 32512) >> 15);
}
static int32_t string_ceiling(void)
{
    return drone_soft(((drone_soft(32767) * 4064 >> 12) * 32512) >> 15);
}
static uint32_t string_at_rails(uint32_t from, uint32_t n)   /* the frames within 2 % of the rails */
{
    uint32_t i, count = 0;
    for (i = from; i < from + n; i++)
        count += abs(string_wave[i]) >= string_rails() - string_rails() / 50;
    return count;
}
static double string_rms(uint32_t from, uint32_t n)
{
    uint32_t i;
    double sum = 0;
    for (i = from; i < from + n; i++)
        sum += (double)string_wave[i] * string_wave[i];
    return sqrt(sum / n);
}
static double string_highs(uint32_t from, uint32_t n)      /* the first difference's rms over the rms: more with more highs */
{
    uint32_t i;
    double sum = 0;
    for (i = from + 1; i < from + n; i++)
        sum += (double)(string_wave[i] - string_wave[i - 1]) * (string_wave[i] - string_wave[i - 1]);
    return sqrt(sum / (n - 1u)) / string_rms(from, n);
}
/* the partials of a string: a Hann-windowed DFT of string_wave[from .. from + SPECTRUM_N), at 0.5 .. 6.5 times the pitch (`want`, its period in frames)
 * in steps of 0.01 of it, and a parabola through the top of a peak. Not a search near an answer: the second partial is the lowest peak above 1.2 that has
 * a tenth of the pitch's own amplitude, so a string that has none near the table's ratio fails the test */
#define SPECTRUM_N 65536u
#define SPECTRUM_STEPS 601u
static double spectrum[SPECTRUM_STEPS];
static void string_spectrum(uint32_t from, double want)
{
    static double windowed[SPECTRUM_N];
    uint32_t i, k;
    for (i = 0; i < SPECTRUM_N; i++)
        windowed[i] = string_wave[from + i] * (0.5 - 0.5 * cos(2.0 * M_PI * i / SPECTRUM_N));
    for (k = 0; k < SPECTRUM_STEPS; k++) {
        double step = 2.0 * M_PI * (0.5 + 0.01 * k) / want, c = cos(step), sn = sin(step), re = 1, im = 0, sum_re = 0, sum_im = 0;
        for (i = 0; i < SPECTRUM_N; i++) {      /* the sum of x e^(-j step i), the phasor turned by a product a frame */
            double next_re = re * c + im * sn;
            im = im * c - re * sn;
            re = next_re;
            sum_re += windowed[i] * re;
            sum_im += windowed[i] * im;
        }
        spectrum[k] = sqrt(sum_re * sum_re + sum_im * sum_im);
    }
}
static double spectrum_peak_at(uint32_t k)       /* the ratio of the peak at step k, by a parabola */
{
    double before = spectrum[k - 1u], top = spectrum[k], after = spectrum[k + 1u];
    return 0.5 + 0.01 * (k + 0.5 * (before - after) / (before - 2.0 * top + after));
}
static double spectrum_highest(double low, double high)    /* the ratio of the highest peak between two ratios */
{
    uint32_t k, best = 0;
    for (k = 1; k + 1u < SPECTRUM_STEPS; k++) {
        double at = 0.5 + 0.01 * k;
        if (at >= low && at <= high && spectrum[k] > spectrum[k - 1u] && spectrum[k] >= spectrum[k + 1u] && (!best || spectrum[k] > spectrum[best]))
            best = k;
    }
    return best ? spectrum_peak_at(best) : 0.0;
}
static double spectrum_second(void)             /* the lowest peak above 1.2 with a tenth of the pitch's amplitude */
{
    double pitch = spectrum_highest(0.9, 1.1);
    uint32_t k, pitch_k = (uint32_t)((pitch - 0.5) / 0.01 + 0.5);
    for (k = 71; k + 1u < SPECTRUM_STEPS; k++)
        if (spectrum[k] > spectrum[k - 1u] && spectrum[k] >= spectrum[k + 1u] && spectrum[k] > 0.1 * spectrum[pitch_k])
            return spectrum_peak_at(k);
    return 0.0;
}
static void string_start(drone_voice_controls_t *voice)      /* its string's values at their start */
{
    uint32_t k;
    for (k = 0; k < DRONE_STRING_NCTL; k++)
        voice->string[k] = drone_string_spec[k].start;
}
static drone_controls_t bowed(uint32_t pitch)       /* the string's voice (OP5), plain()'s first voice moved there: a string at a pitch, then a level; from rest; its
                                                     * controls at their start; no other voice */
{
    drone_controls_t c = plain();
    drone_voice_controls_t *bow = &c.voice[DRONE_STRING_VOICE];
    *bow = c.voice[0];
    memset(&c.voice[0], 0, sizeof c.voice[0]);
    bow->on = 1;
    string_start(bow);
    bow->block[OSC] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_STRING, .param = { (uint8_t)pitch, 64 } };
    bow->block[FILTER] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCA, .param = { 127, 0 } };
    bow->block[AMP].type = DRONE_BLOCK_NONE;
    return c;
}
static drone_string_t *bow_string(drone_t *e)       /* the string's state: the engine's one string, which voice DRONE_STRING_VOICE plays */
{
    return &e->string;
}

/* ---- the bow's tip: the engine's fixed-point step and the page's (Bow Craft Draft 5) floats side by side. Arm and depth: 1 is the top height ---- */
typedef struct { uint32_t landed[32], count; int32_t force_last, depth_top, speed_top; uint32_t touching_last; } tip_run_t;
/* `frames` frames of the tip, from rest on the arm `from`, the arm at `to` from the first frame (a step), BOUNCE `bounce` (0 .. 127): the frames of its landings */
static void tip_run(tip_run_t *run, int32_t from, int32_t to, int32_t bounce, uint32_t frames)
{
    drone_tip_t tip;
    int32_t damp = drone_between(drone_string_bounce_damp, bounce * 256), landed;
    uint32_t f;
    memset(run, 0, sizeof *run);
    drone_tip_rest(&tip, from);
    for (f = 0; f < frames; f++) {
        landed = drone_tip_step(&tip, to, damp);
        if (landed >= 0 && run->count < 32u)
            run->landed[run->count++] = f;
        run->depth_top = tip.depth > run->depth_top ? tip.depth : run->depth_top;
        run->speed_top = abs(tip.speed) > run->speed_top ? abs(tip.speed) : run->speed_top;
    }
    run->force_last = drone_tip_force(&tip);
    run->touching_last = tip.touching;
}
static void tip_run_reference(tip_run_t *run, double from, double to, double bounce_percent, uint32_t frames)
{
    const double stick = 2 * M_PI * 3.5, stick_damp = 0.08, contact = 2 * M_PI * 150, dt = 1.0 / RATE;
    double back = 0.7 * bounce_percent / 100, ln = back > 0 ? log(back) : 0, zeta = back > 0 ? -ln / sqrt(M_PI * M_PI + ln * ln) : 1.0;
    double bed = stick * stick / (stick * stick + contact * contact), depth = from >= 0 ? from * bed : from, speed = 0;
    double spring = depth >= 0 ? contact * contact * depth : 0;
    int touching = depth >= 0;
    uint32_t f;
    memset(run, 0, sizeof *run);
    for (f = 0; f < frames; f++) {
        speed += (stick * stick * (to - depth) - 2 * stick_damp * stick * speed - spring) * dt;
        depth += speed * dt;
        if (depth >= 0) {
            spring = contact * contact * depth + 2 * zeta * contact * speed;
            if (!touching && run->count < 32u)
                run->landed[run->count++] = f;
            touching = 1;
        } else {
            spring = 0;
            touching = 0;
        }
    }
}
/* the landings of the engine's string, a call of 16 frames at a time: counts the frames where the tip goes from the air to the string, and (`crossings`, or 0) the
 * times the arm goes from the air up to the string's line (0 or more), which the LFO's steps up are */
static uint32_t string_landings(const drone_controls_t *c, uint32_t from, uint32_t n, uint32_t *crossings)
{
    uint32_t at, count = 0, was = bow_string(&engine)->tip.touching, i, arm_on = 0, first = 1;
    if (crossings)
        *crossings = 0;
    for (at = from; at < from + n; at += 16u) {
        render_bent(&engine, c, out, 16);
        for (i = 0; i < 16u; i++) {
            if (out[2 * i] < -8388608 || out[2 * i] > 8388607)
                range_ok = 0;
            string_wave[at + i] = out[2 * i] / 256;
        }
        count += bow_string(&engine)->tip.touching && !was;
        was = bow_string(&engine)->tip.touching;
        if (crossings && !first)
            *crossings += bow_string(&engine)->arm >= 0 && !arm_on;
        arm_on = bow_string(&engine)->arm >= 0;
        first = 0;
    }
    return count;
}

/* a struck string: the bow in the air for half a second, then PRESS 64 at SPEED 0 (one landing, BOUNCE 0), 3 s in all, into string_wave */
static void string_struck(uint32_t pitch, uint32_t structure)
{
    drone_controls_t bow = bowed(pitch);
    bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 0;
    bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
    bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_BOUNCE] = 0;
    bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_STRUCTURE] = (uint8_t)structure;
    drone_init(&engine);
    string_landings(&bow, 0, SECOND / 2, 0);
    bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 64;
    string_landings(&bow, SECOND / 2, 3 * SECOND - SECOND / 2, 0);
}

/* ---- a BOW's own feedback loop (FEEDBACK, COMB, COMB FREQ, CUTOFF, RESONANCE): the golden samples of the Bow Craft page's engine (makeBowCore, the knobs' path), which
 * drone_string must give to the bit. Each case is run from rest in calls of 256 frames, 345 calls (2 s; one case fewer: LOOP_TO_RETURN), nothing coming in; a stage's values hold from its call on.
 * `string`: PRESS, SPEED, POINT, BOUNCE, RING, BRIGHT, STRUCTURE (TUNE 64, SYMPA 0); `loop`: FEEDBACK, COMB, COMB FREQ, CUTOFF, RESONANCE, whole steps; `step`: the page's
 * stepOf(hz). `hash`: FNV-1a over the four bytes of each sample; `samples`: 16 from call 86. Made by local/bow_loop_golden.js (git-ignored) from bow-craft's index.html:
 *   node local/bow_loop_golden.js /Users/kevinfilteau/KevinSint/bow-craft/index.html
 * which also prints the page's delay for each COMB FREQ step (drone_comb_delay) ---- */
#define LOOP_CALLS 345u
#define LOOP_TO_RETURN 170u    /* the case that turns the loop off and on: the page's samples up to the call the loop comes back on in. There the firmware starts the
                                 * loop from a clear ring, comb line and low-pass (no click of stale frames: tests below); the page plays what its ring held */
#define LOOP_SHOWN_CALL 86u
#define LOOP_SHOWN 16u
typedef struct {
    const char *name;
    uint32_t stages;
    struct { uint32_t call, step; uint8_t string[DRONE_STRING_TUNE]; uint8_t loop[DRONE_LOOP_NCTL]; } stage[6];
    int32_t peak;
    uint32_t hash;
    int32_t samples[LOOP_SHOWN];
    uint32_t calls;                     /* the calls run: LOOP_CALLS, or fewer where the firmware leaves the page on purpose */
} loop_golden_t;
static const loop_golden_t loop_golden[] = {
{ "FEEDBACK 64 alone", 1, { { 0, 9005115, { 64, 64, 64, 51, 78, 79, 64 }, { 64, 0, 0, 127, 0 } } },
  16507, 0x6ab9f738, { -5700, -5927, -6199, -6488, -6754, -6953, -7121, -7284, -7339, -7227, -7267, -7897, -8887, -9711, -10245, -10442 }, LOOP_CALLS },
{ "FEEDBACK 40, COMB 64 at step 64, CUTOFF 80, RESONANCE 64", 1, { { 0, 9005115, { 64, 64, 64, 51, 78, 79, 64 }, { 40, 64, 64, 80, 64 } } },
  16858, 0x6b509c27, { -8076, -7952, -7821, -7687, -7561, -7450, -7358, -7290, -7246, -7234, -7261, -7330, -7444, -7599, -7793, -8021 }, LOOP_CALLS },
{ "FEEDBACK 96, COMB and COMB FREQ at the top, CUTOFF 40, RESONANCE 127", 1, { { 0, 9005115, { 64, 64, 64, 51, 78, 79, 64 }, { 96, 127, 127, 40, 127 } } },
  15601, 0xb72d925f, { 4367, 4065, 3696, 3302, 2951, 2703, 2589, 2609, 2743, 2947, 3171, 3332, 3338, 3138, 2730, 2135 }, LOOP_CALLS },
{ "FEEDBACK 127, COMB 64 at 20 Hz (the longest line), low pitch, slow bow", 1, { { 0, 5354393, { 100, 30, 64, 51, 78, 79, 64 }, { 127, 64, 0, 127, 0 } } },
  26933, 0x663c50d1, { 16038, 18402, 18707, 18227, 17495, 16696, 16128, 16189, 17587, 20770, 22494, 19362, 12223, 4440, -2665, -7435 }, LOOP_CALLS },
{ "FEEDBACK 127, COMB 127, light press, fast bow near the bridge", 1, { { 0, 21417570, { 40, 127, 110, 51, 78, 79, 64 }, { 127, 127, 64, 80, 127 } } },
  11626, 0x39f50c25, { 2530, 3178, 3434, 3272, 3054, 2929, 2781, 2377, 1723, 1021, 412, -97, -866, -2328, -3814, -4841 }, LOOP_CALLS },
{ "FEEDBACK 64, COMB 127 at step 38, a slow bow on a high note", 1, { { 0, 42835140, { 64, 10, 64, 51, 78, 79, 64 }, { 64, 127, 38, 127, 64 } } },
  15197, 0x5757d3b6, { -4387, -5377, -5724, -4721, -2943, -1527, -1145, -1833, -3031, -3688, -3167, -1657, -1114, -3178, -6032, -7486 }, LOOP_CALLS },
{ "FEEDBACK 96 through CUTOFF 40, lowest note, brightest", 1, { { 0, 2920578, { 127, 100, 0, 51, 127, 127, 64 }, { 96, 0, 0, 40, 0 } } },
  17624, 0x238eee13, { 2245, 2226, 2205, 2186, 2171, 2160, 2149, 2138, 2125, 2110, 2094, 2082, 2068, 2052, 2030, 2005 }, LOOP_CALLS },
{ "everything at its top, highest note, darkest bridge", 1, { { 0, 77882074, { 64, 64, 64, 51, 127, 0, 64 }, { 127, 127, 127, 127, 127 } } },
  4756, 0xcda87006, { 1, -1, -1, 1, -2, 0, -1, 0, -1, -1, -1, 2, 0, 0, 0, -1 }, LOOP_CALLS },
{ "FEEDBACK 40 with STRUCTURE 96", 1, { { 0, 14294513, { 64, 64, 64, 51, 78, 79, 96 }, { 40, 64, 100, 80, 0 } } },
  12094, 0xabd7b0c4, { -1625, -1747, -1705, -1492, -1169, -872, -793, -903, -945, -909, -787, -556, -230, 165, 591, 976 }, LOOP_CALLS },
{ "changes between calls: the loop off and on, COMB off and on, COMB FREQ and CUTOFF steps", 6, { { 0, 10708785, { 64, 64, 64, 51, 78, 79, 64 }, { 64, 64, 50, 127, 0 } },
    { 60, 10708785, { 64, 64, 64, 51, 78, 79, 64 }, { 64, 64, 90, 40, 0 } },
    { 120, 16063178, { 64, 64, 64, 51, 78, 79, 64 }, { 0, 64, 90, 40, 0 } },
    { 170, 16063178, { 64, 64, 64, 51, 78, 79, 64 }, { 96, 0, 90, 40, 64 } },
    { 230, 16063178, { 64, 64, 64, 51, 78, 79, 64 }, { 96, 100, 20, 40, 127 } },
    { 290, 16063178, { 64, 64, 64, 51, 78, 79, 64 }, { 96, 100, 20, 127, 127 } } },
  18367, 0x8f00a4f6, { 9451, 9693, 9900, 10072, 10218, 10344, 10456, 10560, 10658, 10746, 10824, 10891, 10948, 10995, 11034, 11061 }, LOOP_TO_RETURN },
{ "the bow stops and the loop keeps the string going", 2, { { 0, 9005115, { 64, 64, 64, 51, 78, 79, 64 }, { 127, 0, 0, 80, 64 } },
    { 100, 9005115, { 64, 0, 64, 51, 78, 79, 64 }, { 127, 0, 0, 80, 64 } } },
  22677, 0xe7e86f55, { 8367, 7511, 6427, 5247, 4057, 2533, -1335, -6066, -7572, -9396, -10699, -10203, -9888, -10629, -11401, -11836 }, LOOP_CALLS },
{ "a bow in the air with FEEDBACK 127, after it bowed", 2, { { 0, 9005115, { 64, 64, 64, 51, 78, 79, 64 }, { 127, 64, 64, 80, 64 } },
    { 100, 9005115, { 10, 64, 64, 51, 78, 79, 64 }, { 127, 64, 64, 80, 64 } } },
  13628, 0x17064b57, { 4062, 936, 325, -330, -1459, -2440, -3383, -4647, -6409, -8687, -9422, -7634, -6020, -4151, -1807, -124 }, LOOP_CALLS },
};
static drone_string_t loop_string;     /* a string of its own, called as drone_chain calls it, with nothing coming in */
/* one call of `loop_string`: the string's seven values and the loop's five, whole steps; the wave in `wave` */
static void loop_call(uint32_t step, const uint8_t *string, const uint8_t *loop, int32_t *wave, uint32_t frames)
{
    int32_t value_q8[DRONE_STRING_NCTL], loop_q8[DRONE_LOOP_NCTL];
    uint32_t k, i;
    for (k = 0; k < DRONE_STRING_NCTL; k++)
        value_q8[k] = k < DRONE_STRING_TUNE ? string[k] * 256 : k == DRONE_STRING_TUNE ? 64 * 256 : 0;
    for (k = 0; k < DRONE_LOOP_NCTL; k++)
        loop_q8[k] = loop[k] * 256;
    for (i = 0; i < frames; i++)
        wave[i] = 0;
    drone_string(&loop_string, step, wave, frames, 0, 0, value_q8, loop_q8);
}
static void loop_rest(void)
{
    memset(&loop_string, 0, sizeof loop_string);
    drone_string_rest(&loop_string, 0);
}
/* a golden case from rest: its hash, its peak and the samples shown */
static uint32_t loop_case(const loop_golden_t *g, int32_t *peak, int32_t *shown)
{
    int32_t wave[DRONE_BLOCK_FRAMES];
    uint32_t call, at = 0, i, b, hash = 2166136261u;
    loop_rest();
    *peak = 0;
    for (call = 0; call < g->calls; call++) {
        while (at + 1u < g->stages && g->stage[at + 1u].call <= call)
            at++;
        loop_call(g->stage[at].step, g->stage[at].string, g->stage[at].loop, wave, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            *peak = abs(wave[i]) > *peak ? abs(wave[i]) : *peak;
            for (b = 0; b < 32u; b += 8u)
                hash = (hash ^ ((uint32_t)wave[i] >> b & 255u)) * 16777619u;
            if (call == LOOP_SHOWN_CALL && i < LOOP_SHOWN)
                shown[i] = wave[i];
        }
    }
    return hash;
}
static drone_loop_t comb_alone;
static int32_t comb_wave[1024];
static int comb_line_clear(void)
{
    uint32_t n;
    for (n = 0; n < DRONE_COMB_LINE; n++)
        if (comb_alone.comb[n])
            return 0;
    return 1;
}

/* ---- the KICK (OP6): its wiring into the engine, for any engine that keeps kick.h's contract (silent with no hit, silent
 * with every MOD LEVEL at 0, a sound after a hit, at the hit's frame): no exact samples of the engine here ---- */
static drone_controls_t kicked(void)            /* no voice; the kick at its start, no trigger, its channel as a voice's at the start */
{
    drone_controls_t c;
    uint32_t k;
    memset(&c, 0, sizeof c);
    for (k = 0; k < DRONE_KICK_NKNOB; k++)
        c.kick.knob[k] = drone_kick_spec[k].start;
    c.kick.level = 96;
    c.kick.send = c.kick.send_reverb = 0;
    c.tempo = DRONE_TEMPO_START;
    c.master = DRONE_MASTER_MAX;
    return c;
}
/* the kick's sequencer at its power-on values (kickseq_spec: one step a sixteenth, 16 steps, CURVE LIN, no GRID, one branch, no gate, so hit k is at k * 16 / HITS steps,
 * where the clock goes over its time) with `hits` hits, and no LFO on it */
static void seq_start(drone_kick_controls_t *kick, uint32_t hits)
{
    uint32_t n;
    for (n = 0; n < KICKSEQ_NVALUE; n++)
        kick->seq[n] = kickseq_spec[n].start;
    kick->seq[KICKSEQ_HITS] = (uint8_t)hits;
    memset(kick->seq_mod, 0, sizeof kick->seq_mod);
}
static int32_t kick_heard;                      /* the most of the kick in the mix, left or right, and in the two sends, in the last kick_calls */
static int32_t kick_sent, kick_sent_reverb;
static void kick_calls(const drone_controls_t *c, uint32_t calls)
{
    uint32_t n, i;
    kick_heard = kick_sent = kick_sent_reverb = 0;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            kick_heard = abs(engine.side[0].mix[2u * i]) > kick_heard ? abs(engine.side[0].mix[2u * i]) : kick_heard;
            kick_heard = abs(engine.side[0].mix[2u * i + 1u]) > kick_heard ? abs(engine.side[0].mix[2u * i + 1u]) : kick_heard;
            kick_sent = abs(engine.side[0].send[i]) > kick_sent ? abs(engine.side[0].send[i]) : kick_sent;
            kick_sent_reverb = abs(engine.side[0].send_reverb[i]) > kick_sent_reverb ? abs(engine.side[0].send_reverb[i]) : kick_sent_reverb;
        }
    }
}
/* from rest, a call with no hit (the count of hits by hand the engine starts with is none), then a hit by hand for the next call */
static void kick_from_rest(drone_controls_t *c)
{
    drone_init(&engine);
    render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
    c->kick.hits++;
}
/* ---- a kick at rest (drone_kick_run): no hit and silent for DRONE_KICK_QUIET_FRAMES, or muted after its mute's fade. Its twin is the same engine
 * kept from its silent rest: its count of silent frames set back before each call, which changes no sound ---- */
static drone_t kick_twin;
static int32_t kick_twin_out[2u * DRONE_BLOCK_FRAMES];
static int32_t kick_gap;                        /* the most the engine's mix and sends were off the twin's, since it first rested */
static int kick_exact, kick_rested;             /* up to its first rest the two were the same, to the bit; it rested */
static void kick_twin_calls(const drone_controls_t *c, uint32_t calls)
{
    uint32_t n, i;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        kick_twin.kick.quiet = 0;
        render_bent(&kick_twin, c, kick_twin_out, DRONE_BLOCK_FRAMES);
        kick_rested |= engine.kick.resting != 0;
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            int32_t d = abs(engine.side[0].mix[2u * i] - kick_twin.side[0].mix[2u * i]);
            d = abs(engine.side[0].mix[2u * i + 1u] - kick_twin.side[0].mix[2u * i + 1u]) > d ? abs(engine.side[0].mix[2u * i + 1u] - kick_twin.side[0].mix[2u * i + 1u]) : d;
            d = abs(engine.side[0].send[i] - kick_twin.side[0].send[i]) > d ? abs(engine.side[0].send[i] - kick_twin.side[0].send[i]) : d;
            d = abs(engine.side[0].send_reverb[i] - kick_twin.side[0].send_reverb[i]) > d ? abs(engine.side[0].send_reverb[i] - kick_twin.side[0].send_reverb[i]) : d;
            if (!kick_rested)
                kick_exact &= d == 0;
            kick_gap = d > kick_gap ? d : kick_gap;
        }
    }
}
/* both from drone_init, the engine kept awake as its twin for `awake` calls (so that a hit in them is one with no rest before it) */
static void kick_twins(const drone_controls_t *c, uint32_t awake)
{
    uint32_t n;
    drone_init(&engine);
    drone_init(&kick_twin);
    kick_gap = 0;
    kick_exact = 1;
    kick_rested = 0;
    for (n = 0; n < awake; n++) {
        engine.kick.quiet = 0;
        kick_twin_calls(c, 1);
    }
}
#define KICK_QUIET_CALLS (DRONE_KICK_QUIET_FRAMES / DRONE_BLOCK_FRAMES + 1u)
/* a hit after a rest is within 2 of the same hit with no rest at kick_render's output (tests/kick_test.c). With HP at 0 and
 * DRIVE 0, the channel scales it by the level, the pan and a send, each at most 1 and each a product rounded down: one more each, 4. A
 * low-pass of four poles with no resonance sums its input's last frames with weights of under 1.5 in all, rounded at each of its 4
 * steps: 2 * 1.5 + 4 = 7; DRIVE at its top is a slope of 8 at most near 0 (a gain of 16, its make-up a half): 56, then the channel's 4 */
#define KICK_GAP_PLAIN 4
#define KICK_GAP_SHAPED 60

static void kick_second(const drone_controls_t *c)     /* a second of the kick's own sound into mono[] */
{
    uint32_t n, i;
    for (n = 0; n * DRONE_BLOCK_FRAMES < SECOND; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
            mono[n * DRONE_BLOCK_FRAMES + i] = kick_wave(&engine)[i];
    }
}
static double kick_part(double hz)              /* how much of it is at this frequency: all of the kick is in the second, so there is nothing to fade (part_at) */
{
    double re = 0, im = 0;
    uint32_t i;
    for (i = 0; i < SECOND; i++) {
        re += mono[i] * cos(2.0 * M_PI * hz * i / RATE);
        im += mono[i] * sin(2.0 * M_PI * hz * i / RATE);
    }
    return sqrt(re * re + im * im);
}
static double kick_over_10k(double x)           /* what a sound has over 10 kHz, a frame at a time: two filters of two poles */
{
    static double state[2][2];
    const double g = tan(M_PI * 10000.0 / RATE), k = 1.414;
    uint32_t n;
    for (n = 0; n < 2u; n++) {
        double high = (x - (k + g) * state[n][0] - state[n][1]) / (1.0 + k * g + g * g), band = g * high + state[n][0];
        state[n][0] = band + g * high;
        state[n][1] += 2.0 * g * band;
        x = high;
    }
    return fabs(x);
}
static void kick_tests(void)
{
    drone_controls_t c;
    uint32_t i, k, n;
    {   /* the three MOD LEVELs and the four others: their knobs moved by the bank's LFOs through their amounts, the whole range each way */
        drone_kick_controls_t kick;
        int32_t now[KNOB_FROM_END] = { 0 }, value_q8[DRONE_KICK_NKNOB];
        memset(&kick, 0, sizeof kick);
        for (k = 0; k < DRONE_KICK_NKNOB; k++)
            kick.knob[k] = drone_kick_spec[k].start;
        drone_kick_values(&kick, now, value_q8);
        for (k = 0, n = 1; k < DRONE_KICK_NKNOB; k++)
            n &= value_q8[k] == drone_kick_spec[k].start * 256;
        check("no amount: each value is its knob, in 1/256 of a step", n);
        cable(kick.knob_mod[DRONE_KICK_BODY], KNOB_FROM_LFO + 4, 100);
        cable(kick.knob_mod[DRONE_KICK_CLICK], KNOB_FROM_LFO + 4, -50);
        cable(kick.knob_mod[DRONE_KICK_DRIVE], KNOB_FROM_LFO + 7, 100);
        now[KNOB_FROM_LFO + 4] = 32767;
        now[KNOB_FROM_LFO + 7] = -32767;
        drone_kick_values(&kick, now, value_q8);
        check("an amount of 100 at the LFO's top: the knob's top; -50: half the whole range down; the bottom stops at 0",
              value_q8[DRONE_KICK_BODY] == 127 * 256 && value_q8[DRONE_KICK_CLICK] > 0 && value_q8[DRONE_KICK_CLICK] < 2 * 256
              && value_q8[DRONE_KICK_DRIVE] == 0 && value_q8[DRONE_KICK_TEXTURE] == 64 * 256);
        now[KNOB_FROM_LFO + 4] = 16384;
        drone_kick_values(&kick, now, value_q8);
        check("at half the LFO's height: half the way", abs(value_q8[DRONE_KICK_BODY] - (64 * 256 + 127 * 128)) < 256
              && abs(value_q8[DRONE_KICK_CLICK] - (64 * 256 - 127 * 64)) < 256);
        cable(kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_LFO + 4, 100);
        now[KNOB_FROM_LFO + 4] = 32767;
        drone_kick_values(&kick, now, value_q8);
        check("TAIL starts at 100 % (50 of its 100 steps), takes the LFOs as the others do, and tops at 200 %", drone_kick_spec[DRONE_KICK_TAIL].top == 100 && drone_kick_spec[DRONE_KICK_TAIL].start == 50
              && DRONE_KICK_NKNOB == 9 && value_q8[DRONE_KICK_TAIL] == 100 * 256);
    }
    {   /* no hit: silent; a hit by hand: a sound from that call on, and nothing before it */
        c = kicked();
        drone_init(&engine);
        kick_calls(&c, 40);
        check("the kick with no hit is silent", kick_heard == 0);
        c.kick.hits++;
        kick_calls(&c, 1);
        check("a hit by hand: it sounds in the call it comes in", kick_heard > 0);
        kick_calls(&c, 10);
        check("and after it", kick_heard > 0);
        for (k = 0; k < KICK_PARTS; k++)
            c.kick.knob[k] = 0;
        kick_from_rest(&c);
        kick_calls(&c, 20);
        check("every MOD LEVEL at 0: a hit is silent", kick_heard == 0);
    }
    {   /* the level, the mute and the two sends reach the mix and the effects, as a voice's */
        int32_t loud, at_top;
        c = kicked();
        c.kick.send = c.kick.send_reverb = 127;
        kick_from_rest(&c);
        kick_calls(&c, 30);
        loud = kick_heard;
        check("the two sends take the kick", kick_sent > 0 && kick_sent_reverb > 0);
        c.kick.level = 127;
        kick_from_rest(&c);
        kick_calls(&c, 30);
        at_top = kick_heard;
        check("its level up: louder in the mix", at_top > loud);
        c.kick.level = 0;
        kick_from_rest(&c);
        kick_calls(&c, 30);
        check("its level at 0: not in the mix, still in the sends (PRE)", kick_heard == 0 && kick_sent > 0);
        c.kick.post = 1;
        kick_from_rest(&c);
        kick_calls(&c, 30);
        check("POST: its sends after its level, so none", kick_sent == 0 && kick_sent_reverb == 0);
        c = kicked();
        c.kick.send = 127;
        c.kick.pan = -64;
        kick_from_rest(&c);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        for (i = 0, n = 1, k = 0; i < DRONE_BLOCK_FRAMES; i++) {
            n &= engine.side[0].mix[2u * i + 1u] == 0;
            k |= engine.side[0].mix[2u * i] != 0;
        }
        check("panned all to the left: nothing at the right", n && k);
        c = kicked();
        c.kick.send = 127;
        c.kick.muted = 1;
        kick_from_rest(&c);
        kick_calls(&c, 30);
        check("muted from the start: not in the mix, not in the sends", kick_heard == 0 && kick_sent == 0);
        c.kick.muted = 0;
        c.kick.hits++;
        kick_calls(&c, 2);
        loud = kick_heard;
        c.kick.muted = 1;
        kick_calls(&c, 4u * SECOND / DRONE_BLOCK_FRAMES / 3u);
        c.kick.hits++;
        kick_calls(&c, 30);
        check("unmuted: heard; muted again: after its fade, silent in the mix and the sends", loud > 0 && kick_heard == 0 && kick_sent == 0);
    }
    {   /* the end of the kick: HP 0 and DRIVE 0 leave the engine's sound as it is, to the bit (under the knee of its top); HP or DRIVE change it */
        static kick_t twin;
        int32_t value_q8[DRONE_KICK_NKNOB], wave[DRONE_BLOCK_FRAMES], peak_was = 0, peak_now = 0;
        int32_t no_bank[KNOB_FROM_END] = { 0 };
        int same_all = 1;
        c = kicked();
        c.kick.knob[DRONE_KICK_LPQ] = 127;
        kick_from_rest(&c);
        kick_rest(&twin);
        drone_kick_values(&c.kick, no_bank, value_q8);
        kick_render(&twin, value_q8, KICK_NO_HIT, wave, DRONE_BLOCK_FRAMES);     /* the twin has the calls the engine had: kick_from_rest's one with no hit */
        for (n = 0; n < 40u; n++) {
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            kick_render(&twin, value_q8, n ? KICK_NO_HIT : 0, wave, DRONE_BLOCK_FRAMES);
            same_all &= !memcmp(wave, kick_wave(&engine), sizeof wave);
        }
        check("HP 0, LP 127 (its LPQ is then nothing), DRIVE 0: the kick as its engine makes it, to the bit", same_all);
        for (n = 0; n < 2u; n++) {              /* a high-pass, DRIVE: each a sound of its own, within a full sample */
            int32_t differs = 0, ok = 1;
            c = kicked();
            c.kick.knob[n ? DRONE_KICK_DRIVE : DRONE_KICK_HP] = n ? 127 : 72;
            kick_from_rest(&c);
            kick_rest(&twin);
            for (i = 0; i < 40u; i++) {
                render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
                kick_render(&twin, value_q8, i ? KICK_NO_HIT : 0, wave, DRONE_BLOCK_FRAMES);
                for (k = 0; k < DRONE_BLOCK_FRAMES; k++) {
                    differs |= wave[k] != kick_wave(&engine)[k];
                    ok &= abs(kick_wave(&engine)[k]) <= 32767;
                    if (n) {
                        peak_was = abs(wave[k]) > peak_was ? abs(wave[k]) : peak_was;
                        peak_now = abs(kick_wave(&engine)[k]) > peak_now ? abs(kick_wave(&engine)[k]) : peak_now;
                    }
                }
            }
            check(n ? "DRIVE up: it changes the sound" : "HP up: the high-pass changes the sound",
                  differs && ok);
        }
        /* at full DRIVE the bent sound is made as loud as a half sample comes out of it: a hit near a full sample peaks 6 dB down, at 16383; any engine */
        check("DRIVE all up: the peak held about the same, within 6 dB", peak_now >= peak_was / 2 - 2 && peak_now <= 32767);
    }
    {   /* the kick's top (drone_kick_top). A high-pass at 50 Hz with its resonance at the top makes a body 10 dB over a full sample: it comes out with no hard cut
         * (the sharpest corner: the biggest second difference), and its gain is back at 1 later: the kick is then as its engine makes it again, to the bit */
        int32_t was = 0, was2 = 0, corner = 0, peak = 0, flat = 0, longest = 0;
        static drone_t plain;
        int same_all = 1;
        c = kicked();
        c.kick.knob[DRONE_KICK_CLICK] = c.kick.knob[DRONE_KICK_TEXTURE] = 0;
        c.kick.knob[DRONE_KICK_BODY] = 127;
        c.kick.knob[DRONE_KICK_HP] = 17;
        c.kick.knob[DRONE_KICK_HPQ] = 127;
        c.kick.seq[KICKSEQ_GATE] = 112;         /* 3.9 steps (the old GATE 60's length) */
        kick_from_rest(&c);
        for (n = 0; n < 172u; n++) {
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            for (k = 0; k < DRONE_BLOCK_FRAMES; k++) {
                int32_t now = kick_wave(&engine)[k], bend = abs(now - 2 * was + was2);
                if (n > 1u)                     /* past the hit's own start */
                    corner = bend > corner ? bend : corner;
                flat = now == was && now ? flat + 1 : 0;
                longest = flat > longest ? flat : longest;
                peak = abs(now) > peak ? abs(now) : peak;
                was2 = was;
                was = now;
            }
        }
        printf("kick: a resonant HP over a full sample: peak %d, the sharpest corner %d, the longest flat part %d frames\n", (int)peak, (int)corner, (int)longest);
        check("a kick that its HP makes far louder than a full sample stays within it, near its top", peak <= 32767 && peak > 26000);
        check("and is bent softly, not cut: no corner over 200", corner <= 200);
        c.kick.knob[DRONE_KICK_HP] = c.kick.knob[DRONE_KICK_HPQ] = 0;
        c.kick.knob[DRONE_KICK_BODY] = 64;
        c.kick.seq[KICKSEQ_GATE] = 0;
        kick_calls(&c, 8u * SECOND / DRONE_BLOCK_FRAMES);
        c.kick.hits++;
        plain = engine;
        plain.kick.top_gain = DRONE_KICK_TOP_ONE;
        for (n = 0; n < 40u; n++) {
            static int32_t other[2u * DRONE_BLOCK_FRAMES];
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            render_bent(&plain, &c, other, DRONE_BLOCK_FRAMES);
            same_all &= !memcmp(kick_wave(&engine), kick_wave(&plain), sizeof plain.side[0].source_wave);
        }
        check("later its gain is back at 1: a plain kick is as it was, to the bit", same_all && engine.kick.top_gain == DRONE_KICK_TOP_ONE);
    }
    {   /* HP between 0 and a few steps and back, as an LFO takes it, under a body that its GATE makes long (TAIL 100 %): it comes in and goes out with no jump (it is not there at 0, and cuts at 20 Hz from 0 up) */
        int32_t before = 0, before2 = 0, corner = 0, corner_still[2] = { 0, 0 };
        uint32_t way;
        for (way = 0; way < 3u; way++) {        /* HP still at 0, still at 4, then in and out: no corner sharper than the sound's own */
            corner = 0;
            c = kicked();
            c.kick.knob[DRONE_KICK_CLICK] = c.kick.knob[DRONE_KICK_TEXTURE] = 0;
            c.kick.seq[KICKSEQ_GATE] = 127;
            kick_from_rest(&c);
            for (n = 0; n < 300u; n++) {
                c.kick.knob[DRONE_KICK_HP] = way == 2u ? n / 40u & 1u ? 4 : 0 : way ? 4 : 0;
                render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
                for (k = 0; k < DRONE_BLOCK_FRAMES; k++) {
                    int32_t now = kick_wave(&engine)[k];
                    if (n > 3u)
                        corner = abs(now - 2 * before + before2) > corner ? abs(now - 2 * before + before2) : corner;
                    before2 = before;
                    before = now;
                }
            }
            if (way < 2u)
                corner_still[way] = corner;
        }
        printf("kick: HP in and out under a long body: the sharpest corner %d, with HP still %d and %d\n", (int)corner, (int)corner_still[0], (int)corner_still[1]);
        check("HP comes in and goes out with no jump", corner > 0 && corner <= (corner_still[0] > corner_still[1] ? corner_still[0] : corner_still[1]) + 16);
    }
    {   /* LP: 127 is none. Lower, it takes the highs and leaves the lows; LPQ makes a peak at the cut, all of it at 5 kHz and lower */
        double open_low, open_high, peak_at[2][2];
        static const uint8_t place[2] = { 40, 101 };
        c = kicked();
        c.kick.knob[DRONE_KICK_CLICK] = c.kick.knob[DRONE_KICK_TEXTURE] = 40;     /* under the top's knee, whose bend has highs of its own */
        kick_from_rest(&c);
        kick_second(&c);
        open_low = kick_part(60);
        open_high = kick_part(4000);
        c.kick.knob[DRONE_KICK_LP] = 60;        /* 522 Hz */
        kick_from_rest(&c);
        kick_second(&c);
        printf("kick: LP at 522 Hz: its 4 kHz %.1f dB, its 60 Hz %.2f dB\n", 20.0 * log10(kick_part(4000) / open_high), 20.0 * log10(kick_part(60) / open_low));
        check("LP at 522 Hz: the kick's 4 kHz far down, its 60 Hz as it was", kick_part(4000) < open_high / 300 && fabs(kick_part(60) / open_low - 1.0) < 0.05);
        for (n = 0; n < 2u; n++)
            for (k = 0; k < 2u; k++) {
                c = kicked();                   /* quiet: a peak of 22 dB stays under the top's knee */
                c.kick.knob[DRONE_KICK_CLICK] = c.kick.knob[DRONE_KICK_TEXTURE] = n ? 40 : 0;
                c.kick.knob[DRONE_KICK_BODY] = 12;
                c.kick.knob[DRONE_KICK_LP] = place[n];
                c.kick.knob[DRONE_KICK_LPQ] = k ? 127 : 0;
                kick_from_rest(&c);
                kick_second(&c);
                peak_at[n][k] = kick_part(20.0 * pow(1000.0, place[n] / 127.0));
            }
        for (n = 0; n < 2u; n++) {              /* LPQ 0 is 3 dB down at the cut, 127 is 22 dB up */
            printf("kick: LP %u, LPQ 127 against 0 at the cut: %.1f dB\n", place[n], 20.0 * log10(peak_at[n][1] / peak_at[n][0]));
            check("LPQ all up: a peak of 22 dB at the cut, 25 over LPQ 0", fabs(20.0 * log10(peak_at[n][1] / peak_at[n][0]) - 25.0) < 1.0);
        }
    }
    {   /* LP between 127 and lower and back, as an LFO takes it, under a body that its GATE makes long (TAIL 100 %): it comes in and goes out with no jump, with and without its resonance */
        uint32_t way, resonance;
        for (resonance = 0; resonance < 2u; resonance++)
            for (i = 0; i < 2u; i++) {          /* to 126 and to 100 */
                int32_t before = 0, before2 = 0, corner[3] = { 0, 0, 0 };
                for (way = 0; way < 3u; way++) {
                    c = kicked();
                    c.kick.knob[DRONE_KICK_CLICK] = c.kick.knob[DRONE_KICK_TEXTURE] = 0;
                    c.kick.knob[DRONE_KICK_BODY] = 127;
                    c.kick.knob[DRONE_KICK_LPQ] = resonance ? 127 : 0;
                    c.kick.seq[KICKSEQ_GATE] = 127;
                    kick_from_rest(&c);
                    for (n = 0; n < 600u; n++) {
                        c.kick.knob[DRONE_KICK_LP] = way == 0u || (way == 2u && !(n / 40u & 1u)) ? 127 : i ? 100 : 126;
                        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
                        for (k = 0; k < DRONE_BLOCK_FRAMES; k++) {
                            int32_t now = kick_wave(&engine)[k];
                            if (n > 3u)
                                corner[way] = abs(now - 2 * before + before2) > corner[way] ? abs(now - 2 * before + before2) : corner[way];
                            before2 = before;
                            before = now;
                        }
                    }
                }
                printf("kick: LP 127 to %u and back, LPQ %u: the sharpest corner %d, with LP still %d and %d\n", i ? 100 : 126, resonance ? 127 : 0, (int)corner[2], (int)corner[0], (int)corner[1]);
                check("LP comes in and goes out with no jump", corner[0] > 0 && corner[2] <= (corner[0] > corner[1] ? corner[0] : corner[1]) + 32);
            }
    }
    {   /* the pop of 2026-12-03: a low-pass near its open end with LPQ all up and an LFO on it rang at 20 kHz at each hit. Hits in a row, DRIVE up: LP and its
         * resonance add no step and little over 10 kHz to what the kick has with LP at 127 */
        int32_t open_step = 0, worst_step = 0;
        double open_high = 0, worst_high = 0;
        uint32_t q;
        for (n = 0; n < 1u + 3u * 4u; n++) {    /* LP open, then three places near it by four LPQs */
            int32_t before = 0, step = 0;
            double high = 0;
            q = n ? (n - 1u) % 4u * 42u : 0;
            c = kicked();
            for (i = 0; i < DRONE_BANK_LFOS; i++)
                for (k = 0; k < DRONE_BANK_NPARAM; k++)
                    c.bank[i][k] = drone_bank_spec[k].start;
            c.bank[3][DRONE_BANK_RATE] = 80;
            c.bank[3][DRONE_BANK_RANGE] = 1;
            c.tempo = 120;
            c.kick.knob[DRONE_KICK_CLICK] = 0;
            c.kick.knob[DRONE_KICK_BODY] = 115;
            c.kick.knob[DRONE_KICK_TEXTURE] = 26;
            c.kick.knob[DRONE_KICK_DRIVE] = 127;
            c.kick.knob[DRONE_KICK_LP] = n ? (uint8_t)(127u - (n - 1u) / 4u * 8u) : 127;
            c.kick.knob[DRONE_KICK_LPQ] = (uint8_t)(q > 127u ? 127u : q);
            cable(c.kick.knob_mod[DRONE_KICK_LP], KNOB_FROM_LFO + 3, n ? 8 : 0);
            seq_start(&c.kick, 15);
            drone_init(&engine);
            for (i = 0; i < 4u * 172u; i++) {
                render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
                for (k = 0; k < DRONE_BLOCK_FRAMES; k++) {
                    int32_t now = kick_wave(&engine)[k];
                    double over = kick_over_10k(now);
                    step = abs(now - before) > step ? abs(now - before) : step;
                    high = over > high && i ? over : high;
                    before = now;
                }
            }
            if (!n) {
                open_step = step;
                open_high = high;
            }
            worst_step = step > worst_step ? step : worst_step;
            worst_high = high > worst_high ? high : worst_high;
        }
        printf("kick: an LFO on LP near its open end, LPQ 0 to 127: the biggest step %d, over 10 kHz %.0f; with LP open %d and %.0f\n",
               (int)worst_step, worst_high, (int)open_step, open_high);
        check("no pop: the biggest step no more than twice LP open's, what is over 10 kHz no more than 3 dB up", worst_step <= 2 * open_step && worst_high < open_high * 1.41);
    }
    {   /* DRIVE moved between two calls, all the way, as an LFO with a step moves it: the sound goes to its new DRIVE over the call, with no jump at the calls' border */
        int32_t before = 0, jump = 0, inside = 0;
        c = kicked();
        c.kick.knob[DRONE_KICK_CLICK] = c.kick.knob[DRONE_KICK_TEXTURE] = 0;
        c.kick.seq[KICKSEQ_GATE] = 120;         /* 6.4 steps (the old GATE 100's length) */
        kick_from_rest(&c);
        for (n = 0; n < 60u; n++) {
            c.kick.knob[DRONE_KICK_DRIVE] = n / 4u & 1u ? 127 : 0;
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            if (n > 3u) {
                jump = abs(kick_wave(&engine)[0] - before) > jump ? abs(kick_wave(&engine)[0] - before) : jump;
                for (k = 1; k < DRONE_BLOCK_FRAMES; k++)
                    inside = abs(kick_wave(&engine)[k] - kick_wave(&engine)[k - 1u]) > inside ? abs(kick_wave(&engine)[k] - kick_wave(&engine)[k - 1u]) : inside;
            }
            before = kick_wave(&engine)[DRONE_BLOCK_FRAMES - 1u];
        }
        printf("kick: DRIVE stepped 0 to 127 and back: the biggest step at a call's border %d, inside a call %d\n", (int)jump, (int)inside);
        check("DRIVE stepped: no step at a call's border is bigger than inside a call", jump <= inside && jump > 0);
    }
    {   /* a silent kick rests: never hit, from the first call; after a hit, only once its last tail is over */
        c = kicked();
        drone_init(&engine);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        check("never hit: it rests from the first call", engine.kick.resting == 1);
        kick_twins(&c, 2);
        c.kick.hits++;
        kick_twin_calls(&c, 2);
        check("a hit: it runs", !engine.kick.resting);
        for (n = 0, k = 0; n < 8u * SECOND / DRONE_BLOCK_FRAMES && !engine.kick.resting; n++) {
            kick_twin_calls(&c, 1);
            for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
                k = kick_wave(&kick_twin)[i] ? n : k;           /* the twin's last call with a sound */
        }
        check("after a hit it rests, within 8 s", engine.kick.resting == 1);
        check("not before its tail is over and DRONE_KICK_QUIET_FRAMES after it", (n - 1u - k) * DRONE_BLOCK_FRAMES >= DRONE_KICK_QUIET_FRAMES);
        printf("kick: it rests %u ms after a hit, its tail %u ms\n", n * DRONE_BLOCK_FRAMES * 1000u / SECOND, (k + 1u) * DRONE_BLOCK_FRAMES * 1000u / SECOND);
        check("up to its rest the mix and the sends are the twin's, to the bit", kick_exact);
        kick_twin_calls(&c, 200);
        check("at rest: silent in the mix and the sends", kick_gap == 0);
    }
    for (k = 0; k < 2u; k++) {  /* an HP or an LP that rings on after the engine's end (a short kick, 21 Hz, its resonance at the top): the rest waits for it, and comes */
        int32_t left = 0;
        c = kicked();
        c.kick.knob[DRONE_KICK_TEXTURE] = 0;
        c.kick.knob[k ? DRONE_KICK_LP : DRONE_KICK_HP] = 1;
        c.kick.knob[k ? DRONE_KICK_LPQ : DRONE_KICK_HPQ] = 127;
        drone_init(&engine);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        c.kick.hits++;
        for (n = 0; n < 5u * SECOND / DRONE_BLOCK_FRAMES; n++) {
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            if (engine.kick.resting)
                break;
            for (i = 0, left = 0; i < DRONE_BLOCK_FRAMES; i++)      /* its sound after HP, LP and DRIVE in the last call before the rest */
                left = kick_wave(&engine)[i] > left ? kick_wave(&engine)[i] : -kick_wave(&engine)[i] > left ? -kick_wave(&engine)[i] : left;
        }
        check(k ? "a kick whose LP rings rests too, within 5 s" : "a kick whose HP rings rests too, within 5 s", engine.kick.resting == 1);
        check("it rests when no more is left of the ringing than the filter's rounding (36 of 32767)", left <= 36);
        printf("kick: a rest with its %s at 21 Hz, all resonance, cuts off %d of 32767\n", k ? "LP" : "HP", (int)left);
        for (i = 0, n = 1; i < 4u; i++)
            n &= engine.kick.filter.state[0][k][i] == 0;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
            n &= engine.side[0].mix[2u * i] == 0;
        check("and nothing of it is left after", n);
    }
    {   /* a hit after a rest, against the same hit with no rest: plain, then with the texture at its top, HP, LP and DRIVE up */
        for (k = 0; k < 2u; k++) {
            int32_t gap_hit;
            c = kicked();
            c.kick.send = c.kick.send_reverb = 127;
            if (k) {
                c.kick.knob[DRONE_KICK_TEXTURE] = 127;
                c.kick.knob[DRONE_KICK_HP] = 30;
                c.kick.knob[DRONE_KICK_LP] = 90;
                c.kick.knob[DRONE_KICK_DRIVE] = 127;
            }
            kick_twins(&c, 2);
            c.kick.hits++;
            kick_twin_calls(&c, 8u * SECOND / DRONE_BLOCK_FRAMES);
            kick_rested = 0;
            kick_twin_calls(&c, 1);
            check(k ? "shaped: it rests after a hit" : "plain: it rests after a hit", kick_rested && kick_exact);
            c.kick.pan = 30;                    /* its channel and its filter move while it rests: they glide on as the twin's */
            c.kick.level = 110;
            if (k) {
                c.kick.knob[DRONE_KICK_HP] = 60;
                c.kick.knob[DRONE_KICK_LP] = 80;
            }
            kick_twin_calls(&c, 3);
            kick_gap = 0;
            c.kick.hits++;
            kick_twin_calls(&c, 1);
            check(k ? "shaped: a hit wakes it in its call" : "plain: a hit wakes it in its call", !engine.kick.resting);
            kick_twin_calls(&c, 2u * SECOND / DRONE_BLOCK_FRAMES);
            gap_hit = kick_gap;
            printf("kick: a hit after a rest, %s: the mix and the sends at most %d off the twin's\n", k ? "shaped" : "plain", gap_hit);
            check(k ? "shaped: a hit after a rest is the hit with no rest, in the mix and both sends, within KICK_GAP_SHAPED"
                    : "plain: a hit after a rest is the hit with no rest, in the mix and both sends, within KICK_GAP_PLAIN",
                  gap_hit <= (k ? KICK_GAP_SHAPED : KICK_GAP_PLAIN));
        }
    }
    {   /* a hit in the call where it would rest plays, in that call */
        c = kicked();
        kick_twins(&c, 2);
        c.kick.hits++;
        kick_twin_calls(&c, 1);
        while (engine.kick.quiet < DRONE_KICK_QUIET_FRAMES || engine.kick.resting)
            kick_twin_calls(&c, 1);
        c.kick.hits++;
        kick_calls(&c, 1);
        check("a hit in the call it would rest in: it runs, and sounds", !engine.kick.resting && kick_heard > 0);
    }
    {   /* muted: after its mute's fade it rests; a hit by hand or by the sequencer while it rests plays nothing and is not kept;
         * unmuted, the next hit is in full */
        int32_t step = 0, last = 0;
        int quiet_at_rest = 1, plays = 0;
        c = kicked();
        for (n = 0; n < DRONE_BANK_LFOS; n++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                c.bank[n][k] = drone_bank_spec[k].start;
        c.bank[2][DRONE_BANK_SHAPE] = DRONE_BANK_TRIANGLE;
        c.bank[2][DRONE_BANK_RANGE] = 0;
        c.bank[2][DRONE_BANK_RATE] = 100;
        c.kick.send = c.kick.send_reverb = 127;
        kick_twins(&c, 2);
        c.kick.hits++;
        kick_twin_calls(&c, 3);
        c.kick.muted = 1;
        for (n = 0; n < SECOND / DRONE_BLOCK_FRAMES && !engine.kick.resting; n++) {     /* its fade, as a voice's at its start */
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            if (engine.kick.resting)
                break;
            for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
                int32_t d = abs(engine.side[0].mix[2u * i] - last);
                step = d > step ? d : step;
                last = engine.side[0].mix[2u * i];
            }
        }
        check("muted: it rests after its mute's fade", engine.kick.resting == 2 && engine.kick.out.heard_q16 == 0);
        check("the fade is over before it rests: the last frame before it was 0 in the mix", last == 0);
        printf("kick: the largest step of the mix while its mute fades: %d\n", step);
        seq_start(&c.kick, 16);
        for (n = 0; n < 6u * SECOND / DRONE_BLOCK_FRAMES; n++) {        /* the sequencer hits it on every step, 96 times; the hit before the mute ends */
            if (n % 50u == 0u)
                c.kick.hits++;
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
                quiet_at_rest &= engine.side[0].mix[2u * i] == 0 && engine.side[0].mix[2u * i + 1u] == 0 && engine.side[0].send[i] == 0 && engine.side[0].send_reverb[i] == 0
                                 && kick_wave(&engine)[i] == 0;
            quiet_at_rest &= engine.kick.resting == 2;
        }
        check("muted at rest: hits by hand and by the sequencer play nothing", quiet_at_rest);
        c.kick.seq[KICKSEQ_HITS] = 0;
        c.kick.muted = 0;
        kick_calls(&c, 20);
        check("unmuted: no hit it had is played", kick_heard == 0 && kick_sent == 0);
        c.kick.hits++;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        plays = engine.kick.out.heard_q16 == DRONE_LEVEL_TOP && !engine.kick.resting;
        check("the next hit plays in full: its mute's fade is all up at once", plays);
    }
    {   /* muted while a hit sounds, unmuted soon after its rest: nothing of that hit comes back (its body, the texture's tail) */
        c = kicked();
        c.kick.send = c.kick.send_reverb = 127;
        c.kick.knob[DRONE_KICK_BODY] = c.kick.knob[DRONE_KICK_TEXTURE] = 127;
        kick_from_rest(&c);
        kick_calls(&c, 1);
        c.kick.muted = 1;
        for (n = 0; n < SECOND / DRONE_BLOCK_FRAMES && !engine.kick.resting; n++)
            kick_calls(&c, 1);
        kick_calls(&c, SECOND / DRONE_BLOCK_FRAMES);
        c.kick.muted = 0;
        kick_calls(&c, 20);
        check("muted in a hit, unmuted 1 s after its rest: nothing of the hit comes back", engine.kick.resting && kick_heard == 0 && kick_sent == 0 && kick_sent_reverb == 0);
        c.kick.hits++;
        kick_calls(&c, 2);
        check("and the next hit plays", kick_heard > 0);
    }
}

/* ---- a muted voice that no BOW takes rests: it is not rendered until it is heard again. A voice is heard when it is not muted (or its
 * mute's fade is still going down), or when the string's voice (OP5), heard, takes it as its loop's SOURCE, with FEEDBACK that can let some in ---- */
static drone_t twin;                            /* the same set-up with one change, side by side */
static int32_t twin_out[2u * DRONE_BLOCK_FRAMES];
static drone_controls_t muted_ring(void)        /* five saws at their own notes, on, as plain()'s first voice; OP1 muted */
{
    drone_controls_t c = plain();
    uint32_t v;
    c.voice[0].on = 1;
    c.voice[0].param[DRONE_FADE] = 96;          /* about 0.3 s, as the styles have it */
    c.voice[0].param[DRONE_LEVEL] = 32;
    for (v = 1; v < DRONE_VOICES; v++) {
        c.voice[v] = c.voice[0];
        PITCH(c, v) = (uint8_t)(42 + 7 * v);
    }
    c.voice[0].muted = 1;
    return c;
}
/* a BOW: a string at pitch 30 in its first place, its loop taking voice `from` (0 is OP1) by `feedback`, through no comb and no cut */
static void bow_takes(drone_voice_controls_t *voice, uint32_t from, uint32_t feedback)
{
    voice->block[OSC] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_STRING, .param = { 30, 64 } };
    string_start(voice);
    voice->loop[DRONE_LOOP_FEEDBACK] = (uint8_t)feedback;
    voice->loop[DRONE_LOOP_CUTOFF] = 127;
    voice->loop_source = (uint8_t)(from + 1u);
}
static void calls_of(drone_t *e, const drone_controls_t *c, uint32_t calls)
{
    uint32_t n;
    for (n = 0; n < calls; n++)
        render_bent(e, c, out, DRONE_BLOCK_FRAMES);
}
static int32_t sent_peak(const drone_t *e, uint32_t v)     /* the most of a voice's sound in the last call, as a BOW that takes it hears it */
{
    uint32_t i;
    int32_t p = 0;
    for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
        p = abs(e->voice[v].sent[i]) > p ? abs(e->voice[v].sent[i]) : p;
    return p;
}
static int voice_rests(uint32_t v)              /* not run in the last call: nothing of it for a BOW, its fade at 0 */
{
    return !engine.voice[v].moving && sent_peak(&engine, v) == 0 && engine.voice[v].level_q16 == 0;
}
#define CALLS(seconds) ((uint32_t)((seconds) * CALLS_A_SECOND))
static void mute_rest_tests(void)
{
    drone_controls_t c, t;
    uint32_t i, n, same, call;
    int32_t top, x;

    /* 1. muted, no voice takes it: after its fade it rests, and the mix is as with it off */
    c = muted_ring();
    c.voice[1].on = 1;
    for (i = 2; i < DRONE_VOICES; i++)
        c.voice[i].on = 0;
    t = c;
    t.voice[0].on = 0;
    drone_init(&engine);
    drone_init(&twin);
    calls_of(&engine, &c, CALLS(1));
    calls_of(&twin, &t, CALLS(1));
    check("muted, no BOW takes it: after its fade it rests, nothing of it for a BOW", voice_rests(0) && engine.voice[1].moving);
    for (call = 0, same = 1; call < CALLS(1); call++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &t, twin_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(out, twin_out, sizeof out);
    }
    check("at rest: the sound is the same, sample for sample, as with the voice off", same && voice_rests(0));
    check("the voices that ran in the last call: one; the one on that rested: OP1", drone_voices_sounding(&engine) == 1 && drone_voices_resting(&engine, &c) == 1u);

    /* 2. muted, the heard BOW (OP5) takes it with FEEDBACK above 0: it runs, and the BOW hears it as when it is not muted */
    c = muted_ring();
    for (i = 1; i < DRONE_STRING_VOICE; i++)
        c.voice[i].on = 0;
    bow_takes(&c.voice[DRONE_STRING_VOICE], 0, 64);
    t = c;
    t.voice[0].muted = 0;
    drone_init(&engine);
    drone_init(&twin);
    for (call = 0, same = 1; call < CALLS(1.5); call++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &t, twin_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(engine.voice[DRONE_STRING_VOICE].sent, twin.voice[DRONE_STRING_VOICE].sent, sizeof engine.voice[0].sent) && engine.voice[0].moving;
    }
    check("muted, taken by the heard BOW with FEEDBACK above 0: it runs, the BOW's sound is as with it not muted",
          same && sent_peak(&engine, 0) > 1000 && sent_peak(&engine, DRONE_STRING_VOICE) > 1000 && engine.voice[0].out.heard_q16 == 0);

    /* 3. all five muted, OP5 a BOW that takes OP4 with FEEDBACK at its top: no voice is heard, so none runs */
    c = muted_ring();
    for (i = 0; i < DRONE_VOICES; i++)
        c.voice[i].muted = 1;
    bow_takes(&c.voice[DRONE_STRING_VOICE], DRONE_STRING_VOICE - 1u, 127);
    drone_init(&engine);
    calls_of(&engine, &c, CALLS(1));
    for (i = 0, same = 1; i < DRONE_VOICES; i++)
        same &= voice_rests(i);
    render(&c, SECOND / 4);
    check("all five muted, OP4 taken by the BOW: all five rest, silence", same && silent(SECOND / 4) && drone_voices_sounding(&engine) == 0
          && drone_voices_resting(&engine, &c) == (1u << DRONE_VOICES) - 1u);

    /* every other muted voice rests: taken by OP5 with no string (whatever its SOURCE and FEEDBACK), by OP5's BOW on SELF or on another voice, by OP5 muted
     * or off, or by a STRING block in another voice's chain (OP2: it has no string, OP5 is the one hearer) */
    for (n = 0; n < 6u; n++) {
        static const char *const why[6] = { "muted, the SOURCE of OP5 with no string: it rests (a voice with no string takes no voice)",
                                            "muted, and the BOW is on SELF: it rests", "muted, and the BOW takes another voice: it rests",
                                            "muted, the SOURCE of a STRING block on OP2 at FEEDBACK 127: it rests (only OP5 takes a voice)",
                                            "muted, the SOURCE of the BOW, which is muted too: both rest", "muted, the SOURCE of the BOW, which is off: it rests" };
        c = muted_ring();
        c.voice[3].on = 0;
        if (n == 0u) {                          /* OP5 a saw, its SOURCE OP1 and FEEDBACK at its top */
            c.voice[DRONE_STRING_VOICE].loop_source = 1;
            c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_FEEDBACK] = 127;
        } else if (n < 3u) {                    /* OP5 a BOW on SELF (its own number), or that takes OP3 */
            bow_takes(&c.voice[DRONE_STRING_VOICE], n == 1u ? DRONE_STRING_VOICE : 2u, 127);
        } else if (n == 3u) {
            bow_takes(&c.voice[1], 0, 127);
        } else {
            bow_takes(&c.voice[DRONE_STRING_VOICE], 0, 127);
            c.voice[DRONE_STRING_VOICE].muted = n == 4u;
            c.voice[DRONE_STRING_VOICE].on = n == 4u;
        }
        drone_init(&engine);
        calls_of(&engine, &c, CALLS(1));
        check(why[n], voice_rests(0) && engine.voice[1].moving && engine.voice[2].moving && (n < 4u ? engine.voice[DRONE_STRING_VOICE].moving : voice_rests(DRONE_STRING_VOICE)));
    }

    /* 4. unmuted after a rest: it fades in from nothing, as an unmute of a voice that ran muted (a BOW took it, at no level) */
    c = muted_ring();
    for (i = 1; i < DRONE_VOICES; i++)
        c.voice[i].on = 0;
    t = c;
    t.voice[DRONE_STRING_VOICE].on = 1;         /* the twin: OP5 a BOW that takes OP1, so OP1 runs muted; OP5 at no level is not in the mix */
    t.voice[DRONE_STRING_VOICE].param[DRONE_LEVEL] = 0;
    bow_takes(&t.voice[DRONE_STRING_VOICE], 0, 64);
    drone_init(&engine);
    drone_init(&twin);
    calls_of(&engine, &c, CALLS(1));
    calls_of(&twin, &t, CALLS(1));
    check("on and muted from the start, no BOW takes it: it rests; the twin's runs", voice_rests(0) && twin.voice[0].moving);

    c.voice[0].muted = t.voice[0].muted = 0;
    render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    x = abs(out[0]) > abs(out[2]) ? abs(out[0]) : abs(out[2]);
    for (call = 1, same = 1, top = 0; call < CALLS(0.6); call++) {     /* the loudest of each call, the two side by side */
        int32_t mine = 0, theirs = 0;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &t, twin_out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++) {
            mine = abs(out[i]) > mine ? abs(out[i]) : mine;
            theirs = abs(twin_out[i]) > theirs ? abs(twin_out[i]) : theirs;
        }
        top = theirs > top ? theirs : top;
        same &= abs(mine - theirs) <= theirs / 10 + 40000;     /* the two saws are not in phase: a call's peak can be a call's climb (about 32000) apart */
    }
    check("unmuted after a rest: its first frames near nothing, then it climbs at the FADE's rate, as an unmute", x < top / 100 && same && top > 1000000);

    /* 5. the mute's fade ends before the rest: the rest starts at a call where it is silent already */
    c = muted_ring();
    for (i = 1; i < DRONE_VOICES; i++)
        c.voice[i].on = 0;
    c.voice[0].muted = 0;
    drone_init(&engine);
    calls_of(&engine, &c, CALLS(0.5));
    c.voice[0].muted = 1;
    for (call = 0, same = 1, n = 0; call < CALLS(1) && !n; call++) {
        uint32_t heard_was = engine.voice[0].out.heard_q16;
        int32_t last_was = out[2u * DRONE_BLOCK_FRAMES - 2u];
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        if (!engine.voice[0].moving) {
            n = 1;
            for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++)
                same &= out[i] == 0;
            same &= heard_was == 0 && last_was == 0;
        }
    }
    check("the mute's fade ends, then it rests: no step in the sound where the rest starts", n && same);

    /* 6. a bank LFO onto a BOW's FEEDBACK, which is at 0, wakes the muted voice it takes: it is heard through the BOW */
    c = muted_ring();
    for (i = 1; i < DRONE_STRING_VOICE; i++)
        c.voice[i].on = 0;
    for (n = 0; n < DRONE_BANK_LFOS; n++)
        bank_start(c.bank[n]);
    bank_steady(&c);
    bow_takes(&c.voice[DRONE_STRING_VOICE], 0, 0);
    drone_init(&engine);
    calls_of(&engine, &c, CALLS(1));
    check("the BOW's FEEDBACK at 0, no bank amount on it: the muted voice rests", voice_rests(0));
    cable(c.voice[DRONE_STRING_VOICE].banked_mod[DRONE_BANKED_LOOP + DRONE_LOOP_FEEDBACK], KNOB_FROM_LFO + BANK_UP, 100);
    render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    n = engine.voice[0].moving;
    calls_of(&engine, &c, CALLS(0.5));
    check("a bank LFO opens that FEEDBACK: in that call it runs again, heard by the BOW only", n && engine.voice[0].moving && sent_peak(&engine, 0) > 1000
          && engine.voice[0].out.heard_q16 == 0);
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_FEEDBACK] = 64;     /* the knob open, the same LFO takes all of it away: FEEDBACK is at 0 in each call */
    cable(c.voice[DRONE_STRING_VOICE].banked_mod[DRONE_BANKED_LOOP + DRONE_LOOP_FEEDBACK], KNOB_FROM_LFO + BANK_UP, -100);
    calls_of(&engine, &c, CALLS(1));
    check("a bank LFO holds that FEEDBACK at 0: the muted voice runs on, so the LFO does not start its sound again each time it opens",
          engine.voice[0].moving && sent_peak(&engine, 0) > 1000 && engine.voice[0].out.heard_q16 == 0);

    /* 7. turned off while it rests, then unmuted: nothing; no fade out of a sound that was not there */
    c = muted_ring();
    for (i = 1; i < DRONE_VOICES; i++)
        c.voice[i].on = 0;
    drone_init(&engine);
    calls_of(&engine, &c, CALLS(1));
    c.voice[0].on = 0;
    calls_of(&engine, &c, CALLS(0.1));
    c.voice[0].muted = 0;
    render(&c, SECOND / 2);
    check("turned off while at rest, then unmuted: silence", silent(SECOND / 2) && engine.voice[0].level_q16 == 0 && drone_voices_sounding(&engine) == 0
          && drone_voices_resting(&engine, &c) == 0);

    /* a disruptor that only a resting voice takes does not run */
    c = muted_ring();
    for (i = 1; i < DRONE_VOICES; i++)
        c.voice[i].on = 0;
    c.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
    c.voice[0].dis[DRONE_DIS_NOISE] = 64;
    drone_init(&engine);
    calls_of(&engine, &c, CALLS(1));
    n = engine.noise.seed;
    calls_of(&engine, &c, 4);
    check("a disruptor that only a resting voice takes does not run", voice_rests(0) && engine.noise.seed == n);
}

/* ---- the delay and the reverb at the end of the chain rest (drone_delay, drone_reverb): nothing goes in, and all they hold is 0. Their twin is
 * the same engine kept awake: its counts of the frames written as 0 set back before each call, which changes no sound ---- */
static drone_controls_t ends_start(void)        /* muted_ring's five saws, none on and none muted; the kick, the two, the DJ filter and the compressor at their start */
{
    drone_controls_t c = muted_ring();
    uint8_t dj[DRONE_DJ_NKNOB];
    uint32_t v, k;
    for (v = 0; v < DRONE_VOICES; v++)
        c.voice[v].on = c.voice[v].muted = 0;
    for (k = 0; k < DRONE_KICK_NKNOB; k++)
        c.kick.knob[k] = drone_kick_spec[k].start;
    c.kick.level = 96;
    for (k = 0; k < DRONE_REVERB_NPARAM; k++)
        c.reverb[k] = drone_reverb_spec[k].start;
    for (k = 0; k < DRONE_DELAY_NPARAM; k++)
        c.delay[k] = drone_delay_spec[k].start;
    for (k = 0; k < DRONE_COMP_NPARAM; k++)
        c.comp[k] = drone_comp_spec[k].start;
    for (k = 0; k < DRONE_DJ_NKNOB; k++)
        dj[k] = drone_dj_knob_spec[k].start;
    drone_dj_of_knobs(dj, c.dj_cut, c.dj_res);
    c.tempo = DRONE_TEMPO_START;
    return c;
}
static uint32_t delay_rested, reverb_rested;    /* the calls the engine's delay and reverb rested in */
static int ends_same;                           /* the engine's sound, echoes and reverb were the twin's, to the bit, and the two were at the same places */
static int32_t ends_echo, ends_wet;             /* the most of the twin's echoes, and of its reverb, in the last ends_calls */
static void ends_calls(const drone_controls_t *c, uint32_t calls, uint32_t frames)
{
    uint32_t n, i;
    ends_echo = ends_wet = 0;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, frames);
        twin.delay.quiet = twin.reverb.quiet = 0;
        render_bent(&twin, c, twin_out, frames);
        ends_same &= !memcmp(out, twin_out, 2u * frames * sizeof *out) && !memcmp(engine.echo, twin.echo, frames * sizeof *engine.echo)
                     && !memcmp(engine.wet, twin.wet, 2u * frames * sizeof *engine.wet) && !twin.delay.resting && !twin.reverb.resting
                     && engine.delay.at == twin.delay.at && engine.delay.length == twin.delay.length && engine.delay.dark == twin.delay.dark
                     && engine.delay.level.now == twin.delay.level.now && engine.delay.level.step == twin.delay.level.step
                     && !memcmp(engine.reverb.at, twin.reverb.at, sizeof engine.reverb.at) && !memcmp(engine.reverb.dark, twin.reverb.dark, sizeof engine.reverb.dark)
                     && engine.reverb.back.now == twin.reverb.back.now;
        delay_rested += engine.delay.resting;
        reverb_rested += engine.reverb.resting;
        for (i = 0; i < frames; i++) {
            ends_echo = abs(twin.echo[i]) > ends_echo ? abs(twin.echo[i]) : ends_echo;
            ends_wet = abs(twin.wet[2u * i]) > ends_wet ? abs(twin.wet[2u * i]) : ends_wet;
            ends_wet = abs(twin.wet[2u * i + 1u]) > ends_wet ? abs(twin.wet[2u * i + 1u]) : ends_wet;
        }
    }
}
static void ends_twins(void)
{
    drone_init(&engine);
    drone_init(&twin);
    delay_rested = reverb_rested = 0;
    ends_same = 1;
}
/* full calls until the reverb (or the delay) rests, `most` at most: the calls it took, and in `tail` the last of them in which the twin's reverb
 * (or echoes) were not all 0 (0: none) */
static uint32_t ends_calls_to_rest(const drone_controls_t *c, int reverb, uint32_t most, uint32_t *tail)
{
    uint32_t call;
    *tail = 0;
    for (call = 1; call <= most; call++) {
        ends_calls(c, 1, DRONE_BLOCK_FRAMES);
        if (reverb ? ends_wet : ends_echo)
            *tail = call;
        if (reverb ? engine.reverb.resting : engine.delay.resting)
            return call;
    }
    return most + 1u;
}
/* the time from a full sample to a thousandth, t = 0.3 s * 100^(DECAY / 127) (drone_reverb_spec); a tail's last thousandth, rounded toward 0 at
 * each step, goes in less than half of that again (measured: 1.4 t at most, at TONE 127), and a rest waits for the longest line written as 0 */
static uint32_t reverb_ends_within(uint32_t decay)
{
    return CALLS(1.5 * 0.3 * pow(100.0, decay / 127.0) + 0.5);
}
/* the echoes go round once a TIME (drone_delay_length); each time round at most REPEATS' part of them comes back (its 130 of 128 at the top: so
 * many laps from a full sample to 1 at that gain, and a few more for the last small values, which round toward 0 slowly), then the line's second
 * written as 0 */
static uint32_t delay_ends_within(uint32_t repeats, uint32_t time)
{
    double gain = (repeats + (repeats >> 5)) / 128.0, laps = gain > 0.0 ? log(32767.0) / -log(gain) + 8.0 : 1.0;
    return CALLS(laps * drone_delay_length(time) / SECOND + 1.1);
}
/* one call of a long script: the five voices on and off, their sends through 0, the kick hit, every knob of the two moved, calls of odd sizes;
 * a scene each 2048 calls (12 s), half of them silent, long enough for the two to rest. Its hash was taken at 123689c, before the two rested, and taken again on 2026-12-03 for the kick's two changes of sound: its
 * two low cuts out, then its fourth part out and one value held at a hit (from a plain engine of one frame at a time, local/kick_one/ref, not in git) */
static uint32_t ends_script(drone_controls_t *c, uint32_t *seed, uint32_t call)
{
    uint32_t r, v, scene = call / 2048u, quiet = scene % 4u == 0u || scene % 4u == 3u;
    *seed = *seed * 1664525u + 1013904223u;
    r = *seed >> 8;
    if (call % 2048u == 0u) {
        for (v = 0; v < DRONE_VOICES; v++) {
            c->voice[v].on = scene % 4u == 1u && (r >> v & 1u);
            c->voice[v].send = (uint8_t)(r >> (v + 5u) & 1u ? (r >> (2u * v)) & 127u : 0u);
            c->voice[v].send_reverb = (uint8_t)(r >> (v + 10u) & 1u ? (r >> (3u * v)) & 127u : 0u);
        }
        c->kick.send = c->kick.send_reverb = scene % 4u == 2u ? (uint8_t)(r & 127u) : 0u;
        if (quiet) {                            /* a silence: a tail that ends */
            c->delay[DRONE_DELAY_REPEATS] = (uint8_t)(r % 64u);
            c->reverb[DRONE_REVERB_DECAY] = (uint8_t)(r % 80u);
        }
    }
    switch (r % 64u) {
    case 0: c->delay[DRONE_DELAY_TIME] = (uint8_t)(r >> 6); break;
    case 1: c->delay[DRONE_DELAY_REPEATS] = (uint8_t)(quiet ? (r >> 6) % 64u : (r >> 6) & 127u); break;
    case 2: c->delay[DRONE_DELAY_TONE] = (uint8_t)((r >> 6) & 127u); break;
    case 3: c->delay[DRONE_DELAY_LEVEL] = (uint8_t)((r >> 6) & 127u); break;
    case 4: c->reverb[DRONE_REVERB_DECAY] = (uint8_t)(quiet ? (r >> 6) % 80u : (r >> 6) & 127u); break;
    case 5: c->reverb[DRONE_REVERB_TONE] = (uint8_t)((r >> 6) & 127u); break;
    case 6: c->reverb[DRONE_REVERB_RETURN] = (uint8_t)((r >> 6) & 127u); break;
    case 7: v = (r >> 6) % DRONE_VOICES; c->voice[v].send = (uint8_t)(r >> 9 & 1u ? (r >> 10) & 127u : 0u); break;
    case 8: v = (r >> 6) % DRONE_VOICES; c->voice[v].send_reverb = (uint8_t)(r >> 9 & 1u ? (r >> 10) & 127u : 0u); break;
    case 9: case 10: c->kick.hits = (uint8_t)(c->kick.hits + (scene % 4u == 2u)); break;
    case 11: c->kick.send = c->kick.send_reverb = (uint8_t)(r >> 6 & 1u ? (r >> 7) & 127u : 0u); break;
    default: break;
    }
    return r % 8u == 0u ? 1u + (r >> 3) % DRONE_BLOCK_FRAMES : DRONE_BLOCK_FRAMES;
}
#define ENDS_SCRIPT_CALLS 24000u
#if KICK_TEXTURE_EVERY == 8u            /* the script has kick hits: its sound follows the rate of the kick's texture (app/kick.h) */
#define ENDS_SCRIPT_HASH 0xAA6D92CCu
#else                                   /* one frame in 4 */
#define ENDS_SCRIPT_HASH 0x24339ABCu
#endif
static void ends_rest_tests(void)
{
    static const uint8_t decays[] = { 0, 64, 100, 127 }, repeats[] = { 16, 64, 124 };
    drone_controls_t c;
    uint32_t i, n, b, calls, tail, seed, hash, frames;

    /* 1. from drone_init, nothing sent: both rest from the first call */
    c = ends_start();
    c.voice[0].on = c.voice[1].on = 1;          /* voices heard, their sends at 0 */
    c.delay[DRONE_DELAY_LEVEL] = 127;
    ends_twins();
    ends_calls(&c, CALLS(1), DRONE_BLOCK_FRAMES);
    check("from rest, nothing sent: the delay and the reverb rest from the first call, the sound the twin's", delay_rested == CALLS(1)
          && reverb_rested == CALLS(1) && drone_ends_resting(&engine) == 3u && ends_same && peak_in(out, 0, DRONE_BLOCK_FRAMES) > 0);

    /* 2. the reverb's tail, after its send is closed: as the twin's to its end, then it rests */
    for (n = 0; n < sizeof decays + 1u; n++) {
        c = ends_start();
        c.voice[0].on = 1;
        c.voice[0].send_reverb = 127;
        c.reverb[DRONE_REVERB_DECAY] = decays[n < sizeof decays ? n : sizeof decays - 1u];
        c.reverb[DRONE_REVERB_TONE] = n < sizeof decays ? 64 : 127;     /* last: the longest tail, DECAY and TONE at their top */
        ends_twins();
        ends_calls(&c, CALLS(1), DRONE_BLOCK_FRAMES);
        i = reverb_rested;
        c.voice[0].send_reverb = 0;
        calls = ends_calls_to_rest(&c, 1, reverb_ends_within(c.reverb[DRONE_REVERB_DECAY]), &tail);
        printf("the reverb at DECAY %u, TONE %u: its tail %.2f s after the send closed, at rest after %.2f s\n", c.reverb[DRONE_REVERB_DECAY],
               c.reverb[DRONE_REVERB_TONE], tail / CALLS_A_SECOND, calls / CALLS_A_SECOND);
        ends_calls(&c, CALLS(0.5), DRONE_BLOCK_FRAMES);
        check("the reverb's tail plays to its end as the twin's, then it rests within 1.5 times its DECAY's time, and stays at rest", ends_same && !i && tail > 0
              && calls <= reverb_ends_within(c.reverb[DRONE_REVERB_DECAY]) && calls > tail && engine.reverb.resting && engine.delay.resting);
    }

    /* 3. the delay's echoes, after its send is closed, REPEATS low to high, TIME moved while they go round and while it rests */
    for (n = 0; n < sizeof repeats; n++) {
        c = ends_start();
        c.voice[0].on = 1;
        c.voice[0].send = 127;
        c.delay[DRONE_DELAY_LEVEL] = 127;
        c.delay[DRONE_DELAY_REPEATS] = repeats[n];
        c.delay[DRONE_DELAY_TONE] = 127;
        ends_twins();
        ends_calls(&c, CALLS(1), DRONE_BLOCK_FRAMES);
        i = delay_rested;
        c.voice[0].send = 0;
        ends_calls(&c, CALLS(0.5), DRONE_BLOCK_FRAMES);
        c.delay[DRONE_DELAY_TIME] = 200;        /* the echoes bend while their place moves */
        calls = ends_calls_to_rest(&c, 0, delay_ends_within(repeats[n], 200), &tail) + CALLS(0.5);
        printf("the delay at REPEATS %u: its echoes %.2f s after the send closed, at rest after %.2f s\n", repeats[n],
               (tail + CALLS(0.5)) / CALLS_A_SECOND, calls / CALLS_A_SECOND);
        c.delay[DRONE_DELAY_TIME] = 20;         /* at rest: the place moves on, in calls of odd sizes, as in the twin */
        ends_calls(&c, 3, 77);
        ends_calls(&c, 5, 1);
        ends_calls(&c, 2, 255);
        ends_calls(&c, CALLS(1.5), DRONE_BLOCK_FRAMES);   /* its place goes a frame every two: 0.6 s to 7 ms takes 1.2 s */
        check("the delay's echoes go round as the twin's to their end, then it rests within their laps, and its place moves on at rest", ends_same && !i
              && tail > 0 && calls <= delay_ends_within(repeats[n], 200) + CALLS(0.5) && engine.delay.resting
              && engine.delay.length == drone_delay_length(20));
    }
    c = ends_start();                           /* REPEATS at its top: more comes back than went in, and it goes on */
    c.voice[0].on = 1;
    c.voice[0].send = 127;
    c.delay[DRONE_DELAY_LEVEL] = 127;
    c.delay[DRONE_DELAY_REPEATS] = 127;
    ends_twins();
    ends_calls(&c, CALLS(1), DRONE_BLOCK_FRAMES);
    c.voice[0].send = 0;
    ends_calls(&c, CALLS(20), DRONE_BLOCK_FRAMES);
    check("REPEATS at its top: the echoes go on, as the twin's, and the delay does not rest", ends_same && !delay_rested && ends_echo > 10000);
    c.delay[DRONE_DELAY_REPEATS] = 64;
    calls = ends_calls_to_rest(&c, 0, delay_ends_within(64, c.delay[DRONE_DELAY_TIME]), &tail);
    check("REPEATS down: they end, then it rests", ends_same && engine.delay.resting && calls <= delay_ends_within(64, c.delay[DRONE_DELAY_TIME]));

    /* 4. a sound again after a rest, with every knob of the two moved while they rested: the twin's from its first sample */
    for (n = 0; n < 2u; n++) {
        c = ends_start();
        c.delay[DRONE_DELAY_LEVEL] = 127;
        c.voice[0].on = 1;
        c.voice[0].send = c.voice[0].send_reverb = 127;
        ends_twins();
        ends_calls(&c, CALLS(1), DRONE_BLOCK_FRAMES);
        c.voice[0].send = c.voice[0].send_reverb = 0;
        ends_calls(&c, CALLS(15), DRONE_BLOCK_FRAMES);
        i = engine.delay.resting && engine.reverb.resting;
        c.delay[DRONE_DELAY_TIME] = 250;
        c.delay[DRONE_DELAY_REPEATS] = 100;
        c.delay[DRONE_DELAY_TONE] = 10;
        c.delay[DRONE_DELAY_LEVEL] = 40;
        c.reverb[DRONE_REVERB_DECAY] = 120;
        c.reverb[DRONE_REVERB_TONE] = 5;
        c.reverb[DRONE_REVERB_RETURN] = 70;
        ends_calls(&c, 7, 77);                  /* TIME's place still on its way at the wake: the first time; the second, long arrived */
        ends_calls(&c, n ? CALLS(4) : 3u, DRONE_BLOCK_FRAMES);
        i &= engine.delay.resting && engine.reverb.resting && (n ? engine.delay.length == drone_delay_length(250) : engine.delay.length != drone_delay_length(250));
        c.voice[0].send = c.voice[0].send_reverb = 127;
        ends_calls(&c, 1, 99);
        i &= !engine.delay.resting && !engine.reverb.resting;
        ends_calls(&c, CALLS(3), DRONE_BLOCK_FRAMES);
        check(n ? "a sound after a rest, the knobs moved while they rested: the delay and the reverb the twin's from the first sample"
                : "a sound after a rest, TIME's place still moving: the delay and the reverb the twin's from the first sample", i && ends_same && ends_echo > 1000 && ends_wet > 1000);
    }

    /* 5. the delay's echoes go into the reverb: they wake it */
    c = ends_start();
    c.voice[0].on = 1;
    c.voice[0].send = 127;
    c.delay[DRONE_DELAY_REPEATS] = 0;
    ends_twins();
    ends_calls(&c, CALLS(1), DRONE_BLOCK_FRAMES);
    check("echoes at no LEVEL: nothing of the delay into the reverb, which rests", ends_same && reverb_rested == CALLS(1) && !delay_rested);
    c.delay[DRONE_DELAY_LEVEL] = 127;
    ends_calls(&c, 1, DRONE_BLOCK_FRAMES);
    ends_calls(&c, CALLS(1), DRONE_BLOCK_FRAMES);
    check("echoes at a LEVEL: they wake the reverb, which plays them as the twin's", ends_same && !engine.reverb.resting && ends_wet > 1000);

    /* 6. the kick's sends wake them as a voice's */
    c = ends_start();
    c.kick.send = c.kick.send_reverb = 127;
    c.delay[DRONE_DELAY_LEVEL] = 127;
    ends_twins();
    ends_calls(&c, CALLS(1), DRONE_BLOCK_FRAMES);
    i = engine.delay.resting && engine.reverb.resting;
    c.kick.hits++;
    ends_calls(&c, 1, DRONE_BLOCK_FRAMES);
    i &= !engine.delay.resting && !engine.reverb.resting;
    ends_calls(&c, CALLS(2), DRONE_BLOCK_FRAMES);
    check("a kick's hit with its sends up wakes the delay and the reverb, from their rest; the sound is the twin's", i && ends_same && ends_echo > 1000 && ends_wet > 1000);

    /* 7. a long script: every sample the twin's; both rest in it; and its sound is the one before the rests, pinned */
    c = ends_start();
    ends_twins();
    for (n = 0, seed = 1u, hash = 2166136261u; n < ENDS_SCRIPT_CALLS; n++) {
        frames = ends_script(&c, &seed, n);
        ends_calls(&c, 1, frames);
        for (i = 0; i < 2u * frames; i++)
            for (b = 0; b < 32u; b += 8u)
                hash = (hash ^ ((uint32_t)out[i] >> b & 255u)) * 16777619u;
    }
    printf("the script: the delay rested in %u calls, the reverb in %u, of %u; its hash 0x%08X\n", delay_rested, reverb_rested, ENDS_SCRIPT_CALLS, hash);
    check("a long script: every sample the twin's, and the delay and the reverb rested in it", ends_same && delay_rested > 1000u && reverb_rested > 1000u);
    check("the script's sound is the one before the rests (123689c, with the kick as it is now and its texture at this rate), to the bit", hash == ENDS_SCRIPT_HASH);
}


/* ---- the DUCK: each hit of the kick pulls the voices down for a moment, each by its own amount (drone_duck_run). The kick is muted in most of these
 * (a muted kick still ducks), so the mix holds only the voices. Each is measured against a twin: the same engine with every voice's duck at 0,
 * which plays the same sound, so the energy of a call of the mix or of a send is the gain squared ---- */
#define DUCK_BOTTOM_ATTACK 12u                  /* 10 ms */
#define DUCK_HOLD 25u                           /* 100 ms */
#define DUCK_RELEASE 64u                        /* 0.2 s */
static drone_controls_t duck_start(uint32_t only, uint32_t amount)       /* voice `only` on (DRONE_VOICES: all five), each with `amount`; kick muted */
{
    drone_controls_t c = ends_start();
    uint32_t v;
    for (v = 0; v < DRONE_VOICES; v++) {
        c.voice[v].on = only == DRONE_VOICES || only == v;
        c.voice[v].duck = (uint8_t)amount;
        c.voice[v].param[DRONE_LEVEL] = 100;
        c.voice[v].send = c.voice[v].send_reverb = 100;
        c.voice[v].post = 0;
    }
    c.kick.muted = 1;
    c.duck[DRONE_DUCK_ATTACK] = DUCK_BOTTOM_ATTACK;
    c.duck[DRONE_DUCK_HOLD] = DUCK_HOLD;
    c.duck[DRONE_DUCK_RELEASE] = DUCK_RELEASE;
    c.duck[DRONE_DUCK_DEPTH] = 127;
    return c;
}
static drone_controls_t duck_off(drone_controls_t c)    /* the twin's controls: no voice takes a duck */
{
    uint32_t v;
    for (v = 0; v < DRONE_VOICES; v++)
        c.voice[v].duck = 0;
    return c;
}
static double duck_db_mix, duck_db_send, duck_db_reverb;       /* the last call's mix and sends against the twin's, in dB */
static int duck_same_sent;                      /* every voice's `sent` was the twin's */
static double duck_db_of(double was, double now)
{
    return now > 0.0 ? 10.0 * log10(was / now) : was > 0.0 ? -99.0 : 0.0;
}
static void duck_step(const drone_controls_t *c)       /* one call of the engine with `c` and of the twin with the same but no duck */
{
    drone_controls_t off = duck_off(*c);
    double mix[2] = { 0, 0 }, send[2] = { 0, 0 }, reverb[2] = { 0, 0 };
    uint32_t i, v;
    render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
    render_bent(&twin, &off, twin_out, DRONE_BLOCK_FRAMES);
    for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
        mix[0] += (double)engine.side[0].mix[2u * i] * engine.side[0].mix[2u * i];
        mix[1] += (double)twin.side[0].mix[2u * i] * twin.side[0].mix[2u * i];
        send[0] += (double)engine.side[0].send[i] * engine.side[0].send[i];
        send[1] += (double)twin.side[0].send[i] * twin.side[0].send[i];
        reverb[0] += (double)engine.side[0].send_reverb[i] * engine.side[0].send_reverb[i];
        reverb[1] += (double)twin.side[0].send_reverb[i] * twin.side[0].send_reverb[i];
    }
    for (v = 0; v < DRONE_VOICES; v++)
        duck_same_sent &= !memcmp(engine.voice[v].sent, twin.voice[v].sent, sizeof engine.voice[v].sent);
    duck_db_mix = duck_db_of(mix[0], mix[1]);
    duck_db_send = duck_db_of(send[0], send[1]);
    duck_db_reverb = duck_db_of(reverb[0], reverb[1]);
}
static void duck_twins(const drone_controls_t *c, uint32_t calls)      /* both from drone_init, `calls` calls of settling */
{
    uint32_t n;
    drone_init(&engine);
    drone_init(&twin);
    duck_same_sent = 1;
    for (n = 0; n < calls; n++)
        duck_step(c);
}
static uint32_t duck_calls(uint32_t frames)    { return (frames + DRONE_BLOCK_FRAMES - 1u) / DRONE_BLOCK_FRAMES; }
static uint32_t duck_frames(uint32_t ms)       { return ms * SECOND / 1000u; }
static int duck_all_same(const drone_controls_t *c, const drone_controls_t *other, uint32_t calls, uint32_t hit_every)
{
    uint32_t n;
    int same = 1;
    drone_controls_t a = *c, b = *other;
    drone_init(&engine);
    drone_init(&twin);
    for (n = 0; n < calls; n++) {
        if (n % hit_every == hit_every - 1u)
            a.kick.hits++, b.kick.hits++;
        render_bent(&engine, &a, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &b, twin_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(out, twin_out, sizeof out) && !memcmp(engine.side[0].mix, twin.side[0].mix, sizeof engine.side[0].mix) && !memcmp(engine.side[0].send, twin.side[0].send, sizeof engine.side[0].send)
                && !memcmp(engine.side[0].send_reverb, twin.side[0].send_reverb, sizeof engine.side[0].send_reverb) && engine.duck.e == 0;
    }
    return same;
}
static void duck_tests(void)
{
    drone_controls_t c, off;
    uint32_t n, v, attack = duck_frames(drone_duck_attack_ms(DUCK_BOTTOM_ATTACK)), hold = duck_frames(drone_duck_hold_ms(DUCK_HOLD));
    uint32_t release = duck_frames(drone_release_ms[DUCK_RELEASE]), total = duck_calls(attack + hold + release);
    double bottom31, bottom61, db[400];

    /* a. a duck of 0 on every voice, or a DEPTH of 0, or a duck before any hit: the twin's sound to the sample, with hits by hand and by the sequencer */
    c = duck_start(DRONE_VOICES, 0);
    for (n = 0; n < DRONE_BANK_LFOS; n++)
        for (v = 0; v < DRONE_BANK_NPARAM; v++)
            c.bank[n][v] = drone_bank_spec[v].start;
    c.bank[2][DRONE_BANK_SHAPE] = DRONE_BANK_TRIANGLE;
    c.bank[2][DRONE_BANK_RANGE] = 0;
    c.bank[2][DRONE_BANK_RATE] = 100;
    seq_start(&c.kick, 4);
    cable(c.kick.seq_mod[KICKSEQ_HITS], KNOB_FROM_LFO + 2, 50);    /* LFO 3 moves the number of hits */
    c.kick.muted = 0;                           /* the kick sounds, and its hits are the engine's too */
    off = c;
    off.duck[DRONE_DUCK_DEPTH] = 0;
    check("a duck of 0 on all the voices, hits by hand and by the sequencer: every sample the twin's over 2400 calls", duck_all_same(&c, &off, 2400, 97));
    c = duck_start(DRONE_VOICES, 61);
    c.kick.muted = 0;
    off = c;
    off.duck[DRONE_DUCK_DEPTH] = 0;
    c.duck[DRONE_DUCK_DEPTH] = 0;
    check("DEPTH 0 with every voice's duck up: the sound with no duck at all, over 2400 calls", duck_all_same(&c, &off, 2400, 97));
    c = duck_start(DRONE_VOICES, 61);
    off = duck_off(c);
    check("a duck up with no hit: the envelope stays at 0, the sound the twin's", duck_all_same(&c, &off, 400, 100000));

    /* b. the bottom: duck 31 is 12 dB down, 61 is 24 dB down, on the mix, in the two sends, with the level a linear or a fader's */
    for (n = 0; n < 2u; n++) {
        c = duck_start(0, 31);
        c.voice[0].level_log = (uint8_t)n;
        duck_twins(&c, 100);
        c.kick.hits++;
        for (v = 0; v < duck_calls(attack) + 2u; v++)
            duck_step(&c);
        bottom31 = duck_db_mix;
        check("duck 31 at the bottom: 12 dB down on the mix (within 0.5 dB)", fabs(bottom31 + 12.0) < 0.5);
        c = duck_start(0, 61);
        c.voice[0].level_log = (uint8_t)n;
        duck_twins(&c, 100);
        c.kick.hits++;
        for (v = 0; v < duck_calls(attack) + 2u; v++)
            duck_step(&c);
        bottom61 = duck_db_mix;
        check("duck 61 at the bottom: 24 dB down on the mix (within 0.5 dB)", fabs(bottom61 + 24.0) < 0.5);
    }

    /* c. timing: at the bottom after the ATTACK (a call of slack), still there at the end of the HOLD, half way back in dB half way through the
     * RELEASE, the twin's sound after all three (a call of slack) */
    c = duck_start(0, 61);
    duck_twins(&c, 100);
    c.kick.hits++;
    for (n = 0; n < total + 8u; n++) {
        duck_step(&c);
        db[n] = duck_db_mix;
    }
    check("after the ATTACK (and a call): at the bottom", fabs(db[duck_calls(attack) + 1u] + 24.0) < 0.5);
    check("the hit's own call is on its way down, not at the bottom", db[0] < -1.0 && db[0] > -23.0);
    check("at the end of the HOLD: still at the bottom", fabs(db[(attack + hold) / DRONE_BLOCK_FRAMES - 1u] + 24.0) < 0.5);
    check("half way through the RELEASE: half way back, in dB", fabs(db[(attack + hold + release / 2u) / DRONE_BLOCK_FRAMES] + 12.0) < 1.5);
    check("after the ATTACK, the HOLD and the RELEASE (a call of slack): back, the sound the twin's", fabs(db[total + 1u]) < 0.001 && engine.duck.e == 0);
    check("a call before the end of the RELEASE it is still a little down", db[total - 2u] < -0.05 || total < 3u);

    /* d. a muted kick still ducks the voices (it plays nothing); the kick's own state is the same with and without the ducks */
    c = duck_start(0, 61);
    duck_twins(&c, 100);
    c.kick.hits++;
    duck_step(&c);
    duck_step(&c);
    duck_step(&c);
    check("a muted kick still ducks the voices, and plays nothing", duck_db_mix < -10.0 && engine.kick.resting == 2 && engine.kick.out.heard_q16 == 0);
    c = duck_start(DRONE_VOICES, 61);
    c.kick.muted = 0;
    duck_twins(&c, 100);
    for (n = 0, v = 1, bottom31 = 0.0; n < 600u; n++) {
        if (n % 150u == 0u)
            c.kick.hits++;
        duck_step(&c);
        bottom31 = duck_db_mix < bottom31 ? duck_db_mix : bottom31;
        v &= !memcmp(&engine.kick, &twin.kick, sizeof engine.kick) && !memcmp(kick_wave(&engine), kick_wave(&twin), sizeof engine.side[0].source_wave);
    }
    check("the kick is never ducked: its whole state and its sound are the same with and without the ducks set", v && bottom31 < -10.0);

    /* e. the sends: PRE (from before the level) the same dB as the mix; POST the same dB too, not twice */
    for (n = 0; n < 2u; n++) {
        c = duck_start(0, 61);
        c.voice[0].post = (uint8_t)n;
        duck_twins(&c, 100);
        c.kick.hits++;
        for (v = 0; v < duck_calls(attack) + 2u; v++)
            duck_step(&c);
        check(n ? "a POST send: 24 dB down like the mix, not twice" : "a PRE send: 24 dB down like the mix",
              fabs(duck_db_send + 24.0) < 0.5 && fabs(duck_db_reverb + 24.0) < 0.5 && fabs(duck_db_mix + 24.0) < 0.5);
    }

    /* f. a hit in the middle of the RELEASE starts from where the duck is: no jump up, and no steeper than the attack */
    c = duck_start(0, 61);
    duck_twins(&c, 100);
    c.kick.hits++;
    for (n = 0; n < duck_calls(attack + hold + release / 2u); n++)
        duck_step(&c);
    {
        double was = duck_db_mix, worst = 0.0, slope = 24.0 * DRONE_BLOCK_FRAMES / attack;     /* dB a call, at the attack's rate */
        c.kick.hits++;
        for (n = 0; n < 12u; n++) {
            duck_step(&c);
            worst = fabs(duck_db_mix - was) > worst ? fabs(duck_db_mix - was) : worst;
            was = duck_db_mix;
        }
        check("a hit in the release: the level never changes by more than the attack's slope from a call to the next", worst <= slope + 0.7);
        check("and it ends at the bottom", fabs(duck_db_mix + 24.0) < 0.5);
    }

    /* g. DEPTH 64: half the dB; DEPTH 0 is the twin's (a) */
    c = duck_start(0, 61);
    c.duck[DRONE_DUCK_DEPTH] = 64;
    duck_twins(&c, 100);
    c.kick.hits++;
    for (v = 0; v < duck_calls(attack) + 2u; v++)
        duck_step(&c);
    check("DEPTH 64: half the dB of DEPTH 127 (within 0.5 dB)", fabs(duck_db_mix + 12.0) < 0.5);

    /* h. what a BOW that takes a voice hears is the same with and without the ducks, on all five voices, through a hit and its release */
    c = duck_start(DRONE_VOICES, 0);
    for (v = 0; v < DRONE_VOICES; v++)
        c.voice[v].duck = (uint8_t)(20 + 25 * v);
    duck_twins(&c, 60);
    c.kick.hits++;
    for (n = 0; n < total + 10u; n++)
        duck_step(&c);
    check("each voice's `sent` is the same with and without a duck", duck_same_sent && duck_db_mix < 0.01);

    /* a duck never wakes a voice that rests, the kick, the delay or the reverb: muted voices and a muted kick, nothing sent, hits and a duck on */
    c = duck_start(DRONE_VOICES, 61);
    for (v = 0; v < DRONE_VOICES; v++)
        c.voice[v].on = 0, c.voice[v].send = c.voice[v].send_reverb = 0;
    c.kick.send = c.kick.send_reverb = 0;
    drone_init(&engine);
    for (n = 0; n < 400u; n++) {
        if (n % 40u == 0u)
            c.kick.hits++;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    }
    check("a duck wakes nothing: no voice, the kick, the delay or the reverb runs for it", !engine.voice[0].moving && drone_kick_resting(&engine)
          && drone_ends_resting(&engine) == 3u);
}

/* ---- PLAY/STOP: STOP fades the sound out over DRONE_STOP_FRAMES, then every call is all 0 and runs nothing; PLAY is a new start, the same as drone_init's ---- */
static drone_t stop_new;                        /* a new engine: memset to 0, then drone_init, as at power-on */
static int32_t stop_new_out[2u * DRONE_BLOCK_FRAMES], stop_out[2u * DRONE_BLOCK_FRAMES];
static int32_t stop_loud, stop_kick_hits;       /* the new engine's peak, and its kick's hits, in the last stop_same */
/* ---- the kick's sequencer (kickseq.h) in the engine: it hits the kick on the bank's clock. These hold for the stand-in's law and the real one: the values are
 * the ones kickseq.h promises exact cells and frames for (BREAK, ROLL, VARY, JITTER, SWING, SPREAD 0, PROB 127) ---- */
#define SEQ_ONSETS 40u
static uint32_t seq_onset[SEQ_ONSETS], seq_onsets;     /* the frames, from the first call, where the kick's sound starts after a silence */
/* `calls` calls from a new engine; the kick's onsets: a sample that is not 0 after 0.1 s or more that are (its sound with TEXTURE at 0 lasts about 0.25 s,
 * with short silences in its tail) */
#define SEQ_QUIET (SECOND / 10u)
static void seq_calls(const drone_controls_t *c, uint32_t calls)
{
    uint32_t n, i, frame = 0, quiet = SEQ_QUIET;
    drone_init(&engine);
    seq_onsets = 0;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++, frame++) {
            if (kick_wave(&engine)[i] && quiet >= SEQ_QUIET && seq_onsets < SEQ_ONSETS)
                seq_onset[seq_onsets++] = frame;
            quiet = kick_wave(&engine)[i] ? 0 : quiet + 1u;
        }
    }
}
/* ---- a voice's GAIN over 0 dB (DRONE_FADER_UNITY .. DRONE_FADER_TOP, `level_log`), and its HP at 0 and near it ---- */
static drone_controls_t gained(uint32_t volume, uint32_t gain)     /* plain()'s saw, its own volume in the chain, then a GAIN */
{
    drone_controls_t c = plain();
    c.voice[0].on = 1;
    c.voice[0].level_log = 1;
    c.voice[0].block[AMP].param[0] = (uint8_t)volume;
    c.voice[0].param[DRONE_LEVEL] = (uint8_t)gain;
    c.voice[0].send = c.voice[0].send_reverb = 127;
    return c;
}
static int32_t gain_top;                        /* the most of the mix in the last gain_run */
static double gain_mix, gain_send, gain_reverb; /* the root mean squares of the mix and of the two sends in it */
static void gain_run(const drone_controls_t *c, uint32_t calls)
{
    uint32_t n, i;
    gain_top = 0;
    gain_mix = gain_send = gain_reverb = 0;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            gain_top = abs(engine.side[0].mix[2u * i]) > gain_top ? abs(engine.side[0].mix[2u * i]) : gain_top;
            gain_mix += (double)engine.side[0].mix[2u * i] * engine.side[0].mix[2u * i];
            gain_send += (double)engine.side[0].send[i] * engine.side[0].send[i];
            gain_reverb += (double)engine.side[0].send_reverb[i] * engine.side[0].send_reverb[i];
        }
    }
    gain_mix = sqrt(gain_mix / (calls * DRONE_BLOCK_FRAMES));
    gain_send = sqrt(gain_send / (calls * DRONE_BLOCK_FRAMES));
    gain_reverb = sqrt(gain_reverb / (calls * DRONE_BLOCK_FRAMES));
}
static void gain_from_rest(const drone_controls_t *c)   /* its fade over, then a second */
{
    drone_init(&engine);
    gain_run(c, 10);
    gain_run(c, 172);
}
static drone_controls_t deep(void)              /* a soft wave of 41 Hz at about a full sample: its own corners are small, so that a jump shows */
{
    drone_controls_t c = gained(127, 127);
    c.voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_TRIANGLE, 28, 64, 0);
    c.voice[0].block[FILTER].param[DRONE_VCF_CUTOFF] = 70;
    c.voice[0].send = c.voice[0].send_reverb = 0;
    return c;
}
/* the sharpest corner (second difference) of the mix over a call, from the samples before it */
static int32_t corner_before, corner_before2;
static int32_t corner_call(const drone_controls_t *c)
{
    int32_t corner = 0;
    uint32_t i;
    render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
    for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
        int32_t now = engine.side[0].mix[2u * i], bend = abs(now - 2 * corner_before + corner_before2);
        corner = bend > corner ? bend : corner;
        corner_before2 = corner_before;
        corner_before = now;
    }
    return corner;
}
static void gain_tests(void)
{
    drone_controls_t c, off;
    uint32_t n, k, hash;
    double unity, send, reverb;
    int32_t corner, still;

    c = gained(1, 127);                         /* a quiet voice (42 dB under a full sample): the bend at its boost is under 0.1 dB */
    gain_from_rest(&c);
    unity = gain_mix;
    send = gain_send;
    reverb = gain_reverb;
    for (n = 0; n < 4u; n++) {
        static const uint8_t place[4] = { 157, 158, DRONE_FADER_TOP, 255 };
        static const double db[4] = { 11.81, 12.20, 24.0, 24.0 };
        c.voice[0].param[DRONE_LEVEL] = place[n];
        c.voice[0].post = 0;
        gain_from_rest(&c);
        printf("GAIN %u: %.2f dB over 0 dB, the voice at %d of 32767\n", place[n], 20.0 * log10(gain_mix / unity), (int)gain_top);
        check("a GAIN over 0 dB: 0.39 dB a place, 24 dB at its top and no more", fabs(20.0 * log10(gain_mix / unity) - db[n]) < 0.3);
        check("PRE: its two sends take nothing of the GAIN", gain_send == send && gain_reverb == reverb);
        c.voice[0].post = 1;
        gain_from_rest(&c);
        check("POST: they follow it", fabs(20.0 * log10(gain_send / send) - db[n]) < 0.35 && fabs(20.0 * log10(gain_reverb / reverb) - db[n]) < 0.35);
    }

    /* every GAIN up to 0 dB, with an LFO on it, sounds as it did before there was more: the hash is 1fbba4f's */
    c = gained(127, 0);
    c.voice[0].out_amount[DRONE_OUT_LEVEL][0] = 40;
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 110;
    drone_init(&engine);
    for (n = 0, hash = 2166136261u; n <= 127u; n++) {
        c.voice[0].param[DRONE_LEVEL] = (uint8_t)n;
        c.voice[0].post = n & 1u;
        hash = heard(&c, 4, DRONE_BLOCK_FRAMES, hash);
    }
    check_pinned("GAIN 0 to 127, with an LFO on it", hash, 0x79DE3F1Du);

    c = gained(127, 127);                       /* a voice at a full sample: never above it in the mix, at any GAIN and on the way there */
    c.voice[0].block[OSC].kind = DRONE_SQUARE;
    drone_init(&engine);
    for (n = 127, k = 0; n <= DRONE_FADER_TOP; n++) {
        c.voice[0].param[DRONE_LEVEL] = (uint8_t)n;
        gain_run(&c, 4);
        k = (uint32_t)gain_top > k ? (uint32_t)gain_top : k;
    }
    printf("GAIN: a full-level voice, GAIN 127 to %u: the mix at %u at most\n", DRONE_FADER_TOP, k);
    check("a full-level voice stays within a full sample at any GAIN", k <= 32767u && k > 30000u);

    c = deep();                                 /* through 0 dB and back, a click of the knob a few calls: no corner that the sound does not have at a GAIN that stays */
    for (n = 0, still = 0; n < 2u; n++) {
        c.voice[0].param[DRONE_LEVEL] = n ? 151 : 127;
        drone_init(&engine);
        for (k = 0; k < 172u; k++) {
            corner = corner_call(&c);
            still = k > 20u && corner > still ? corner : still;
        }
    }
    drone_init(&engine);
    for (n = 0, corner = 0; n < 400u; n++) {
        static const uint8_t place[8] = { 119, 123, 127, 131, 135, 131, 127, 123 };
        c.voice[0].param[DRONE_LEVEL] = place[n / 2u % 8u];
        k = (uint32_t)corner_call(&c);
        corner = n > 20u && (int32_t)k > corner ? (int32_t)k : corner;
    }
    printf("GAIN through 0 dB and back by the knob: the sharpest corner %d, with a GAIN that stays %d\n", (int)corner, (int)still);
    check("GAIN through 0 dB, up and down: no jump", corner <= still + 48);
    c.voice[0].param[DRONE_LEVEL] = 135;        /* the same by an LFO: 135 and down from there, at 2 Hz */
    c.voice[0].out_amount[DRONE_OUT_LEVEL][0] = 20;
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 100;
    drone_init(&engine);
    for (n = 0, corner = 0; n < 600u; n++) {
        k = (uint32_t)corner_call(&c);
        corner = n > 20u && (int32_t)k > corner ? (int32_t)k : corner;
    }
    printf("GAIN through 0 dB and back by an LFO: the sharpest corner %d\n", (int)corner);
    check("GAIN through 0 dB by an LFO: no jump", corner <= still + 48);

    for (n = 0; n < 5u; n++) {                  /* an LFO at its top, all its amount on the level: to 0 dB, and over it only as far as the knob is */
        static const uint8_t place[5] = { 1, 100, 127, 150, DRONE_FADER_TOP };
        static int32_t moved[2u * DRONE_BLOCK_FRAMES];
        int same = 1;
        off = gained(127, drone_fader_room(place[n]));
        c = gained(127, place[n]);
        c.voice[0].lfo[0][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;       /* up for 31 s */
        c.voice[0].out_amount[DRONE_OUT_LEVEL][0] = 100;
        cable(c.voice[0].banked_mod[DRONE_BANKED_LEVEL], KNOB_FROM_LFO + 0, 100);
        c.bank[0][DRONE_BANK_OFFSET] = 2 * DRONE_BANK_OFFSET_ZERO;  /* a full output all the time */
        drone_init(&engine);
        drone_init(&twin);
        for (k = 0; k < 40u; k++) {
            render_bent(&engine, &c, moved, DRONE_BLOCK_FRAMES);
            render_bent(&twin, &off, out, DRONE_BLOCK_FRAMES);
            if (place[n] > 1u)                  /* from 1 it goes to 127 but for a 1/256 */
                same &= !memcmp(moved, out, sizeof moved);
        }
        check("an LFO takes a GAIN up to 0 dB, and over it no further than the knob's place", same);
    }
    c = gained(127, DRONE_FADER_TOP);
    off = gained(127, 127);
    c.voice[0].level_log = off.voice[0].level_log = 0;
    check("a linear level has nothing over 127", duck_all_same(&c, &off, 40, 100000));

    c = gained(1, 158);                         /* the mute and the duck at a boost, as at 0 dB */
    drone_init(&engine);
    gain_run(&c, 20);
    unity = gain_mix;
    c.voice[0].muted = 1;
    gain_run(&c, 20);
    gain_run(&c, 10);
    check("muted at a boost: silent in the mix", gain_top == 0);
    c.voice[0].muted = 0;
    gain_run(&c, 20);
    gain_run(&c, 20);
    check("and back", fabs(gain_mix / unity - 1.0) < 0.05);
    for (n = 0; n < 2u; n++) {
        double down[2];
        c = duck_start(0, 31);
        c.voice[0].level_log = 1;
        c.voice[0].param[DRONE_LEVEL] = 158;
        c.voice[0].post = (uint8_t)n;
        duck_twins(&c, 100);
        c.kick.hits++;
        for (k = 0; k < duck_calls(duck_frames(drone_duck_attack_ms(DUCK_BOTTOM_ATTACK))) + 2u; k++)
            duck_step(&c);
        down[0] = duck_db_mix;
        down[1] = duck_db_send;
        check("ducked at a boost: 12 dB down, in the mix and in its sends, PRE or POST", fabs(down[0] + 12.2) < 0.4 && fabs(down[1] + 12.2) < 0.4);
    }
}

/* ---- a voice's HP at 0 and near it: it is not there at 0, and cuts at 20 Hz from 0 up, which a deep sound shows ---- */
static void band_low_tests(void)
{
    uint32_t high, way, n, hash;
    for (high = 0; high < 2u; high++)           /* with no LP, and with one: the two cuts' filters are in turn */
        for (n = 0; n < 3u; n++) {
            static const uint8_t place[3] = { 1, 4, 30 };
            int32_t corner[3] = { 0, 0, 0 };
            for (way = 0; way < 3u; way++) {    /* HP still at 0, still at its place, then in and out */
                drone_controls_t c = deep();
                uint32_t call;
                c.voice[0].band_high_less = high ? 20 : 0;
                drone_init(&engine);
                for (call = 0; call < 600u; call++) {
                    int32_t now;
                    c.voice[0].band_low = way == 2u ? call / 37u & 1u ? place[n] : 0 : way ? place[n] : 0;
                    now = corner_call(&c);
                    corner[way] = call > 40u && now > corner[way] ? now : corner[way];
                }
            }
            printf("HP 0 to %u and back, %s: the sharpest corner %d, with HP still %d and %d\n", place[n], high ? "LP 107" : "no LP", (int)corner[2], (int)corner[0], (int)corner[1]);
            /* the cut sound can be a full sample off the sound: over a call that is 128 a frame, where the call's line starts and where it ends */
            check("a voice's HP comes in and goes out with no jump", corner[0] > 0 && corner[2] <= (corner[0] > corner[1] ? corner[0] : corner[1]) + 160);
        }
    for (n = 0, hash = 2166136261u; n < 4u; n++) {      /* an HP that stays at a whole step sounds as it did before: the hash is 1fbba4f's */
        static const uint8_t low[4] = { 0, 1, 40, 70 }, high_less[4] = { 30, 0, 30, 50 };
        drone_controls_t c = gained(127, 127);
        c.voice[0].band_low = low[n];
        c.voice[0].band_high_less = high_less[n];
        drone_init(&engine);
        hash = heard(&c, 100, DRONE_BLOCK_FRAMES, hash);
    }
    check_pinned("HP that stays at a step, with LP", hash, 0x64D890EDu);
}

/* ---- a voice's LP at 127 and near it: it is not there at 127, and is a filter from there down, whose states start again each time it comes in ---- */
static void band_high_tests(void)
{
    static const uint8_t place[4] = { 126, 120, 100, 70 };
    uint32_t low, way, n;
    for (low = 0; low < 2u; low++)              /* with no HP, and with one: the two cuts' filters are in turn */
        for (n = 0; n < 5u; n++) {              /* by the knob to four places, then by an LFO on LP that goes through its open end */
            int32_t corner[3] = { 0, 0, 0 };
            uint32_t lfo = n == 4u, to = lfo ? 70 : place[n];
            for (way = 0; way < 3u; way++) {    /* LP still at 127, still at its place, then in and out */
                drone_controls_t c = deep();
                uint32_t call;
                c.voice[0].band_low = low ? 30 : 0;
                if (lfo && way == 2u) {
                    for (call = 0; call < DRONE_BANK_NPARAM; call++)
                        c.bank[0][call] = drone_bank_spec[call].start;
                    c.bank[0][DRONE_BANK_RATE] = 80;
                    c.voice[0].band_high_less = 20;
                    cable(c.voice[0].banked_mod[DRONE_BANKED_BAND_HIGH], KNOB_FROM_LFO + 0, 60);
                }
                drone_init(&engine);
                for (call = 0; call < 600u; call++) {
                    int32_t now;
                    if (!lfo || way < 2u)
                        c.voice[0].band_high_less = (uint8_t)(way == 1u || (way == 2u && (call / 37u & 1u)) ? 127u - to : 0u);
                    now = corner_call(&c);
                    corner[way] = call > 40u && now > corner[way] ? now : corner[way];
                }
            }
            printf("LP 127 to %u and back%s, %s: the sharpest corner %d, with LP still %d and %d\n", to, lfo ? " by an LFO" : "", low ? "HP 30" : "no HP", (int)corner[2], (int)corner[0], (int)corner[1]);
            check("a voice's LP comes in and goes out with no jump", corner[0] > 0 && corner[2] <= (corner[0] > corner[1] ? corner[0] : corner[1]) + 160);
        }
}
/* the DJ filter's low-pass, from no cut and back to none, under a deep sound: the sharpest corner of what comes out, in 16-bit units */
static void dj_low_tests(void)
{
    static const uint8_t down[3] = { 1, 27, 57 };
    uint32_t way, n;
    for (n = 0; n < 3u; n++) {
        int32_t corner[3] = { 0, 0, 0 };
        for (way = 0; way < 3u; way++) {
            drone_controls_t c = deep();
            int32_t before = 0, before2 = 0;
            uint32_t call, i;
            drone_init(&engine);
            for (call = 0; call < 1500u; call++) {
                c.dj_cut[DRONE_DJ_LOW] = (uint16_t)(way == 1u || (way == 2u && (call / 200u & 1u)) ? down[n] * 256u : 0u);
                drone_render(&engine, &c, out, DRONE_BLOCK_FRAMES);      /* the engine's out: the filter is in the end, and goes in and out of it */
                for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
                    int32_t now = out[2u * i] / 256, bend = abs(now - 2 * before + before2);
                    corner[way] = call > 60u && bend > corner[way] ? bend : corner[way];
                    before2 = before;
                    before = now;
                }
            }
        }
        printf("the DJ filter's low-pass %u down and back: the sharpest corner %d, still %d and %d\n", down[n], (int)corner[2], (int)corner[0], (int)corner[1]);
        check("the DJ filter's low-pass comes in and goes out with no jump", corner[0] > 0 && corner[2] <= (corner[0] > corner[1] ? corner[0] : corner[1]) + 8);
    }
}

static drone_controls_t seq_kicked(uint32_t hits)       /* kicked(), its TEXTURE at 0 (a short sound: each hit is heard alone), the sequencer with `hits` */
{
    drone_controls_t c = kicked();
    c.kick.knob[DRONE_KICK_TEXTURE] = 0;
    seq_start(&c.kick, hits);
    return c;
}
static double seq_energy(const drone_controls_t *c, uint32_t from, uint32_t to)       /* the kick's sound from frame `from` to `to` of a new engine, squared */
{
    double sum = 0.0;
    uint32_t i, frame = 0;
    drone_init(&engine);
    while (frame < to)
        for (render_bent(&engine, c, out, DRONE_BLOCK_FRAMES), i = 0; i < DRONE_BLOCK_FRAMES; i++, frame++)
            if (frame >= from && frame < to)
                sum += (double)kick_wave(&engine)[i] * kick_wave(&engine)[i];
    return sum;
}
/* the sequencer's twelve knobs take up to three cables each (an LFO's or an envelope's), PHASE too */
static void seq_cables_tests(void)
{
    /* each of the twelve knobs takes up to three cables, an LFO's or an envelope's: three at a third of their way each, from 0, at the knob's top */
    drone_kick_controls_t kick;
    uint32_t k;
    int32_t now[KNOB_FROM_END] = { 0 };
    uint8_t value[KICKSEQ_NVALUE];
    int ok = 1;
    memset(&kick, 0, sizeof kick);
    now[KNOB_FROM_LFO + 2] = now[KNOB_FROM_LFO + 7] = 32767, now[KNOB_FROM_ENV + 4] = 32768;
    for (k = 0; k < KICKSEQ_NKNOB; k++) {
        cable(kick.seq_mod[k], KNOB_FROM_LFO + 2, 34);
        cable(kick.seq_mod[k], KNOB_FROM_ENV + 4, 34);
        cable(kick.seq_mod[k], KNOB_FROM_LFO + 7, 34);
    }
    drone_kickseq_values(&kick, now, value);
    for (k = 0; k < KICKSEQ_NKNOB; k++)
        ok &= value[k] == kickseq_spec[k].top && knob_mod_on(&kick.seq_mod[k][2]);
    check("three cables (two LFOs and an envelope) on each of the twelve knobs, PHASE too: each at its top", ok && value[KICKSEQ_PHASE] == 127);
}
/* the time the kick's body's DECAY is longer by (kick_longer), which TAIL (100 % at the start: all of the gate) takes from its sequencer's gate and by hand */
static void kick_hold_tests(void)
{
    drone_controls_t c;
    uint32_t n;
    /* the gate the kick's body takes at TAIL 100 %: cut by the next hit that plays (GATE 127 is 8 steps, the next hit of 4 of 16 is 4 steps on); a hit by hand: GATE's own 8 steps;
     * GATE 0: none (a trig) */
    uint32_t hits_seen = 0, cut = 1, hand = 1, none = 1;
    c = seq_kicked(4);                      /* 60 BPM: a hit a beat */
    c.kick.seq[KICKSEQ_GATE] = 127;
    drone_init(&engine);
    for (n = 0; n < 4u * SECOND / DRONE_BLOCK_FRAMES; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        if (engine.call.kick_hit_at != KICK_NO_HIT)
            hits_seen++, cut &= engine.kick.kick.voice.longer == seqlaw_frames(4u * 65536u, engine.kick.seq.frames_a_step) && engine.call.kick_hold_frames == engine.kick.kick.voice.longer;
    }
    c.kick.hits++;
    render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    hand &= engine.call.kick_hit_at == 0 && engine.kick.kick.voice.longer == seqlaw_frames(8u * 65536u, engine.kick.seq.frames_a_step);
    c.kick.seq[KICKSEQ_GATE] = 0;
    for (n = 0; n < 2u * SECOND / DRONE_BLOCK_FRAMES; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        if (engine.call.kick_hit_at != KICK_NO_HIT)
            none &= engine.kick.kick.voice.longer == 0u;
    }
    check("TAIL 100 %: the kick's body's DECAY is longer by its hit's gate cut by the next hit (4 of the 8 steps of GATE 127), by hand GATE's own 8 steps, GATE 0 none", hits_seen == 4u && cut && hand && none);
}
/* the first hit of a new engine on `c`: the kick's `longer` that it takes, and the gate it was given (call->kick_hold_frames); 0xFFFFFFFF: no hit in 400 calls */
static uint32_t tail_first_hit(const drone_controls_t *c, uint32_t *gate)
{
    uint32_t n;
    drone_init(&engine);
    for (n = 0; n < 400u; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        if (engine.call.kick_hit_at != KICK_NO_HIT) {
            *gate = engine.call.kick_hold_frames;
            return engine.kick.kick.voice.longer;
        }
    }
    return 0xFFFFFFFFu;
}
#define TAIL_WAVE_CALLS (SECOND / DRONE_BLOCK_FRAMES)
/* TAIL: how much of a hit's gate (0 .. 200 %, 100 % at the start) lengthens the body's DECAY (Kevin, 2026-12-21: "use a decay from the trigger, but make it longer if the gate is
 * longer"). 0: the plain kick, to the bit; the gate itself (the envelopes' GATE OPEN, the sequencer's hold) does not change; a cable takes TAIL at the hit and the note keeps it */
static void kick_tail_tests(void)
{
    static int32_t wave_gate_0[TAIL_WAVE_CALLS][DRONE_BLOCK_FRAMES];
    drone_controls_t c;
    uint32_t n, gate = 0, gate_plain = 0, longer, ok;
    c = seq_kicked(1);
    c.kick.seq[KICKSEQ_GATE] = 113;
    c.kick.knob[DRONE_KICK_TAIL] = 0;
    check("TAIL 0 and a gate: the hit takes no longer DECAY", tail_first_hit(&c, &gate) == 0u && gate > 0u);
    c.kick.seq[KICKSEQ_GATE] = 0;
    drone_init(&engine);
    for (n = 0; n < TAIL_WAVE_CALLS; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        memcpy(wave_gate_0[n], kick_wave(&engine), sizeof wave_gate_0[n]);
    }
    c.kick.seq[KICKSEQ_GATE] = 113;
    drone_init(&engine);
    for (n = 0, ok = 1; n < TAIL_WAVE_CALLS; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        ok &= !memcmp(wave_gate_0[n], kick_wave(&engine), sizeof wave_gate_0[n]);
    }
    check("TAIL 0: the kick after a hit with GATE 113 is the kick with GATE 0, to the bit (a second of it)", ok);
    c.kick.knob[DRONE_KICK_TAIL] = 100;
    longer = tail_first_hit(&c, &gate);
    check("TAIL 200 %: the DECAY is longer by twice the gate", gate > 0u && longer == 2u * gate);
    c.kick.knob[DRONE_KICK_TAIL] = 25;
    longer = tail_first_hit(&c, &gate);
    check("TAIL 50 %: by half the gate (to a frame)", gate > 1u && longer * 2u <= gate && longer * 2u + 2u >= gate);
    {   /* the product in 32 bits, as a 64-bit one gives it, from a gate of nothing to the longest (32 steps of 1/4 at 10 BPM: 8.5 million frames) at each TAIL of the knob */
        static const uint32_t gates[] = { 0, 1, 255, 256, 257, 65535, 65536, 44118, 1u << 20, 8521760u, 8521761u };
        uint32_t g, t, same = 1;
        for (g = 0; g < sizeof gates / sizeof gates[0]; g++)
            for (t = 0; t <= 100u; t++)
                same &= drone_kick_tail(gates[g], (int32_t)(t * 256u)) == (uint32_t)((uint64_t)gates[g] * (t * 256u / 50u) >> 8);
        check("drone_kick_tail: gate x TAIL in 32 bits, the same as a 64-bit product, for every TAIL and gates up to 8.5 million frames", same);
        c = seq_kicked(1);
        c.tempo = DRONE_TEMPO_LOW;
        c.kick.seq[KICKSEQ_STEPS] = 32, c.kick.seq[KICKSEQ_LENGTH] = 0, c.kick.knob[DRONE_KICK_TAIL] = 100;
        c.kick.seq[KICKSEQ_SHAPE] = 106, c.kick.seq[KICKSEQ_GATE] = 127, c.kick.seq[KICKSEQ_DEPTH] = 127, c.kick.seq[KICKSEQ_PHASE] = 32;     /* GATE 127 is 8 steps, the curve at its top four times that */
        longer = tail_first_hit(&c, &gate);
        printf("kick TAIL 200 %%: a gate of 32 steps of 1/4 at 10 BPM: %u frames, longer by %u\n", gate, longer);
        check("a gate of 32 steps of 1/4 at 10 BPM (8.5 million frames) at TAIL 200 %: twice the gate, no overflow", gate > 8000000u && gate < 8700000u && longer == 2u * gate);
    }
    {   /* a cable on TAIL: taken at the hit and kept for that note. A steady LFO at its top (LEVEL 0, OFFSET at its top) with an amount of 100: TAIL 100 % more than its knob (0) */
        uint32_t l, k, hits_seen = 0, kept = 1, next = 0;
        c = seq_kicked(2);
        c.kick.seq[KICKSEQ_STEPS] = 8, c.kick.seq[KICKSEQ_LENGTH] = 1, c.kick.seq[KICKSEQ_GATE] = 113;
        c.kick.knob[DRONE_KICK_TAIL] = 0;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                c.bank[l][k] = drone_bank_spec[k].start;
        c.bank[0][DRONE_BANK_LEVEL] = 0;
        c.bank[0][DRONE_BANK_OFFSET] = drone_bank_spec[DRONE_BANK_OFFSET].top;
        drone_init(&engine);
        for (n = 0; n < 5u * SECOND / DRONE_BLOCK_FRAMES && hits_seen < 2u; n++) {
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            if (engine.call.kick_hit_at != KICK_NO_HIT && ++hits_seen == 1u) {
                kept &= engine.kick.kick.voice.longer == 0u;
                cable(c.kick.knob_mod[DRONE_KICK_TAIL], KNOB_FROM_LFO + 0, 100);       /* the note that sounds keeps its TAIL */
            } else if (engine.call.kick_hit_at != KICK_NO_HIT) {
                next = engine.kick.kick.voice.longer;
                gate = engine.call.kick_hold_frames;
            } else {
                kept &= !hits_seen || engine.kick.kick.voice.longer == 0u;
            }
        }
        check("a cable on TAIL (an LFO at its top, 100): the next hit has TAIL 200 %, the note that sounds keeps its own", hits_seen == 2u && kept && gate > 0u && next <= 2u * gate && next + gate / 100u >= 2u * gate);
    }
    {   /* the gate stays the gate: what an envelope with TRIGGER KICK (GATE OPEN) and the sequencer's hold read is the same at TAIL 0 and 200 % */
        c = seq_kicked(4);
        c.kick.seq[KICKSEQ_GATE] = 127;
        c.kick.knob[DRONE_KICK_TAIL] = 0;
        tail_first_hit(&c, &gate_plain);
        ok = engine.bank.seq_hold[DRONE_SEQS] == gate_plain;
        c.kick.knob[DRONE_KICK_TAIL] = 100;
        tail_first_hit(&c, &gate);
        check("TAIL moves no gate: the hold an envelope's TRIGGER KICK reads is the same at TAIL 0 and 200 %", gate_plain > 0u && gate == gate_plain && ok && engine.bank.seq_hold[DRONE_SEQS] == gate);
    }
    {   /* a hit by hand holds GATE's own length: TAIL's part of it */
        c = seq_kicked(0);
        c.kick.seq[KICKSEQ_GATE] = 113;
        c.kick.knob[DRONE_KICK_TAIL] = 25;
        drone_init(&engine);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        c.kick.hits++;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        gate = seqlaw_frames(seqlaw_gate_length(c.kick.seq), engine.kick.seq.frames_a_step);
        check("a hit by hand at TAIL 50 %: half of GATE's own length", engine.call.kick_hit_at == 0 && gate > 1u && engine.call.kick_hold_frames == gate
              && engine.kick.kick.voice.longer * 2u <= gate && engine.kick.kick.voice.longer * 2u + 2u >= gate);
    }
}
/* PHASE turns the gate curve that a hit's hold is read on (Kevin, 2026-12-20): a SINE gate curve of one turn a bar, a hit at the loop's start, GATE 64 and DEPTH 127: the kick holds the
 * law's gate of its values, GATE's own length at PHASE 0 (the curve's middle), two octaves more (four times) at 32 (90 degrees: the top), two octaves less at 96; a cable on PHASE moves the same
 * gate as the knob, and holds its sum in 0 .. 127 */
static void kick_phase_tests(void)
{
    static const uint8_t phase_at[3] = { 0, 32, 96 };
    uint32_t hold[3] = { 0, 0, 0 }, want[3], n, p, ok = 1u;
    drone_kick_controls_t kick;
    int32_t now[KNOB_FROM_END] = { 0 };
    uint8_t value[KICKSEQ_NVALUE], knob_value[KICKSEQ_NVALUE];
    for (p = 0; p < 3u; p++) {
        drone_controls_t c = seq_kicked(1);     /* one hit a loop of 16 steps: no next hit cuts the gate */
        c.kick.seq[KICKSEQ_SHAPE] = 106, c.kick.seq[KICKSEQ_GATE] = 64, c.kick.seq[KICKSEQ_DEPTH] = 127, c.kick.seq[KICKSEQ_PHASE] = phase_at[p];
        drone_init(&engine);
        for (n = 0; n < 4u && !hold[p]; n++) {
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            if (engine.call.kick_hit_at != KICK_NO_HIT)
                hold[p] = engine.kick.kick.voice.longer;
        }
        want[p] = seqlaw_frames(seqlaw_gate(c.kick.seq, 0, 0), engine.kick.seq.frames_a_step);
        ok &= hold[p] && hold[p] == want[p];
    }
    check("the kick holds the law's gate of its values at each PHASE (SINE, one turn a bar, a hit at the loop's start)", ok);
    check("PHASE 0 the curve's middle (GATE's own length), 32 its top (two octaves longer: four times), 96 its bottom (a quarter)",
          hold[1] / 4u + 1u >= hold[0] && hold[1] / 4u <= hold[0] + 1u && hold[2] * 4u + 4u >= hold[0] && hold[2] * 4u <= hold[0] + 4u && hold[0] > 0u);
    memset(&kick, 0, sizeof kick);
    seq_start(&kick, 1);
    kick.seq[KICKSEQ_SHAPE] = 106, kick.seq[KICKSEQ_GATE] = 64, kick.seq[KICKSEQ_DEPTH] = 127;
    cable(kick.seq_mod[KICKSEQ_PHASE], KNOB_FROM_LFO + 1, 25);
    now[KNOB_FROM_LFO + 1] = 32767;
    drone_kickseq_values(&kick, now, value);
    memcpy(knob_value, kick.seq, sizeof knob_value);
    knob_value[KICKSEQ_PHASE] = 32;
    check("a cable of 25 at the LFO's top on PHASE 0: 32 (a quarter of its range), and the gate it gives is the knob's at 32, not the gate at 0",
          value[KICKSEQ_PHASE] == 32 && seqlaw_gate(value, 0, 0) == seqlaw_gate(knob_value, 0, 0) && seqlaw_gate(value, 0, 0) != seqlaw_gate(kick.seq, 0, 0));
    kick.seq[KICKSEQ_PHASE] = 100;
    cable(kick.seq_mod[KICKSEQ_PHASE], KNOB_FROM_LFO + 1, 100);
    drone_kickseq_values(&kick, now, value);
    ok = value[KICKSEQ_PHASE] == 127;
    kick.seq[KICKSEQ_PHASE] = 5;
    cable(kick.seq_mod[KICKSEQ_PHASE], KNOB_FROM_LFO + 1, -100);
    drone_kickseq_values(&kick, now, value);
    check("a cable holds PHASE's sum in 0 .. 127, with no turn round it: 100 and a cable up is 127, 5 and a cable down 0", ok && value[KICKSEQ_PHASE] == 0);
}
static void kickseq_tests(void)
{
    drone_controls_t c;
    uint32_t n, k, l;
    {   /* the twelve knobs with the bank's LFOs through their amounts, the whole range each way, within each knob's ends (PHASE's too: it does not go round); the three choices as they are */
        drone_kick_controls_t kick;
        int32_t now[KNOB_FROM_END] = { 0 };
        uint8_t value[KICKSEQ_NVALUE];
        int ok = 1;
        memset(&kick, 0, sizeof kick);
        seq_start(&kick, 4);
        drone_kickseq_values(&kick, now, value);
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            ok &= value[k] == kick.seq[k];
        check("the sequencer with no amount: each value its knob's", ok);
        cable(kick.seq_mod[KICKSEQ_HITS], KNOB_FROM_LFO + 1, 100);
        cable(kick.seq_mod[KICKSEQ_GATE], KNOB_FROM_LFO + 1, -50);
        cable(kick.seq_mod[KICKSEQ_STEPS], KNOB_FROM_LFO + 5, -100);
        cable(kick.seq_mod[KICKSEQ_PHASE], KNOB_FROM_LFO + 1, 100);
        kick.seq[KICKSEQ_GATE] = 64;
        kick.seq[KICKSEQ_PHASE] = 90;
        now[KNOB_FROM_LFO + 1] = 32767;
        now[KNOB_FROM_LFO + 5] = 32767;
        drone_kickseq_values(&kick, now, value);
        check("an amount of 100 at the LFO's top: HITS at its top, 64; -50: GATE 64 half its range (63.5) down, to 1", value[KICKSEQ_HITS] == 64 && value[KICKSEQ_GATE] == 1
              && value[KICKSEQ_ROT] == 0 && value[KICKSEQ_CURVE] == 64);
        check("STEPS taken all the way down by an LFO stays 1: the loop has a step", value[KICKSEQ_STEPS] == 1);
        check("PHASE 90 and a cable at 100 at the LFO's top: held at its top, 127, not round the turn", value[KICKSEQ_PHASE] == 127 && kickseq_spec[KICKSEQ_PHASE].top == 127);
        now[KNOB_FROM_LFO + 1] = 16384;
        drone_kickseq_values(&kick, now, value);
        check("at half the LFO's height: half the way, to the nearest whole value", value[KICKSEQ_HITS] == 4 + 32 && value[KICKSEQ_GATE] == 64 - 32 && value[KICKSEQ_PHASE] == 127);
        kick.seq[KICKSEQ_HITS] = 200;
        kick.seq[KICKSEQ_LENGTH] = 50;
        kick.seq[KICKSEQ_PER] = 9;
        kick.seq[KICKSEQ_DICE] = 255;
        drone_kickseq_values(&kick, now, value);
        check("a knob out of its range is kept in it, the choices too (a HITS saved above 64 is 64)", value[KICKSEQ_HITS] == 64 && value[KICKSEQ_LENGTH] == KICKSEQ_LENGTHS - 1u
              && value[KICKSEQ_PER] == 1 && value[KICKSEQ_DICE] == 127);
    }
    {   /* four on the floor: from a new engine, a hit at the first frame, then on each beat */
        uint32_t step = 60u * 1622u + ((60u * 133u) >> 8);     /* drone_clock_step at 60 BPM: the clock's move a frame, 2^32 a beat */
        int on_beats = 1;
        c = seq_kicked(4);
        seq_calls(&c, 4u * SECOND / DRONE_BLOCK_FRAMES + 40u);
        for (n = 1; n < 5u; n++) {                      /* the clock goes over beat n at this frame */
            uint32_t beat = (uint32_t)((((uint64_t)n << 32) + step - 1u) / step);
            on_beats &= n < seq_onsets && (seq_onset[n] > beat ? seq_onset[n] - beat : beat - seq_onset[n]) <= 2u;
        }
        check("HITS 4 of 16, a step a sixteenth, at 60 BPM, from a new engine: a hit at the first frame", seq_onsets > 0 && seq_onset[0] == 0);
        check("... then one on each beat, within 2 frames of the clock's, and no other", on_beats && seq_onsets == 5u);
        c = seq_kicked(0);
        seq_calls(&c, 4u * SECOND / DRONE_BLOCK_FRAMES);
        check("HITS 0: the kick is silent", seq_onsets == 0);
    }
    {   /* GATE 0: the kick as kick.h makes a hit with no gate, as a hit by hand, to the bit (HP 0 and DRIVE 0 leave it as it is) */
        static kick_t twin;
        int32_t value_q8[DRONE_KICK_NKNOB], wave[DRONE_BLOCK_FRAMES], no_bank[DRONE_BANK_LFOS] = { 0 };
        int same_all = 1;
        c = kicked();
        seq_start(&c.kick, 4);
        drone_init(&engine);
        kick_rest(&twin);
        drone_kick_values(&c.kick, no_bank, value_q8);
        for (n = 0; n < 160u; n++) {             /* the next hit is a beat later, at 60 BPM: 172 calls */
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            kick_render(&twin, value_q8, n ? KICK_NO_HIT : 0, wave, DRONE_BLOCK_FRAMES);
            same_all &= !memcmp(wave, kick_wave(&engine), sizeof wave);
        }
        check("the sequencer's first hit with GATE 0: the kick's own hit at the first frame, to the bit", same_all);
    }
    {   /* the GATE at TAIL 100 %: the body's DECAY is longer by it (kick_longer), so 300 ms after the hit there is more of it */
        double held, plain_gate;
        c = kicked();
        seq_start(&c.kick, 1);
        plain_gate = seq_energy(&c, SECOND * 3u / 10u, SECOND * 6u / 10u);
        c.kick.seq[KICKSEQ_GATE] = 113;         /* 4 steps of 250 ms */
        held = seq_energy(&c, SECOND * 3u / 10u, SECOND * 6u / 10u);
        printf("kick sequencer: 300 to 600 ms after the hit, GATE 0 %.3g, GATE 113 %.3g\n", plain_gate, held);
        check("GATE 113 (4 steps): more of the body 300 ms after the hit than with GATE 0", held > plain_gate * 2.0);
    }
    {   /* an LFO onto HITS: a steady one (LEVEL 0, OFFSET at its top: its output all the way up) with an amount of 100 takes HITS 1 to 64, held to the loop's 8 steps of
         * eighths (half a second each: each hit is heard alone) */
        c = seq_kicked(1);
        c.kick.seq[KICKSEQ_STEPS] = 8;
        c.kick.seq[KICKSEQ_LENGTH] = 1;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                c.bank[l][k] = drone_bank_spec[k].start;
        c.bank[0][DRONE_BANK_LEVEL] = 0;
        c.bank[0][DRONE_BANK_OFFSET] = drone_bank_spec[DRONE_BANK_OFFSET].top;
        seq_calls(&c, 4u * SECOND / DRONE_BLOCK_FRAMES - 2u);         /* one loop: 8 eighths at 60 BPM */
        k = seq_onsets;
        cable(c.kick.seq_mod[KICKSEQ_HITS], KNOB_FROM_LFO + 0, 100);
        seq_calls(&c, 4u * SECOND / DRONE_BLOCK_FRAMES - 2u);
        check("HITS 1 in a loop of 8 eighths: 1 hit in it; an LFO's amount onto HITS at its top: a hit on each of the 8", k == 1u && seq_onsets == 8u);
    }
    {   /* what the main loop reads: the step it is in and the fifteen values as the engine has them, when asked; in STOP at its start, step 0 and the knobs */
        c = seq_kicked(4);
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                c.bank[l][k] = drone_bank_spec[k].start;
        c.bank[0][DRONE_BANK_LEVEL] = 0;
        c.bank[0][DRONE_BANK_OFFSET] = drone_bank_spec[DRONE_BANK_OFFSET].top;
        cable(c.kick.seq_mod[KICKSEQ_HITS], KNOB_FROM_LFO + 0, 50);
        drone_init(&engine);
        for (n = 0; n < 2u * SECOND / DRONE_BLOCK_FRAMES; n++)        /* 2 s: 8 sixteenths */
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        drone_kickseq_ask(&engine.kick.seq_view);
        check("asked: the sequencer's view is not there before the next call", engine.kick.seq_view.wanted);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        check("the next call gives it: the step it is in (the 9th sixteenth of 2 s), and HITS with its LFO (4 + 32: an amount of 50 of the 64 hits' travel)", !engine.kick.seq_view.wanted
              && engine.kick.seq_view.count == engine.kick.seq.count && engine.kick.seq_view.count == 8u && engine.kick.seq_view.value[KICKSEQ_HITS] == 36
              && engine.kick.seq_view.value[KICKSEQ_CURVE] == 64 && engine.kick.seq_view.value[KICKSEQ_STEPS] == 16);
        c.stopped = 1;
        for (n = 0; n < 8u; n++)                /* the fade, two calls of 0, the reset */
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        drone_kickseq_ask(&engine.kick.seq_view);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        check("in STOP at its start: step 0, and the values as the knobs are, with no LFO", engine.stop.state == DRONE_STOP_CLEAN && !engine.kick.seq_view.wanted
              && engine.kick.seq_view.count == 0 && engine.kick.seq_view.value[KICKSEQ_HITS] == 4);
        c.stopped = 0;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        check("PLAY: the sequencer on its first step again", engine.kick.seq.count == 0);
    }
    {   /* a muted kick's hits still duck the voices: the sequencer runs muted or not */
        c = duck_start(0, 61);
        seq_start(&c.kick, 4);
        duck_twins(&c, 6);
        check("a muted kick hit by its sequencer ducks the voices from the first beat, and plays nothing", duck_db_mix < -10.0 && engine.kick.resting == 2
              && engine.kick.out.heard_q16 == 0);
    }
}

static drone_controls_t stop_start(void)        /* five voices of five styles, the kick on its sequencer with an LFO on it, delay, reverb, a duck, a disruptor */
{
    static const uint8_t style[DRONE_VOICES] = { DRONE_SAW, DRONE_FORMULA, DRONE_RUNGLER, DRONE_METAL, DRONE_STRING };   /* the string on its voice, OP5 */
    drone_controls_t c = duck_start(DRONE_VOICES, 40);
    uint32_t v, k;
    for (v = 0; v < DRONE_VOICES; v++) {
        WAVE(c, v) = style[v];
        PITCH(c, v) = (uint8_t)(42 + 7 * v);
        string_start(&c.voice[v]);
        for (k = 0; k < DRONE_SOURCE_NCTL; k++)
            c.voice[v].source[k] = 64;
    }
    for (k = 0; k < DRONE_BANK_LFOS; k++) {
        uint32_t p;
        for (p = 0; p < DRONE_BANK_NPARAM; p++)
            c.bank[k][p] = drone_bank_spec[p].start;
    }
    c.bank[2][DRONE_BANK_SHAPE] = DRONE_BANK_TRIANGLE;
    c.bank[2][DRONE_BANK_RANGE] = 0;
    c.bank[2][DRONE_BANK_RATE] = 100;
    seq_start(&c.kick, 4);
    c.kick.seq[KICKSEQ_GATE] = 93;              /* 1.5 steps */
    cable(c.kick.seq_mod[KICKSEQ_HITS], KNOB_FROM_LFO + 2, 50);
    c.kick.muted = 0;
    c.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
    c.voice[0].dis[DRONE_DIS_NOISE] = 64;
    return c;
}
static drone_controls_t stop_kick_only(void)    /* no voice: only the kick, hit by hand, its sequencer silent (HITS 0) */
{
    drone_controls_t c = ends_start();
    c.kick.muted = 0;
    seq_start(&c.kick, 0);
    return c;
}
static void stop_dirty(const drone_controls_t *c, uint32_t calls)      /* the engine under test plays: from a new start, not yet stopped */
{
    drone_controls_t play = *c;
    uint32_t n;
    memset(&engine, 0, sizeof engine);
    drone_init(&engine);
    play.stopped = 0;
    for (n = 0; n < calls; n++)
        render_bent(&engine, &play, out, DRONE_BLOCK_FRAMES);
}
static void stop_calls(const drone_controls_t *c, uint32_t calls, uint32_t frames)    /* with c->stopped as it is; the last call's sound in stop_out */
{
    uint32_t n;
    for (n = 0; n < calls; n++)
        render_bent(&engine, c, stop_out, frames);
}
static int32_t stop_peak_of(const int32_t *sound, uint32_t frames)
{
    int32_t most = 0;
    uint32_t i;
    for (i = 0; i < 2u * frames; i++)
        most = abs(sound[i]) > most ? abs(sound[i]) : most;
    return most;
}
/* `calls` of `frames` from the engine under test and from a new engine, the same controls: 1 when every sample is the same, and the bank is too */
static int stop_same(const drone_controls_t *c, uint32_t calls, uint32_t frames)
{
    int same = 1;
    uint32_t n, l, voice_n_was;
    memset(&stop_new, 0, sizeof stop_new);
    drone_init(&stop_new);
    stop_loud = stop_kick_hits = 0;
    voice_n_was = stop_new.kick.kick.voice.n;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, stop_out, frames);
        render_bent(&stop_new, c, stop_new_out, frames);
        same &= !memcmp(stop_out, stop_new_out, 2u * frames * sizeof stop_out[0]);
        stop_loud = stop_peak_of(stop_new_out, frames) > stop_loud ? stop_peak_of(stop_new_out, frames) : stop_loud;
        stop_kick_hits += stop_new.kick.kick.voice.n < voice_n_was || (stop_new.kick.kick.voice.n && !voice_n_was);       /* a hit starts the kick's voice again, at 0 frames */
        voice_n_was = stop_new.kick.kick.voice.n;
    }
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        same &= engine.bank.lfo[l].phase == stop_new.bank.lfo[l].phase && engine.bank.lfo[l].out == stop_new.bank.lfo[l].out;
    same &= engine.bank.clock_phase == stop_new.bank.clock_phase && engine.bank.beats == stop_new.bank.beats;
    return same;
}
static void stop_tests(void)
{
    drone_controls_t c = stop_start(), on, stopped;
    drone_t before;
    int32_t twin_sound[2u * DRONE_BLOCK_FRAMES], twin_loud = 0;
    uint32_t n, i, k, frames;
    int zero_all, same;

    on = c;
    stopped = c;
    stopped.stopped = 1;
    /* a. after the fade, every call is all 0, for seconds; the same engine not stopped still sounds (the tails are real) */
    stop_dirty(&c, 400);
    before = engine;
    calls_of(&engine, &stopped, DRONE_STOP_FRAMES / DRONE_BLOCK_FRAMES);
    stop_calls(&stopped, DRONE_STOP_QUIET_CALLS, DRONE_BLOCK_FRAMES);
    zero_all = engine.voice[1].level_q16 != 0;      /* the reset waits for 2 whole calls of 0 (both halves of the device's buffer), and is done in the next */
    stop_calls(&stopped, 1, DRONE_BLOCK_FRAMES);
    check("STOP: the engine is put back to its start in the call after 2 whole calls of 0, not before", zero_all && engine.voice[1].level_q16 == 0);
    for (n = 0, zero_all = 1; n < 6u * 172u; n++) {
        stop_calls(&stopped, 1, DRONE_BLOCK_FRAMES);
        zero_all &= stop_peak_of(stop_out, DRONE_BLOCK_FRAMES) == 0;
    }
    check("STOP: after the fade every call is all 0 (voices, kick, delay and reverb tails), for 6 seconds", zero_all);
    for (n = 0; n < 8u; n++) {
        render_bent(&before, &on, twin_sound, DRONE_BLOCK_FRAMES);
        twin_loud = stop_peak_of(twin_sound, DRONE_BLOCK_FRAMES) > twin_loud ? stop_peak_of(twin_sound, DRONE_BLOCK_FRAMES) : twin_loud;
    }
    check("the same engine not stopped sounds in those calls: the 0 is the stop's", twin_loud > 100000);

    /* b. the fade: its first frame is the twin's, no frame is louder, the levels go down, the last frame is 0 */
    stop_dirty(&c, 400);
    before = engine;
    {
        int32_t faded[2u * DRONE_STOP_FRAMES], free_run[2u * DRONE_STOP_FRAMES], window_peak[2], window_free[2];
        int louder = 0;
        for (n = 0; n < DRONE_STOP_FRAMES / DRONE_BLOCK_FRAMES; n++) {
            render_bent(&engine, &stopped, stop_out, DRONE_BLOCK_FRAMES);
            render_bent(&before, &on, twin_sound, DRONE_BLOCK_FRAMES);
            memcpy(faded + 2u * n * DRONE_BLOCK_FRAMES, stop_out, sizeof stop_out);
            memcpy(free_run + 2u * n * DRONE_BLOCK_FRAMES, twin_sound, sizeof twin_sound);
        }
        for (i = 0; i < 2u * DRONE_STOP_FRAMES; i++)
            louder |= abs(faded[i]) > abs(free_run[i]);
        check("the fade: its first frame is the twin's, to the sample, and no frame is louder than the twin's",
              faded[0] == free_run[0] && faded[1] == free_run[1] && !louder);
        window_peak[0] = window_free[0] = window_peak[1] = window_free[1] = 0;
        for (i = 0; i < 2u * 64u; i++) {            /* the first 64 frames, and the last 64 */
            int32_t last = (int32_t)(2u * (DRONE_STOP_FRAMES - 64u) + i);
            window_peak[0] = abs(faded[i]) > window_peak[0] ? abs(faded[i]) : window_peak[0];
            window_free[0] = abs(free_run[i]) > window_free[0] ? abs(free_run[i]) : window_free[0];
            window_peak[1] = abs(faded[last]) > window_peak[1] ? abs(faded[last]) : window_peak[1];
            window_free[1] = abs(free_run[last]) > window_free[1] ? abs(free_run[last]) : window_free[1];
        }
        check("the fade: it is nearly full at the start and nearly 0 at the end, and the last frame is 0",
              window_free[0] > 100000 && window_free[1] > 100000 && (int64_t)window_peak[0] * 10 > (int64_t)window_free[0] * 8
              && (int64_t)window_peak[1] * 5 < window_free[1] && faded[2u * DRONE_STOP_FRAMES - 2u] == 0 && faded[2u * DRONE_STOP_FRAMES - 1u] == 0);
    }

    /* c. PLAY after STOP is a new start: the sound of a new engine to the sample over 3 seconds, its bank the same, and its kick hit on the first beat */
    stop_dirty(&c, 400);
    stop_calls(&stopped, 40, DRONE_BLOCK_FRAMES);
    same = stop_same(&c, 3u * 172u, DRONE_BLOCK_FRAMES);
    check("PLAY after STOP: every sample and the bank are a new engine's over 3 seconds, five styles, kick on its sequencer with an LFO, delay, reverb, duck", same);
    check("... and the new engine sounds, and its kick is hit (so the restart's is)", stop_loud > 100000 && stop_kick_hits >= 1);

    /* d. a hit by hand during STOP does not sound at PLAY */
    {
        drone_controls_t hand = stop_kick_only(), hand_stopped;
        int32_t hand_loud;
        stop_dirty(&hand, 10);
        hand.kick.hits++;
        for (n = 0, hand_loud = 0; n < 4u; n++) {
            render_bent(&engine, &hand, stop_out, DRONE_BLOCK_FRAMES);
            hand_loud = stop_peak_of(stop_out, DRONE_BLOCK_FRAMES) > hand_loud ? stop_peak_of(stop_out, DRONE_BLOCK_FRAMES) : hand_loud;
        }
        check("a hit by hand sounds when the engine plays", hand_loud > 100000);
        stop_dirty(&hand, 10);
        hand_stopped = hand;
        hand_stopped.stopped = 1;
        stop_calls(&hand_stopped, 3, DRONE_BLOCK_FRAMES);        /* the fade has not ended, the reset is not done: the hit comes at once */
        stop_calls(&hand_stopped, 40, DRONE_BLOCK_FRAMES);
        hand.kick.hits += 2;
        hand_stopped.kick.hits = hand.kick.hits;
        stop_calls(&hand_stopped, 1, DRONE_BLOCK_FRAMES);
        hand_stopped.kick.hits = hand.kick.hits = (uint8_t)(hand.kick.hits + 1);
        stop_calls(&hand_stopped, 1, DRONE_BLOCK_FRAMES);
        for (n = 0, hand_loud = 0; n < 40u; n++) {
            render_bent(&engine, &hand, stop_out, DRONE_BLOCK_FRAMES);
            hand_loud = stop_peak_of(stop_out, DRONE_BLOCK_FRAMES) > hand_loud ? stop_peak_of(stop_out, DRONE_BLOCK_FRAMES) : hand_loud;
        }
        check("a hit by hand during STOP does not sound at PLAY", hand_loud == 0);
    }

    /* e. PLAY during the fade, or before the reset: the engine starts from the start */
    {
        static const uint32_t stops[] = { 1, 2, 3, 4, 5, 6, 8 };
        for (k = 0, same = 1; k < sizeof stops / sizeof stops[0]; k++) {
            stop_dirty(&c, 300);
            stop_calls(&stopped, stops[k], DRONE_BLOCK_FRAMES);
            same &= stop_same(&c, 60, DRONE_BLOCK_FRAMES);
        }
        check("PLAY after 1 .. 8 calls of STOP (in the fade, before the reset, after it): a new engine's sound to the sample", same);
    }

    /* f. any size of call: all 0 after the fade, the same restart */
    for (k = 0, frames = 256; k < 3u; k++, frames = k == 1u ? 64u : 100u) {
        int32_t flat = 0;
        stop_dirty(&c, 300);
        for (n = 0, zero_all = 1; n < 3u * SECOND / frames; n++) {
            uint32_t j;
            stop_calls(&stopped, 1, frames);
            for (j = 0; j < frames; j++)
                if (n * frames + j >= DRONE_STOP_FRAMES)
                    zero_all &= stop_out[2u * j] == 0 && stop_out[2u * j + 1u] == 0;
                else
                    flat |= stop_out[2u * j] | stop_out[2u * j + 1u];
        }
        check("calls of 256, 64 and 100 frames: every frame after the fade is 0, and the fade has a sound", zero_all && flat != 0);
        check("... and PLAY is a new engine's sound to the sample with the same call size", stop_same(&c, 2u * SECOND / frames, frames));
    }

    /* g. while it is stopped the bank's picture is the bank at its start with the knobs as they are now (the LFO page draws its wave from it), PLAY
     * is still a new start */
    stop_dirty(&c, 300);
    stop_calls(&stopped, 8, DRONE_BLOCK_FRAMES);
    stopped.bank[2][DRONE_BANK_RATE] = 37;      /* a knob turned in STOP */
    for (n = 0, zero_all = 1; n < 10u; n++) {
        engine.bank.view.wanted = 1;
        stop_calls(&stopped, 1, DRONE_BLOCK_FRAMES);
        zero_all &= !engine.bank.view.wanted;
    }
    check("STOP: the bank's picture is answered, not left waiting", zero_all);
    check("STOP: the bank's picture has each LFO's values as the knobs are now, not 0", engine.bank.view.value[2][DRONE_BANK_RATE] == 37
          && engine.bank.view.value[2][DRONE_BANK_SHAPE] == DRONE_BANK_TRIANGLE && engine.bank.view.value[0][DRONE_BANK_RATE] == c.bank[0][DRONE_BANK_RATE]);
    on = stopped;
    on.stopped = 0;
    check("... and PLAY after these pictures is a new engine's sound to the sample, its bank the same", stop_same(&on, 172, DRONE_BLOCK_FRAMES));
}

/* ---- a BOW's SOURCE (drone_voice_controls_t's `loop_source`): its own loop (SELF), or the sound of a voice it selects, which pushes its string by FEEDBACK
 * through the loop's comb and low-pass ---- */
/* voice `from`: a saw at pitch 18 (an octave under the string: its even harmonics are the string's modes), at 0 dB and muted, heard only through the string; voice `to`: a string
 * at pitch 30, its bow at SPEED `speed`, its loop taking `from` by FEEDBACK `feedback` through COMB 0 and CUTOFF 127 (the filters do no work); `noise` of the NOISE into
 * its SOUND */
static drone_controls_t resonator(uint32_t from, uint32_t to, uint32_t feedback, uint32_t speed, uint32_t noise)
{
    drone_controls_t c;
    uint32_t k;
    memset(&c, 0, sizeof c);
    c.voice[from].on = c.voice[from].muted = 1;
    c.voice[from].param[DRONE_LEVEL] = 127;
    c.voice[from].block[0] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_SAW, .param = { 18, 64 } };
    c.voice[from].block[1] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCF, .kind = DRONE_LADDER, .param = { 127, 0 } };
    c.voice[from].block[2] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCA, .param = { 127, 0 } };
    c.voice[to].on = 1;
    c.voice[to].param[DRONE_LEVEL] = 127;
    c.voice[to].block[0] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_STRING, .param = { 30, 64 } };
    c.voice[to].block[1] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCA, .param = { 127, 0 } };
    for (k = 0; k < DRONE_STRING_NCTL; k++)
        c.voice[to].string[k] = drone_string_spec[k].start;
    c.voice[to].string[DRONE_STRING_SPEED] = (uint8_t)speed;
    c.voice[to].loop[DRONE_LOOP_FEEDBACK] = (uint8_t)feedback;
    c.voice[to].loop[DRONE_LOOP_COMB_FREQ] = drone_loop_spec[DRONE_LOOP_COMB_FREQ].start;
    c.voice[to].loop[DRONE_LOOP_CUTOFF] = 127;
    c.voice[to].loop_source = (uint8_t)(from + 1u);
    if (noise) {
        c.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
        c.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 11;
        c.voice[to].dis[DRONE_DIS_NOISE] = (uint8_t)noise;
        c.voice[to].dis_to[DRONE_DIS_NOISE] = DRONE_TO_SOUND;
    }
    c.master = DRONE_MASTER_MAX;
    return c;
}
static uint32_t resonator_heard(const drone_controls_t *c)     /* from a new engine: a call of 100 frames, then 200 whole ones */
{
    drone_init(&engine);
    return heard(c, 200, DRONE_BLOCK_FRAMES, heard(c, 1, 100, 2166136261u));
}
/* the resonator as it was before SOURCE: the link THROUGH from the voice before, at a LINK of FEEDBACK's value, its sound pinned from the engine at afa3f4b. With COMB 0
 * and CUTOFF 127 a BOW that takes that voice must give the same samples. Pinned there with the BOW on OP2 and OP1 before it; the string's voice, OP5, takes OP1's sound
 * of the same call too, so the samples are the same */
static const struct { uint32_t from, to, feedback, speed, noise, hash; const char *what; } resonator_pinned[] = {
    { 0, DRONE_STRING_VOICE, 127, 0, 0, 0xAB1EED5Du, "OP5 takes OP1 at FEEDBACK 127, a still bow: the old resonator's samples" },
    { 0, DRONE_STRING_VOICE, 64, 0, 0, 0x014237E9u, "OP5 takes OP1 at FEEDBACK 64, a still bow: the old resonator's samples" },
    { 0, DRONE_STRING_VOICE, 20, 0, 0, 0xC4C348CDu, "OP5 takes OP1 at FEEDBACK 20, a still bow: the old resonator's samples" },
    { 0, DRONE_STRING_VOICE, 127, 64, 0, 0x33EA843Du, "OP5 takes OP1 at FEEDBACK 127, the bow at SPEED 64: the old resonator's samples" },
    { 0, DRONE_STRING_VOICE, 64, 0, 30, 0xFEA523D9u, "OP5 takes OP1 at FEEDBACK 64, with the NOISE into its SOUND: the old resonator's samples" },
};
static void loop_cleared(drone_loop_t *loop)    /* what a change of SOURCE must leave: the ring, the comb's line and the low-pass clear, the comb off */
{
    memset(loop->ring, 0, sizeof loop->ring);
    memset(loop->comb, 0, sizeof loop->comb);
    memset(loop->cut, 0, sizeof loop->cut);
    loop->comb_gain = loop->comb_gain_to = 0;
    loop->comb_left = 0;
    loop->cut_on = 0;
    loop->on = 0;
}
static void source_tests(void)
{
    drone_controls_t c;
    uint32_t k, self, taken, call, same;
    int32_t loud;

    /* a. COMB 0 and CUTOFF 127: the old resonator, to the bit */
    for (k = 0; k < sizeof resonator_pinned / sizeof resonator_pinned[0]; k++) {
        uint32_t got;
        c = resonator(resonator_pinned[k].from, resonator_pinned[k].to, resonator_pinned[k].feedback, resonator_pinned[k].speed, resonator_pinned[k].noise);
        got = resonator_heard(&c);
        if (got != resonator_pinned[k].hash)
            printf("  %s: 0x%08X\n", resonator_pinned[k].what, got);
        check(resonator_pinned[k].what, got == resonator_pinned[k].hash);
    }

    /* c. a voice that is not the one before: OP5 takes OP2. OP4, before it, plays the same saw and is not taken */
    c = resonator(1, DRONE_STRING_VOICE, 127, 0, 0);
    c.voice[DRONE_STRING_VOICE - 1u] = c.voice[1];
    c.voice[1].on = 0;
    drone_init(&engine);
    render(&c, SECOND / 2);
    check("OP5 takes OP2, a still bow: silent while OP2 is, though OP4 before it plays", silent(SECOND / 2));
    c.voice[1].on = 1;
    render(&c, SECOND);
    check("OP2 plays: OP5's string rings", peak(SECOND) > 100000);

    /* d. SOURCE at the voice's own number, or past the last voice: its own loop, SELF */
    c = resonator(0, DRONE_STRING_VOICE, 64, 64, 0);
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_COMB] = 64;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_CUTOFF] = 80;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_RESONANCE] = 64;
    taken = resonator_heard(&c);                /* it takes OP1 */
    c.voice[DRONE_STRING_VOICE].loop_source = DRONE_LOOP_SELF;
    self = resonator_heard(&c);
    c.voice[DRONE_STRING_VOICE].loop_source = DRONE_STRING_VOICE + 1u;
    check("SOURCE at the BOW's own number: its own loop, SELF's samples", resonator_heard(&c) == self && self != taken);
    c.voice[DRONE_STRING_VOICE].loop_source = DRONE_VOICES + 1u;
    check("SOURCE past the last voice: SELF's samples", resonator_heard(&c) == self);

    /* e. a voice as SOURCE: FEEDBACK 0 lets nothing in; the comb and the low-pass shape it; all of it at the top stays within a full sample */
    c = resonator(0, DRONE_STRING_VOICE, 0, 0, 0);
    drone_init(&engine);
    render(&c, SECOND / 2);
    check("a voice as SOURCE, FEEDBACK 0, a still bow: nothing comes in, silence", silent(SECOND / 2));
    c = resonator(0, DRONE_STRING_VOICE, 96, 0, 0);
    taken = resonator_heard(&c);
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_COMB] = 64;      /* at 20 Hz: a line of 2200 frames, longer than a call, so the comb must keep it from one call to the next */
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_COMB_FREQ] = 0;
    check("a voice as SOURCE through COMB 64 at 20 Hz: another sound", resonator_heard(&c) != taken);
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_COMB] = 0;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_CUTOFF] = 60;
    check("a voice as SOURCE through CUTOFF 60: another sound", resonator_heard(&c) != taken);
    c = resonator(0, DRONE_STRING_VOICE, 127, 64, 0);
    c.voice[0].param[DRONE_LEVEL] = 127;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_COMB] = 127;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_COMB_FREQ] = 64;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_CUTOFF] = 40;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_RESONANCE] = 127;
    drone_init(&engine);
    range_ok = 1;
    render_string(&c, 0, 2 * SECOND);
    loud = string_peak(0, 2 * SECOND);
    check("a voice as SOURCE, FEEDBACK, COMB and RESONANCE at the top: every sample within a full sample", range_ok && loud <= 32767 && loud > 1000);

    /* f. the string's voice with no string (a saw): SOURCE does nothing, SELF's samples */
    c = plain();
    c.voice[0].on = 1;
    c.voice[DRONE_STRING_VOICE] = c.voice[0];
    PITCH(c, DRONE_STRING_VOICE) = 42;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_FEEDBACK] = 127;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_CUTOFF] = 127;
    drone_init(&engine);
    self = heard(&c, 120, DRONE_BLOCK_FRAMES, 2166136261u);
    c.voice[DRONE_STRING_VOICE].loop_source = 1;
    drone_init(&engine);
    check("a voice with no string and a SOURCE: SELF's samples, it takes nothing", heard(&c, 120, DRONE_BLOCK_FRAMES, 2166136261u) == self);

    /* h. a change of SOURCE starts the loop clear: SELF, OP1, OP3, then SELF again, side by side with a twin whose loop is cleared by hand at each change */
    c = resonator(0, DRONE_STRING_VOICE, 96, 64, 0);
    c.voice[2] = c.voice[0];
    PITCH(c, 2) = 25;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_COMB] = 100;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_CUTOFF] = 60;
    c.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_RESONANCE] = 64;
    drone_init(&engine);
    drone_init(&twin);
    for (call = 0, same = 1; call < 4u * 60u; call++) {
        if (!(call % 60u)) {
            static const uint8_t sources[4] = { DRONE_LOOP_SELF, 1, 3, DRONE_LOOP_SELF };
            c.voice[DRONE_STRING_VOICE].loop_source = sources[call / 60u];
            if (call)
                loop_cleared(&bow_string(&twin)->loop);
        }
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &c, twin_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(out, twin_out, sizeof out);
    }
    check("a change of SOURCE (SELF to a voice, a voice to another, a voice to SELF) starts the loop's ring, comb and low-pass clear", same);
}

/* ---- what the BOW takes of a voice is by that voice's GAIN (Kevin, 2026-12-03: "op4 should influence the input volume"), and not by its mute, its duck or its pan ---- */
static double taken_rms(const drone_controls_t *c)      /* the string's sound after 3 s, a second of it */
{
    double sum = 0;
    uint32_t call, i;
    drone_init(&engine);
    for (call = 0; call < CALLS(4); call++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES && call >= CALLS(3); i++)
            sum += (double)engine.voice[DRONE_STRING_VOICE].sent[i] * engine.voice[DRONE_STRING_VOICE].sent[i];
    }
    return sqrt(sum / (CALLS(1) * (double)DRONE_BLOCK_FRAMES));
}
static void source_gain_tests(void)
{
    static const struct { uint8_t place, quiet; double db; } at[] = { { 96, 0, -12.2 }, { 64, 0, -24.8 }, { 158, 1, 12.2 }, { DRONE_FADER_TOP, 1, 24.0 } };
    drone_controls_t c = resonator(0, DRONE_STRING_VOICE, 127, 0, 0), t;
    double unity[2];
    uint32_t n, call, same, ducked = 0;

    c.voice[0].level_log = 1;
    unity[0] = taken_rms(&c);
    c.voice[0].block[2].param[0] = 6;           /* a quiet voice: the boost bends nothing */
    unity[1] = taken_rms(&c);
    for (n = 0; n < sizeof at / sizeof at[0]; n++) {
        double db;
        c.voice[0].block[2].param[0] = at[n].quiet ? 6 : 127;
        c.voice[0].param[DRONE_LEVEL] = at[n].place;
        db = 20.0 * log10(taken_rms(&c) / unity[at[n].quiet]);
        printf("the BOW takes OP1 at GAIN %u: the string %.1f dB from the one at 0 dB\n", at[n].place, db);
        check("the BOW's SOURCE follows the GAIN of the voice it takes, under 0 dB and over it", fabs(db - at[n].db) < 1.6);     /* the string's lines are whole samples: a small push is rounded */
    }
    c.voice[0].block[2].param[0] = 127;
    c.voice[0].param[DRONE_LEVEL] = 0;
    check("the SOURCE's GAIN at OFF: nothing pushes the string", taken_rms(&c) == 0.0);

    c.voice[0].param[DRONE_LEVEL] = DRONE_FADER_TOP;        /* the most that can go in */
    range_ok = 1;
    drone_init(&engine);
    render_string(&c, 0, 4 * SECOND);
    check("a full-level voice at GAIN +24 dB, FEEDBACK 127: the string stays within a full sample", range_ok && string_peak(0, 4 * SECOND) <= 32767);

    c.voice[0].param[DRONE_LEVEL] = 96;         /* the mute, a duck and the pan change nothing of what the BOW takes */
    t = c;
    t.voice[0].muted = 0;
    t.voice[0].pan = -64;
    t.voice[0].duck = t.duck[DRONE_DUCK_DEPTH] = 127;
    drone_init(&engine);
    drone_init(&twin);
    for (call = 0, same = 1; call < CALLS(1); call++) {
        t.kick.hits += call % 40u == 39u;
        t.kick.muted = c.kick.muted = 1;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &t, twin_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(engine.voice[DRONE_STRING_VOICE].sent, twin.voice[DRONE_STRING_VOICE].sent, sizeof engine.voice[0].sent);
        ducked |= twin.duck.e;
    }
    check("the SOURCE muted, or heard with a duck and a pan: the BOW's samples are the same", same && ducked);

    t = c;                                      /* an LFO on the GAIN: from 64, a full output all the time, to 0 dB */
    t.voice[0].param[DRONE_LEVEL] = 64;
    cable(t.voice[0].banked_mod[DRONE_BANKED_LEVEL], KNOB_FROM_LFO + 0, 100);
    t.bank[0][DRONE_BANK_OFFSET] = 2 * DRONE_BANK_OFFSET_ZERO;
    check("an LFO on the SOURCE's GAIN moves what the BOW takes", fabs(20.0 * log10(taken_rms(&t) / unity[0])) < 0.2);

    c.voice[0].param[DRONE_LEVEL] = 127;        /* a GAIN that goes from 0 dB to OFF in one click glides over the call */
    t = c;
    drone_init(&engine);
    drone_init(&twin);
    calls_of(&engine, &c, 60);
    calls_of(&twin, &t, 60);
    t.voice[0].param[DRONE_LEVEL] = 0;
    calls_of(&engine, &c, 1);
    calls_of(&twin, &t, 1);
    check("the SOURCE's GAIN from 0 dB to OFF: the sound goes down over the call, with no cut",
          abs(engine.voice[0].sent[0] - twin.voice[0].sent[0]) <= abs(engine.voice[0].sent[0]) / 100 + 1 && abs(twin.voice[0].sent[DRONE_BLOCK_FRAMES - 1u]) <= 8
          && abs(engine.voice[0].sent[0]) > 1000);
}

/* ---- the string's voice (DRONE_STRING_VOICE, OP5) as a BOW: its sound pinned from the engine at 542eca8, where each voice had a string of its own. The one string
 * of the engine now must give the same samples. Each case from a new engine, a call of 256 frames at a time, its controls changed at the calls given ---- */
static const struct { uint32_t calls, hash; int32_t loud; const char *what; } string_voice_pinned[] = {
    { 300, 0x6636B8F1u, 4120064, "the bow moving with its start values" },
    { 300, 0xB3438675u, 1668096, "SPEED 0, the bow from the air (PRESS 0) lands at call 60 (PRESS 64)" },
    { 300, 0x3AD11C09u, 3869952, "its own loop (SELF): FEEDBACK 64, COMB 60, CUTOFF 80" },
    { 300, 0x19AB7521u, 711424, "SOURCE OP2, a muted saw at 0 dB, FEEDBACK 80, a still bow" },
    { 300, 0x19AB7521u, 711424, "the same, OP2 muted" },
    { 300, 0xC31B1EE9u, 285952, "the NOISE into its SOUND, a still bow" },
    { 400, 0x7C04D199u, 4120064, "muted at call 100 (it rests), unmuted at call 250" },
    { 330, 0x3BC52575u, 4120064, "STOP at call 100, PLAY at call 130" },
};
static drone_controls_t string_voice_case(uint32_t k, uint32_t call)       /* case k's controls at that call */
{
    drone_controls_t c = k == 3u || k == 4u ? resonator(1, DRONE_STRING_VOICE, 80, 0, 0) : bowed(42);
    drone_voice_controls_t *bow = &c.voice[DRONE_STRING_VOICE];
    if (k == 1u) {
        bow->string[DRONE_STRING_SPEED] = 0;
        bow->string[DRONE_STRING_PRESS] = call < 60u ? 0 : 64;
    } else if (k == 2u) {
        bow->loop[DRONE_LOOP_FEEDBACK] = 64;
        bow->loop[DRONE_LOOP_COMB] = 60;
        bow->loop[DRONE_LOOP_COMB_FREQ] = drone_loop_spec[DRONE_LOOP_COMB_FREQ].start;
        bow->loop[DRONE_LOOP_CUTOFF] = 80;
    } else if (k == 4u) {
        c.voice[1].muted = 1;
    } else if (k == 5u) {
        bow->string[DRONE_STRING_SPEED] = 0;
        c.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
        c.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 11;
        bow->dis[DRONE_DIS_NOISE] = 127;
        bow->dis_to[DRONE_DIS_NOISE] = DRONE_TO_SOUND;
    } else if (k == 6u) {
        bow->param[DRONE_FADE] = 96;
        bow->muted = call >= 100u && call < 250u;
    } else if (k == 7u) {
        c.stopped = call >= 100u && call < 130u;
    }
    return c;
}
static void string_voice_tests(void)
{
    uint32_t k, call, i, b;
    for (k = 0; k < sizeof string_voice_pinned / sizeof string_voice_pinned[0]; k++) {
        uint32_t hash = 2166136261u;
        int32_t loud = 0;
        int rested = 1;
        drone_init(&engine);
        for (call = 0; call < string_voice_pinned[k].calls; call++) {
            drone_controls_t c = string_voice_case(k, call);
            render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
            for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++) {
                loud = abs(out[i]) > loud ? abs(out[i]) : loud;
                for (b = 0; b < 32u; b += 8u)
                    hash = (hash ^ ((uint32_t)out[i] >> b & 255u)) * 16777619u;
            }
            if (k == 6u && call == 249u)        /* muted long enough: it rests */
                rested = !engine.voice[DRONE_STRING_VOICE].moving && engine.voice[DRONE_STRING_VOICE].level_q16 == 0;
        }
        printf("string voice, %s: 0x%08X, peak %d\n", string_voice_pinned[k].what, hash, loud);
        check(string_voice_pinned[k].what, hash == string_voice_pinned[k].hash && loud == string_voice_pinned[k].loud && loud > 100000 && rested);
    }

    /* a STRING block in another voice's chain plays nothing: alone, silence; after a saw, it lets the saw through, and a SOURCE there takes nothing */
    for (k = 0; k < DRONE_STRING_VOICE; k++) {
        drone_controls_t c = bowed(42), other;
        uint32_t through, with_string;
        c.voice[k] = c.voice[DRONE_STRING_VOICE];
        memset(&c.voice[DRONE_STRING_VOICE], 0, sizeof c.voice[0]);
        c.voice[k].block[FILTER].type = DRONE_BLOCK_NONE;
        drone_init(&engine);
        render(&c, SECOND / 2);
        check("a STRING block alone in the chain of OP1 to OP4: silence, every sample", silent(SECOND / 2));
        other = plain();                        /* the voice a saw, then the STRING block, then its level; another voice a saw at level 0 that it could take */
        other.voice[k] = other.voice[0];
        other.voice[k].on = 1;
        other.voice[(k + 1u) % DRONE_STRING_VOICE] = other.voice[0];
        other.voice[(k + 1u) % DRONE_STRING_VOICE].on = 1;
        other.voice[(k + 1u) % DRONE_STRING_VOICE].param[DRONE_LEVEL] = 0;
        PITCH(other, (k + 1u) % DRONE_STRING_VOICE) = 30;
        other.voice[k].block[AMP] = other.voice[k].block[FILTER];
        other.voice[k].block[FILTER].type = DRONE_BLOCK_NONE;
        drone_init(&engine);
        through = heard(&other, 120, DRONE_BLOCK_FRAMES, 2166136261u);
        string_start(&other.voice[k]);
        other.voice[k].block[FILTER] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_STRING, .param = { 42, 64 } };
        drone_init(&engine);
        with_string = heard(&other, 120, DRONE_BLOCK_FRAMES, 2166136261u);
        check("a STRING block after a saw on OP1 to OP4: the saw goes through it as it is", with_string == through);
        other.voice[k].loop_source = (uint8_t)((k + 1u) % DRONE_STRING_VOICE + 1u);
        other.voice[k].loop[DRONE_LOOP_FEEDBACK] = 127;
        other.voice[k].loop[DRONE_LOOP_CUTOFF] = 127;
        drone_init(&engine);
        check("... and with a SOURCE (another voice, FEEDBACK 127) there, the same samples: it takes nothing",
              heard(&other, 120, DRONE_BLOCK_FRAMES, 2166136261u) == through);
    }

    printf("sizeof(drone_t): %u bytes\n", (unsigned)sizeof(drone_t));
    check("the engine has one string, not one in each voice, two howls (21.8 KB) and two sides' rooms (10 KB each, METAL's call in them), thirteen sequencers each with two lists of 64 hits (the one it plays and its spare): under 245,000 bytes",
          sizeof(drone_t) < 245000u);
}

/* what a bank LFO keeps from a call to the next (its pattern's cells, a free one's move a frame): after a change of each value it comes from,
 * by its knob or by a cable, the next call has it as worked out anew; drone_init clears it */
static void bank_kept_call(drone_controls_t *c, const char *what, uint32_t lfo)
{
    int32_t was[KNOB_FROM_END] = { 0 }, rate_q8;
    uint8_t value[DRONE_BANK_NPARAM];
    uint32_t n, cells, cell, pattern = 0, pattern_of = engine.bank.lfo[lfo].pattern_of, rate_of = engine.bank.lfo[lfo].rate_of;
    char name[160];
    for (n = 0; n < DRONE_BANK_LFOS; n++)
        was[KNOB_FROM_LFO + n] = engine.bank.lfo[n].out;
    rate_q8 = drone_bank_values(value, c->bank[lfo], c->bank_mod[lfo], was);
    drone_bank_ask(&engine.bank.view);
    render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
    cells = drone_bank_cells(value);
    for (cell = 0; cell < cells; cell++)
        pattern |= (uint32_t)(drone_bank_cell(lfo, value, cell) != DRONE_BANK_EMPTY) << cell;
    snprintf(name, sizeof name, "%s: the LFO's values are the ones the engine took", what);
    check(name, !memcmp(value, engine.bank.view.value[lfo], sizeof value));
    snprintf(name, sizeof name, "%s: what it keeps changed, and it is its pattern's cells and its move as worked out anew", what);
    check(name, (engine.bank.lfo[lfo].pattern_of != pattern_of || engine.bank.lfo[lfo].rate_of != rate_of)
          && engine.bank.lfo[lfo].pattern_of == drone_bank_pattern_key(value) && engine.bank.lfo[lfo].pattern == pattern
          && engine.bank.lfo[lfo].rate_of == (uint32_t)rate_q8 + 1u && engine.bank.lfo[lfo].rate_move == drone_step_q8(rate_q8) >> 9);
}
static void bank_kept_tests(void)
{
    static const struct { uint8_t param, cable; const char *name; } kept_from[] = {
        { DRONE_BANK_STEPS, DRONE_BANK_TO_STEPS, "STEPS" }, { DRONE_BANK_TRIGS, DRONE_BANK_TO_TRIGS, "TRIGS" }, { DRONE_BANK_PAD, DRONE_BANK_TO_PAD, "PAD" },
        { DRONE_BANK_RAND, DRONE_BANK_TO_RAND, "RAND" }, { DRONE_BANK_SHIFT, DRONE_BANK_TO_SHIFT, "SHIFT" }, { DRONE_BANK_RATE, DRONE_BANK_TO_RATE, "RATE" },
    };
    drone_controls_t c = banked();
    uint32_t k, n, lfo = 0, all_clear = 1;
    char name[80];
    bank_steady(&c);                            /* BANK_UP: a cable from it at full output, steady */
    c.bank[lfo][DRONE_BANK_STEPS] = 8;
    c.bank[lfo][DRONE_BANK_TRIGS] = 3;
    c.bank[lfo][DRONE_BANK_PAD] = 2;
    c.bank[lfo][DRONE_BANK_RAND] = 1;
    c.bank[lfo][DRONE_BANK_SHIFT] = 1;
    c.bank[lfo][DRONE_BANK_RATE] = 100;
    drone_init(&engine);
    bank_calls(&c, 4);
    for (k = 0; k < sizeof kept_from / sizeof kept_from[0]; k++) {
        c.bank[lfo][kept_from[k].param]++;     /* the knob a step up */
        snprintf(name, sizeof name, "its knob %s", kept_from[k].name);
        bank_kept_call(&c, name, lfo);
        bank_calls(&c, 3);
    }
    for (k = 0; k < sizeof kept_from / sizeof kept_from[0]; k++) {
        cable(c.bank_mod[lfo][kept_from[k].cable], KNOB_FROM_LFO + BANK_UP, 25);     /* a cable onto it: 2 steps or more up */
        snprintf(name, sizeof name, "a cable onto %s", kept_from[k].name);
        bank_kept_call(&c, name, lfo);
        bank_calls(&c, 3);
    }
    check("what an LFO keeps is there before drone_init (the test of its clearing is not empty)", engine.bank.lfo[lfo].pattern_of && engine.bank.lfo[lfo].rate_of);
    drone_init(&engine);
    for (n = 0; n < DRONE_BANK_LFOS; n++)
        all_clear &= !engine.bank.lfo[n].pattern_of && !engine.bank.lfo[n].pattern && !engine.bank.lfo[n].rate_of && !engine.bank.lfo[n].rate_move;
    check("drone_init clears what each LFO keeps", all_clear);
}

/* ---- the HOWL: a feedback effect on a voice, after its GAIN ---- */
static void howl_start(drone_voice_controls_t *voice, uint32_t mix)     /* its seven values at their start, MIX at `mix` */
{
    uint32_t k;
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        voice->howl[k] = drone_howl_spec[k].start;
    voice->howl[DRONE_HOWL_MIX] = (uint8_t)mix;
}
static drone_controls_t howled(uint32_t mix)    /* deep()'s soft wave (41 Hz, at 0 dB), with a howl at its start but its MIX */
{
    drone_controls_t c = deep();
    howl_start(&c.voice[0], mix);
    return c;
}
/* a call of the engine, and the largest step from one frame to the next of the mix's left side, from the frame before the call */
static int32_t howl_was;
static int32_t howl_jump_call(const drone_controls_t *c)
{
    int32_t jump = 0;
    uint32_t i;
    render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
    for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
        jump = abs(engine.side[0].mix[2u * i] - howl_was) > jump ? abs(engine.side[0].mix[2u * i] - howl_was) : jump;
        howl_was = engine.side[0].mix[2u * i];
    }
    return jump;
}
static int32_t howl_mix_peak;                   /* the most of the mix, left or right, in the last howl_calls */
static double howl_mix_rms;
static void howl_calls(drone_t *e, const drone_controls_t *c, uint32_t calls)
{
    uint32_t n, i;
    double sum = 0;
    howl_mix_peak = 0;
    for (n = 0; n < calls; n++) {
        render_bent(e, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++) {
            howl_mix_peak = abs(e->side[0].mix[i]) > howl_mix_peak ? abs(e->side[0].mix[i]) : howl_mix_peak;
            sum += (double)e->side[0].mix[i] * e->side[0].mix[i];
        }
    }
    howl_mix_rms = sqrt(sum / (2.0 * calls * DRONE_BLOCK_FRAMES));
}
/* the howl's own part: `calls` calls of the engine with `c`, and of the twin with the same but MIX 0 (the voice alone), the mix's difference: howl_part_peak, howl_part_rms. MIX adds the howl
 * over the voice, so what the howl gives is what is heard less the voice. howl_mix_peak and howl_mix_rms are the whole mix's, as in howl_calls. Both engines are cleared by the caller */
static int32_t howl_part_peak;
static double howl_part_rms;
static void howl_part_calls(const drone_controls_t *c, uint32_t calls)
{
    drone_controls_t voice_c = *c;
    uint32_t n, i;
    double sum = 0, whole = 0;
    voice_c.voice[0].howl[DRONE_HOWL_MIX] = 0;
    howl_mix_peak = howl_part_peak = 0;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &voice_c, twin_out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++) {
            int32_t part = engine.side[0].mix[i] - twin.side[0].mix[i];
            howl_mix_peak = abs(engine.side[0].mix[i]) > howl_mix_peak ? abs(engine.side[0].mix[i]) : howl_mix_peak;
            howl_part_peak = abs(part) > howl_part_peak ? abs(part) : howl_part_peak;
            sum += (double)part * part;
            whole += (double)engine.side[0].mix[i] * engine.side[0].mix[i];
        }
    }
    howl_part_rms = sqrt(sum / (2.0 * calls * DRONE_BLOCK_FRAMES));
    howl_mix_rms = sqrt(whole / (2.0 * calls * DRONE_BLOCK_FRAMES));
}
static void howl_part_into_mono(const drone_controls_t *c, uint32_t frames)   /* the howl's part of the mix's left side (howl_part_calls), `frames` of it, into mono[] */
{
    drone_controls_t voice_c = *c;
    uint32_t at, i;
    voice_c.voice[0].howl[DRONE_HOWL_MIX] = 0;
    for (at = 0; at < frames; at += DRONE_BLOCK_FRAMES) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &voice_c, twin_out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
            mono[at + i] = engine.side[0].mix[2u * i] - twin.side[0].mix[2u * i];
    }
}
/* the engine and the twin, `calls` calls, each with its own controls: 1 when every call gave the same samples, the mix, the sends and each voice's `sent`, to the bit */
static int howl_twins_same(const drone_controls_t *c, const drone_controls_t *twin_c, uint32_t calls)
{
    uint32_t n, v;
    int same = 1;
    for (n = 0; n < calls; n++) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, twin_c, twin_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(out, twin_out, sizeof out) && !memcmp(engine.side[0].mix, twin.side[0].mix, sizeof engine.side[0].mix) && !memcmp(engine.side[0].send, twin.side[0].send, sizeof engine.side[0].send)
                && !memcmp(engine.side[0].send_reverb, twin.side[0].send_reverb, sizeof engine.side[0].send_reverb);
        for (v = 0; v < DRONE_VOICES; v++)
            same &= !memcmp(engine.voice[v].sent, twin.voice[v].sent, sizeof engine.voice[v].sent);
    }
    return same;
}
/* the lag, near `want` frames (4/5 of it to 5/4), at which the mix's left side over `n` frames from `from` in mono[] is most like itself: the least sum of the differences */
static uint32_t howl_repeats_after(uint32_t from, uint32_t n, uint32_t want)
{
    uint32_t lag, i, best = 0;
    double least = -1;
    for (lag = want * 4u / 5u; lag <= want * 5u / 4u; lag++) {
        double sum = 0;
        for (i = from; i < from + n; i++)
            sum += fabs((double)mono[i] - mono[i + lag]);
        if (least < 0 || sum < least)
            least = sum, best = lag;
    }
    return best;
}
static void howl_into_mono(const drone_controls_t *c, uint32_t frames)    /* the mix's left side, `frames` of it, into mono[] */
{
    uint32_t at, i;
    for (at = 0; at < frames; at += DRONE_BLOCK_FRAMES) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
            mono[at + i] = engine.side[0].mix[2u * i];
    }
}
/* the howl's LFO: a triangle on its CUTOFF, SPEED (the bank LFOs' law) and AMOUNT (0: none, up to an octave each way). Macro Craft's alone for now: the panel and the save
 * have no place for it, so a voice of the FM-1 has it at 0 */
static int32_t howl_g_now(void)                 /* the low-pass's coefficient of OP1's howl, where its glide is */
{
    return drone_howl_of(&engine, 0)->g.now >> 15;
}
static void howl_lfo_tests(void)
{
    drone_controls_t c = howled(127), off;
    int32_t still = 0, moved = 0, g, low = 1 << 30, high = 0, was = 0, rising = 0;
    uint32_t n, peaks = 0, first = 0, last = 0, frames_a_cycle;
    int same;
    c.voice[0].howl[DRONE_HOWL_RESONANCE] = 60;
    off = c;
    check("the howl's LFO starts with no AMOUNT", drone_howl_lfo_spec[DRONE_HOWL_LFO_AMOUNT].start == 0 && drone_howl_lfo_spec[DRONE_HOWL_LFO_SPEED].top == 127);
    c.voice[0].howl_lfo[DRONE_HOWL_LFO_SPEED] = 100;
    drone_init(&engine);
    drone_init(&twin);
    check("with no AMOUNT the howl is as with no LFO, at any SPEED, to the bit", howl_twins_same(&c, &off, 600));
    c.voice[0].howl_lfo[DRONE_HOWL_LFO_AMOUNT] = 40;
    drone_init(&engine);
    drone_init(&twin);
    check("with an AMOUNT it is heard", !howl_twins_same(&c, &off, 600));
    /* the cutoff goes up and down an octave at the top AMOUNT: its coefficient between the one 15 steps under CUTOFF and the one 15 steps over */
    c.voice[0].howl_lfo[DRONE_HOWL_LFO_AMOUNT] = 127;
    c.voice[0].howl_lfo[DRONE_HOWL_LFO_SPEED] = 64;
    drone_init(&engine);
    for (n = 0; n < 1200u; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        g = howl_g_now();
        low = g < low ? g : low, high = g > high ? g : high;
        if (n && g < was && rising) {           /* a top of the triangle */
            first = peaks++ ? first : n;
            last = n;
        }
        rising = g > was, was = g;
    }
    printf("    howl LFO: the low-pass's coefficient %d .. %d (CUTOFF 100 -15: %d, +15: %d), %u tops\n", low, high, drone_howl_g(85), drone_howl_g(115), peaks);
    check("an octave down and up at the top AMOUNT", abs(low - drone_howl_g(85)) * 50 < drone_howl_g(85) && abs(high - drone_howl_g(115)) * 50 < drone_howl_g(115));
    /* its cycle is the bank LFOs' at that SPEED: 2^32 / the phase's step a frame */
    frames_a_cycle = (uint32_t)(4294967296.0 / (drone_step_q8(64 * 256) >> 9));
    printf("    howl LFO: a cycle of %u calls, %u frames wanted\n", peaks > 1u ? (last - first) / (peaks - 1u) : 0u, frames_a_cycle);
    check("the cycle is SPEED's, as the bank LFOs'", peaks > 2u && abs((int32_t)((last - first) * DRONE_BLOCK_FRAMES / (peaks - 1u)) - (int32_t)frames_a_cycle) <= 2 * (int32_t)DRONE_BLOCK_FRAMES);
    /* no click: the largest step from a frame to the next is no more than with the cutoff still, by much, at a fast SPEED */
    c.voice[0].howl_lfo[DRONE_HOWL_LFO_SPEED] = 110;
    off.voice[0].howl[DRONE_HOWL_FEEDBACK] = c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 110;
    off.voice[0].howl[DRONE_HOWL_CUTOFF] = 115;     /* the still one at the LFO's top: the brightest it goes */
    drone_init(&engine);
    for (n = 0; n < 800u; n++) {
        int32_t jump = howl_jump_call(&off);
        still = n > 200u && jump > still ? jump : still;
    }
    drone_init(&engine);
    for (n = 0; n < 800u; n++) {
        int32_t jump = howl_jump_call(&c);
        moved = n > 200u && jump > moved ? jump : moved;
    }
    printf("    howl LFO: largest step %d, with the cutoff still at its top %d\n", moved, still);
    check("the LFO makes no click", moved < 3 * still);
    /* never over a full sample with all at the top */
    for (n = 0; n < DRONE_HOWL_NPARAM; n++)
        c.voice[0].howl[n] = n == DRONE_HOWL_PITCH ? DRONE_HOWL_PITCH_MIDDLE : (uint8_t)drone_howl_spec[n].top;
    drone_init(&engine);
    drone_init(&twin);
    howl_part_calls(&c, 600);
    same = howl_part_peak <= 32767;
    check("with its LFO at the top too, the howl is never over a full sample", same);
}
/* the howl's compressor (howl_comp, the master's four values): on what the howl gives after its line, before MIX. Macro Craft's for now: the panel and the save have no
 * place for it, so a voice of the FM-1 has it at 0 */
static double view_like_threshold_db(uint32_t threshold) { return (127.0 - threshold) * 6.0206 / 16.0; }   /* 1/16 of 6 dB a step, the law's */
static double howl_comp_heard(void)             /* the peak of the howl's part of the mix in the last howl_part_calls, as it gives it: before OP1's pan */
{
    return (double)howl_part_peak * 32768.0 / (double)(engine.voice[0].out.left.now >> 15);
}
static void howl_comp_tests(void)
{
    drone_controls_t c = howled(127), off;
    int32_t still, jump;
    uint32_t n;
    double free_peak, held_peak, want, free_rms;
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 120;         /* it sings by itself, loud */
    off = c;
    c.voice[0].howl_comp[DRONE_COMP_THRESHOLD] = 40;
    c.voice[0].howl_comp[DRONE_COMP_RELEASE] = 127;
    drone_init(&engine);
    drone_init(&twin);
    check("the howl's compressor at RATIO 0 and GAIN 0 is as with none, at any THRESHOLD and RELEASE, to the bit", howl_twins_same(&c, &off, 400));

    /* a limiter: RATIO 127 at -12 dB (THRESHOLD 95) holds the howl there, within 1 dB */
    drone_init(&engine);
    drone_init(&twin);
    howl_part_calls(&off, 400);
    howl_part_calls(&off, 200);
    free_peak = howl_comp_heard();
    c = off;
    c.voice[0].howl_comp[DRONE_COMP_THRESHOLD] = 95;
    c.voice[0].howl_comp[DRONE_COMP_RATIO] = 127;
    c.voice[0].howl_comp[DRONE_COMP_RELEASE] = 64;
    drone_init(&engine);
    drone_init(&twin);
    howl_part_calls(&c, 400);
    howl_part_calls(&c, 200);
    held_peak = howl_comp_heard();
    want = 32768.0 * pow(10.0, -(double)view_like_threshold_db(95) / 20.0);
    printf("    howl compressor: peak with none %.0f, with a limiter at -%.1f dB %.0f (want %.0f)\n", free_peak, view_like_threshold_db(95), held_peak, want);
    check("a limiter holds the howl at its THRESHOLD, within 1 dB", free_peak > 1.5 * want && fabs(20.0 * log10(held_peak / want)) < 1.0);

    /* GAIN makes it louder by its dB: 16 is 3.0 dB, 2^(16 * 129 / 4096) times */
    c = howled(127);
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 0;
    off = c;
    drone_init(&engine);
    drone_init(&twin);
    howl_part_calls(&off, 200);
    howl_part_calls(&off, 200);
    free_rms = howl_part_rms;
    c.voice[0].howl_comp[DRONE_COMP_GAIN] = 16;
    drone_init(&engine);
    drone_init(&twin);
    howl_part_calls(&c, 200);
    howl_part_calls(&c, 200);
    want = pow(2.0, 16.0 * 129.0 / 4096.0);
    printf("    howl compressor: GAIN 16, %.4f times louder (want %.4f)\n", howl_part_rms / free_rms, want);
    check("GAIN makes the howl louder by its dB", fabs(howl_part_rms / free_rms / want - 1.0) < 0.01);

    /* no click: RATIO from 0 to 127 and back every 50 calls, at -25 dB, and MIX out and in under it; then MIX at OFF gives the howl back */
    c = howled(127);
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 120;
    c.voice[0].howl_comp[DRONE_COMP_THRESHOLD] = 60;
    c.voice[0].howl_comp[DRONE_COMP_RELEASE] = 64;
    drone_init(&engine);
    howl_was = 0;
    for (n = 0, still = 0; n < 400u; n++) {
        jump = howl_jump_call(&c);
        still = n > 200u && jump > still ? jump : still;
    }
    for (n = 0, jump = 0; n < 800u; n++) {
        int32_t now;
        c.voice[0].howl_comp[DRONE_COMP_RATIO] = (uint8_t)((n / 50u) & 1u ? 0 : 127);
        now = howl_jump_call(&c);
        jump = now > jump ? now : jump;
    }
    printf("    howl compressor: RATIO 0 to 127 and back, the largest step %d, still %d\n", (int)jump, (int)still);
    check("the compressor coming in and going out makes no click", still > 0 && jump <= 3 * still);
    c.voice[0].howl_comp[DRONE_COMP_RATIO] = 127;
    for (n = 0, jump = 0; n < 800u; n++) {
        int32_t now;
        c.voice[0].howl[DRONE_HOWL_MIX] = (uint8_t)((n / 50u) & 1u ? 0 : 127);
        now = howl_jump_call(&c);
        jump = n > 10u && now > jump ? now : jump;
    }
    printf("    howl compressor: MIX in and out under a limiter at -25 dB, the largest step %d, still %d\n", (int)jump, (int)still);
    check("MIX in and out under the compressor makes no click", jump <= 3 * still);
    c.voice[0].howl[DRONE_HOWL_MIX] = 0;
    for (n = 0; n < 20u; n++)
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    check("MIX at OFF gives the howl back, the compressor working or not", !drone_howl_has(&engine, 0));

    /* never over a full sample with its GAIN at the top and all the howl's values at theirs */
    for (n = 0; n < DRONE_HOWL_NPARAM; n++)
        c.voice[0].howl[n] = n == DRONE_HOWL_PITCH ? DRONE_HOWL_PITCH_MIDDLE : (uint8_t)drone_howl_spec[n].top;
    c.voice[0].howl_comp[DRONE_COMP_RATIO] = 0;
    c.voice[0].howl_comp[DRONE_COMP_GAIN] = 127;
    drone_init(&engine);
    drone_init(&twin);
    howl_part_calls(&c, 600);
    check("with its GAIN at the top, the howl is never over a full sample", howl_part_peak <= 32767);
}
/* the howl's level follows the voice's: MIX adds the howl over the whole voice (heard = voice + howl * MIX), and the howl is never louder than the voice (drone_out_howled's
 * `tame`): a loop that sings by itself at the soft limit does not bury a quiet voice */
static int32_t tame_heard[2u * SECOND], tame_dry[2u * SECOND];    /* the mix's left side, 2 seconds: with the howl, and with MIX 0 */
static void tame_record(const drone_controls_t *c, int32_t *into)  /* 1 s of warm-up, then 2 s into `into` */
{
    uint32_t at, i;
    drone_init(&engine);
    howl_calls(&engine, c, CALLS(1));
    for (at = 0; at < 2u * SECOND; at += DRONE_BLOCK_FRAMES) {
        render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES && at + i < 2u * SECOND; i++)
            into[at + i] = engine.side[0].mix[2u * i];
    }
}
static double tame_rms(const int32_t *x, uint32_t from, uint32_t to)
{
    double sum = 0;
    uint32_t i;
    for (i = from; i < to; i++)
        sum += (double)x[i] * x[i];
    return sqrt(sum / (to - from));
}
static int32_t tame_peak(const int32_t *x, uint32_t from, uint32_t to)
{
    int32_t peak = 0;
    uint32_t i;
    for (i = from; i < to; i++)
        peak = abs(x[i]) > peak ? abs(x[i]) : peak;
    return peak;
}
static drone_controls_t tame_singing(uint32_t level)    /* the loop sings by itself: FEEDBACK, FOLD and RESONANCE at 127 */
{
    drone_controls_t c = howled(127);
    c.voice[0].param[DRONE_LEVEL] = (uint8_t)level;
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = c.voice[0].howl[DRONE_HOWL_FOLD] = c.voice[0].howl[DRONE_HOWL_RESONANCE] = 127;
    return c;
}
/* e: a loop far over the voice (his OP1: 57 dB) keeps the voice's level, it is not cut to silence: drone_howl_tame on a voice peak of 10 and a loop's of 16000 (64 dB) */
static void howl_tame_far_tests(void)
{
    drone_howl_t h = { 0 };
    uint32_t n, i;
    int32_t gain = 0, want = (int32_t)(10.0 / 16000.0 * 32768.0);   /* the loop at the voice's peak: about 20 in 32768 */
    drone_howl_tame(&h, 25000, 16000, DRONE_COMP_PIECE);           /* it starts from a loud voice, gain one, and must come down to it */
    for (n = 0; n < 2000u; n++) {                                   /* 1.3 s, the glide moved frame by frame as drone_out_howled does */
        drone_howl_tame(&h, 10, 16000, DRONE_COMP_PIECE);
        for (i = 0; i < DRONE_COMP_PIECE; i++)
            gain = DRONE_GLIDE(h.tame);
    }
    printf("    howl tame: a loop 64 dB over the voice: gain %d in 32768, want about %d\n", (int)gain, (int)want);
    check("a loop 64 dB over the voice is kept at the voice's level, not cut to silence", gain * 10 >= want * 8 && gain * 10 <= want * 12);
    for (n = 0; n < 2000u; n++) {        /* 1.3 s: the voice's loudness falls at the release, 20 dB in 150 ms */
        drone_howl_tame(&h, 0, 16000, DRONE_COMP_PIECE);
        for (i = 0; i < DRONE_COMP_PIECE; i++)
            gain = DRONE_GLIDE(h.tame);
    }
    check("a silent voice: a silent howl, once the release has passed", gain == 0);
}
static void howl_tame_tests(void)
{
    drone_controls_t c = tame_singing(127), dry_c = c, quiet;
    const uint32_t half = SECOND, all = 2u * SECOND;
    double dot = 0, dry_sq, heard_sq, share, loud_rms, quiet_rms, loud_dry_rms, quiet_dry_rms;
    int32_t dry_peak, extra = 0, jump, still;
    uint32_t i, level, n;
    dry_c.voice[0].howl[DRONE_HOWL_MIX] = 0;
    tame_record(&c, tame_heard);
    tame_record(&dry_c, tame_dry);
    /* a: the voice's share of what is heard, by projecting it onto the same voice with MIX 0 */
    for (i = half; i < all; i++)
        dot += (double)tame_heard[i] * tame_dry[i];
    dry_sq = tame_rms(tame_dry, half, all);
    dry_sq *= dry_sq * (all - half);
    heard_sq = tame_rms(tame_heard, half, all);
    heard_sq *= heard_sq * (all - half);
    share = dot * dot / dry_sq / heard_sq;
    printf("    howl tame: the voice's share of a singing loop at MIX 127: %.1f %%\n", share * 100.0);
    check("a singing loop at MIX 127: the voice is at least 40 % of what is heard", share >= 0.40);
    /* c: the howl's part, heard less the voice, is never louder than the voice (1 dB) */
    dry_peak = tame_peak(tame_dry, half, all);
    for (i = half; i < all; i++)
        extra = abs(tame_heard[i] - tame_dry[i]) > extra ? abs(tame_heard[i] - tame_dry[i]) : extra;
    printf("    howl tame: the howl's peak %d, the voice's %d\n", (int)extra, (int)dry_peak);
    check("the howl's part is never louder than the voice, within 1 dB", extra * 100 <= dry_peak * 112);
    /* b: the voice 40 dB quieter: what is heard falls 30 dB at least (the loop was at the soft limit whatever the voice gave) */
    loud_rms = tame_rms(tame_heard, half, all);
    loud_dry_rms = tame_rms(tame_dry, half, all);
    for (level = 127, quiet_dry_rms = loud_dry_rms; level > 0 && quiet_dry_rms > loud_dry_rms * 0.01; level--) {
        quiet = tame_singing(level - 1u);
        quiet.voice[0].howl[DRONE_HOWL_MIX] = 0;
        tame_record(&quiet, tame_dry);
        quiet_dry_rms = tame_rms(tame_dry, half, all);
    }
    quiet = tame_singing(level);
    tame_record(&quiet, tame_heard);
    quiet_rms = tame_rms(tame_heard, half, all);
    printf("    howl tame: GAIN %u, the voice %.1f dB down, heard %.1f dB down\n", (unsigned)level, 20.0 * log10(quiet_dry_rms / loud_dry_rms), 20.0 * log10(quiet_rms / loud_rms));
    check("the voice 40 dB down: the voice is near 40 dB down", quiet_dry_rms < loud_dry_rms * 0.012 && quiet_dry_rms > loud_dry_rms * 0.004);
    check("and what is heard falls 30 dB at least", quiet_rms < loud_rms * 0.0316);
    /* d: no click when MIX turns 0, 127, 0, and when the voice's level jumps 40 dB (the largest step within 3 times the still sound's) */
    c = tame_singing(127);
    drone_init(&engine);
    howl_was = 0;
    for (n = 0, still = 0; n < 400u; n++) {
        jump = howl_jump_call(&c);
        still = n > 200u && jump > still ? jump : still;
    }
    for (n = 0, jump = 0; n < 800u; n++) {
        int32_t now;
        c.voice[0].howl[DRONE_HOWL_MIX] = (uint8_t)((n / 50u) & 1u ? 0 : 127);
        now = howl_jump_call(&c);
        jump = n > 10u && now > jump ? now : jump;
    }
    printf("    howl tame: MIX 0 to 127 and back, the largest step %d, still %d\n", (int)jump, (int)still);
    check("MIX turning 0 to 127 and back under a singing loop makes no click", still > 0 && jump <= 3 * still);
    c.voice[0].howl[DRONE_HOWL_MIX] = 127;
    for (n = 0, jump = 0; n < 800u; n++) {
        int32_t now;
        c.voice[0].param[DRONE_LEVEL] = (uint8_t)((n / 100u) & 1u ? level : 127);
        now = howl_jump_call(&c);
        jump = n > 10u && now > jump ? now : jump;
    }
    printf("    howl tame: the voice's level 40 dB down and up, the largest step %d, still %d\n", (int)jump, (int)still);
    check("the voice's level jumping 40 dB makes no click", jump <= 3 * still);
}
/* a howl's polarity (howl_invert, Kevin's D1, 2026-12-07: "Polarity switch + / -"): 0 is the howl as it was, to the bit; 1 feeds its line back upside down, so that
 * it sings an octave under its PITCH (the wave repeats after two cycles, not after one) with its odd harmonics alone; a flip either way makes no click */
static void howl_invert_tests(void)
{
    static const uint8_t freq[2] = { 36, 45 };
    drone_controls_t c, up;
    uint32_t n, k, want, lag;
    int32_t still, jump;
    double once, twice;

    c = howled(127);
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 110;
    up = c;
    up.voice[0].howl_invert = 1;
    drone_init(&engine);
    drone_init(&twin);
    check("an upside-down howl is heard", !howl_twins_same(&up, &c, 200));

    for (n = 0; n < 2u; n++) {
        double hz = 440.0 * pow(2.0, ((double)freq[n] - 69.0) / 12.0);
        c = howled(127);
        c.voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, freq[n], 64, 0);
        c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 127;
        c.voice[0].howl[DRONE_HOWL_CUTOFF] = 127;
        c.voice[0].howl_invert = 1;
        want = (uint32_t)(RATE / hz + 0.5);
        drone_init(&engine);
        drone_init(&twin);
        howl_part_calls(&c, CALLS(2));
        howl_part_into_mono(&c, SECOND / 4u);
        lag = howl_repeats_after(0, SECOND / 8u, 2u * want);
        for (k = 0, once = 0, twice = 0; k < SECOND / 8u; k++) {        /* a wave that repeats after one cycle would repeat after two as well */
            once += fabs((double)mono[k] - mono[k + want]);
            twice += fabs((double)mono[k] - mono[k + lag]);
        }
        printf("howl upside down at FREQ %u: it repeats after %u frames (two cycles %.1f); the difference after one cycle %.0f, after two %.0f\n", (unsigned)freq[n], (unsigned)lag, 2.0 * RATE / hz, once, twice);
        check("an upside-down howl sings an octave under: it repeats after two cycles of its pitch", fabs((double)lag - 2.0 * RATE / hz) <= 1.0 + 2.0 * RATE / hz * 0.015);
        check("and not after one", once > 4.0 * twice);
    }

    c = howled(127);
    drone_init(&engine);
    howl_was = 0;
    for (k = 0, still = 0; k < 400u; k++) {
        jump = howl_jump_call(&c);
        still = k > 200u && jump > still ? jump : still;
    }
    for (k = 0, jump = 0; k < 800u; k++) {      /* the polarity flipped every 50 calls */
        int32_t now;
        c.voice[0].howl_invert = (uint8_t)((k / 50u) & 1u);
        now = howl_jump_call(&c);
        jump = now > jump ? now : jump;
    }
    printf("howl, its polarity flipped: the largest step %d, still %d\n", (int)jump, (int)still);
    check("a flip of the howl's polarity makes no click", still > 0 && jump <= 3 * still);
}
/* the order of a howl's low-pass and wave folder (howl_low_last, Kevin 2026-12-09: "swap the low pass and the fold in the loop. so i can change it with a knob"): 0 is the howl as it was, low-pass then
 * folder, to the bit (the voices' goldens hold that too); 1 folds the sum first and low-passes after. With no fold the order is no matter; a flip while it sounds stays inside the howl's limits */
static void howl_low_last_tests(void)
{
    drone_controls_t c, last, plain_c;
    uint32_t k, v;
    int32_t still, jump, flip_jump, state = 0;

    howl_was = 0;
    c = howled(127);
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 110;
    c.voice[0].howl[DRONE_HOWL_FOLD] = 100;
    last = c;
    last.voice[0].howl_low_last = 1;
    plain_c = c;
    plain_c.voice[0].howl_low_last = 0;
    drone_init(&engine);
    drone_init(&twin);
    check("the howl with its order 0 is the howl as it was: the same samples as the default, to the bit", howl_twins_same(&plain_c, &c, 300));
    drone_init(&engine);
    drone_init(&twin);
    check("the folder before the low-pass is heard, with the FOLD up", !howl_twins_same(&last, &c, 300));
    c.voice[0].howl[DRONE_HOWL_FOLD] = 0;
    last.voice[0].howl[DRONE_HOWL_FOLD] = 0;
    drone_init(&engine);
    drone_init(&twin);
    check("with the FOLD at 0 the order is no matter: the same samples, to the bit", howl_twins_same(&last, &c, 300));

    /* a flip while it sounds, a smooth loop (a low CUTOFF, a small FOLD) so that a step is a click: the howl's own part (the twin has MIX 0), its largest step from a frame to the next. A switch in
     * the middle of the wave was a step of 50 % of a full sample here; it waits for the low-pass to cross 0, so that it is no larger than the wave's own */
    c.voice[0].howl[DRONE_HOWL_CUTOFF] = 60;
    c.voice[0].howl[DRONE_HOWL_FOLD] = 20;
    plain_c = c;
    plain_c.voice[0].howl[DRONE_HOWL_MIX] = 0;
    drone_init(&engine);
    drone_init(&twin);
    for (k = 0, still = 0, flip_jump = 0; k < 900u; k++) {         /* 300 calls in its order 0, then the order flipped every 50 calls */
        uint32_t i;
        c.voice[0].howl_low_last = k < 300u ? 0u : (uint8_t)(((k - 300u) / 50u) & 1u);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &plain_c, twin_out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            int32_t part = engine.side[0].mix[2u * i] - twin.side[0].mix[2u * i];
            jump = abs(part - howl_was);
            howl_was = part;
            if (k > 100u && k < 300u)
                still = jump > still ? jump : still;
            else if (k >= 300u)
                flip_jump = jump > flip_jump ? jump : flip_jump;
        }
        for (v = 0; v < DRONE_HOWLS; v++) {
            state = abs(engine.howl[v].low) > state ? abs(engine.howl[v].low) : state;
            state = abs(engine.howl[v].band) > state ? abs(engine.howl[v].band) : state;
        }
    }
    printf("howl, its order flipped: the largest step %d, the wave's own %d, the low-pass's largest state %d (100 full samples times 16: %d)\n", (int)flip_jump, (int)still, (int)state, 100 * 32768 * 16);
    check("a flip of the howl's order stays inside the low-pass's states", state < 100 * 32768 * 16);
    check("a flip of the howl's order makes no click: no step over three times the wave's own", still > 0 && flip_jump <= 3 * still);
    c.voice[0].howl_low_last = 1;
    drone_init(&engine);
    render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    check("a howl just taken runs in the order its voice asks for, at once", engine.howl[0].low_last == 1);
}
/* the howl's sound pinned, its low-pass with much RESONANCE and a FOLD, in both orders, with DETUNE and upside down: the hashes of 6aa3319's engine. Its low-pass and RESONANCE's law are
 * functions of their own since GLASS's cable (drone_two_pole, drone_howl_damp; Kevin, 2026-12-21): the howl sounds as it did, to the bit */
static void howl_pin_tests(void)
{
    drone_controls_t c = howled(100);
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 105;
    c.voice[0].howl[DRONE_HOWL_CUTOFF] = 88;
    c.voice[0].howl[DRONE_HOWL_RESONANCE] = 120;
    c.voice[0].howl[DRONE_HOWL_FOLD] = 60;
    c.voice[0].howl[DRONE_HOWL_DETUNE] = 40;
    drone_init(&engine);
    check_pinned("a howl with RESONANCE, FOLD and DETUNE, the low-pass first", heard(&c, CALLS(1), DRONE_BLOCK_FRAMES, 2166136261u), 0x6236385Du);
    check("the pin is of a howl that sounds: the voice has one, and it is loud", engine.howl[0].voice == 0u && abs(engine.howl[0].line[0]) + abs(engine.howl[0].line[100]) > 0);
    c.voice[0].howl_low_last = 1;
    c.voice[0].howl_invert = 1;
    c.voice[0].howl[DRONE_HOWL_RESONANCE] = 127;
    drone_init(&engine);
    check_pinned("the same, the folder first, upside down, RESONANCE at its top", heard(&c, CALLS(1), DRONE_BLOCK_FRAMES, 2166136261u), 0x4A71C9FDu);
}
/* ---- the feedback cable's knobs (Kevin, 2026-12-21: "remove the howl loop, but keep add a phase adjuster to the loop, so i can fine tune it. and the filter and the polarity", then after Draft 49
 * "let me set the feedback filter form wasp, to latter"): its time in 1/16 frame (fb_fine above the whole frames), a filter of the engine's own on what comes back (fb_filter: 0 OFF, then
 * LADDER, MS-20, POLIVOKS, WASP; fb_cutoff, fb_resonance) and its polarity (fb_invert), each with its cables ---- */
static drone_controls_t glassy(void)            /* GLASS's patch by hand (style.h): a triangle, the Wasp, a level, the cable from after the Wasp to before it, 32 frames, LEVEL 50 */
{
    drone_controls_t c = plain();
    uint32_t l;
    c.voice[0].on = 1;
    c.voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_TRIANGLE, 42, 64, 0);
    c.voice[0].block[FILTER] = block_of(DRONE_BLOCK_VCF, DRONE_WASP, 100, 90, 0);
    c.voice[0].block[AMP] = block_of(DRONE_BLOCK_VCA, 0, 110, 0, 0);
    c.voice[0].fb[DRONE_FB_FROM] = FILTER, c.voice[0].fb[DRONE_FB_TO] = FILTER, c.voice[0].fb[DRONE_FB_LEVEL] = 50, c.voice[0].fb[DRONE_FB_TIME] = 16;
    c.voice[0].param[DRONE_LEVEL] = 64, c.voice[0].param[DRONE_FADE] = 127;
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        bank_start(c.bank[l]);
    bank_steady(&c);
    return c;
}
static double fb_brightness(uint32_t n)         /* mono[0 .. n): the energy of its corners (second differences) over its own: higher is brighter */
{
    double steps = 0, energy = 0;
    uint32_t i;
    for (i = 2; i < n; i++) {
        double corner = (double)mono[i] - 2.0 * mono[i - 1] + mono[i - 2];
        steps += corner * corner;
        energy += (double)mono[i] * mono[i];
    }
    return energy > 0 ? steps / energy : 0;
}
/* the cable's filter starts from rest when it comes on from OFF and when its type changes (as a block whose kind changes): with its states left as they were, or anything else, the sound is the
 * same, to the sample */
static int fb_filter_from_rest(uint32_t before, uint32_t after)
{
    drone_controls_t c = glassy();
    uint32_t n, s;
    c.voice[0].fb_filter = (uint8_t)DRONE_FB_FILTER_OF(DRONE_WASP), c.voice[0].fb_cutoff = 50, c.voice[0].fb_resonance = 100;
    drone_init(&engine);
    for (n = 0; n < 100u; n++)
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    c.voice[0].fb_filter = (uint8_t)before;
    render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    twin = engine;
    for (s = 0; s < 4u; s++)
        twin.voice[0].fb_back.filter.state[s] = 5000000 - 3000000 * (int32_t)s;
    c.voice[0].fb_filter = (uint8_t)after;
    return howl_twins_same(&c, &c, 50);     /* the twin's states are other than the engine's: only a rest makes the two the same */
}
static void fb_cable_on_tests(void)
{
    check("the filter from OFF to LADDER starts from rest, whatever its states held", fb_filter_from_rest(DRONE_FB_FILTER_OFF, DRONE_FB_FILTER_OF(DRONE_LADDER)));
    check("from WASP to MS-20, and to POLIVOKS: from rest too", fb_filter_from_rest(DRONE_FB_FILTER_OF(DRONE_WASP), DRONE_FB_FILTER_OF(DRONE_MS20))
          && fb_filter_from_rest(DRONE_FB_FILTER_OF(DRONE_WASP), DRONE_FB_FILTER_OF(DRONE_POLIVOKS)));
}
static void fb_filter_types_tests(void)         /* each type is heard, and each is its own; each darkens what comes back */
{
    drone_controls_t c = glassy(), types[DRONE_NFILTER];
    uint32_t k, j, ok = 1;
    double open_bright, cut_bright[DRONE_NFILTER];
    for (k = 0; k < DRONE_NFILTER; k++) {
        types[k] = c;
        types[k].voice[0].fb_filter = (uint8_t)DRONE_FB_FILTER_OF(k), types[k].voice[0].fb_cutoff = 60, types[k].voice[0].fb_resonance = 60;
        drone_init(&engine), drone_init(&twin);
        ok &= !howl_twins_same(&c, &types[k], 100);
        for (j = 0; j < k; j++) {
            drone_init(&engine), drone_init(&twin);
            ok &= !howl_twins_same(&types[j], &types[k], 100);
        }
    }
    check("each of the four filters on what comes back changes the sound, and each its own way", ok);
    {   /* darker: a saw and the same saw that the cable gives back as loud 0.7 ms later, before the level, with no loop: what comes back is half the sound */
        drone_controls_t saw = glassy();
        saw.voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, 42, 64, 0);
        saw.voice[0].block[FILTER] = block_of(DRONE_BLOCK_VCF, DRONE_LADDER, 127, 0, 0);
        saw.voice[0].fb[DRONE_FB_FROM] = OSC, saw.voice[0].fb[DRONE_FB_TO] = AMP, saw.voice[0].fb[DRONE_FB_LEVEL] = 64;
        drone_init(&engine);
        render(&saw, SECOND);
        open_bright = fb_brightness(SECOND);
        for (k = 0, ok = 1; k < DRONE_NFILTER; k++) {
            saw.voice[0].fb_filter = (uint8_t)DRONE_FB_FILTER_OF(k), saw.voice[0].fb_cutoff = 60, saw.voice[0].fb_resonance = 0;
            drone_init(&engine);
            render(&saw, SECOND);
            cut_bright[k] = fb_brightness(SECOND);
            ok &= cut_bright[k] < open_bright / 2.0;
        }
        printf("the feedback cable: a saw and itself 0.7 ms later, its brightness %.6f with no filter; LADDER %.6f, MS-20 %.6f, POLIVOKS %.6f, WASP %.6f at CUTOFF 60\n", open_bright,
               cut_bright[DRONE_LADDER], cut_bright[DRONE_MS20], cut_bright[DRONE_POLIVOKS], cut_bright[DRONE_WASP]);
        check("and what comes back through each type at a CUTOFF of 60 is darker", ok);
    }
    {   /* RESONANCE moves the filter's peak */
        drone_controls_t peak = types[DRONE_LADDER];
        peak.voice[0].fb_resonance = 120;
        drone_init(&engine), drone_init(&twin);
        check("RESONANCE 120 on the LADDER: the sound changes", !howl_twins_same(&types[DRONE_LADDER], &peak, 100));
    }
}
static void fb_cable_glide_tests(void);
static void fb_filter_glide_tests(drone_controls_t *c);
static void fb_cable_tests(void)
{
    drone_controls_t c = glassy(), other;
    uint32_t k;

    other = c;
    other.voice[0].fb_fine = 8;
    drone_init(&engine), drone_init(&twin);
    check("the cable's time 8/16 of a frame longer (fb_fine 8): the sound changes", !howl_twins_same(&c, &other, 100));
    other = c;
    other.voice[0].fb_invert = 1;
    drone_init(&engine), drone_init(&twin);
    check("the cable upside down: the sound changes", !howl_twins_same(&c, &other, 100));
    other = c;
    other.voice[0].fb_cutoff = 30, other.voice[0].fb_resonance = 120;
    drone_init(&engine), drone_init(&twin);
    check("FILTER OFF: CUTOFF and RESONANCE do nothing, the cable of before, to the sample", howl_twins_same(&c, &other, 100));
    fb_filter_types_tests();

    for (k = 0; k < DRONE_FB_NKNOB; k++) {      /* a cable from a bank LFO at its top, onto each of the five: the sound changes */
        drone_controls_t base = c, moved;
        if (k == DRONE_FB_KNOB_RESONANCE || k == DRONE_FB_KNOB_CUTOFF)          /* a filter on */
            base.voice[0].fb_filter = (uint8_t)DRONE_FB_FILTER_OF(DRONE_LADDER), base.voice[0].fb_cutoff = 60;
        moved = base;
        cable(moved.voice[0].banked_mod[DRONE_BANKED_FB + k], KNOB_FROM_LFO + BANK_UP, 100);
        drone_init(&engine), drone_init(&twin);
        check("a cable onto the cable's TIME, FILTER, CUTOFF, RESONANCE or POLARITY moves the sound", !howl_twins_same(&base, &moved, 100));
    }
    other = c;
    cable(other.voice[0].banked_mod[DRONE_BANKED_FB + DRONE_FB_KNOB_POLARITY], KNOB_FROM_LFO + BANK_DOWN, 100);
    drone_init(&engine), drone_init(&twin);
    check("a cable onto POLARITY that keeps it in the lower half of its range: + as with none, to the bit", howl_twins_same(&c, &other, 100));
    {   /* a cable at 100 from an LFO at its top takes FILTER over its whole list: from OFF to WASP, as the knob on WASP, to the bit */
        drone_controls_t wasp = c;
        other = c;
        other.voice[0].fb_cutoff = wasp.voice[0].fb_cutoff = 70;
        cable(other.voice[0].banked_mod[DRONE_BANKED_FB + DRONE_FB_KNOB_FILTER], KNOB_FROM_LFO + BANK_UP, 100);
        wasp.voice[0].fb_filter = (uint8_t)DRONE_FB_FILTER_OF(DRONE_WASP);
        drone_init(&engine), drone_init(&twin);
        check("a cable at 100 onto FILTER from OFF: WASP, held at the list's end", howl_twins_same(&other, &wasp, 100));
    }
    fb_cable_glide_tests();
    fb_cable_on_tests();
}
static void fb_cable_glide_tests(void)
{
    drone_controls_t c = glassy();
    uint32_t n;
    int32_t still, jump;
    c.voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_TRIANGLE, 28, 64, 0);       /* a soft wave of 41 Hz: a jump in what comes back shows */
    c.voice[0].block[FILTER] = block_of(DRONE_BLOCK_VCF, DRONE_LADDER, 70, 0, 0);
    c.voice[0].fb[DRONE_FB_LEVEL] = 40, c.voice[0].fb[DRONE_FB_TO] = AMP;      /* after the low-pass: what comes back is heard as it is */
    drone_init(&engine);
    howl_was = 0;
    for (n = 0, still = 0, jump = 0; n < 1600u; n++) {         /* the time from one end to the other every 200 calls: the wave's own step in the last 100 calls of each, the largest in the first 100 */
        int32_t now;
        c.voice[0].fb[DRONE_FB_TIME] = (uint8_t)((n / 200u) & 1u ? 255u : 0u);
        c.voice[0].fb_fine = (uint8_t)((n / 200u) & 1u ? 15u : 0u);
        now = howl_jump_call(&c);
        if (n % 200u >= 100u)
            still = now > still ? now : still;
        else if (n >= 200u)
            jump = now > jump ? now : jump;
    }
    printf("the feedback cable's time from 0.36 to 6.1 ms and back: the largest step %d, still %d\n", (int)jump, (int)still);
    check("the cable's time moved from end to end makes no click: no step over three times the wave's own", still > 0 && jump <= 3 * still);
    for (n = 0; n < 200u; n++)
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    check("the time lands on its place: 16 + 255 + 15/16 frames", engine.voice[0].fb_back.time == engine.voice[0].fb_back.time_to
          && engine.voice[0].fb_back.time == (int32_t)((16u + 255u) * 65536u + 15u * 4096u));
    c.voice[0].fb[DRONE_FB_TIME] = 16, c.voice[0].fb_fine = 0;
    for (n = 0, still = 0, jump = 0; n < 1600u; n++) {         /* the polarity flipped every 200 calls: the wave's own step in the last 100 calls of each, the largest in the first 100 */
        int32_t now;
        c.voice[0].fb_invert = (uint8_t)((n / 200u) & 1u);
        now = howl_jump_call(&c);
        if (n % 200u >= 100u)
            still = now > still ? now : still;
        else if (n >= 200u)
            jump = now > jump ? now : jump;
    }
    printf("the feedback cable's polarity flipped: the largest step %d, still %d\n", (int)jump, (int)still);
    check("a flip of the cable's polarity makes no click: no step over three times the wave's own", still > 0 && jump <= 3 * still);
    fb_filter_glide_tests(&c);
}
/* the largest step from a frame to the next of `e`'s first voice in the call it has just made, from `was` (the frame before it, then its last) */
static int32_t fb_call_step(const drone_t *e, int32_t *was)
{
    int32_t jump = 0;
    uint32_t i;
    for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
        jump = abs(e->side[0].mix[2u * i] - *was) > jump ? abs(e->side[0].mix[2u * i] - *was) : jump;
        *was = e->side[0].mix[2u * i];
    }
    return jump;
}
/* the cable's CUTOFF and RESONANCE glide as a filter block's do (drone_filter, from where they are, over a piece): each moved from one end to the other, side by side with a twin whose filter takes
 * the new value at once (its `moving` cleared, as a filter that has just come on): the glide is heard (the two differ in the call of the change), and a CUTOFF that glides jumps less than one set at
 * once. A filter block's own CUTOFF from end to end jumps as much (a LADDER that opens rings at once): so the measure is against the twin, not against the wave's own step */
static void fb_filter_glide_tests(drone_controls_t *c)
{
    static const char *const name[2] = { "CUTOFF", "RESONANCE" };
    uint32_t n, k;
    c->voice[0].fb_invert = 0;
    for (k = 0; k < 2u; k++) {
        uint8_t *moved = k ? &c->voice[0].fb_resonance : &c->voice[0].fb_cutoff;
        int32_t was_glided, was_at_once, glided = 0, at_once = 0;
        int differs = 0;
        c->voice[0].fb_filter = (uint8_t)DRONE_FB_FILTER_OF(DRONE_LADDER), c->voice[0].fb_cutoff = 60, c->voice[0].fb_resonance = 60;
        *moved = 0;
        drone_init(&engine);
        for (n = 0; n < 300u; n++)
            render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
        was_glided = was_at_once = engine.side[0].mix[2u * (DRONE_BLOCK_FRAMES - 1u)];
        twin = engine;
        twin.voice[0].fb_back.filter.moving = 0;
        *moved = 127;
        for (n = 0; n < 20u; n++) {
            int32_t step;
            render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
            render_bent(&twin, c, twin_out, DRONE_BLOCK_FRAMES);
            differs |= n == 0u && memcmp(engine.side[0].mix, twin.side[0].mix, sizeof engine.side[0].mix);
            step = fb_call_step(&engine, &was_glided), glided = step > glided ? step : glided;
            step = fb_call_step(&twin, &was_at_once), at_once = step > at_once ? step : at_once;
        }
        *moved = 60;
        printf("the feedback cable's %s from 0 to 127 (a LADDER on it): the largest step %d, at once %d\n", name[k], (int)glided, (int)at_once);
        check(k ? "the cable's RESONANCE glides to a new value (as a filter block's), not at once" : "the cable's CUTOFF glides to a new value (as a filter block's): it jumps less than at once",
              differs && (k || glided < at_once));
    }
}
/* the feedback cable at its extremes, for each of its four filters (Kevin, 2026-12-21): LEVEL 127 (twice) and an LFO onto it, RESONANCE 127 at CUTOFF 0, 60 and 127, either polarity, the
 * shortest and the longest time, 20 s each: every sample in range (what comes back is held to a full sample after the filter), and the filter's states printed */
static void fb_cable_range_tests(void)
{
    static const uint8_t cutoff[3] = { 0, 60, 127 };
    uint32_t k, n, s, kind;
    int32_t state = 0;
    range_ok = 1;
    for (kind = 0; kind < DRONE_NFILTER; kind++)
        for (k = 0; k < 4u; k++) {
            drone_controls_t c = glassy();
            c.voice[0].fb[DRONE_FB_LEVEL] = 127;
            c.voice[0].fb_amount[0] = 100;
            c.voice[0].lfo[0][DRONE_LFO_SPEED] = 100;
            c.voice[0].block[FILTER] = block_of(DRONE_BLOCK_VCF, DRONE_WASP, 127, 127, 0);
            c.voice[0].block[AMP] = block_of(DRONE_BLOCK_VCA, 0, 127, 0, 0);
            c.voice[0].param[DRONE_LEVEL] = 127;
            c.voice[0].fb_filter = (uint8_t)DRONE_FB_FILTER_OF(kind), c.voice[0].fb_cutoff = cutoff[(kind + k) % 3u], c.voice[0].fb_resonance = 127;
            c.voice[0].fb_invert = (uint8_t)(k & 1u);
            c.voice[0].fb[DRONE_FB_TIME] = (uint8_t)(k / 2u ? 255u : 0u);
            c.voice[0].fb_fine = (uint8_t)(k / 2u ? 15u : 0u);
            drone_init(&engine);
            for (n = 0; n < 20u; n++) {
                render(&c, SECOND);
                for (s = 0; s < 4u; s++)
                    state = abs(engine.voice[0].fb_back.filter.state[s]) > state ? abs(engine.voice[0].fb_back.filter.state[s]) : state;
            }
            if (!range_ok)
                printf("FAIL: the feedback cable out of range with filter %u, case %u\n", (unsigned)kind, (unsigned)k);
        }
    printf("the feedback cable at its extremes, each filter: the filter's largest state %d\n", (int)state);
    check("the feedback cable at its extremes for 20 s, each of the four filters: every sample in range", range_ok && state > 0);
}
static void howl_tests(void)
{
    static const uint8_t style_wave[3] = { DRONE_SAW, DRONE_SQUARE, DRONE_TRIANGLE };
    drone_controls_t c, base;
    uint32_t n, k, v, p;
    int32_t still, jump;
    int same;

    for (p = 0; p < 128u; p++) {                /* the low-pass's coefficient, two times a frame: 2 sin(pi f / (2 * rate)), on the filters' law */
        double want = 2.0 * sin(M_PI * 20.0 * pow(2.0, p / 15.0) / (2.0 * RATE)) * 16384.0;
        if (fabs((double)drone_howl_g(p) - want) > 1.0) {
            printf("FAIL: the howl's low-pass coefficient at %u: %d, %.1f\n", p, (int)drone_howl_g(p), want);
            failed = 1;
        }
    }

    /* MIX 0 on every voice: the sound is as with no howl, to the bit, whatever its six other values are; three voices and the deep wave */
    for (n = 0; n < 2u; n++) {
        drone_controls_t plain_c = n ? three_on() : howled(0), with = plain_c;
        if (n)
            for (v = 0; v < 3u; v++)
                with.voice[v].block[OSC] = block_of(DRONE_BLOCK_VCO, style_wave[v], 40u + 7u * v, 64, 0);
        plain_c = with;
        for (v = 0; v < DRONE_VOICES; v++) {
            memset(plain_c.voice[v].howl, 0, sizeof plain_c.voice[v].howl);
            for (k = 1; k < DRONE_HOWL_NPARAM; k++)
                with.voice[v].howl[k] = (uint8_t)(drone_howl_spec[k].top - k);
            with.voice[v].howl[DRONE_HOWL_MIX] = 0;
        }
        drone_init(&engine);
        drone_init(&twin);
        check("MIX 0 on every voice: the same samples as with no howl, to the bit, whatever the six others are", howl_twins_same(&with, &plain_c, 600));
        check("and no voice has a howl", !drone_howl_has(&engine, 0) && !drone_howl_has(&engine, 1) && !drone_howl_has(&engine, 2));
    }

    /* MIX up: heard; each of the six others heard, from MIX 127 and FEEDBACK 127 */
    base = howled(127);
    base.voice[0].howl[DRONE_HOWL_FEEDBACK] = 110;
    drone_init(&engine);
    drone_init(&twin);
    c = base;
    c.voice[0].howl[DRONE_HOWL_MIX] = 0;
    check("MIX up: the howl is heard", !howl_twins_same(&base, &c, 200));
    check("and the voice has a howl", drone_howl_has(&engine, 0) && !drone_howl_has(&twin, 0));
    for (k = 1; k < DRONE_HOWL_NPARAM; k++) {
        static const uint8_t other[DRONE_HOWL_NPARAM] = { 0, 31, 60, 127, 60, 120, 90 };
        char what[96];
        c = base;
        c.voice[0].howl[k] = other[k];
        drone_init(&engine);
        drone_init(&twin);
        snprintf(what, sizeof what, "the howl's value %u is heard", (unsigned)k);
        check(what, !howl_twins_same(&base, &c, 200));
    }

    /* never past a full sample: everything at its top and the GAIN at +24 dB, on a saw, a square, a triangle and a loud noise */
    for (n = 0; n < 4u; n++) {
        c = gained(127, DRONE_FADER_TOP);
        c.voice[0].block[OSC].kind = n < 3u ? style_wave[n] : DRONE_SAW;
        if (n == 3u) {
            c.voice[0].noise = 127;
            c.voice[0].noise_own[DRONE_NOISE_RATE] = 127;
            c.voice[0].noise_own[DRONE_NOISE_BITS] = 11;
        }
        for (k = 0; k < DRONE_HOWL_NPARAM; k++)
            c.voice[0].howl[k] = drone_howl_spec[k].top;
        drone_init(&engine);
        drone_init(&twin);
        howl_part_calls(&c, 600);
        printf("howl, all at its top, GAIN +24 dB, wave %u: the howl's top %d, the mix's top %d\n", (unsigned)n, (int)howl_part_peak, (int)howl_mix_peak);
        check("a howl with all at its top and the GAIN at +24 dB gives never more than a full sample", howl_part_peak <= 32767 && howl_mix_peak > 16000);
    }

    /* the howl's level follows the voice's: when the voice's GAIN goes OFF it goes quiet too, above 100 % of FEEDBACK or under (it cannot sing on by itself) */
    for (n = 0; n < 2u; n++) {
        c = howled(127);
        c.voice[0].howl[DRONE_HOWL_FEEDBACK] = n ? 80 : 127;
        drone_init(&engine);
        howl_calls(&engine, &c, CALLS(1));
        c.voice[0].param[DRONE_LEVEL] = 0;
        howl_calls(&engine, &c, CALLS(2));
        howl_calls(&engine, &c, CALLS(0.5));
        printf("howl, FEEDBACK %u, two seconds after the GAIN went OFF: rms %.1f, top %d\n", (unsigned)c.voice[0].howl[DRONE_HOWL_FEEDBACK], howl_mix_rms, (int)howl_mix_peak);
        check(n ? "FEEDBACK 80: the howl ends when the voice's GAIN goes OFF" : "FEEDBACK 127: the howl goes quiet with the voice when its GAIN goes OFF", howl_mix_peak < 16);
    }

    /* the howl's own part (the mix less the voice alone) sings at the voice's FREQ and PITCH: the wave repeats after one cycle of that pitch */
    for (n = 0; n < 2u; n++) {
        static const uint8_t freq[2] = { 36, 45 }, pitch[2] = { 24, 36 };
        double hz = 440.0 * pow(2.0, ((double)freq[n] + pitch[n] - DRONE_HOWL_PITCH_MIDDLE - 69.0) / 12.0);
        uint32_t want = (uint32_t)(RATE / hz + 0.5), lag;
        c = howled(127);
        c.voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, freq[n], 64, 0);
        c.voice[0].howl[DRONE_HOWL_PITCH] = pitch[n];
        c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 127;
        c.voice[0].howl[DRONE_HOWL_CUTOFF] = 127;
        drone_init(&engine);
        drone_init(&twin);
        howl_part_calls(&c, CALLS(2));
        howl_part_into_mono(&c, SECOND / 4u);
        lag = howl_repeats_after(0, SECOND / 8u, want);
        printf("howl's part at FREQ %u, PITCH %+d: it repeats after %u frames, one cycle is %.1f\n", (unsigned)freq[n], (int)pitch[n] - DRONE_HOWL_PITCH_MIDDLE, (unsigned)lag, RATE / hz);
        /* within 1.5 %: the cut under 7 Hz in the loop puts its lowest partial a little early, so a low howl is a little sharp (65 Hz: 1.1 %, 667 frames for 674.5), as the page's is */
        check("its part sings at the voice's FREQ and PITCH: it repeats after one cycle of that pitch", fabs((double)lag - RATE / hz) <= 1.0 + RATE / hz * 0.015);
    }

    /* no click: a turn of FREQ, and MIX coming in and going out; the largest step from one frame to the next within 3 times the still sound's */
    for (n = 0; n < 2u; n++) {                  /* at 0 dB, and with the GAIN down */
        c = howled(127);
        c.voice[0].param[DRONE_LEVEL] = n ? 100 : 127;
        drone_init(&engine);
        howl_was = 0;
        for (k = 0, still = 0; k < 400u; k++) {
            jump = howl_jump_call(&c);
            still = k > 200u && jump > still ? jump : still;
        }
        for (k = 0, jump = 0; k < 400u; k++) {  /* FREQ up and down a semitone every 10 calls */
            int32_t now;
            c.voice[0].block[OSC].param[DRONE_VCO_PITCH] = (uint8_t)(28u + (k / 10u) % 8u);
            now = howl_jump_call(&c);
            jump = now > jump ? now : jump;
        }
        printf("howl, GAIN %u: a turn of FREQ, the largest step %d, still %d\n", (unsigned)c.voice[0].param[DRONE_LEVEL], (int)jump, (int)still);
        check("a turn of FREQ under a howl makes no click", still > 0 && jump <= 3 * still);
        c.voice[0].block[OSC].param[DRONE_VCO_PITCH] = 28;
        for (k = 0, jump = 0; k < 800u; k++) {  /* MIX out and in every 50 calls */
            int32_t now;
            c.voice[0].howl[DRONE_HOWL_MIX] = (uint8_t)((k / 50u) & 1u ? 0 : 127);
            now = howl_jump_call(&c);
            jump = k > 10u && now > jump ? now : jump;
        }
        printf("howl, GAIN %u: MIX in and out, the largest step %d, still %d\n", (unsigned)c.voice[0].param[DRONE_LEVEL], (int)jump, (int)still);
        check("MIX coming in and going out makes no click", jump <= 3 * still);
    }

    /* PITCH's fine part (howl_fine, 1/128 semitone above the whole semitones): no fine is the old whole-semitone pitch, a half semitone of fine is a half semitone higher (a
     * higher pitch is a shorter cycle), and the top of the fine is under the next whole semitone */
    {
        drone_voice_controls_t at = howled(127).voice[0];
        int32_t whole, fine64, fine127, next;
        double base;
        at.howl[DRONE_HOWL_PITCH] = DRONE_HOWL_PITCH_MIDDLE;
        base = (double)drone_howl_length(&at);
        for (k = 0, same = 1; k < 49u; k++) {
            at.howl[DRONE_HOWL_PITCH] = (uint8_t)k;
            at.howl_fine = 0;
            whole = drone_howl_length(&at);
            same &= fabs((double)whole / base / pow(2.0, ((double)DRONE_HOWL_PITCH_MIDDLE - (double)k) / 12.0) - 1.0) < 0.001;
        }
        check("with no fine, PITCH is its whole semitones: a cycle 2^(-n / 12) times the voice's own", same);
        at.howl[DRONE_HOWL_PITCH] = DRONE_HOWL_PITCH_MIDDLE;
        at.howl_fine = 64;
        fine64 = drone_howl_length(&at);
        printf("howl PITCH fine 64: its cycle is %.5f times the voice's, a half semitone up is %.5f\n", (double)fine64 / base, pow(2.0, -1.0 / 24.0));
        check("a fine of 64 raises the howl by half a semitone: its cycle 2^(-1/24) times", fabs((double)fine64 / base / pow(2.0, -1.0 / 24.0) - 1.0) < 0.001);
        at.howl_fine = 127;
        fine127 = drone_howl_length(&at);
        at.howl[DRONE_HOWL_PITCH] = DRONE_HOWL_PITCH_MIDDLE + 1u;
        at.howl_fine = 0;
        next = drone_howl_length(&at);
        check("the top of the fine is under the next whole semitone: a cycle between that semitone's and the one under", fine127 < (int32_t)base && fine127 > next && next < (int32_t)base);
        at.howl_fine = 200;                     /* a byte past its range: only its low seven bits count */
        fine64 = drone_howl_length(&at);
        at.howl_fine = 200 & 127;
        check("the fine is its low seven bits", fine64 == drone_howl_length(&at));
    }
    /* no click: the fine turned (a 1/128 semitone each 10 calls, through a whole semitone and back, and over the semitone's edge), at 0 dB and with the GAIN down */
    for (n = 0; n < 2u; n++) {
        c = howled(127);
        c.voice[0].param[DRONE_LEVEL] = n ? 100 : 127;
        drone_init(&engine);
        howl_was = 0;
        for (k = 0, still = 0; k < 400u; k++) {
            jump = howl_jump_call(&c);
            still = k > 200u && jump > still ? jump : still;
        }
        for (k = 0, jump = 0; k < 1500u; k++) {
            int32_t now, place = 3072 + (int32_t)(k / 10u % 256u) - 128;       /* the pitch in 1/128 semitone: 3072 - 128 .. 3072 + 127 */
            c.voice[0].howl[DRONE_HOWL_PITCH] = (uint8_t)(place / 128);
            c.voice[0].howl_fine = (uint8_t)(place % 128);
            now = howl_jump_call(&c);
            jump = now > jump ? now : jump;
        }
        printf("howl, GAIN %u: a turn of the fine, the largest step %d, still %d\n", (unsigned)c.voice[0].param[DRONE_LEVEL], (int)jump, (int)still);
        check("a turn of PITCH's fine under a howl makes no click", still > 0 && jump <= 3 * still);
    }

    /* no click when any of the six others goes from one end to the other and back, with MIX up: the largest step within 3 times the still sound's, at either end
     * (a top of FOLD or RESONANCE makes steps of its own) */
    for (k = 1; k < DRONE_HOWL_NPARAM; k++) {
        uint8_t end[2] = { (uint8_t)(k == DRONE_HOWL_PITCH ? 24u : k == DRONE_HOWL_FEEDBACK ? 60u : k == DRONE_HOWL_CUTOFF ? 70u : 0u), drone_howl_spec[k].top };
        char what[96];
        c = howled(127);
        c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 100;
        drone_init(&engine);
        howl_was = 0;
        for (n = 0, still = 0; n < 800u; n++) {
            c.voice[0].howl[k] = end[n / 400u];
            jump = howl_jump_call(&c);
            still = n % 400u > 200u && jump > still ? jump : still;
        }
        for (n = 0, jump = 0; n < 600u; n++) {
            int32_t now;
            c.voice[0].howl[k] = end[(n / 50u) & 1u];
            now = howl_jump_call(&c);
            jump = now > jump ? now : jump;
        }
        printf("howl, its value %u from one end to the other and back: the largest step %d, still %d\n", (unsigned)k, (int)jump, (int)still);
        snprintf(what, sizeof what, "the howl's value %u moves with no click", (unsigned)k);
        check(what, still > 0 && jump <= 3 * still);
    }

    /* the voice's sends at the howl's coming in and going out, at 0 dB, under it and over it: no step. POST takes the sound after the GAIN and the howl, PRE the voice before its GAIN with the
     * howl in its place by MIX */
    for (n = 0; n < 3u; n++) {
        static const uint8_t gain[3] = { 127, 100, 160 };
        int32_t send_still = 0, send_jump = 0, send_was = 0;
        for (v = 0; v < 2u; v++) {
            c = howled(127);
            c.voice[0].param[DRONE_LEVEL] = gain[n];
            c.voice[0].send = c.voice[0].send_reverb = 127;
            c.voice[0].post = (uint8_t)v;
            drone_init(&engine);
            for (k = 0, send_still = send_jump = 0; k < 800u; k++) {
                uint32_t i;
                if (k >= 400u)
                    c.voice[0].howl[DRONE_HOWL_MIX] = (uint8_t)((k / 50u) & 1u ? 0 : 127);
                render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
                for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
                    int32_t step = abs(engine.side[0].send[i] - send_was);
                    send_was = engine.side[0].send[i];
                    if (k > 200u && k < 400u)
                        send_still = step > send_still ? step : send_still;
                    else if (k >= 400u)
                        send_jump = step > send_jump ? step : send_jump;
                }
            }
            printf("howl, GAIN %u, %s sends: MIX in and out, the largest step into the delay %d, still %d\n", (unsigned)gain[n], v ? "POST" : "PRE", (int)send_jump, (int)send_still);
            check(v ? "POST sends: the howl comes in and goes out with no step into the delay" : "PRE sends: the same", send_still > 0 && send_jump <= 3 * send_still);
        }
    }

    /* the duck is after the howl: a hit pulls a voice with a howl down as far as one with none (FEEDBACK 80: the howl does not hide it); MIX to 0 in a duck, no step */
    {
        double with_howl, without;
        drone_controls_t ducked = duck_start(0, 64);
        ducked.voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_TRIANGLE, 40, 64, 0);
        howl_start(&ducked.voice[0], 127);
        ducked.voice[0].howl[DRONE_HOWL_FEEDBACK] = 80;
        for (v = 0; v < 2u; v++) {
            double bottom = 0;
            if (v)
                ducked.voice[0].howl[DRONE_HOWL_MIX] = 0;
            duck_twins(&ducked, 200);
            ducked.kick.hits++;
            for (k = 0; k < 12u; k++) {
                duck_step(&ducked);
                bottom = duck_db_mix < bottom ? duck_db_mix : bottom;
            }
            if (v)
                without = bottom;
            else
                with_howl = bottom;
        }
        printf("a duck of 64: %.2f dB with a howl, %.2f dB with none\n", with_howl, without);
        check("a voice with a howl is ducked as one with none: the duck is after the howl", without < -10.0 && fabs(with_howl - without) < 0.5);
        ducked.voice[0].howl[DRONE_HOWL_MIX] = 127;
        drone_init(&engine);
        howl_was = 0;
        for (k = 0, still = 0; k < 400u; k++) {
            jump = howl_jump_call(&ducked);
            still = k > 200u && jump > still ? jump : still;
        }
        for (k = 0, jump = 0; k < 40u; k++) {    /* a hit, then MIX to 0 while it is down: the howl goes back in the duck */
            int32_t now;
            if (k == 0u)
                ducked.kick.hits++;
            if (k == 3u)
                ducked.voice[0].howl[DRONE_HOWL_MIX] = 0;
            now = howl_jump_call(&ducked);
            jump = now > jump ? now : jump;
        }
        printf("howl, MIX to 0 in a duck: the largest step %d, still %d\n", (int)jump, (int)still);
        check("MIX to 0 while a duck is down: the howl goes back with no step", !drone_howl_has(&engine, 0) && jump <= 3 * still);
    }

    /* MIX back to 0 and glided out: the voice gives its howl back, and it starts clear the next time (the GAIN OFF: nothing comes in, nothing comes out) */
    c = howled(127);
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 127;
    drone_init(&engine);
    howl_calls(&engine, &c, CALLS(1));
    c.voice[0].howl[DRONE_HOWL_MIX] = 0;
    howl_calls(&engine, &c, 2);
    check("MIX 0 and glided out: the voice gives the howl back", !drone_howl_has(&engine, 0));
    c.voice[0].param[DRONE_LEVEL] = 0;
    howl_calls(&engine, &c, 20);
    c.voice[0].howl[DRONE_HOWL_MIX] = 127;
    howl_calls(&engine, &c, CALLS(1));
    check("and the howl starts clear when it is taken again", drone_howl_has(&engine, 0) && howl_mix_peak == 0);

    /* three voices with MIX up: two have a howl, the third has none and sounds as with MIX 0; when one of the two goes back to 0, the third takes it */
    c = three_on();
    for (v = 0; v < 3u; v++) {
        c.voice[v].block[OSC] = block_of(DRONE_BLOCK_VCO, style_wave[v], 40u + 7u * v, 64, 0);
        howl_start(&c.voice[v], 127);
    }
    base = c;
    base.voice[2].howl[DRONE_HOWL_MIX] = 0;
    drone_init(&engine);
    drone_init(&twin);
    same = howl_twins_same(&c, &base, 300);
    check("three voices with MIX up: OP1 and OP2 have a howl, OP3 none", drone_howl_has(&engine, 0) && drone_howl_has(&engine, 1) && !drone_howl_has(&engine, 2));
    check("OP3 sounds as with MIX 0, to the bit", same);
    check("and the engine says that both are taken for OP3, not for OP1", drone_howl_full(&engine, 2) && !drone_howl_full(&engine, 0));
    c.voice[0].howl[DRONE_HOWL_MIX] = 0;
    howl_calls(&engine, &c, 3);
    check("OP1 back to MIX 0: OP3 takes its howl", !drone_howl_has(&engine, 0) && drone_howl_has(&engine, 1) && drone_howl_has(&engine, 2) && !drone_howl_full(&engine, 2));

    /* a BOW whose SOURCE is a voice with a howl hears that voice without it */
    c = three_on();
    c.voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, 40, 64, 0);
    c.voice[0].level_log = 1;
    c.voice[0].param[DRONE_LEVEL] = 140;
    howl_start(&c.voice[0], 127);
    c.voice[0].howl[DRONE_HOWL_FEEDBACK] = 127;
    c.voice[DRONE_STRING_VOICE] = c.voice[1];
    bow_takes(&c.voice[DRONE_STRING_VOICE], 0, 64);
    howl_start(&c.voice[DRONE_STRING_VOICE], 127);
    base = c;
    base.voice[0].howl[DRONE_HOWL_MIX] = 0;
    drone_init(&engine);
    drone_init(&twin);
    for (n = 0, same = 1; n < 400u; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &base, twin_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(engine.voice[0].sent, twin.voice[0].sent, sizeof engine.voice[0].sent);
    }
    check("a BOW that takes a voice with a howl hears the voice without it, to the bit", same && sent_peak(&engine, 0) > 1000);
    check("and the BOW has a howl of its own", drone_howl_has(&engine, DRONE_STRING_VOICE) && drone_howl_has(&engine, 0));
    howl_lfo_tests();
    howl_comp_tests();
    howl_tame_tests();
    howl_tame_far_tests();
}

#ifndef STAGE_NO_CLOCK
/* one call of the engine with the stage clock on: the ticks of each stage; `jump_at` is the read that carries the 1000 (0xFFFFFFFF: none) */
static void stage_call(drone_t *d, const drone_controls_t *c, uint32_t jump_at)
{
    stage_reads = 0;
    stage_jump_at = jump_at;
    stage_clock_on = 1;
    render_bent(d, c, out, DRONE_BLOCK_FRAMES);
    stage_clock_on = 0;
}

/* The reads of one call, in order (the counting clock), all on side 0: read 0 starts it (drone_play_start); reads 1 to 6 end the BANK's parts (CLEAR, SEQ, LFOS, ENVS, DUCK, PRE);
 * 7 starts side 0; 8 to 12 end OP1 to OP5; 13 ends the kick's VALUES, 14 and 15 are kick_take's own (the start and the end of its time, which moves from the ENGINE to VALUES),
 * 16 ends ENGINE, 17 SCAN, 18 FILTER, 19 DRIVE, 20 OUT; 21 starts side 1 (it has nothing); 22 starts drone_play_end; 23 ends DELAY, 24 REVERB, 25 END. */
#define STAGE_CALL_READS 26u
/* the part and the stage that a jump of 1000 at read `k` (1 .. 25) lands in: a part's baseline is 1 tick, but VALUES and ENGINE: 2 (the take's 1 moves from one to the other).
 * A jump at a read that starts a side or the end lands in no stage: the time between two of the call's functions is no stage's */
static void stage_expect(uint32_t k, uint32_t part[DRONE_NPART], uint32_t stage[DRONE_NSTAGE])
{
    static const uint8_t part_ends[DRONE_NPART] = { 1, 3, 4, 2, 5, 6, 13, 16, 17, 18, 19, 20 };     /* the parts in their numbers' order: SEQ ends second */
    uint32_t n;
    for (n = 0; n < DRONE_NPART; n++)
        part[n] = 1u + (n == DRONE_PART_KICK_VALUES || n == DRONE_PART_KICK_ENGINE);
    for (n = 0; n < DRONE_NPART; n++)
        part[n] += part_ends[n] == k ? 1000u : 0u;
    if (k == 14u) part[DRONE_PART_KICK_ENGINE] += 1000u;        /* before kick_take's own read: the engine's */
    if (k == 15u) part[DRONE_PART_KICK_VALUES] += 1000u;        /* inside kick_take: its time is the values' */
    for (n = 0; n < DRONE_NSTAGE; n++)
        stage[n] = 1u;
    stage[DRONE_STAGE_BANK] = 6u + (k >= 1u && k <= 6u ? 1000u : 0u);
    for (n = 0; n < DRONE_VOICES; n++)
        stage[DRONE_STAGE_OP1 + n] += k == 8u + n ? 1000u : 0u;
    stage[DRONE_STAGE_KICK] = 8u + (k >= 13u && k <= 20u ? 1000u : 0u);
    stage[DRONE_STAGE_DELAY] += k == 23u ? 1000u : 0u;
    stage[DRONE_STAGE_REVERB] += k == 24u ? 1000u : 0u;
    stage[DRONE_STAGE_END] += k == 25u ? 1000u : 0u;
}

static void stage_tests(void)
{
    drone_controls_t c = plain(), stopped;
    drone_t *d = &engine;
    uint32_t n, k, sum, least = 0xFFFFFFFFu, part[DRONE_NPART], stage[DRONE_NSTAGE];
    int in_order = 1, all_above_0 = 1, rest_least = 1, parts_in_order = 1, bank_adds = 1, kick_adds = 1, kick_rested = 0, kick_played = 0, sides_in_order = 1;

    check("the stages are ten: BANK, OP1 to OP5, KICK, DELAY, REVERB, END", DRONE_NSTAGE == 10u && DRONE_STAGE_BANK == 0u && DRONE_STAGE_OP1 == 1u
          && DRONE_STAGE_KICK == 1u + DRONE_VOICES && DRONE_STAGE_DELAY == 7u && DRONE_STAGE_REVERB == 8u && DRONE_STAGE_END == 9u);
    check("the parts are twelve: the BANK's CLEAR, LFOS, ENVS, SEQ, DUCK, PRE, then the KICK's VALUES, ENGINE, SCAN, FILTER, DRIVE, OUT",
          DRONE_NPART == 12u && DRONE_PART_BANK_CLEAR == 0u && DRONE_PART_BANK_LFOS == 1u && DRONE_PART_BANK_ENVS == 2u && DRONE_PART_BANK_PRE == 5u
          && DRONE_PART_KICK_VALUES == 6u && DRONE_PART_KICK_ENGINE == 7u
          && DRONE_PART_KICK_SCAN == 8u && DRONE_PART_KICK_FILTER == 9u && DRONE_PART_KICK_DRIVE == 10u && DRONE_PART_KICK_OUT == 11u);
    drone_init(d);
    d->side_forced = DRONE_SIDE_FORCED;         /* all on side 0, in the order of the reads below: the policy would take the ticks of the call before */
    render(&c, 4u * DRONE_BLOCK_FRAMES);        /* OP1 sounds, OP2 to OP5 and the kick rest */
    stage_call(d, &c, 0xFFFFFFFFu);
    for (n = 0, sum = 0; n < DRONE_NSTAGE; n++) {
        sum += d->stage_ticks[n];
        all_above_0 &= d->stage_ticks[n] > 0u;
    }
    check("each stage that ran has ticks above 0 (a rest voice's and the kick's too: they are read once)", all_above_0);
    check("the stages together are the reads of the call less four: one read to start the call, each side and the end, one at the end of each stage and each part",
          stage_reads == STAGE_CALL_READS && sum == stage_reads - 4u);
    check("a side's ticks are the time of its voices and its kick: all of them on side 0, none on side 1",
          d->side_ticks[0] == sum - d->stage_ticks[DRONE_STAGE_BANK] - d->stage_ticks[DRONE_STAGE_DELAY] - d->stage_ticks[DRONE_STAGE_REVERB] - d->stage_ticks[DRONE_STAGE_END]
          && d->side_ticks[1] == 0u);
    for (n = 0; n < DRONE_NSTAGE; n++)
        least = d->stage_ticks[n] < least ? d->stage_ticks[n] : least;
    for (n = DRONE_STAGE_OP1 + 1u; n < DRONE_STAGE_KICK; n++)     /* a voice that rests takes no more than any stage: with a counter, the same 1 as the least */
        rest_least &= d->stage_ticks[n] == least;
    check("a voice at rest takes the least", rest_least);
    for (k = 1; k < STAGE_CALL_READS; k++) {    /* the 1000 comes at read k: it goes to the part or the stage that ends there, and to none other */
        stage_call(d, &c, k);
        stage_expect(k, part, stage);
        for (n = 0; n < DRONE_NSTAGE; n++)
            in_order &= d->stage_ticks[n] == stage[n];
        for (n = 0; n < DRONE_NPART; n++)
            parts_in_order &= d->part_ticks[n] == part[n];
        sides_in_order &= d->side_ticks[0] == 13u + (k >= 8u && k <= 20u ? 1000u : 0u) && d->side_ticks[1] == 0u;
    }
    check("side 0's ticks are its reads, from its start to its kick's end, and take a jump in them; side 1 with nothing has none", sides_in_order);
    d->side_forced = DRONE_SIDE_FORCED | 0x2Au;         /* OP2, OP4 and the kick on side 1 */
    stage_call(d, &c, 0xFFFFFFFFu);
    check("each side's ticks are its voices' and its kick's: OP1, OP3, OP5 on side 0; OP2, OP4, the kick on side 1",
          d->side_ticks[0] == d->stage_ticks[DRONE_STAGE_OP1] + d->stage_ticks[DRONE_STAGE_OP1 + 2u] + d->stage_ticks[DRONE_STAGE_OP1 + 4u]
          && d->side_ticks[1] == d->stage_ticks[DRONE_STAGE_OP1 + 1u] + d->stage_ticks[DRONE_STAGE_OP1 + 3u] + d->stage_ticks[DRONE_STAGE_KICK] && d->side_ticks[1] > 8u);
    check("the stages are filled in order: BANK, OP1 .. OP5, KICK, DELAY, REVERB, END, each by its own read", in_order);
    check("the parts are filled in order, each by its own read, and kick_take's time moves from ENGINE to VALUES", parts_in_order);

    for (n = 0; n < 2u; n++) {                  /* a kick at rest (n 0: kick_idle) and a kick that plays (n 1: a hit by hand, kick_render) */
        drone_init(d);
        d->side_forced = DRONE_SIDE_FORCED;
        c = plain();
        render(&c, 4u * DRONE_BLOCK_FRAMES);
        if (n)
            c.kick.hits++;                      /* a hit at the call's first frame: the kick plays in it */
        stage_call(d, &c, 0xFFFFFFFFu);
        if (n)
            kick_played = !drone_kick_resting(d);
        else
            kick_rested = drone_kick_resting(d);
        bank_adds &= d->stage_ticks[DRONE_STAGE_BANK] == d->part_ticks[0] + d->part_ticks[1] + d->part_ticks[2] + d->part_ticks[3] + d->part_ticks[4] + d->part_ticks[5];
        kick_adds &= d->stage_ticks[DRONE_STAGE_KICK] == d->part_ticks[6] + d->part_ticks[7] + d->part_ticks[8] + d->part_ticks[9] + d->part_ticks[10] + d->part_ticks[11];
        for (k = 0; k < DRONE_NPART; k++)
            all_above_0 &= d->part_ticks[k] > 0u;
    }
    check("the BANK's six parts add up to the BANK stage and the KICK's six to the KICK stage, at rest (kick_idle) and playing (kick_render)", bank_adds && kick_adds);
    check("a kick at rest went through kick_idle (drone_kick_resting), a kick that plays through kick_render, and every part ran in both", kick_rested && kick_played && all_above_0);

    stopped = c;
    stopped.stopped = 1;
    stage_call(d, &stopped, 0xFFFFFFFFu);       /* the fade: the engine still plays */
    check("STOP, in the fade: the stages and the parts are there", d->stage_ticks[DRONE_STAGE_END] > 0u && d->part_ticks[DRONE_PART_KICK_OUT] > 0u);
    stage_call(d, &stopped, 0xFFFFFFFFu);
    stage_call(d, &stopped, 0xFFFFFFFFu);
    for (n = 0, sum = 0; n < DRONE_NSTAGE; n++)
        sum |= d->stage_ticks[n];
    for (n = 0; n < DRONE_NPART; n++)
        sum |= d->part_ticks[n];
    sum |= d->side_ticks[0] | d->side_ticks[1];
    check("STOP, after the fade (nothing is rendered): all the stages, the parts and the sides are 0", sum == 0u && stage_reads == 0u);
    d->side_forced = 0;
    drone_init(d);
}
#endif

/* ---- the envelopes and the VCA (Kevin's D26 to D28, 2026-12-07) ---- */
static void env_start(uint8_t *value)           /* an envelope's values at their start: ENV 1's (its TRIGGER SEQ 1) */
{
    uint32_t p;
    for (p = 0; p < DRONE_ENV_NPARAM; p++)
        value[p] = (uint8_t)drone_env_spec[p].start;
}
static void seqs_start(uint8_t *value)           /* a SEQ's values at their start: the kick's sequencer's, HITS 4 */
{
    uint32_t k;
    for (k = 0; k < KICKSEQ_NVALUE; k++)
        value[k] = (uint8_t)drone_seq_start(k);
}
static int env_same(const drone_env_t *a, const drone_env_t *b)       /* where the two ADSRs are, to the bit */
{
    return a->level == b->level && a->slope == b->slope && a->left == b->left && a->gate_left == b->gate_left && a->stage == b->stage && a->since == b->since;
}
/* an envelope alone: A, D, S, R and a gate in frames; it is trigged at its frame 0 */
static void env_shape_tests(void)
{
    uint8_t value[DRONE_ENV_NPARAM];
    drone_env_t env = { .level = 0 }, piece = { .level = 0 }, whole = { .level = 0 };
    uint32_t attack, decay, release, gate = 40000u, n, k;
    int32_t most = 0, was, sustain;
    int ok = 1;
    env_start(value);
    value[DRONE_ENV_ATTACK] = 60;
    value[DRONE_ENV_DECAY] = 70;
    value[DRONE_ENV_SUSTAIN] = 50;
    value[DRONE_ENV_RELEASE] = 80;
    attack = drone_env_frames[60];
    decay = drone_env_frames[70];
    release = drone_env_frames[80];
    sustain = drone_env_sustain(value);
    check("the times: 1 ms at 0, 10 s at 127, ATTACK 34 is 12 ms, each step up longer",
          drone_env_frames[0] == 44u && drone_env_frames[127] == 441180u && (drone_env_frames[34] * 1000u + 22059u) / 44118u == 12u);
    for (n = 1; n < 128u; n++)
        ok &= drone_env_frames[n] > drone_env_frames[n - 1u];
    check("the times grow with the knob, exponentially: 1.075 times a step", ok
          && fabs((double)drone_env_frames[100] / drone_env_frames[99] - pow(10000.0, 1.0 / 127.0)) < 0.01);

    drone_env_trig(&env, value, gate);
    for (n = 0, was = 0; n + 1u < attack; n++) {       /* frame by frame: the attack's slope, and never a larger step */
        drone_env_advance(&env, value, 1);
        most = env.level - was > most ? env.level - was : most;
        was = env.level;
    }
    check("ATTACK: from 0, one frame short of its time it is still on its way up", env.stage == DRONE_ENV_ATTACK_STAGE && env.level < DRONE_ENV_FULL && env.level > DRONE_ENV_FULL - 2 * (DRONE_ENV_FULL / (int32_t)attack));
    check("ATTACK: no step larger than its slope, the top over its time", most <= DRONE_ENV_FULL / (int32_t)attack + 1);
    drone_env_advance(&env, value, 1);
    check("ATTACK: at the top in its time, to the frame, then the DECAY", env.stage == DRONE_ENV_DECAY_STAGE && env.level == DRONE_ENV_FULL);
    drone_env_advance(&env, value, decay - 1u);
    check("DECAY: one frame short of its time, still above the SUSTAIN", env.stage == DRONE_ENV_DECAY_STAGE && env.level > sustain);
    drone_env_advance(&env, value, 1);
    check("DECAY: at the SUSTAIN level (50 %) in its time, to the frame", env.stage == DRONE_ENV_SUSTAIN_STAGE && env.level == sustain && sustain == 50 * (DRONE_ENV_FULL / 100));
    drone_env_advance(&env, value, gate - attack - decay - 1u);
    check("SUSTAIN: held to the gate's end, one frame short of it", env.stage == DRONE_ENV_SUSTAIN_STAGE && env.level == sustain);
    drone_env_advance(&env, value, 1);
    check("GATE: at its end, from the trig, the RELEASE", env.stage == DRONE_ENV_RELEASE_STAGE && env.level == sustain);
    drone_env_advance(&env, value, release / 2u);
    was = env.level;
    check("RELEASE: half of its time, half of the way down", abs(was - sustain / 2) < sustain / 100);
    drone_env_trig(&env, value, gate);
    check("a retrig in the RELEASE: the ATTACK from the level it is at, no jump", env.stage == DRONE_ENV_ATTACK_STAGE && env.level == was);
    for (n = 0, most = 0; n + 1u < attack; n++) {
        int32_t before = env.level;
        drone_env_advance(&env, value, 1);
        most = env.level - before > most ? env.level - before : most;
    }
    check("and no step larger than the ATTACK's own slope from 0", most <= DRONE_ENV_FULL / (int32_t)attack + 1);
    drone_env_advance(&env, value, 1);
    check("and at the top in the ATTACK's time again", env.stage == DRONE_ENV_DECAY_STAGE && env.level == DRONE_ENV_FULL);
    drone_env_advance(&env, value, decay + (gate - attack - decay) + release - 1u);
    check("RELEASE: from the SUSTAIN to 0 in its time, to the frame", env.stage == DRONE_ENV_RELEASE_STAGE && env.level > 0);
    drone_env_advance(&env, value, 1);
    check("RELEASE: at 0 at its end, and at rest", env.stage == DRONE_ENV_IDLE && env.level == 0);

    env = (drone_env_t){ .level = 0 };
    drone_env_trig(&env, value, 0);
    drone_env_advance(&env, value, attack);
    check("GATE 0: the ATTACK all the way up, then at once the RELEASE (no DECAY)", env.stage == DRONE_ENV_RELEASE_STAGE && env.level == DRONE_ENV_FULL);
    env = (drone_env_t){ .level = 0 };
    drone_env_trig(&env, value, attack + decay / 2u);
    drone_env_advance(&env, value, attack + decay / 2u);
    check("a gate that ends in the DECAY: the RELEASE from there", env.stage == DRONE_ENV_RELEASE_STAGE && env.level < DRONE_ENV_FULL && env.level > sustain);

    for (k = 0, ok = 1; k < 200u; k++) {         /* a piece at a time or a whole call at once: the same place, with a trig anywhere in the call */
        uint32_t frames = 1u + k * 37u % DRONE_BLOCK_FRAMES, trig_at = k % 3u ? k * 53u % frames : DRONE_ENV_NO_TRIG, at;
        value[DRONE_ENV_ATTACK] = (uint8_t)(k * 7u % 40u);
        value[DRONE_ENV_DECAY] = (uint8_t)(k * 11u % 30u);
        value[DRONE_ENV_RELEASE] = (uint8_t)(k * 13u % 35u);
        for (at = 0; at < frames; at += DRONE_ENV_PIECE)
            drone_env_span(&piece, value, at, frames - at < DRONE_ENV_PIECE ? frames : at + DRONE_ENV_PIECE, trig_at, 3000u);
        drone_env_span(&whole, value, 0, frames, trig_at, 3000u);
        ok &= env_same(&piece, &whole);
    }
    check("a piece at a time (a voice takes it) or a whole call at once (none does): the same level, stage and gate, call after call", ok);
}
/* ---- the triggers (Kevin, 2026-12-18: "The envelopes will be triggered either by LFOs or by sequencers"; "Each LFO will accept, and each envelope will accept, a trigger parameter") ---- */
static uint32_t trig_seed;
static uint32_t trig_below(uint32_t n)          /* xorshift: the same numbers on every computer */
{
    trig_seed ^= trig_seed << 13, trig_seed ^= trig_seed >> 17, trig_seed ^= trig_seed << 5;
    return trig_seed % n;
}
static uint32_t trig_hash(uint32_t hash, const void *bytes, size_t n)  /* FNV-1a, a byte at a time */
{
    const uint8_t *b = bytes;
    while (n--)
        hash = (hash ^ *b++) * 16777619u;
    return hash;
}
/* SEQ 1 .. 12 (his D4: "Copies of the kick SEQ x 12"): each with the kick's sequencer's values gives the kick's own hits, at its frames, with its GATE, call after call (2000 calls of
 * random values and tempos, some calls short); and a SEQ's values at a start are the kick's, but HITS 4 */
static void seq_copy_tests(void)
{
    drone_controls_t c;
    uint32_t setting, n, s, k, hits = 0, starts_ok = 1;
    int same = 1;
    trig_seed = 2468u;
    for (setting = 0; setting < 8u; setting++) {
        c = banked();
        c.tempo = (uint16_t)(30u + trig_below(240));
        c.kick.muted = 1;
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            c.kick.seq[k] = (uint8_t)trig_below(128);
        c.kick.seq[KICKSEQ_HITS] = (uint8_t)(1u + trig_below(8));
        c.kick.seq[KICKSEQ_STEPS] = (uint8_t)(1u + trig_below(16)), c.kick.seq[KICKSEQ_REST] = 0;      /* short loops, no rests: many hits */
        for (s = 0; s < DRONE_SEQS; s++)
            memcpy(c.seq[s], c.kick.seq, sizeof c.seq[s]);
        drone_init(&engine);
        for (n = 0; n < 250u; n++) {
            uint32_t frames = trig_below(4) ? DRONE_BLOCK_FRAMES : 1u + trig_below(DRONE_BLOCK_FRAMES);
            render_bent(&engine, &c, out, frames);
            for (s = 0; s < DRONE_SEQS; s++)
                same &= engine.bank.seq_at[s] == engine.bank.seq_at[DRONE_SEQS] && (!engine.bank.seq_at[s] || engine.bank.seq_hold[s] == engine.bank.seq_hold[DRONE_SEQS]);
            same &= engine.bank.seq_at[DRONE_SEQS] == (engine.call.kick_hit_at == KICK_NO_HIT ? 0u : (uint32_t)engine.call.kick_hit_at + 1u);
            hits += engine.bank.seq_at[DRONE_SEQS] != 0;
        }
    }
    for (k = 0; k < KICKSEQ_NVALUE; k++)
        starts_ok &= drone_seq_start(k) == (k == KICKSEQ_HITS ? 4u : k == KICKSEQ_GATE ? 99u : kickseq_spec[k].start);
    printf("    SEQ 1 .. 12 against the kick's sequencer: %u hits in 2000 calls, the same frames and gates\n", (unsigned)hits);
    check("SEQ 1 .. 12, each with the kick's values: the kick's own hits, at the same frames, with the same GATE, in every call (2000 calls)", same && hits > 100u);
    check("a SEQ at its start: the kick sequencer's values, but HITS 4 (a trig a beat at 1/16) and GATE 99 (two steps: half a beat)", starts_ok);
}
/* an envelope from a SEQ: the ATTACK starts at the hit's frame; GATE OPEN holds for the hit's GATE (kickseq's hold), from the trig; GATE TRIG: the attack, then at once the release */
static void env_seq_tests(void)
{
    drone_controls_t c = banked();
    uint32_t n, e, trigs = 0, released = 0;
    int at_hit = 1, held = 1, only = 1, trig_only = 1;
    for (e = 0; e < DRONE_ENVS; e++)
        env_start(c.env[e]), c.env[e][DRONE_ENV_TRIGGER] = (uint8_t)(DRONE_TRIG_SEQ + e);
    seqs_start(c.seq[3]);
    c.seq[3][KICKSEQ_HITS] = 7, c.seq[3][KICKSEQ_GATE] = 104, c.seq[3][KICKSEQ_CURVE] = 100, c.seq[3][KICKSEQ_SHAPE] = 106, c.seq[3][KICKSEQ_DEPTH] = 90;
    c.env[3][DRONE_ENV_GATE] = DRONE_GATE_OPEN;
    c.env[4][DRONE_ENV_TRIGGER] = DRONE_TRIG_SEQ + 3u, c.env[4][DRONE_ENV_GATE] = DRONE_GATE_TRIG;
    c.tempo = 97;
    drone_init(&engine);
    for (n = 0; n < 3000u; n++) {
        uint32_t was = engine.bank.env[3].trigs, was_trig = engine.bank.env[4].trigs, stage_was = engine.bank.env[4].stage, hit, hold;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        hit = engine.bank.seq_at[3], hold = engine.bank.seq_hold[3];
        only &= engine.bank.env[3].trigs - was == (hit != 0) && engine.bank.env[4].trigs - was_trig == (hit != 0);
        if (hit) {
            uint32_t since = DRONE_BLOCK_FRAMES - (hit - 1u);
            trigs++;
            at_hit &= engine.bank.env[3].since == since && engine.bank.env[4].since == since && engine.bank.env[3].stage == DRONE_ENV_ATTACK_STAGE;
            held &= engine.bank.env[3].gate_left == (hold > since ? hold - since : 0u) && hold > 0u;
            trig_only &= engine.bank.env[4].gate_left == 0u;
        }
        if (stage_was == DRONE_ENV_ATTACK_STAGE && engine.bank.env[4].stage != DRONE_ENV_ATTACK_STAGE && !hit) {
            released++;
            trig_only &= engine.bank.env[4].stage == DRONE_ENV_RELEASE_STAGE;
        }
    }
    printf("    envelopes from SEQ 4: %u trigs, GATE TRIG out of its attack %u times\n", (unsigned)trigs, (unsigned)released);
    check("an envelope from a SEQ: a trig in each call of a hit and in no other, its ATTACK from the hit's frame", only && at_hit && trigs > 40u);
    check("GATE OPEN: the gate is the hit's GATE, from the trig", held);
    check("GATE TRIG: a trig only, the ATTACK then at once the RELEASE", trig_only && released > 30u);
}
/* a fresh FM-1's envelope (TRIGGER SEQ n, GATE OPEN) has a sustain: its SEQ at its start holds each hit for GATE 99, two 1/16 steps, half a beat (where an envelope held half a beat before the triggers) */
static void seq_start_gate_tests(void)
{
    drone_controls_t c = banked();
    uint32_t n, hold = 0, beat = 44118u * 60u / 120u;
    int gate_ok = drone_seq_start(KICKSEQ_GATE) == 99u && seqlaw_gate_length(&(uint8_t[KICKSEQ_NVALUE]){ [KICKSEQ_GATE] = 99 }[0]) == 2u * 65536u;
    seqs_start(c.seq[0]);
    c.tempo = 120;
    drone_init(&engine);
    for (n = 0; n < 400u && !hold; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        hold = engine.bank.seq_at[0] ? engine.bank.seq_hold[0] : 0u;
    }
    check("a SEQ at its start: GATE 99, two steps of 1/16: each hit is held half a beat (within 1 %), for an envelope's SUSTAIN", gate_ok && hold > beat / 2u - beat / 100u && hold < beat / 2u + beat / 100u);
}
/* drone_trig_cross on a straight line in a call against the same line frame by frame: RISE and FALL trig at the frame (within one); the gate lets go back past THRESH by the band;
 * a wave that shakes by 1 % around THRESH trigs once */
static void trig_cross_case(uint32_t slope, uint32_t crossed, int *ok, uint32_t *events)
{
    int32_t before = (int32_t)trig_below(65535) - 32767, now = (int32_t)trig_below(65535) - 32767, thresh = (int32_t)trig_below(65535) - 32767;
    uint32_t frames = trig_below(3) ? DRONE_BLOCK_FRAMES : 1u + trig_below(DRONE_BLOCK_FRAMES), at = 0, i, want_at = frames, kind;
    uint8_t state = (uint8_t)crossed;
    double line = crossed ? (slope ? thresh + DRONE_TRIG_BAND : thresh - DRONE_TRIG_BAND) : thresh;
    int want;
    for (i = 0; i < frames && want_at == frames; i++) {     /* the first frame whose end is past the line, the way that counts */
        double v = before + (double)(now - before) * (i + 1u) / frames;
        int past = crossed ? (slope ? v > line : v < line) : (slope ? v <= line : v >= line);
        want_at = past ? i : frames;
    }
    want = crossed ? (slope ? now > line : now < line) : (slope ? now <= line : now >= line);
    kind = drone_trig_cross(before, now, thresh, slope, &state, frames, &at);
    *ok &= want ? kind == (crossed ? DRONE_CROSS_OFF : DRONE_CROSS_ON) && state == !crossed && (at + 1u >= want_at && at <= want_at + 1u) : kind == DRONE_CROSS_NONE && state == crossed;
    *events += want;
}
static void trig_cross_tests(void)
{
    uint32_t k, events = 0, on = 0, off = 0, at;
    uint8_t state = 0;
    int ok = 1;
    int32_t was = -20000;
    trig_seed = 13579u;
    for (k = 0; k < 20000u; k++)
        trig_cross_case(k & 1u, k >> 1 & 1u, &ok, &events);
    check("an LFO's crossing of THRESH: RISE and FALL trig at the frame where the line goes past it (within one frame of frame by frame), the gate lets go past the band", ok && events > 5000u);
    for (k = 0; k < 400u; k++) {                /* +-1 % around THRESH (16384): one trig */
        int32_t now = 16384 + (k & 1u ? -327 : 327);
        uint32_t kind = drone_trig_cross(was, now, 16384, DRONE_SLOPE_RISE, &state, DRONE_BLOCK_FRAMES, &at);
        on += kind == DRONE_CROSS_ON, off += kind == DRONE_CROSS_OFF;
        was = now;
    }
    check("the dead band: a wave that shakes by 1 % around THRESH trigs once, and holds its gate", on == 1u && off == 0u && state == 1u);
    check("and below THRESH less 2 % the gate lets go; up again, a trig", drone_trig_cross(was, 16384 - 700, 16384, DRONE_SLOPE_RISE, &state, 256, &at) == DRONE_CROSS_OFF
          && drone_trig_cross(16384 - 700, 20000, 16384, DRONE_SLOPE_RISE, &state, 256, &at) == DRONE_CROSS_ON);
    check("THRESH: 0 is -100 %, 100 is 0 %, 200 is +100 % of a full output", drone_trig_thresh(0) == -32767 && drone_trig_thresh(DRONE_THRESH_ZERO) == 0 && drone_trig_thresh(200) == 32767);
}
/* an envelope from an LFO: a trig where the LFO goes up past THRESH, its gate held (OPEN) until it goes back below THRESH by the band; GATE TRIG holds none */
static void env_lfo_tests(void)
{
    drone_controls_t c = banked();
    uint32_t n, ups = 0, trigs = 0, was_trigs = 0;
    int held = 1, let_go = 1, picture = 1;
    bank_start(c.bank[0]);
    c.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_TRIANGLE, c.bank[0][DRONE_BANK_RATE] = 80;
    env_start(c.env[0]);
    c.env[0][DRONE_ENV_TRIGGER] = DRONE_TRIG_LFO + 0u, c.env[0][DRONE_ENV_THRESH] = 120, c.env[0][DRONE_ENV_ATTACK] = 0, c.env[0][DRONE_ENV_DECAY] = 0;
    env_start(c.env[1]);
    c.env[1][DRONE_ENV_TRIGGER] = DRONE_TRIG_LFO + 0u, c.env[1][DRONE_ENV_THRESH] = 120, c.env[1][DRONE_ENV_GATE] = DRONE_GATE_TRIG;
    drone_init(&engine);
    for (n = 0; n < 3000u; n++) {
        int32_t before = engine.bank.lfo[0].out, now;
        drone_env_ask(&engine.bank.env_view);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        now = engine.bank.lfo[0].out;
        ups += before < 6553 && now >= 6553;
        trigs += engine.bank.env[0].trigs - was_trigs;
        was_trigs = engine.bank.env[0].trigs;
        if (now >= 6553)
            held &= engine.bank.env[0].gate_left == DRONE_ENV_HELD && engine.bank.env[1].gate_left == 0u && (engine.bank.env_view.gate_open & 1u);
        if (now < 6553 - DRONE_TRIG_BAND)
            let_go &= engine.bank.env[0].gate_left == 0u && engine.bank.env[0].stage != DRONE_ENV_SUSTAIN_STAGE && engine.bank.env[0].stage != DRONE_ENV_DECAY_STAGE;
        picture &= engine.bank.env_view.value[0][DRONE_ENV_TRIGGER] == DRONE_TRIG_LFO;
    }
    printf("    an envelope from LFO 1 at +20 %%: %u trigs, LFO 1 went up past it %u times\n", (unsigned)trigs, (unsigned)ups);
    check("an envelope from an LFO: a trig each time the LFO goes up past THRESH", trigs == ups && trigs > 20u && engine.bank.env[1].trigs == trigs);
    check("GATE OPEN: held while the LFO is past THRESH; let go when it goes back below it by the band. GATE TRIG: no gate", held && let_go && picture);
}
/* a bank LFO's TRIGGER (his D2: "Restart its cycle at PHASE and keep running"): at a SEQ's hit its phase is PHASE at the hit's frame, and it runs on at its rate; a synced one keeps the
 * clock's rate, counted from the trig. No trig: as with no TRIGGER, to the bit */
static void lfo_trig_tests(void)
{
    drone_controls_t c = banked(), plain_c;
    uint32_t n, s, trigs = 0;
    int free_ok = 1, synced_ok = 1, rate_kept = 1, none_same = 1, before_same = 1;
    seqs_start(c.seq[0]);
    c.seq[0][KICKSEQ_HITS] = 1, c.seq[0][KICKSEQ_STEPS] = 1, c.seq[0][KICKSEQ_LENGTH] = 2;        /* a hit every third of a beat, at any frame of a call */
    seqs_start(c.seq[1]);
    c.seq[1][KICKSEQ_HITS] = 0;                 /* never */
    c.bank[1][DRONE_BANK_RATE] = 77, c.bank[1][DRONE_BANK_PHASE] = 32, c.bank[1][DRONE_BANK_TRIGGER] = DRONE_TRIG_SEQ + 0u;
    c.bank[2][DRONE_BANK_SYNC] = 1, c.bank[2][DRONE_BANK_RATIO] = 13, c.bank[2][DRONE_BANK_PHASE] = 16, c.bank[2][DRONE_BANK_TRIGGER] = DRONE_TRIG_SEQ + 0u;
    c.bank[3][DRONE_BANK_RATE] = 90, c.bank[3][DRONE_BANK_TRIGGER] = DRONE_TRIG_SEQ + 1u;
    c.bank[4][DRONE_BANK_SYNC] = 1, c.bank[4][DRONE_BANK_RATIO] = 15, c.bank[4][DRONE_BANK_TRIGGER] = DRONE_TRIG_SEQ + 1u;
    c.tempo = 113;
    plain_c = c;
    for (s = 1; s <= 4u; s++)
        plain_c.bank[s][DRONE_BANK_TRIGGER] = DRONE_TRIG_OFF;
    drone_init(&engine);
    drone_init(&twin);
    for (n = 0; n < 2000u; n++) {
        uint32_t clock_was = engine.bank.clock_phase, phase_was = engine.bank.lfo[2].phase, hit, step, after;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &plain_c, twin_out, DRONE_BLOCK_FRAMES);
        step = engine.bank.clock_phase - clock_was;
        hit = engine.bank.seq_at[0];
        none_same &= engine.bank.lfo[3].out == twin.bank.lfo[3].out && engine.bank.lfo[3].phase == twin.bank.lfo[3].phase
                     && engine.bank.lfo[4].out == twin.bank.lfo[4].out && engine.bank.lfo[4].phase == twin.bank.lfo[4].phase;
        if (!trigs && !hit)
            before_same &= engine.bank.lfo[1].phase == twin.bank.lfo[1].phase && engine.bank.lfo[2].phase == twin.bank.lfo[2].phase;
        if (hit) {
            after = DRONE_BLOCK_FRAMES - (hit - 1u);
            trigs++;
            free_ok &= engine.bank.lfo[1].phase == (32u << 25) + engine.bank.lfo[1].rate_move * after && engine.bank.lfo[1].step == 0u;
            synced_ok &= apart(engine.bank.lfo[2].phase, (16u << 25) + (uint32_t)((double)step * after / DRONE_BLOCK_FRAMES)) < 4096u;
        } else if (trigs) {
            rate_kept &= engine.bank.lfo[2].phase - phase_was == step;
        }
    }
    printf("    LFO TRIGGER from SEQ 1: %u trigs in 2000 calls\n", (unsigned)trigs);
    check("an LFO's trig: a free LFO at its PHASE at the trig's frame, its first step, then on at its rate", free_ok && trigs > 50u);
    check("a synced LFO at its PHASE at the trig's frame, then the clock's rate, counted from the trig", synced_ok && rate_kept);
    check("before its first trig, and with a SEQ that never hits: the LFO as with no TRIGGER, to the bit", before_same && none_same);
}
/* an LFO onto itself, and two onto each other: each takes the other's crossing of the call before, so the same settings give the same outputs, with no hang, and the trigs come */
static void lfo_self_tests(void)
{
    drone_controls_t c = banked();
    uint32_t n, restarts = 0, each_other = 0;
    int same = 1;
    c.bank[0][DRONE_BANK_RATE] = 60, c.bank[0][DRONE_BANK_TRIGGER] = DRONE_TRIG_LFO + 0u, c.bank[0][DRONE_BANK_THRESH] = 150;
    c.bank[1][DRONE_BANK_RATE] = 70, c.bank[1][DRONE_BANK_TRIGGER] = DRONE_TRIG_LFO + 2u, c.bank[1][DRONE_BANK_SLOPE] = DRONE_SLOPE_FALL;
    c.bank[2][DRONE_BANK_RATE] = 50, c.bank[2][DRONE_BANK_TRIGGER] = DRONE_TRIG_LFO + 1u;
    drone_init(&engine);
    drone_init(&twin);
    for (n = 0; n < 3000u; n++) {
        uint32_t phase_was = engine.bank.lfo[0].phase, two_was = engine.bank.lfo[1].phase, three_was = engine.bank.lfo[2].phase, l;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &c, twin_out, DRONE_BLOCK_FRAMES);
        for (l = 0; l < 3u; l++)
            same &= engine.bank.lfo[l].out == twin.bank.lfo[l].out;
        restarts += engine.bank.lfo[0].phase < phase_was;
        each_other += (engine.bank.lfo[1].phase < two_was) + (engine.bank.lfo[2].phase < three_was);
    }
    printf("    LFO 1 onto itself at +50 %%: %u restarts in 3000 calls; LFO 2 and 3 onto each other: %u\n", (unsigned)restarts, (unsigned)each_other);
    check("an LFO onto itself, and LFO 2 and 3 onto each other: the same outputs for the same settings, no hang, and the trigs come", same && restarts > 20u && each_other > 20u);
}
/* Kevin's ENV 1 of 2026-12-18 (his patch, tests/patch_kevin_2026-12-18_layout28.hex: synced, a step a beat, PHASE 112, GATE 100 %) as store.h converts it (store_test checks it): SEQ 1 at 1/32,
 * 8 steps, one hit on step 1 (ROT 1), GATE 127. At his 120 BPM it trigs where f8260b7's engine did: 1/8 beat after each beat, the first frame of the call where its clock is past k + 1/8 beats
 * (that engine's step start), within a frame, for 64 beats. GATE 127 is 8 steps since layout 30 (it was 7.94, and let go 3.9 ms before the next trig; the old one never let go): the next trig
 * cuts it, so it holds up to it */
static void env_his_patch_tests(void)
{
    drone_controls_t c = banked();
    uint32_t n, k = 0, worst = 0, held = 0, frame = 0, trigs = 0;
    int gate_ends = 1;
    env_start(c.env[0]);
    c.env[0][DRONE_ENV_ATTACK] = 4, c.env[0][DRONE_ENV_DECAY] = 60, c.env[0][DRONE_ENV_SUSTAIN] = 40, c.env[0][DRONE_ENV_RELEASE] = 50;
    seqs_start(c.seq[0]);
    c.seq[0][KICKSEQ_LENGTH] = 5, c.seq[0][KICKSEQ_STEPS] = 8, c.seq[0][KICKSEQ_HITS] = 1, c.seq[0][KICKSEQ_ROT] = 1, c.seq[0][KICKSEQ_GATE] = 127;
    c.tempo = 120;
    drone_init(&engine);
    for (n = 0; k < 64u && n < 7000u; n++, frame += DRONE_BLOCK_FRAMES) {
        uint32_t was = engine.bank.env[0].trigs;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        if (engine.bank.env[0].trigs != was) {
            double old_frame = ceil(((double)k * 4294967296.0 + 536870912.0) / (120.0 * 1622.0 + (120 * 133 >> 8)));
            uint32_t at = frame + DRONE_BLOCK_FRAMES - engine.bank.env[0].since, gap = (uint32_t)fabs((double)at - old_frame);
            worst = gap > worst ? gap : worst;
            k++, trigs++;
        }
        if (k && engine.bank.env[0].stage == DRONE_ENV_SUSTAIN_STAGE) {     /* held: GATE 127 is 8 steps, cut by the next trig 8 steps on: its gate ends there (8 steps of whole frames: a few short) */
            double next = ceil(((double)k * 4294967296.0 + 536870912.0) / (120.0 * 1622.0 + (120 * 133 >> 8)));
            double end = (double)frame + DRONE_BLOCK_FRAMES + engine.bank.env[0].gate_left;
            gate_ends &= next - end >= 0.0 && next - end <= 8.0;
            held++;
        }
    }
    printf("    his ENV 1 from SEQ 1: %u trigs in 64 beats, the largest gap to f8260b7's frames %u\n", (unsigned)trigs, (unsigned)worst);
    check("his ENV 1, converted: a trig 1/8 beat after each beat, at f8260b7's frames within one, for 64 beats; the gate lets go at the next trig (8 frames before it at most)", trigs == 64u
          && worst <= 1u && gate_ends && held > 1000u);
}
/* the CURVEs (his D7: "both, can go from exp to log"). At 64 the envelope of before to the sample: a scripted run of trigs and gates, its levels and stages hashed, as f8260b7's engine
 * gave them (STRAIGHT_PINNED, from local's straight.c on f8260b7's drone.h). EXP and LOG: each stage from its start to its end exactly, on its frame, never back, and its middle on the
 * right side of the straight line */
#define STRAIGHT_PINNED 0xBEF1AE3Du
static uint32_t straight_hash(void)
{
    uint8_t value[DRONE_ENV_NPARAM];
    drone_env_t env = { .level = 0 };
    uint32_t k, at, h = 2166136261u;
    trig_seed = 4242u;
    env_start(value);
    value[DRONE_ENV_ATTACK] = value[DRONE_ENV_DECAY] = value[DRONE_ENV_SUSTAIN] = value[DRONE_ENV_RELEASE] = 0;
    for (k = 0; k < 20000u; k++) {
        uint32_t frames = trig_below(4) ? 256u : 1u + trig_below(256), trig = trig_below(3) ? DRONE_ENV_NO_TRIG : trig_below(frames);
        uint32_t gate = trig_below(4) ? trig_below(20000) : trig_below(3) ? 0u : 400000u;
        if (!trig_below(40)) {
            value[DRONE_ENV_ATTACK] = (uint8_t)trig_below(80), value[DRONE_ENV_DECAY] = (uint8_t)trig_below(80);
            value[DRONE_ENV_SUSTAIN] = (uint8_t)trig_below(101), value[DRONE_ENV_RELEASE] = (uint8_t)trig_below(80);
        }
        for (at = 0; at < frames; at += 32u) {
            drone_env_span(&env, value, at, frames - at < 32u ? frames : at + 32u, trig, gate);
            h = trig_hash(h, &env.level, 4), h = trig_hash(h, &env.stage, 1), h = trig_hash(h, &env.left, 4), h = trig_hash(h, &env.gate_left, 4);
        }
    }
    return h;
}
/* a stage frame by frame from a trig at 0 (ATTACK, then DECAY with the gate open, then RELEASE at the gate's end): each frame's level against the straight line from its start */
static int curve_strong(uint32_t curve)        /* far enough from LIN for its middle to be well off the line */
{
    return curve >= 94u || curve <= 34u;
}
static void curve_stage_case(uint32_t attack_curve, uint32_t decay_curve, uint32_t release_curve, int *ends, int *never_back, int *sides)
{
    uint8_t value[DRONE_ENV_NPARAM];
    drone_env_t env = { .level = 0 };
    uint32_t attack, decay, release, n;
    int32_t was = 0, sustain;
    env_start(value);
    value[DRONE_ENV_ATTACK] = 60, value[DRONE_ENV_DECAY] = 66, value[DRONE_ENV_SUSTAIN] = 30, value[DRONE_ENV_RELEASE] = 70;
    value[DRONE_ENV_ATTACK_CURVE] = (uint8_t)attack_curve, value[DRONE_ENV_DECAY_CURVE] = (uint8_t)decay_curve, value[DRONE_ENV_RELEASE_CURVE] = (uint8_t)release_curve;
    attack = drone_env_frames[60], decay = drone_env_frames[66], release = drone_env_frames[70], sustain = drone_env_sustain(value);
    drone_env_trig(&env, value, attack + decay + 100u);
    for (n = 1; n <= attack + decay + 100u + release; n++) {
        drone_env_advance(&env, value, 1);
        if (n <= attack)
            *never_back &= env.level >= was;
        else if (n > attack + decay + 100u || n <= attack + decay)
            *never_back &= env.level <= was;
        if (n == attack / 2u && curve_strong(attack_curve))     /* the middle: EXP below the line, LOG above, both ways */
            *sides &= attack_curve > 64u ? env.level < DRONE_ENV_FULL / 2 - DRONE_ENV_FULL / 20 : env.level > DRONE_ENV_FULL / 2 + DRONE_ENV_FULL / 20;
        if (n == attack + decay / 2u && curve_strong(decay_curve))
            *sides &= decay_curve > 64u ? env.level < (DRONE_ENV_FULL + sustain) / 2 - DRONE_ENV_FULL / 40 : env.level > (DRONE_ENV_FULL + sustain) / 2 + DRONE_ENV_FULL / 40;
        if (n == attack + decay + 100u + release / 2u && curve_strong(release_curve))
            *sides &= release_curve > 64u ? env.level < sustain / 2 - sustain / 20 : env.level > sustain / 2 + sustain / 20;
        if (n == attack - 1u || n == attack + decay - 1u || n == attack + decay + 100u + release - 1u)     /* one frame before its end, still in it */
            *ends &= env.stage == (n == attack - 1u ? DRONE_ENV_ATTACK_STAGE : n == attack + decay - 1u ? DRONE_ENV_DECAY_STAGE : DRONE_ENV_RELEASE_STAGE);
        if (n == attack)
            *ends &= env.level == DRONE_ENV_FULL && env.stage == DRONE_ENV_DECAY_STAGE;
        if (n == attack + decay)
            *ends &= env.level == sustain && env.stage == DRONE_ENV_SUSTAIN_STAGE;
        if (n == attack + decay + 100u + release)
            *ends &= env.level == 0 && env.stage == DRONE_ENV_IDLE;
        was = env.level;
    }
}
static void env_curve_tests(void)
{
    static const uint8_t curves[][3] = { { 127, 127, 127 }, { 0, 0, 0 }, { 100, 20, 90 }, { 30, 110, 1 }, { 65, 63, 126 } };
    uint32_t k, x, hash = straight_hash();
    int lin = 1, ends = 1, never_back = 1, sides = 1, curve_ok = 1;
    if (hash != STRAIGHT_PINNED)
        printf("  straight envelope: 0x%08X\n", hash);
    check("every CURVE at 64: the straight envelope of f8260b7, to the bit (levels, stages, gates of 20000 scripted calls)", hash == STRAIGHT_PINNED);
    for (x = 0; x <= 65536u; x++)
        lin &= drone_env_curve_q15(DRONE_ENV_LIN, 1, x) == x >> 1 && drone_env_curve_q15(DRONE_ENV_LIN, 0, x) == x >> 1;
    check("LIN: the way along a stage is its time along it", lin);
    for (k = 0; k < 128u; k++) {
        uint32_t was_up = 0, was_down = 0;
        for (x = 0; x <= 65536u; x += 7u) {
            uint32_t up = drone_env_curve_q15(k, 1, x), down = drone_env_curve_q15(k, 0, x);
            curve_ok &= up >= was_up && down >= was_down && up <= 32768u && down <= 32768u;
            was_up = up, was_down = down;
        }
        curve_ok &= !drone_env_curve_q15(k, 1, 0) && !drone_env_curve_q15(k, 0, 0) && drone_env_curve_q15(k, 1, 65536) == 32768u && drone_env_curve_q15(k, 0, 65536) == 32768u;
    }
    check("every CURVE: 0 at the stage's start, all of it at its end, never back", curve_ok);
    check("the strongest EXP: e^6 over the stage (a rise at a quarter of its time, 0.9 % of its way)", abs((int)drone_env_curve_q15(127, 1, 16384) - 283) < 8
          && drone_env_curve_q15(127, 0, 16384) == 32768u - drone_env_curve_q15(0, 0, 49152) && drone_env_curve_q15(0, 1, 16384) == 32768u - drone_env_curve_q15(127, 1, 49152));
    for (k = 0; k < sizeof curves / sizeof curves[0]; k++)
        curve_stage_case(curves[k][0], curves[k][1], curves[k][2], &ends, &never_back, &sides);
    check("an envelope with curves: each stage ends at its level on its frame, not one frame before", ends);
    check("and never goes back on its way: up in the ATTACK, down in the DECAY and the RELEASE", never_back);
    check("EXP: the middle below the straight line, up and down (slow then fast up, fast then slow down); LOG above it", sides);
}
/* the engine and the twin, `calls` calls each with its own controls: the largest difference of the mixes, left or right */
static int32_t env_twin_gap;
static double env_ratio_sum, env_ratio_twin;    /* the two mixes' left sides, squared, in the last call */
static void env_twin_call(const drone_controls_t *c, const drone_controls_t *twin_c)
{
    uint32_t i;
    render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
    render_bent(&twin, twin_c, twin_out, DRONE_BLOCK_FRAMES);
    env_ratio_sum = env_ratio_twin = 0;
    for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++)
        env_twin_gap = abs(engine.side[0].mix[i] - twin.side[0].mix[i]) > env_twin_gap ? abs(engine.side[0].mix[i] - twin.side[0].mix[i]) : env_twin_gap;
    for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
        env_ratio_sum += (double)engine.side[0].mix[2u * i] * engine.side[0].mix[2u * i];
        env_ratio_twin += (double)twin.side[0].mix[2u * i] * twin.side[0].mix[2u * i];
    }
}
static void vca_tests(void)
{
    drone_controls_t c, twin_c, cases[4];
    uint32_t k, n, i, sustained = 0, idle = 0;
    int same = 1, ok = 1, low = 0, high = 0, sent_same = 1;
    int32_t jump;
    double ratio_sum = 0;
    cases[0] = plain();
    cases[0].voice[0].on = 1;
    cases[1] = three_on();
    cases[1].voice[0].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, 40, 64, 0);
    cases[1].voice[1].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_SQUARE, 47, 64, 0);
    cases[1].voice[2].block[OSC] = block_of(DRONE_BLOCK_VCO, DRONE_TRIANGLE, 52, 64, 0);
    cases[2] = howled(100);
    cases[3] = muted_ring();
    cases[3].voice[0].muted = 0;
    howl_start(&cases[3].voice[1], 90);         /* the two howls taken */
    howl_start(&cases[3].voice[3], 70);
    for (k = 0; k < 4u; k++) {                  /* the VCA at 100 % with an envelope's amount up: still all of it, to the bit, and the envelope runs a piece at a time */
        c = cases[k];
        for (n = 0; n < DRONE_ENVS; n++)
            env_start(c.env[n]);
        twin_c = c;
        for (n = 0; n < DRONE_VOICES; n++)
            cable(twin_c.voice[n].vca_mod, KNOB_FROM_ENV + n, 100);
        drone_init(&engine);
        drone_init(&twin);
        same &= howl_twins_same(&c, &twin_c, 300);
    }
    check("the VCA at 100 % (its knob at its top, an envelope's amount +100 on top): every voice's samples, the mix and the sends as with none, to the bit (four sets, two howls)", same);

    c = cases[0];                               /* knob 0 %: silence, the mix and the sends */
    c.voice[0].send = c.voice[0].send_reverb = 64;
    c.voice[0].vca_less = DRONE_VCA_TOP;
    drone_init(&engine);
    for (n = 0, ok = 1; n < 20u; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
            ok &= !engine.side[0].mix[2u * i] && !engine.side[0].mix[2u * i + 1u] && !engine.side[0].send[i] && !engine.side[0].send_reverb[i];
    }
    check("the VCA at 0 %: silence, in the mix and in the two sends, from the first call", ok);

    c = cases[0];                               /* knob 0 % and envelope 1 at +100: the voice follows the envelope */
    twin_c = c;
    env_start(c.env[0]);                        /* from SEQ 1: a trig every two beats, its gate 0.6 beat */
    seqs_start(c.seq[0]);
    c.seq[0][KICKSEQ_LENGTH] = 0, c.seq[0][KICKSEQ_STEPS] = 2, c.seq[0][KICKSEQ_HITS] = 1, c.seq[0][KICKSEQ_GATE] = 76;         /* 0.6 beat (the old GATE 10's length) */
    c.env[0][DRONE_ENV_ATTACK] = 20;
    c.env[0][DRONE_ENV_DECAY] = 40;
    c.env[0][DRONE_ENV_SUSTAIN] = 50;
    c.env[0][DRONE_ENV_RELEASE] = 30;
    c.tempo = 120;
    c.voice[0].vca_less = DRONE_VCA_TOP;
    cable(c.voice[0].vca_mod, KNOB_FROM_ENV + 0, 100);
    drone_init(&engine);
    drone_init(&twin);
    for (n = 0; n < 400u; n++) {
        const drone_env_t *env = &engine.bank.env[0];
        int32_t level_before = engine.bank.env[0].level;
        env_twin_call(&c, &twin_c);
        if (env->stage == DRONE_ENV_SUSTAIN_STAGE && level_before == env->level && env_ratio_twin > 0) {    /* the whole call in the SUSTAIN: half of it, a quarter of its power */
            ratio_sum += env_ratio_sum / env_ratio_twin;
            sustained++;
        }
        if (env->stage == DRONE_ENV_IDLE && !level_before) {
            idle++;
            for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++)
                ok &= !engine.side[0].mix[i];
        }
    }
    printf("    VCA at 0 %% and envelope 1 at +100: %u calls in the SUSTAIN at 50 %%, the power %.4f of the voice's; %u calls at rest\n",
           (unsigned)sustained, sustained ? ratio_sum / sustained : 0.0, (unsigned)idle);
    check("the VCA at 0 % and an envelope at +100: the voice at the SUSTAIN's 50 % in it (a quarter of the power), silent while it rests",
          sustained > 10u && idle > 10u && fabs(ratio_sum / sustained - 0.25) < 0.005 && ok);

    c = cases[0];                               /* an LFO's amount: within 0 .. 100 %, never past */
    bank_start(c.bank[0]);
    c.bank[0][DRONE_BANK_RATE] = 100;           /* a sine, down and up, 0.2 s */
    c.voice[0].vca_less = 50;
    cable(c.voice[0].vca_mod, KNOB_FROM_LFO + 0, 100);
    cable(c.voice[0].vca_mod, KNOB_FROM_LFO + 1, 0);
    drone_init(&engine);
    for (n = 0, ok = 1; n < 600u; n++) {
        const int32_t *gain;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        gain = drone_vca(&twin, &twin.side[0], &twin.voice[0], &c.voice[0], (const int32_t[KNOB_FROM_END]){ [KNOB_FROM_LFO] = engine.bank.lfo[0].out }, DRONE_BLOCK_FRAMES);
        high |= !gain;                          /* all of it, the whole call */
        for (i = 0; gain && i < DRONE_BLOCK_FRAMES; i++) {
            ok &= gain[i] >= 0 && gain[i] <= 32768;
            low |= gain[i] == 0;
            high |= gain[i] == 32768;
        }
    }
    check("the VCA at 50 % with a bank LFO at +100: it goes from 0 to 100 % and never past either end", ok && low && high);
    c.voice[0].vca_less = 0;
    cable(c.voice[0].vca_mod, KNOB_FROM_LFO + 0, 100);
    drone_init(&twin);
    for (n = 0, ok = 1; n < 600u; n++) {
        int32_t now[KNOB_FROM_END] = { [KNOB_FROM_LFO] = (int32_t)(n * 997u % 65535u) - 32767 };
        const int32_t *gain = drone_vca(&twin, &twin.side[0], &twin.voice[0], &c.voice[0], now, DRONE_BLOCK_FRAMES);
        twin.voice[0].moving = 1;
        for (i = 0; gain && i < DRONE_BLOCK_FRAMES; i++)
            ok &= gain[i] >= 0 && gain[i] <= 32768;
    }
    check("the VCA at 100 % with an LFO at +100: never above 100 %", ok);

    for (k = 0; k < 6u; k++) {                  /* no click: the knob, an LFO's amount, an envelope's amount, each jumps from one call to the next, at eight places of the wave;
                                                 * from 3 on the other way, back to 100 % with no amount (the VCA's way out to none) */
        drone_controls_t was, now, swap;
        int32_t steady = 0;
        uint32_t at;
        was = deep();
        was.voice[0].on = 1;
        env_start(was.env[2]);                  /* one trig at the start, from SEQ 3 with a loop of 16 beats: held in the SUSTAIN */
        was.env[2][DRONE_ENV_TRIGGER] = DRONE_TRIG_SEQ + 2u;
        seqs_start(was.seq[2]);
        was.seq[2][KICKSEQ_LENGTH] = 0, was.seq[2][KICKSEQ_HITS] = 1, was.seq[2][KICKSEQ_GATE] = 127;
        was.bank[1][DRONE_BANK_OFFSET] = 200;   /* its output at the top */
        now = was;
        if (k % 3u == 0)
            now.voice[0].vca_less = DRONE_VCA_TOP;
        else if (k % 3u == 1)
            cable(now.voice[0].vca_mod, KNOB_FROM_LFO + 1, -100);
        else
            cable(now.voice[0].vca_mod, KNOB_FROM_ENV + 2, -100);
        if (k >= 3u) {
            swap = was;
            was = now;
            now = swap;
        }
        for (at = 0, jump = 0; at < 8u; at++) {     /* a call is about a quarter of the wave's cycle: one of the eight jumps comes near its top */
            drone_init(&engine);
            howl_was = 0;
            for (n = 0; n < 60u + at; n++)
                howl_jump_call(&was);
            for (n = 0; n < 4u; n++) {
                int32_t j = howl_jump_call(&was);
                steady = j > steady ? j : steady;
            }
            for (n = 0; n < 4u; n++) {
                int32_t j = howl_jump_call(&now);
                jump = j > jump ? j : jump;
            }
            for (n = 0; n < 4u; n++) {          /* the steady steps of the louder side: after the jump, settled */
                int32_t j = howl_jump_call(&now);
                steady = j > steady ? j : steady;
            }
        }
        printf("    VCA %s jumps: the largest step %d, steady %d\n", k == 0 ? "knob 100 to 0" : k == 1 ? "LFO amount 0 to -100" : k == 2 ? "envelope amount 0 to -100"
               : k == 3 ? "knob 0 to 100" : k == 4 ? "LFO amount -100 to 0" : "envelope amount -100 to 0", (int)jump, (int)steady);
        check(k == 0 ? "no click when the VCA's knob jumps from 100 % to 0 %: it glides over the call (a full sample in 256 frames is 128 a frame)"
              : k == 1 ? "no click when an LFO's amount onto the VCA jumps" : k == 2 ? "no click when an envelope's amount onto the VCA jumps"
              : k == 3 ? "no click when the VCA's knob jumps back to 100 %, the VCA none again" : k == 4 ? "no click when the last LFO's amount goes back to 0"
              : "no click when the last envelope's amount goes back to 0", jump < steady + 160);
    }

    c = cases[0];                               /* the sends and the duck take the VCA'd sound; a BOW's SOURCE does not */
    c.voice[0].send = c.voice[0].send_reverb = 64;
    c.voice[0].duck = 100;
    c.duck[DRONE_DUCK_DEPTH] = 127;
    c.duck[DRONE_DUCK_ATTACK] = 5;
    c.duck[DRONE_DUCK_HOLD] = 10;
    c.duck[DRONE_DUCK_RELEASE] = 40;
    c.kick.muted = 1;
    twin_c = c;
    c.voice[0].vca_less = DRONE_VCA_TOP / 2u;
    drone_init(&engine);
    drone_init(&twin);
    for (n = 0, ok = 1; n < 200u; n++) {
        double mix = 0, mix_twin = 0, send = 0, send_twin = 0;
        if (n % 40u == 10u)
            c.kick.hits++, twin_c.kick.hits++;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &twin_c, twin_out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            mix += abs(engine.side[0].mix[2u * i]);
            mix_twin += abs(twin.side[0].mix[2u * i]);
            send += abs(engine.side[0].send[i]) + abs(engine.side[0].send_reverb[i]);
            send_twin += abs(twin.side[0].send[i]) + abs(twin.side[0].send_reverb[i]);
        }
        sent_same &= !memcmp(engine.voice[0].sent, twin.voice[0].sent, sizeof engine.voice[0].sent);
        if (n > 2u && mix_twin > 1000)
            ok &= fabs(mix / mix_twin - 0.5) < 0.01 && fabs(send / send_twin - 0.5) < 0.01;
    }
    check("the VCA at 50 %: the mix and the two sends (PRE) half of them, the duck's pulls too (D26: after the HOWL, before the duck and the sends)", ok);
    c.voice[0].post = twin_c.voice[0].post = 1;
    drone_init(&engine);
    drone_init(&twin);
    for (n = 0, ok = 1; n < 100u; n++) {
        double send = 0, send_twin = 0;
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &twin_c, twin_out, DRONE_BLOCK_FRAMES);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
            send += abs(engine.side[0].send[i]);
            send_twin += abs(twin.side[0].send[i]);
        }
        if (n > 2u && send_twin > 1000)
            ok &= fabs(send / send_twin - 0.5) < 0.01;
        sent_same &= !memcmp(engine.voice[0].sent, twin.voice[0].sent, sizeof engine.voice[0].sent);
    }
    check("and the POST sends half of them too", ok);
    check("a BOW's SOURCE tap (`sent`, before the HOWL) does not take the VCA", sent_same);
    c = howled(100);                            /* with a howl: after it */
    twin_c = c;
    c.voice[0].vca_less = DRONE_VCA_TOP / 2u;
    drone_init(&engine);
    drone_init(&twin);
    for (n = 0, ok = 1, ratio_sum = 0; n < 200u; n++) {
        env_twin_call(&c, &twin_c);
        if (n > 2u)
            ok &= fabs(env_ratio_sum / env_ratio_twin - 0.25) < 0.005;
    }
    check("a voice with a HOWL at 50 %: the voice and its howl a half (a quarter of the power): the VCA is after it", ok);
    drone_init(&engine);
    drone_init(&twin);
}
/* STOP and PLAY: the envelopes and the SEQs start again with the bank, from their first step; in STOP their picture comes from their start */
static void env_stop_tests(void)
{
    drone_controls_t c = banked();
    uint32_t n, e, p;
    int same = 1;
    for (e = 0; e < DRONE_ENVS; e++)
        for (p = 0; p < DRONE_ENV_NPARAM; p++)
            c.env[e][p] = (uint8_t)drone_env_start(e, p);
    for (e = 0; e < DRONE_SEQS; e++)
        seqs_start(c.seq[e]);
    c.seq[7][KICKSEQ_HITS] = 9;
    c.env[4][DRONE_ENV_ATTACK] = 90;
    c.env[4][DRONE_ENV_SUSTAIN] = 40;
    drone_init(&engine);
    for (n = 0; n < 300u; n++)
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    c.stopped = 1;
    for (n = 0; n < 10u; n++)
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    drone_env_ask(&engine.bank.env_view);
    drone_seqs_ask(&engine.bank.seq_view);
    render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
    check("STOP: the envelopes' picture is given, their values as the knobs set them, from their start", !engine.bank.env_view.wanted
          && engine.bank.env_view.value[4][DRONE_ENV_ATTACK] == 90 && engine.bank.env_view.value[4][DRONE_ENV_SUSTAIN] == 40
          && engine.bank.env_view.value[4][DRONE_ENV_TRIGGER] == DRONE_TRIG_SEQ + 4u && !engine.bank.env_view.gate_open
          && engine.bank.env[4].trigs == 0u && engine.bank.env[4].stage == DRONE_ENV_IDLE);
    check("and the SEQs': on their first step, their values as the knobs set them", !engine.bank.seq_view.wanted && engine.bank.seq_view.count[7] == 0u
          && engine.bank.seq_view.value[7][KICKSEQ_HITS] == 9u && engine.bank.seq_view.value[3][KICKSEQ_HITS] == DRONE_SEQ_HITS_START);
    c.stopped = 0;
    memset(&twin, 0, sizeof twin);
    drone_init(&twin);
    for (n = 0; n < 50u; n++) {
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        render_bent(&twin, &c, twin_out, DRONE_BLOCK_FRAMES);
        for (e = 0; e < DRONE_ENVS; e++)
            same &= env_same(&engine.bank.env[e], &twin.bank.env[e]) && engine.bank.env[e].trigs == twin.bank.env[e].trigs
                    && !memcmp(&engine.bank.seq[e], &twin.bank.seq[e], sizeof engine.bank.seq[e]);
    }
    check("PLAY: the envelopes and the SEQs from their first step, the first a trig, as a new engine's", same && engine.bank.env[4].trigs >= 1u);
    drone_init(&engine);
    drone_init(&twin);
}
/* an envelope's cable on each kind of knob (step 2, Kevin 2026-12-17: "2 lfo + 1 env, 2env 1lfo, 3 env"): it moves the knob one way, 0 .. its output, by the law of every knob (knob.h);
 * the bank's and the envelopes' own knobs take the envelope's level of the call before (drone_bank_run, drone_env_run), all that comes after the envelopes in a call takes this call's */
static int32_t env_cabled(int32_t level, int32_t amount, int32_t reach)        /* the law, by hand: an envelope's level 0 .. 32768 times the amount, over `reach` steps */
{
    return ((level * amount / 100) * reach) >> 7;
}
static void env_cable_law_tests(void)
{
    int32_t now[KNOB_FROM_END] = { 0 }, value_q8[DRONE_KICK_NKNOB];
    drone_voice_controls_t voice;
    drone_kick_controls_t kick;
    knob_mod_t mod[DRONE_ENV_NCABLED > DRONE_BANK_NCABLED ? DRONE_ENV_NCABLED : DRONE_BANK_NCABLED][KNOB_MODS];     /* a bank LFO's cables, then an envelope's */
    uint8_t knob[DRONE_ENV_NPARAM], value[DRONE_ENV_NPARAM > DRONE_BANK_NPARAM ? DRONE_ENV_NPARAM : DRONE_BANK_NPARAM], lfo_knob[DRONE_BANK_NPARAM];
    drone_controls_t c = banked(), lfo_top;
    uint32_t k;
    now[KNOB_FROM_ENV + 2u] = 32768, now[KNOB_FROM_ENV + 5u] = 16384;
    memset(&voice, 0, sizeof voice);
    cable(voice.banked_mod[DRONE_BANKED_LEVEL], KNOB_FROM_ENV + 2u, 100);
    cable(voice.banked_mod[DRONE_BANKED_PITCH], KNOB_FROM_ENV + 5u, -50);
    check("a voice's knob: an envelope at its top, amount 100, the whole reach up; half way at -50, a quarter down",
          drone_banked_q8(&voice, now, DRONE_BANKED_LEVEL, 127) == 127 * 256 && drone_banked_q8(&voice, now, DRONE_BANKED_PITCH, 12) == env_cabled(16384, -50, 12)
          && env_cabled(16384, -50, 12) == -768);
    cable(voice.banked_mod[DRONE_BANKED_PITCH], KNOB_FROM_LFO + 1u, 50);
    now[KNOB_FROM_LFO + 1u] = -32767;
    check("an LFO and an envelope on one knob add", drone_banked_q8(&voice, now, DRONE_BANKED_PITCH, 12) == env_cabled(16384, -50, 12) + (((-32767 * 50 / 100) * 12) >> 7));
    memset(&kick, 0, sizeof kick);
    kick.knob[DRONE_KICK_DRIVE] = 10;
    cable(kick.knob_mod[DRONE_KICK_DRIVE], KNOB_FROM_ENV + 5u, 100);
    drone_kick_values(&kick, now, value_q8);
    check("the kick's knob: 10 and half the envelope's top, half its travel", value_q8[DRONE_KICK_DRIVE] == 10 * 256 + env_cabled(16384, 100, 127));
    kick.seq[KICKSEQ_HITS] = 2;
    cable(kick.seq_mod[KICKSEQ_HITS], KNOB_FROM_ENV + 2u, 100);
    drone_kickseq_values(&kick, now, value);
    check("the sequencer's knob: HITS 2 and the envelope at its top: HITS at its top", value[KICKSEQ_HITS] == kickseq_spec[KICKSEQ_HITS].top);
    for (k = 0; k < DRONE_BANK_NPARAM; k++)
        lfo_knob[k] = drone_bank_spec[k].start;
    memset(mod, 0, sizeof mod);
    lfo_knob[DRONE_BANK_LEVEL] = 0;
    cable(mod[DRONE_BANK_TO_LEVEL], KNOB_FROM_ENV + 5u, 100);
    drone_bank_values(value, lfo_knob, (const knob_mod_t (*)[KNOB_MODS])mod, now);
    check("a bank LFO's knob: LEVEL 0 and half the envelope's top, half its range", value[DRONE_BANK_LEVEL] == drone_bank_whole(env_cabled(16384, 100, 100)));
    for (k = 0; k < DRONE_ENV_NPARAM; k++)
        knob[k] = drone_env_spec[k].start;
    memset(mod, 0, sizeof mod);
    knob[DRONE_ENV_SUSTAIN] = 20;
    cable(mod[DRONE_ENV_SUSTAIN - DRONE_ENV_ATTACK], KNOB_FROM_ENV + 2u, -10);
    drone_env_values(value, knob, (const knob_mod_t (*)[KNOB_MODS])mod, now);
    check("an envelope's knob: SUSTAIN 20 and an envelope at its top at -10: 10 less", value[DRONE_ENV_SUSTAIN] == 10);
    cable(c.tempo_mod, KNOB_FROM_ENV + 2u, 100);
    lfo_top = banked();
    cable(lfo_top.tempo_mod, KNOB_FROM_LFO + 1u, 100);
    now[KNOB_FROM_LFO + 1u] = 32767;
    check("the tempo: an envelope at its top, amount 100, is twice the tempo, as an LFO at its top",
          drone_clock_step(&c, now, DRONE_BLOCK_FRAMES) == drone_clock_step(&lfo_top, now, DRONE_BLOCK_FRAMES)
          && drone_clock_step(&c, now, DRONE_BLOCK_FRAMES) > drone_clock_step(&(drone_controls_t){ .tempo = DRONE_TEMPO_START }, now, DRONE_BLOCK_FRAMES) * 19u / 10u);
}
static void env_cable_order_tests(void)
{
    drone_controls_t c = banked();
    uint32_t e, p, n, bank_ok = 1, env_ok = 1, seq_ok = 1, now_ok = 1, moved = 0;
    for (e = 0; e < DRONE_ENVS; e++)
        for (p = 0; p < DRONE_ENV_NPARAM; p++)
            c.env[e][p] = drone_env_spec[p].start;
    seqs_start(c.seq[0]);                       /* ENV 1 from SEQ 1: a trig every quarter beat, in its RELEASE between two */
    c.seq[0][KICKSEQ_HITS] = 16;
    c.kick.seq[KICKSEQ_HITS] = 0;
    cable(c.bank_mod[0][DRONE_BANK_TO_LEVEL], KNOB_FROM_ENV, 100);                     /* ENV 1 onto LFO 1's LEVEL */
    cable(c.env_mod[0][DRONE_ENV_SUSTAIN - DRONE_ENV_ATTACK], KNOB_FROM_ENV, 30);      /* onto its own SUSTAIN */
    cable(c.kick.seq_mod[KICKSEQ_HITS], KNOB_FROM_ENV, 100);                           /* onto the kick's HITS */
    drone_init(&engine);
    for (n = 0; n < 600u; n++) {
        int32_t was = engine.bank.env[0].level >> 9, level;
        drone_bank_ask(&engine.bank.view);
        drone_env_ask(&engine.bank.env_view);
        drone_kickseq_ask(&engine.kick.seq_view);
        render_bent(&engine, &c, out, DRONE_BLOCK_FRAMES);
        level = engine.bank.env[0].level >> 9;
        moved += was != level;
        bank_ok &= engine.bank.view.value[0][DRONE_BANK_LEVEL]
                   == drone_bank_whole(drone_moved_q8(&drone_bank_spec[DRONE_BANK_LEVEL], c.bank[0][DRONE_BANK_LEVEL], env_cabled(was, 100, 100)));
        env_ok &= engine.bank.env_view.value[0][DRONE_ENV_SUSTAIN]
                  == drone_bank_whole(drone_moved_q8(&drone_env_spec[DRONE_ENV_SUSTAIN], c.env[0][DRONE_ENV_SUSTAIN], env_cabled(was, 30, 100)));
        seq_ok &= engine.kick.seq_view.value[KICKSEQ_HITS] == drone_bank_whole(env_cabled(was, 100, kickseq_spec[KICKSEQ_HITS].top));
        now_ok &= engine.call.knob_now[KNOB_FROM_ENV] == level && engine.call.knob_now[KNOB_FROM_LFO] == engine.bank.lfo[0].out && engine.call.knob_now[0] == 0;
    }
    check("the envelope moves from call to call: the test sees its levels", moved > 300u);
    check("an envelope onto a bank LFO's knob: its level at the end of the call before", bank_ok);
    check("an envelope onto its own knob: its level of the call before, never one this call has moved (no loop in a call)", env_ok);
    check("an envelope onto the kick's sequencer: its level at the end of the call before (the sequencers run first, as they trig the LFOs and the envelopes)", seq_ok);
    check("the voices, their designed knobs and the kick take this call's envelope levels and LFO outputs", now_ok);
}
static void env_vca_tests(void)
{
    env_shape_tests();
    seq_copy_tests();
    env_seq_tests();
    seq_start_gate_tests();
    trig_cross_tests();
    env_lfo_tests();
    lfo_trig_tests();
    lfo_self_tests();
    env_curve_tests();
    env_his_patch_tests();
    vca_tests();
    env_stop_tests();
}

/* ---- the phase distortion waves (2026-12-13, Kevin: "I want to play with phase distorsion"): PD SAW, PD SQUARE and PD RESO, a VCO's wave whose shape is its
 * third value, the PD amount. A VCO alone through drone_chain, its sound as it comes out of the oscillator ---- */
static drone_voice_controls_t pd_voice;
static uint8_t pd_depth[DRONE_SOURCE_NCTL];     /* the voice's source values: a modulator's three depths (DRONE_MOD_PHASE ..) */
static int32_t pd_lfo_now[DRONE_LFOS], pd_banked_q8[DRONE_SLOTS + 1u][DRONE_BLOCK_NPARAM];
#define PD_CALLS_SECOND 173u                    /* calls of DRONE_BLOCK_FRAMES that fill a second of mono[] */
static double pd_hz(uint32_t pitch)
{
    return 440.0 * pow(2.0, ((double)pitch - 69.0) / 12.0);
}
static void pd_start(uint32_t wave, uint32_t pitch, uint32_t amount)     /* the engine from rest, the voice a VCO of `wave` alone, nothing on it */
{
    drone_init(&engine);
    memset(&pd_voice, 0, sizeof pd_voice);
    memset(pd_lfo_now, 0, sizeof pd_lfo_now);
    memset(pd_banked_q8, 0, sizeof pd_banked_q8);
    memset(pd_depth, 0, sizeof pd_depth);
    pd_voice.block[0] = block_of(DRONE_BLOCK_VCO, wave, pitch, 64, amount);
}
static void pd_calls(uint32_t call_at, uint32_t calls)      /* `calls` calls of the chain into mono[] from the call `call_at` */
{
    int32_t string_q8[DRONE_STRING_NCTL] = { 0 }, loop_q8[DRONE_LOOP_NCTL] = { 0 };
    uint32_t n;
    for (n = call_at; n < call_at + calls; n++) {
        memset(mono + n * DRONE_BLOCK_FRAMES, 0, DRONE_BLOCK_FRAMES * sizeof mono[0]);
        drone_chain(&engine.voice[0], 0, &pd_voice, pd_lfo_now, mono + n * DRONE_BLOCK_FRAMES, DRONE_BLOCK_FRAMES, 0, 0, 0, 0, pd_banked_q8, string_q8, loop_q8, pd_depth,
                    &engine.side[0]);
    }
}
static double pd_energy_above_fifth(uint32_t n, double hz)      /* of the harmonics 1 .. 40: the part of their energy in the 6th and up */
{
    double above = 0, all = 0, part;
    uint32_t k;
    for (k = 1; k <= 40u; k++) {
        part = part_at(n, k * hz);
        all += part * part;
        above += k > 5u ? part * part : 0.0;
    }
    return above / all;
}
static uint32_t pd_strongest(uint32_t n, double hz, uint32_t most)    /* the strongest harmonic of 1 .. most */
{
    uint32_t k, best = 1;
    double loudest = 0;
    for (k = 1; k <= most; k++)
        if (part_at(n, k * hz) > loudest)
            loudest = part_at(n, k * hz), best = k;
    return best;
}
static int32_t pd_most_step(uint32_t from, uint32_t n)      /* the largest move from a frame to the next in mono[from .. from + n] */
{
    int32_t most = 0;
    uint32_t i;
    for (i = from + 1u; i < from + n; i++)
        most = abs(mono[i] - mono[i - 1u]) > most ? abs(mono[i] - mono[i - 1u]) : most;
    return most;
}
static const uint8_t pd_waves[3] = { DRONE_PD_SAW, DRONE_PD_SQUARE, DRONE_PD_RESO };
static const uint8_t pd_amounts[5] = { 0, 32, 64, 96, 127 };

static void pd_shape_tests(void)
{
    uint32_t w, a, k, quarter = SECOND / 4u;
    double hz = pd_hz(45), was;
    int ok;
    for (w = 0; w < 2u; w++) {                  /* PD SAW and PD SQUARE at 0: a sine */
        double fundamental;
        pd_start(pd_waves[w], 45, 0);
        pd_calls(0, PD_CALLS_SECOND);
        fundamental = part_at(SECOND, hz);
        for (k = 2, ok = fundamental > 1000.0; k <= 10u; k++)
            ok &= part_at(SECOND, k * hz) < fundamental / 1000.0;
        check(w ? "PD SQUARE at amount 0 is a sine: each harmonic 2 .. 10 under 0.1 % of the fundamental"
                : "PD SAW at amount 0 is a sine: each harmonic 2 .. 10 under 0.1 % of the fundamental", ok);
    }
    for (w = 0; w < 2u; w++) {                  /* more amount, brighter */
        for (a = 0, ok = 1, was = -1.0; a < 5u; a++) {
            double now;
            pd_start(pd_waves[w], 45, pd_amounts[a]);
            pd_calls(0, quarter / DRONE_BLOCK_FRAMES + 1u);
            now = pd_energy_above_fifth(quarter, hz);
            ok &= now > was;
            was = now;
        }
        check(w ? "PD SQUARE: the more amount, the more of its energy above the 5th harmonic (0, 32, 64, 96, 127)"
                : "PD SAW: the more amount, the more of its energy above the 5th harmonic (0, 32, 64, 96, 127)", ok);
    }
    pd_start(DRONE_PD_SQUARE, 45, 127);
    pd_calls(0, quarter / DRONE_BLOCK_FRAMES + 1u);
    for (k = 2, ok = part_at(quarter, 3 * hz) > part_at(quarter, hz) / 10.0; k <= 20u; k += 2)
        ok &= part_at(quarter, k * hz) < part_at(quarter, 3 * hz) / 100.0;
    check("PD SQUARE at 127: a square, its even harmonics far under its odd ones", ok);
    for (a = 0, ok = 1, k = 0; a < 5u; a++) {   /* PD RESO's formant climbs: its strongest harmonic is the nearest to r = 2^(4 a / 127) */
        uint32_t strongest;
        double r = pow(2.0, 4.0 * pd_amounts[a] / 127.0);
        pd_start(DRONE_PD_RESO, 45, pd_amounts[a]);
        pd_calls(0, quarter / DRONE_BLOCK_FRAMES + 1u);
        strongest = pd_strongest(quarter, hz, 24);
        ok &= fabs(strongest - r) <= 1.0 && (a == 0u || strongest > k);
        k = strongest;
    }
    check("PD RESO: its strongest harmonic climbs with the amount, the nearest to r (1 .. 16)", ok);
}

static void pd_alias_tests(void)
{
    double hz = pd_hz(96);
    uint32_t w, k;
    for (w = 0; w < 3u; w++) {                  /* at C7 the shapes' harmonics go over half the sample rate: what comes back, against the note (PD RESO: its strongest harmonic) */
        double note = 0, worst = 0;
        pd_start(pd_waves[w], 96, 127);
        pd_calls(0, PD_CALLS_SECOND);
        for (k = 1; k <= (w == 2u ? 10u : 1u); k++)
            note = part_at(SECOND, k * hz) > note ? part_at(SECOND, k * hz) : note;
        worst = part_at(SECOND, RATE - 20 * hz);
        worst = part_at(SECOND, RATE - 21 * hz) > worst ? part_at(SECOND, RATE - 21 * hz) : worst;
        if (w < 2u)
            worst = part_at(SECOND, RATE - 11 * hz) > worst ? part_at(SECOND, RATE - 11 * hz) : worst;
        printf("    PD wave %u at C7, amount 127: the largest false tone %.4f of %s\n", pd_waves[w], worst / note, w == 2u ? "its strongest harmonic" : "the note");
        if (w == 2u)                            /* what the spec's clamp (r under a sixth of the rate) leaves: the wave's slope jumps where it starts again, so its harmonics fall slowly */
            printf("    PD wave %u at C7, amount 127: harmonic 11 back at %.4f of its strongest harmonic, %.4f of the note; harmonics 20 and 21 at %.4f of the note\n", pd_waves[w],
                   part_at(SECOND, RATE - 11 * hz) / note, part_at(SECOND, RATE - 11 * hz) / part_at(SECOND, hz), worst / part_at(SECOND, hz));
        check(w == 0u ? "PD SAW at C7, amount 127: no false tone (harmonics 11, 20, 21 back under 1 % of the note)"
                      : w == 1u ? "PD SQUARE at C7, amount 127: no false tone (harmonics 11, 20, 21 back under 1 % of the note)"
                      : "PD RESO at C7, amount 127: harmonics 20 and 21 back under 1 % of its strongest harmonic", worst < note / 100.0);
    }
}

static void pd_level_tests(void)
{
    static const uint8_t dc_amounts[5] = { 0, 20, 64, 100, 127 }, pitches[5] = { 0, 30, 60, 96, 127 };
    uint32_t step = drone_pitch_step(45, 64), cycles_in = (uint32_t)((double)SECOND * step / 4294967296.0);
    uint32_t whole = (uint32_t)(cycles_in * 4294967296.0 / step + 0.5), a, w, p, i;
    int ok;
    for (a = 0, ok = 1; a < 5u; a++) {          /* PD RESO's mean over whole cycles */
        int64_t sum = 0;
        pd_start(DRONE_PD_RESO, 45, dc_amounts[a]);
        pd_calls(0, PD_CALLS_SECOND);
        for (i = 0; i < whole; i++)
            sum += mono[i];
        ok &= llabs(sum) < (int64_t)whole * 32767 / 200;
    }
    check("PD RESO has no DC: its mean over whole cycles under 0.5 % of a full sample (amounts 0, 20, 64, 100, 127)", ok);
    for (w = 0, ok = 1; w < 3u; w++)            /* the peak: every amount, five pitches, and the amount jumping 0 <-> 127 a call */
        for (p = 0; p < 5u; p++) {
            for (a = 0; a <= 127u; a += a == 126u ? 1u : 7u) {
                pd_start(pd_waves[w], pitches[p], a);
                pd_calls(0, 4);
                ok &= peak_in(mono, 0, 4u * DRONE_BLOCK_FRAMES) <= 32767;
            }
            pd_start(pd_waves[w], pitches[p], 0);
            for (i = 0; i < 40u; i++) {
                pd_voice.block[0].param[DRONE_VCO_PD] = (uint8_t)(i % 2u ? 127u : 0u);
                pd_calls(i, 1);
            }
            ok &= peak_in(mono, 0, 40u * DRONE_BLOCK_FRAMES) <= 32767;
        }
    check("a PD wave never goes over a full sample: every amount, pitches 0 .. 127, the amount jumping between calls", ok);
}

/* a jump of the amount between two calls: the largest move from a frame to the next is no more than the wave's own at rest with either amount, at the same pitch (the shape glides
 * over the call from one to the other, and a shape between two is no steeper than the steeper of the two), and a quarter more: the shape moves while the phase goes, which adds
 * its own speed to the wave's. PD RESO's sine is r times the phase, and the amount's glide moves r by r (1 - 2^(-4 a / 127 / 256)) a frame for a move of a a frame, 0.17 at the
 * top on a jump 0 <-> 127 (the amount glides in steps, and r is exponential in it: round 1 glided r itself, 0.06 a frame): its phase then moves that much more, by phase (1 - phase)
 * of a full sample at most, a quarter. A click is a jump of the order of a full sample, far over that */
static void pd_click_tests(void)
{
    static const uint8_t jumps[2][2] = { { 0, 127 }, { 0, 40 } };
    uint32_t w, j, e, i;
    int ok = 1;
    for (w = 0; w < 3u; w++)
        for (j = 0; j < 2u; j++) {
            int32_t at_rest = 0, jumping;
            for (e = 0; e < 2u; e++) {
                pd_start(pd_waves[w], 42, jumps[j][e]);
                pd_calls(0, 20);
                at_rest = pd_most_step(0, 20u * DRONE_BLOCK_FRAMES) > at_rest ? pd_most_step(0, 20u * DRONE_BLOCK_FRAMES) : at_rest;
            }
            pd_start(pd_waves[w], 42, jumps[j][0]);
            for (i = 0; i < 60u; i++) {
                pd_voice.block[0].param[DRONE_VCO_PD] = jumps[j][i / 3u % 2u];
                pd_calls(i, 1);
            }
            jumping = pd_most_step(0, 60u * DRONE_BLOCK_FRAMES);
            if (pd_waves[w] == DRONE_PD_RESO)
                at_rest += (int32_t)(2.0 * M_PI * 32767.0 / 4.0 * pow(2.0, 4.0 * jumps[j][1] / 127.0) * (1.0 - pow(2.0, -4.0 * jumps[j][1] / 127.0 / 256.0)));
            printf("    PD wave %u, the amount jumping %u <-> %u: the largest step %d, at rest %d (PD RESO: and its sweep)\n", pd_waves[w], jumps[j][0], jumps[j][1], jumping, at_rest);
            if (jumping > at_rest + at_rest / 4) {
                printf("FAIL: wave %u, the amount jumping %u <-> %u: a frame moves %d, at rest at most %d\n", pd_waves[w], jumps[j][0], jumps[j][1], jumping, at_rest);
                ok = 0;
            }
        }
    check("a jump of the PD amount between two calls makes no click", ok);
}

static void pd_wiring_tests(void)
{
    static int32_t knob_alone[8u * DRONE_BLOCK_FRAMES];
    int32_t knob_now[KNOB_FROM_END] = { 0 };
    uint32_t s;
    int sounds;
    check("a PD wave comes after the sources: the sources' numbers stay", DRONE_PD_SAW == DRONE_FORMULA + 1 && DRONE_PD_SQUARE == DRONE_PD_SAW + 1
          && DRONE_PD_RESO == DRONE_PD_SAW + 2 && DRONE_MOD == DRONE_PD_RESO + 1 && DRONE_NWAVE == DRONE_MOD + 1 && DRONE_VCO_PD == 2);
    check("the PD amount: 0 .. 127, 0 at a start (a new VCO has the bytes it had), and the LFOs and the bank move it over its whole range",
          drone_block_spec[DRONE_BLOCK_VCO][DRONE_VCO_PD].top == 127 && drone_block_spec[DRONE_BLOCK_VCO][DRONE_VCO_PD].start == 0
          && drone_block_reach[DRONE_BLOCK_VCO][DRONE_VCO_PD] == 127);
    pd_start(DRONE_PD_SAW, 45, 64);
    pd_calls(0, 8);
    memcpy(knob_alone, mono, sizeof knob_alone);
    pd_start(DRONE_PD_SAW, 45, 64);
    pd_voice.block[0].amount[DRONE_VCO_PD][0] = 100;
    pd_calls(0, 8);
    check("an LFO cable onto the PD amount, the LFO at 0: the amount is the knob's", !memcmp(knob_alone, mono, sizeof knob_alone));
    pd_start(DRONE_PD_SAW, 45, 64);
    pd_voice.block[0].amount[DRONE_VCO_PD][0] = 100;
    pd_lfo_now[0] = 16384;
    pd_calls(0, 8);
    check("and the LFO up: the sound moves", memcmp(knob_alone, mono, sizeof knob_alone) != 0);
    pd_start(DRONE_PD_SAW, 45, 64);
    pd_voice.bank_route[0] = (drone_bank_route_t){ .block = 0, .param = DRONE_VCO_PD, .reach = 127 };
    cable(pd_voice.banked_mod[DRONE_BANKED_ROUTE], KNOB_FROM_LFO + 0, 100);
    drone_bank_voice(&pd_voice, knob_now, pd_banked_q8);
    pd_calls(0, 8);
    check("a bank route onto the PD amount, the bank LFO at 0: the amount is the knob's", !memcmp(knob_alone, mono, sizeof knob_alone) && !pd_banked_q8[0][DRONE_VCO_PD]);
    knob_now[KNOB_FROM_LFO] = 16384;
    pd_start(DRONE_PD_SAW, 45, 64);
    pd_voice.bank_route[0] = (drone_bank_route_t){ .block = 0, .param = DRONE_VCO_PD, .reach = 127 };
    cable(pd_voice.banked_mod[DRONE_BANKED_ROUTE], KNOB_FROM_LFO + 0, 100);
    drone_bank_voice(&pd_voice, knob_now, pd_banked_q8);
    pd_calls(0, 8);
    check("and the bank LFO up: the route moves the amount, and the sound", pd_banked_q8[0][DRONE_VCO_PD] > 60 * 256 && memcmp(knob_alone, mono, sizeof knob_alone) != 0);
    pd_start(DRONE_PD_RESO, 45, 64);
    pd_calls(0, 8);
    for (s = 0, sounds = peak_in(mono, 0, 8u * DRONE_BLOCK_FRAMES) > 16000; s < DRONE_NSOURCE; s++)
        sounds &= drone_source_slot(pd_voice.block, DRONE_RUNGLER + s) == DRONE_SLOTS && engine.voice[0].source_slot[s] == DRONE_SLOTS;
    check("a PD wave is not a source: the voice has no source slot, and the VCO plays its own wave", sounds);
}

/* a VCO that did not play the same PD wave just before takes its shape at once: after a while of PD SAW at 127, a PD SQUARE at 0 sounds as one that comes after a plain SAW
 * (the same phase, no shape of its own): no glide from the PD SAW's knee */
static void pd_fresh_tests(void)
{
    static int32_t after_saw[DRONE_BLOCK_FRAMES];
    pd_start(DRONE_SAW, 45, 0);
    pd_calls(0, 20);
    pd_voice.block[0] = block_of(DRONE_BLOCK_VCO, DRONE_PD_SQUARE, 45, 64, 0);
    pd_calls(20, 1);
    memcpy(after_saw, mono + 20u * DRONE_BLOCK_FRAMES, sizeof after_saw);
    pd_start(DRONE_PD_SAW, 45, 127);
    pd_calls(0, 20);
    pd_voice.block[0] = block_of(DRONE_BLOCK_VCO, DRONE_PD_SQUARE, 45, 64, 0);
    pd_calls(20, 1);
    check("a VCO turned from PD SAW to PD SQUARE takes PD SQUARE's shape at once", !memcmp(after_saw, mono + 20u * DRONE_BLOCK_FRAMES, sizeof after_saw));
}

static void pd_tests(void)
{
    pd_shape_tests();
    pd_alias_tests();
    pd_level_tests();
    pd_click_tests();
    pd_wiring_tests();
    pd_fresh_tests();
}

/* ---- a PD wave's modulator (Kevin, 2026-12-14: "A second VCO, at audio rate, no LFO"): the VCO just after it, DRONE_MOD, a sine not heard that moves its phase, its frequency
 * and its amount, by the voice's three depths (source[DRONE_MOD_PHASE ..]) ---- */
static void pd_mod_start(uint32_t wave, uint32_t pitch, uint32_t amount, uint32_t mod_pitch, uint32_t phase, uint32_t freq, uint32_t pd)
{
    pd_start(wave, pitch, amount);
    pd_voice.block[1] = block_of(DRONE_BLOCK_VCO, DRONE_MOD, mod_pitch, 64, 64);
    pd_depth[DRONE_MOD_PHASE] = (uint8_t)phase, pd_depth[DRONE_MOD_FREQ] = (uint8_t)freq, pd_depth[DRONE_MOD_PD] = (uint8_t)pd;
}
static void pd_frames(uint32_t frames)          /* `frames` from the call 0 into mono[], the last call shorter */
{
    int32_t string_q8[DRONE_STRING_NCTL] = { 0 }, loop_q8[DRONE_LOOP_NCTL] = { 0 };
    uint32_t at;
    for (at = 0; at < frames; at += DRONE_BLOCK_FRAMES) {
        uint32_t n = frames - at < DRONE_BLOCK_FRAMES ? frames - at : DRONE_BLOCK_FRAMES;
        memset(mono + at, 0, n * sizeof mono[0]);
        drone_chain(&engine.voice[0], 0, &pd_voice, pd_lfo_now, mono + at, n, 0, 0, 0, 0, pd_banked_q8, string_q8, loop_q8, pd_depth, &engine.side[0]);
    }
}
static double pd_sidebands(uint32_t n, double hz)      /* harmonics 2 .. 8 against the fundamental, in energy */
{
    double side = 0, part;
    uint32_t k;
    for (k = 2; k <= 8u; k++)
        part = part_at(n, k * hz), side += part * part;
    part = part_at(n, hz);
    return side / (part * part);
}

/* a modulator has no detune of its own (Kevin, 2026-12-16: "remove vco detune, not useful"): its pitch is its PITCH and its FINE, as any VCO's, and its third value moves nothing */
static void pd_mod_pitch_tests(void)
{
    uint32_t third, ok = 1;
    for (third = 0; third < 128u; third++) {
        pd_mod_start(DRONE_PD_SAW, 45, 64, 45, 0, 0, 40);
        pd_voice.block[1].param[DRONE_VCO_PD] = (uint8_t)third;
        pd_calls(0, 1);
        ok &= engine.voice[0].block[1].phase_step == drone_pitch_step(45, 64);
    }
    check("a modulator's third value moves nothing: its pitch is the note's at each of its 128 places", ok);
    pd_mod_start(DRONE_PD_SAW, 45, 64, 45, 0, 0, 40);
    pd_voice.block[1].param[DRONE_VCO_FINE] = 68;
    pd_calls(0, 20);
    check("its FINE moves it: 68 is 3 cents up, where REED starts", engine.voice[0].block[1].phase_step == drone_pitch_step(45, 68)
          && drone_pitch_step(45, 68) > drone_pitch_step(45, 64));
}
static void pd_mod_quiet_tests(void)
{
    static int32_t alone[20u * DRONE_BLOCK_FRAMES];
    uint32_t w;
    int ok = 1;
    for (w = 0; w < 3u; w++) {
        pd_start(pd_waves[w], 45, 64);
        pd_calls(0, 20);
        memcpy(alone, mono, sizeof alone);
        pd_mod_start(pd_waves[w], 45, 64, 33, 0, 0, 0);
        pd_calls(0, 20);
        ok &= !memcmp(alone, mono, sizeof alone);
    }
    check("a PD wave with a modulator after it, its three depths at 0: the same frames as with none, to the bit", ok);
    pd_start(DRONE_MOD, 45, 0);
    pd_calls(0, 20);
    check("a modulator alone is not heard: silence", peak_in(mono, 0, 20u * DRONE_BLOCK_FRAMES) == 0);
    pd_start(DRONE_SAW, 45, 0);
    pd_calls(0, 20);
    memcpy(alone, mono, sizeof alone);
    pd_mod_start(DRONE_SAW, 45, 0, 45, 127, 127, 127);
    pd_calls(0, 20);
    check("a SAW then a modulator: the saw, to the bit (a modulator plays only after a PD wave)", !memcmp(alone, mono, sizeof alone) && DRONE_MOD == DRONE_PD_RESO + 1
          && !drone_wave_is_source(DRONE_MOD) && !drone_wave_is_pd(DRONE_MOD) && drone_wave_is_pd(DRONE_PD_RESO));
}

/* PHASE alone on a sine (PD SAW at 0), the modulator at the carrier's pitch: the sound is -cos(2 pi (phase + 2 m (P / 127)^2)), phase modulation; its harmonics against the
 * same made in double, from the same steps and the same start, within 1 % of the reference's largest (the table sine is at -82 dB, the square of the depth within 0.02 %) */
static void pd_mod_phase_tests(void)
{
    static const uint8_t depths[3] = { 0, 32, 64 };
    uint32_t step = drone_pitch_step(45, 64), d, k, i;
    double hz = pd_hz(45), was = -1.0, engine_part[7], largest = 0;
    int ok = 1;
    for (d = 0; d < 3u; d++) {
        double now;
        pd_mod_start(DRONE_PD_SAW, 45, 0, 45, depths[d], 0, 0);
        pd_calls(0, PD_CALLS_SECOND);
        now = pd_sidebands(SECOND, hz);
        ok &= now > was;
        was = now;
    }
    check("PHASE alone: the sidebands at whole harmonics grow with the depth (0, 32, 64)", ok);
    for (k = 1; k <= 6u; k++)
        engine_part[k] = part_at(SECOND, k * hz);
    ok = part_at(SECOND, 1.5 * hz) < engine_part[1] / 100.0 && part_at(SECOND, 2.5 * hz) < engine_part[1] / 100.0;
    for (i = 0; i < SECOND; i++) {
        double phase = fmod((double)(i + 1u) * step / 4294967296.0, 1.0), m = sin(2.0 * M_PI * fmod((double)(i + 1u) * step / 4294967296.0, 1.0));
        mono[i] = (int32_t)lround(-32767.0 * cos(2.0 * M_PI * (phase + 2.0 * m * (64.0 / 127.0) * (64.0 / 127.0))));
    }
    for (k = 1; k <= 6u; k++)
        largest = part_at(SECOND, k * hz) > largest ? part_at(SECOND, k * hz) : largest;
    for (k = 1; k <= 6u; k++)
        ok &= fabs(engine_part[k] - part_at(SECOND, k * hz)) < largest / 100.0;
    check("PHASE 64 at the carrier's pitch: phase modulation of index 2 pi 2 (64 / 127)^2, harmonics 1 .. 6 within 1 %, and nothing between them (the pitch stays)", ok);
    pd_mod_start(DRONE_PD_SAW, 45, 0, 57, 64, 0, 0);
    pd_calls(0, PD_CALLS_SECOND);
    check("the modulator's pitch is its own block's: an octave up, the sidebands an octave apart (the odd harmonics alone: the wave's second half is its first upside down)",
          part_at(SECOND, 3 * hz) > part_at(SECOND, hz) / 20.0 && part_at(SECOND, 2 * hz) < part_at(SECOND, 3 * hz) / 100.0
          && part_at(SECOND, 4 * hz) < part_at(SECOND, 3 * hz) / 100.0 && part_at(SECOND, 6 * hz) < part_at(SECOND, 3 * hz) / 100.0);
}

/* FREQ alone at 127, the modulator 2 octaves under: the step goes from 5 times its own to 3 times it backwards. Over whole periods of the modulator the carrier's phase is on by as
 * much as with none (its mean pitch); a frame moves no more than the sine at rest at 5 times its pitch would (5 times its largest move at rest), and 1/20 more for the rounding */
static void pd_mod_freq_tests(void)
{
    uint32_t step = drone_pitch_step(45, 64), mod_step = drone_pitch_step(21, 64), periods = (uint32_t)(SECOND / (4294967296.0 / mod_step));
    uint32_t frames = (uint32_t)lround(periods * 4294967296.0 / mod_step);
    int32_t at_rest, most, off;
    pd_mod_start(DRONE_PD_SAW, 45, 0, 21, 0, 0, 0);
    pd_frames(frames);
    at_rest = pd_most_step(0, frames);
    pd_mod_start(DRONE_PD_SAW, 45, 0, 21, 0, 127, 0);
    pd_frames(frames);
    most = pd_most_step(0, frames);
    off = (int32_t)(engine.voice[0].block[0].phase - frames * step);
    printf("    FREQ 127, the modulator 2 octaves under: after %u whole periods the phase is %.4f of a cycle from a plain sine's; the largest move %d, at rest %d\n", periods,
           off / 4294967296.0, most, at_rest);
    check("FREQ alone: through zero and back, the mean pitch stays the carrier's (its phase over whole periods of the modulator within 1/20 of a cycle)", abs(off) < (int32_t)(4294967296.0 / 20.0));
    check("and with no click: no move over 5 times the wave's at rest", most <= 5 * at_rest + at_rest / 4 && most > 3 * at_rest);
}

/* PD alone at 127 on a PD SAW at 64, the modulator at 13.75 Hz: the amount swings from 0 to its top and back once a period; the brightness (the energy of a frame's move against
 * the wave's own, an eighth of a period at a time) rises and falls with it */
static void pd_mod_pd_tests(void)
{
    uint32_t mod_step = drone_pitch_step(9, 64), window = (uint32_t)(4294967296.0 / mod_step / 8.0), at, i, rises = 0, cycles_in = (uint32_t)(SECOND * (mod_step / 4294967296.0));
    double bright[128], middle = 0;
    int below = 0;
    pd_mod_start(DRONE_PD_SAW, 45, 64, 9, 0, 0, 127);
    pd_calls(0, PD_CALLS_SECOND);
    for (at = 0; at < 128u && (at + 1u) * window <= SECOND; at++) {
        double moves = 0, power = 0;
        for (i = at * window + 1u; i < (at + 1u) * window; i++)
            moves += (double)(mono[i] - mono[i - 1u]) * (mono[i] - mono[i - 1u]), power += (double)mono[i] * mono[i];
        bright[at] = moves / power;
        middle += bright[at];
    }
    middle /= at;
    for (i = 0; i < at; i++) {
        below |= bright[i] < middle * 0.7;
        if (below && bright[i] > middle * 1.3)
            rises++, below = 0;
    }
    printf("    PD alone: %u rises of the brightness in %u periods\n", rises, cycles_in);
    check("PD alone: the brightness rises and falls at the modulator's rate (13.75 periods in the second: 13 or 14 rises)", rises >= 13u && rises <= 14u && cycles_in == 13u);
    check("and never over a full sample", peak_in(mono, 0, SECOND) <= 32767);
}

/* every wave, every depth at 127 at once, five pitches, the depths jumping: never over a full sample; a depth jump 0 <-> 127 or 0 <-> 40 between calls makes no click (round 1's bound: no more
 * than the wave at rest with either depth, and a quarter more for the glide) */
static void pd_mod_level_tests(void)
{
    static const uint8_t pitches[5] = { 0, 30, 60, 96, 127 };
    uint32_t w, p, k, i, e;
    int ok = 1;
    for (w = 0; w < 3u; w++)
        for (p = 0; p < 5u; p++) {
            pd_mod_start(pd_waves[w], pitches[p], 127, pitches[p] > 12u ? pitches[p] - 12u : 0u, 127, 127, 127);
            for (i = 0; i < 40u; i++) {
                pd_depth[i % 3u] = (uint8_t)(i % 2u ? 127u : 0u);
                pd_calls(i, 1);
            }
            ok &= peak_in(mono, 0, 40u * DRONE_BLOCK_FRAMES) <= 32767;
        }
    check("a PD wave with its modulator never goes over a full sample: every depth, pitches 0 .. 127, the depths jumping between calls", ok);
    for (k = 0, ok = 1; k < 6u; k++) {           /* each depth jumping 0 <-> 127, then 0 <-> 40 */
        uint32_t top = k < 3u ? 127u : 40u;
        int32_t at_rest = 0, jumping;
        for (e = 0; e < 2u; e++) {
            pd_mod_start(DRONE_PD_SAW, 45, 64, 45, 0, 0, 0);
            pd_depth[k % 3u] = (uint8_t)(e ? top : 0u);
            pd_calls(0, 20);
            at_rest = pd_most_step(0, 20u * DRONE_BLOCK_FRAMES) > at_rest ? pd_most_step(0, 20u * DRONE_BLOCK_FRAMES) : at_rest;
        }
        pd_mod_start(DRONE_PD_SAW, 45, 64, 45, 0, 0, 0);
        for (i = 0; i < 60u; i++) {
            pd_depth[k % 3u] = (uint8_t)(i / 3u % 2u ? top : 0u);
            pd_calls(i, 1);
        }
        jumping = pd_most_step(0, 60u * DRONE_BLOCK_FRAMES);
        printf("    the modulator's depth %u jumping 0 <-> %u: the largest step %d, at rest %d\n", k % 3u, top, jumping, at_rest);
        ok &= jumping <= at_rest + at_rest / 4;
    }
    check("a jump of a modulator's depth between two calls makes no click", ok);
}

/* the shape's tables: every 1/256 of a step of the amount within 0.35 % of the exact value, and the two parts of the knee each reach the half cycle there (rise * knee and
 * fall * (1 - knee) at least half), so that PD SAW never jumps at its knee; and the bank moves a modulator's depths, as a source's values */
static void pd_mod_table_tests(void)
{
    static drone_voice_controls_t one;
    int32_t knob_now[KNOB_FROM_END] = { 0 };
    uint8_t depth[DRONE_SOURCE_NCTL] = { 9, 9, 9, 9 };
    uint32_t a;
    double worst = 0;
    int meets = 1;
    for (a = 0; a <= DRONE_PD_TOP; a++) {
        double x = a / 256.0, want[5] = { 2147483648.0 * pow(2.0, -6.0 * x / 127.0), 65536.0 * pow(2.0, 6.0 * x / 127.0), 32768.0 / (1.0 - pow(2.0, -1.0 - 6.0 * x / 127.0)),
                                           65536.0 * pow(2.0, 4.0 * x / 127.0), 1048576.0 / (2.0 * M_PI * pow(2.0, 4.0 * x / 127.0)) };
        double got[5] = { drone_pd_at(drone_pd_knee, a, DRONE_PD_SHIFT), drone_pd_at(drone_pd_rise, a, DRONE_PD_SHIFT), drone_pd_at(drone_pd_fall, a, DRONE_PD_FALL_SHIFT),
                          drone_pd_at(drone_pd_ratio, a, DRONE_PD_SHIFT), drone_pd_at(drone_pd_inverse, a, DRONE_PD_SHIFT) };
        uint32_t t;
        meets &= (uint64_t)got[0] * (uint64_t)got[1] >= (1ull << 47) - 65536u && (uint64_t)got[2] * (4294967296ull - (uint64_t)got[0]) >= 1ull << 47;
        for (t = 0; t < 5u; t++)
            worst = fabs(got[t] - want[t]) / want[t] > worst ? fabs(got[t] - want[t]) / want[t] : worst;
    }
    printf("    the PD tables: at most %.4f %% from the exact value\n", worst * 100.0);
    check("the PD shape's tables, a straight line between two entries: within 0.35 % of the exact value at every 1/256 of a step", worst < 0.0035);
    check("and PD SAW's two parts each reach the half cycle at the knee, at every amount: no jump there", meets);
    one.block[0] = block_of(DRONE_BLOCK_VCO, DRONE_PD_SAW, 45, 64, 64);
    drone_voice_sources(&one, knob_now, depth);
    check("a voice with neither a source nor a modulator: its source values are 0", !depth[0] && !depth[1] && !depth[2] && !depth[3]);
    one.block[1] = block_of(DRONE_BLOCK_VCO, DRONE_MOD, 45, 64, 64);
    one.source[DRONE_MOD_PHASE] = 10;
    cable(one.banked_mod[DRONE_BANKED_SOURCE + DRONE_MOD_PD], KNOB_FROM_LFO + 0, 50);
    knob_now[KNOB_FROM_LFO] = 32767;
    drone_voice_sources(&one, knob_now, depth);
    check("with a modulator they are worked out, and the bank moves them as a source's: PD 0 + 63.5 (a cable falls 1/256 short), PHASE 10",
          depth[DRONE_MOD_PD] >= 63 && depth[DRONE_MOD_PD] <= 64 && depth[DRONE_MOD_PHASE] == 10);
}

/* the voice's noise onto a PD wave's modulator (Kevin, 2026-12-15: "apply only to vco 2 freq"): its frequency, by `noise_to` */
static int16_t pd_noise[DRONE_BLOCK_FRAMES];
static void pd_noise_start(uint32_t wave, int32_t level, uint32_t depth, uint32_t mod_pd)     /* the noise here: steps of 32 frames, up and down by `level`; the modulator onto the amount by mod_pd */
{
    uint32_t i;
    pd_mod_start(wave, 45, 64, 45, 0, 0, mod_pd);
    for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
        pd_noise[i] = (int16_t)(i / 32u % 2u ? -level : level);
    engine.voice[0].noise_now = pd_noise;
    pd_voice.noise_to = (uint8_t)depth;
}
static int pd_noise_same(uint32_t wave, int32_t level, uint32_t depth, uint32_t mod_pd)        /* with that noise, the same 20 calls as with none, to the bit */
{
    static int32_t alone[20u * DRONE_BLOCK_FRAMES];
    pd_mod_start(wave, 45, 64, 45, 0, 0, mod_pd);
    pd_calls(0, 20);
    memcpy(alone, mono, sizeof alone);
    pd_noise_start(wave, level, depth, mod_pd);
    pd_calls(0, 20);
    return !memcmp(alone, mono, sizeof alone);
}
/* the whole engine, as REED is: the noise runs for `noise_to` alone, with none into the sound, and it rests when that is back at 0; the voice sounds on */
static int pd_noise_runs(uint32_t depth)
{
    static drone_controls_t c;
    static int32_t out_two[2u * DRONE_BLOCK_FRAMES];
    const drone_voice_t *v = &engine.voice[0];
    uint32_t n, i, heard = 0;
    int ok = 1;
    memset(&c, 0, sizeof c);
    drone_init(&engine);
    c.master = DRONE_MASTER_MAX;
    c.voice[0].on = 1;
    c.voice[0].param[DRONE_LEVEL] = 64, c.voice[0].param[DRONE_FADE] = 127;
    c.voice[0].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_PD_RESO, 45, 64, 64);
    c.voice[0].block[1] = block_of(DRONE_BLOCK_VCO, DRONE_MOD, 45, 64, 64);
    c.voice[0].noise_own[DRONE_NOISE_RATE] = 90, c.voice[0].noise_own[DRONE_NOISE_BITS] = 11;
    for (n = 0; n < 60u; n++) {
        c.voice[0].noise_to = (uint8_t)(n < 30u ? depth : 0);
        drone_render(&engine, &c, out_two, DRONE_BLOCK_FRAMES);
        if (n == 20u)
            ok &= (v->noise_now != 0) == (depth != 0) && (v->noise.phase != 0) == (depth != 0);
    }
    for (i = 0; i < 2u * DRONE_BLOCK_FRAMES; i++)
        heard |= (uint32_t)(out_two[i] != 0);
    return ok && v->noise_now == 0 && heard;
}
static void pd_noise_tests(void)
{
    uint32_t w, heard = 1, quiet = 1, held = 1;
    for (w = 0; w < 3u; w++) {
        quiet &= pd_noise_same(pd_waves[w], 32767, 0, 40) && pd_noise_same(pd_waves[w], 0, 127, 40) && pd_noise_same(pd_waves[w], 32767, 60, 0);
        heard &= !pd_noise_same(pd_waves[w], 32767, 60, 40);
        pd_noise_start(pd_waves[w], 32767, 255, 127);       /* past its top: its low seven bits */
        pd_calls(0, PD_CALLS_SECOND);
        held &= peak_in(mono, 0, PD_CALLS_SECOND * DRONE_BLOCK_FRAMES) <= 32768;
    }
    check("a PD wave with its noise's depth at 0, or a noise that is 0, or one onto a modulator that moves nothing: the same frames as with none, to the bit", quiet);
    check("the noise onto the modulator's frequency is heard, on the three PD waves", heard);
    check("at its top: the wave stays within a full sample", held);
    check("the engine runs the noise for its depth alone, and rests it when that is back at 0; the voice sounds on", pd_noise_runs(80) && pd_noise_runs(0));
}
/* ---- PD RESO backward (Kevin, 2026-12-16: "create a switch to revert the resonance waive form, like it is backward"): the voice's `pd_back`, each cycle read from its end ---- */
/* PD RESO's exact wave at the phase `phase` (2^32 a cycle) and the ratio r, in samples: a sine r times the note that fades out over the cycle, less its mean; `back`: read from the end */
static double pd_reso_exact(uint32_t phase, double r, int back)
{
    double p = (back ? ~phase : phase) / 4294967296.0, k = 2.0 * M_PI * r;
    return 32767.0 * (sin(k * p) * (1.0 - p) - (1.0 / k - sin(k) / (k * k)));
}
static uint32_t pd_back_phase(uint32_t i, uint32_t frames)      /* the VCO's phase at the frame i of mono[], from where its block is after `frames` of them at one pitch */
{
    const drone_block_t *b = &engine.voice[0].block[0];
    return b->phase - (frames - 1u - i) * b->phase_step;
}
/* how many of mono[from .. to) are further than `near` from the exact wave read as `back` */
static uint32_t pd_reso_off(uint32_t from, uint32_t to, uint32_t frames, double r, int back, double near)
{
    uint32_t i, off = 0;
    for (i = from; i < to; i++)
        off += fabs(mono[i] - pd_reso_exact(pd_back_phase(i, frames), r, back)) > near;
    return off;
}
/* the first frame from `from` where the phase went round, and that is not a call's first one (the wave goes over there: drone_pd_reso) */
static uint32_t pd_back_turn(uint32_t from, uint32_t frames)
{
    uint32_t i;
    for (i = from; i < frames; i++)
        if (i % DRONE_BLOCK_FRAMES && pd_back_phase(i, frames) < pd_back_phase(i - 1u, frames))
            return i;
    return frames;
}
static void pd_back_tests(void)
{
    static int32_t forward[20u * DRONE_BLOCK_FRAMES];
    const uint32_t part = 20u * DRONE_BLOCK_FRAMES, frames = 3u * part;
    const double r = pow(2.0, 4.0 * 64.0 / 127.0), near = 100.0;
    uint32_t w, to_back, to_forward, same = 1;
    int32_t steady;
    pd_start(DRONE_PD_RESO, 33, 64);
    pd_calls(0, 20);
    steady = pd_most_step(0, part);
    check("PD RESO forward is its exact wave: a sine r times the note that fades out over each cycle",
          !pd_reso_off(0, part, part, r, 0, near) && pd_reso_off(0, part, part, r, 1, near) > part / 2u);
    pd_start(DRONE_PD_RESO, 33, 64);
    pd_voice.pd_back = 1;
    pd_calls(0, 20);
    check("PD RESO backward from rest: the same cycle read from its end, the sine fades in", !pd_reso_off(0, part, part, r, 1, near));
    pd_start(DRONE_PD_RESO, 33, 64);            /* the switch moved while it sounds: forward, backward, forward */
    pd_calls(0, 20);
    pd_voice.pd_back = 255;                     /* its low bit */
    pd_calls(20, 20);
    pd_voice.pd_back = 0;
    pd_calls(40, 20);
    to_back = pd_back_turn(part, frames), to_forward = pd_back_turn(2u * part, frames);
    check("the switch moved while it sounds: the wave goes over where its phase next goes round, within two cycles, each way",
          to_back < part + 2u * 802u && to_forward < 2u * part + 2u * 802u && !pd_reso_off(0, to_back, frames, r, 0, near)
          && !pd_reso_off(to_back, to_forward, frames, r, 1, near) && !pd_reso_off(to_forward, frames, frames, r, 0, near));
    check("and no click: no move from a frame to the next larger than the steady wave's (5 % of room)", pd_most_step(0, frames) <= steady + steady / 20);
    for (w = 0; w < 2u; w++) {                  /* PD SAW and PD SQUARE have no backward */
        pd_mod_start(pd_waves[w], 45, 64, 45, 40, 40, 40);
        pd_calls(0, 20);
        memcpy(forward, mono, sizeof forward);
        pd_mod_start(pd_waves[w], 45, 64, 45, 40, 40, 40);
        pd_voice.pd_back = 1;
        pd_calls(0, 20);
        same &= !memcmp(forward, mono, sizeof forward);
    }
    check("PD SAW and PD SQUARE with the switch: the same frames, to the bit", same);
    pd_mod_start(DRONE_PD_RESO, 45, 127, 33, 127, 127, 127);
    pd_voice.pd_back = 1;
    pd_calls(0, PD_CALLS_SECOND);
    check("PD RESO backward with its modulator's three depths at their top: within a full sample", peak_in(mono, 0, SECOND) <= 32768);
}
/* ---- the modulator's sync to its PD wave (Kevin, 2026-12-16: "add on/off to sync vco 2 to 1 where the pitch will easyly snap into sync but can also be a bit flexible and get
 * out of sync", then his D10: "Pull: locks near a ratio, slips when further"): the voice's `mod_sync`. The wave pulls its modulator to the nearest simple ratio of their
 * frequencies: within half a semitone of it the modulator locks, further it slips ---- */
static double pd_sync_ratio, pd_sync_drift;     /* over the last `window` calls of three seconds: the modulator's turns for one of the wave's, and the most that q of its phase
                                                 * less p of the wave's moved from where it was at the window's start, in cycles (pd_sync_run) */
/* three seconds of a PD RESO at the note 24 with its modulator `fine` (1/128 semitone, 0.78 cent) from the note 24 + `semitones`, the sync `on`; both stay under a cycle a call,
 * so their turns are counted. The oscillator itself, at any pitch: through a voice the synced modulator is on a ratio always (pd_sync_ratio_tests) */
static void pd_sync_run(int32_t semitones, int32_t fine, uint32_t on, uint32_t p, uint32_t q, uint32_t window)
{
    static drone_block_t wave_block, mod_block;
    static int32_t out[DRONE_BLOCK_FRAMES];
    static const uint8_t depth[DRONE_SOURCE_NCTL] = { [DRONE_MOD_PD] = 40 };
    const drone_block_t *wave = &wave_block, *mod = &mod_block;
    const drone_mod_t with = { .block = &mod_block, .step_to = drone_step_q8((24 + semitones) * 256 + fine * 2), .depth = depth, .sync = (uint8_t)on };
    const uint32_t calls = 3u * PD_CALLS_SECOND;
    double wave_turns = 0, mod_turns = 0, drift = 0;
    uint32_t n, wave_was, mod_was, held = 0;
    memset(&wave_block, 0, sizeof wave_block), memset(&mod_block, 0, sizeof mod_block);
    wave_block.phase_step = drone_step_q8(24 * 256);
    mod_block.type = DRONE_BLOCK_VCO, mod_block.kind = DRONE_MOD;
    for (n = 0; n < calls; n++) {
        wave_was = wave->phase, mod_was = mod->phase;
        memset(out, 0, sizeof out);
        drone_pd_oscillator(&wave_block, DRONE_PD_RESO, drone_step_q8(24 * 256), 64 * 256, n == 0u, with, out, DRONE_BLOCK_FRAMES, 0, 0);
        mod_block.moving = 1;
        if (n < calls - window)
            continue;
        if (n == calls - window)
            held = q * mod->phase - p * wave->phase;
        wave_turns += (uint32_t)(wave->phase - wave_was) / 4294967296.0, mod_turns += (uint32_t)(mod->phase - mod_was) / 4294967296.0;
        drift = fabs((int32_t)(q * mod->phase - p * wave->phase - held) / 4294967296.0) > drift ? fabs((int32_t)(q * mod->phase - p * wave->phase - held) / 4294967296.0) : drift;
    }
    pd_sync_ratio = mod_turns / wave_turns, pd_sync_drift = drift;
}
static int pd_sync_locked(int32_t semitones, int32_t fine, uint32_t p, uint32_t q)      /* with the sync on: p turns of the modulator for q of the wave, and their phases held together */
{
    pd_sync_run(semitones, fine, 1, p, q, 100);
    return fabs(pd_sync_ratio * q / p - 1.0) < 0.0002 && pd_sync_drift < 0.01;
}
/* through a voice, with the sync on, the modulator is on the simple ratio of the wave's frequency nearest to its own pitch, and nowhere else (Kevin, 2026-12-16: "ok just snap
 * it, now in between when sync"; his D13: "Ratios only: 11 places, always locked") */
static uint32_t pd_sync_step(uint32_t wave_fine, int32_t semitones, int32_t fine, uint32_t on)      /* the modulator's phase step after 3 calls */
{
    pd_mod_start(DRONE_PD_RESO, 24, 64, (uint32_t)(24 + semitones), 0, 0, 40);
    pd_voice.block[0].param[DRONE_VCO_FINE] = (uint8_t)wave_fine;
    pd_voice.block[1].param[DRONE_VCO_FINE] = (uint8_t)(64 + fine);
    pd_voice.mod_sync = (uint8_t)on;
    pd_calls(0, 3);
    return engine.voice[0].block[1].phase_step;
}
static uint32_t pd_sync_at(uint32_t wave_fine, uint32_t p, uint32_t q)     /* p turns for q of a wave at the note 24 and that fine tuning, to the step */
{
    uint32_t wave = drone_pitch_step(24, wave_fine);
    return wave / q * p + wave % q * p / q;
}
static void pd_sync_ratio_tests(void)
{
    static const struct { int32_t semitones, fine; uint32_t p, q; } places[] = {
        { 0, 51, 1, 1 }, { 0, -51, 1, 1 }, { 1, -51, 1, 1 }, { 2, 0, 1, 1 }, { 3, 0, 4, 3 }, { 5, 0, 4, 3 }, { 7, 0, 3, 2 }, { 9, 0, 3, 2 }, { 10, 0, 2, 1 }, { 12, 26, 2, 1 },
        { 15, 0, 2, 1 }, { 16, 0, 3, 1 }, { 19, 0, 3, 1 }, { 22, 0, 4, 1 }, { 24, 20, 4, 1 }, { -2, 0, 1, 1 }, { -3, 0, 3, 4 }, { -5, 0, 3, 4 }, { -7, 0, 2, 3 }, { -9, 0, 2, 3 },
        { -10, 0, 1, 2 }, { -12, -26, 1, 2 }, { -15, 0, 1, 2 }, { -16, 0, 1, 3 }, { -19, 0, 1, 3 }, { -22, 0, 1, 4 }, { -24, -20, 1, 4 } };
    uint32_t n, ok = 1, seen = 0;
    check("with no sync the modulator's pitch is free, each of its fine steps another pitch", pd_sync_step(64, 0, 51, 0) == drone_pitch_step(24, 115)
          && pd_sync_step(64, 1, -51, 0) == drone_pitch_step(25, 13));
    for (n = 0; n < sizeof places / sizeof places[0]; n++) {
        ok &= pd_sync_step(64, places[n].semitones, places[n].fine, 1) == pd_sync_at(64, places[n].p, places[n].q);
        seen |= 1u << (places[n].p * 4u + places[n].q);
    }
    check("the sync on: over its two octaves each way the modulator is on the nearest of 11 ratios of the wave's frequency, to the step, whatever its fine pitch", ok
          && seen == (1u << 5 | 1u << 6 | 1u << 7 | 1u << 8 | 1u << 9 | 1u << 11 | 1u << 13 | 1u << 14 | 1u << 16 | 1u << 17 | 1u << 19));
    check("the ratio is of the wave as it is tuned: a wave 12 cents up, the modulator near 7 semitones, is 3 turns for 2 of that wave",
          pd_sync_step(80, 7, 0, DRONE_SYNC_RATIO) == pd_sync_at(80, 3, 2) && pd_sync_step(80, 7, 0, 0) == drone_pitch_step(31, 64));
    check("a sync value that is none of the three is no sync", pd_sync_step(64, 7, 20, 3) == drone_pitch_step(31, 84) && pd_sync_step(64, 7, 20, 255) == drone_pitch_step(31, 84));
    pd_mod_start(DRONE_PD_SAW, 24, 64, 24, 0, 0, 40);          /* a voice whose modulator is 40 cents off: with the sync it is on the wave's pitch, and locks to it */
    pd_voice.block[1].param[DRONE_VCO_FINE] = 115;
    pd_voice.mod_sync = 1;
    pd_calls(0, 40);
    check("and there it locks fast: after a quarter of a second the two phases turn together", engine.voice[0].block[1].phase_step == engine.voice[0].block[0].phase_step
          && abs((int32_t)(engine.voice[0].block[1].phase - engine.voice[0].block[0].phase)) < (1 << 24));
    pd_voice.block[1] = block_of(DRONE_BLOCK_VCO, DRONE_MOD, 24 + 12, 64, 0);      /* the pitch moved to another ratio while it sounds: there, and locked again */
    pd_calls(40, 40);
    /* a step that glided there stops within a frame's share of it (drone_step_change rounds its moves): the pull holds that */
    check("its pitch moved near the octave: two turns for one, locked again after a quarter of a second",
          abs((int32_t)(engine.voice[0].block[1].phase_step - 2u * engine.voice[0].block[0].phase_step)) < (int32_t)DRONE_BLOCK_FRAMES
          && abs((int32_t)(engine.voice[0].block[1].phase - 2u * engine.voice[0].block[0].phase)) < (1 << 24));
}
static void pd_sync_tests(void)
{
    static int32_t off[40u * DRONE_BLOCK_FRAMES];
    const uint32_t part = 20u * DRONE_BLOCK_FRAMES;
    int32_t steady;
    pd_sync_run(0, 4, 0, 1, 1, 100);
    check("with no sync the modulator is free: 3 cents above the wave, it turns 3 cents faster, and their phases part", fabs(1200.0 * log2(pd_sync_ratio) - 3.1) < 0.3 && pd_sync_drift > 0.02);
    check("the sync on: 3 cents from the wave it locks to it, one turn for one, their phases held together", pd_sync_locked(0, 4, 1, 1));
    check("it locks from 40 cents above and from 40 cents under, and from a semitone and a half", pd_sync_locked(0, 51, 1, 1) && pd_sync_locked(0, -51, 1, 1) && pd_sync_locked(1, 64, 1, 1));
    check("near the octave above it locks at two turns for one, near the octave under at one for two", pd_sync_locked(12, 26, 2, 1) && pd_sync_locked(-12, -26, 1, 2));
    check("and at the other simple ratios in its two octaves each way: 3 for 2, 2 for 3, 4 for 3, 3 for 4, 3 and 4 for 1, 1 for 3 and 4", pd_sync_locked(7, 13, 3, 2)
          && pd_sync_locked(-7, -13, 2, 3) && pd_sync_locked(5, 13, 4, 3) && pd_sync_locked(-5, -13, 3, 4) && pd_sync_locked(19, 13, 3, 1) && pd_sync_locked(24, -19, 4, 1)
          && pd_sync_locked(-19, -13, 1, 3) && pd_sync_locked(-24, 19, 1, 4));
    pd_mod_start(DRONE_PD_RESO, 33, 64, 33, 60, 60, 40);        /* the switch moved while it sounds: off, on, off */
    pd_voice.block[1].param[DRONE_VCO_FINE] = 90;
    pd_calls(0, 40);
    memcpy(off, mono, sizeof off);
    steady = pd_most_step(0, 2u * part);
    pd_mod_start(DRONE_PD_RESO, 33, 64, 33, 60, 60, 40);
    pd_voice.block[1].param[DRONE_VCO_FINE] = 90;
    pd_calls(0, 20);
    pd_voice.mod_sync = DRONE_SYNC_RATIO;
    pd_calls(20, 20);
    pd_voice.mod_sync = 0;
    pd_calls(40, 20);
    check("the switch moved while it sounds: the same frames as with none before it, others with it, and no move from a frame to the next larger than without (10 % of room)",
          !memcmp(off, mono, part * sizeof mono[0]) && memcmp(off + part, mono + part, part * sizeof mono[0]) != 0 && pd_most_step(0, 3u * part) <= steady + steady / 10);
    pd_mod_start(DRONE_PD_RESO, 45, 127, 33, 127, 127, 127);
    pd_voice.mod_sync = 1;
    pd_calls(0, PD_CALLS_SECOND);
    check("the sync on with the modulator's three depths at their top: within a full sample", peak_in(mono, 0, SECOND) <= 32768);
}
/* the hard sync (Kevin, 2026-12-16: "add 3option hard sync"): mod_sync at DRONE_SYNC_HARD, the modulator starts again each time the wave's phase goes round, at any pitch */
/* 100 calls of a PD RESO at the note 24, its modulator at 24 + `semitones` and FINE 90 (free: on no ratio), the sync at `mode`, the modulator onto the phase and the PD amount.
 * Gives the most that the modulator's phase was, at a call's end, from the wave's phase times their two steps' ratio (where a modulator that started with the wave's cycle is),
 * in cycles */
static double pd_hard_gap(int32_t semitones, uint32_t mode)
{
    const drone_block_t *wave = &engine.voice[0].block[0], *mod = &engine.voice[0].block[1];
    double most = 0;
    uint32_t n;
    pd_mod_start(DRONE_PD_RESO, 24, 64, (uint32_t)(24 + semitones), 40, 0, 40);
    pd_voice.block[1].param[DRONE_VCO_FINE] = 90;
    pd_voice.mod_sync = (uint8_t)mode;
    for (n = 0; n < 100u; n++) {
        double gap;
        pd_calls(0, 1);
        gap = fabs((int32_t)(mod->phase - (uint32_t)((uint64_t)wave->phase * mod->phase_step / wave->phase_step)) / 4294967296.0);
        most = n >= 10u && gap > most ? gap : most;
    }
    return most;
}
static void pd_hard_tests(void)
{
    static int32_t free_run[40u * DRONE_BLOCK_FRAMES];
    const uint32_t part = 20u * DRONE_BLOCK_FRAMES;
    double step_part = (double)drone_pitch_step(24 + 19, 90) / 4294967296.0;
    check("the hard sync: the modulator starts again with each cycle of the wave, at a pitch on no ratio, above the wave and under it (within a tenth of one of its frames)",
          pd_hard_gap(7, DRONE_SYNC_HARD) < drone_pitch_step(31, 90) / 4294967296.0 / 10.0 && pd_hard_gap(19, DRONE_SYNC_HARD) < step_part / 10.0
          && pd_hard_gap(-7, DRONE_SYNC_HARD) < drone_pitch_step(17, 90) / 4294967296.0 / 10.0 + 1e-6);
    check("with no sync it does not, and on a ratio it is not at the wave's start either", pd_hard_gap(7, 0) > 0.01 && pd_hard_gap(7, DRONE_SYNC_RATIO) > 0.001);
    check("its pitch stays free with the hard sync: its own step, on no ratio", pd_sync_step(64, 7, 26, DRONE_SYNC_HARD) == drone_pitch_step(31, 90)
          && pd_sync_step(64, 7, 26, DRONE_SYNC_RATIO) != drone_pitch_step(31, 90));
    pd_mod_start(DRONE_PD_RESO, 24, 64, 31, 40, 0, 40);         /* the switch moved while it sounds: none, then hard */
    pd_voice.block[1].param[DRONE_VCO_FINE] = 90;
    pd_calls(0, 40);
    memcpy(free_run, mono, sizeof free_run);
    pd_mod_start(DRONE_PD_RESO, 24, 64, 31, 40, 0, 40);
    pd_voice.block[1].param[DRONE_VCO_FINE] = 90;
    pd_calls(0, 20);
    pd_voice.mod_sync = DRONE_SYNC_HARD;
    pd_calls(20, 20);
    check("the hard sync is heard: the same frames as with none before it, others from the call it is on",
          !memcmp(free_run, mono, part * sizeof mono[0]) && memcmp(free_run + part, mono + part, part * sizeof mono[0]) != 0);
    pd_mod_start(DRONE_PD_RESO, 45, 127, 33, 127, 127, 127);
    pd_voice.mod_sync = DRONE_SYNC_HARD;
    pd_calls(0, PD_CALLS_SECOND);
    check("the hard sync with the modulator's three depths at their top (the wave's phase runs back too): within a full sample", peak_in(mono, 0, SECOND) <= 32768);
}
/* ---- every PD wave's frames, pinned (Kevin's D20, 2026-12-17: "Exact cuts, then one flash"): one hash of the frames and of the two blocks' states over 2000 runs of 16 calls.
 * Each run has settings of its own, which hold, or move now and then, or move every call: the three waves, a modulator or none, its three depths, the sync's values, the noise,
 * a bend, backward, a short call. The hash is the engine's at c351c4d, before its loops were made faster: a cut of the load that changes one sample fails here ---- */
#define PD_PIN_HASH 0x0C8467FFu
typedef struct {
    uint32_t wave, pitch_q8, mod_pitch_q8, sync, noise_depth, back, has_mod, has_noise, has_bend;
    int32_t amount_q8, bend_depth;
    uint8_t depth[DRONE_SOURCE_NCTL];
} pd_pin_t;
static uint32_t pd_pin_seed;
static uint32_t pd_pin_next(void)               /* xorshift: the same numbers on every computer */
{
    pd_pin_seed ^= pd_pin_seed << 13, pd_pin_seed ^= pd_pin_seed >> 17, pd_pin_seed ^= pd_pin_seed << 5;
    return pd_pin_seed;
}
static uint32_t pd_pin_hash(uint32_t hash, const void *bytes, size_t n)
{
    const uint8_t *b = bytes;
    while (n--)
        hash = (hash ^ *b++) * 16777619u;
    return hash;
}
static uint8_t pd_pin_depth(void)               /* often 0, now and then the top, else any */
{
    uint32_t r = pd_pin_next() % 8u;
    return (uint8_t)(r < 3u ? 0u : r == 3u ? 127u : pd_pin_next() % 128u);
}
static void pd_pin_move(pd_pin_t *s, uint32_t what)      /* new values for the settings of `what`, a bit each */
{
    if (what & 1u) s->pitch_q8 = pd_pin_next() % (120u * 256u);
    if (what & 2u) s->mod_pitch_q8 = pd_pin_next() % (127u * 256u);
    if (what & 4u) s->amount_q8 = (int32_t)(pd_pin_next() % (140u * 256u)) - 6 * 256;       /* past both ends: the oscillator holds it */
    if (what & 8u) s->depth[DRONE_MOD_PHASE] = pd_pin_depth();
    if (what & 16u) s->depth[DRONE_MOD_FREQ] = pd_pin_depth();
    if (what & 32u) s->depth[DRONE_MOD_PD] = pd_pin_depth();
    if (what & 64u) s->sync = pd_pin_next() % 4u;
    if (what & 128u) s->has_noise = pd_pin_next() % 3u == 0u, s->noise_depth = pd_pin_depth();
    if (what & 256u) s->back = pd_pin_next() % 4u;
    if (what & 512u) s->has_bend = pd_pin_next() % 4u == 0u, s->bend_depth = (int32_t)(pd_pin_next() % 256u) - 128;
}
static uint32_t pd_pin_run(uint32_t hash)       /* one run: 16 calls of a PD wave from rest, onto what `out` has */
{
    static int16_t noise[DRONE_BLOCK_FRAMES], bend[DRONE_BLOCK_FRAMES];
    static int32_t out[DRONE_BLOCK_FRAMES];
    drone_block_t wave, mod_block;
    pd_pin_t s;
    uint32_t call, i, moves = pd_pin_next() % 3u;       /* the settings hold, or one moves in a call of three, or one moves every call */
    memset(&wave, 0, sizeof wave), memset(&mod_block, 0, sizeof mod_block), memset(&s, 0, sizeof s);
    s.wave = DRONE_PD_SAW + pd_pin_next() % 3u, s.has_mod = pd_pin_next() % 5u != 0u;
    pd_pin_move(&s, 0xFFFFu);
    mod_block.type = DRONE_BLOCK_VCO, mod_block.kind = DRONE_MOD;
    wave.phase = pd_pin_next(), mod_block.phase = pd_pin_next(), wave.phase_step = drone_step_q8((int32_t)s.pitch_q8);
    for (call = 0; call < 16u; call++) {
        uint32_t frames = pd_pin_next() % 4u ? DRONE_BLOCK_FRAMES : 1u + pd_pin_next() % DRONE_BLOCK_FRAMES;
        drone_mod_t mod = { .depth = s.depth };
        if (call && (moves == 2u || (moves == 1u && pd_pin_next() % 3u == 0u)))
            pd_pin_move(&s, 1u << pd_pin_next() % 12u);
        for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
            noise[i] = (int16_t)pd_pin_next(), bend[i] = (int16_t)pd_pin_next(), out[i] = (int32_t)(pd_pin_next() % 2001u) - 1000;
        mod.sync = (uint8_t)s.sync, mod.back = (uint8_t)s.back;
        if (s.has_mod)
            mod.block = &mod_block, mod.step_to = drone_step_q8((int32_t)s.mod_pitch_q8);
        if (s.has_noise)
            mod.noise = noise, mod.noise_depth = (uint8_t)s.noise_depth;
        drone_pd_oscillator(&wave, s.wave, drone_step_q8((int32_t)s.pitch_q8), s.amount_q8, call == 0u, mod, out, frames, s.has_bend ? bend : 0, s.bend_depth);
        mod_block.moving = (uint8_t)(s.has_mod && pd_pin_next() % 16u != 0u);       /* now and then the modulator starts again, its depths at once */
        hash = pd_pin_hash(hash, out, frames * sizeof out[0]);
        hash = pd_pin_hash(hash, &wave.phase, sizeof wave.phase), hash = pd_pin_hash(hash, &wave.phase_step, sizeof wave.phase_step);
        hash = pd_pin_hash(hash, wave.state, sizeof wave.state), hash = pd_pin_hash(hash, &wave.back, sizeof wave.back);
        hash = pd_pin_hash(hash, &mod_block.phase, sizeof mod_block.phase), hash = pd_pin_hash(hash, &mod_block.phase_step, sizeof mod_block.phase_step);
        hash = pd_pin_hash(hash, mod_block.state, sizeof mod_block.state);
    }
    return hash;
}
static void pd_pin_tests(void)
{
    uint32_t n, hash = 2166136261u;
    pd_pin_seed = 1u;
    for (n = 0; n < 2000u; n++)
        hash = pd_pin_run(hash);
    if (hash != PD_PIN_HASH)
        printf("the PD waves' frames: the hash is 0x%08X, pinned 0x%08X\n", hash, PD_PIN_HASH);
    check("the three PD waves, with and without a modulator, its depths, the sync, the noise, a bend and backward: every frame as pinned, to the bit", hash == PD_PIN_HASH);
}
static void pd_mod_tests(void)
{
    pd_pin_tests();
    pd_back_tests();
    pd_hard_tests();
    pd_sync_tests();
    pd_sync_ratio_tests();
    pd_mod_pitch_tests();
    pd_noise_tests();
    pd_mod_quiet_tests();
    pd_mod_phase_tests();
    pd_mod_freq_tests();
    pd_mod_pd_tests();
    pd_mod_level_tests();
    pd_mod_table_tests();
}

/* ---- the two sides (Kevin, 2026-12-17: the voices on the FM-1's two cores, the render in half the time with no sample changed) ----
 * Random settings, each rendered with every voice and the kick on side 0 (the reference), then again with other assignments: all on side 1, the two that
 * alternate, 20 random ones, a new random one each call, and the policy with random costs of the call before. Each run renders the two sides in both orders
 * (0 then 1, and 1 then 0), as two cores can end in any order: a side that read what the other one writes would differ in one of the two. Every frame out
 * must be the reference's, and so must the engine's state at the end of the run, to the bit. The BOW and the voice it takes are always on one side ---- */
#define SIDES_SETTINGS 24u
#define SIDES_CALLS 16u
#define SIDES_FIXED 23u                         /* all on side 1, the two that alternate, and 20 random */
#define SIDES_RUNS (SIDES_FIXED + 4u)           /* and two with a new mask each call, two with the policy on random costs */
#define SIDES_ALL ((1u << (DRONE_VOICES + 1u)) - 1u)
static uint32_t sides_seed;
static uint32_t sides_next(void)                /* xorshift: the same numbers on every computer */
{
    sides_seed ^= sides_seed << 13, sides_seed ^= sides_seed >> 17, sides_seed ^= sides_seed << 5;
    return sides_seed;
}
static uint32_t sides_below(uint32_t n) { return sides_next() % n; }
static uint8_t sides_often_0(void) { return (uint8_t)(sides_below(3) ? 0u : sides_below(128)); }
static int8_t sides_amount(void) { return (int8_t)(sides_below(4) ? 0 : (int32_t)sides_below(201) - 100); }
/* a random cable: its amount, then its knob's place `count` numbers below `place` (one or two of them), then its source below `sources` from `first`: the numbers in the order in which the
 * rows' assignment drew them before step 2 (the amount first), so that the settings after them are the same (cables_tests). On a knob that is full (rare) it is refused, as the panel refuses it */
static void sides_cable(knob_mod_t *mod, uint32_t count, const uint32_t *place, uint32_t first, uint32_t sources)
{
    int32_t amount = sides_amount();
    uint32_t at = 0, k;
    for (k = 0; k < count; k++)
        at = at * place[k] + sides_below(place[k]);
    if (!knob_mod_set(&mod[at * KNOB_MODS], first + sides_below(sources), amount))
        return;                                 /* refused: the knob keeps its three */
}
static void sides_blocks(drone_voice_controls_t *v, uint32_t n)       /* a chain: a VCO first (the BOW's STRING now and then on OP5), then any blocks */
{
    static const uint8_t first[] = { DRONE_SAW, DRONE_SQUARE, DRONE_TRIANGLE, DRONE_RUNGLER, DRONE_METAL, DRONE_FORMULA, DRONE_PD_SAW, DRONE_PD_SQUARE, DRONE_PD_RESO };
    uint32_t s, p, l;
    for (s = 0; s < DRONE_SLOTS; s++) {
        drone_block_controls_t *b = &v->block[s];
        b->type = (uint8_t)(s ? sides_below(DRONE_NBLOCK) : DRONE_BLOCK_VCO);
        b->kind = (uint8_t)(b->type == DRONE_BLOCK_VCO ? (s ? sides_below(DRONE_NWAVE) : first[sides_below(sizeof first)])
                            : b->type == DRONE_BLOCK_VCF ? sides_below(DRONE_NFILTER) : 0u);
        for (p = 0; p < DRONE_BLOCK_NPARAM; p++)
            for (b->param[p] = (uint8_t)sides_below(128), l = 0; l < DRONE_LFOS; l++)
                b->amount[p][l] = sides_amount();
    }
    if (n == DRONE_STRING_VOICE && sides_below(3))
        v->block[0].kind = DRONE_STRING;
    if (!sides_below(3))                        /* a PD wave with its modulator after it */
        v->block[0].kind = (uint8_t)(DRONE_PD_SAW + sides_below(3)), v->block[1].type = DRONE_BLOCK_VCO, v->block[1].kind = DRONE_MOD;
}
static void sides_voice(drone_voice_controls_t *v, uint32_t n)
{
    uint32_t k, l;
    memset(v, 0, sizeof *v);
    sides_blocks(v, n);
    v->on = sides_below(5) != 0, v->muted = sides_below(6) == 0, v->post = (uint8_t)sides_below(2), v->level_log = (uint8_t)sides_below(2);
    v->param[DRONE_LEVEL] = (uint8_t)(64u + sides_below(64)), v->param[DRONE_FADE] = (uint8_t)sides_below(128);
    v->send = sides_often_0(), v->send_reverb = sides_often_0(), v->duck = sides_often_0(), v->pan = (int8_t)((int32_t)sides_below(129) - 64);
    for (l = 0; l < DRONE_LFOS; l++)
        for (k = 0; k < DRONE_LFO_NPARAM; k++)
            v->lfo[l][k] = (uint8_t)sides_below(128), v->lfo_amount[l][k % DRONE_LFO_NCABLED][k] = sides_amount();
    v->out_amount[sides_below(DRONE_OUT_NCABLED)][sides_below(DRONE_LFOS)] = sides_amount();
    v->fb[DRONE_FB_FROM] = (uint8_t)sides_below(DRONE_SLOTS), v->fb[DRONE_FB_TO] = (uint8_t)sides_below(DRONE_SLOTS);
    v->fb[DRONE_FB_LEVEL] = sides_often_0(), v->fb[DRONE_FB_TIME] = (uint8_t)sides_below(128);
    for (k = 0; k < DRONE_DISRUPTORS; k++)
        v->dis[k] = sides_often_0(), v->dis_to[k] = (uint8_t)sides_below(DRONE_NTO);
    v->fold = sides_often_0(), v->band_low = sides_often_0(), v->band_high_less = sides_often_0(), v->band_shift = (int8_t)((int32_t)sides_below(128) - 64);
    for (k = 0; k < 4u; k++)                    /* a few of the bank's cables, and a route */
        sides_cable(&v->banked_mod[0][0], 1u, (const uint32_t[]){ DRONE_BANKED_FB }, KNOB_FROM_LFO, DRONE_BANK_LFOS);     /* not the feedback cable's five (2026-12-21): their draws would move the stream */
    v->bank_route[0] = (drone_bank_route_t){ (uint8_t)sides_below(DRONE_SLOTS + 1u), (uint8_t)sides_below(DRONE_BLOCK_NPARAM), (int16_t)sides_below(60) };
    for (k = 0; k < DRONE_HOWL_NPARAM; k++)
        v->howl[k] = (uint8_t)sides_below(128);
    v->howl[DRONE_HOWL_MIX] = (uint8_t)(sides_below(2) ? sides_below(128) : 0u);     /* half of the voices want a howl: more than the two there are */
    v->howl_lfo[0] = sides_often_0(), v->howl_lfo[1] = (uint8_t)sides_below(128), v->howl_fine = (uint8_t)sides_below(128);
    v->howl_comp[0] = sides_often_0(), v->howl_invert = (uint8_t)sides_below(2), v->howl_low_last = (uint8_t)sides_below(2);
    v->vca_less = sides_often_0();
    sides_cable(v->vca_mod, 0u, 0, KNOB_FROM_LFO, DRONE_BANK_LFOS);
    sides_cable(v->vca_mod, 0u, 0, KNOB_FROM_ENV, DRONE_ENVS);
    v->noise = sides_often_0(), v->noise_to = sides_often_0(), v->pd_back = (uint8_t)sides_below(2), v->mod_sync = (uint8_t)sides_below(4);
    for (k = 0; k < DRONE_DIS_NPARAM; k++)
        v->noise_own[k] = (uint8_t)sides_below(128);
    for (k = 0; k < DRONE_STRING_NCTL; k++)
        v->string[k] = (uint8_t)sides_below(128);
    for (k = 0; k < DRONE_LOOP_NCTL; k++)
        v->loop[k] = (uint8_t)sides_below(128);
    v->loop[DRONE_LOOP_FEEDBACK] = (uint8_t)(sides_below(3) ? 1u + sides_below(127) : 0u);
    v->loop_source = (uint8_t)sides_below(DRONE_VOICES + 2u);     /* SELF, a voice (its own number too), or past the last */
    for (k = 0; k < DRONE_SOURCE_NCTL; k++)
        v->source[k] = (uint8_t)sides_below(128);
}
/* the designed knobs of half the voices (knob.h, design.h): Kevin's FLOOR's or REED's design on the voice's controls (as they were drawn: the controls before the design; the voice's are then
 * the design applied, as play_voice_patch gives them), its places, and cables at random, some from nothing or past the twelve envelopes (the engine takes them as none). drone_play_start
 * moves the knobs and applies again the values they reach before the sides: the sides read the moved controls */
static uint8_t sides_place[DRONE_VOICES][DESIGN_SLOTS];
static knob_mod_t sides_mod[DRONE_VOICES][DESIGN_SLOTS][KNOB_MODS];
static drone_voice_controls_t sides_unmoved[DRONE_VOICES];
static void sides_knobs_of(drone_controls_t *c, uint32_t n, const design_t *design, uint16_t freq)      /* voice n's controls as the design's before it, the design applied */
{
    sides_unmoved[n] = c->voice[n];
    design_apply(design, sides_place[n], freq, &c->voice[n]);
    c->knobs[n] = (drone_knobs_t){ design, sides_place[n], (const knob_mod_t (*)[KNOB_MODS])sides_mod[n], &sides_unmoved[n],
                                   design_reached(design, (const knob_mod_t (*)[KNOB_MODS])sides_mod[n]), freq };
}
static void sides_knobs(drone_controls_t *c)
{
    uint32_t n, s, m;
    for (n = 0; n < DRONE_VOICES; n++) {
        if (sides_below(2))
            continue;
        for (s = 0; s < DESIGN_SLOTS; s++)
            for (sides_place[n][s] = (uint8_t)sides_below(128), m = 0; m < KNOB_MODS; m++)
                sides_mod[n][s][m] = sides_below(3) ? (knob_mod_t){ 0, 0 } : (knob_mod_t){ (uint8_t)sides_below(KNOB_FROM_END + 2u), sides_amount() };
        sides_knobs_of(c, n, design_of_style[sides_below(2)], (uint16_t)sides_below(17000));
    }
}
static drone_controls_t sides_controls(void)    /* a whole random setting */
{
    drone_controls_t c;
    uint32_t n, k, l;
    memset(&c, 0, sizeof c);
    for (n = 0; n < DRONE_VOICES; n++)
        sides_voice(&c.voice[n], n);
    for (k = 0; k < DRONE_KICK_TAIL; k++)       /* TAIL stays 0 (the plain kick) and draws nothing: the random stream, and so the pins, are the ones of before it */
        c.kick.knob[k] = (uint8_t)sides_below(128), sides_cable(c.kick.knob_mod[k], 0u, 0, KNOB_FROM_LFO, DRONE_BANK_LFOS);
    for (k = 0; k < KICKSEQ_NVALUE; k++)
        c.kick.seq[k] = (uint8_t)sides_below(128);
    c.kick.level = (uint8_t)(64u + sides_below(64)), c.kick.send = sides_often_0(), c.kick.send_reverb = sides_often_0();
    c.kick.post = (uint8_t)sides_below(2), c.kick.muted = sides_below(6) == 0, c.kick.pan = (int8_t)((int32_t)sides_below(129) - 64);
    for (k = 0; k < DRONE_REVERB_NPARAM; k++)
        c.reverb[k] = (uint8_t)sides_below(128);
    for (k = 0; k < DRONE_DELAY_NPARAM; k++)
        c.delay[k] = (uint8_t)sides_below(128);
    for (k = 0; k < DRONE_COMP_NPARAM; k++)
        c.comp[k] = sides_often_0();
    for (k = 0; k < DRONE_DUCK_NPARAM; k++)
        c.duck[k] = (uint8_t)sides_below(128);
    for (k = 0; k < DRONE_DJ_CUTS; k++)
        c.dj_cut[k] = (uint16_t)(sides_below(3) ? 0u : sides_below(127u * 256u + 1u)), c.dj_res[k] = (uint8_t)sides_below(128);
    for (l = 0; l < DRONE_DISRUPTORS; l++)
        for (k = 0; k < DRONE_DIS_NPARAM; k++)
            c.dis[l][k] = (uint8_t)sides_below(128);
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        for (k = 0; k < DRONE_BANK_NPARAM; k++)
            c.bank[l][k] = (uint8_t)sides_below(128);
    for (l = 0; l < DRONE_ENVS; l++)
        for (k = 0; k < DRONE_ENV_NPARAM; k++)
            c.env[l][k] = (uint8_t)sides_below(128);
    for (l = 0; l < DRONE_SEQS; l++)            /* the SEQs, which trig the LFOs and the envelopes (their TRIGGERs above, at random) */
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            c.seq[l][k] = (uint8_t)sides_below(k == KICKSEQ_HITS ? 6u : 128u);
    sides_cable(&c.bank_mod[0][0][0], 2u, (const uint32_t[]){ DRONE_BANK_LFOS, DRONE_BANK_NCABLED }, KNOB_FROM_LFO, DRONE_BANK_LFOS);
    c.tempo = (uint16_t)(DRONE_TEMPO_LOW + sides_below(DRONE_TEMPO_HIGH - DRONE_TEMPO_LOW + 1u));
    c.master = DRONE_MASTER_MAX;
    sides_knobs(&c);
    return c;
}
static void sides_move(drone_controls_t *c)    /* a call's change: now and then a voice on or off, muted, its howl, a knob, the BOW's SOURCE, a hit, STOP or PLAY */
{
    drone_voice_controls_t *v = &c->voice[sides_below(DRONE_VOICES)];
    switch (sides_below(16)) {
    case 0: v->on = !v->on; break;
    case 1: v->muted = !v->muted; break;
    case 2: v->howl[DRONE_HOWL_MIX] = (uint8_t)(v->howl[DRONE_HOWL_MIX] ? 0u : 1u + sides_below(127)); break;
    case 3: v->block[sides_below(DRONE_SLOTS)].param[sides_below(DRONE_BLOCK_NPARAM)] = (uint8_t)sides_below(128); break;
    case 4: c->voice[DRONE_STRING_VOICE].loop_source = (uint8_t)sides_below(DRONE_VOICES + 2u); break;
    case 5: case 6: c->kick.hits++; break;
    case 7: c->stopped = !c->stopped; break;
    default: break;
    }
}
/* the engine's state that the sound comes from, the same in two engines: the voices (but the pointer to the side's noise), the string, the kick, the
 * bank, the effects; and the sums and the kick's sound of the last call, `frames` of them (0: it did not play, the engine was stopped, and they are an older
 * call's: the kick's sound then in a room that the voices of an older call used). Not the sides' rooms, the call's values and the ticks */
static int sides_same_state(const drone_t *a, const drone_t *b, uint32_t frames)
{
    static drone_voice_t voice_a, voice_b;
    uint32_t n;
    int same = 1;
    for (n = 0; n < DRONE_VOICES; n++) {
        memcpy(&voice_a, &a->voice[n], sizeof voice_a), memcpy(&voice_b, &b->voice[n], sizeof voice_b);
        voice_a.noise_now = voice_b.noise_now = 0;
        same &= !memcmp(&voice_a, &voice_b, sizeof voice_a);
    }
#define SIDES_SAME(field) (!memcmp(&a->field, &b->field, sizeof a->field))
    same &= SIDES_SAME(string) && SIDES_SAME(kick) && SIDES_SAME(duck) && SIDES_SAME(bank) && SIDES_SAME(reverb) && SIDES_SAME(delay) && SIDES_SAME(comp)
            && SIDES_SAME(ahead) && SIDES_SAME(dj) && SIDES_SAME(howl) && SIDES_SAME(noise) && SIDES_SAME(chop) && SIDES_SAME(ring) && SIDES_SAME(dis_out)
            && SIDES_SAME(echo) && SIDES_SAME(wet) && SIDES_SAME(env_at) && SIDES_SAME(stop) && a->out_held == b->out_held;
#undef SIDES_SAME
    same &= !memcmp(a->side[0].mix, b->side[0].mix, 2u * frames * sizeof a->side[0].mix[0]) && !memcmp(a->side[0].send, b->side[0].send, frames * sizeof a->side[0].send[0])
            && !memcmp(a->side[0].send_reverb, b->side[0].send_reverb, frames * sizeof a->side[0].send_reverb[0])
            && !memcmp(kick_wave(a), kick_wave(b), frames * sizeof kick_wave(a)[0]);
    return same;
}
/* a call as drone_render makes it, the two sides in the order `backward` says. 1: it played (drone_play ran), 0: stopped, it gave 0 and ran nothing */
static int sides_call(drone_t *d, const drone_controls_t *c, int32_t *o, uint32_t frames, int backward)
{
    if (c->stopped || d->stop.state != DRONE_STOP_NONE) {
        int plays = !c->stopped || d->stop.state == DRONE_STOP_NONE || d->stop.state == DRONE_STOP_FADING;
        drone_render(d, c, o, frames);
        return plays;
    }
    drone_play_start(d, c, frames);
    drone_play_side(d, c, backward ? 1u : 0u, frames);
    drone_play_side(d, c, backward ? 0u : 1u, frames);
    drone_play_end(d, c, o, frames);
    return 1;
}
typedef struct { uint32_t calls, taken, apart, two_howls, metal_second, kick_second, stopped, split, knobbed; } sides_seen_t;
static void sides_count(const drone_t *d, const drone_controls_t *c, sides_seen_t *seen)       /* what a call that played went through, and the BOW's rule */
{
    uint32_t n, metal = 0, on_second = 0;
    seen->calls++;
    if (d->call.from < DRONE_VOICES) {
        seen->taken += d->call.taken_voice < DRONE_VOICES;
        seen->apart += d->call.side_of[d->call.from] != d->call.side_of[DRONE_STRING_VOICE];
    }
    seen->two_howls += d->howl[0].voice < DRONE_VOICES && d->howl[1].voice < DRONE_VOICES;
    for (n = 0; n < DRONE_VOICES; n++) {
        metal |= d->call.runs[n] && d->call.side_of[n] == 1u && c->voice[n].block[0].kind == DRONE_METAL;
        on_second += d->call.runs[n] && d->call.side_of[n] == 1u;
        seen->knobbed += d->call.runs[n] && d->call.voice[n] == &d->knobbed[n] && d->call.side_of[n] == 1u;
    }
    seen->metal_second += metal;
    seen->split += on_second && on_second < DRONE_VOICES;
    seen->kick_second += d->call.kick_hit_at != KICK_NO_HIT && d->call.kick_side == 1u;
}
/* ---- one knob function, step 2 (Kevin, 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo and the envelope"):
 * every knob's row of twelve LFO amounts became its three cables (knob.h). The proof that no sound changed: random settings with up to three sources on every knob of every kind (a voice's
 * twenty-eight banked values with their limits, its VCA with LFOs and envelopes, the kick's eight, its sequencer's twelve, the bank's cables onto its own LFOs, the tempo, the envelopes'
 * sixteen), on sides_controls' settings, 400 runs of 16 calls with sides_move: every frame out, every bank output and every envelope's level hash to what 5b26461's engine gave from the same
 * amounts in its rows (the pin was 0x28B016CA: the same code at 5b26461, its cables_set writing the rows; that proof stands at f8260b7). Since the triggers (2026-12-18) it proves that
 * no more: sides_controls draws each bank LFO's 23 values (its TRIGGER, THRESH and SLOPE at random), each envelope's 11 in the place of 19 (every number after them moves) and the SEQs'
 * values, and the kick's sequencer's cables (an LFO's or an envelope's) read the call before. Pinned again with the sequencers' new law (seqlaw.h, layout 30; it was 0x506E870F): the
 * kick's and the SEQs' random values are the new law's now, so their hits and gates are others. Pinned again with PHASE (2026-12-20; it was 0x02AA16C1, which this engine still gives with PHASE 0 and
 * no cable onto it, as run once with both forced): the random values and the kick's cables turn the gate curve now. Pinned again with STEPS and HITS stopping at 64 (2026-12-20; it was
 * 0x627BFE13): the random values reach 127 and the cables travel 64 steps now, so most random loops are others. Proof that nothing else moved: with STEPS and HITS drawn inside 64 and no cable onto
 * them, the engine of 3c19aeb and this one both give 0x584FCFD2 (run once, the test's settings changed in a scratch copy). Pinned again with the kick's TAIL (2026-12-21; it was 0x484C8D3E): the
 * random settings leave TAIL at 0 (no draw for it or its cables: the random stream is the same), which is the plain kick, and the old kick held its body by each hit's gate, so every random gate
 * that the kick had is another sound now. Proof that nothing else moved: the engine of a15b1d7 with the kick's gate forced to 0 in drone_kick_run (kick_hold(&k->kick, hold * 0u), run once in a
 * scratch copy) gives this value, 0x1625753C. CABLES_PINNED is this engine's: a pin against a change from here on ---- */
enum { CABLES_VOICE, CABLES_VCA, CABLES_KICK, CABLES_SEQ, CABLES_BANK, CABLES_TEMPO, CABLES_ENV };
#define CABLES_PINNED 0x1625753Cu
#define CABLES_RUNS 400u
#define CABLES_CALLS 16u
static uint32_t cables_seed;
static uint32_t cables_below(uint32_t n)
{
    cables_seed ^= cables_seed << 13, cables_seed ^= cables_seed >> 17, cables_seed ^= cables_seed << 5;
    return cables_seed % n;
}
static void cables_clear(drone_controls_t *c)  /* sides_controls' cables gone: the knobs that take the bank's and the envelopes' (not the designed ones, sides_knobs') */
{
    uint32_t n;
    for (n = 0; n < DRONE_VOICES; n++) {
        memset(c->voice[n].banked_mod, 0, sizeof c->voice[n].banked_mod);
        memset(c->voice[n].vca_mod, 0, sizeof c->voice[n].vca_mod);
    }
    memset(c->kick.knob_mod, 0, sizeof c->kick.knob_mod);
    memset(c->kick.seq_mod, 0, sizeof c->kick.seq_mod);
    memset(c->bank_mod, 0, sizeof c->bank_mod);
    memset(c->tempo_mod, 0, sizeof c->tempo_mod);
    memset(c->env_mod, 0, sizeof c->env_mod);
}
/* a source's amount on a knob of a kind (`a`, `b` its place), as 5b26461 put it in the knob's row: `from` the LFO, or on a VCA past the twelve LFOs the envelope */
static void cables_set(drone_controls_t *c, uint32_t kind, uint32_t a, uint32_t b, uint32_t from, int32_t amount)
{
    uint32_t source = KNOB_FROM_LFO + from;     /* the VCA's twelve envelopes come after the twelve LFOs, as KNOB_FROM_ENV does */
    switch (kind) {
    case CABLES_VOICE: cable(c->voice[a].banked_mod[b], source, amount); break;
    case CABLES_VCA: cable(c->voice[a].vca_mod, source, amount); break;
    case CABLES_KICK: cable(c->kick.knob_mod[a], source, amount); break;
    case CABLES_SEQ: cable(c->kick.seq_mod[a], source, amount); break;
    case CABLES_BANK: cable(c->bank_mod[a][b], source, amount); break;
    case CABLES_TEMPO: cable(c->tempo_mod, source, amount); break;
    default: cable(c->env_mod[a][b], source, amount); break;
    }
}
static void cables_knob(drone_controls_t *c, uint32_t kind, uint32_t a, uint32_t b, uint32_t sources)
{
    uint32_t k, n = cables_below(6);
    for (k = 0; k < n && k < 3u; k++)
        cables_set(c, kind, a, b, cables_below(sources), (int32_t)cables_below(201) - 100);
}
static void cables_setting(drone_controls_t *c)
{
    uint32_t n, k, e;
    *c = sides_controls();
    cables_clear(c);
    for (n = 0; n < DRONE_VOICES; n++) {
        for (k = 0; k < DRONE_BANKED_FB; k++) {   /* the feedback cable's five (2026-12-21) have no cable here: their draws would move the stream */
            cables_knob(c, CABLES_VOICE, n, k, DRONE_BANK_LFOS);
            if (!cables_below(3))
                c->voice[n].bank_low[k] = (int16_t)-(int32_t)cables_below(200), c->voice[n].bank_high[k] = (int16_t)cables_below(200);
        }
        cables_knob(c, CABLES_VCA, n, 0, DRONE_BANK_LFOS + DRONE_ENVS);
    }
    for (k = 0; k < DRONE_KICK_TAIL; k++)       /* TAIL has no cable here: its draws would move the stream */
        cables_knob(c, CABLES_KICK, k, 0, DRONE_BANK_LFOS);
    for (k = 0; k < KICKSEQ_NKNOB; k++)
        cables_knob(c, CABLES_SEQ, k, 0, DRONE_BANK_LFOS);
    for (e = 0; e < DRONE_BANK_LFOS; e++)
        for (k = 0; k < DRONE_BANK_NCABLED; k++)
            cables_knob(c, CABLES_BANK, e, k, DRONE_BANK_LFOS);
    cables_knob(c, CABLES_TEMPO, 0, 0, DRONE_BANK_LFOS);
    for (e = 0; e < DRONE_ENVS; e++)
        for (k = 0; k < DRONE_ENV_NCABLED; k++)
            cables_knob(c, CABLES_ENV, e, k, DRONE_BANK_LFOS);
}
static uint32_t cables_hash(uint32_t hash, const void *bytes, size_t n)        /* FNV-1a, a byte at a time */
{
    const uint8_t *b = bytes;
    while (n--)
        hash = (hash ^ *b++) * 16777619u;
    return hash;
}
static uint32_t cables_runs(void)
{
    static drone_t engine;
    static drone_controls_t c;
    static int32_t out[2u * DRONE_BLOCK_FRAMES];
    uint32_t run, call, l, hash = 2166136261u;
    cables_seed = 99991u;
    sides_seed = 31337u;
    for (run = 0; run < CABLES_RUNS; run++) {
        cables_setting(&c);
        drone_init(&engine);
        for (call = 0; call < CABLES_CALLS; call++) {
            uint32_t frames = cables_below(4) ? DRONE_BLOCK_FRAMES : 1u + cables_below(DRONE_BLOCK_FRAMES);
            if (call)
                sides_move(&c);
            drone_render(&engine, &c, out, frames);
            hash = cables_hash(hash, out, 2u * frames * sizeof out[0]);
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                hash = cables_hash(hash, &engine.bank.lfo[l].out, sizeof engine.bank.lfo[l].out);
            for (l = 0; l < DRONE_ENVS; l++)
                hash = cables_hash(hash, &engine.bank.env[l].level, sizeof engine.bank.env[l].level);
        }
    }
    return hash;
}
static void cables_tests(void)
{
    uint32_t hash = cables_runs();
    if (hash != CABLES_PINNED)
        printf("  cables proof: 0x%08X\n", hash);
    check("three cables on every knob of every kind: every frame, bank output and envelope level as pinned (400 runs of 16 calls)",
          hash == CABLES_PINNED);
}

static void sides_tests(void)
{
    static drone_t reference, other, reference_end;
    static int32_t reference_out[SIDES_CALLS][2u * DRONE_BLOCK_FRAMES], other_out[2u * DRONE_BLOCK_FRAMES];
    static drone_controls_t moved[SIDES_CALLS];
    uint32_t setting, run, call, n, frames[SIDES_CALLS], mask[SIDES_FIXED];
    int same_out = 1, same_state = 1, played = 0;
    sides_seen_t seen = { 0 };
    sides_seed = 12345u;
    for (setting = 0; setting < SIDES_SETTINGS; setting++) {
        drone_controls_t c = sides_controls();
        for (call = 0; call < SIDES_CALLS; call++) {        /* the settings of each call and its length, the same for every run */
            if (call)
                sides_move(&c);
            moved[call] = c;
            frames[call] = sides_below(4) ? DRONE_BLOCK_FRAMES : 1u + sides_below(DRONE_BLOCK_FRAMES);
        }
        mask[0] = SIDES_ALL, mask[1] = 0x15u, mask[2] = 0x2Au;
        for (n = 3; n < SIDES_FIXED; n++)
            mask[n] = sides_below(SIDES_ALL + 1u);
        memset(&reference, 0, sizeof reference);
        drone_init(&reference);
        reference.side_forced = DRONE_SIDE_FORCED;              /* all on side 0 */
        for (call = 0; call < SIDES_CALLS; call++)
            sides_call(&reference, &moved[call], reference_out[call], frames[call], 0);
        memcpy(&reference_end, &reference, sizeof reference);
        for (run = 0; run < 2u * SIDES_RUNS; run++) {
            uint32_t way = run % SIDES_RUNS;
            memset(&other, 0, sizeof other);
            drone_init(&other);
            other.side_forced = (uint8_t)(way < SIDES_FIXED ? DRONE_SIDE_FORCED | mask[way] : 0u);
            for (call = 0; call < SIDES_CALLS; call++) {
                if (way >= SIDES_FIXED && way < SIDES_FIXED + 2u)
                    other.side_forced = (uint8_t)(DRONE_SIDE_FORCED | sides_below(SIDES_ALL + 1u));
                else if (way >= SIDES_FIXED + 2u)                     /* the policy, on the costs a call on the FM-1 could have left */
                    for (n = 0; n <= DRONE_VOICES; n++)
                        other.stage_ticks[DRONE_STAGE_OP1 + n] = sides_below(4) ? sides_below(100000) : 0u;
                played = sides_call(&other, &moved[call], other_out, frames[call], run >= SIDES_RUNS);
                if (played)
                    sides_count(&other, &moved[call], &seen);
                else
                    seen.stopped++;
                same_out &= !memcmp(other_out, reference_out[call], 2u * frames[call] * sizeof other_out[0]);
            }
            same_state &= sides_same_state(&other, &reference_end, played ? frames[SIDES_CALLS - 1u] : 0u);
        }
    }
    printf("  two sides: %u calls that played, the BOW taking a voice in %u, two howls in %u, METAL on side 1 in %u, a hit on side 1 in %u, stopped in %u, voices on both sides in %u, a voice with its knobs moved on side 1 in %u\n",
           seen.calls, seen.taken, seen.two_howls, seen.metal_second, seen.kick_second, seen.stopped, seen.split, seen.knobbed);
    check("two sides: every frame out is the one of all on side 0, for every assignment and both orders of the sides", same_out);
    check("two sides: and the engine's state at the end of each run (voices, string, kick, bank, effects, the sums, the kick's sound)", same_state);
    check("two sides: the BOW and the voice it takes are always on one side, also with an assignment that puts them apart", seen.apart == 0u);
    check("two sides: the runs went through the BOW that takes a voice, two howls, METAL and a hit on side 1, STOP, and voices on both sides",
          seen.taken > 50u && seen.two_howls > 50u && seen.metal_second > 50u && seen.kick_second > 5u && seen.stopped > 50u && seen.split > 1000u);
    check("two sides: with designed knobs moved by their cables (FLOOR's and REED's designs) on side 1 too", seen.knobbed > 1000u);
}
/* the policy: each voice and the kick by its cost in the call before (its stage's ticks), the heaviest first onto the side with less; all at 0 (no clock: the
 * host): OP1, OP3, OP5 on side 0, OP2, OP4 and the kick on side 1; and the BOW's rule over it */
static void sides_policy_tests(void)
{
    static const uint32_t costs[DRONE_VOICES + 1u] = { 100, 90, 10, 10, 50, 40 };
    static const uint8_t want_costs[DRONE_VOICES] = { 0, 1, 0, 1, 1 }, want_none[DRONE_VOICES] = { 0, 1, 0, 1, 0 };
    drone_controls_t c = plain();
    drone_t *d = &engine;
    uint32_t n;
    drone_init(d);
    d->side_forced = 0;
    for (n = 0; n <= DRONE_VOICES; n++)
        d->stage_ticks[DRONE_STAGE_OP1 + n] = costs[n];
    drone_play_start(d, &c, DRONE_BLOCK_FRAMES);
    check("the policy: the heaviest first onto the lighter side (101, 51 on side 1 against 91, 41; then 11 and 11)",
          !memcmp(d->call.side_of, want_costs, sizeof want_costs) && d->call.kick_side == 0u);
    for (n = 0; n <= DRONE_VOICES; n++)
        d->stage_ticks[DRONE_STAGE_OP1 + n] = 0;
    drone_play_start(d, &c, DRONE_BLOCK_FRAMES);
    check("the policy with no costs (no clock): the voices in turn, OP1 on side 0, OP2 on side 1, ..., the kick on side 1",
          !memcmp(d->call.side_of, want_none, sizeof want_none) && d->call.kick_side == 1u);
    c.voice[DRONE_STRING_VOICE].block[0] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_STRING, .param = { 40, 64 } };
    c.voice[DRONE_STRING_VOICE].loop_source = 2;                /* OP2 */
    d->side_forced = DRONE_SIDE_FORCED | 1u << 1;               /* OP2 on side 1, OP5 on side 0 */
    drone_play_start(d, &c, DRONE_BLOCK_FRAMES);
    check("a forced assignment that puts the BOW and the voice it takes apart: the voice goes to the BOW's side", d->call.side_of[1] == 0u && d->call.side_of[DRONE_STRING_VOICE] == 0u);
    d->side_forced = 0;
    d->stage_ticks[DRONE_STAGE_OP1 + 1u] = 1000u;
    drone_play_start(d, &c, DRONE_BLOCK_FRAMES);
    check("the policy: the BOW and the voice it takes are one, their costs together", d->call.side_of[1] == d->call.side_of[DRONE_STRING_VOICE]);
    drone_init(d);
}
/* the sides' own runner (drone_t's sides_run, the FM-1's two cores): drone_play calls it in the place of side 0 then side 1, with the call's own values */
static uint32_t sides_runner_calls, sides_runner_frames;
static const drone_controls_t *sides_runner_controls;
static void sides_runner(drone_t *d, const drone_controls_t *c, uint32_t frames)       /* side 1 first: the other order */
{
    sides_runner_calls++;
    sides_runner_controls = c;
    sides_runner_frames = frames;
    drone_play_side(d, c, 1u, frames);
    drone_play_side(d, c, 0u, frames);
}
static void sides_runner_tests(void)
{
    static drone_t with, without;
    static int32_t with_out[2u * DRONE_BLOCK_FRAMES], without_out[2u * DRONE_BLOCK_FRAMES];
    drone_controls_t c;
    uint32_t call;
    int same = 1;
    sides_seed = 777u;
    c = sides_controls();
    c.stopped = 0;
    memset(&with, 0, sizeof with), memset(&without, 0, sizeof without);
    drone_init(&with), drone_init(&without);
    with.sides_run = sides_runner;
    sides_runner_calls = 0;
    for (call = 0; call < 40u; call++) {
        if (call == 20u || call == 30u)         /* STOP, then PLAY: the engine starts again (drone_init) and keeps its runner */
            c.stopped = !c.stopped;
        drone_render(&with, &c, with_out, DRONE_BLOCK_FRAMES);
        drone_render(&without, &c, without_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(with_out, without_out, sizeof with_out);
    }
    check("the sides' runner: every frame out is the one of the engine that runs side 0 then side 1 itself", same);
    check("the sides' runner: called one time in each call that plays, also after STOP and PLAY, with the call's controls and frames",
          sides_runner_calls > 25u && sides_runner_calls < 40u && with.sides_run == sides_runner && sides_runner_controls == &c && sides_runner_frames == DRONE_BLOCK_FRAMES);
    check("the sides' runner: the two engines end in the same state", sides_same_state(&with, &without, DRONE_BLOCK_FRAMES));
}
/* the designed knobs moved by their cables (knob.h): an engine that moves them itself (each voice's whole controls, its controls before its design, its design, places and cables) plays what
 * an engine plays that is given each call the controls moved by hand (design_apply_moved on the controls before the design, with the same call's bank outputs and envelopes), the whole
 * voices: its howl's MIX (which drone_play_start gives the howls by), its sides, its end. The bank's LFO 1 at its top all the time, the others and the envelopes as they come */
/* ---- the fine parts of a level and a send (T-032 part 1; Kevin, 2026-12-22, his D6 "SQUARE", D7 "Sends and LEVEL"): the mixer's SQUARE curve gives the engine a level in fader places and
 * a send as a straight gain, each in 1/256 of a place (a whole byte and a fine one), so that no click of the knob is dead. The engine adds the fine part to the whole one before its cables, and
 * holds the sum as before: with the fine 0 it is the engine of before, to the bit (every pin of this file has it 0). Where a voice's and the kick's glides go, from rest: their targets ---- */
static int32_t fine_level, fine_send, fine_send_reverb, fine_boost;     /* the glides' targets after the call: the voice's (or the kick's) level, sends and boost */
static void fine_call(const drone_controls_t *c, int kick)
{
    const drone_out_t *o = kick ? &engine.kick.out : &engine.voice[0].out;
    drone_init(&engine);
    render_bent(&engine, c, out, DRONE_BLOCK_FRAMES);
    fine_level = o->level.now >> 15, fine_send = o->send.now >> 15, fine_send_reverb = o->send_reverb.now >> 15, fine_boost = o->boost.now >> 15;
}
static void fine_tests(void)
{
    drone_controls_t c = plain();
    c.voice[0].on = 1;
    c.voice[0].param[DRONE_LEVEL] = 100, c.voice[0].level_log = 1, c.voice[0].send = 32, c.voice[0].send_reverb = 7;
    fine_call(&c, 0);
    check("the fine parts at 0: the level's and the sends' glides go where the whole places take them (the engine of before)", fine_level == drone_level_gain(100 * 256, 1)
          && fine_send == 32 * 256 && fine_send_reverb == 7 * 256 && fine_boost == 4096);
    c.voice[0].level_fine = 128, c.voice[0].send_fine = 200, c.voice[0].send_reverb_fine = 1;
    fine_call(&c, 0);
    check("a fine part adds 1/256 of a place: the level halfway to the next fader place, the sends by their fine bytes", fine_level == drone_level_gain(100 * 256 + 128, 1)
          && fine_level > drone_level_gain(100 * 256, 1) && fine_level < drone_level_gain(101 * 256, 1) && fine_send == 32 * 256 + 200 && fine_send_reverb == 7 * 256 + 1);
    c.voice[0].param[DRONE_LEVEL] = 127, c.voice[0].level_fine = 255, c.voice[0].send = c.voice[0].send_reverb = 127, c.voice[0].send_fine = c.voice[0].send_reverb_fine = 255;
    fine_call(&c, 0);
    check("at 0 dB and at a send's top, a fine part goes no further: no boost, 127 * 256", fine_level == drone_level_gain(127 * 256, 1) && fine_boost == 4096
          && fine_send == 127 * 256 && fine_send_reverb == 127 * 256);
    c.voice[0].param[DRONE_LEVEL] = 150, c.voice[0].level_fine = 128;
    fine_call(&c, 0);
    check("over 0 dB a fine part goes no further than the whole place, as a cable does (drone_fader_room: the mixer gives none there)", fine_boost == drone_boost_q12(150 * 256)
          && fine_level == drone_level_gain(127 * 256, 1));
    c = kicked();
    c.kick.level = 100, c.kick.send = 32, c.kick.send_reverb = 7;
    fine_call(&c, 1);
    check("the kick, fine parts at 0: as before", fine_level == drone_level_gain(100 * 256, 1) && fine_send == 32 * 256 && fine_send_reverb == 7 * 256);
    c.kick.level_fine = 128, c.kick.send_fine = 200, c.kick.send_reverb_fine = 1;
    fine_call(&c, 1);
    check("the kick's fine parts as a voice's", fine_level == drone_level_gain(100 * 256 + 128, 1) && fine_send == 32 * 256 + 200 && fine_send_reverb == 7 * 256 + 1);
    c.kick.level = 127, c.kick.level_fine = 255, c.kick.send = 127, c.kick.send_fine = 255;
    fine_call(&c, 1);
    check("the kick stops at 0 dB and at its sends' top, a fine part or not: no boost", fine_level == drone_level_gain(127 * 256, 1) && fine_boost == 4096 && fine_send == 127 * 256);
}
static void knob_moved_tests(void)
{
    static drone_t moving, given;
    static drone_controls_t c, by_hand;
    static int32_t moving_out[2u * DRONE_BLOCK_FRAMES], given_out[2u * DRONE_BLOCK_FRAMES];
    uint32_t call, n, knobbed = 0;
    int same = 1;
    sides_seed = 4242u;
    c = sides_controls();
    c.stopped = 0;
    for (n = 0; n < DRONE_VOICES; n++) {          /* every voice designed, MOV's cable on the LFO that is at its top */
        if (c.knobs[n].design)                  /* the controls before the design, as drawn */
            c.voice[n] = sides_unmoved[n];
        sides_mod[n][2][0] = (knob_mod_t){ KNOB_FROM_LFO, 100 };
        sides_place[n][2] = 10;
        c.voice[n].on = 1, c.voice[n].muted = 0;
        sides_knobs_of(&c, n, c.knobs[n].design ? c.knobs[n].design : design_of_style[n % 2u], c.knobs[n].design ? c.knobs[n].freq : (uint16_t)(2000u + 1000u * n));
    }
    c.bank[0][DRONE_BANK_LEVEL] = 0, c.bank[0][DRONE_BANK_OFFSET] = 200;
    memset(&moving, 0, sizeof moving), memset(&given, 0, sizeof given);
    drone_init(&moving), drone_init(&given);
    for (call = 0; call < 40u; call++) {
        drone_render(&moving, &c, moving_out, DRONE_BLOCK_FRAMES);
        by_hand = c;
        for (n = 0; n < DRONE_VOICES; n++) {
            knobbed += moving.call.voice[n] == &moving.knobbed[n];
            by_hand.voice[n] = sides_unmoved[n];
            design_apply_moved(c.knobs[n].design, c.knobs[n].place, c.knobs[n].mod, c.knobs[n].freq, moving.call.knob_now, &by_hand.voice[n]);
            by_hand.knobs[n] = (drone_knobs_t){ 0, 0, 0, 0, 0, 0 };
        }
        drone_render(&given, &by_hand, given_out, DRONE_BLOCK_FRAMES);
        same &= !memcmp(moving_out, given_out, sizeof moving_out);
    }
    check("designed knobs moved in the engine: every frame out is the one of the controls moved by hand, the whole voices with their howls", same && knobbed == 40u * DRONE_VOICES);
    check("and the two engines end in the same state", sides_same_state(&moving, &given, DRONE_BLOCK_FRAMES));
}

int main(void)
{
    drone_controls_t c;
    uint32_t p, i, filter, hash, pinned_hash = 0;
    int32_t x;
    double f3 = 174.614115717, c4 = 261.625565301, g4 = 391.995435982, third_saw, third_tri, third_square, second_square, low, peaked;
    double eighth[DRONE_NFILTER], second_of_triangle[DRONE_NFILTER], tail[2];
    range_ok = stereo_same = 1;

    for (p = 0; p < 128; p++) {                 /* the pitch and the filter's table against their formulas */
        double want = 440.0 * pow(2.0, ((double)p - 69.0) / 12.0) * 4294967296.0 / RATE;
        double table = 2.0 * sin(M_PI * 20.0 * pow(2.0, p / 15.0) / RATE) * 16384.0;
        if (fabs((double)drone_pitch_step(p, 64) - want) > want / 100000.0 + 1.0) {
            printf("FAIL: step of pitch %u\n", p);
            failed = 1;
        }
        if (fabs((double)drone_cutoff_q14[p] - table) > 0.51) {
            printf("FAIL: filter table at %u\n", p);
            failed = 1;
        }
        table = (1.0 - exp(-2.0 * M_PI * 20.0 * pow(2.0, p / 15.0) / RATE)) * 16384.0;
        if (fabs((double)drone_pole_q14[p] - table) > 0.51) {
            printf("FAIL: one-pole table at %u\n", p);
            failed = 1;
        }
    }
    check("fine tune at the top is close to half a semitone up",
          fabs((double)drone_pitch_step(60, 127) / drone_pitch_step(60, 64) - pow(2.0, 0.5 / 12.0)) < 0.001);
    check("a pitch between two semitones is between their steps",
          fabs((double)drone_step_q8(60 * 256 + 128) / drone_pitch_step(60, 64) - pow(2.0, 0.5 / 12.0)) < 0.001);
    check("the pitch stops at its ends", drone_step_q8(-5000) == drone_pitch_step(0, 64)
          && drone_step_q8(200 * 256) == drone_pitch_step(127, 64));

    /* the distortion curves of the filters: up all the way (but for one step of rounding where they are flat) */
    for (x = -200000; x < 200000; x += 37)
        if (drone_soft(x + 37) < drone_soft(x) - 1 || drone_soft(x) != -drone_soft(-x) || drone_soft(x) > 32767
            || drone_uneven(x + 37) < drone_uneven(x) - 1 || drone_uneven(x) > 32767 || drone_uneven(x) < -32767) {
            printf("FAIL: the distortion curves at %d\n", x);
            failed = 1;
            break;
        }
    check("soft: a small signal goes through as it is", abs(drone_soft(1000) - 1000) < 3 && drone_soft(0) == 0);
    check("soft: a big one stops at full scale", drone_soft(60000) == 32767 && drone_soft(30000) < 27000);
    check("uneven: the top half is squeezed more than the bottom half", drone_uneven(20000) + drone_uneven(-20000) < -500);

    /* the LFO's waves: one cycle is 2^32 of phase, the value -32767..32767 */
    check("LFO sine: 0, the top at a quarter, 0 at the half, the bottom at three quarters",
          drone_lfo_wave(DRONE_LFO_SINE, 0) == 0 && drone_lfo_wave(DRONE_LFO_SINE, 0x40000000u) == 32767
          && abs(drone_lfo_wave(DRONE_LFO_SINE, 0x80000000u)) < 4 && drone_lfo_wave(DRONE_LFO_SINE, 0xC0000000u) == -32767);
    check("LFO sine is close to a true sine",
          fabs(drone_lfo_wave(DRONE_LFO_SINE, 0x15555555u) / 32767.0 - sin(M_PI / 6.0)) < 0.06);
    check("LFO triangle: straight to the top at a quarter",
          drone_lfo_wave(DRONE_LFO_TRIANGLE, 0x40000000u) == 32767 && abs(drone_lfo_wave(DRONE_LFO_TRIANGLE, 0x20000000u) - 16384) < 4
          && drone_lfo_wave(DRONE_LFO_TRIANGLE, 0xC0000000u) == -32767);
    check("LFO saw: up all the cycle", drone_lfo_wave(DRONE_LFO_SAW, 0x7FFFFFFFu) == 32767
          && drone_lfo_wave(DRONE_LFO_SAW, 0x80010000u) == -32767 && drone_lfo_wave(DRONE_LFO_SAW, 0x20000000u) == 8192);
    check("LFO square: high the first half, low the second",
          drone_lfo_wave(DRONE_LFO_SQUARE, 5) == 32767 && drone_lfo_wave(DRONE_LFO_SQUARE, 0x80000005u) == -32767);

    /* the oscillator's edges: at C7 (2093 Hz) the saw's harmonic 20 is at 41860 Hz, which a plain saw gives back
     * at 2258 Hz, 1/20 as loud as the note; the square's harmonic 21 comes back at 164 Hz */
    check("a saw's edge is smooth: the false tone is far down", false_tone(DRONE_SAW, 96, RATE - 20 * 2093.0045) < 0.005);
    check("a square's edges are smooth", false_tone(DRONE_SQUARE, 96, RATE - 21 * 2093.0045) < 0.005);
    check("a low saw is still a saw", fabs(false_tone(DRONE_SAW, 45, 220.0) - 0.5) < 0.02);

    check("fine tune at the bottom is half a semitone down",
          fabs((double)drone_pitch_step(60, 0) / drone_pitch_step(60, 64) - pow(2.0, -0.5 / 12.0)) < 0.001);

    drone_init(&engine);
    c = plain();
    render(&c, SECOND);
    check("the voice off: silence", silent(SECOND) && drone_voices_sounding(&engine) == 0);

    c.voice[0].on = 1;
    render(&c, SECOND);
    check("the voice on: it sounds, loud", peak(SECOND) > 4000000 && drone_voices_sounding(&engine) == 1);
    check("F3 is 174 or 175 cycles a second", cycles(SECOND) >= 174 && cycles(SECOND) <= 175);
    third_saw = part_at(SECOND, 3 * f3) / part_at(SECOND, f3);
    check("a saw has its second harmonic", part_at(SECOND, 2 * f3) / part_at(SECOND, f3) > 0.3);

    PITCH(c, 0) = 41;         /* an octave down */
    render(&c, SECOND);
    check("an octave down is 87 or 88", cycles(SECOND) >= 87 && cycles(SECOND) <= 88);
    PITCH(c, 0) = 53;

    WAVE(c, 0) = DRONE_SQUARE;
    render(&c, SECOND);
    second_square = part_at(SECOND, 2 * f3) / part_at(SECOND, f3);
    third_square = part_at(SECOND, 3 * f3) / part_at(SECOND, f3);
    check("a square has no second harmonic, and its third", second_square < 0.02 && third_square > 0.25);
    WAVE(c, 0) = DRONE_TRIANGLE;
    render(&c, SECOND);
    third_tri = part_at(SECOND, 3 * f3) / part_at(SECOND, f3);
    check("a triangle is the softest", third_tri < 0.15 && third_tri < third_saw && peak(SECOND) > 4000000);
    WAVE(c, 0) = DRONE_SAW;

    CUTOFF(c, 0) = 30;        /* the filter at 80 Hz takes the harmonics away */
    render(&c, SECOND);
    render(&c, SECOND);
    check("the filter low: the third harmonic is far down", part_at(SECOND, 3 * f3) / part_at(SECOND, f3) < third_saw / 4);
    CUTOFF(c, 0) = 0;
    render(&c, SECOND);
    render(&c, SECOND);
    low = peak(SECOND);
    check("the filter at the bottom: nearly nothing left", low < 8388607 / 20);

    CUTOFF(c, 0) = 61;        /* the filter near the third harmonic (335 of 524 Hz), with resonance */
    c.voice[0].param[DRONE_LEVEL] = 16;         /* low, so the peak is not clipped */
    render(&c, SECOND);
    render(&c, SECOND);
    low = part_at(SECOND, 2 * f3);
    RESONANCE(c, 0) = 127;
    render(&c, SECOND);
    render(&c, SECOND);
    peaked = part_at(SECOND, 2 * f3);
    check("resonance lifts what is at the filter's frequency", peaked > 3.0 * low);
    RESONANCE(c, 0) = 0;
    CUTOFF(c, 0) = 127;

    c.voice[0].param[DRONE_LEVEL] = 32;         /* quiet: the sum bends a loud voice, and leaves this one as it is */
    render(&c, SECOND);
    render(&c, SECOND);
    low = peak(SECOND);
    c.voice[0].param[DRONE_LEVEL] = 16;
    render(&c, DRONE_BLOCK_FRAMES);             /* a changed value takes one block to get there */
    render(&c, SECOND);
    check("the level at half is half", fabs(peak(SECOND) / low - 0.5) < 0.02);
    c.voice[0].param[DRONE_LEVEL] = 0;
    render(&c, DRONE_BLOCK_FRAMES);
    render(&c, SECOND);
    check("the level at zero: silence", silent(SECOND));
    c.voice[0].param[DRONE_LEVEL] = 127;

    c.master = 0;
    render(&c, SECOND);
    check("master at zero: silence", silent(SECOND));
    c.master = DRONE_MASTER_MAX;

    c.voice[0].on = 0;                          /* off: it fades, then it is exactly silent */
    render(&c, SECOND);
    render(&c, SECOND);
    check("off: it ends in silence and the voice is free", silent(SECOND) && drone_voices_sounding(&engine) == 0);

    c.voice[0].param[DRONE_FADE] = 127;         /* the slowest fade: still rising after a second */
    c.voice[0].on = 1;
    render(&c, SECOND);
    low = peak(SECOND);
    render(&c, SECOND);
    check("a slow fade is still rising after one second", peak(SECOND) > 1.25 * low);

    /* each of the four filters: it lets the note through, takes the top away, and its resonance lifts */
    for (filter = 0; filter < DRONE_NFILTER; filter++) {
        drone_init(&engine);
        c = plain();
        FILTER_KIND(c, 0) = (uint8_t)filter;
        c.voice[0].on = 1;
        render(&c, SECOND);
        check_filter(filter, "open: loud, at the note's pitch",
                     peak(SECOND) > 4000000 && cycles(SECOND) >= 174 && cycles(SECOND) <= 175);
        peaked = part_at(SECOND, 3 * f3) / part_at(SECOND, f3);
        CUTOFF(c, 0) = 30;
        render(&c, SECOND);
        render(&c, SECOND);
        check_filter(filter, "low: the third harmonic is far down", part_at(SECOND, 3 * f3) / part_at(SECOND, f3) < peaked / 4);
        CUTOFF(c, 0) = 0;
        render(&c, SECOND);
        render(&c, SECOND);
        check_filter(filter, "at the bottom: nearly nothing left", peak(SECOND) < 8388607 / 20);

        CUTOFF(c, 0) = 47;    /* at the note: how steep is it eight harmonics up? */
        render(&c, SECOND);
        render(&c, SECOND);
        eighth[filter] = part_at(SECOND, 8 * f3) / part_at(SECOND, f3);

        CUTOFF(c, 0) = 61;
        c.voice[0].param[DRONE_LEVEL] = 16;
        render(&c, SECOND);
        render(&c, SECOND);
        low = part_at(SECOND, 2 * f3);
        RESONANCE(c, 0) = 100;            /* a strong peak; at the top some filters sing their own note */
        render(&c, SECOND);
        render(&c, SECOND);
        check_filter(filter, "resonance lifts what is at the filter's frequency", part_at(SECOND, 2 * f3) > 2.0 * low);
        WAVE(c, 0) = DRONE_TRIANGLE;      /* a triangle has no second harmonic of its own */
        CUTOFF(c, 0) = 47;                /* the peak on the note: the filter works hard */
        c.voice[0].param[DRONE_LEVEL] = 127;
        render(&c, SECOND);
        render(&c, SECOND);
        second_of_triangle[filter] = part_at(SECOND, 2 * f3) / part_at(SECOND, f3);

        c.voice[0].on = 0;
        render(&c, SECOND);
        render(&c, SECOND);
        check_filter(filter, "off: it ends in silence", silent(SECOND) && drone_voices_sounding(&engine) == 0);
    }
    check("the ladder is the steepest: 24 dB an octave against 12",
          eighth[DRONE_LADDER] < eighth[DRONE_MS20] / 8 && eighth[DRONE_LADDER] < eighth[DRONE_POLIVOKS] / 8
          && eighth[DRONE_LADDER] < eighth[DRONE_WASP] / 8);
    check("the Wasp's distortion is uneven: it adds a second harmonic, the others do not",
          second_of_triangle[DRONE_WASP] > 0.01 && second_of_triangle[DRONE_LADDER] < 0.002
          && second_of_triangle[DRONE_MS20] < 0.002 && second_of_triangle[DRONE_POLIVOKS] < 0.002);

    /* a change of filter while the voice sounds: it goes on, in range */
    drone_init(&engine);
    c = plain();
    c.voice[0].on = 1;
    for (i = 0; i < 400; i++) {
        FILTER_KIND(c, 0) = (uint8_t)(i / 7 % DRONE_NFILTER);
        RESONANCE(c, 0) = 127;
        render(&c, DRONE_BLOCK_FRAMES);
    }
    render(&c, SECOND);
    check("after many changes of filter it still sounds", peak(SECOND) > 1000000);

    /* the LFOs' cables. A square LFO at its slowest is high for the first half minute */
    drone_init(&engine);
    c = plain();
    c.voice[0].on = 1;
    c.voice[0].lfo[0][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;
    c.voice[0].lfo[0][DRONE_LFO_DEPTH] = 0;
    c.voice[0].block[OSC].amount[DRONE_VCO_PITCH][0] = 100;
    render(&c, SECOND);
    check("an LFO with no depth changes nothing", cycles(SECOND) >= 174 && cycles(SECOND) <= 175);
    c.voice[0].lfo[0][DRONE_LFO_DEPTH] = 127;
    render(&c, SECOND);
    check("a cable to the pitch, all of it: an octave up", cycles(SECOND) >= 348 && cycles(SECOND) <= 350);
    c.voice[0].block[OSC].amount[DRONE_VCO_PITCH][0] = 0;
    c.voice[0].lfo[1][DRONE_LFO_WAVE] = c.voice[0].lfo[2][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;
    c.voice[0].block[OSC].amount[DRONE_VCO_PITCH][1] = c.voice[0].block[OSC].amount[DRONE_VCO_PITCH][2] = 25;
    render(&c, SECOND);
    check("two LFOs' cables to one value add: 3 and 3 semitones up", cycles(SECOND) >= 246 && cycles(SECOND) <= 248);
    c.voice[0].block[OSC].amount[DRONE_VCO_PITCH][1] = c.voice[0].block[OSC].amount[DRONE_VCO_PITCH][2] = 0;

    CUTOFF(c, 0) = 30;
    render(&c, SECOND);
    render(&c, SECOND);
    low = part_at(SECOND, 3 * f3) / part_at(SECOND, f3);
    c.voice[0].block[FILTER].amount[DRONE_VCF_CUTOFF][2] = 100;
    render(&c, SECOND);
    render(&c, SECOND);
    check("LFO 3's cable to the cutoff opens the filter", part_at(SECOND, 3 * f3) / part_at(SECOND, f3) > 4.0 * low);
    c.voice[0].block[FILTER].amount[DRONE_VCF_CUTOFF][2] = 0;
    CUTOFF(c, 0) = 61;
    c.voice[0].param[DRONE_LEVEL] = 16;
    render(&c, SECOND);
    render(&c, SECOND);
    low = part_at(SECOND, 2 * f3);
    c.voice[0].block[FILTER].amount[DRONE_VCF_RESONANCE][0] = 100;
    render(&c, SECOND);
    render(&c, SECOND);
    check("a cable to the resonance lifts the peak", part_at(SECOND, 2 * f3) > 2.0 * low);

    c = plain();                                /* speed 96 is 4.09 Hz: the level swells four times a second */
    c.voice[0].on = 1;
    c.voice[0].param[DRONE_LEVEL] = 64;
    c.voice[0].lfo[1][DRONE_LFO_SPEED] = 96;
    c.voice[0].out_amount[DRONE_OUT_LEVEL][1] = 100;
    render(&c, SECOND);
    render(&c, SECOND);
    check("a cable to the level at 4 Hz: four swells a second", swells(SECOND) >= 3 && swells(SECOND) <= 5);
    c.voice[0].lfo[1][DRONE_LFO_SPEED] = 108;
    render(&c, SECOND);
    render(&c, SECOND);
    check("an octave faster: eight", swells(SECOND) >= 7 && swells(SECOND) <= 9);

    /* a changed value glides over one block: no step in the sound */
    drone_init(&engine);
    c = plain();
    c.voice[0].on = 1;
    WAVE(c, 0) = DRONE_SQUARE;
    PITCH(c, 0) = 77;         /* 698 Hz: a few cycles in every part of a block */
    render(&c, SECOND);
    c.voice[0].param[DRONE_LEVEL] = 0;
    render(&c, DRONE_BLOCK_FRAMES);
    low = peak(DRONE_BLOCK_FRAMES / 4);
    memmove(mono, mono + DRONE_BLOCK_FRAMES / 2, sizeof mono[0] * DRONE_BLOCK_FRAMES / 4);
    peaked = peak(DRONE_BLOCK_FRAMES / 4);
    check("the level to zero: still loud at the start of the block, less in its middle", low > 5000000 && peaked < low * 0.6 && peaked > low * 0.2);
    render(&c, DRONE_BLOCK_FRAMES);
    check("and silent after it", silent(DRONE_BLOCK_FRAMES));

    /* five voices: each has its own parameters, and the sound is the sum of those that are on */
    drone_init(&engine);
    c = plain();
    for (i = 0; i < DRONE_VOICES; i++) {
        c.voice[i] = c.voice[0];
        WAVE(c, i) = DRONE_TRIANGLE;
        c.voice[i].param[DRONE_LEVEL] = 32;     /* a quarter each: the sum stays below the limit */
    }
    PITCH(c, 1) = 60;         /* C4 */
    PITCH(c, 2) = 67;         /* G4 */
    PITCH(c, 3) = 69;         /* A4: none of the three's partials near it, nor near D5 */
    PITCH(c, 4) = 74;         /* D5 */
    c.voice[0].on = c.voice[2].on = 1;
    render(&c, SECOND);
    check("five voices: two on, two sound", DRONE_VOICES == 5 && drone_voices_sounding(&engine) == 2);
    check("the first and the third are in the sound, the second is not",
          part_at(SECOND, f3) > 100000 && part_at(SECOND, g4) > 100000 && part_at(SECOND, c4) < 1000);
    c.voice[1].on = 1;
    render(&c, SECOND);
    check("the second on: three sound, in range", drone_voices_sounding(&engine) == 3 && part_at(SECOND, c4) > 100000 && range_ok);
    check("OP4 and OP5 off: nothing of them in the sound", part_at(SECOND, 440.0) < 1000 && part_at(SECOND, 587.329535835) < 1000);
    c.voice[3].on = c.voice[4].on = 1;
    render(&c, SECOND);
    check("OP4 and OP5 on: all five sound, each its own note, in range", drone_voices_sounding(&engine) == 5 && part_at(SECOND, 440.0) > 100000
          && part_at(SECOND, 587.329535835) > 100000 && part_at(SECOND, f3) > 100000 && part_at(SECOND, c4) > 100000 && part_at(SECOND, g4) > 100000 && range_ok);
    {   /* the mixer of five: each voice where its pan puts it, OP5 all to the left, OP4 all to the right */
        drone_controls_t panned = c;
        uint32_t i5;
        double left5 = 0, right5 = 0;
        for (i5 = 0; i5 < 3u; i5++)
            panned.voice[i5].on = 0;
        panned.voice[3].pan = 64;
        panned.voice[4].pan = -64;
        PITCH(panned, 3) = PITCH(panned, 4) = 76;
        panned.voice[3].level_log = panned.voice[4].level_log = 1;
        panned.voice[3].param[DRONE_LEVEL] = 0;
        panned.voice[4].param[DRONE_LEVEL] = 100;
        drone_init(&engine);
        for (i5 = 0; i5 < 40u; i5++) {
            uint32_t f;
            render_bent(&engine, &panned, out, DRONE_BLOCK_FRAMES);
            for (f = 0; f < DRONE_BLOCK_FRAMES && i5 >= 20u; f++)
                left5 += fabs((double)out[2u * f]), right5 += fabs((double)out[2u * f + 1u]);
        }
        check("OP5 panned left with its level up, OP4 panned right at level 0: the sound is all on the left", left5 > 1e6 && right5 < left5 / 1000.0);
    }

    /* the sum of the voices is bent near the top, not cut flat: saws that together go to 1.5 times a full sample */
    drone_init(&engine);
    c = plain();
    for (i = 0; i < DRONE_VOICES; i++) {
        c.voice[i] = c.voice[0];
        PITCH(c, i) = (uint8_t)(53 + 2 * i);
        c.voice[i].param[DRONE_LEVEL] = (uint8_t)(64u * 3u / DRONE_VOICES);
        c.voice[i].on = 1;
    }
    render(&c, SECOND);
    for (x = 0, i = 0; i < SECOND; i++)
        x += abs(mono[i]) >= 32767 * (int32_t)DRONE_MASTER_MAX;
    check("all the voices on: loud, and no frame flat at the limit", x == 0 && peak(SECOND) > 6000000);

    check("with no send, left and right are the same", stereo_same);

    /* the reverb: each voice sends to it from before its level; its sound comes back through RETURN */
    drone_init(&engine);
    c = plain();
    c.voice[0].on = 1;
    c.reverb[DRONE_REVERB_DECAY] = 64;
    c.reverb[DRONE_REVERB_TONE] = 127;
    c.reverb[DRONE_REVERB_RETURN] = 127;        /* RETURN up, no send: the dry sound and nothing more */
    render(&c, SECOND);
    memcpy(kept, mono, sizeof kept);
    drone_init(&engine);
    c.voice[0].send = c.voice[0].send_reverb = 127;                      /* a send, RETURN down: the same */
    c.reverb[DRONE_REVERB_RETURN] = 0;
    stereo_same = 1;
    render(&c, SECOND);
    check("no send, or no return: the dry sound as it is", stereo_same && !memcmp(kept, mono, sizeof kept));

    drone_init(&engine);
    c.reverb[DRONE_REVERB_RETURN] = 127;
    c.voice[0].param[DRONE_LEVEL] = 0;          /* the send is from before the level */
    stereo_same = 1;
    render(&c, SECOND);
    check("level down and send up: the reverb alone, and not the same left and right", peak(SECOND) > 500000 && !stereo_same);
    c.voice[0].on = 0;
    c.voice[1] = c.voice[0];
    c.voice[1].param[DRONE_LEVEL] = 127;
    c.voice[1].send = c.voice[1].send_reverb = 0;
    c.voice[1].on = 1;
    for (i = 0; i < 25; i++)                    /* the first voice's tail goes */
        render(&c, SECOND);
    stereo_same = 1;
    render(&c, SECOND);
    check("a voice's send is its own: another voice with none stays dry", stereo_same && peak(SECOND) > 4000000);

    /* the mute: the channel and its sends fade to silence at the voice's FADE, as an on and off; the voice still
     * runs for a BOW that takes it */
    drone_init(&engine);
    c = plain();
    c.voice[0].on = 1;
    c.voice[0].param[DRONE_LEVEL] = 127;
    c.voice[0].param[DRONE_FADE] = 96;          /* as the styles have it: about 0.3 s */
    c.voice[0].send = c.voice[0].send_reverb = 127;
    c.voice[0].post = 0;                        /* sends from before the level: the mute cuts them too */
    c.reverb[DRONE_REVERB_DECAY] = 0;
    c.reverb[DRONE_REVERB_RETURN] = 127;
    c.delay[DRONE_DELAY_LEVEL] = 0;
    c.voice[DRONE_STRING_VOICE] = c.voice[0];   /* OP5 a BOW that takes it, at no level and no send: OP1 runs muted */
    c.voice[DRONE_STRING_VOICE].param[DRONE_LEVEL] = 0;
    c.voice[DRONE_STRING_VOICE].send = c.voice[DRONE_STRING_VOICE].send_reverb = 0;
    bow_takes(&c.voice[DRONE_STRING_VOICE], 0, 64);
    render(&c, SECOND);
    x = peak(SECOND);
    c.voice[0].muted = 1;
    render(&c, SECOND / 20);
    check("muted: in its first 50 ms it is still loud: it fades, it is not cut", peak(SECOND / 20) > x / 2);
    for (i = 0; i < 25; i++)
        render(&c, SECOND);
    check("muted: the mix and the sends are silent", silent(SECOND));
    check("muted: the voice still runs, so the BOW that takes it still hears it", sent_peak(&engine, 0) > 1000);
    c.voice[0].muted = 0;
    render(&c, SECOND / 20);
    check("not muted again: in its first 50 ms it is still low: it fades in", peak(SECOND / 20) < x / 2);
    render(&c, SECOND);
    check("and then it is heard", peak(SECOND) > x / 2);
    drone_init(&engine);                        /* as at power-on: on and muted from rest */
    c.voice[0].muted = 1;
    render(&c, SECOND);
    check("muted from rest: silent from its first frame, no blip while it starts", silent(SECOND) && sent_peak(&engine, 0) > 1000);

    for (p = 0; p < 2; p++) {                   /* a short decay and a long one: what is left a second after the voice */
        drone_init(&engine);
        c = plain();
        c.voice[0].on = 1;
        c.voice[0].send = c.voice[0].send_reverb = 127;
        c.voice[0].param[DRONE_LEVEL] = 0;
        c.reverb[DRONE_REVERB_DECAY] = p ? 64 : 0;
        c.reverb[DRONE_REVERB_TONE] = 127;
        c.reverb[DRONE_REVERB_RETURN] = 127;
        render(&c, SECOND);
        c.voice[0].on = 0;
        render(&c, SECOND);
        render(&c, SECOND / 4);
        tail[p] = peak(SECOND / 4);
        if (p) {                                /* decay 64 is 3 s to a thousandth: a second later, a tenth is left */
            render(&c, SECOND);
            render(&c, SECOND / 4);
            check("the tail falls at the decay's rate", peak(SECOND / 4) > tail[1] / 30 && peak(SECOND / 4) < tail[1] / 3);
            for (i = 0; i < 20; i++)
                render(&c, SECOND);
            check("and ends in silence", silent(SECOND));
        }
    }
    check("a longer decay: a longer tail", tail[1] > 1000 && tail[1] > 20 * tail[0]);

    for (p = 0; p < 2; p++) {                   /* the tone: how much of the tail is high */
        drone_init(&engine);
        c = plain();
        c.voice[0].on = 1;
        c.voice[0].send = c.voice[0].send_reverb = 127;
        c.voice[0].param[DRONE_LEVEL] = 0;
        c.reverb[DRONE_REVERB_DECAY] = 96;
        c.reverb[DRONE_REVERB_TONE] = p ? 127 : 0;
        c.reverb[DRONE_REVERB_RETURN] = 127;
        render(&c, SECOND);
        c.voice[0].on = 0;
        render(&c, SECOND / 2);
        render(&c, SECOND);
        tail[p] = part_at(SECOND, 16 * f3) / part_at(SECOND, f3);
    }
    check("a low tone: a darker tail", tail[0] < tail[1] / 4);

    /* ---- a patch's blocks ---- */
    drone_init(&engine);
    stereo_same = 1;
    c = plain();
    c.voice[0].on = 1;
    render(&c, SECOND);
    x = peak(SECOND);
    low = part_at(SECOND, f3);
    eighth[0] = part_at(SECOND, 8 * f3);
    c.voice[0].block[1].param[DRONE_VCF_CUTOFF] = 45;       /* 160 Hz */
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("the patch's filter closed: the highs are gone", part_at(SECOND, 8 * f3) < eighth[0] / 50);
    c = plain();
    c.voice[0].on = 1;
    c.voice[0].block[2].param[DRONE_VCA_LEVEL] = 64;
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("the patch's level at half: half as loud", peak(SECOND) > x * 45 / 100 && peak(SECOND) < x * 55 / 100);
    c.voice[0].block[2].param[DRONE_VCA_LEVEL] = 0;
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("the patch's level at 0: silence", silent(SECOND));
    c = plain();
    c.voice[0].on = 1;
    c.voice[0].block[2] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_TRIANGLE, .param = { 60, 64 } };     /* C4, after the filter */
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("a second oscillator adds its note to the first one's", part_at(SECOND, c4) > low / 4 && part_at(SECOND, f3) > low / 4);
    c.voice[0].block[0] = c.voice[0].block[2];              /* the first one taken away: the others move down */
    memset(&c.voice[0].block[1], 0, 2 * sizeof c.voice[0].block[1]);
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("a block taken away while it sounds: the others go on", part_at(SECOND, c4) > low / 4 && part_at(SECOND, f3) < low / 100);
    memset(c.voice[0].block, 0, sizeof c.voice[0].block);
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("a patch with no block is silent", silent(SECOND));
    check("a patch is the same left and right", stereo_same);

    /* ---- a patch's LFOs and their cables ---- */
    drone_init(&engine);
    c = plain();
    c.voice[0].on = 1;
    render(&c, SECOND);
    memcpy(kept, mono, sizeof kept);
    drone_init(&engine);
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 96;                /* 4 Hz */
    c.voice[0].lfo[0][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;
    render(&c, SECOND);
    check("an LFO with no cable changes nothing", !memcmp(kept, mono, sizeof kept));
    c.voice[0].block[2].param[DRONE_VCA_LEVEL] = 64;
    c.voice[0].block[2].amount[DRONE_VCA_LEVEL][0] = 50;
    drone_init(&engine);
    render(&c, 2 * DRONE_BLOCK_FRAMES);
    render(&c, 8 * DRONE_BLOCK_FRAMES);                     /* the square starts in its top half: an eighth of a second */
    x = peak(8 * DRONE_BLOCK_FRAMES);
    render(&c, SECOND);
    check("a cable to a level block: the LFO moves the level, four swells a second", swells(SECOND) >= 3 && swells(SECOND) <= 5);
    c.voice[0].block[2].amount[DRONE_VCA_LEVEL][0] = -50;
    drone_init(&engine);
    render(&c, 2 * DRONE_BLOCK_FRAMES);
    render(&c, 8 * DRONE_BLOCK_FRAMES);
    check("a negative amount: the LFO upside down, quiet where it was loud", x > 4000000 && peak(8 * DRONE_BLOCK_FRAMES) < x / 20);
    c.voice[0].block[2].amount[DRONE_VCA_LEVEL][0] = 10;
    drone_init(&engine);
    render(&c, 2 * DRONE_BLOCK_FRAMES);
    render(&c, 8 * DRONE_BLOCK_FRAMES);
    check("a small amount moves it a little", peak(8 * DRONE_BLOCK_FRAMES) > x * 55 / 100 && peak(8 * DRONE_BLOCK_FRAMES) < x * 70 / 100);
    c = plain();
    c.voice[0].on = 1;
    c.voice[0].lfo[1][DRONE_LFO_SPEED] = 60;                /* half a hertz: its top half lasts a second */
    c.voice[0].lfo[1][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;
    c.voice[0].block[0].amount[DRONE_VCO_PITCH][1] = 100;
    drone_init(&engine);
    render(&c, SECOND / 8);
    render(&c, SECOND / 2);
    check("the second LFO's cable to an oscillator's pitch, at the top: an octave up", cycles(SECOND / 2) >= 173 && cycles(SECOND / 2) <= 176);
    c.voice[0].block[0].amount[DRONE_VCO_PITCH][1] = 0;
    c.voice[0].block[1].param[DRONE_VCF_CUTOFF] = 110;
    c.voice[0].block[1].amount[DRONE_VCF_CUTOFF][1] = -100;
    drone_init(&engine);
    render(&c, SECOND / 8);
    render(&c, SECOND / 2);
    check("a cable to a filter's cutoff, inverted: it closes", part_at(SECOND / 2, 8 * f3) < eighth[0] / 50);
    c = plain();
    c.voice[0].on = 1;
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 96;
    c.voice[0].param[DRONE_LEVEL] = 64;
    c.voice[0].out_amount[DRONE_OUT_LEVEL][0] = 60;
    drone_init(&engine);
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("a cable to the voice's level", swells(SECOND) >= 3 && swells(SECOND) <= 5);
    c.voice[0].out_amount[DRONE_OUT_LEVEL][0] = 0;
    c.voice[0].param[DRONE_LEVEL] = 0;
    c.voice[0].send = c.voice[0].send_reverb = 64;
    c.voice[0].out_amount[DRONE_OUT_SEND][0] = 60;
    c.reverb[DRONE_REVERB_RETURN] = 127;
    c.reverb[DRONE_REVERB_DECAY] = 0;
    drone_init(&engine);
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("a cable to the voice's send: the reverb gets the sound in swells", peak(SECOND) > 100000 && swells(SECOND) >= 3 && swells(SECOND) <= 5);
    stereo_same = 1;

    /* ---- an LFO's depth, and an LFO's cables to an LFO ---- */
    c = plain();
    c.voice[0].on = 1;
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 96;                /* 4 Hz */
    c.voice[0].lfo[0][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;
    c.voice[0].block[2].param[DRONE_VCA_LEVEL] = 64;
    c.voice[0].block[2].amount[DRONE_VCA_LEVEL][0] = 50;
    c.voice[0].lfo[0][DRONE_LFO_DEPTH] = 0;
    drone_init(&engine);
    render(&c, 2 * DRONE_BLOCK_FRAMES);
    render(&c, SECOND);
    check("an LFO with no depth moves nothing", swells(SECOND) == 0);
    c.voice[0].lfo[0][DRONE_LFO_DEPTH] = 127;
    c.voice[0].lfo[1][DRONE_LFO_SPEED] = 48;                /* a square of 4 s: its top half is two seconds */
    c.voice[0].lfo[1][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;
    c.voice[0].lfo_amount[0][DRONE_LFO_TO_SPEED][1] = 50;   /* the second LFO to the first one's speed: an octave up */
    drone_init(&engine);
    render(&c, 2 * DRONE_BLOCK_FRAMES);
    render(&c, SECOND);
    check("an LFO's cable to another LFO's speed: twice as fast", swells(SECOND) >= 7 && swells(SECOND) <= 9);
    c.voice[0].lfo_amount[0][DRONE_LFO_TO_SPEED][1] = -50;
    drone_init(&engine);
    render(&c, 2 * DRONE_BLOCK_FRAMES);
    render(&c, SECOND);
    check("inverted: half as fast", swells(SECOND) >= 1 && swells(SECOND) <= 3);
    c.voice[0].lfo_amount[0][DRONE_LFO_TO_SPEED][1] = 0;
    c.voice[0].lfo_amount[0][DRONE_LFO_TO_DEPTH][1] = -100; /* and to its depth: none left */
    drone_init(&engine);
    render(&c, 2 * DRONE_BLOCK_FRAMES);
    render(&c, SECOND);
    check("an LFO's cable to another LFO's depth, inverted: that LFO moves nothing", swells(SECOND) == 0);

    /* ---- the feedback cable ---- */
    c = plain();                              /* oscillator, a quiet level, the filter open: room for the loop */
    c.voice[0].on = 1;
    c.voice[0].block[1] = c.voice[0].block[2];
    c.voice[0].block[1].param[DRONE_VCA_LEVEL] = 16;
    c.voice[0].block[2] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCF, .kind = DRONE_LADDER, .param = { 127, 0 } };
    drone_init(&engine);
    render(&c, SECOND);
    memcpy(kept, mono, sizeof kept);
    low = part_at(SECOND, f3);
    c.voice[0].fb[DRONE_FB_FROM] = 2;
    c.voice[0].fb[DRONE_FB_TO] = 2;
    c.voice[0].fb[DRONE_FB_TIME] = 240;         /* 256 frames: 172.3 Hz, next to the note */
    drone_init(&engine);
    render(&c, SECOND);
    check("the feedback cable with no level changes nothing", !memcmp(kept, mono, sizeof kept));
    c.voice[0].fb[DRONE_FB_LEVEL] = 32;         /* half of it back */
    drone_init(&engine);
    render(&c, SECOND / 2);
    render(&c, SECOND);
    peaked = part_at(SECOND, f3);
    check("half of the sound back round the filter, a cycle of the note late: the note nearly twice as strong", peaked > 1.5 * low && peaked < 2.2 * low);
    c.voice[0].fb[DRONE_FB_TIME] = 16;          /* 32 frames: an eighth of a cycle late */
    drone_init(&engine);
    render(&c, SECOND / 2);
    render(&c, SECOND);
    check("a shorter time: the note less strong than that", part_at(SECOND, f3) > 1.1 * low && part_at(SECOND, f3) < 0.85 * peaked);
    c.voice[0].fb[DRONE_FB_TIME] = 237;         /* 253 frames: a cycle of the note, to the frame */
    drone_init(&engine);
    render(&c, SECOND / 2);
    render(&c, SECOND);
    check("the time is fine: a cycle of the note to the frame, and the note is stronger again", part_at(SECOND, f3) > peaked);
    c.voice[0].fb[DRONE_FB_TIME] = 110;         /* half a cycle late: it takes from the note */
    drone_init(&engine);
    render(&c, SECOND / 2);
    render(&c, SECOND);
    check("half a cycle late: the note is weaker than with no feedback", part_at(SECOND, f3) < 0.8 * low);

    c.voice[0].block[0].type = DRONE_BLOCK_VCA; /* no oscillator: only the loop, at twice round */
    c.voice[0].block[1].param[DRONE_VCA_LEVEL] = 127;
    c.voice[0].fb[DRONE_FB_FROM] = 2;
    c.voice[0].fb[DRONE_FB_TO] = 1;
    c.voice[0].fb[DRONE_FB_LEVEL] = 127;
    drone_init(&engine);
    render(&c, SECOND);
    check("a loop with nothing in it stays silent", silent(SECOND));
    c.voice[0].block[0] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_SAW, .param = { 53, 64 } };
    drone_init(&engine);
    render(&c, SECOND);
    check("a loop at twice round does not grow without end", range_ok && peak(SECOND) > 1000000);
    c.voice[0].on = 0;
    render(&c, SECOND);
    render(&c, SECOND);
    check("and the voice off ends it", silent(SECOND));
    c = plain();                              /* again the quiet level before the open filter, the loop round the filter */
    c.voice[0].on = 1;
    c.voice[0].block[1] = c.voice[0].block[2];
    c.voice[0].block[1].param[DRONE_VCA_LEVEL] = 8;
    c.voice[0].block[2] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCF, .kind = DRONE_LADDER, .param = { 127, 0 } };
    c.voice[0].fb[DRONE_FB_FROM] = 2;
    c.voice[0].fb[DRONE_FB_TO] = 2;
    c.voice[0].fb[DRONE_FB_TIME] = 240;
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 96;
    c.voice[0].fb_amount[0] = 45;               /* no level of its own: the LFO's top half gives it up to nine tenths */
    drone_init(&engine);
    render(&c, SECOND / 4);
    render(&c, SECOND);
    check("an LFO's cable to the feedback's level: the loop comes and goes", swells(SECOND) >= 3 && swells(SECOND) <= 5);
    stereo_same = 1;

    /* ---- the FX block: it has no sound of its own now (the voice's small reverb is gone): the sound goes through it as it is ---- */
    c = plain();                              /* oscillator, filter, level, then an FX block */
    c.voice[0].on = 1;
    drone_init(&engine);
    render(&c, SECOND / 2);
    memcpy(kept, mono, SECOND / 2 * sizeof kept[0]);
    check("a patch with sound to compare: it sounds", peak(SECOND / 2) > 100000);
    for (p = 0; p < 3; p++) {                   /* any mix, decay and tone: the same samples, to the bit, as with no FX block */
        c.voice[0].block[3] = block_of(DRONE_BLOCK_FX, 0, p == 0 ? 0 : 127, p == 1 ? 0 : 127, p == 2 ? 0 : 127);
        c.voice[0].block[3].amount[DRONE_FX_MIX][0] = 100;
        drone_init(&engine);
        render(&c, SECOND / 2);
        check("an FX block lets the sound through unchanged", !memcmp(kept, mono, SECOND / 2 * sizeof kept[0]));
    }
    stereo_same = 1;

    drone_init(&engine);
    c = plain();                                /* on the string's voice (OP5): only it plays a STRING block */
    c.voice[DRONE_STRING_VOICE] = c.voice[0];
    memset(&c.voice[0], 0, sizeof c.voice[0]);
    c.voice[DRONE_STRING_VOICE].on = 1;
    for (i = 0; i < 4000; i++) {                /* any blocks in any order, any values, also ones out of range */
        uint32_t r = i * 2654435761u;
        if (i % 5 == 0)
            for (p = 0; p < DRONE_SLOTS; p++) {
                c.voice[DRONE_STRING_VOICE].block[p].type = (uint8_t)((r >> (p * 3)) % (i % 40 == 0 ? 7u : DRONE_NBLOCK));
                c.voice[DRONE_STRING_VOICE].block[p].kind = (uint8_t)(r >> (p + 9) & 7u);
                c.voice[DRONE_STRING_VOICE].block[p].param[0] = (uint8_t)(r >> (p * 2 + 1));
                c.voice[DRONE_STRING_VOICE].block[p].param[1] = (uint8_t)(i % 3 ? r >> (p + 4) : 127u);
                c.voice[DRONE_STRING_VOICE].block[p].param[2] = (uint8_t)(r >> (p + 10));
                c.voice[DRONE_STRING_VOICE].block[p].amount[p & 1][p % DRONE_LFOS] = (int8_t)(r >> (p + 6));       /* also beyond -100 .. 100 */
                c.voice[DRONE_STRING_VOICE].lfo[p % DRONE_LFOS][DRONE_LFO_SPEED] = (uint8_t)(r >> (p + 2));
                c.voice[DRONE_STRING_VOICE].lfo[p % DRONE_LFOS][DRONE_LFO_WAVE] = (uint8_t)(r >> (p + 11) & 7u);
                c.voice[DRONE_STRING_VOICE].out_amount[p & 1][p % DRONE_LFOS] = (int8_t)(r >> (p + 15));
                c.voice[DRONE_STRING_VOICE].lfo[p % DRONE_LFOS][DRONE_LFO_DEPTH] = (uint8_t)(r >> (p + 5));
                c.voice[DRONE_STRING_VOICE].lfo_amount[p % DRONE_LFOS][p & 1][(p + 1) % DRONE_LFOS] = (int8_t)(r >> (p + 12));
                c.voice[DRONE_STRING_VOICE].fb[p % DRONE_FB_NPARAM] = (uint8_t)(i % 7 ? r >> (p + 3) : 255u);
                c.voice[DRONE_STRING_VOICE].fb_amount[p % DRONE_LFOS] = (int8_t)(r >> (p + 17));
                c.voice[DRONE_STRING_VOICE].string[p % DRONE_STRING_NCTL] = (uint8_t)(r >> (p + 7));        /* the string's values, also above 127 */
            }
        if (i == 2000)                          /* six oscillators at once */
            for (p = 0; p < DRONE_SLOTS; p++)
                c.voice[DRONE_STRING_VOICE].block[p] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_SQUARE, .param = { 40, 64 } };
        c.voice[DRONE_STRING_VOICE].on = (r >> 29) != 0;
        render(&c, DRONE_BLOCK_FRAMES);
    }
    check("a patch's output is always in the 24-bit range", range_ok);
    stereo_same = 1;

    drone_init(&engine);
    c = plain();
    for (i = 0; i < DRONE_VOICES; i++)
        c.voice[i].send = c.voice[i].send_reverb = 127;
    for (i = 0; i < DRONE_REVERB_NPARAM; i++)   /* the longest decay, all open, every send up: the stress below feeds it */
        c.reverb[i] = 127;
    for (i = 1; i < DRONE_VOICES; i++) {        /* the other voices loud all the time, each at its own note */
        c.voice[i] = c.voice[0];
        PITCH(c, i) = (uint8_t)(53 + 7 * i);
        c.voice[i].on = 1;
    }
    for (i = 0; i < 4000; i++) {                /* the controls jumping, with full resonance: never out of range */
        uint32_t r = i * 2654435761u;
        for (p = 0; p < DRONE_NPARAM; p++)
            c.voice[0].param[p] = (uint8_t)((r >> (p * 4)) % (drone_param_spec[p].top + 1u));
        for (p = 0; p < DRONE_LFOS * DRONE_LFO_NPARAM; p++)
            c.voice[0].lfo[p / DRONE_LFO_NPARAM][p % DRONE_LFO_NPARAM] =
                (uint8_t)(((r ^ r >> 7) >> p) % (drone_lfo_spec[p % DRONE_LFO_NPARAM].top + 1u));
        PITCH(c, 0) = (uint8_t)(r >> 8 & 127u);
        WAVE(c, 0) = (uint8_t)((r >> 12) % DRONE_NWAVE);
        c.voice[0].block[OSC].param[DRONE_VCO_FINE] = (uint8_t)(r >> 16 & 127u);
        CUTOFF(c, 0) = (uint8_t)(r >> 20 & 127u);
        RESONANCE(c, 0) = (uint8_t)(i % 3 == 0 ? 127u : r >> 24 & 127u);
        FILTER_KIND(c, 0) = (uint8_t)(i / 50 % DRONE_NFILTER);
        c.voice[0].on = (r >> 29) != 0;
        render(&c, DRONE_BLOCK_FRAMES);
    }
    check("the output is always in the 24-bit range", range_ok);
    /* ---- V0.16's sound, pinned ---- */
    c = three_on();                             /* three chains, the four filters, the three waves, the shared reverb */
    c.voice[0].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, 42, 64, 0);
    c.voice[0].block[1] = block_of(DRONE_BLOCK_VCF, DRONE_LADDER, 70, 60, 0);
    c.voice[0].block[2] = block_of(DRONE_BLOCK_VCA, 0, 127, 0, 0);
    c.voice[1].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SQUARE, 44, 70, 0);
    c.voice[1].block[1] = block_of(DRONE_BLOCK_VCF, DRONE_MS20, 80, 100, 0);
    c.voice[1].block[2] = block_of(DRONE_BLOCK_VCO, DRONE_TRIANGLE, 56, 64, 0);
    c.voice[1].block[3] = block_of(DRONE_BLOCK_VCA, 0, 90, 0, 0);
    c.voice[2].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_TRIANGLE, 46, 60, 0);
    c.voice[2].block[1] = block_of(DRONE_BLOCK_VCF, DRONE_POLIVOKS, 60, 120, 0);
    c.voice[2].block[2] = block_of(DRONE_BLOCK_VCF, DRONE_WASP, 90, 80, 0);
    c.voice[2].block[3] = block_of(DRONE_BLOCK_VCA, 0, 127, 0, 0);
    c.voice[2].send = c.voice[2].send_reverb = 100;
    drone_init(&engine);
    hash = heard(&c, 1, 100, 2166136261u);
    hash = heard(&c, 120, DRONE_BLOCK_FRAMES, hash);
    c.voice[1].on = 0;                          /* one off, to silence; a cutoff and a kind changed while they sound */
    c.voice[0].block[1].param[DRONE_VCF_CUTOFF] = 30;
    c.voice[2].block[2].kind = DRONE_LADDER;
    hash = heard(&c, 120, DRONE_BLOCK_FRAMES, hash);
    check_pinned("three patches", hash, 0x60C97F10u);

    c = three_on();                             /* the feedback cable, its time not a whole number of pieces */
    c.voice[0].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, 53, 64, 0);
    c.voice[0].block[1] = block_of(DRONE_BLOCK_VCA, 0, 16, 0, 0);
    c.voice[0].block[2] = block_of(DRONE_BLOCK_VCF, DRONE_LADDER, 127, 0, 0);
    c.voice[0].fb[DRONE_FB_FROM] = 2;
    c.voice[0].fb[DRONE_FB_TO] = 2;
    c.voice[0].fb[DRONE_FB_LEVEL] = 40;
    c.voice[0].fb[DRONE_FB_TIME] = 237;
    c.voice[0].fb_amount[0] = 20;
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 96;
    c.voice[1].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SQUARE, 60, 64, 0);
    c.voice[1].block[1] = block_of(DRONE_BLOCK_VCF, DRONE_POLIVOKS, 100, 30, 0);
    c.voice[1].fb[DRONE_FB_FROM] = 1;
    c.voice[1].fb[DRONE_FB_TO] = 0;
    c.voice[1].fb[DRONE_FB_LEVEL] = 127;
    c.voice[1].fb[DRONE_FB_TIME] = 5;
    c.voice[2].on = 0;
    drone_init(&engine);
    hash = heard(&c, 150, DRONE_BLOCK_FRAMES, 2166136261u);
    c.voice[0].fb[DRONE_FB_TIME] = 50;
    c.voice[1].fb[DRONE_FB_TO] = 1;
    hash = heard(&c, 100, DRONE_BLOCK_FRAMES, hash);
    /* pinned again on 2026-12-21: the cable's time glides to a new place since its own knobs (drone_fb_back; Kevin: "so i can fine tune it", no click), where it jumped. V0.16's pin was 0xC5CDCA99,
     * and this engine with its time set at once (drone_fb_values, on a scratch copy) gives it still: the glide of the time from 237 to 50 is the one change */
    check_pinned("feedback", hash, 0xD4E0BA7Au);

    c = three_on();                             /* FX blocks let the sound through: the same hash with them as with them away */
    c.voice[0].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, 50, 64, 0);
    c.voice[0].block[1] = block_of(DRONE_BLOCK_VCF, DRONE_MS20, 90, 40, 0);
    c.voice[0].block[2] = block_of(DRONE_BLOCK_FX, 0, 80, 100, 90);
    c.voice[0].block[2].amount[DRONE_FX_MIX][0] = 50;
    c.voice[0].block[3] = block_of(DRONE_BLOCK_VCA, 0, 127, 0, 0);
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 80;
    c.voice[1].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_TRIANGLE, 57, 64, 0);
    c.voice[1].block[1] = block_of(DRONE_BLOCK_FX, 0, 127, 20, 10);
    c.voice[1].send = c.voice[1].send_reverb = 127;
    c.voice[2].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SQUARE, 30, 64, 0);
    c.voice[2].block[1] = block_of(DRONE_BLOCK_VCF, DRONE_WASP, 70, 127, 0);
    c.voice[2].send = c.voice[2].send_reverb = 127;
    for (p = 0; p < 2; p++) {
        drone_init(&engine);
        c.voice[0].on = 1;
        hash = heard(&c, 100, DRONE_BLOCK_FRAMES, 2166136261u);
        c.voice[0].on = 0;
        hash = heard(&c, 120, DRONE_BLOCK_FRAMES, hash);
        c.voice[0].on = 1;
        hash = heard(&c, 60, DRONE_BLOCK_FRAMES, hash);
        if (!p)
            pinned_hash = hash;
        c.voice[0].block[2].type = DRONE_BLOCK_NONE;
        c.voice[1].block[1].type = DRONE_BLOCK_NONE;
    }
    check("FX blocks in two patches, with sends into the end reverb: the same samples as with the blocks away", hash == pinned_hash);

    c = three_on();                             /* the LFOs' cables: to a block's value, to OUT, to the LFOs */
    c.voice[0].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, 45, 64, 0);
    c.voice[0].block[0].amount[DRONE_VCO_PITCH][0] = 30;
    c.voice[0].block[1] = block_of(DRONE_BLOCK_VCF, DRONE_LADDER, 80, 70, 0);
    c.voice[0].block[1].amount[DRONE_VCF_CUTOFF][1] = -60;
    c.voice[0].block[1].amount[DRONE_VCF_RESONANCE][2] = 45;
    c.voice[0].block[2] = block_of(DRONE_BLOCK_VCA, 0, 100, 0, 0);
    c.voice[0].block[2].amount[DRONE_VCA_LEVEL][2] = 40;
    c.voice[0].out_amount[DRONE_OUT_LEVEL][0] = 50;
    c.voice[0].out_amount[DRONE_OUT_SEND][1] = -30;
    c.voice[0].lfo_amount[0][DRONE_LFO_TO_SPEED][1] = 50;
    c.voice[0].lfo_amount[1][DRONE_LFO_TO_DEPTH][2] = -70;
    c.voice[0].lfo_amount[2][DRONE_LFO_TO_SPEED][0] = 25;
    c.voice[0].lfo[0][DRONE_LFO_SPEED] = 96;
    c.voice[0].lfo[1][DRONE_LFO_SPEED] = 60;
    c.voice[0].lfo[1][DRONE_LFO_WAVE] = DRONE_LFO_TRIANGLE;
    c.voice[0].lfo[2][DRONE_LFO_SPEED] = 80;
    c.voice[0].lfo[2][DRONE_LFO_WAVE] = DRONE_LFO_SAW;
    c.voice[0].lfo[2][DRONE_LFO_DEPTH] = 90;
    c.voice[1].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SQUARE, 52, 64, 0);
    c.voice[1].block[0].amount[DRONE_VCO_PITCH][1] = -100;
    c.voice[1].lfo[1][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;
    c.voice[1].lfo[1][DRONE_LFO_SPEED] = 108;
    c.voice[1].param[DRONE_LEVEL] = 20;
    c.voice[2].on = 0;
    drone_init(&engine);
    hash = heard(&c, 250, DRONE_BLOCK_FRAMES, 2166136261u);
    check_pinned("the LFOs' cables", hash, 0xFD64190Fu);

    /* ---- the end of the chain: the delay ---- */
    for (p = 0; p < 256; p++)
        if (drone_delay_length(p) >= DRONE_DELAY_FRAMES || (p && drone_delay_length(p) < drone_delay_length(p - 1))) {
            printf("FAIL: the delay's length at %u\n", p);
            failed = 1;
        }
    check("the delay: 1 ms to nearly a second", drone_delay_length(0) == 44 && drone_delay_length(255) > SECOND * 99 / 100);

    c = plain();                                /* the echoes alone: the voice's level down, its send up, no reverb back */
    c.voice[0].param[DRONE_LEVEL] = 0;
    c.voice[0].send = c.voice[0].send_reverb = 127;
    c.delay[DRONE_DELAY_TIME] = 128;
    c.delay[DRONE_DELAY_TONE] = 127;
    c.delay[DRONE_DELAY_LEVEL] = 127;
    range_ok = 1;
    x = (int32_t)drone_delay_length(128);       /* 11063 frames: a quarter of a second */
    burst_then(&c, SECOND);
    check("the delay: nothing before its time, then the sound", !peak_in(mono, 0, (uint32_t)x) && peak_in(mono, (uint32_t)x, 64) > 100000);
    check("no repeats: one echo, then silence", !peak_in(mono, (uint32_t)x + BURST + 2048u, SECOND - (uint32_t)x - BURST - 2048u));
    kept[0] = peak_in(mono, (uint32_t)x, BURST);
    c.delay[DRONE_DELAY_REPEATS] = 64;
    burst_then(&c, SECOND);
    kept[1] = peak_in(mono, 2u * (uint32_t)x, BURST);
    check("repeats at half: the second echo is half the first", peak_in(mono, (uint32_t)x, BURST) == kept[0]
          && kept[1] > kept[0] * 45 / 100 && kept[1] < kept[0] * 58 / 100);
    c.delay[DRONE_DELAY_LEVEL] = 64;
    burst_then(&c, SECOND);
    check("the delay's level at half: the echo at half", abs(peak_in(mono, (uint32_t)x, BURST) - kept[0] / 2) < kept[0] / 20);
    c.delay[DRONE_DELAY_LEVEL] = 0;
    burst_then(&c, SECOND);
    check("the delay's level down: no echo", silent(SECOND));

    c.delay[DRONE_DELAY_LEVEL] = 127;           /* its tone: the echoes lose their highs */
    c.delay[DRONE_DELAY_REPEATS] = 0;
    for (p = 0; p < 2; p++) {
        drone_init(&engine);
        c.delay[DRONE_DELAY_TONE] = p ? 127 : 0;
        c.voice[0].on = 1;
        render(&c, SECOND);
        render(&c, SECOND);
        tail[p] = part_at(SECOND, 32 * f3) / part_at(SECOND, f3);        /* 5.6 kHz: the filter is at 0.9 kHz */
    }
    check("the delay's tone down: the echo's highs go", tail[0] < tail[1] / 3);

    c.delay[DRONE_DELAY_TONE] = 127;            /* a new time while it runs: the echo comes at the new time, with no jump */
    drone_init(&engine);
    c.voice[0].on = 0;
    render(&c, DRONE_BLOCK_FRAMES);
    c.delay[DRONE_DELAY_TIME] = 64;
    x = (int32_t)drone_delay_length(64);
    for (i = 0; i < 2; i++)
        render(&c, SECOND);
    c.voice[0].on = 1;
    render_from(&c, 0, BURST);
    c.voice[0].on = 0;
    render_from(&c, BURST, SECOND - BURST);
    check("the delay's time changed: the echo is at the new time", !peak_in(mono, 0, (uint32_t)x) && peak_in(mono, (uint32_t)x, 64) > 100000);

    c.delay[DRONE_DELAY_TIME] = 216;            /* the delay goes into the reverb: 0.7 s after the burst, the reverb sounds again */
    c.reverb[DRONE_REVERB_DECAY] = 0;
    c.reverb[DRONE_REVERB_TONE] = 127;
    c.reverb[DRONE_REVERB_RETURN] = 127;
    x = (int32_t)drone_delay_length(216);
    c.delay[DRONE_DELAY_LEVEL] = 0;
    burst_then(&c, SECOND);
    kept[0] = peak_in(side, (uint32_t)x, BURST);
    c.delay[DRONE_DELAY_LEVEL] = 127;
    burst_then(&c, SECOND);
    check("the echoes go into the reverb", peak_in(side, (uint32_t)x, BURST) > 100000 && peak_in(side, (uint32_t)x, BURST) > 10 * kept[0]);

    c.delay[DRONE_DELAY_TIME] = 128;            /* a patch has an FX block: the sends still go into the delay */
    c.voice[0].block[3] = (drone_block_controls_t){ .type = DRONE_BLOCK_FX, .param = { 0, 64, 64 } };
    x = (int32_t)drone_delay_length(128);
    burst_then(&c, SECOND);
    check("a patch has an FX block: the delay still gets the sends", peak_in(mono, (uint32_t)x, BURST) > 100000);
    c.voice[0].block[3].type = DRONE_BLOCK_NONE;

    c.delay[DRONE_DELAY_REPEATS] = 127;         /* repeats at the top: the echoes go on, and stay in the range */
    c.reverb[DRONE_REVERB_RETURN] = 0;
    burst_then(&c, SECOND);
    for (i = 0; i < 20; i++)
        render(&c, SECOND);
    check("repeats at the top: the echoes do not die", range_ok && peak(SECOND) > 100000);

    /* ---- the end of the chain: the compressor ---- */
    for (p = 1; p < 300000; p += 1 + p / 7) {
        double want = log2((double)p) * 4096.0;
        if (fabs((double)drone_log_q12(p) - want) > 48.0 || fabs((double)drone_exp_q12(drone_log_q12(p)) - (double)p) > p / 100.0 + 1.0) {
            printf("FAIL: the compressor's log or its way back at %u\n", p);
            failed = 1;
        }
    }
    check("the compressor's gain of one is 256, to the bit", drone_exp_q12(8 << 12) == 256);
    for (p = 0; p < 128; p++)
        if (fabs((double)drone_release_ms[p] - 20.0 * pow(100.0, p / 127.0)) > 0.51) {
            printf("FAIL: the release table at %u\n", p);
            failed = 1;
        }

    c = plain();                                /* a loud voice: its peak with no compressor. The compressor's own tests are on the engine's out (render_out) */
    c.voice[0].on = 1;
    c.comp[DRONE_COMP_THRESHOLD] = 95;          /* 12 dB below a full sample: a quarter */
    c.comp[DRONE_COMP_RELEASE] = 127;
    drone_init(&engine);
    render_out(&c, SECOND);
    render_out(&c, SECOND);
    memcpy(kept, mono, sizeof kept);
    x = peak(SECOND);
    check("the compressor's ratio at 1: the sound as it is", x > 20000 * 256);
    c.comp[DRONE_COMP_RATIO] = 127;
    drone_init(&engine);
    render_out(&c, SECOND);
    render_out(&c, SECOND);
    check("the ratio at the top: the peak stops at the threshold", abs(peak(SECOND) - 8192 * 256) < 8192 * 256 / 20);
    c.comp[DRONE_COMP_RATIO] = 64;              /* 2 to 1: half of what is above the threshold, in dB */
    drone_init(&engine);
    render_out(&c, SECOND);
    render_out(&c, SECOND);
    low = 8192.0 * 256.0 * pow((double)x / (8192.0 * 256.0), 1.0 - 64.0 / 127.0);
    check("the ratio at 2 to 1", fabs((double)peak(SECOND) - low) < low / 15.0);
    c.comp[DRONE_COMP_RATIO] = 127;             /* a sound below the threshold: not touched */
    c.voice[0].param[DRONE_LEVEL] = 16;
    drone_init(&engine);
    render_out(&c, SECOND);
    memcpy(kept, mono, sizeof kept);
    c.comp[DRONE_COMP_RATIO] = 0;
    drone_init(&engine);
    render_out(&c, SECOND);
    check("below the threshold: the sound as it is, to the bit", peak(SECOND) < 8192 * 256 && !memcmp(kept, mono, sizeof kept));
    x = peak(SECOND);
    c.comp[DRONE_COMP_GAIN] = 64;               /* 12 dB: four times */
    drone_init(&engine);
    render_out(&c, SECOND);
    check("the compressor's gain: 12 dB is four times", abs(peak(SECOND) - 4 * x) < 4 * x / 20);
    c.comp[DRONE_COMP_GAIN] = 127;
    c.voice[0].param[DRONE_LEVEL] = 127;
    range_ok = 1;
    drone_init(&engine);
    render_out(&c, SECOND);
    check("all the gain on a loud sound: the ceiling holds it at a full sample, never above", range_ok && peak(SECOND) <= 32767 * 256 && peak(SECOND) > 29000 * 256);

    c = plain();                                /* the release: a loud voice stops, a quiet one comes back up */
    c.voice[1] = c.voice[0];
    c.voice[1].param[DRONE_LEVEL] = 6;
    c.voice[1].on = 1;
    c.comp[DRONE_COMP_THRESHOLD] = 63;          /* 24 dB below a full sample */
    drone_init(&engine);
    render_out(&c, SECOND);
    x = peak(SECOND);                           /* the quiet one alone: below the threshold */
    c.comp[DRONE_COMP_RATIO] = 127;
    for (p = 0; p < 2; p++) {
        c.comp[DRONE_COMP_RELEASE] = p ? 127 : 0;
        drone_init(&engine);
        c.voice[0].on = 1;
        render_out(&c, SECOND);
        c.voice[0].on = 0;
        render_out(&c, SECOND / 4);
        kept[p] = peak_in(mono, SECOND / 8, SECOND / 8);
    }
    check("a short release: the quiet sound is back at once", x < 2068 * 256 && abs(kept[0] - x) < x / 20);
    check("a long release: the quiet sound stays down", kept[1] < x / 4);

    /* ---- the mixer: a voice's pan, its two sends, and the sends from before or after its level ---- */
    {
        drone_controls_t mixed = plain();
        int32_t left = 0, right = 0, centre;
        uint32_t block;
        mixed.voice[0].on = 1;
        drone_init(&engine);
        stereo_same = 1;
        render(&mixed, SECOND / 4);
        centre = peak(SECOND / 4);
        check("the pan in the centre: the same left and right", stereo_same && centre > 1000000);
        for (i = 0; i < 2u; i++) {              /* all to the left, then all to the right */
            mixed.voice[0].pan = i ? 64 : -64;
            drone_init(&engine);
            for (left = right = 0, block = 0; block < 40u; block++) {
                uint32_t f;
                render_bent(&engine, &mixed, out, DRONE_BLOCK_FRAMES);
                for (f = 0; f < DRONE_BLOCK_FRAMES; f++) {
                    left = abs(out[2 * f]) > left ? abs(out[2 * f]) : left;
                    right = abs(out[2 * f + 1]) > right ? abs(out[2 * f + 1]) : right;
                }
            }
            check(i ? "the pan all to the right: nothing at the left, the right as loud as in the centre"
                    : "the pan all to the left: nothing at the right, the left as loud as in the centre",
                  i ? left == 0 && abs(right - centre) < centre / 100 : right == 0 && abs(left - centre) < centre / 100);
        }
        mixed.voice[0].pan = 32;
        drone_init(&engine);
        for (left = right = 0, block = 0; block < 40u; block++) {
            uint32_t f;
            render_bent(&engine, &mixed, out, DRONE_BLOCK_FRAMES);
            for (f = 0; f < DRONE_BLOCK_FRAMES; f++) {
                left = abs(out[2 * f]) > left ? abs(out[2 * f]) : left;
                right = abs(out[2 * f + 1]) > right ? abs(out[2 * f + 1]) : right;
            }
        }
        check("half way to the right: the left about half as loud, the right as it was", left > centre * 2 / 5 && left < centre * 3 / 5
              && abs(right - centre) < centre / 100);
        mixed.voice[0].pan = 0;

        mixed.voice[0].level_log = 1;           /* the level as a fader: a log curve, 50 dB from its top to nearly its bottom */
        drone_init(&engine);
        render(&mixed, SECOND / 4);
        check("the fader at the top: as loud as the level all open", abs(peak(SECOND / 4) - centre) < centre / 100);
        mixed.voice[0].param[DRONE_LEVEL] = 96;
        drone_init(&engine);
        render(&mixed, SECOND / 4);
        check("the fader at 96: 12 dB down, a quarter", peak(SECOND / 4) > centre * 22 / 100 && peak(SECOND / 4) < centre * 28 / 100);
        mixed.voice[0].param[DRONE_LEVEL] = 64;
        drone_init(&engine);
        render(&mixed, SECOND / 4);
        check("the fader in its middle: 25 dB down", peak(SECOND / 4) > centre * 5 / 100 && peak(SECOND / 4) < centre * 7 / 100);
        mixed.voice[0].param[DRONE_LEVEL] = 1;
        drone_init(&engine);
        render(&mixed, SECOND / 4);
        check("the fader one step from the bottom: very quiet, still there", peak(SECOND / 4) > 0 && peak(SECOND / 4) < centre / 200);
        mixed.voice[0].param[DRONE_LEVEL] = 0;
        drone_init(&engine);
        render(&mixed, SECOND / 4);
        check("the fader at the bottom: silent", silent(SECOND / 4));
        mixed.voice[0].param[DRONE_LEVEL] = 127;
        mixed.voice[0].level_log = 0;

        mixed.reverb[DRONE_REVERB_DECAY] = mixed.reverb[DRONE_REVERB_TONE] = 64;
        mixed.reverb[DRONE_REVERB_RETURN] = 127;
        mixed.voice[0].param[DRONE_LEVEL] = 0;  /* the voice not in the mix: what is heard is the effects only */
        mixed.voice[0].send = 127;              /* the delay's send up, its LEVEL at 0, the reverb's send at 0 */
        drone_init(&engine);
        render(&mixed, SECOND / 2);
        check("the delay's send alone, the delay not heard: nothing in the reverb", silent(SECOND / 2));
        mixed.voice[0].send = 0;
        mixed.voice[0].send_reverb = 127;
        drone_init(&engine);
        render(&mixed, SECOND / 2);
        check("the reverb's send: the reverb is heard, with no delay", peak(SECOND / 2) > 100000);
        mixed.voice[0].post = 1;                /* after the level, which is 0 */
        drone_init(&engine);
        render(&mixed, SECOND / 2);
        check("the sends after the level, the level at 0: nothing goes to the reverb", silent(SECOND / 2));
        mixed.voice[0].param[DRONE_LEVEL] = 64;
        drone_init(&engine);
        stereo_same = 1;
        render(&mixed, SECOND / 2);
        check("the level up again: the reverb is back", !stereo_same);
        mixed.voice[0].send_reverb = 0;
        mixed.voice[0].send = 127;
        mixed.delay[DRONE_DELAY_TIME] = 60;
        mixed.delay[DRONE_DELAY_LEVEL] = 127;
        mixed.reverb[DRONE_REVERB_RETURN] = 0;
        mixed.voice[0].param[DRONE_LEVEL] = 0;
        drone_init(&engine);
        render(&mixed, SECOND / 2);
        check("the delay's send after the level, the level at 0: no echo", silent(SECOND / 2));
        mixed.voice[0].post = 0;
        drone_init(&engine);
        render(&mixed, SECOND / 2);
        check("before the level: the echoes are heard", peak(SECOND / 2) > 100000);
        check("the mixer keeps every sample in its range", range_ok);
    }

    source_tests();
    source_gain_tests();
    string_voice_tests();

    /* ---- the first disruptor, the noise: a new value at its RATE, in so many BITS, some left out by DUST; each voice takes an
     * amount of it, into its SOUND, its PITCH or its CUTOFF. With no amount anywhere it does not run ---- */
    {
        drone_controls_t noisy;
        uint32_t seed = 1u, zeros = 0, tops = 0, others = 0, alone, changes = 0, runs = 0;
        int32_t before = 0;
        double clean, rough;
        for (i = 0; i < 4000; i++) {
            x = drone_noise_value(&seed, 0, 0);
            tops += x == 32767 || x == -32767;
        }
        check("the noise in 1 bit: two heights only, a full sample up or down", tops == 4000);
        for (i = 0; i < 4000; i++) {
            x = drone_noise_value(&seed, 11, 0);
            others += x != 32767 && x != -32767 && x != 0;
            if (x < -32767 || x > 32767)
                tops = 0;
        }
        check("in 12 bits: many heights, all in a sample's range", others > 3900 && tops == 4000);
        for (i = 0; i < 4000; i++)
            zeros += drone_noise_value(&seed, 11, 127) == 0;
        check("DUST all up: nearly every value is left out, a crack is rare", zeros > 3900 && zeros < 4000);
        for (i = 0, zeros = 0; i < 4000; i++)
            zeros += drone_noise_value(&seed, 0, 64) == 0;
        check("DUST in the middle: about half of them", zeros > 1700 && zeros < 2300);
        check("RATE at the top: a new value every frame; 8 steps down: half as often",
              drone_noise_step(127) == 0xFFFFFFFFu && drone_noise_step(119) == 0x80000000u && drone_noise_step(111) == 0x40000000u
              && drone_noise_step(126) < drone_noise_step(127) && drone_noise_step(120) > drone_noise_step(119) && drone_noise_step(0) > 0);

        noisy = plain();                        /* the voice with no oscillator: a level only, so what is heard is the noise */
        noisy.voice[0].block[OSC].type = DRONE_BLOCK_VCA;
        noisy.voice[0].block[OSC].param[0] = 127;
        noisy.voice[0].block[FILTER].type = noisy.voice[0].block[AMP].type = DRONE_BLOCK_NONE;
        noisy.voice[0].on = 1;
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 11;
        drone_init(&engine);
        seed = engine.noise.seed;
        render(&noisy, SECOND / 4);
        check("no amount in any voice: the noise does not run, and nothing is heard", silent(SECOND / 4) && engine.noise.seed == seed);
        noisy.voice[0].dis[DRONE_DIS_NOISE] = 127;
        range_ok = 1;
        render(&noisy, SECOND / 4);
        check("an amount into the voice's sound: the noise is heard, in its range", peak(SECOND / 4) > 4000000 && range_ok && engine.noise.seed != seed);
        for (i = SECOND / 8; i < SECOND / 4; i++)
            changes += mono[i] != mono[i - 1];
        check("at the top RATE it changes every frame", changes > SECOND / 8 - 100);
        noisy.voice[0].dis[DRONE_DIS_NOISE] = 32;              /* quiet enough for the mix's soft top to leave it as it is */
        render(&noisy, SECOND / 4);
        kept[0] = peak_in(mono, SECOND / 8, SECOND / 8);
        noisy.voice[0].dis[DRONE_DIS_NOISE] = 16;
        render(&noisy, SECOND / 4);
        check("half the amount: half as loud", kept[0] > 1000000 && abs(peak_in(mono, SECOND / 8, SECOND / 8) - kept[0] / 2) < kept[0] / 16);
        noisy.voice[0].dis[DRONE_DIS_NOISE] = 127;
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127 - 40;       /* five octaves down: a new value every 32 frames */
        render(&noisy, SECOND / 4);
        for (i = SECOND / 8, changes = 0; i < SECOND / 4; i++)
            changes += mono[i] != mono[i - 1];
        check("RATE five octaves down: a value is held 32 frames", changes > SECOND / 8 / 32 - 20 && changes <= SECOND / 8 / 32 + 2);
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 0;
        render(&noisy, SECOND / 4);
        for (i = SECOND / 8; i < SECOND / 4; i++) {
            runs += abs(abs(mono[i]) - abs(mono[SECOND / 8])) > 2 * 256;        /* the level rounds down: a step apart, up and down */
            before = mono[i];
        }
        check("1 bit: one loudness only, up or down", runs == 0 && abs(before) > 4000000);
        noisy.voice[0].on = 0;
        render(&noisy, SECOND / 4);
        seed = engine.noise.seed;
        render(&noisy, SECOND / 4);
        check("the voice off: no noise from it, and the noise stops", silent(SECOND / 4) && engine.noise.seed == seed);

        noisy = plain();                        /* a saw at 174.6 Hz, its filter half open */
        noisy.voice[0].on = 1;
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 11;
        CUTOFF(noisy, 0) = 80;
        drone_init(&engine);
        alone = heard(&noisy, 40, 256, 2166136261u);
        noisy.voice[0].dis_to[DRONE_DIS_NOISE] = DRONE_TO_PITCH;
        drone_init(&engine);
        check("a target with no amount: the same sound to the bit", heard(&noisy, 40, 256, 2166136261u) == alone);
        drone_init(&engine);
        render(&noisy, SECOND / 2);
        clean = part_at(SECOND / 2, 300.0);     /* between the saw's first two parts: nearly nothing there */
        noisy.voice[0].dis[DRONE_DIS_NOISE] = 127;
        range_ok = 1;
        drone_init(&engine);
        render(&noisy, SECOND / 2);
        rough = part_at(SECOND / 2, 300.0);
        check("into the pitch: the oscillator's parts are spread, in its range", rough > 20.0 * clean && rough > 100.0 && range_ok);
        noisy.voice[0].dis_to[DRONE_DIS_NOISE] = DRONE_TO_CUTOFF;
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127 - 64;       /* slow: a new cutoff a few times a second, and the loudness goes with it */
        noisy.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 2;
        noisy.voice[0].dis[DRONE_DIS_NOISE] = 0;
        drone_init(&engine);
        render(&noisy, SECOND);
        kept[0] = (int32_t)swells(SECOND);
        noisy.voice[0].dis[DRONE_DIS_NOISE] = 127;
        range_ok = 1;
        drone_init(&engine);
        render(&noisy, SECOND);
        check("into the cutoff: the filter opens and closes with the noise's steps", kept[0] <= 1 && swells(SECOND) >= 3 && range_ok);
    }

    /* ---- the second disruptor, the pulse: its RATE, its WIDTH, and SKIP leaves pulses out. It cuts a voice, or lifts its
     * pitch or its cutoff ---- */
    {
        static int16_t pulse[SECOND];
        drone_chop_t chop = { .seed = 2u };
        drone_controls_t chopped;
        uint8_t values[DRONE_DIS_NPARAM] = { [DRONE_CHOP_RATE] = 60, [DRONE_CHOP_WIDTH] = 63, [DRONE_CHOP_SKIP] = 0 };
        uint32_t rises = 0, open = 0, alone, plain_cycles;
        for (i = 0; i + 256u <= SECOND; i += 256u)
            drone_chop(&chop, values, pulse + i, 256);
        for (i = 1; i < SECOND - 256u; i++) {
            rises += pulse[i - 1] < 16384 && pulse[i] >= 16384;
            open += pulse[i] == 32767;
            if (pulse[i] < 0 || abs(pulse[i] - pulse[i - 1]) > DRONE_CHOP_EDGE)
                failed = 1, puts("FAIL: the pulse is below zero, or an edge is a jump");
        }
        check("the pulse at RATE 60: 8 a second (five octaves under pitch 60), open half of the time", rises >= 7 && rises <= 9
              && open > SECOND * 45 / 100 && open < SECOND * 55 / 100);
        check("12 steps up: twice as fast", drone_chop_step(72) > 2 * drone_chop_step(60) - 8 && drone_chop_step(72) < 2 * drone_chop_step(60) + 8);
        values[DRONE_CHOP_WIDTH] = 15;
        for (i = 0, open = 0; i + 256u <= SECOND; i += 256u)
            drone_chop(&chop, values, pulse + i, 256);
        for (i = 0; i < SECOND - 256u; i++)
            open += pulse[i] == 32767;
        check("a narrow WIDTH: open an eighth of the time", open > SECOND * 9 / 100 && open < SECOND * 14 / 100);
        values[DRONE_CHOP_RATE] = 96;           /* 64 a second */
        values[DRONE_CHOP_SKIP] = 64;
        for (i = 0, rises = 0; i + 256u <= SECOND; i += 256u)
            drone_chop(&chop, values, pulse + i, 256);
        for (i = 1; i < SECOND - 256u; i++)
            rises += pulse[i - 1] < 16384 && pulse[i] >= 16384;
        check("SKIP in the middle: about half of the 64 pulses are left out", rises > 18 && rises < 46);

        chopped = plain();                      /* a saw at 174.6 Hz */
        chopped.voice[0].on = 1;
        chopped.dis[DRONE_DIS_CHOP][DRONE_CHOP_RATE] = 60;
        chopped.dis[DRONE_DIS_CHOP][DRONE_CHOP_WIDTH] = 63;
        drone_init(&engine);
        alone = heard(&chopped, 40, 256, 2166136261u);
        chopped.voice[0].dis_to[DRONE_DIS_CHOP] = DRONE_TO_PITCH;
        drone_init(&engine);
        check("the pulse with no amount: the same sound to the bit, and it does not run",
              heard(&chopped, 40, 256, 2166136261u) == alone && engine.chop.phase == 0);
        drone_init(&engine);
        render(&chopped, SECOND);
        plain_cycles = cycles(SECOND);
        chopped.voice[0].dis[DRONE_DIS_CHOP] = 127;
        range_ok = 1;
        drone_init(&engine);
        render(&chopped, SECOND);
        check("into the pitch: up while the pulse is open, so more cycles in the second", cycles(SECOND) > plain_cycles * 13 / 10
              && cycles(SECOND) < plain_cycles * 16 / 10 && range_ok && engine.chop.phase != 0);
        chopped.voice[0].dis_to[DRONE_DIS_CHOP] = DRONE_TO_SOUND;
        drone_init(&engine);
        render(&chopped, SECOND);
        check("into the sound: the voice is cut 8 times a second", swells(SECOND) >= 7 && swells(SECOND) <= 9);
        chopped.voice[0].dis[DRONE_DIS_CHOP] = 40;
        drone_init(&engine);
        render(&chopped, SECOND);
        check("a small amount: the voice only gets a little quieter, it is not cut", swells(SECOND) <= 1);
        chopped.voice[0].dis[DRONE_DIS_CHOP] = 127;
        chopped.voice[0].dis_to[DRONE_DIS_CHOP] = DRONE_TO_CUTOFF;
        CUTOFF(chopped, 0) = 30;
        drone_init(&engine);
        render(&chopped, SECOND);
        check("into the cutoff: the filter opens on each pulse", swells(SECOND) >= 7 && swells(SECOND) <= 9 && range_ok);
    }

    /* ---- the third disruptor, the ring's sine: its FREQ, FOLD bends it over, DRIFT lets it wander. It multiplies a voice's
     * sound, or bends its pitch or its cutoff ---- */
    {
        static int16_t sine[SECOND];
        drone_ring_t ring = { .seed = 3u };
        drone_controls_t rung;
        uint8_t values[DRONE_DIS_NPARAM] = { [DRONE_RING_FREQ] = 57 };
        uint32_t ups = 0, folded_ups = 0, slow = SECOND, fast = 0, alone;
        double none, there, carrier;
        int32_t top = 0;
        for (i = 0; i + 256u <= SECOND; i += 256u)
            drone_ring(&ring, values, sine + i, 256);
        for (i = 1; i < SECOND - 256u; i++) {
            ups += sine[i - 1] < 0 && sine[i] >= 0;
            top = sine[i] > top ? sine[i] : top;
        }
        check("the sine at FREQ 57: 220 Hz, a full sample high", ups >= 218 && ups <= 221 && top > 32000);
        values[DRONE_RING_FOLD] = 127;
        for (i = 0; i + 256u <= SECOND; i += 256u)
            drone_ring(&ring, values, sine + i, 256);
        for (i = 1; i < SECOND - 256u; i++)
            folded_ups += sine[i - 1] < 0 && sine[i] >= 0;
        check("FOLD all up: the sine is folded on itself, three times as many ways up through zero", folded_ups > 3 * ups - 10 && folded_ups < 3 * ups + 10);
        check("a fold stays in a sample's range, and none leaves the sine as it is", drone_ring_fold(32767, 127) <= 32767 && drone_ring_fold(32767, 127) >= -32767
              && drone_ring_fold(-32767, 64) >= -32767 && drone_ring_fold(12345, 0) == 12345 && drone_ring_fold(-32767, 0) == -32767);
        values[DRONE_RING_FOLD] = 0;
        values[DRONE_RING_DRIFT] = 127;
        for (p = 0; p < 40; p++) {              /* a quarter of a second at a time */
            for (i = 0, ups = 0; i + 256u <= SECOND / 4; i += 256u)
                drone_ring(&ring, values, sine + i, 256);
            for (i = 1; i < SECOND / 4 - 256u; i++)
                ups += sine[i - 1] < 0 && sine[i] >= 0;
            slow = ups < slow ? ups : slow;
            fast = ups > fast ? ups : fast;
        }
        check("DRIFT all up: its frequency wanders, below and above its own, not more than an octave", slow < 48 && fast > 62 && slow > 26 && fast < 112);

        rung = plain();                         /* a triangle at 440 Hz */
        rung.voice[0].on = 1;
        WAVE(rung, 0) = DRONE_TRIANGLE;
        PITCH(rung, 0) = 69;
        rung.dis[DRONE_DIS_RING][DRONE_RING_FREQ] = 57;
        drone_init(&engine);
        alone = heard(&rung, 40, 256, 2166136261u);
        rung.voice[0].dis_to[DRONE_DIS_RING] = DRONE_TO_CUTOFF;
        drone_init(&engine);
        check("the sine with no amount: the same sound to the bit, and it does not run",
              heard(&rung, 40, 256, 2166136261u) == alone && engine.ring.phase == 0);
        rung.voice[0].dis_to[DRONE_DIS_RING] = DRONE_TO_SOUND;
        drone_init(&engine);
        render(&rung, SECOND / 2);
        none = part_at(SECOND / 2, 660.0);
        carrier = part_at(SECOND / 2, 440.0);
        rung.voice[0].dis[DRONE_DIS_RING] = 127;
        range_ok = 1;
        drone_init(&engine);
        render(&rung, SECOND / 2);
        there = part_at(SECOND / 2, 660.0);
        check("into the sound: the voice times the sine has the sum and the difference of the two frequencies, and not its own",
              there > 50.0 * none && part_at(SECOND / 2, 220.0) > 50.0 * none && part_at(SECOND / 2, 440.0) < carrier / 20.0 && range_ok);
        rung.voice[0].dis[DRONE_DIS_RING] = 64;
        drone_init(&engine);
        render(&rung, SECOND / 2);
        check("half the amount: half of its own sound is left", part_at(SECOND / 2, 440.0) > carrier / 3.0 && part_at(SECOND / 2, 440.0) < carrier / 1.5);
        rung.voice[0].dis[DRONE_DIS_RING] = 60;
        rung.voice[0].dis_to[DRONE_DIS_RING] = DRONE_TO_PITCH;
        drone_init(&engine);
        render(&rung, SECOND / 2);
        check("into the pitch: bent 220 times a second, it gets new parts", part_at(SECOND / 2, 660.0) > 50.0 * none && range_ok);
        rung.voice[0].dis[DRONE_DIS_NOISE] = rung.voice[0].dis[DRONE_DIS_CHOP] = rung.voice[0].dis[DRONE_DIS_RING] = 127;
        rung.voice[0].dis_to[DRONE_DIS_NOISE] = rung.voice[0].dis_to[DRONE_DIS_CHOP] = DRONE_TO_PITCH;
        rung.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
        rung.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 11;
        rung.dis[DRONE_DIS_CHOP][DRONE_CHOP_RATE] = 100;
        rung.dis[DRONE_DIS_CHOP][DRONE_CHOP_WIDTH] = 63;
        rung.voice[1] = rung.voice[0];
        rung.voice[2] = rung.voice[0];
        for (i = 0; i < DRONE_DISRUPTORS; i++)
            rung.voice[2].dis_to[i] = DRONE_TO_SOUND;
        rung.voice[0].dis_to[DRONE_DIS_RING] = DRONE_TO_CUTOFF;
        drone_init(&engine);
        render(&rung, SECOND);
        check("the three disruptors all open into every place: every sample in its range", range_ok && peak(SECOND) > 100000);
    }

    /* ---- the bank: 12 LFOs for the whole instrument, and a clock ---- */
    {
        drone_controls_t bank;
        int32_t most, least, was_height, change, slow_change = 0, fast_change = 0;
        uint32_t n, l, k, up, near, ok, step = 1;
        double got;

        /* the shapes: the pure function the engine and the screen share, against the draft's at WIDTH 0, 50, 100 */
        {
            static const double place[10] = { 0.0, 0.02, 0.13, 0.26, 0.49, 0.51, 0.62, 0.77, 0.97, 0.999 };
            static const uint32_t width[3] = { 0, 50, 100 };
            static const char *const name[DRONE_BANK_NSHAPE] = {
                "GATE", "RATCHET2", "RATCHET4", "SOFT_GATE", "TRIANGLE", "TRAPEZOID", "SINE", "HUMP", "EXP", "SOFT_EXP",
                "LOG", "SOFT_LOG", "RANDOM", "SOFT_RANDOM",
            };
            uint32_t shape, w, at;
            for (shape = 0; shape < DRONE_BANK_NSHAPE; shape++) {
                /* the sine's shapes come from drone_lfo_wave, two parabolas: HUMP within 6 % of a true half sine,
                 * the raised cosines (SINE, SOFT_RANDOM's ease) within 3 % */
                double near_enough = shape == DRONE_BANK_HUMP ? 0.06 : shape == DRONE_BANK_SINE || shape == DRONE_BANK_SOFT_RANDOM ? 0.03 : 0.01;
                for (w = 0, ok = 1; w < 3u; w++)
                    for (at = 0; at < 10u; at++) {
                        int32_t h = drone_bank_shape(shape, AT(place[at]), width[w], 0x3000u, 0xD000u);
                        ok &= fabs(h / 32767.0 - shape_want(shape, place[at], width[w], 0x3000 / 65536.0, 0xD000 / 65536.0)) < near_enough;
                    }
                if (!ok) {
                    printf("FAIL: the shape %s is not the draft's\n", name[shape]);
                    failed = 1;
                }
                for (w = 0, ok = 1; w <= 120u; w += 3u)     /* every WIDTH, and above its top: 0 .. 32767 */
                    for (at = 0; at < 256u; at++) {
                        int32_t h = drone_bank_shape(shape, at << 24 | at, w, at * 257u, 65535u - at * 251u);
                        ok &= h >= 0 && h <= 32767;
                    }
                check("every shape, any WIDTH and any place: a height 0 .. 32767", ok);
            }
            for (at = 0, ok = 1, up = 0; at < 4096u; at++) {
                ok &= drone_bank_shape(DRONE_BANK_GATE, at << 20, 0, 0, 0) == 0 && drone_bank_shape(DRONE_BANK_GATE, at << 20, 100, 0, 0) == 32767;
                up += drone_bank_shape(DRONE_BANK_GATE, at << 20, 25, 0, 0) == 32767;
            }
            check("GATE: WIDTH 0 always down, 100 always up, 25 up for a quarter of the step", ok && up == 1024);
            check("TRIANGLE: WIDTH 0 a ramp down, 100 a ramp up, 50 its top at the half",
                  drone_bank_shape(DRONE_BANK_TRIANGLE, 0, 0, 0, 0) == 32767 && drone_bank_shape(DRONE_BANK_TRIANGLE, 0xFFFFFFFFu, 0, 0, 0) < 10
                  && drone_bank_shape(DRONE_BANK_TRIANGLE, 0, 100, 0, 0) == 0 && drone_bank_shape(DRONE_BANK_TRIANGLE, 0xFFFFFFFFu, 100, 0, 0) > 32750
                  && drone_bank_shape(DRONE_BANK_TRIANGLE, 0x80000000u, 50, 0, 0) == 32767);
            check("SINE: 0 at both ends of the step, 1 at WIDTH", drone_bank_shape(DRONE_BANK_SINE, 0, 50, 0, 0) == 0
                  && drone_bank_shape(DRONE_BANK_SINE, 0x80000000u, 50, 0, 0) == 32767 && drone_bank_shape(DRONE_BANK_SINE, AT(0.2), 20, 0, 0) == 32767
                  && drone_bank_shape(DRONE_BANK_SINE, 0xFFFFFFFFu, 50, 0, 0) < 10);
            check("RANDOM: WIDTH 0 the middle whatever the number, 100 all of its way", drone_bank_shape(DRONE_BANK_RANDOM, 0, 0, 0, 0) == 16384
                  && drone_bank_shape(DRONE_BANK_RANDOM, 0, 0, 65535, 0) == 16384 && drone_bank_shape(DRONE_BANK_RANDOM, AT(0.5), 100, 0, 0) == 0
                  && drone_bank_shape(DRONE_BANK_RANDOM, AT(0.5), 100, 65535, 0) == 32767);
            check("SOFT_RANDOM: from this step's height to the next one's", drone_bank_shape(DRONE_BANK_SOFT_RANDOM, 0, 30, 0x2000u, 0xE000u) == 0x1000
                  && abs(drone_bank_shape(DRONE_BANK_SOFT_RANDOM, 0xFFFFFFFFu, 30, 0x2000u, 0xE000u) - 0x7000) < 8);
        }

        /* the Euclidean pattern */
        {
            uint8_t value[DRONE_BANK_NPARAM];
            uint32_t trigs, randoms, empties, cell, lfo, other_order;
            bank_start(value);
            check("STEPS 0: no pattern", drone_bank_cells(value) == 0 && drone_bank_spec[DRONE_BANK_STEPS].start == 0);
            value[DRONE_BANK_STEPS] = 8;
            value[DRONE_BANK_TRIGS] = 3;
            for (cell = 0, ok = 1; cell < 8u; cell++)
                ok &= drone_bank_cell(0, value, cell) == (cell == 0 || cell == 3 || cell == 6 ? DRONE_BANK_TRIG : DRONE_BANK_EMPTY);
            check("8 steps, 3 trigs: x..x..x.", ok && drone_bank_cells(value) == 8);
            value[DRONE_BANK_SHIFT] = 1;
            for (cell = 0, ok = 1; cell < 8u; cell++)
                ok &= drone_bank_cell(0, value, cell) == (cell == 1 || cell == 4 || cell == 7 ? DRONE_BANK_TRIG : DRONE_BANK_EMPTY);
            value[DRONE_BANK_SHIFT] = 9;
            for (cell = 0; cell < 8u; cell++)
                ok &= drone_bank_cell(0, value, cell) == (cell == 1 || cell == 4 || cell == 7 ? DRONE_BANK_TRIG : DRONE_BANK_EMPTY);
            check("SHIFT 1: the trigs a cell later, .x..x..x; SHIFT 9 the same, round the 8", ok);
            value[DRONE_BANK_SHIFT] = 0;
            value[DRONE_BANK_TRIGS] = 16;
            for (cell = 0, trigs = 0; cell < 8u; cell++)
                trigs += drone_bank_cell(0, value, cell) == DRONE_BANK_TRIG;
            value[DRONE_BANK_TRIGS] = 1;
            for (cell = 0, ok = 1; cell < 8u; cell++)
                ok &= drone_bank_cell(0, value, cell) == (cell == 0 ? DRONE_BANK_TRIG : DRONE_BANK_EMPTY);
            check("TRIGS above STEPS: every cell; TRIGS 1: the first", trigs == 8 && ok);
            value[DRONE_BANK_TRIGS] = 3;
            value[DRONE_BANK_PAD] = 2;
            ok = drone_bank_cells(value) == 10 && drone_bank_cell(0, value, 8) == DRONE_BANK_EMPTY && drone_bank_cell(0, value, 9) == DRONE_BANK_EMPTY
                 && drone_bank_cell(0, value, 6) == DRONE_BANK_TRIG && drone_bank_cell(0, value, 10) == DRONE_BANK_EMPTY;
            check("PAD 2: two empty cells after the 8", ok);
            value[DRONE_BANK_RAND] = 2;
            for (lfo = 0, ok = 1, other_order = 0; lfo < DRONE_BANK_LFOS; lfo++) {
                for (cell = 0, trigs = 0, randoms = 0, empties = 0; cell < 10u; cell++) {
                    uint32_t got = drone_bank_cell(lfo, value, cell);
                    trigs += got == DRONE_BANK_TRIG;
                    randoms += got == DRONE_BANK_RANDOM_TRIG;
                    empties += got == DRONE_BANK_EMPTY;
                    ok &= got == drone_bank_cell(lfo, value, cell);     /* the same each time it is asked */
                    other_order |= lfo && got != drone_bank_cell(0, value, cell);
                }
                ok &= trigs == 3 && randoms == 2 && empties == 5 && drone_bank_cell(lfo, value, 0) == DRONE_BANK_TRIG;
            }
            check("RAND 2: two of the seven empty cells, pads too, are trigs; the Euclidean ones stay", ok);
            check("each LFO has its own order for them", other_order);
            value[DRONE_BANK_RAND] = 8;
            for (cell = 0, randoms = 0; cell < 10u; cell++)
                randoms += drone_bank_cell(5, value, cell) == DRONE_BANK_RANDOM_TRIG;
            check("RAND above the empty cells: all of them", randoms == 7);

            /* which steps play */
            bank_start(value);
            for (cell = 0, ok = 1; cell < 1000u; cell++)
                ok &= drone_bank_plays(0, value, cell, 0);
            check("no pattern, PROB 100, no nap: every step plays", ok && drone_bank_spec[DRONE_BANK_PROB].start == 100);
            value[DRONE_BANK_STEPS] = 8;
            value[DRONE_BANK_TRIGS] = 3;
            for (cell = 0, ok = 1; cell < 24u; cell++)
                ok &= drone_bank_plays(0, value, cell, 0) == (drone_bank_cell(0, value, cell % 8u) != DRONE_BANK_EMPTY);
            check("a pattern: a step plays on a trig, round the pattern", ok);
            value[DRONE_BANK_STEPS] = 0;
            for (k = 0; k < 3u; k++) {
                static const uint8_t prob[3] = { 0, 50, 25 };
                value[DRONE_BANK_PROB] = prob[k];
                for (cell = 0, up = 0; cell < 2000u; cell++)
                    up += (uint32_t)drone_bank_plays(3, value, cell, 0);
                check(k == 0 ? "PROB 0: no step plays" : k == 1 ? "PROB 50: about half of them" : "PROB 25: about a quarter",
                      k == 0 ? up == 0 : k == 1 ? up > 900 && up < 1100 : up > 400 && up < 600);
            }
            value[DRONE_BANK_PROB] = 100;
            value[DRONE_BANK_LOOP] = 4;
            value[DRONE_BANK_NAP] = 2;
            value[DRONE_BANK_WAKE] = 3;
            for (lfo = 0, ok = 1; lfo < 10u; lfo++)     /* lfo: the loop here */
                ok &= drone_bank_plays(0, value, 1, lfo) == (lfo % 5u < 3u);
            check("WAKE 3, NAP 2: three loops play, two rest", ok);
            value[DRONE_BANK_LSHIFT] = 1;
            for (lfo = 0, ok = 1; lfo < 10u; lfo++)
                ok &= drone_bank_plays(0, value, 1, lfo) == ((lfo + 1u) % 5u < 3u);
            check("LSHIFT 1: the rests a loop earlier", ok);
            value[DRONE_BANK_LOOP] = 0;
            for (lfo = 0, ok = 1; lfo < 10u; lfo++)
                ok &= drone_bank_plays(0, value, 1, lfo);
            check("no loop: no nap", ok);

            /* a loop's steps, and the height of a step that does not play */
            bank_start(value);
            value[DRONE_BANK_LOOP] = 3;
            n = 2, l = 7;
            drone_bank_step_after(value, &n, &l);
            k = n == 0 && l == 8;
            n = 1;
            drone_bank_step_after(value, &n, &l);
            check("a free loop of 3 cycles: 3 steps, then the first of the next loop", k && n == 2 && l == 8 && drone_bank_loop_steps(value) == 3);
            value[DRONE_BANK_SYNC] = 1;
            value[DRONE_BANK_RATIO] = ratio_of(1, 2);
            value[DRONE_BANK_LOOP] = 5;
            k = drone_bank_loop_steps(value) == 3;
            value[DRONE_BANK_RATIO] = ratio_of(4, 1);
            check("synced: 5 beats of 2-beat cycles are 3 steps, the last one half; of x4 20", k && drone_bank_loop_steps(value) == 20);
            value[DRONE_BANK_RATIO] = ratio_of(2, 3);
            value[DRONE_BANK_LOOP] = 4;
            k = drone_bank_loop_steps(value) == 3;
            value[DRONE_BANK_LOOP] = 6;
            k &= drone_bank_loop_steps(value) == 4;
            value[DRONE_BANK_RATIO] = ratio_of(7, 5);
            value[DRONE_BANK_LOOP] = 32;
            check("synced, 2 cycles in 3 beats: 4 beats are 3 steps, the last one cut short, 6 beats 4; 7 in 5: 32 beats are 45",
                  k && drone_bank_loop_steps(value) == 45);
            value[DRONE_BANK_LOOP] = 0;
            n = 4000000000u;
            drone_bank_step_after(value, &n, &l);
            check("no loop: the steps count on", n == 4000000001u && drone_bank_loop_steps(value) == 0);
            bank_start(value);
            value[DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
            value[DRONE_BANK_WIDTH] = 100;
            ok = drone_bank_height(0, value, 5, 0, AT(0.3), 9000) == 32767;
            value[DRONE_BANK_RANGE] = 1;
            ok &= drone_bank_height(0, value, 5, 0, AT(0.3), 9000) == 32767;
            value[DRONE_BANK_WIDTH] = 0;
            ok &= drone_bank_height(0, value, 5, 0, AT(0.3), 9000) == 0;
            value[DRONE_BANK_RANGE] = 0;
            ok &= drone_bank_height(0, value, 5, 0, AT(0.3), 9000) == -32767;
            check("RANGE: both ways, 0 .. 1 is -32767 .. 32767; up only, 0 .. 32767", ok);
            value[DRONE_BANK_PROB] = 0;
            value[DRONE_BANK_WIDTH] = 100;
            ok = drone_bank_height(0, value, 5, 0, AT(0.3), 9000) == 9000;      /* a gate */
            value[DRONE_BANK_SHAPE] = DRONE_BANK_RANDOM;
            ok &= drone_bank_height(0, value, 5, 0, AT(0.3), -9000) == -9000;
            value[DRONE_BANK_SHAPE] = DRONE_BANK_SOFT_RANDOM;
            value[DRONE_BANK_RANGE] = 1;
            ok &= drone_bank_height(0, value, 5, 0, AT(0.3), 9000) == 9000;
            check("a step that does not play: the height held, for every shape: no jump", ok);
            ok = drone_bank_held_after(0, value, 5, 0, 1234) == 1234;
            value[DRONE_BANK_PROB] = 100;
            value[DRONE_BANK_SHAPE] = DRONE_BANK_RANDOM;
            ok &= drone_bank_held_after(4, value, 5, 0, 1234)
                  == drone_bank_shape(DRONE_BANK_RANDOM, 0, 100, drone_bank_random(4, 5, DRONE_BANK_USE_HEIGHT), 0);
            value[DRONE_BANK_RANGE] = 0;
            ok &= drone_bank_held_after(4, value, 5, 0, 1234)
                  == 2 * drone_bank_shape(DRONE_BANK_RANDOM, 0, 100, drone_bank_random(4, 5, DRONE_BANK_USE_HEIGHT), 0) - 32767;
            value[DRONE_BANK_SHAPE] = DRONE_BANK_GATE;      /* all up: its end is the top */
            ok &= drone_bank_held_after(4, value, 5, 0, 1234) == 32767;
            check("the height held after a step: its own at its end (as RANGE has it) if it played, or the one before", ok);

            /* LEVEL, OFFSET and the limit */
            bank_start(value);
            ok = drone_bank_out(32767, value) == 32767 && drone_bank_out(-32767, value) == -32767 && drone_bank_out(1000, value) == 1000;
            value[DRONE_BANK_LEVEL] = 50;
            ok &= drone_bank_out(32767, value) == 16383 && drone_bank_out(-20000, value) == -10000;
            value[DRONE_BANK_LEVEL] = 100;
            value[DRONE_BANK_OFFSET] = 150;
            ok &= drone_bank_out(0, value) == 16383 && drone_bank_out(32767, value) == 32767 && drone_bank_out(-32767, value) == -16384;
            value[DRONE_BANK_OFFSET] = 0;
            ok &= drone_bank_out(0, value) == -32767 && drone_bank_out(-32767, value) == -32767;
            value[DRONE_BANK_LEVEL] = 0;
            value[DRONE_BANK_OFFSET] = 200;
            ok &= drone_bank_out(-32767, value) == 32767;
            check("the output: the height times LEVEL %, OFFSET - 100 % of a full output added, kept in -32767 .. 32767", ok);
        }

        /* random numbers: the same for one LFO, one step and one use, and spread */
        for (n = 0, ok = 1, up = 0, k = 0; n < 4096u; n++) {
            uint32_t r = drone_bank_random(n % 12u, n, DRONE_BANK_USE_HEIGHT);
            ok &= r <= 65535u && r == drone_bank_random(n % 12u, n, DRONE_BANK_USE_HEIGHT);
            up += r >= 32768u;
            k += r != drone_bank_random(n % 12u, n, DRONE_BANK_USE_CHANCE);
        }
        check("a random number: 0 .. 65535, always the same, half of them in the top half, another for another use",
              ok && up > 1900 && up < 2200 && k > 4000);

        /* a free LFO's rate: the voices' LFOs' curve */
        bank = banked();
        drone_init(&engine);
        got = bank_cycles(&bank, 0, (uint32_t)(60.0 * CALLS_A_SECOND));
        check("RATE 40, free: a cycle in 6.25 s (10 in a minute), with all the voices silent", fabs(got - 60.0 / 6.25) < 0.1);
        bank.bank[0][DRONE_BANK_RATE] = 0;
        drone_init(&engine);
        got = bank_cycles(&bank, 0, (uint32_t)(63.0 * CALLS_A_SECOND));
        check("RATE 0: a cycle in 63 s", fabs(got - 1.0) < 0.02);
        bank.bank[0][DRONE_BANK_RATE] = 127;
        drone_init(&engine);
        got = bank_cycles(&bank, 0, (uint32_t)(4.0 * CALLS_A_SECOND));
        check("RATE 127: 24 cycles a second", fabs(got / 4.0 - 24.0) < 0.6);
        check("with no loop a free LFO's step counts its cycles", engine.bank.lfo[0].step == engine.bank.lfo[0].turns
              && engine.bank.lfo[0].step > 90u && engine.bank.lfo[0].loop == 0);

        /* the clock */
        bank = banked();
        drone_init(&engine);
        check("the clock starts at 60 BPM: 10 beats in 10 s", DRONE_TEMPO_START == 60 && fabs(beats_in(&bank, (uint32_t)(10.0 * CALLS_A_SECOND)) - 10.0) < 0.02);
        bank.tempo = 120;
        drone_init(&engine);
        check("120 BPM: 20 beats in 10 s", fabs(beats_in(&bank, (uint32_t)(10.0 * CALLS_A_SECOND)) - 20.0) < 0.04);
        bank.tempo = 5;
        drone_init(&engine);
        got = beats_in(&bank, (uint32_t)(12.0 * CALLS_A_SECOND));
        bank.tempo = 0;
        drone_init(&engine);
        check("a tempo below 10 BPM: 10 BPM", fabs(got - 2.0) < 0.01 && fabs(beats_in(&bank, (uint32_t)(12.0 * CALLS_A_SECOND)) - 2.0) < 0.01
              && DRONE_TEMPO_LOW == 10 && DRONE_TEMPO_HIGH == 300);
        bank.tempo = 65535;
        drone_init(&engine);
        check("above 300 BPM: 300 BPM, 50 beats in 10 s", fabs(beats_in(&bank, (uint32_t)(10.0 * CALLS_A_SECOND)) - 50.0) < 0.1);

        /* a synced LFO is locked to the clock: its phase from the beats, never on its own */
        bank = banked();
        {
            const uint8_t ratio[8] = { ratio_of(1, 1), ratio_of(2, 1), ratio_of(3, 1), ratio_of(16, 1),
                                       ratio_of(1, 2), ratio_of(1, 3), ratio_of(1, 4), ratio_of(1, 32) };
            for (l = 0; l < 8u; l++) {
                bank.bank[l][DRONE_BANK_SYNC] = 1;
                bank.bank[l][DRONE_BANK_RATIO] = ratio[l];
                bank.bank[l][DRONE_BANK_RATE] = (uint8_t)(l * 15u);  /* no effect on a synced LFO */
            }
        }
        bank.bank[8][DRONE_BANK_SYNC] = 1;      /* 1 beat, a quarter of a cycle on */
        bank.bank[8][DRONE_BANK_RATIO] = ratio_of(1, 1);
        bank.bank[8][DRONE_BANK_PHASE] = 32;
        bank.bank[9][DRONE_BANK_SYNC] = 1;      /* x3 in loops of 7 beats: as x3 with no loop */
        bank.bank[9][DRONE_BANK_RATIO] = ratio_of(3, 1);
        bank.bank[9][DRONE_BANK_LOOP] = 7;
        bank.tempo = 290;
        cable(bank.tempo_mod, KNOB_FROM_LFO + BANK_UP, 37);        /* the tempo moved on the way: the lock holds */
        bank.bank[BANK_UP][DRONE_BANK_RATE] = 90;
        drone_init(&engine);
        for (n = 0, ok = 1, near = 1; n < 6000u; n++) {
            const drone_bank_lfo_t *lfo = engine.bank.lfo;
            uint32_t clock, beats;
            bank_calls(&bank, 1);
            clock = engine.bank.clock_phase;
            beats = engine.bank.beats;
            ok &= lfo[0].phase == clock && lfo[1].phase == clock * 2u && lfo[2].phase == clock * 3u && lfo[3].phase == clock * 16u;
            ok &= lfo[8].phase == clock + 0x40000000u && lfo[9].phase == lfo[2].phase;
            near &= apart(lfo[4].phase, (beats % 2u) * 0x80000000u + clock / 2u) <= 2u;
            near &= apart(lfo[5].phase, (uint32_t)((beats % 3u) * 1431655765.333 + clock / 3.0)) <= 4u;
            near &= apart(lfo[6].phase, (beats % 4u) * 0x40000000u + clock / 4u) <= 4u;
            near &= apart(lfo[7].phase, (uint32_t)((beats % 32u) * 134217728.0 + clock / 32.0)) <= 32u;
        }
        check("synced at 1 beat, x2, x3, x16: the phase is the clock's times the ratio, to the bit, with the tempo moving",
              ok && engine.bank.beats > 120u);
        check("synced at 2, 3, 4 and 32 beats: the clock's phase and beats over the ratio, a few units of 2^32 apart at most, past 96 beats", near);
        check("PHASE: a synced LFO's place against the clock, PHASE / 128 of a cycle on", ok);
        check("two synced LFOs at x3, one in loops of 7 beats: never apart", ok);

        /* a new SHAPE while it runs: the height goes to the new shape's softly, in 20 ms; a shape's own edge is at once */
        bank = banked();
        bank.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_SINE;
        bank.bank[0][DRONE_BANK_RATE] = 20;     /* slow: it stays near the start of its cycle, where the sine is all down */
        bank.bank[1][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
        bank.bank[1][DRONE_BANK_RATE] = 120;    /* a fast gate: its edges */
        drone_init(&engine);
        bank_calls(&bank, 3);
        {
            int32_t before = engine.bank.lfo[0].height, most = 0, edge = 0, was, target;
            bank.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;   /* the gate is all up there: a full swing */
            for (n = 0, ok = 1; n < 6u; n++) {
                was = engine.bank.lfo[0].height;
                bank_calls(&bank, 1);
                most = abs(engine.bank.lfo[0].height - was) > most ? abs(engine.bank.lfo[0].height - was) : most;
            }
            target = engine.bank.lfo[0].height;
            check("a new shape: no call moves the height more than 20 ms' part of a full swing (0.29 of it), and it is there in 6 calls",
                  before < -30000 && target == 32767 && most <= 65534 * 256 / 882 && most > 8000);
            for (n = 0; n < 200u; n++) {
                was = engine.bank.lfo[1].height;
                bank_calls(&bank, 1);
                edge = abs(engine.bank.lfo[1].height - was) > edge ? abs(engine.bank.lfo[1].height - was) : edge;
            }
            check("a gate's own edges are still at once: a full swing in one call", edge > 60000);
        }

        /* V0.40's ratios: so many cycles in so many beats, the two more than one; more beats a cycle, more cycles a beat */
        bank = banked();
        {
            static const uint8_t cycles_in[8][2] = { { 2, 3 }, { 5, 7 }, { 3, 4 }, { 4, 3 }, { 7, 5 }, { 3, 2 }, { 1, 24 }, { 7, 1 } };
            uint32_t round[8] = { 0 }, was[8] = { 0 };
            for (l = 0; l < 8u; l++) {
                bank.bank[l][DRONE_BANK_SYNC] = 1;
                bank.bank[l][DRONE_BANK_RATIO] = ratio_of(cycles_in[l][0], cycles_in[l][1]);
            }
            bank.tempo = 290;
            cable(bank.tempo_mod, KNOB_FROM_LFO + BANK_UP, 37);
            bank.bank[BANK_UP][DRONE_BANK_RATE] = 90;
            drone_init(&engine);
            for (n = 0, ok = 1, near = 1; n < 12000u; n++) {
                const drone_bank_lfo_t *lfo = engine.bank.lfo;
                bank_calls(&bank, 1);
                for (l = 0; l < 8u; l++) {      /* where the clock puts it: all its beats times the ratio, in cycles */
                    double at = (engine.bank.beats + engine.bank.clock_phase / 4294967296.0) * cycles_in[l][0] / cycles_in[l][1];
                    double part = at - floor(at);
                    round[l] += lfo[l].phase < was[l];
                    was[l] = lfo[l].phase;
                    near &= apart(lfo[l].phase, (uint32_t)(part * 4294967296.0)) <= 4096u;
                    /* its step is the cycle it is in; at a cycle's very edge the two may be a cycle apart for a call */
                    ok &= lfo[l].step == (uint32_t)at || part < 0.000001 || part > 0.999999;
                    ok &= lfo[l].step == round[l];
                }
            }
            check("synced at 2 in 3, 5 in 7, 3 in 4, 4 in 3, 7 in 5, 3 in 2, 24 beats, x7: the clock's place times the ratio, a millionth of a cycle near, past 200 beats",
                  near && engine.bank.beats > 200u);
            check("and each one's step counts its cycles", ok);
        }
        ok = drone_bank_spec[DRONE_BANK_RATIO].start == ratio_of(1, 1) && drone_bank_spec[DRONE_BANK_RATIO].top == DRONE_BANK_RATIOS - 1u;
        for (l = 1; l < DRONE_BANK_RATIOS; l++)
            ok &= drone_bank_times[l - 1u] * drone_bank_beats[l] < drone_bank_times[l] * drone_bank_beats[l - 1u];
        check("the ratios go from slow to fast, each one a different speed; 1 beat a cycle at the start", ok);
        {
            static const uint8_t asked[][2] = { { 2, 3 }, { 5, 7 }, { 3, 1 }, { 5, 1 }, { 7, 1 }, { 1, 2 }, { 1, 3 }, { 1, 4 }, { 1, 5 }, { 1, 7 }, { 1, 12 }, { 1, 24 } };
            for (l = 0; l < sizeof asked / sizeof asked[0]; l++)
                ratio_of(asked[l][0], asked[l][1]);
        }

        /* PHASE on a free LFO: turning it moves the LFO by as much, at once; the panel only changes the value */
        bank = banked();
        bank.bank[0][DRONE_BANK_RATE] = 0;
        drone_init(&engine);
        bank_calls(&bank, 3);
        {
            const drone_bank_lfo_t *lfo = &engine.bank.lfo[0];
            uint32_t was_phase = lfo->phase, free_step, jumps;
            bank_calls(&bank, 1);
            free_step = lfo->phase - was_phase;
            was_phase = lfo->phase;
            bank.bank[0][DRONE_BANK_PHASE] = 32;
            bank_calls(&bank, 1);
            jumps = lfo->phase - was_phase == free_step + 0x40000000u;
            was_phase = lfo->phase;
            bank_calls(&bank, 1);
            jumps &= lfo->phase - was_phase == free_step;
            was_phase = lfo->phase;
            bank.bank[0][DRONE_BANK_PHASE] = 0;
            bank_calls(&bank, 1);
            jumps &= lfo->phase - was_phase == free_step - 0x40000000u;
            check("PHASE on a free LFO: a quarter cycle on when it turns 32 up, back when it turns down", jumps);
            bank.bank[0][DRONE_BANK_PHASE] = 50;
            bank.bank[0][DRONE_BANK_SYNC] = 1;
            bank_calls(&bank, 2);
            was_phase = lfo->phase;
            bank.bank[0][DRONE_BANK_SYNC] = 0;
            bank_calls(&bank, 1);
            check("synced, then free again with PHASE as it was: it goes on from where the clock had it", lfo->phase - was_phase == free_step);
        }

        /* no step has played yet: the OFFSET alone; then a step that does not play holds the height before it */
        bank = banked();
        bank.bank[0][DRONE_BANK_PROB] = 0;
        bank.bank[0][DRONE_BANK_OFFSET] = 150;
        bank.bank[0][DRONE_BANK_RATE] = 100;
        bank.bank[1][DRONE_BANK_PROB] = 0;
        bank.bank[1][DRONE_BANK_OFFSET] = 60;
        bank.bank[1][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
        bank.bank[1][DRONE_BANK_WIDTH] = 100;
        bank.bank[1][DRONE_BANK_RANGE] = 1;
        bank.bank[2][DRONE_BANK_SHAPE] = DRONE_BANK_RANDOM;
        bank.bank[2][DRONE_BANK_WIDTH] = 100;
        bank.bank[2][DRONE_BANK_STEPS] = 2;     /* x.: every other step plays */
        bank.bank[2][DRONE_BANK_TRIGS] = 1;
        bank.bank[2][DRONE_BANK_RATE] = 127;
        bank.bank[3][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
        bank.bank[3][DRONE_BANK_WIDTH] = 100;
        bank.bank[3][DRONE_BANK_STEPS] = 2;
        bank.bank[3][DRONE_BANK_TRIGS] = 1;
        bank.bank[3][DRONE_BANK_RATE] = 127;
        drone_init(&engine);
        for (n = 0, ok = 1, up = 0, most = -32768, least = 32767; n < 3000u; n++) {
            const drone_bank_lfo_t *lfo = engine.bank.lfo;
            int32_t want;
            bank_calls(&bank, 1);
            ok &= lfo[0].out == 16383 && lfo[1].out == -13106;
            want = 2 * drone_bank_shape(DRONE_BANK_RANDOM, 0, 100, drone_bank_random(2, lfo[2].step & ~1u, DRONE_BANK_USE_HEIGHT), 0) - 32767;
            ok &= lfo[2].height == want;            /* on an odd step: the even one's before it */
            ok &= lfo[3].step & 1u ? lfo[3].height == 32767 : 1;       /* a gate, all up: a skipped step stays up */
            up += lfo[2].step & 1u;
            most = lfo[2].height > most ? lfo[2].height : most;
            least = lfo[2].height < least ? lfo[2].height : least;
        }
        check("no step has played: the OFFSET alone (+50 %; -40 % up only)", engine.bank.lfo[0].out == 16383);
        check("every other step, RANDOM and a GATE: a skipped step holds the height of the one before", ok && up > 500 && most - least > 40000);

        /* a loop: the same steps and the same random heights each time round */
        bank = banked();
        bank.bank[3][DRONE_BANK_SHAPE] = DRONE_BANK_RANDOM;
        bank.bank[3][DRONE_BANK_WIDTH] = 100;
        bank.bank[3][DRONE_BANK_PROB] = 60;
        bank.bank[3][DRONE_BANK_LOOP] = 5;
        bank.bank[3][DRONE_BANK_RATE] = 127;
        drone_init(&engine);
        {
            int32_t seen[4][5];
            uint32_t loops_seen = 0, highest = 0, wrong_loop = 0;
            for (n = 0; n < 4u * 5u; n++)
                seen[n / 5u][n % 5u] = 99999;
            for (n = 0; n < 1000u; n++) {
                const drone_bank_lfo_t *lfo = &engine.bank.lfo[3];
                bank_calls(&bank, 1);
                highest = lfo->step > highest ? lfo->step : highest;
                wrong_loop |= lfo->loop != lfo->turns / 5u;
                if (lfo->loop >= 1u && lfo->loop <= 4u) {
                    int32_t *mine = &seen[lfo->loop - 1u][lfo->step];
                    if (*mine == 99999)
                        *mine = lfo->height;
                    loops_seen = lfo->loop;
                }
            }
            for (n = 0, ok = 1, k = 0; n < 5u; n++) {
                ok &= seen[0][n] == seen[1][n] && seen[1][n] == seen[2][n] && seen[2][n] == seen[3][n];
                k += seen[0][n] != seen[0][(n + 1u) % 5u];
            }
            check("LOOP 5 on a free LFO: steps 0 .. 4, the loop counts the cycles", highest == 4u && !wrong_loop && loops_seen == 4u);
            check("each loop plays the same random heights and the same steps", ok && k >= 2u);
        }

        /* NAP, WAKE, LSHIFT: a synced LFO, up in the first half of each step it plays (it ends down, and a step that
         * does not play holds that), in loops of 2 beats, 1 awake and 1 asleep */
        for (k = 0; k < 2u; k++) {
            bank = banked();
            bank.tempo = 300;
            bank.bank[4][DRONE_BANK_SYNC] = 1;
            bank.bank[4][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
            bank.bank[4][DRONE_BANK_WIDTH] = 50;
            bank.bank[4][DRONE_BANK_LOOP] = 2;
            bank.bank[4][DRONE_BANK_NAP] = 1;
            bank.bank[4][DRONE_BANK_WAKE] = 0;  /* taken as 1 */
            bank.bank[4][DRONE_BANK_LSHIFT] = (uint8_t)k;
            drone_init(&engine);
            for (n = 0, ok = 1, up = 0; n < 2000u; n++) {
                uint32_t awake;
                bank_calls(&bank, 1);
                awake = (engine.bank.beats / 2u + k) % 2u == 0;
                /* asleep: down, as its last step ended; in the first loop no step has played yet: any height */
                ok &= (awake ? engine.bank.lfo[4].phase >> 28 == 7u || engine.bank.lfo[4].phase >> 28 == 8u
                               || engine.bank.lfo[4].height == (engine.bank.lfo[4].phase >> 31 ? -32767 : 32767)
                             : engine.bank.lfo[4].height == (n < 5u || engine.bank.beats < 2u ? engine.bank.lfo[4].height : -32767)) && engine.bank.lfo[4].loop == engine.bank.beats / 2u;
                up += awake;
            }
            check(k ? "LSHIFT 1: the other loops" : "NAP 1, WAKE 0 (as 1): it plays a loop, then rests a loop", ok && up > 900 && up < 1100);
        }

        /* a synced loop that is not a whole number of cycles: 5 beats of 2-beat cycles */
        bank = banked();
        bank.tempo = 300;
        bank.bank[5][DRONE_BANK_SYNC] = 1;
        bank.bank[5][DRONE_BANK_RATIO] = ratio_of(1, 2);
        bank.bank[5][DRONE_BANK_LOOP] = 5;
        bank.bank[6][DRONE_BANK_SYNC] = 1;
        bank.bank[6][DRONE_BANK_RATIO] = ratio_of(1, 2);
        bank.bank[6][DRONE_BANK_LOOP] = 5;
        bank.bank[6][DRONE_BANK_PHASE] = 64;    /* half a cycle on */
        drone_init(&engine);
        for (n = 0, ok = 1, near = 1, up = 0; n < 3000u; n++) {
            const drone_bank_lfo_t *lfo = engine.bank.lfo;
            uint32_t beat, clock;
            bank_calls(&bank, 1);
            beat = engine.bank.beats % 5u;
            clock = engine.bank.clock_phase;
            ok &= lfo[5].step == beat / 2u && lfo[5].loop == engine.bank.beats / 5u && lfo[5].loop_at == (beat << 16) + (clock >> 16);
            near &= apart(lfo[5].phase, (beat % 2u) * 0x7FFFFFFFu + clock / 2u) <= 2u;
            up += beat == 4u && lfo[5].phase >= 0x80000000u;
            /* half a cycle on: the half step is the loop's first, then steps 1 and 2 whole */
            near &= lfo[6].step == (beat + 1u) / 2u && lfo[6].loop == engine.bank.beats / 5u;
        }
        check("LOOP 5 beats of 2-beat cycles: steps 0, 1 and half of 2, then step 0 of the next loop", ok && up == 0 && engine.bank.beats > 60u);
        check("its phase is the clock's, the loop started again at its beat 0; PHASE half a cycle on: the half step is the loop's first", near);

        /* SLEW: how fast the height can move; at 127 a full swing takes a whole cycle */
        bank = banked();
        bank.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
        bank.bank[0][DRONE_BANK_RATE] = 100;
        for (k = 0; k < 3u; k++) {
            static const uint8_t slew[3] = { 0, 32, 127 };
            bank.bank[0][DRONE_BANK_SLEW] = slew[k];
            drone_init(&engine);
            bank_calls(&bank, 400);
            for (n = 0, most = -32767, least = 32767, change = 0, ok = 1; n < 1000u; n++) {
                uint32_t was_phase = engine.bank.lfo[0].phase;
                was_height = engine.bank.lfo[0].height;
                bank_calls(&bank, 1);
                step = engine.bank.lfo[0].phase - was_phase;
                most = engine.bank.lfo[0].height > most ? engine.bank.lfo[0].height : most;
                least = engine.bank.lfo[0].height < least ? engine.bank.lfo[0].height : least;
                change = abs(engine.bank.lfo[0].height - was_height) > change ? abs(engine.bank.lfo[0].height - was_height) : change;
                ok &= abs(engine.bank.lfo[0].height) <= 32767;
            }
            if (k == 0)
                check("SLEW 0: the height is the shape's at once", most == 32767 && least == -32767 && change == 65534);
            else if (k == 1)
                fast_change = change, check("SLEW 32: it gets to the top and the bottom, a little at a time", most == 32767 && least == -32767 && change < 20000);
            else
                slow_change = change, check("SLEW 127: a full swing takes a whole cycle: never from the bottom to the top in a gate's half",
                                            ok && fabs(change * 4294967296.0 / step - 65536.0) < 700 && most - least < 65534);
        }
        check("SLEW 32 moves four times as fast as 127", fast_change > slow_change * 39 / 10 && fast_change < slow_change * 41 / 10);

        /* LEVEL and RANGE in the engine */
        bank = banked();
        bank.bank[0][DRONE_BANK_RATE] = 100;
        bank.bank[0][DRONE_BANK_LEVEL] = 50;
        bank.bank[1][DRONE_BANK_RATE] = 100;
        bank.bank[1][DRONE_BANK_RANGE] = 1;
        bank.bank[2][DRONE_BANK_RATE] = 100;
        bank.bank[2][DRONE_BANK_LEVEL] = 0;
        drone_init(&engine);
        for (n = 0, ok = 1, least = 32767, most = 32767; n < 500u; n++) {
            const drone_bank_lfo_t *lfo = engine.bank.lfo;
            bank_calls(&bank, 1);
            ok &= lfo[0].out == lfo[0].height * 50 / 100 && lfo[2].out == 0 && lfo[1].out == lfo[1].height;
            least = lfo[1].out < least ? lfo[1].out : least;
            most = lfo[0].height < most ? lfo[0].height : most;
        }
        check("LEVEL scales the output, 0 is none; SINE up only: 0 .. 32767, both ways down to -32767",
              ok && least >= 0 && least < 400 && most < -32000);

        /* what the main loop reads: asked, filled by the render, then left alone */
        bank = banked();
        bank.bank[3][DRONE_BANK_SHAPE] = DRONE_BANK_RANDOM;
        bank.bank[3][DRONE_BANK_LOOP] = 3;
        bank.bank[3][DRONE_BANK_RATE] = 127;
        bank.bank[4][DRONE_BANK_SYNC] = 1;
        bank.bank[4][DRONE_BANK_LOOP] = 4;
        bank.bank[5][DRONE_BANK_TRIGS] = 0;
        drone_init(&engine);
        bank_calls(&bank, 50);
        check("the bank's picture is not filled before it is asked", !engine.bank.view.wanted && engine.bank.view.phase[0] == 0);
        drone_bank_ask(&engine.bank.view);
        bank_calls(&bank, 1);
        ok = !engine.bank.view.wanted && engine.bank.view.clock_phase == engine.bank.clock_phase;
        for (l = 0; l < DRONE_BANK_LFOS; l++) {
            const drone_bank_lfo_t *lfo = &engine.bank.lfo[l];
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                ok &= engine.bank.view.value[l][k] == (l == 5u && k == DRONE_BANK_TRIGS ? 1u : bank.bank[l][k]);
            ok &= engine.bank.view.out[l] == lfo->out && engine.bank.view.height[l] == lfo->height && engine.bank.view.held[l] == lfo->held
                  && engine.bank.view.phase[l] == lfo->phase && engine.bank.view.step[l] == lfo->step && engine.bank.view.loop[l] == lfo->loop
                  && engine.bank.view.loop_at[l] == lfo->loop_at;
        }
        ok &= engine.bank.view.loop[3] > 0 && engine.bank.view.held[3] != 0 && engine.bank.view.loop_at[4] > 0;
        bank_calls(&bank, 3);
        check("asked: the next render fills it with every LFO's values, where it is, and the clock, then leaves it as it is",
              ok && engine.bank.view.phase[0] != engine.bank.lfo[0].phase);
        check("TRIGS 0: the engine takes it as 1", engine.bank.view.value[5][DRONE_BANK_TRIGS] == 1);

        /* the bank's cables onto its own LFOs, from the outputs of the call before */
        bank = banked();
        bank_steady(&bank);
        bank.bank[0][DRONE_BANK_RATE] = 40;
        cable(bank.bank_mod[0][DRONE_BANK_TO_RATE], KNOB_FROM_LFO + BANK_UP, 100);     /* 24 steps up: as RATE 64 */
        bank.bank[1][DRONE_BANK_RATE] = 64;
        bank.bank[2][DRONE_BANK_RATE] = 40;
        cable(bank.bank_mod[2][DRONE_BANK_TO_RATE], KNOB_FROM_LFO + BANK_UP, -100);    /* upside down: as RATE 16 */
        bank.bank[3][DRONE_BANK_RATE] = 16;
        bank.bank[4][DRONE_BANK_SYNC] = 1;
        cable(bank.bank_mod[4][DRONE_BANK_TO_RATE], KNOB_FROM_LFO + BANK_UP, 100);     /* no effect on a synced LFO */
        drone_init(&engine);
        bank_calls(&bank, 2);
        {
            const drone_bank_lfo_t *lfo = engine.bank.lfo;
            uint32_t phase[5];
            for (l = 0; l < 5u; l++)
                phase[l] = lfo[l].phase;
            bank_calls(&bank, 1);
            check("an amount of 100 onto a RATE: 24 steps faster; -100: 24 slower",
                  fabs((double)(lfo[0].phase - phase[0]) / (lfo[1].phase - phase[1]) - 1.0) < 0.001
                  && fabs((double)(lfo[2].phase - phase[2]) / (lfo[3].phase - phase[3]) - 1.0) < 0.001);
            check("no effect on a synced LFO's rate", lfo[4].phase == engine.bank.clock_phase);
        }
        for (k = DRONE_BANK_TO_WIDTH; k < DRONE_BANK_NCABLED; k++) {    /* each of the others, onto LFO 0 */
            static const char *const name[DRONE_BANK_NCABLED] = {
                "RATE", "WIDTH", "LEVEL", "OFFSET", "PROB", "STEPS", "TRIGS", "SHIFT", "LOOP", "NAP", "WAKE", "LSHIFT",
            };
            uint32_t param = drone_bank_cabled_param[k], top = drone_bank_spec[param].top, low = param == DRONE_BANK_TRIGS || param == DRONE_BANK_WAKE;
            uint32_t reach = drone_bank_cable_reach[k], from = param == DRONE_BANK_OFFSET ? 60u : low, moved[4];
            static const int8_t amount[4] = { 100, 50, -100, 0 };
            for (n = 0; n < 4u; n++) {
                bank = banked();
                bank_steady(&bank);
                bank.bank[0][param] = (uint8_t)from;
                cable(bank.bank_mod[0][k], KNOB_FROM_LFO + BANK_UP, amount[n]);
                cable(bank.bank_mod[0][k], KNOB_FROM_LFO + BANK_DOWN, (int8_t)(n == 3u ? -50 : 0));    /* from an LFO all down, upside down: up */
                drone_init(&engine);
                bank_calls(&bank, 2);
                drone_bank_ask(&engine.bank.view);
                bank_calls(&bank, 1);
                moved[n] = engine.bank.view.value[0][param];
            }
            ok = moved[0] == (from + reach < top ? from + reach : top) && moved[1] == from + reach / 2u
                 && moved[2] == (param == DRONE_BANK_OFFSET ? 0u : low) && moved[3] == moved[1];
            if (!ok) {
                printf("FAIL: a cable onto %s: %u %u %u %u from %u\n", name[k], moved[0], moved[1], moved[2], moved[3], from);
                failed = 1;
            }
        }
        bank = banked();                        /* a cable onto STEPS: the pattern plays */
        bank_steady(&bank);
        bank.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
        bank.bank[0][DRONE_BANK_WIDTH] = 50;    /* up in the first half of a step that plays; it ends down, and the others hold that */
        bank.bank[0][DRONE_BANK_RATE] = 127;
        bank.bank[0][DRONE_BANK_TRIGS] = 1;
        cable(bank.bank_mod[0][DRONE_BANK_TO_STEPS], KNOB_FROM_LFO + BANK_UP, 25);     /* 4 steps, 1 trig: x... */
        drone_init(&engine);
        for (n = 0, ok = 1, up = 0; n < 1000u; n++) {
            bank_calls(&bank, 1);
            ok &= engine.bank.lfo[0].step % 4u == 0 || engine.bank.lfo[0].height == -32767;
            up += engine.bank.lfo[0].height == 32767;
        }
        check("onto STEPS: the pattern it makes is the one that plays", ok && up > 75 && up < 175);

        /* and onto the tempo: an amount of 100 at full output is twice the tempo, or half */
        bank = banked();
        bank_steady(&bank);
        cable(bank.tempo_mod, KNOB_FROM_LFO + BANK_UP, 100);
        drone_init(&engine);
        bank_calls(&bank, 2);
        check("onto the tempo: 100 is twice", fabs(beats_in(&bank, (uint32_t)(10.0 * CALLS_A_SECOND)) - 20.0) < 0.2);
        cable(bank.tempo_mod, KNOB_FROM_LFO + BANK_UP, -100);
        drone_init(&engine);
        bank_calls(&bank, 2);
        check("-100 is half", fabs(beats_in(&bank, (uint32_t)(10.0 * CALLS_A_SECOND)) - 5.0) < 0.05);
        cable(bank.tempo_mod, KNOB_FROM_LFO + BANK_UP, 50);
        cable(bank.tempo_mod, KNOB_FROM_LFO + BANK_DOWN, -50);
        drone_init(&engine);
        bank_calls(&bank, 2);
        check("two cables add up", fabs(beats_in(&bank, (uint32_t)(10.0 * CALLS_A_SECOND)) - 20.0) < 0.2);

        /* values out of their range: no harm, every output in its range */
        for (n = 0, ok = 1; n < 400u; n++) {
            uint32_t r = n * 2654435761u;
            bank = banked();
            for (l = 0; l < DRONE_BANK_LFOS; l++)
                for (k = 0; k < DRONE_BANK_NPARAM; k++)
                    bank.bank[l][k] = (uint8_t)((r ^ (r >> 9)) >> ((l + k) % 24u));
            for (l = 0; l < DRONE_BANK_LFOS * DRONE_BANK_NCABLED; l++)
                bank.bank_mod[l / DRONE_BANK_NCABLED][l % DRONE_BANK_NCABLED][l % KNOB_MODS] = (knob_mod_t){ (uint8_t)((r >> 3) % (KNOB_FROM_END + 4u)), (int8_t)(r >> (l % 24u)) };
            bank.tempo_mod[r % KNOB_MODS] = (knob_mod_t){ (uint8_t)(r >> 5), (int8_t)(r >> 16) };     /* any source, past the 24 too, and any amount */
            bank.tempo = (uint16_t)(r >> 8);
            if (n % 40u == 0)
                drone_init(&engine);
            drone_bank_ask(&engine.bank.view);
            bank_calls(&bank, 3);
            for (l = 0; l < DRONE_BANK_LFOS; l++) {
                ok &= abs(engine.bank.lfo[l].out) <= 32767 && abs(engine.bank.lfo[l].height) <= 32767
                      && abs(engine.bank.lfo[l].held) <= 32767;
                for (k = 0; k < DRONE_BANK_NPARAM; k++)
                    ok &= engine.bank.view.value[l][k] <= drone_bank_spec[k].top;
            }
        }
        check("bank values, amounts and a tempo out of their range: every output in its range, every value taken in its range", ok);
        printf("drone_test: the controls are %u bytes, the bank %u\n", (unsigned)sizeof(drone_controls_t), (unsigned)sizeof(drone_bank_t));
        /* the interrupt copies them into a static of its own (main.c: not on its stack), so the bound is what that copy costs each call, not
         * the stack's room: 4.7 KB with the kick's group, 6.0 KB with five voices (OP4 and OP5 add 656 bytes each), 6.2 KB with the kick's sequencer (158 bytes),
         * 8.8 KB with the twelve envelopes (their values and the LFOs' amounts onto their sixteen knobs, 2532 bytes) and each voice's VCA (25 bytes) */
        check("the controls, copied each call into a place of the interrupt's own (not on its stack), stay below 9000 bytes",
              sizeof(drone_controls_t) < 9000u);
        {   /* the cables onto the MORE layer's values: PHASE, SLEW, PAD and RAND, each kept in its knob's range */
            uint8_t knob[DRONE_BANK_NPARAM], value[DRONE_BANK_NPARAM];
            knob_mod_t mod[DRONE_BANK_NCABLED][KNOB_MODS];
            int32_t was[KNOB_FROM_END] = { 0 };
            memset(mod, 0, sizeof mod);
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                knob[k] = drone_bank_spec[k].start;
            knob[DRONE_BANK_PHASE] = 20;
            knob[DRONE_BANK_SLEW] = 10;
            knob[DRONE_BANK_PAD] = 2;
            knob[DRONE_BANK_RAND] = 1;
            was[KNOB_FROM_LFO + 3] = 32767;
            drone_bank_values(value, knob, (const knob_mod_t (*)[KNOB_MODS])mod, was);
            check("no cable onto them: as their knobs", value[DRONE_BANK_PHASE] == 20 && value[DRONE_BANK_SLEW] == 10 && value[DRONE_BANK_PAD] == 2
                  && value[DRONE_BANK_RAND] == 1);
            cable(mod[DRONE_BANK_TO_PHASE], KNOB_FROM_LFO + 3, 50);
            cable(mod[DRONE_BANK_TO_SLEW], KNOB_FROM_LFO + 3, 100);
            cable(mod[DRONE_BANK_TO_PAD], KNOB_FROM_LFO + 3, 50);
            cable(mod[DRONE_BANK_TO_RAND], KNOB_FROM_LFO + 3, -100);
            drone_bank_values(value, knob, (const knob_mod_t (*)[KNOB_MODS])mod, was);
            check("an LFO at its top onto each: the PHASE half its range on, the SLEW to its top and no further, the PAD 4 cells more, the RAND down to none",
                  abs(value[DRONE_BANK_PHASE] - 83) <= 1 && value[DRONE_BANK_SLEW] == 127 && value[DRONE_BANK_PAD] == 6 && value[DRONE_BANK_RAND] == 0
                  && DRONE_BANK_NCABLED == 19);       /* and the three of the TRIGGER (2026-12-18) after them */
        }
        bank = plain();                         /* a voice's cables and routes from the bank, out of their range */
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                bank.bank[l][k] = drone_bank_spec[k].start;
        bank_steady(&bank);
        bank.voice[0].on = 1;
        bank.voice[0].fb[DRONE_FB_FROM] = bank.voice[0].fb[DRONE_FB_TO] = 255;
        for (n = 0, range_ok = 1; n < 8u; n++) {
            static const uint8_t place[4] = { 7, 255, DRONE_SLOTS, FILTER };
            static const int16_t reach[4] = { 32767, -32768, -32767, 300 };
            for (k = 0; k < DRONE_NBANKED * KNOB_MODS; k++)     /* three cables on each, from three LFOs, at an amount out of its range */
                bank.voice[0].banked_mod[k / KNOB_MODS][k % KNOB_MODS] = (knob_mod_t){ (uint8_t)(KNOB_FROM_LFO + k % KNOB_MODS), (int8_t)(n & 1u ? -128 : 127) };
            for (k = 0; k < DRONE_BANK_ROUTES; k++)
                bank.voice[0].bank_route[k] = (drone_bank_route_t){ .block = place[(n + k) % 4u], .param = (uint8_t)(k ? 255 : 1),
                                                                    .reach = reach[(n + k) % 4u] };
            drone_init(&engine);
            render(&bank, 8u * DRONE_BLOCK_FRAMES);
        }
        check("a voice's bank amounts at -128 and 127, routes to no block and no value, reaches at the int16 ends: in range", range_ok);

        /* what the bank moves in a voice */
        bank = plain();                         /* a saw at F3, 174.6 Hz */
        bank.voice[0].on = 1;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                bank.bank[l][k] = drone_bank_spec[k].start;
        bank.tempo = DRONE_TEMPO_START;
        bank_steady(&bank);
        cable(bank.voice[0].banked_mod[DRONE_BANKED_PITCH], KNOB_FROM_LFO + BANK_UP, 100);
        drone_init(&engine);
        render(&bank, SECOND / 2);
        check("onto FREQ: an amount of 100 is an octave up", cycles(SECOND / 2) > 172 && cycles(SECOND / 2) < 178);
        cable(bank.voice[0].banked_mod[DRONE_BANKED_PITCH], KNOB_FROM_LFO + BANK_UP, -100);
        drone_init(&engine);
        render(&bank, SECOND / 2);
        check("-100: an octave down", cycles(SECOND / 2) > 42 && cycles(SECOND / 2) < 46);
        cable(bank.voice[0].banked_mod[DRONE_BANKED_PITCH], KNOB_FROM_LFO + BANK_UP, 0);
        cable(bank.voice[0].banked_mod[DRONE_BANKED_PITCH], KNOB_FROM_LFO + BANK_DOWN, -50);
        bank.voice[0].block[3] = bank.voice[0].block[AMP];
        bank.voice[0].block[AMP] = bank.voice[0].block[OSC];      /* two oscillators: they move together */
        cable(bank.voice[0].banked_mod[DRONE_BANKED_PITCH], KNOB_FROM_LFO + 4, 50);
        bank.bank[4][DRONE_BANK_LEVEL] = 0;      /* always up */
        bank.bank[4][DRONE_BANK_OFFSET] = 200;
        drone_init(&engine);
        render(&bank, SECOND / 2);
        check("a down LFO upside down and an up one, 50 each: they add up to an octave, every oscillator",
              cycles(SECOND / 2) > 172 && cycles(SECOND / 2) < 178 && part_at(SECOND / 2, 2.0 * f3) > 20.0 * part_at(SECOND / 2, f3));
        cable(bank.voice[0].banked_mod[DRONE_BANKED_PITCH], KNOB_FROM_LFO + 4, 30);
        drone_init(&engine);
        render(&bank, SECOND);
        check("between: smoothly, not by semitones (80: 9.6 semitones up)", fabs(cycles(SECOND) - f3 * pow(2.0, 9.6 / 12.0)) < 2.0);

        bank = plain();                         /* a route: an amount of 100 moves the value `reach` steps */
        bank.voice[0].on = 1;
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                bank.bank[l][k] = drone_bank_spec[k].start;
        bank_steady(&bank);
        CUTOFF(bank, 0) = 40;
        bank.voice[0].bank_route[0] = (drone_bank_route_t){ .block = FILTER, .param = DRONE_VCF_CUTOFF, .reach = 30 };
        cable(bank.voice[0].banked_mod[DRONE_BANKED_ROUTE], KNOB_FROM_LFO + BANK_UP, 100);
        bank.voice[0].bank_route[1] = (drone_bank_route_t){ .block = FILTER, .param = DRONE_VCF_RESONANCE, .reach = 200 };
        cable(bank.voice[0].banked_mod[DRONE_BANKED_ROUTE + 1], KNOB_FROM_LFO + BANK_DOWN, 100);
        bank.voice[0].block[FILTER].amount[DRONE_VCF_CUTOFF][0] = 100;  /* with the block's own cable, from a still LFO */
        bank.voice[0].lfo[0][DRONE_LFO_DEPTH] = 0;
        RESONANCE(bank, 0) = 100;
        drone_init(&engine);
        bank_calls(&bank, 4);
        got = engine.voice[0].block[FILTER].cutoff.now >> 15;
        x = engine.voice[0].block[FILTER].resonance.now >> 15;
        CUTOFF(bank, 0) = 70;
        RESONANCE(bank, 0) = 0;
        memset(bank.voice[0].banked_mod, 0, sizeof bank.voice[0].banked_mod);
        drone_init(&engine);
        bank_calls(&bank, 4);
        check("a route: 100 moves its value `reach` steps, as the knob would; kept in the value's range",
              fabs(got - (engine.voice[0].block[FILTER].cutoff.now >> 15)) <= 1 && abs(x - (engine.voice[0].block[FILTER].resonance.now >> 15)) <= 1);

        {   /* a voice's limits for what the bank adds: the room its knob has left, down and up */
            int32_t up, down;
            CUTOFF(bank, 0) = 40;
            bank.voice[0].bank_low[DRONE_BANKED_ROUTE] = -5;
            bank.voice[0].bank_high[DRONE_BANKED_ROUTE] = 10;
            cable(bank.voice[0].banked_mod[DRONE_BANKED_ROUTE], KNOB_FROM_LFO + BANK_UP, 100);       /* 30 steps up asked */
            drone_init(&engine);
            bank_calls(&bank, 4);
            up = engine.voice[0].block[FILTER].cutoff.now >> 15;
            cable(bank.voice[0].banked_mod[DRONE_BANKED_ROUTE], KNOB_FROM_LFO + BANK_UP, -100);      /* 30 steps down asked */
            drone_init(&engine);
            bank_calls(&bank, 4);
            down = engine.voice[0].block[FILTER].cutoff.now >> 15;
            memset(bank.voice[0].banked_mod, 0, sizeof bank.voice[0].banked_mod);
            bank.voice[0].bank_low[DRONE_BANKED_ROUTE] = bank.voice[0].bank_high[DRONE_BANKED_ROUTE] = 0;
            CUTOFF(bank, 0) = 50;
            drone_init(&engine);
            bank_calls(&bank, 4);
            check("a route with limits, 10 up and 5 down: the bank moves the value up to them, no further",
                  abs(up - (engine.voice[0].block[FILTER].cutoff.now >> 15)) <= 1);
            CUTOFF(bank, 0) = 35;
            drone_init(&engine);
            bank_calls(&bank, 4);
            check("and down", abs(down - (engine.voice[0].block[FILTER].cutoff.now >> 15)) <= 1);
            CUTOFF(bank, 0) = 70;
        }
        bank.voice[0].fb[DRONE_FB_FROM] = FILTER;   /* a route to the feedback's level: the cable opens with it */
        bank.voice[0].fb[DRONE_FB_TO] = FILTER;
        bank.voice[0].bank_route[2] = (drone_bank_route_t){ .block = DRONE_SLOTS, .reach = 64 };
        cable(bank.voice[0].banked_mod[DRONE_BANKED_ROUTE + 2], KNOB_FROM_LFO + BANK_UP, 50);
        drone_init(&engine);
        bank_calls(&bank, 4);
        check("a route to the feedback cable's level: a level of 0 opens", (engine.voice[0].fb_level.now >> 15) >= 32 * 256 - 260
              && (engine.voice[0].fb_level.now >> 15) <= 32 * 256);

        bank = plain();                         /* GAIN: the second voice's level, a saw as the first one's */
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                bank.bank[l][k] = drone_bank_spec[k].start;
        bank_steady(&bank);
        bank.voice[0].on = 1;
        bank.voice[0].param[DRONE_LEVEL] = 0;
        bank.voice[1] = bank.voice[0];
        bank.voice[1].param[DRONE_LEVEL] = 0;
        drone_init(&engine);
        render(&bank, SECOND / 4);
        check("a voice with its level at 0: silent", peak(SECOND / 4) == 0);
        cable(bank.voice[1].banked_mod[DRONE_BANKED_LEVEL], KNOB_FROM_LFO + BANK_UP, 100);
        drone_init(&engine);
        render(&bank, SECOND / 4);
        least = peak(SECOND / 4);
        cable(bank.voice[1].banked_mod[DRONE_BANKED_LEVEL], KNOB_FROM_LFO + BANK_UP, 0);
        bank.voice[1].param[DRONE_LEVEL] = 127;
        drone_init(&engine);
        render(&bank, SECOND / 4);
        check("onto its level: 100 opens it all the way", least > 1000000 && least == peak(SECOND / 4));
        cable(bank.voice[1].banked_mod[DRONE_BANKED_LEVEL], KNOB_FROM_LFO + BANK_UP, -100);
        drone_init(&engine);
        render(&bank, SECOND / 4);
        check("-100 closes it, kept in its range", peak(SECOND / 4) == 0);

        bank = plain();                         /* MOVE: the depth of the voice's own LFOs */
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                bank.bank[l][k] = drone_bank_spec[k].start;
        bank_steady(&bank);
        bank.voice[0].on = 1;
        bank.voice[0].lfo[0][DRONE_LFO_DEPTH] = 0;
        bank.voice[0].lfo[0][DRONE_LFO_SPEED] = 127;
        bank.voice[0].lfo[1][DRONE_LFO_SPEED] = 127;
        cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_DEPTH], KNOB_FROM_LFO + BANK_UP, 100);
        cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_DEPTH], KNOB_FROM_LFO + BANK_DOWN, 100);    /* 127 up, 127 down: nothing */
        drone_init(&engine);
        for (n = 0, most = 0; n < 200u; n++) {
            bank_calls(&bank, 1);
            most = abs(engine.voice[0].lfo_was[0]) > most ? abs(engine.voice[0].lfo_was[0]) : most;
        }
        check("onto MOVE: two cables, up and down, add up to nothing", most == 0);
        cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_DEPTH], KNOB_FROM_LFO + BANK_DOWN, 0);
        drone_init(&engine);
        for (n = 0, most = 0, least = 0; n < 200u; n++) {
            bank_calls(&bank, 1);
            most = abs(engine.voice[0].lfo_was[0]) > most ? abs(engine.voice[0].lfo_was[0]) : most;
            least = abs(engine.voice[0].lfo_was[1]) > least ? abs(engine.voice[0].lfo_was[1]) : least;
        }
        check("100: an LFO at depth 0 goes all the way, one at the top stays there", most > 32000 && least > 32000);
        cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_DEPTH], KNOB_FROM_LFO + BANK_UP, -100);
        drone_init(&engine);
        for (n = 0, most = 0; n < 200u; n++) {
            bank_calls(&bank, 1);
            most = abs(engine.voice[0].lfo_was[1]) > most ? abs(engine.voice[0].lfo_was[1]) : most;
        }
        check("-100: an LFO at the top is still", most == 0);
        {   /* SPEED: the speed of the voice's own LFOs, 48 steps each way: four times the SPEED knob's reach at an end */
            uint32_t alone, fast, slow, half, both;
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_DEPTH], KNOB_FROM_LFO + BANK_UP, 0);
            bank.voice[0].lfo[0][DRONE_LFO_SPEED] = 60;
#define SPEED_STEP(to) do { \
                uint32_t before; \
                drone_init(&engine); \
                bank_calls(&bank, 10); \
                before = engine.voice[0].lfo_phase[0]; \
                bank_calls(&bank, 1); \
                (to) = engine.voice[0].lfo_phase[0] - before; \
            } while (0)
            SPEED_STEP(alone);
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_SPEED], KNOB_FROM_LFO + BANK_UP, 100);
            SPEED_STEP(fast);
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_SPEED], KNOB_FROM_LFO + BANK_UP, 50);
            SPEED_STEP(half);
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_SPEED], KNOB_FROM_LFO + BANK_UP, -100);
            SPEED_STEP(slow);
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_SPEED], KNOB_FROM_LFO + BANK_UP, 100);
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_SPEED], KNOB_FROM_LFO + BANK_DOWN, 100);
            SPEED_STEP(both);
            check("onto SPEED, 100 and the bank's LFO at its top: the voice's own LFO goes 16 times faster; 50: 4 times, as the knob at its end",
                  alone > 0 && fabs((double)fast / alone - 16.0) < 0.5 && fabs((double)half / alone - 4.0) < 0.15);
            check("-100: 16 times slower", fabs((double)alone / slow - 16.0) < 0.5);
            check("two cables, up and down, add up to nothing: the LFO's own speed, to a thousandth", fabs((double)both / alone - 1.0) < 0.001);
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_SPEED], KNOB_FROM_LFO + BANK_DOWN, 0);
            bank.voice[0].bank_low[DRONE_BANKED_LFO_SPEED] = -24;       /* the voice's limits: what its SPEED knob has left */
            bank.voice[0].bank_high[DRONE_BANKED_LFO_SPEED] = 24;
            SPEED_STEP(fast);
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_SPEED], KNOB_FROM_LFO + BANK_UP, -100);
            SPEED_STEP(slow);
            check("with the voice's limits, 24 steps each way: 100 is 4 times faster, -100 is 4 times slower, no further",
                  fabs((double)fast / alone - 4.0) < 0.15 && fabs((double)alone / slow - 4.0) < 0.15);
            cable(bank.voice[0].banked_mod[DRONE_BANKED_LFO_SPEED], KNOB_FROM_LFO + BANK_UP, 0);
            bank.voice[0].bank_low[DRONE_BANKED_LFO_SPEED] = bank.voice[0].bank_high[DRONE_BANKED_LFO_SPEED] = 0;
#undef SPEED_STEP
        }

        /* amounts 0: the bank running at its start values does not change V0.16's sound */
        c = three_on();
        for (l = 0; l < DRONE_BANK_LFOS; l++)
            for (k = 0; k < DRONE_BANK_NPARAM; k++)
                c.bank[l][k] = drone_bank_spec[k].start;
        bank_steady(&c);
        c.tempo = 200;
        cable(c.tempo_mod, KNOB_FROM_LFO + 0, 40);
        cable(c.bank_mod[0][DRONE_BANK_TO_RATE], KNOB_FROM_LFO + BANK_UP, 100);
        c.voice[0].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SAW, 45, 64, 0);
        c.voice[0].block[0].amount[DRONE_VCO_PITCH][0] = 30;
        c.voice[0].block[1] = block_of(DRONE_BLOCK_VCF, DRONE_LADDER, 80, 70, 0);
        c.voice[0].block[1].amount[DRONE_VCF_CUTOFF][1] = -60;
        c.voice[0].block[1].amount[DRONE_VCF_RESONANCE][2] = 45;
        c.voice[0].block[2] = block_of(DRONE_BLOCK_VCA, 0, 100, 0, 0);
        c.voice[0].block[2].amount[DRONE_VCA_LEVEL][2] = 40;
        c.voice[0].out_amount[DRONE_OUT_LEVEL][0] = 50;
        c.voice[0].out_amount[DRONE_OUT_SEND][1] = -30;
        c.voice[0].lfo_amount[0][DRONE_LFO_TO_SPEED][1] = 50;
        c.voice[0].lfo_amount[1][DRONE_LFO_TO_DEPTH][2] = -70;
        c.voice[0].lfo_amount[2][DRONE_LFO_TO_SPEED][0] = 25;
        c.voice[0].lfo[0][DRONE_LFO_SPEED] = 96;
        c.voice[0].lfo[1][DRONE_LFO_SPEED] = 60;
        c.voice[0].lfo[1][DRONE_LFO_WAVE] = DRONE_LFO_TRIANGLE;
        c.voice[0].lfo[2][DRONE_LFO_SPEED] = 80;
        c.voice[0].lfo[2][DRONE_LFO_WAVE] = DRONE_LFO_SAW;
        c.voice[0].lfo[2][DRONE_LFO_DEPTH] = 90;
        c.voice[0].bank_route[0] = (drone_bank_route_t){ .block = 1, .param = DRONE_VCF_CUTOFF, .reach = 50 };
        c.voice[0].bank_route[1] = (drone_bank_route_t){ .block = DRONE_SLOTS, .reach = 50 };
        c.voice[1].block[0] = block_of(DRONE_BLOCK_VCO, DRONE_SQUARE, 52, 64, 0);
        c.voice[1].block[0].amount[DRONE_VCO_PITCH][1] = -100;
        c.voice[1].lfo[1][DRONE_LFO_WAVE] = DRONE_LFO_SQUARE;
        c.voice[1].lfo[1][DRONE_LFO_SPEED] = 108;
        c.voice[1].param[DRONE_LEVEL] = 20;
        c.voice[2].on = 0;
        drone_init(&engine);
        hash = heard(&c, 250, DRONE_BLOCK_FRAMES, 2166136261u);
        check_pinned("the LFOs' cables, with the bank running, its routes there and its amounts 0", hash, 0xFD64190Fu);
    }

    /* ---- the band at the end of each voice: a low cut, a high cut, both moved by POSITION, four poles each (V0.40) ---- */
    {
        static const double saw_f = 174.6;      /* plain(): a saw at F3, its harmonics up to the top */
        drone_controls_t band = plain();
        double low_part, high_part, mid_part, peak_flat, octave_part;
        int32_t kept_peak;
        band.voice[0].on = 1;
        drone_init(&engine);
        render(&band, SECOND);
        peak_flat = part_at(SECOND, 3 * saw_f);
        low_part = part_at(SECOND, saw_f);
        high_part = part_at(SECOND, 17 * saw_f);        /* 2968 Hz */
        mid_part = part_at(SECOND, 4 * saw_f);          /* 698 Hz */
        octave_part = part_at(SECOND, 12 * saw_f);      /* 2095 Hz */
        memcpy(kept, mono, sizeof kept);

        band.voice[0].band_low = 80;            /* 20 Hz * 1000^(80/127): 1.54 kHz */
        drone_init(&engine);
        render(&band, SECOND);
        check("HP cuts below it: the saw's first harmonic far down, the one at 3 kHz as it was",
              part_at(SECOND, saw_f) < low_part / 10 && part_at(SECOND, 17 * saw_f) > high_part * 0.7);

        band.voice[0].band_low = 0;
        band.voice[0].band_high_less = 127 - 60;        /* LP at 60: 522 Hz */
        drone_init(&engine);
        render(&band, SECOND);
        check("LP cuts above it: the harmonic at 3 kHz far down, the first one as it was",
              part_at(SECOND, 17 * saw_f) < high_part / 30 && part_at(SECOND, saw_f) > low_part * 0.7);
        /* nearer the cut the harmonics read higher: the stages after the band are not quite straight and fill them in a little */
        check("four poles: two octaves above the cut, 48 dB down (two poles: 24)", part_at(SECOND, 12 * saw_f) < octave_part / 150
              && part_at(SECOND, 12 * saw_f) > octave_part / 400);
        band.voice[0].band_low = 60;            /* HP at 60: 522 Hz, 1.6 octaves above the first harmonic */
        band.voice[0].band_high_less = 0;
        drone_init(&engine);
        render(&band, SECOND);
        check("four poles on the low cut too: 1.6 octaves below it, near 38 dB down", part_at(SECOND, saw_f) < low_part / 50
              && part_at(SECOND, 12 * saw_f) > octave_part * 0.85);

        band.voice[0].band_low = 50;            /* 305 Hz .. 870 Hz: the 4th harmonic in, the 17th out */
        band.voice[0].band_high_less = 127 - 70;
        drone_init(&engine);
        render(&band, SECOND);
        check("HP and LP: a band, 305 Hz to 870 Hz; 24 dB an octave out of it", part_at(SECOND, 4 * saw_f) > mid_part * 0.7
              && part_at(SECOND, saw_f) < low_part / 2.5 && part_at(SECOND, 17 * saw_f) < high_part / 6);
        band.voice[0].band_shift = 30;          /* 30 steps up: 1.57 kHz to 4.5 kHz */
        drone_init(&engine);
        render(&band, SECOND);
        check("POSITION moves the band: up, the 17th harmonic in and the 4th out", part_at(SECOND, 17 * saw_f) > high_part * 0.5
              && part_at(SECOND, 4 * saw_f) < mid_part / 4);
        /* Kevin, 2026-12-10: POSITION only on a band-pass (both cuts on), and it never takes a cut to its end */
        band.voice[0].band_shift = 63;          /* LP at 70 + 63: past the top, the high cut would be gone */
        drone_init(&engine);
        render(&band, SECOND);
        memcpy(side, mono, sizeof kept);
        band.voice[0].band_shift = 126 - 70;    /* LP at 126: the last place where it is a cut */
        drone_init(&engine);
        render(&band, SECOND);
        check("POSITION stops where a cut comes to its end: LP stays a cut", !memcmp(side, mono, sizeof kept));
        band.voice[0].band_shift = -64;         /* HP at 50 - 64: past 0 */
        drone_init(&engine);
        render(&band, SECOND);
        memcpy(side, mono, sizeof kept);
        band.voice[0].band_shift = 1 - 50;      /* HP at 1 */
        drone_init(&engine);
        render(&band, SECOND);
        check("the same down: HP stays a cut", !memcmp(side, mono, sizeof kept));
        band.voice[0].band_low = 0;             /* LP alone: no band-pass */
        band.voice[0].band_shift = 30;
        drone_init(&engine);
        render(&band, SECOND);
        memcpy(side, mono, sizeof kept);
        band.voice[0].band_shift = 0;
        drone_init(&engine);
        render(&band, SECOND);
        check("POSITION does nothing with LP alone", !memcmp(side, mono, sizeof kept));
        band.voice[0].band_low = 50;            /* HP alone */
        band.voice[0].band_high_less = 0;
        band.voice[0].band_shift = -30;
        drone_init(&engine);
        render(&band, SECOND);
        memcpy(side, mono, sizeof kept);
        band.voice[0].band_shift = 0;
        drone_init(&engine);
        render(&band, SECOND);
        check("nor with HP alone", !memcmp(side, mono, sizeof kept));
        band.voice[0].band_low = 0;             /* both off: POSITION turns no cut on */
        band.voice[0].band_shift = 40;
        drone_init(&engine);
        render(&band, SECOND);
        check("nor with both off: the voice as with no band", !memcmp(kept, mono, sizeof kept));
        band.voice[0].band_low = 50;
        band.voice[0].band_high_less = 127 - 70;
        band.voice[0].band_shift = 0;

        drone_init(&engine);
        band.voice[0].band_low = 0;
        band.voice[0].band_high_less = 127 - 62;        /* 576 Hz: the 3rd harmonic near it */
        render(&band, SECOND);
        check("no Q: a cut does not ring, the harmonic near it is no louder than with no band", part_at(SECOND, 3 * saw_f) < peak_flat * 1.05 && range_ok);

        band.voice[0].band_low = 127;           /* HP stops at LP */
        drone_init(&engine);
        render(&band, SECOND);
        memcpy(side, mono, sizeof kept);
        band.voice[0].band_low = 62;
        drone_init(&engine);
        render(&band, SECOND);
        check("HP goes no higher than LP", !memcmp(side, mono, sizeof kept));

        band = plain();                         /* the bank moves the high cut */
        band.voice[0].on = 1;
        bank_steady(&band);
        band.tempo = DRONE_TEMPO_START;
        cable(band.voice[0].banked_mod[DRONE_BANKED_BAND_HIGH], KNOB_FROM_LFO + BANK_UP, -50);      /* half the knob's way down: 64 steps, 610 Hz */
        drone_init(&engine);
        render(&band, SECOND);
        check("onto LP: an LFO cuts the highs", part_at(SECOND, 17 * saw_f) < high_part / 30 && part_at(SECOND, saw_f) > low_part * 0.7);
        cable(band.voice[0].banked_mod[DRONE_BANKED_BAND_HIGH], KNOB_FROM_LFO + BANK_UP, 0);
        drone_init(&engine);
        render(&band, SECOND);
        memcpy(side, mono, sizeof kept);
        cable(band.voice[0].banked_mod[DRONE_BANKED_BAND_SHIFT], KNOB_FROM_LFO + BANK_UP, 50);      /* POSITION up 64 steps, on a band that is open */
        drone_init(&engine);
        render(&band, SECOND);
        kept_peak = peak(SECOND);
        check("onto POSITION of an open band: an LFO turns no cut on (Kevin, 2026-12-10)", !memcmp(side, mono, sizeof kept) && kept_peak > 0);
        band.voice[0].band_low = 50;            /* a band-pass, 305 Hz .. 870 Hz */
        band.voice[0].band_high_less = 127 - 70;
        cable(band.voice[0].banked_mod[DRONE_BANKED_BAND_SHIFT], KNOB_FROM_LFO + BANK_UP, 0);
        drone_init(&engine);
        render(&band, SECOND);
        mid_part = part_at(SECOND, 4 * saw_f);
        cable(band.voice[0].banked_mod[DRONE_BANKED_BAND_SHIFT], KNOB_FROM_LFO + BANK_UP, 50);      /* up as far as LP at 126: 56 steps */
        drone_init(&engine);
        render(&band, SECOND);
        check("onto POSITION of a band-pass: an LFO moves it up, the 4th harmonic out", part_at(SECOND, 4 * saw_f) < mid_part / 4);

        band = plain();                         /* all open: no filter at all, to the bit */
        band.voice[0].on = 1;
        drone_init(&engine);
        render(&band, SECOND);
        check("the band all open: the sound as it was, to the bit", !memcmp(kept, mono, sizeof kept));
    }

    /* ---- the end of the chain never clips (Kevin's D2, 2026-12-08): the voices' and the kick's sum goes on as it is (no bend), the compressor has a look-ahead of
     * DRONE_AHEAD frames and a ceiling at a full sample. Its light: the ceiling holds the output (out_held) ---- */
    {
        static int32_t summed[SECOND + DRONE_BLOCK_FRAMES];
        drone_controls_t loud = plain();        /* one voice all up: its peak is above three quarters of a full sample, where the sum was bent before */
        uint32_t at, same = 1;
        int32_t top = 0, flat = 0, longest = 0, was = 0;
        loud.voice[0].on = 1;
        drone_init(&engine);
        for (at = 0; at < SECOND; at += DRONE_BLOCK_FRAMES) {
            drone_render(&engine, &loud, out, DRONE_BLOCK_FRAMES);
            for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
                summed[at + i] = engine.side[0].mix[2u * i];
                mono[at + i] = out[2u * i];
                top = abs(engine.side[0].mix[2u * i]) > top ? abs(engine.side[0].mix[2u * i]) : top;
            }
        }
        for (i = 0; i < SECOND; i++)
            same &= mono[i] == (i < DRONE_AHEAD ? 0 : summed[i - DRONE_AHEAD] * 256);
        check("a voice all up, no compressor: its sum is loud, and under a full sample", top > 24576 && top <= 32767);
        check("it goes out as it is, DRONE_AHEAD frames later, to the bit: the sum is not bent", same);
        check("and the ceiling has nothing to hold", !engine.out_held);

        loud.voice[1] = loud.voice[2] = loud.voice[0];      /* three of it together: their sum is three full samples */
        drone_init(&engine);
        for (at = 0, top = 0; at < SECOND; at += DRONE_BLOCK_FRAMES) {
            drone_render(&engine, &loud, out, DRONE_BLOCK_FRAMES);
            for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
                int32_t now = out[2u * i];
                top = abs(engine.side[0].mix[2u * i]) > top ? abs(engine.side[0].mix[2u * i]) : top;
                mono[at + i] = now;
                flat = now == was && abs(now) > 30000 * 256 ? flat + 1 : 0;
                longest = flat > longest ? flat : longest;
                was = now;
            }
        }
        printf("three voices all up: the sum's peak %d, the output's %d, its longest flat part %d frames\n", (int)top, (int)(peak(SECOND) / 256), (int)longest);
        check("three voices all up: their sum is far above a full sample", top > 2 * 32767);
        check("the output is never above a full sample, from the first frame, and near it", peak(SECOND) <= 32767 * 256 && peak(SECOND) > 29000 * 256);
        check("it is held by a gain, not cut flat: no two frames in a row the same at the top", longest < 2);
        check("the ceiling's light is on", engine.out_held);
        loud.voice[1].on = loud.voice[2].on = 0;
        loud.voice[0].param[DRONE_LEVEL] = 32;
        render_out(&loud, SECOND);                  /* the two fade out and the ceiling's gain comes back */
        engine.out_held = 0;
        render_out(&loud, SECOND);
        check("put back to 0 and one quiet voice: it stays 0", !engine.out_held && peak(SECOND) > 0);

        loud.comp[DRONE_COMP_GAIN] = 127;       /* 24 dB louder after the compressor: the ceiling holds it at a full sample */
        render_out(&loud, SECOND);
        for (i = 1, longest = flat = 0; i < SECOND; i++) {
            flat = mono[i] == mono[i - 1u] && abs(mono[i]) > 30000 * 256 ? flat + 1 : 0;
            longest = flat > longest ? flat : longest;
        }
        check("the compressor's gain all up on it: the ceiling holds the output at a full sample, not cut flat", engine.out_held && peak(SECOND) <= 32767 * 256
              && peak(SECOND) > 29000 * 256 && longest < 2);

        loud.comp[DRONE_COMP_THRESHOLD] = 95;   /* a limiter at 12 dB down, no gain: the output stays at its threshold from the first frame of a new sound */
        loud.comp[DRONE_COMP_RATIO] = 127;
        loud.comp[DRONE_COMP_GAIN] = 0;
        loud.voice[0].param[DRONE_LEVEL] = 127;
        loud.voice[1].on = loud.voice[2].on = 1;
        drone_init(&engine);
        render_out(&loud, SECOND);
        printf("three voices all up into a limiter at 8192 (12 dB down): the output's peak %d\n", (int)(peak(SECOND) / 256));
        check("the compressor as a limiter holds three loud voices at its threshold, from the first frame, and the ceiling has nothing to hold",
              peak(SECOND) <= 8192 * 256 + 8192 * 256 / 100 && peak(SECOND) > 7000 * 256 && !engine.out_held);

        loud = kicked();                        /* the kick, its three parts all up, into the same limiter: the start of a hit does not go through */
        loud.kick.level = 127;
        loud.kick.knob[DRONE_KICK_CLICK] = loud.kick.knob[DRONE_KICK_BODY] = loud.kick.knob[DRONE_KICK_TEXTURE] = 127;
        loud.comp[DRONE_COMP_THRESHOLD] = 95;
        loud.comp[DRONE_COMP_RATIO] = 127;
        loud.comp[DRONE_COMP_RELEASE] = 64;
        kick_from_rest(&loud);
        render_out(&loud, SECOND);
        printf("a kick all up into a limiter at 8192: the output's peak %d\n", (int)(peak(SECOND) / 256));
        check("a hit of the kick into the limiter: its start is held at the threshold too", peak(SECOND) <= 8192 * 256 + 8192 * 256 / 100 && peak(SECOND) > 7000 * 256);

        drone_init(&engine);                    /* a new start: nothing of the sound before is left in the look-ahead */
        loud.kick.muted = 1;
        drone_render(&engine, &loud, out, DRONE_BLOCK_FRAMES);
        for (i = 0, same = 1; i < 2u * DRONE_BLOCK_FRAMES; i++)
            same &= !out[i];
        check("a new start gives silence first: the look-ahead is empty", same);
    }

    /* ---- the DJ filter (V0.40): after the effects, before the compressor. A low cut and a high cut of four poles ---- */
    {
        drone_controls_t dj = plain();          /* a saw at 174.6 Hz, quiet: a peak of the resonance has room */
        const double saw_f = 174.614;
        double first, fourth, tenth, flat, peaked_at, beside;
        int32_t jump_turn = 0, jump_after = 0, jump_open = 0;
        dj.voice[0].on = 1;
        dj.voice[0].param[DRONE_LEVEL] = 16;
        drone_init(&engine);
        range_ok = stereo_same = 1;
        render(&dj, SECOND);
        first = part_at(SECOND, saw_f);
        fourth = part_at(SECOND, 4 * saw_f);
        tenth = part_at(SECOND, 10 * saw_f);
        memcpy(kept, mono, sizeof kept);
        check("the DJ filter's knob starts in its middle, 64 of 128, and the two resonances at none",
              drone_dj_knob_spec[DRONE_DJ_KNOB_FILTER].start == DRONE_DJ_MIDDLE && drone_dj_knob_spec[DRONE_DJ_KNOB_FILTER].top == 2 * DRONE_DJ_MIDDLE
              && !drone_dj_knob_spec[DRONE_DJ_KNOB_LOW_RES].start && !drone_dj_knob_spec[DRONE_DJ_KNOB_HIGH_RES].start && first > 0 && tenth > 0);
        {
            static const uint8_t middle[DRONE_DJ_NKNOB] = { DRONE_DJ_MIDDLE, 90, 80 }, down[DRONE_DJ_NKNOB] = { DRONE_DJ_LOW_LIMIT, 90, 80 };
            static const uint8_t up[DRONE_DJ_NKNOB] = { DRONE_DJ_HIGH_LIMIT, 90, 80 }, ends[2][DRONE_DJ_NKNOB] = { { 0 }, { 255 } };
            drone_controls_t of = plain();
            int ok;
            double hz;
            drone_dj_of_knobs(middle, of.dj_cut, of.dj_res);
            ok = !of.dj_cut[DRONE_DJ_HIGH] && !of.dj_cut[DRONE_DJ_LOW] && of.dj_res[DRONE_DJ_LOW] == 90 && of.dj_res[DRONE_DJ_HIGH] == 80;
            check("the one knob in its middle: no cut; its two resonances, each its cut's", ok);
            drone_dj_of_knobs(down, of.dj_cut, of.dj_res);
            hz = 20.0 * pow(1000.0, (127.0 - of.dj_cut[DRONE_DJ_LOW] / 256.0) / 127.0);
            ok = !of.dj_cut[DRONE_DJ_HIGH] && hz > 99.0 && hz < 102.0;
            drone_dj_of_knobs(up, of.dj_cut, of.dj_res);
            hz = 20.0 * pow(1000.0, of.dj_cut[DRONE_DJ_HIGH] / 256.0 / 127.0);
            check("turned down to its limit: the low-pass alone, at 100 Hz; up to its limit: the high-pass alone, at 4 kHz",
                  ok && !of.dj_cut[DRONE_DJ_LOW] && hz > 3950.0 && hz < 4050.0);
            drone_dj_of_knobs(ends[0], of.dj_cut, of.dj_res);
            ok = of.dj_cut[DRONE_DJ_LOW] == 127 * 256 && !of.dj_cut[DRONE_DJ_HIGH];
            drone_dj_of_knobs(ends[1], of.dj_cut, of.dj_res);
            check("at its ends: the low-pass at 20 Hz, the high-pass at 20 kHz; a value past the end is the end",
                  ok && of.dj_cut[DRONE_DJ_HIGH] == 127 * 256 && !of.dj_cut[DRONE_DJ_LOW]);
        }

        dj.dj_res[DRONE_DJ_LOW] = dj.dj_res[DRONE_DJ_HIGH] = 127;
        drone_init(&engine);
        render(&dj, SECOND);
        check("with no cut it is not there, whatever the resonances: the sound as it was, to the bit", !memcmp(kept, mono, sizeof kept));

        dj.dj_res[DRONE_DJ_LOW] = dj.dj_res[DRONE_DJ_HIGH] = 0;
        dj.dj_cut[DRONE_DJ_LOW] = (127 - 64) * 256;    /* the low-pass at 20 Hz * 1000^(64 / 127): 650 Hz; the harmonic at 1746 Hz is 1.43 octaves above */
        drone_init(&engine);
        render(&dj, SECOND);
        check("the low-pass: a high cut of four poles, 24 dB an octave. At 650 Hz, the harmonic at 1746 Hz is 34 dB down, the first as it was",
              part_at(SECOND, 10 * saw_f) < tenth * 0.03 && part_at(SECOND, 10 * saw_f) > tenth * 0.012 && part_at(SECOND, saw_f) > first * 0.95
              && part_at(SECOND, saw_f) < first * 1.05);
        memcpy(kept, mono, sizeof kept);
        dj.dj_res[DRONE_DJ_HIGH] = 127;
        drone_init(&engine);
        render(&dj, SECOND);
        check("the high-pass's resonance does nothing to it, to the bit", !memcmp(kept, mono, sizeof kept));
        dj.dj_res[DRONE_DJ_HIGH] = 0;
        dj.dj_cut[DRONE_DJ_LOW] = (127 - 65) * 256;    /* the cut at 686 Hz, by the saw's fourth harmonic (698 Hz) */
        drone_init(&engine);
        render(&dj, SECOND);
        flat = part_at(SECOND, 4 * saw_f) / fourth;
        dj.dj_res[DRONE_DJ_LOW] = 127;
        drone_init(&engine);
        render(&dj, SECOND);
        peaked_at = part_at(SECOND, 4 * saw_f) / fourth;
        beside = part_at(SECOND, 3 * saw_f) / part_at(SECOND, saw_f) * first / (fourth * 4.0 / 3.0);  /* the third harmonic, 0.39 octave below the cut */
        check("its own resonance: none, the harmonic at the cut is 3 dB down; all of it, a peak, near 12 times as loud",
              flat > 0.6 && flat < 0.8 && peaked_at > 8 && peaked_at < 15 && part_at(SECOND, 10 * saw_f) < tenth * 0.06);
        check("a wide peak: 0.4 octave below the cut the sound is still more than 2 times as loud (one filter of that peak: 1.7 times)",
              beside > 2.0 && beside < 5.0);
        dj.dj_res[DRONE_DJ_LOW] = 64;
        drone_init(&engine);
        render(&dj, SECOND);
        check("half of it: a peak of 3 times", part_at(SECOND, 4 * saw_f) > fourth * 2.2 && part_at(SECOND, 4 * saw_f) < fourth * 3.8);

        dj.dj_res[DRONE_DJ_LOW] = 127;          /* the low-pass's: nothing to the high-pass */
        dj.dj_cut[DRONE_DJ_LOW] = (0) * 256;
        dj.dj_cut[DRONE_DJ_HIGH] = (64) * 256;         /* the high-pass at 650 Hz: the first harmonic is 1.9 octaves below */
        drone_init(&engine);
        render(&dj, SECOND);
        check("the high-pass: a low cut of four poles. At 650 Hz, the first harmonic is 46 dB down, the one at 1746 Hz as it was",
              part_at(SECOND, saw_f) < first * 0.012 && part_at(SECOND, saw_f) > first * 0.002 && part_at(SECOND, 10 * saw_f) > tenth * 0.9
              && part_at(SECOND, 10 * saw_f) < tenth * 1.1);
        dj.dj_cut[DRONE_DJ_HIGH] = (65) * 256;         /* the cut at 686 Hz again */
        dj.dj_res[DRONE_DJ_HIGH] = 127;
        drone_init(&engine);
        render(&dj, SECOND);
        check("and its own resonance: a peak at the cut, near 12 times as loud", part_at(SECOND, 4 * saw_f) > fourth * 8
              && part_at(SECOND, 4 * saw_f) < fourth * 15 && part_at(SECOND, saw_f) < first * 0.03);

        dj.dj_res[DRONE_DJ_HIGH] = dj.dj_res[DRONE_DJ_LOW] = 0;
        dj.dj_cut[DRONE_DJ_HIGH] = (50) * 256;         /* each its own frequency: 303 Hz .. 2.3 kHz, the fourth harmonic in, the first out */
        dj.dj_cut[DRONE_DJ_LOW] = (127 - 87) * 256;
        drone_init(&engine);
        render(&dj, SECOND);
        check("the two together: a band, the harmonic in it as it was, the first one far down, the highs too",
              part_at(SECOND, 4 * saw_f) > fourth * 0.9 && part_at(SECOND, 4 * saw_f) < fourth * 1.1 && part_at(SECOND, saw_f) < first * 0.2
              && part_at(SECOND, 40 * saw_f) < part_at(SECOND, 4 * saw_f) / 300);
        dj.dj_cut[DRONE_DJ_HIGH] = (100) * 256;        /* the high-pass above the low-pass: each still cuts */
        dj.dj_cut[DRONE_DJ_LOW] = (127 - 40) * 256;
        drone_init(&engine);
        render(&dj, SECOND);
        check("the high-pass above the low-pass: next to nothing left", part_at(SECOND, saw_f) < first / 1000 && part_at(SECOND, 10 * saw_f) < tenth / 50
              && peak_in(mono, SECOND / 2, SECOND / 2) < 100 * 256);

        dj.dj_cut[DRONE_DJ_HIGH] = (0) * 256;
        dj.dj_cut[DRONE_DJ_LOW] = (127) * 256;         /* the low-pass at 20 Hz */
        drone_init(&engine);
        render(&dj, SECOND);
        low = part_at(SECOND, saw_f);
        x = peak_in(mono, SECOND / 2, SECOND / 2);
        dj.dj_cut[DRONE_DJ_LOW] = 65535;
        drone_init(&engine);
        render(&dj, SECOND);
        check("the low-pass all the way down: next to nothing left, and it stands on zero; a value past the knob's end is as its end",
              low < first / 2000 && x < 100 * 256 && peak_in(mono, SECOND / 2, SECOND / 2) == x && part_at(SECOND, saw_f) == low);
        dj.dj_cut[DRONE_DJ_LOW] = (0) * 256;
        dj.dj_cut[DRONE_DJ_HIGH] = (127) * 256;        /* the high-pass at 20 kHz */
        drone_init(&engine);
        render(&dj, SECOND);
        check("the high-pass all the way up: next to nothing left", part_at(SECOND, saw_f) < first / 1000 && part_at(SECOND, 10 * saw_f) < tenth / 50
              && peak_in(mono, SECOND / 2, SECOND / 2) < 100 * 256);

        dj = plain();                           /* a new place while it runs: the cut goes there softly, and gets there */
        dj.voice[0].on = 1;
        dj.voice[0].param[DRONE_LEVEL] = 16;
        dj.dj_cut[DRONE_DJ_LOW] = 20 * 256;     /* the high cut 20 steps below the top */
        drone_init(&engine);
        render(&dj, DRONE_BLOCK_FRAMES);
        x = engine.dj.was[1];
        dj.dj_cut[DRONE_DJ_LOW] = 84 * 256;     /* 64 steps down at once: several of the knob's clicks */
        render(&dj, DRONE_BLOCK_FRAMES);        /* 5.8 ms */
        low = (double)(x - engine.dj.was[1]) / (64.0 * 256.0);
        render(&dj, 8 * DRONE_BLOCK_FRAMES);    /* 52 ms */
        peaked = (double)(x - engine.dj.was[1]) / (64.0 * 256.0);
        render(&dj, SECOND / 2);
        check("from a start the cut is at its place at once; a new place: a tenth of the way after 6 ms, most of it after 50 ms, all of it in half a second",
              x == (127 - 20) * 256 && low > 0.08 && low < 0.16 && peaked > 0.6 && peaked < 0.75 && engine.dj.was[1] == (127 - 84) * 256);
        dj.dj_cut[DRONE_DJ_LOW] = 0;
        render(&dj, SECOND);
        memcpy(kept, mono, sizeof kept);
        check("back to no cut: it gets all the way there, and the filter is not there again", engine.dj.was[1] == 127 * 256 && !engine.dj.on[1]);

        dj = plain();                           /* all loud, the two resonances and the compressor's gain at the top */
        dj.voice[0].on = 1;
        dj.dj_res[DRONE_DJ_LOW] = dj.dj_res[DRONE_DJ_HIGH] = 127;
        dj.comp[DRONE_COMP_GAIN] = 127;
        for (p = 0; p <= 127u; p += 8u) {       /* each knob turned over all its way, a place a block */
            dj.dj_cut[DRONE_DJ_HIGH] = (uint16_t)(p * 256u);
            dj.dj_cut[DRONE_DJ_LOW] = (uint16_t)(((p * 5u) & 127u) * 256u);
            render(&dj, DRONE_BLOCK_FRAMES * 16u);
        }
        check("loud, with all the resonance, the knobs turned over all their way: in the 24-bit range, the same left and right",
              range_ok && stereo_same);

        dj = plain();                           /* a turn is no click: the low-pass from open to far down in one call */
        dj.voice[0].on = 1;
        dj.voice[0].param[DRONE_LEVEL] = 16;
        dj.voice[0].block[OSC].kind = DRONE_TRIANGLE;
        drone_init(&engine);
        render(&dj, SECOND);
        dj.dj_cut[DRONE_DJ_LOW] = (80) * 256;
        render_from(&dj, 0, 2 * DRONE_BLOCK_FRAMES);
        for (p = 1; p < 2u * DRONE_BLOCK_FRAMES; p++)
            jump_turn = abs(mono[p] - mono[p - 1]) > jump_turn ? abs(mono[p] - mono[p - 1]) : jump_turn;
        render(&dj, SECOND);
        for (p = 1; p < SECOND; p++)
            jump_after = abs(mono[p] - mono[p - 1]) > jump_after ? abs(mono[p] - mono[p - 1]) : jump_after;
        dj.dj_cut[DRONE_DJ_LOW] = 0;
        drone_init(&engine);
        render(&dj, SECOND);
        for (p = 1; p < SECOND; p++)
            jump_open = abs(mono[p] - mono[p - 1]) > jump_open ? abs(mono[p] - mono[p - 1]) : jump_open;
        check("the low-pass turned far in one call: no frame jumps more than the open sound's steepest and a quarter",
              jump_turn <= jump_open + jump_open / 4 && jump_after <= jump_open + jump_open / 4 && jump_open > 0);
    }

    /* ---- the string: a bowed string (two delay lines, a bow, a bridge) that sounds by itself ---- */
    {
        static const uint32_t pitches[] = { 30, 42, 54, 66, 78 };
        drone_controls_t bow = bowed(42), pushed, step_up;
        double err, worst = 0;
        int32_t steady, top, quiet;
        uint32_t k;
        range_ok = 1;
        drone_init(&engine);
        render_string(&bow, 0, 2 * SECOND);
        top = string_peak(SECOND, SECOND / 2);
        check("a string from rest sounds by itself: the peak of the half second after the first is above 8000, and in range",
              top > 8000 && string_peak(0, 2 * SECOND) <= 32767 && range_ok);
        check("a string has no DC: the mean of a second is under 1 % of the peak", fabs(string_mean(SECOND, SECOND)) < string_peak(SECOND, SECOND) / 100.0);
        for (k = 0; k < sizeof pitches / sizeof pitches[0]; k++) {
            double want = 4294967296.0 / drone_pitch_step(pitches[k], 64);
            bow = bowed(pitches[k]);
            drone_init(&engine);
            render_string(&bow, 0, 3 * SECOND);
            err = fabs(string_period(SECOND, 2 * SECOND) / want - 1.0);
            worst = err > worst ? err : worst;
            printf("string pitch %u: period error %.3f %%, peak %d\n", pitches[k], err * 100.0, string_peak(2 * SECOND, SECOND));
            check("a string is in tune at its power-on values: its period is the saw's, within 0.05 %", err < 0.0005);
            check("and it holds a peak of 12000 to 28000 at every pitch tried, but the highest",
                  pitches[k] > 78u || (string_peak(2 * SECOND, SECOND) > 12000 && string_peak(2 * SECOND, SECOND) < 28000));
        }
        bow = bowed(90);
        drone_init(&engine);
        render_string(&bow, 0, 3 * SECOND);
        check("the highest pitch (90) sounds: a peak of 8000 to 28000, in tune within 1 %",
              string_peak(2 * SECOND, SECOND) > 8000 && string_peak(2 * SECOND, SECOND) < 28000
              && fabs(string_period(SECOND, 2 * SECOND) * drone_pitch_step(90, 64) / 4294967296.0 - 1.0) < 0.01);
        bow = bowed(18);
        drone_init(&engine);
        render_string(&bow, 0, 3 * SECOND);
        check("the lowest pitch (18) sounds: a peak of 12000 to 28000, in tune",
              string_peak(2 * SECOND, SECOND) > 12000 && string_peak(2 * SECOND, SECOND) < 28000
              && fabs(string_period(SECOND, 2 * SECOND) * drone_pitch_step(18, 64) / 4294967296.0 - 1.0) < 0.005);

        bow = bowed(42);
        drone_init(&engine);
        render_string(&bow, 0, 10 * SECOND);
        steady = string_peak(2 * SECOND, SECOND);
        quiet = string_peak(9 * SECOND, SECOND);
        check("over ten seconds a string is never above a full sample and steady: the last second's peak is within 1.5 of the third's",
              string_peak(0, 10 * SECOND) <= 32767 && quiet * 3 < steady * 2 * 2 && steady * 2 < quiet * 3 * 2 && range_ok);

        drone_init(&engine);
        render_string(&bow, 0, SECOND);
        memcpy(kept, string_wave, sizeof kept);
        drone_init(&engine);
        render_string(&bow, 0, SECOND);
        check("from rest twice: the same samples", !memcmp(kept, string_wave, sizeof kept));

        pushed = bow;                           /* what comes in drives it: the feedback cable, from the level back to the string */
        pushed.voice[DRONE_STRING_VOICE].fb[DRONE_FB_FROM] = FILTER;
        pushed.voice[DRONE_STRING_VOICE].fb[DRONE_FB_TO] = OSC;
        pushed.voice[DRONE_STRING_VOICE].fb[DRONE_FB_TIME] = 100;
        pushed.voice[DRONE_STRING_VOICE].fb[DRONE_FB_LEVEL] = 64;
        drone_init(&engine);
        render_string(&pushed, 0, SECOND);
        check("with the feedback cable on the string's sound is not the same", memcmp(kept, string_wave, sizeof kept) != 0);
        pushed.voice[DRONE_STRING_VOICE].fb[DRONE_FB_LEVEL] = 127;
        drone_init(&engine);
        render_string(&pushed, 0, 5 * SECOND);
        check("and with the cable's level all up it stays in range, a full sample at most", string_peak(0, 5 * SECOND) <= 32767 && range_ok);
        for (k = 0; k < 3u; k++) {              /* every line sample is a 16-bit one by its type: the loop cannot grow without end if the peak stays */
            pushed.voice[DRONE_STRING_VOICE].fb[DRONE_FB_TIME] = (uint8_t)(k * 100u);
            drone_init(&engine);
            render_string(&pushed, 0, 2 * SECOND);
            check("any time of the cable: in range", string_peak(0, 2 * SECOND) <= 32767 && range_ok);
        }

        bow = bowed(0);                         /* a pitch too low for the room: an octave or more up */
        drone_init(&engine);
        render_string(&bow, 0, 3 * SECOND);
        {
            double want = 4294967296.0 / drone_pitch_step(0, 64), got = string_period(SECOND, 2 * SECOND), octaves = log2(want / got);
            check("a pitch too low for the room still sounds, an octave or more up (a period that is the note's over 2 ^ n)",
                  string_peak(2 * SECOND, SECOND) > 8000 && octaves > 0.99 && fabs(octaves - floor(octaves + 0.5)) < 0.01);
        }


        for (k = 0; k < 4u; k++) {              /* bent a frame at a time by the noise (a little), at any pitch: in range, and it still sounds */
            static const uint32_t extremes[] = { 0, 18, 90, 127 };
            pushed = plain();
            pushed.voice[0].on = 1;
            pushed.voice[0].param[DRONE_LEVEL] = 0;
            pushed.voice[DRONE_STRING_VOICE] = pushed.voice[0];
            pushed.voice[DRONE_STRING_VOICE].param[DRONE_LEVEL] = 127;
            pushed.voice[DRONE_STRING_VOICE].block[OSC] = bowed(extremes[k]).voice[DRONE_STRING_VOICE].block[OSC];
            string_start(&pushed.voice[DRONE_STRING_VOICE]);
            pushed.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
            pushed.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 11;
            pushed.voice[DRONE_STRING_VOICE].dis[DRONE_DIS_NOISE] = 8;
            pushed.voice[DRONE_STRING_VOICE].dis_to[DRONE_DIS_NOISE] = DRONE_TO_PITCH;
            range_ok = 1;
            drone_init(&engine);
            render_string(&pushed, 0, 2 * SECOND);
            printf("bent string %u: peak %d, then %d\n", extremes[k], string_peak(0, 2 * SECOND), string_peak(SECOND, SECOND));
            check("a string bent by the noise, at the lowest and the highest pitches: in range, and it sounds",
                  range_ok && string_peak(0, 2 * SECOND) <= 32767 && string_peak(SECOND, SECOND) > 1000);
            /* all open: the string is shaken to nothing, but the period stays inside the room */
            pushed.voice[DRONE_STRING_VOICE].dis[DRONE_DIS_NOISE] = 127;
            drone_init(&engine);
            render_string(&pushed, 0, SECOND);
            check("and bent all the way: in range", range_ok && string_peak(0, SECOND) <= 32767);
        }

        bow = bowed(42);                        /* a second STRING block adds nothing */
        bow.voice[DRONE_STRING_VOICE].block[AMP] = bow.voice[DRONE_STRING_VOICE].block[FILTER];
        bow.voice[DRONE_STRING_VOICE].block[FILTER] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = DRONE_STRING, .param = { 54, 64 } };
        drone_init(&engine);
        render_string(&bow, 0, SECOND);
        memcpy(kept, string_wave, sizeof kept);
        bow.voice[DRONE_STRING_VOICE].block[FILTER].type = DRONE_BLOCK_NONE;
        drone_init(&engine);
        render_string(&bow, 0, SECOND);
        check("a second STRING block in the chain changes nothing", !memcmp(kept, string_wave, sizeof kept));

        bow = bowed(42);                        /* a change of kind to or from STRING starts it from rest */
        drone_init(&engine);
        WAVE(bow, DRONE_STRING_VOICE) = DRONE_SAW;
        render_string(&bow, 0, SECOND / 4);
        WAVE(bow, DRONE_STRING_VOICE) = DRONE_STRING;
        render_string(&bow, 0, SECOND / 2);
        memcpy(kept, string_wave, SECOND / 2 * sizeof kept[0]);
        WAVE(bow, DRONE_STRING_VOICE) = DRONE_SAW;
        render_string(&bow, 0, SECOND / 4);
        WAVE(bow, DRONE_STRING_VOICE) = DRONE_STRING;
        render_string(&bow, 0, SECOND / 2);
        check("SAW, STRING, SAW, STRING: the string starts from rest each time, the same samples",
              !memcmp(kept, string_wave, SECOND / 2 * sizeof kept[0]) && string_peak(0, SECOND / 2) > 8000);

        /* a BOW that takes a voice (its SOURCE): a STRING replaces what comes in with its own sound; what comes in (that voice's sound times FEEDBACK) only pushes it.
         * A saw an octave under the string (pitch 18, not heard by itself: it is muted, and the BOW takes the sound before the mute: every one of its even
         * harmonics is a mode of the string, so the string's whole wave is driven), a string at pitch 30 on the string's voice (OP5), SPEED 0, no comb and no cut */
        {
            drone_controls_t both = plain();
            double want = 4294967296.0 / drone_pitch_step(30, 64), saw = 4294967296.0 / drone_pitch_step(18, 64), before, after, took, start;
            uint32_t from, quarter;
            both.voice[0].on = both.voice[0].muted = 1;
            both.voice[0].param[DRONE_LEVEL] = 127;
            PITCH(both, 0) = 18;
            both.voice[DRONE_STRING_VOICE] = bowed(30).voice[DRONE_STRING_VOICE];
            both.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
            both.voice[DRONE_STRING_VOICE].loop_source = 1;
            both.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_CUTOFF] = 127;
            drone_init(&engine);
            render_string(&both, 0, SECOND);
            check("SOURCE OP1 with SPEED 0 and FEEDBACK 0: the string has nothing to ring with, and the saw is not heard: silence", string_peak(0, SECOND) == 0);
            both.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_FEEDBACK] = 127;
            drone_init(&engine);
            range_ok = 1;
            render_string(&both, 0, 2 * SECOND);
            printf("SOURCE OP1, FEEDBACK 127: peak %d, the string's period %.1f, the saw's %.1f, found %.1f\n", string_peak(SECOND, SECOND), want, saw,
                   string_period_near(SECOND, SECOND, want));
            check("SOURCE OP1 with SPEED 0 and FEEDBACK 127: the string rings at its own pitch, not the saw's, which is twice as long (its period within 1 %), and it is in range",
                  string_peak(SECOND, SECOND) > 1000 && fabs(string_period_near(SECOND, SECOND, want) / want - 1.0) < 0.01 && range_ok);
            /* the saw stops after two seconds: its dry sound was never in the output, so the output goes on (the string rings by RING), it does not drop */
            drone_init(&engine);
            render_string(&both, 0, 2 * SECOND);
            both.voice[0].on = 0;
            render_string(&both, 2 * SECOND, 4 * SECOND);
            before = string_rms(2 * SECOND - 2000, 2000);
            after = string_rms(2 * SECOND + 600, 2000);
            printf("SOURCE OP1, the saw stops: rms before %.0f, 14 ms after %.0f\n", before, after);
            check("SOURCE OP1: when the voice it takes stops, the output does not drop at once (the dry sound is not in it): 14 ms after, 0.8 of the rms before and more",
                  before > 100 && after > 0.8 * before);
            quarter = (uint32_t)(4294967296.0 / drone_pitch_step(30, 64) + 0.5);
            start = string_rms(2 * SECOND + 600, quarter);
            for (from = 2 * SECOND + 600; from + quarter < 6 * SECOND; from += 32u)
                if (string_rms(from, quarter) < start * 0.17783)
                    break;
            took = (from - 2.0 * SECOND - 600.0) / RATE;
            printf("SOURCE OP1, the saw stops: 15 dB down in %.3f s, RING wants %.3f s\n", took, drone_string_ring_ms[DRONE_STRING_RING_START] / 4000.0);
            check("and then it falls by RING: 15 dB in a quarter of the RING's time, within 25 %",
                  fabs(took / (drone_string_ring_ms[DRONE_STRING_RING_START] / 4000.0) - 1.0) < 0.25);
        }
        /* the drive: a saw at the string's own pitch, an octave from it and a fifth, FEEDBACK 127, a full level, RING at its start, six seconds: the lines (16 bits) stay under their top */
        for (k = 0; k < 3u; k++) {
            static const uint32_t apart[3] = { 0, 12, 7 };
            drone_controls_t both = plain();
            int32_t line_top = 0;
            uint32_t at, j;
            both.voice[0].on = both.voice[0].muted = 1;
            both.voice[0].param[DRONE_LEVEL] = 127;
            PITCH(both, 0) = (uint8_t)(42 + apart[k]);
            both.voice[DRONE_STRING_VOICE] = bowed(42).voice[DRONE_STRING_VOICE];
            both.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
            both.voice[DRONE_STRING_VOICE].loop_source = 1;
            both.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_FEEDBACK] = 127;
            both.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_CUTOFF] = 127;
            drone_init(&engine);
            range_ok = 1;
            for (at = 0; at < 6u * SECOND; at += DRONE_BLOCK_FRAMES) {
                render_string(&both, at % (5u * SECOND), DRONE_BLOCK_FRAMES);
                for (j = 0; j < DRONE_STRING_NECK; j++)
                    line_top = abs(bow_string(&engine)->neck[j]) > line_top ? abs(bow_string(&engine)->neck[j]) : line_top;
                for (j = 0; j < DRONE_STRING_BRIDGE; j++)
                    line_top = abs(bow_string(&engine)->bridge[j]) > line_top ? abs(bow_string(&engine)->bridge[j]) : line_top;
            }
            printf("SOURCE drive, saw %u semitones from the string: the lines' top %d, drive 1/%d\n", apart[k], line_top, 1 << DRONE_STRING_DRIVE);
            check("a full-level voice taken at FEEDBACK 127, the saw at the string's pitch, an octave and a fifth from it: it drives the string loud, and its lines stay under their top for six seconds",
                  line_top < 32767 && line_top > 5000 && range_ok);
        }
        {   /* the NOISE disruptor sent to SOUND pushes the string, too: it scratches it, and the noise itself is not heard (it goes on ringing when the noise stops) */
            drone_controls_t scratch = bowed(42);
            double before, after;
            scratch.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
            scratch.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 127;
            scratch.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 11;
            drone_init(&engine);
            render_string(&scratch, 0, SECOND / 2);
            check("a string with SPEED 0 and nothing coming in is silent", string_peak(0, SECOND / 2) == 0);
            scratch.voice[DRONE_STRING_VOICE].dis[DRONE_DIS_NOISE] = 127;
            scratch.voice[DRONE_STRING_VOICE].dis_to[DRONE_DIS_NOISE] = DRONE_TO_SOUND;
            render_string(&scratch, 0, SECOND);
            before = string_rms(SECOND - 2000, 2000);
            scratch.voice[DRONE_STRING_VOICE].dis[DRONE_DIS_NOISE] = 0;
            render_string(&scratch, SECOND, SECOND / 2);
            after = string_rms(SECOND + 600, 2000);
            printf("string scratched by the noise: rms %.0f, 14 ms after it stops %.0f\n", before, after);
            check("the NOISE sent to the sound scratches a string with SPEED 0, and the noise itself is not in the output (a noise heard is 17000 of rms here): the string's own, in tens of dB less, goes on after it stops",
                  before > 100 && before < 3000 && after > 0.5 * before);
        }

        bow = bowed(42);                        /* a pitch step in a held note: no jump of the wave */
        drone_init(&engine);
        render_string(&bow, 0, 2 * SECOND);
        steady = string_jump(SECOND, SECOND);
        step_up = bow;
        PITCH(step_up, DRONE_STRING_VOICE) = 45;
        render_string(&step_up, 2 * SECOND, SECOND);
        check("a pitch step in a held note: no frame jumps more than 4 times the steady note's largest", string_jump(2 * SECOND, SECOND) < 4 * steady && steady > 0);
        printf("string worst tuning error %.3f %%\n", worst * 100.0);
    }

    /* ---- the string's seven controls: PRESS and SPEED and POINT and BOUNCE (the bow's), RING, BRIGHT and STRUCTURE (the string's) ---- */
    {
        static const char *const name[DRONE_STRING_NCTL] = { "PRESS", "SPEED", "POINT", "BOUNCE", "RING", "BRIGHT", "STRUCTURE", "TUNE", "SYMPA" };
        static const uint32_t tuned[] = { 36, 54, 72 };
        drone_controls_t bow, bank;
        int32_t value_q8[DRONE_STRING_NCTL], knob_now[KNOB_FROM_END] = { 0 };
        uint32_t k, n, end, ctl, ok;
        double rms[3], err, want;
        check("the controls' start: PRESS, SPEED and POINT in the middle, RING 78 (about 4 s), BRIGHT 79 (about 3.6 kHz)",
              drone_string_spec[DRONE_STRING_PRESS].start == 64 && drone_string_spec[DRONE_STRING_SPEED].start == 64
              && drone_string_spec[DRONE_STRING_POINT].start == 64 && drone_string_spec[DRONE_STRING_RING].start == 78
              && drone_string_spec[DRONE_STRING_BRIGHT].start == 79 && drone_string_spec[DRONE_STRING_BRIGHT].top == 127
              && drone_string_spec[DRONE_STRING_STRUCTURE].start == 64 && drone_string_spec[DRONE_STRING_STRUCTURE].top == 127);
        /* a smaller slope keeps the friction up as the string slips: the bow grips more, as a heavier bow (STK's Bowed: slope = 5 - 4 pressure) */
        check("PRESS: a heavier bow up the knob, the friction's slope 6.0 .. 0.4 (q8), exactly 2.0 at 64", drone_string_slope_q8[0] == 1536
              && drone_string_slope_q8[64] == 512 && drone_string_slope_q8[127] == 102);
        check("POINT: the bow's place 0.40 .. 0.03 of the string from the bridge (q16), exactly 1/8 at 64", drone_string_point_q16[0] == 26214
              && drone_string_point_q16[64] == 8192 && drone_string_point_q16[127] == 1966);
        check("RING: 0.3 s .. 20 s", drone_string_ring_ms[0] == 300 && drone_string_ring_ms[127] == 20000);
        for (k = 1, ok = 1; k < 128u; k++)      /* each table goes one way */
            ok &= drone_string_slope_q8[k] <= drone_string_slope_q8[k - 1] && drone_string_point_q16[k] <= drone_string_point_q16[k - 1]
                  && drone_string_ring_ms[k] > drone_string_ring_ms[k - 1] && drone_string_pole_q15[k] > drone_string_pole_q15[k - 1]
                  && drone_string_loop_q12[k] < drone_string_loop_q12[k - 1];
        check("each table goes one way, up or down, with its knob", ok);
        check("BRIGHT 79: the pole is 0.4, as the string had it", abs(drone_string_pole_q15[79] - (int32_t)(0.4 * 32768)) < 200);
        check("SPEED: a bow of 0 at the bottom, an eighth of a full sample at 64, a quarter at the top, in straight lines",
              drone_string_speed(0) == 0 && drone_string_speed(64 * 256) == 4096 && drone_string_speed(127 * 256) == 8192
              && drone_string_speed(32 * 256) == 2048 && abs(drone_string_speed(96 * 256) - 6144) <= 130);
        {   /* what a round keeps: 60 dB in the RING time at a pitch that the low-pass does not take from; less of the fall with the low-pass taken out */
            uint32_t period = (uint32_t)(477.0 * 65536.0);
            int32_t loss = drone_string_loss((int32_t)period, 300, 26214);
            double rounds = 0.3 * RATE / 477.0, fall = 20.0 * log10(65536.0 / loss) * rounds;
            check("a round keeps what falls 60 dB in 0.3 s (a pitch of 92 Hz, the pole at 0.8)", fall > 54.0 && fall < 66.0);
            loss = drone_string_loss((int32_t)period, 20000, drone_string_pole_q15[0]);
            check("20 s: a round keeps nearly all, and never all of it", loss > 65400 && loss <= 65535);
            loss = drone_string_loss(16 << 16, 20000, drone_string_pole_q15[0]);
            check("the shortest string with the darkest low-pass: the low-pass takes more than the string should lose, and the loss is the most it can be (stable)", loss == 65535);
        }

        /* the lowest and highest pitches with the controls at their ends: the lines are read inside, and the wave stays in range */
        {
            static const uint32_t pitch_at[] = { 0, 5, 18, 90, 127 };
            for (k = 0, ok = 1; k < 5u * 32u; k++) {
                bow = bowed(pitch_at[k / 32u]);
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_STRUCTURE] = (k & 16u) ? 127 : 0;
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_POINT] = (k & 1u) ? 127 : 0;
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_BRIGHT] = (k & 2u) ? 127 : 0;
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = (k & 4u) ? 127 : 64;
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = (k & 8u) ? 127 : 0;
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_RING] = (k & 4u) ? 127 : 0;
                range_ok = 1;
                drone_init(&engine);
                render_string(&bow, 0, SECOND / 4);
                ok &= range_ok && string_peak(0, SECOND / 4) <= 32767;
            }
            check("the lowest and highest pitches with POINT, BRIGHT, SPEED, PRESS, RING and STRUCTURE at their ends: in range", ok);
        }

        /* the controls at their ends keep the string in tune */
        for (k = 0; k < 3u; k++)
            for (ctl = 0; ctl < 2u; ctl++)
                for (end = 0; end < 2u; end++) {
                    uint32_t which = ctl ? DRONE_STRING_POINT : DRONE_STRING_BRIGHT;
                    bow = bowed(tuned[k]);
                    bow.voice[DRONE_STRING_VOICE].string[which] = end ? 127 : 0;
                    want = 4294967296.0 / drone_pitch_step(tuned[k], 64);
                    drone_init(&engine);
                    render_string(&bow, 0, 3 * SECOND);
                    err = string_period_near(SECOND, 2 * SECOND, want) / want - 1.0;
                    printf("string pitch %u, %s %u: period error %+.3f %%\n", tuned[k], name[which], end ? 127u : 0u, err * 100.0);
                    err = fabs(err);
                    check("a string is in tune within 0.3 % with BRIGHT and with POINT at either end, at pitch 36, 54 and 72", err < 0.003);
                }

        /* SPEED: louder with more, and nothing from rest at 0 */
        {   /* the level: at SPEED 127 with the others at their start the wave is under a full sample before the string's drone_soft, so what is heard is
             * under what a full sample becomes through that soft, the VCA at 127 (4064 / 4096), the level at 127 (32512 / 32768) and the mix's soft.
             * A limiter makes "under a full sample" true of any gain, so the bound is what the limiter's ceiling gives, and it fails for a louder string */
            int32_t ceiling = string_ceiling(), worst = 0;
            static const uint32_t levels[] = { 24, 30, 36, 42, 45, 48, 54, 60, 66, 72, 78 };
            for (k = 0; k < sizeof levels / sizeof levels[0]; k++) {
                bow = bowed(levels[k]);
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 127;
                drone_init(&engine);
                render_string(&bow, 0, 2 * SECOND);
                worst = string_peak(SECOND, SECOND) > worst ? string_peak(SECOND, SECOND) : worst;
            }
            printf("string SPEED 127, the others at their start: loudest %d, the ceiling of a full sample %d\n", worst, ceiling);
            check("SPEED 127, the others at their start: the wave is under a full sample before the soft limit, at any pitch tried (no hard clip)", worst < ceiling && worst > ceiling / 2);
        }
        for (k = 0; k < 3u; k++) {
            static const uint8_t speed[3] = { 20, 64, 127 };
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = speed[k];
            drone_init(&engine);
            render_string(&bow, 0, 3 * SECOND);
            rms[k] = string_rms(2 * SECOND, SECOND);
            printf("string SPEED %u: rms %.0f, peak %d\n", speed[k], rms[k], string_peak(2 * SECOND, SECOND));
            check("at SPEED 20, 64 and 127 with the others at their start: it sounds, and no frame at the rails", string_peak(2 * SECOND, SECOND) > 2000
                  && string_at_rails(0, 3 * SECOND) == 0);
        }
        check("louder at SPEED 127 than at 64, and at 64 than at 20", rms[2] > rms[1] && rms[1] > rms[0] && rms[0] > 100);
        bow = bowed(42);
        bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
        drone_init(&engine);
        render_string(&bow, 0, SECOND);
        check("SPEED 0 from rest: silence, every sample", string_peak(0, SECOND) == 0);

        /* RING: bow for 2 s, then SPEED 0; the level falls 15 dB (a quarter of 60) in a quarter of the RING time, within 25 % */
        for (k = 0; k < 2u; k++)
            for (n = 0; n < 3u; n++) {
                static const uint8_t ring[3] = { 0, 64, 127 };
                uint32_t pitch = k ? 54u : 36u, period, from, ring_ms;
                double start, took;
                period = (uint32_t)(4294967296.0 / drone_pitch_step(pitch, 64) + 0.5);
                ring_ms = drone_string_ring_ms[ring[n]];
                bow = bowed(pitch);
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_RING] = ring[n];
                drone_init(&engine);
                render_string(&bow, 0, 2 * SECOND);
                start = string_rms(2 * SECOND - period, period);
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
                render_string(&bow, 2 * SECOND, 7 * SECOND);
                for (from = 2 * SECOND; from + period < 9 * SECOND; from += 32u)
                    if (string_rms(from, period) < start * 0.17783)
                        break;
                took = (from - 2.0 * SECOND) / RATE;
                printf("string pitch %u RING %u (%u ms): 15 dB down in %.3f s, wanted %.3f s\n", pitch, ring[n], ring_ms, took, ring_ms / 4000.0);
                check("RING: the level falls 15 dB in a quarter of the RING's time, within 25 %", fabs(took / (ring_ms / 4000.0) - 1.0) < 0.25);
            }

        /* BRIGHT: more of the highs */
        for (k = 0; k < 2u; k++) {
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_BRIGHT] = k ? 127 : 0;
            drone_init(&engine);
            render_string(&bow, 0, 2 * SECOND);
            rms[k] = string_highs(SECOND, SECOND);
        }
        printf("string highs: BRIGHT 0 %.3f, BRIGHT 127 %.3f\n", rms[0], rms[1]);
        check("BRIGHT 127: more highs than BRIGHT 0 (the first difference's share of the wave, twice and more)", rms[1] > 2.0 * rms[0]);

        /* PRESS and POINT change the wave and keep it in range */
        for (ctl = 0; ctl < 2u; ctl++) {
            static int32_t wave_at[3][SECOND];
            for (k = 0; k < 3u; k++) {
                static const uint8_t place[2][3] = { { 40, 64, 127 }, { 0, 64, 127 } };     /* PRESS under 32 is the bow in the air: no sound, see the body's tests */
                bow = bowed(42);
                bow.voice[DRONE_STRING_VOICE].string[ctl ? DRONE_STRING_POINT : DRONE_STRING_PRESS] = place[ctl][k];
                drone_init(&engine);
                render_string(&bow, 0, 2 * SECOND);
                memcpy(wave_at[k], string_wave + SECOND, sizeof wave_at[k]);
                check("PRESS and POINT: no frame at the rails in a whole second (no flat top), and it does not go silent", string_at_rails(SECOND, SECOND) == 0
                      && string_peak(SECOND, SECOND) > 1000 && range_ok);
            }
            check("PRESS (40, 64, 127) and POINT (0, 64, 127) each change the wave: three waves", memcmp(wave_at[0], wave_at[1], sizeof wave_at[0]) != 0
                  && memcmp(wave_at[1], wave_at[2], sizeof wave_at[0]) != 0 && memcmp(wave_at[0], wave_at[2], sizeof wave_at[0]) != 0);
        }
        bow = bowed(42);                        /* POINT to the neck: louder, and at SPEED 127 too, not above a full sample */
        bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 127;
        bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_POINT] = 0;
        drone_init(&engine);
        render_string(&bow, 0, 3 * SECOND);
        check("SPEED 127 and POINT at the neck: no frame at the rails", string_at_rails(0, 3 * SECOND) == 0 && range_ok);

        /* a bank LFO at 100 moves each control over the knob's whole range, and no further than its ends */
        memset(&bow, 0, sizeof bow);
        for (k = 0; k < DRONE_STRING_NCTL; k++) {
            int32_t knob = 40, top = (int32_t)drone_string_spec[k].top, down = 10, up = 20;
            for (end = 0; end < 2u; end++) {
                memset(&bow, 0, sizeof bow);
                bow.voice[DRONE_STRING_VOICE].string[k] = (uint8_t)knob;
                cable(bow.voice[DRONE_STRING_VOICE].banked_mod[DRONE_BANKED_STRING + k], KNOB_FROM_LFO + 3, 100);
                knob_now[KNOB_FROM_LFO + 3] = end ? 32767 : -32767;
                drone_string_values(&bow.voice[DRONE_STRING_VOICE], knob_now, value_q8);
                check("a bank LFO's amount of 100 at its top goes to the top of the knob; at its bottom, to the bottom (no room set: the engine stops there)",
                      value_q8[k] == (end ? top * 256 : 0));
                bow.voice[DRONE_STRING_VOICE].bank_low[DRONE_BANKED_STRING + k] = (int16_t)-knob;     /* the room a knob has: down to 0, up to its top */
                bow.voice[DRONE_STRING_VOICE].bank_high[DRONE_BANKED_STRING + k] = (int16_t)(top - knob);
                drone_string_values(&bow.voice[DRONE_STRING_VOICE], knob_now, value_q8);
                check("with the knob's room: the same, to the step", value_q8[k] == (end ? top * 256 : 0));
                bow.voice[DRONE_STRING_VOICE].bank_low[DRONE_BANKED_STRING + k] = (int16_t)-down;     /* a smaller room: it stops there */
                bow.voice[DRONE_STRING_VOICE].bank_high[DRONE_BANKED_STRING + k] = (int16_t)up;
                drone_string_values(&bow.voice[DRONE_STRING_VOICE], knob_now, value_q8);
                check("and a room less than the knob's: the value stops at the room's end", value_q8[k] == (end ? (knob + up) * 256 : (knob - down) * 256));
            }
        }
        /* the same for the string's own loop's five (FEEDBACK, COMB, COMB FREQ, CUTOFF, RESONANCE): their own cables, over the knob's whole range and no further */
        check("the bank reaches the loop's five values over their whole range, each way, in their own place before the routes",
              drone_banked_reach[DRONE_BANKED_LOOP + DRONE_LOOP_FEEDBACK] == 127 && drone_banked_reach[DRONE_BANKED_LOOP + DRONE_LOOP_COMB] == 127
              && drone_banked_reach[DRONE_BANKED_LOOP + DRONE_LOOP_COMB_FREQ] == 127 && drone_banked_reach[DRONE_BANKED_LOOP + DRONE_LOOP_CUTOFF] == 127
              && drone_banked_reach[DRONE_BANKED_LOOP + DRONE_LOOP_RESONANCE] == 127 && DRONE_BANKED_LOOP == DRONE_BANKED_STRING + DRONE_STRING_NCTL
              && DRONE_BANKED_SOURCE == DRONE_BANKED_LOOP + DRONE_LOOP_NCTL);
        for (k = 0; k < DRONE_LOOP_NCTL; k++) {
            int32_t knob = 40, top = (int32_t)drone_loop_spec[k].top, down = 10, up = 20, loop_q8[DRONE_LOOP_NCTL], others_ok = 1;
            uint32_t j;
            for (end = 0; end < 2u; end++) {
                memset(&bow, 0, sizeof bow);
                bow.voice[DRONE_STRING_VOICE].loop[k] = (uint8_t)knob;
                cable(bow.voice[DRONE_STRING_VOICE].banked_mod[DRONE_BANKED_LOOP + k], KNOB_FROM_LFO + 3, 100);
                knob_now[KNOB_FROM_LFO + 3] = end ? 32767 : -32767;
                drone_loop_values(&bow.voice[DRONE_STRING_VOICE], knob_now, loop_q8);
                for (j = 0; j < DRONE_LOOP_NCTL; j++)
                    others_ok &= j == k || loop_q8[j] == 0;
                check("the loop: a bank LFO's amount of 100 at its top goes to the top of the knob, at its bottom to the bottom; the four others stay",
                      loop_q8[k] == (end ? top * 256 : 0) && others_ok);
                bow.voice[DRONE_STRING_VOICE].bank_low[DRONE_BANKED_LOOP + k] = (int16_t)-down;
                bow.voice[DRONE_STRING_VOICE].bank_high[DRONE_BANKED_LOOP + k] = (int16_t)up;
                drone_loop_values(&bow.voice[DRONE_STRING_VOICE], knob_now, loop_q8);
                check("the loop: a room less than the knob's: the value stops at the room's end", loop_q8[k] == (end ? (knob + up) * 256 : (knob - down) * 256));
            }
        }

        /* no click when a bank LFO moves a control fast (it steps PRESS, RING and BRIGHT once a call, and glides POINT and SPEED): no frame jumps more
         * than the steady wave's largest step at the control's ends, and half of it */
        {
            double lfo_jump;
            for (k = 0; k < 5u; k++) {          /* POINT and SPEED (they glide over the call), then each of the others alone (they step once a call) */
                static const uint8_t moved[5][2] = { { DRONE_STRING_POINT, DRONE_STRING_SPEED }, { DRONE_STRING_SPEED, DRONE_STRING_SPEED },
                                                     { DRONE_STRING_BRIGHT, DRONE_STRING_BRIGHT }, { DRONE_STRING_PRESS, DRONE_STRING_PRESS },
                                                     { DRONE_STRING_RING, DRONE_STRING_RING } };
                bank = banked();
                bank.voice[DRONE_STRING_VOICE] = bowed(42).voice[DRONE_STRING_VOICE];
                bank.bank[0][DRONE_BANK_RATE] = 90;     /* a fast sine */
                bank.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_SINE;
                cable(bank.voice[DRONE_STRING_VOICE].banked_mod[DRONE_BANKED_STRING + moved[k][0]], KNOB_FROM_LFO, 100);
                cable(bank.voice[DRONE_STRING_VOICE].banked_mod[DRONE_BANKED_STRING + moved[k][1]], KNOB_FROM_LFO, 100);
                drone_init(&engine);
                range_ok = 1;
                render_string(&bank, 0, 4 * SECOND);
                lfo_jump = string_jump(SECOND, 3 * SECOND);
                {   /* the steady wave at each end of what it moves (the others at their start): its largest step is what the LFO's waves may have */
                    double steady = 0;
                    for (n = 0; n < 4u; n++) {
                        bow = bowed(42);
                        bow.voice[DRONE_STRING_VOICE].string[moved[k][n & 1u]] = (n & 2u) ? 127 : 0;
                        if (moved[k][0] != moved[k][1] && (n & 1u))
                            bow.voice[DRONE_STRING_VOICE].string[moved[k][0]] = drone_string_spec[moved[k][0]].start;
                        drone_init(&engine);
                        render_string(&bow, 0, 3 * SECOND);
                        steady = string_jump(2 * SECOND, SECOND) > steady ? string_jump(2 * SECOND, SECOND) : steady;
                    }
                    printf("string LFO on %s%s%s: largest jump %.0f, steady at the ends %.0f\n", name[moved[k][0]], moved[k][0] == moved[k][1] ? "" : " and ",
                           moved[k][0] == moved[k][1] ? "" : name[moved[k][1]], lfo_jump, steady);
                    check("a bank LFO moving a control fast: no click, no frame jumps more than 1.5 times the steady wave's largest step at the control's ends",
                          lfo_jump < 1.5 * steady && range_ok);
                }
            }
        }
    }

    /* ---- STRUCTURE: a long allpass in the string's loop (as Rings' string) pulls the partials out of tune, up toward a bell, down toward a gong, and the pitch stays ---- */
    {
        double want = 4294967296.0 / drone_pitch_step(42, 64), second, fundamental;
        drone_controls_t bow;
        uint32_t k, ok, ends[2] = { 127, 0 };
        int32_t period = 477 << 16, neck;
        for (k = 1, ok = 1; k < 128u; k++)      /* the allpass's delay goes up with g, the second partial never down */
            ok &= drone_string_structure_tau_q16[k] > drone_string_structure_tau_q16[k - 1] && drone_string_structure_second_q12[k] >= drone_string_structure_second_q12[k - 1];
        check("STRUCTURE's tables: the allpass's delay is 1/4 of the period exactly at 64 (no gain: a plain delay of L) and grows with the knob; the second partial is 2.00 there and never falls with the knob",
              drone_string_structure_tau_q16[64] == 16384 && drone_string_structure_second_q12[64] == 8192 && ok);
        check("the second partial: about 1.81 at 0 and 2.53 at 127 (the prototype's 1.82 and 2.53)", abs(drone_string_structure_second_q12[0] - (int)(1.82 * 4096)) < 80
              && abs(drone_string_structure_second_q12[127] - (int)(2.53 * 4096)) < 80);
        check("at 64 the part of the period is exactly a quarter of it, and a part of a long period has no 64-bit product",
              drone_string_part(period, 16384) == period >> 2 && drone_string_part(DRONE_STRING_MAX << 8, 27513) > 0);
        neck = drone_string_neck(period, period / 8, 6147 * 16, drone_string_part(period, 16384));
        check("the neck line's delay is the period less the bridge line, the low-pass and the allpass's quarter", neck == period - period / 8 - 6147 * 16 - (period >> 2));
        for (k = 0, ok = 1; k < 128u * 3u; k++) {   /* every knob place, the bridge line at its longest (0.40), the darkest low-pass, the shortest, a middle and the longest period */
            int32_t any_period = (int32_t)(k % 3u == 0 ? 16u << 16 : k % 3u == 1 ? 477u << 16 : 4080u << 16);
            ok &= drone_string_neck(any_period, (int32_t)((any_period >> 16) * 26214u), drone_string_loop_q12[0] * 16,
                                    drone_string_part(any_period, drone_string_structure_tau_q16[k / 3u])) >= 2 << 16;
        }
        check("the neck line is two frames and more at every knob place, and the longest allpass delay", ok);
        {   /* the shortest period with the longest bridge line, the darkest low-pass and STRUCTURE 127: there is no room (16 frames less 6.4, 11.4 and 6.7), and the line is two frames */
            int32_t short_period = 16 << 16, bridge = (short_period >> 16) * 26214, loop = drone_string_loop_q12[0] * 16, delay = drone_string_part(short_period, drone_string_structure_tau_q16[127]);
            check("the neck line is held at two frames where the rest takes more than the period (not a negative delay)", short_period - bridge - loop - delay < 2 << 16
                  && drone_string_neck(short_period, bridge, loop, delay) == 2 << 16);
        }

        string_struck(42, 64);                  /* in tune: partials 2 and 3 are 2 and 3 */
        string_spectrum(SECOND, want);
        fundamental = spectrum_highest(0.9, 1.1);
        second = spectrum_second();
        printf("struck string, STRUCTURE 64: the pitch %.4f, the second %.4f, the third %.4f\n", fundamental, second, spectrum_highest(2.7, 3.3));
        check("STRUCTURE 64, struck: the pitch within 0.3 % of the note", fabs(fundamental - 1.0) < 0.003);
        check("STRUCTURE 64, struck: the second and the third partials are 2 and 3, within 1 %", fabs(second / 2.0 - 1.0) < 0.01 && fabs(spectrum_highest(2.7, 3.3) / 3.0 - 1.0) < 0.01);
        for (k = 0; k < 2u; k++) {              /* a bell and a gong */
            double table = drone_string_structure_second_q12[ends[k]] / 4096.0;
            string_struck(42, ends[k]);
            string_spectrum(SECOND, want);
            fundamental = spectrum_highest(0.9, 1.1);
            second = spectrum_second();
            printf("struck string, STRUCTURE %u: the pitch %.4f, the second %.4f (the table's %.4f), the third %.4f\n", ends[k], fundamental, second, table, spectrum_highest(second + 0.3, 6.0));
            check("STRUCTURE at 127 and 0, struck: the pitch within 0.3 % of the note, and the second partial within 3 % of the table's", fabs(fundamental - 1.0) < 0.003
                  && fabs(second / table - 1.0) < 0.03);
        }
        for (k = 0; k < 3u; k++) {              /* a bowed string at STRUCTURE 0, 64 and 127: all sound, and the three waves are not the same */
            static int32_t wave_at[3][SECOND];
            double got;
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_STRUCTURE] = (uint8_t)(k == 0 ? 0 : k == 1 ? 64 : 127);
            drone_init(&engine);
            range_ok = 1;
            render_string(&bow, 0, 3 * SECOND);
            got = string_period_near(SECOND, 2 * SECOND, want);
            printf("bowed string, STRUCTURE %u: period error %+.3f %%\n", bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_STRUCTURE], (got / want - 1.0) * 100.0);
            string_spectrum(SECOND, want);
            {   /* the strongest line of the bowed string is the pitch, within 3 % (the bow flattens it: 0.98 at 127) */
                uint32_t top = 0, line;
                for (line = 1; line < SPECTRUM_STEPS; line++)
                    top = spectrum[line] > spectrum[top] ? line : top;
                printf("bowed string, STRUCTURE %u: the strongest line is %.3f times the pitch\n", bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_STRUCTURE], spectrum_peak_at(top ? top : 1));
                check("a bowed string with STRUCTURE at 0, 64 and 127 sounds in range, and its strongest line is the pitch within 3 %",
                      range_ok && string_peak(2 * SECOND, SECOND) > 1000 && top > 1u && top + 1u < SPECTRUM_STEPS && fabs(spectrum_peak_at(top) - 1.0) < 0.03);
            }
            memcpy(wave_at[k], string_wave + 2 * SECOND, sizeof wave_at[k]);
            if (k == 2u)
                check("the waves at STRUCTURE 0, 64 and 127 are three", memcmp(wave_at[0], wave_at[1], sizeof wave_at[0]) && memcmp(wave_at[1], wave_at[2], sizeof wave_at[0]));
        }
        {   /* a string that starts again from rest has its allpass's line cleared with the others: a bowed string at STRUCTURE 127, a style change, then a string at SPEED 0, the bow in the air */
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_STRUCTURE] = 127;
            drone_init(&engine);
            render_string(&bow, 0, SECOND / 2);
            for (k = 0, ok = 0; k < DRONE_STRING_ALLPASS; k++)
                ok |= bow_string(&engine)->allpass[k] != 0;
            WAVE(bow, DRONE_STRING_VOICE) = DRONE_SAW;
            render_string(&bow, 0, SECOND / 8);
            WAVE(bow, DRONE_STRING_VOICE) = DRONE_STRING;
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 0;
            render_string(&bow, 0, SECOND / 4);
            check("a string from rest again: its allpass's line is clear (it was not, bowed), and with SPEED 0 and the bow in the air it is silent, every sample", ok && string_peak(0, SECOND / 4) == 0);
        }
        {   /* the glide of g, directly: a still string (the bow in the air, SPEED 0) whose allpass line is full of a constant, so that what the nut gives back is g g C - C; STRUCTURE
             * goes from 64 to 127 in one call of 64 frames (under L, so that only the constant is read), and the bridge line, where the nut's reflection goes, holds it a frame at a time: no step larger than 150 */
            static drone_string_t still;
            int32_t value_q8[DRONE_STRING_NCTL], loop_q8[DRONE_LOOP_NCTL] = { 0 }, at, biggest = 0, first, last;
            uint32_t j;
            for (j = 0; j < DRONE_STRING_NCTL; j++)
                value_q8[j] = drone_string_spec[j].start * 256;
            value_q8[DRONE_STRING_PRESS] = 0;
            value_q8[DRONE_STRING_SPEED] = 0;
            drone_string_rest(&still, 0);
            memset(out, 0, sizeof out);
            drone_string(&still, drone_pitch_step(42, 64), out, 64, 0, 0, value_q8, loop_q8);
            for (j = 0; j < DRONE_STRING_ALLPASS; j++)
                still.allpass[j] = 8000;
            value_q8[DRONE_STRING_STRUCTURE] = 127 * 256;
            drone_string(&still, drone_pitch_step(42, 64), out, 64, 0, 0, value_q8, loop_q8);
            for (j = 0; j < 63u; j++) {
                at = still.bridge[(still.bridge_at + DRONE_STRING_BRIDGE - 64u + j) % DRONE_STRING_BRIDGE] - still.bridge[(still.bridge_at + DRONE_STRING_BRIDGE - 63u + j) % DRONE_STRING_BRIDGE];
                biggest = abs(at) > biggest ? abs(at) : biggest;
            }
            first = still.bridge[(still.bridge_at + DRONE_STRING_BRIDGE - 64u) % DRONE_STRING_BRIDGE];
            last = still.bridge[(still.bridge_at + DRONE_STRING_BRIDGE - 1u) % DRONE_STRING_BRIDGE];
            printf("STRUCTURE 64 to 127 in one call: the nut's reflection goes from %d to %d, the largest step %d\n", first, last, biggest);
            check("STRUCTURE's gain glides over the call: the nut's reflection moves tens of units a frame (the whole change is over 2000), not in one step",
                  abs(last - first) > 2000 && biggest < 150);
        }
        for (k = 0; k < 2u; k++) {              /* L is a quarter of the period in whole frames and steps between calls: a pitch slide (a step of the note, 42 to 48, glided over a call) is no click either */
            drone_controls_t slide;
            int32_t steady_jump;
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_STRUCTURE] = k ? 127 : 0;
            drone_init(&engine);
            render_string(&bow, 0, 3 * SECOND);
            steady_jump = string_jump(2 * SECOND, SECOND);
            slide = bow;
            PITCH(slide, DRONE_STRING_VOICE) = 48;
            render_string(&slide, 3 * SECOND, SECOND);
            printf("STRUCTURE %u, a pitch step: largest jump %d, steady %d\n", k ? 127u : 0u, string_jump(3 * SECOND, SECOND), steady_jump);
            check("STRUCTURE at 0 and at 127, the note stepped up: no frame jumps more than 4 times the steady wave's largest step", string_jump(3 * SECOND, SECOND) < 4 * steady_jump && range_ok);
        }
        {   /* no click: a gate LFO (a square) fast on STRUCTURE across its whole range, while it bows: no frame jumps more than 2.5 times the steady wave's largest step at the ends and the middle */
            drone_controls_t lfo = banked();
            static int32_t lfo_wave[SECOND];
            double steady = 0, lfo_jump;
            for (k = 0; k < 3u; k++) {
                bow = bowed(42);
                bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_STRUCTURE] = (uint8_t)(k == 0 ? 0 : k == 1 ? 64 : 127);
                drone_init(&engine);
                render_string(&bow, 0, 3 * SECOND);
                steady = string_jump(2 * SECOND, SECOND) > steady ? string_jump(2 * SECOND, SECOND) : steady;
            }
            lfo.voice[DRONE_STRING_VOICE] = bowed(42).voice[DRONE_STRING_VOICE];
            lfo.bank[0][DRONE_BANK_RATE] = 90;
            lfo.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
            cable(lfo.voice[DRONE_STRING_VOICE].banked_mod[DRONE_BANKED_STRING + DRONE_STRING_STRUCTURE], KNOB_FROM_LFO + 0, 100);
            drone_init(&engine);
            range_ok = 1;
            render_string(&lfo, 0, 4 * SECOND);
            lfo_jump = string_jump(SECOND, 3 * SECOND);
            memcpy(lfo_wave, string_wave + 2 * SECOND, sizeof lfo_wave);
            printf("a gate LFO on STRUCTURE: largest jump %.0f, steady at the ends %.0f\n", lfo_jump, steady);
            check("a gate LFO fast on STRUCTURE: no click, no frame jumps more than 2.5 times the steady wave's largest step, in range", lfo_jump < 2.5 * steady && range_ok && steady > 0);
            bow = bowed(42);
            drone_init(&engine);
            render_string(&bow, 0, 3 * SECOND);
            check("and the LFO does move STRUCTURE (the test is not empty): its wave is not the string at 64", memcmp(lfo_wave, string_wave + 2 * SECOND, sizeof lfo_wave) != 0);
        }
    }

    /* ---- SYMPA and TUNE: no sympathetic strings any more. Their knobs left the BOW's page with its loop (fcc427e) and a stored SYMPA was off since, so their lines (16 KB a
     * voice) were dead memory: the engine has none now. The two values keep their places (DRONE_STRING_TUNE, DRONE_STRING_SYMPA) and do nothing, whatever they hold ---- */
    {
        /* HEAD (ca353ed): the string at PRESS 64, SPEED 64, from rest, rendered with this test's loop: the sum of |sample| over frames 44119 .. 132353, the peak and the rms */
        static const struct { uint32_t pitch; double sum; int32_t top; double rms; } as_before[5] = {
            { 30, 632061947.0, 15670, 8299.40 }, { 42, 631349265.0, 16061, 8250.39 }, { 60, 600106847.0, 14642, 7866.76 },
            { 78, 513021645.0, 12649, 6784.54 }, { 90, 427640535.0, 10440, 5659.46 } };
        drone_controls_t bow;
        uint32_t k, i;
        check("the string has its two lines, its allpass and its own loop, and no more: no sympathetic strings' lines (a few hundred bytes of state at the most)",
              sizeof(drone_string_t) < sizeof(int16_t) * (DRONE_STRING_NECK + DRONE_STRING_BRIDGE + DRONE_STRING_ALLPASS) + sizeof(drone_loop_t) + 256u);
        check("TUNE and SYMPA keep their places among the string's nine values", DRONE_STRING_NCTL == 9 && DRONE_STRING_TUNE == 7 && DRONE_STRING_SYMPA == 8);
        /* any TUNE and any SYMPA, 127 too: the BOW voice sounds as it did at ca353ed, sample for sample (the sum of |sample|, the peak and the rms are the same) */
        for (k = 0; k < 5u; k++) {
            double sum = 0;
            bow = bowed(as_before[k].pitch);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_TUNE] = (uint8_t)(k * 30u);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SYMPA] = (uint8_t)(k & 1u ? 127u : k * 20u);
            drone_init(&engine);
            render_string(&bow, 0, 3 * SECOND);
            for (i = SECOND + 1u; i < 3 * SECOND; i++)
                sum += abs(string_wave[i]);
            printf("SYMPA %u, TUNE %u at pitch %u: sum %.0f (was %.0f), peak %d (was %d), rms %.2f\n", bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SYMPA], k * 30u, as_before[k].pitch, sum,
                   as_before[k].sum, string_peak(SECOND + 1u, 2 * SECOND), as_before[k].top, string_rms(SECOND + 1u, 2 * SECOND));
            check("any SYMPA and TUNE: the string as at ca353ed, sample for sample (the sum of |sample| over two seconds, and the peak, the same; the rms within 0.01)",
                  sum == as_before[k].sum && string_peak(SECOND + 1u, 2 * SECOND) == as_before[k].top && fabs(string_rms(SECOND + 1u, 2 * SECOND) - as_before[k].rms) < 0.01);
        }
    }

    /* ---- the bow's body: PRESS puts the bow in the air or on the string; it lands with a hit, bounces and lifts ---- */
    {
        static tip_run_t run, reference;
        drone_controls_t bow;
        uint32_t k, n, ok, landings;
        double rms_at[2];
        /* the references of the old sound, from HEAD (102bde2: the string at PRESS 64, SPEED 64, at pitch 30, 42, 60: the sum of |sample| over frames 44119 .. 132353, and the peak),
         * rendered with this test's own loop. Not the same samples: the body's rest force is 32746 to 32807 of 65536, so the slope moves between 511 and 512, and a string is chaotic enough to differ */
        static const struct { uint32_t pitch; double sum; int32_t top; } before[3] = { { 30, 632047790.0, 15658 }, { 42, 631340550.0, 16058 }, { 60, 600105748.0, 14642 } };

        check("PRESS's arm: 0 is the top height in the air, 31 a 32nd of it, 32 touches with no force, 64 half the force, 127 all of it",
              drone_string_arm(0) == -(1 << 24) && drone_string_arm(31 * 256) == -(1 << 24) / 32 && drone_string_arm(32 * 256) == 0
              && drone_string_arm(64 * 256) == 1 << 23 && drone_string_arm(127 * 256) == 1 << 24);
        for (k = 1, ok = 1; k < 127u * 256u; k += 7u)       /* it never goes down as the knob goes up, and it is continuous: no step above 1/2 a step of the knob */
            ok &= drone_string_arm((int32_t)k) >= drone_string_arm((int32_t)k - 1) && drone_string_arm((int32_t)k) - drone_string_arm((int32_t)k - 1) < 24 * 1024 * 8;
        check("PRESS's arm only goes up with the knob", ok);
        check("the slope from the force: a half is 512 (PRESS 64's, as it was), all of it 102, and none 1536; more than all stays at 102",
              drone_string_slope(32768) == 512 && drone_string_slope(65536) == 102 && drone_string_slope(0) == 1536 && drone_string_slope(1 << 22) == 102);
        for (k = 1, ok = 1; k < 65536u; k += 97u)
            ok &= drone_string_slope((int32_t)k) <= drone_string_slope((int32_t)k - 1) && drone_string_slope((int32_t)k) <= 1536;
        check("and the slope falls as the force goes up, from near 1536 (a small force: 1530 and more)", ok && drone_string_slope(8) > 1530);

        /* the tip at rest presses with the arm's force: for each PRESS, after half a second the force is the arm's within 1 %, with no landing and no leaving */
        for (k = 0, ok = 1; k < 6u; k++) {
            static const uint32_t press_at[6] = { 33, 40, 64, 80, 100, 127 };
            int32_t arm = drone_string_arm((int32_t)press_at[k] * 256), force = arm >> 8;
            tip_run(&run, arm, arm, 51, SECOND / 2);
            ok &= abs(run.force_last - force) <= force / 100 + 64 && run.count == 0 && run.touching_last == 1;
            if (!ok)
                printf("rest PRESS %u: force %d, wanted %d, landings %u\n", press_at[k], run.force_last, force, run.count);
        }
        check("a tip that starts at rest on the arm stays there: the force is the PRESS force (1 % and 64 of 65536), no landing, no leaving", ok);

        /* a drop, PRESS 0 to 64 at once: BOUNCE 127 lands, jumps and lands again, each gap shorter, and then it stays on the string; BOUNCE 0 lands once */
        tip_run(&run, drone_string_arm(0), drone_string_arm(64 * 256), 127, 3 * SECOND / 2);
        tip_run_reference(&reference, -1, 0.5, 100, 3 * SECOND / 2);
        printf("drop at BOUNCE 127: %u landings, at frames", run.count);
        for (k = 0; k < run.count; k++)
            printf(" %u", run.landed[k]);
        printf("; the page's %u\n", reference.count);
        for (k = 2, ok = run.count >= 3u; k < run.count; k++)
            ok &= run.landed[k] - run.landed[k - 1] < run.landed[k - 1] - run.landed[k - 2];
        check("BOUNCE 127, a drop from the top: at least 4 contacts, each gap shorter than the one before", ok && run.count >= 4u);
        check("and then it stays on the string: the last landing is within 0.6 s, the force is a half, and it touches", run.landed[run.count - 1] < 3u * SECOND / 5u
              && abs(run.force_last - 32768) < 700 && run.touching_last == 1);
        for (k = 0, ok = run.count == reference.count; k < run.count && k < reference.count; k++)
            ok &= abs((int32_t)run.landed[k] - (int32_t)reference.landed[k]) < 1 + (int32_t)reference.landed[k] / 50;
        check("the fixed-point tip lands where the page's floats do: the same number of landings, each within 2 % of the frame", ok);
        check("the biggest depth and speed are far inside the formats: depth under half the clamp, speed under 1/8 of 2^31",
              run.depth_top < DRONE_TIP_DEPTH_TOP / 2 && run.speed_top < 0x7FFFFFFF / 8);
        tip_run(&run, drone_string_arm(0), drone_string_arm(64 * 256), 0, 3 * SECOND / 2);
        check("BOUNCE 0, the same drop: it lands dead, one contact", run.count == 1u && run.touching_last == 1);
        tip_run(&run, drone_string_arm(0), drone_string_arm(64 * 256), DRONE_STRING_BOUNCE_START, 3 * SECOND / 2);
        tip_run_reference(&reference, -1, 0.5, 40, 3 * SECOND / 2);
        check("BOUNCE at its start (40 %): a few bounces, the page's count", run.count >= 3u && run.count <= 6u && run.count == reference.count);
        for (n = 0, ok = 1; n < 128u; n += 5u) {              /* the number of landings never falls as BOUNCE goes up */
            static uint32_t was;
            tip_run(&run, drone_string_arm(0), drone_string_arm(64 * 256), (int32_t)n, 3 * SECOND / 2);
            ok &= n == 0 || run.count >= was;
            was = run.count;
        }
        check("more BOUNCE, never fewer landings", ok);
        tip_run(&run, drone_string_arm(0), drone_string_arm(127 * 256), 127, 3 * SECOND / 2);       /* the hardest drop: from the top to all the force */
        printf("hardest drop (PRESS 0 to 127, BOUNCE 127): depth top %d of %d, speed top %d\n", run.depth_top, DRONE_TIP_DEPTH_TOP, run.speed_top);
        check("the hardest drop stays far from the clamp and the formats' ends", run.depth_top < DRONE_TIP_DEPTH_TOP / 2 && run.speed_top < 0x7FFFFFFF / 8 && run.count >= 4u);

        /* a release: the arm goes from a half force to the top height over a call (256 frames, as the engine glides it); the contact's force is 0 as the bow leaves, and stays 0 */
        {
            drone_tip_t tip;
            int32_t damp = drone_between(drone_string_bounce_damp, DRONE_STRING_BOUNCE_START * 256), arm_from = drone_string_arm(64 * 256), arm_to = drone_string_arm(0);
            uint32_t f, left = 0, zero = 0, back = 0;
            drone_tip_rest(&tip, arm_from);
            for (f = 0; f < SECOND / 4; f++) {
                int32_t arm = f < 256u ? arm_from + (int32_t)(((int64_t)(arm_to - arm_from) * (int32_t)(f + 1u)) / 256) : arm_to;
                drone_tip_step(&tip, arm, damp);
                if (!tip.touching && !left)
                    left = f;
                if (drone_tip_force(&tip) == 0 && !zero)
                    zero = f;
                if (left && tip.touching)
                    back++;
                if (zero && drone_tip_force(&tip) != 0)
                    back++;
            }
            printf("release: the force is 0 from frame %u, the bow leaves at frame %u (%.1f ms), %u frames back\n", zero, left, left / 44.1176, back);
            check("a release (PRESS 64 to 0): the bow leaves within 8 ms and its force is 0 by then (or earlier), and never comes back", left > 0 && left < 360u && zero > 0 && zero <= left && back == 0);
        }

        /* ---- in the engine ---- */
        for (k = 0, ok = 1; k < 4u; k++) {      /* the bow in the air: it does not touch the string, so there is no sound from rest, at any SPEED */
            static const uint8_t press_in_air[4] = { 0, 12, 31, 32 };
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = press_in_air[k];
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 64;
            drone_init(&engine);
            render_string(&bow, 0, SECOND);
            ok &= string_peak(0, SECOND) == 0;
        }
        check("PRESS 0, 12, 31 and 32 with SPEED 64 from rest: the bow does not push the string (the air, or no force): silence, every sample", ok);
        bow = bowed(42);                        /* the air after the string has been bowed: the sound falls by RING, not at once */
        drone_init(&engine);
        render_string(&bow, 0, 2 * SECOND);
        bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 0;
        render_string(&bow, 2 * SECOND, 4 * SECOND);
        {
            uint32_t period = (uint32_t)(4294967296.0 / drone_pitch_step(42, 64) + 0.5), from;
            double start = string_rms(2 * SECOND + 3000, period), took;
            for (from = 2 * SECOND + 3000; from + period < 6 * SECOND; from += 32u)
                if (string_rms(from, period) < start * 0.17783)
                    break;
            took = (from - 2.0 * SECOND - 3000.0) / RATE;
            printf("PRESS 64 to 0 (the bow lifts): 15 dB down in %.3f s, RING wants %.3f s\n", took, drone_string_ring_ms[DRONE_STRING_RING_START] / 4000.0);
            check("a bow that lifts (PRESS 64 to 0, SPEED 64): the force is 0 within a few ms and the string falls by RING, 15 dB in a quarter of its time, within 25 %",
                  start > 1000 && fabs(took / (drone_string_ring_ms[DRONE_STRING_RING_START] / 4000.0) - 1.0) < 0.25);
        }
        for (k = 0; k < 3u; k++) {              /* PRESS 64, SPEED 64 as before this change: the same sound within 1 % of its size (the body's rest is a force of a half) */
            double sum = 0;
            uint32_t i;
            bow = bowed(before[k].pitch);
            drone_init(&engine);
            render_string(&bow, 0, 3 * SECOND);
            for (i = SECOND + 1u; i < 3 * SECOND; i++)
                sum += abs(string_wave[i]);
            printf("PRESS 64 at pitch %u: sum %.0f, was %.0f; peak %d, was %d; rms %.2f\n", before[k].pitch, sum, before[k].sum, string_peak(SECOND + 1u, 2 * SECOND), before[k].top,
                   string_rms(SECOND + 1u, 2 * SECOND));
            check("PRESS 64, SPEED 64: the sound as it was (the sum of |sample| over two seconds within 0.1 %, the peak within 1 %): the body's rest is a force of a half",
                  fabs(sum / before[k].sum - 1.0) < 0.001 && abs(string_peak(SECOND + 1u, 2 * SECOND) - before[k].top) < before[k].top / 100);
        }
        for (k = 0, ok = 1; k < 7u; k++) {      /* no false hit at the start: SPEED 0 from rest at any PRESS is silent, a string that starts at power-on or at a style change */
            static const uint8_t press_from_rest[7] = { 0, 20, 32, 33, 64, 100, 127 };
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = press_from_rest[k];
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
            drone_init(&engine);
            render_string(&bow, 0, SECOND / 2);
            ok &= string_peak(0, SECOND / 2) == 0;
            WAVE(bow, DRONE_STRING_VOICE) = DRONE_SAW;           /* a style change: the block is a saw, then a string again, from rest at the same PRESS */
            render_string(&bow, 0, SECOND / 8);
            WAVE(bow, DRONE_STRING_VOICE) = DRONE_STRING;
            render_string(&bow, 0, SECOND / 4);
            ok &= string_peak(0, SECOND / 4) == 0;
        }
        check("a string that starts from rest (power-on, or a new block) at SPEED 0 and any PRESS: no false hit, silence", ok);

        /* the drop in the engine, calls of 16 frames: the bow in the air for half a second, then PRESS 64; SPEED 0, so the hits are all there is */
        for (k = 0; k < 2u; k++) {
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 0;
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_BOUNCE] = k ? 127 : 0;
            drone_init(&engine);
            range_ok = 1;
            string_landings(&bow, 0, SECOND / 2, 0);
            check("the bow in the air, SPEED 0: silence", string_peak(0, SECOND / 2) == 0);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 64;
            landings = string_landings(&bow, SECOND / 2, 2 * SECOND, 0);
            rms_at[k] = string_rms(SECOND / 2, SECOND);
            printf("engine drop, SPEED 0, BOUNCE %u: %u landings, peak %d, rms of the second after %.0f, all in range %d\n", k ? 127u : 0u, landings,
                   string_peak(SECOND / 2, 2 * SECOND), rms_at[k], range_ok);
            check("a drop at SPEED 0 makes a struck string: it sounds, in range, with no frame at the rails", string_peak(SECOND / 2, 2 * SECOND) > 500 && range_ok
                  && string_at_rails(SECOND / 2, 2 * SECOND) == 0);
            check(k ? "BOUNCE 127: it lands more than three times in the engine, too" : "BOUNCE 0: one contact in the engine", k ? landings >= 4u : landings == 1u);
        }
        check("BOUNCE 127 hits again and again: more sound in the second after the drop than BOUNCE 0, which hits once", rms_at[1] > 1.2 * rms_at[0] && rms_at[0] > 50);
        {   /* the struck string rings by RING: after the hits, 15 dB down in a quarter of the RING's time, within 25 % */
            uint32_t period = (uint32_t)(4294967296.0 / drone_pitch_step(42, 64) + 0.5), from, begin = SECOND / 2 + SECOND / 4;
            double start, took;
            bow = bowed(42);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 0;
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 0;
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_BOUNCE] = 0;
            drone_init(&engine);
            string_landings(&bow, 0, SECOND / 2, 0);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 64;
            string_landings(&bow, SECOND / 2, 5 * SECOND, 0);
            start = string_rms(begin, period);
            for (from = begin; from + period < 5 * SECOND; from += 32u)
                if (string_rms(from, period) < start * 0.17783)
                    break;
            took = (from - (double)begin) / RATE;
            printf("struck string at SPEED 0: 15 dB down in %.3f s, RING wants %.3f s\n", took, drone_string_ring_ms[DRONE_STRING_RING_START] / 4000.0);
            check("a struck string (a drop at SPEED 0) falls by RING: 15 dB in a quarter of the RING's time, within 25 %", start > 100
                  && fabs(took / (drone_string_ring_ms[DRONE_STRING_RING_START] / 4000.0) - 1.0) < 0.25);
        }
        for (k = 0; k < 3u; k++) {              /* the hardest drop with the bow going: SPEED 127, from the top height to the most force, BOUNCE 127: in range, finite, no frame at the rails */
            static const uint8_t pitch_at[3] = { 30, 45, 60 };
            bow = bowed(pitch_at[k]);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 0;
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_SPEED] = 127;
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_BOUNCE] = 127;
            drone_init(&engine);
            range_ok = 1;
            string_landings(&bow, 0, SECOND / 4, 0);
            bow.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = 127;
            landings = string_landings(&bow, SECOND / 4, 3 * SECOND, 0);
            printf("hardest drop at pitch %u: %u landings, peak %d, at the rails %u frames\n", pitch_at[k], landings, string_peak(SECOND / 4, 3 * SECOND), string_at_rails(SECOND / 4, 3 * SECOND));
            check("the hardest drop (PRESS 0 to 127, SPEED 127, BOUNCE 127): it bounces, it sounds, in range, and no frame at the rails",
                  landings >= 3u && string_peak(SECOND / 4, 3 * SECOND) > 2000 && range_ok && string_at_rails(SECOND / 4, 3 * SECOND) == 0);
        }

        /* a bank LFO (a gate, a square) on PRESS across 32: it takes the bow from the air to a force and back. Slow, with BOUNCE 0: each step up is one landing
         * (one contact, the bow lifts before the next); fast, with BOUNCE 127: it lands again while it is still bouncing, so more contacts than steps; both bounded */
        for (k = 0; k < 2u; k++) {
            drone_controls_t lfo = banked();
            uint32_t steps;
            lfo.voice[DRONE_STRING_VOICE] = bowed(42).voice[DRONE_STRING_VOICE];
            lfo.bank[0][DRONE_BANK_RATE] = k ? 100 : 75;
            lfo.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
            lfo.voice[DRONE_STRING_VOICE].string[DRONE_STRING_PRESS] = k ? 60 : 24;  /* slow: in the air, and the LFO takes it from 0 up to 127; fast: a small step, 28 (an eighth of the top height) to 92 */
            lfo.voice[DRONE_STRING_VOICE].string[DRONE_STRING_BOUNCE] = k ? 127 : 0;
            cable(lfo.voice[DRONE_STRING_VOICE].banked_mod[DRONE_BANKED_STRING + DRONE_STRING_PRESS], KNOB_FROM_LFO + 0, k ? 25 : 100);
            drone_init(&engine);
            range_ok = 1;
            landings = string_landings(&lfo, 0, 6 * SECOND / 2, &steps);
            printf("a gate LFO on PRESS, BOUNCE %u: %u steps up, %u landings in 3 s, peak %d\n", k ? 127u : 0u, steps, landings, string_peak(0, 3 * SECOND));
            check("a gate LFO on PRESS across 32: the wave is bounded, sounds, and no frame is at the rails", string_peak(0, 3 * SECOND) > 1000 && range_ok
                  && string_at_rails(0, 3 * SECOND) == 0);
            check(k ? "fast, BOUNCE 127: more steps up than a few, and more contacts than steps (it bounces)" : "slow, BOUNCE 0: the bow lands once for each step up (within one), and there are some",
                  k ? steps >= 8u && landings >= steps + steps / 2u : steps >= 3u && landings + 1u >= steps && landings <= steps + 1u);
        }
    }

    {   /* ---- a BOW's own feedback loop ---- */
        static const uint8_t lit[DRONE_LOOP_NCTL] = { 127, 127, 64, 80, 127 }, off_but[DRONE_LOOP_NCTL] = { 0, 127, 13, 40, 127 };
        static const uint8_t bowing[DRONE_STRING_TUNE] = { 64, 64, 64, 51, 78, 79, 64 };
        uint32_t k, n, i, ok, same;
        int32_t peak_got, shown[LOOP_SHOWN], top;

        check("the loop's five values: FEEDBACK starts at 0 (off), COMB 0, CUTOFF 127 (no cut), RESONANCE 0; each goes to 127",
              drone_loop_spec[DRONE_LOOP_FEEDBACK].start == 0 && drone_loop_spec[DRONE_LOOP_COMB].start == 0 && drone_loop_spec[DRONE_LOOP_CUTOFF].start == 127
              && drone_loop_spec[DRONE_LOOP_RESONANCE].start == 0 && drone_loop_spec[DRONE_LOOP_FEEDBACK].top == 127 && drone_loop_spec[DRONE_LOOP_COMB].top == 127
              && drone_loop_spec[DRONE_LOOP_COMB_FREQ].top == 127 && drone_loop_spec[DRONE_LOOP_CUTOFF].top == 127 && drone_loop_spec[DRONE_LOOP_RESONANCE].top == 127);

        /* the page's samples, to the bit */
        for (k = 0; k < sizeof loop_golden / sizeof loop_golden[0]; k++) {
            uint32_t hash = loop_case(&loop_golden[k], &peak_got, shown);
            for (n = 0, same = 1; n < LOOP_SHOWN; n++)
                same &= shown[n] == loop_golden[k].samples[n];
            if (hash != loop_golden[k].hash || peak_got != loop_golden[k].peak || !same)
                printf("FAIL: the loop, %s: hash 0x%08x peak %d (the page's 0x%08x, %d), samples %s\n", loop_golden[k].name, hash, peak_got,
                       loop_golden[k].hash, loop_golden[k].peak, same ? "the same" : "not the same");
            check("the loop gives the Bow Craft page's samples, to the bit", hash == loop_golden[k].hash && peak_got == loop_golden[k].peak && same
                  && loop_golden[k].peak > 4000);
        }

        /* COMB FREQ's delay: at a whole step the page's, between two steps on the line from one to the next */
        check("COMB FREQ: 20 Hz at step 0 is the page's delay (2205.9 frames), 5 kHz at 127, and between two steps between them",
              drone_comb_delay_at(0) == 144564706 && drone_comb_delay_at(127 * 256) == 578259 && drone_comb_delay_at(64 * 256) == 8946467
              && drone_comb_delay_at(64 * 256 + 128) < 8946467 && drone_comb_delay_at(64 * 256 + 128) > 8565844
              && (uint32_t)(drone_comb_delay_at(0) >> 16) + 2u <= DRONE_COMB_LINE);
        check("COMB: 0 is no ring, 127 the top (0.94), 64 about half", drone_comb_gain_of(0) == 0 && drone_comb_gain_of(127 * 256) == DRONE_COMB_GAIN_TOP
              && drone_comb_gain_of(64 * 256) == 15522);

        /* the comb's product: g times what the line gives, over 32768, to the floor, in two 32-bit products: the same as the 64-bit one */
        {
            static const int32_t edge[] = { 0, 1, -1, 32767, 32768, -32768, -32769, 262143, 262144, -262143, -262144, 98304, -98305 };
            static const int32_t gains[] = { 0, 1, 16384, 30801, DRONE_COMB_GAIN_TOP, 12345 };
            uint32_t a, b2, r = 12345u;
            for (a = 0, ok = 1; a < sizeof edge / sizeof edge[0]; a++)
                for (b2 = 0; b2 < sizeof gains / sizeof gains[0]; b2++)
                    ok &= drone_comb_times(gains[b2], edge[a]) == (int32_t)(((int64_t)gains[b2] * edge[a]) >> 15);
            for (n = 0; n < 200000u; n++) {
                int32_t g, h;
                r = r * 1664525u + 1013904223u;
                g = (int32_t)(r >> 17) % (DRONE_COMB_GAIN_TOP + 1);
                r = r * 1664525u + 1013904223u;
                h = (int32_t)(r >> 13) - 262144;
                ok &= drone_comb_times(g, h) == (int32_t)(((int64_t)g * h) >> 15);
            }
            check("the comb's product is the 64-bit one's floor, at the edges and at 200000 random places", ok);
        }

        /* the comb alone: an impulse comes back D frames apart, g of it each time (to the floor); a delay between two frames is read on the line between them */
        memset(&comb_alone, 0, sizeof comb_alone);
        drone_comb_glide(&comb_alone, 100 << 16, 16384, 0);
        memset(comb_wave, 0, sizeof comb_wave);
        comb_wave[0] = 1000;
        drone_comb_run(&comb_alone, comb_wave, 1024);
        for (i = 0, ok = 1; i < 1024u; i++) {
            int32_t want = i % 100u ? 0 : i / 100u < 10u ? 1000 >> (i / 100u) : 0;
            ok &= comb_wave[i] == want;
        }
        check("the comb: an impulse comes back every D frames, halved at g 0.5, and nothing between", ok);
        memset(&comb_alone, 0, sizeof comb_alone);
        drone_comb_glide(&comb_alone, (100 << 16) + 32768, 16384, 0);
        memset(comb_wave, 0, sizeof comb_wave);
        comb_wave[0] = 1000;
        drone_comb_run(&comb_alone, comb_wave, 300);
        check("the comb: a delay of 100.5 frames gives the impulse half to frame 100 and half to 101", comb_wave[99] == 0 && comb_wave[100] == 250
              && comb_wave[101] == 250 && comb_wave[102] == 0);
        /* it stops at 2^18 each way, so nothing grows past it */
        memset(&comb_alone, 0, sizeof comb_alone);
        drone_comb_glide(&comb_alone, 10 << 16, DRONE_COMB_GAIN_TOP, 0);
        for (n = 0, top = 0, ok = 1; n < 2u; n++) {
            for (i = 0; i < 1024u; i++)
                comb_wave[i] = n ? -100000 : 100000;
            drone_comb_run(&comb_alone, comb_wave, 1024);
            for (i = 0; i < 1024u; i++)
                top = abs(comb_wave[i]) > top ? abs(comb_wave[i]) : top;
            ok &= comb_wave[1023] == (n ? -DRONE_DJ_TOP : DRONE_DJ_TOP);
        }
        check("the comb stops at 2^18 each way and holds there", ok && top == DRONE_DJ_TOP);
        /* the glide: D and g go to their new values over the frames given, in a straight line, and land on them */
        memset(&comb_alone, 0, sizeof comb_alone);
        drone_comb_glide(&comb_alone, 100 << 16, 16384, 0);
        drone_comb_glide(&comb_alone, 200 << 16, 8192, 256);
        memset(comb_wave, 0, sizeof comb_wave);
        drone_comb_run(&comb_alone, comb_wave, 128);
        ok = comb_alone.comb_delay == (150 << 16) && comb_alone.comb_gain == 12288;
        drone_comb_run(&comb_alone, comb_wave, 128);
        check("the comb's glide: half way at half the frames, on its new D and g at the end", ok && comb_alone.comb_delay == 200 << 16 && comb_alone.comb_gain == 8192);
        /* down to 0 it does no work; when it comes back its line is clear, so nothing of before sounds */
        drone_comb_glide(&comb_alone, 200 << 16, 0, 256);
        for (i = 0; i < 256u; i++)
            comb_wave[i] = 5000;
        drone_comb_run(&comb_alone, comb_wave, 256);
        ok = comb_alone.comb_gain == 0 && !comb_line_clear();
        drone_comb_glide(&comb_alone, 50 << 16, 16384, 256);
        ok &= comb_line_clear() && comb_alone.comb_delay == 50 << 16;
        for (i = 0; i < 256u; i++)
            comb_wave[i] = i ? 0 : 1000;
        drone_comb_run(&comb_alone, comb_wave, 256);
        check("the comb at 0 holds; back from 0 its line is clear and its D is the new one at once", ok && comb_wave[50] > 0 && comb_wave[49] == 0 && comb_wave[1] == 0);

        /* FEEDBACK 0: the voice is as it was, sample for sample, whatever the four others hold, and the loop does no work (its ring is never written) */
        {
            drone_controls_t bow = bowed(42);
            uint32_t plain_hash, other_hash;
            drone_init(&engine);
            plain_hash = heard(&bow, 200, DRONE_BLOCK_FRAMES, 2166136261u);
            for (k = 0; k < DRONE_LOOP_NCTL; k++)
                bow.voice[DRONE_STRING_VOICE].loop[k] = off_but[k];
            drone_init(&engine);
            other_hash = heard(&bow, 200, DRONE_BLOCK_FRAMES, 2166136261u);
            for (n = 0, ok = 1; n < DRONE_FB_RING; n++)
                ok &= bow_string(&engine)->loop.ring[n] == 0;
            check("FEEDBACK 0: the same sound to the bit, whatever COMB, COMB FREQ, CUTOFF and RESONANCE hold; the loop's ring is not written, the comb is off",
                  plain_hash == other_hash && ok && bow_string(&engine)->loop.comb_gain == 0 && bow_string(&engine)->loop.comb_gain_to == 0);
            bow.voice[DRONE_STRING_VOICE].loop[DRONE_LOOP_FEEDBACK] = 127;
            drone_init(&engine);
            check("FEEDBACK 127 through the voice's controls: the sound is another one", heard(&bow, 200, DRONE_BLOCK_FRAMES, 2166136261u) != plain_hash);
        }

        /* bounded: the loop at its tops (FEEDBACK, COMB, RESONANCE 127, a fast bow pressed hard) while COMB FREQ and CUTOFF sweep: the comb's line and the low-pass's states stay
         * inside their limits (the sound itself is bent to a full sample, so it cannot show a loop that runs away) */
        {
            uint8_t sweep[DRONE_LOOP_NCTL] = { 127, 127, 0, 0, 127 }, hard[DRONE_STRING_TUNE] = { 127, 127, 64, 51, 127, 127, 64 };
            int32_t wave[DRONE_BLOCK_FRAMES], comb_top = 0, state_top = 0, sound_top = 0;
            loop_rest();
            for (n = 0; n < 256u; n++) {
                sweep[DRONE_LOOP_COMB_FREQ] = (uint8_t)(n < 128u ? n : 255u - n);
                sweep[DRONE_LOOP_CUTOFF] = (uint8_t)(n < 128u ? 127u - n / 2u : n / 2u);
                loop_call(drone_pitch_step(n & 1u ? 30 : 54, 64), hard, sweep, wave, DRONE_BLOCK_FRAMES);
                for (i = 0; i < DRONE_COMB_LINE; i++)
                    comb_top = abs(loop_string.loop.comb[i]) > comb_top ? abs(loop_string.loop.comb[i]) : comb_top;
                for (i = 0; i < 4u; i++)
                    state_top = abs(loop_string.loop.cut[i]) > state_top ? abs(loop_string.loop.cut[i]) : state_top;
                for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
                    sound_top = abs(wave[i]) > sound_top ? abs(wave[i]) : sound_top;
            }
            printf("the loop at its tops, swept: the comb's line at %d (of %d), the low-pass's states at %d, the sound at %d\n", comb_top, DRONE_DJ_TOP, state_top, sound_top);
            check("the loop at its tops, swept: the comb's line stays within 2^18, the low-pass's states under 2^30, and it sounds",
                  comb_top <= DRONE_DJ_TOP && state_top < 1 << 30 && sound_top > 4000 && sound_top <= 32767);
        }

        /* a bow in the air adds nothing through the loop: from rest it is silence; after it bowed and lifted, the string rings out the same with FEEDBACK 127 as with none */
        {
            uint8_t air[DRONE_STRING_TUNE] = { 10, 64, 64, 51, 78, 79, 64 }, none[DRONE_LOOP_NCTL] = { 0 };
            static int32_t rang[60u * DRONE_BLOCK_FRAMES];
            int32_t wave[DRONE_BLOCK_FRAMES];
            uint32_t pass, call, step = drone_pitch_step(42, 64);
            loop_rest();
            for (call = 0, top = 0; call < 100u; call++) {
                loop_call(step, air, lit, wave, DRONE_BLOCK_FRAMES);
                for (i = 0; i < DRONE_BLOCK_FRAMES; i++)
                    top = abs(wave[i]) > top ? abs(wave[i]) : top;
            }
            check("a bow in the air from rest, FEEDBACK 127: silence", top == 0);
            for (pass = 0, same = 1; pass < 2u; pass++) {
                loop_rest();
                for (call = 0; call < 200u; call++)         /* bowed, then lifted at call 100; the loop comes on at 140, when the bow is in the air */
                    loop_call(step, call < 100u ? bowing : air, pass && call >= 140u ? lit : none, wave, DRONE_BLOCK_FRAMES);
                for (call = 0; call < 60u; call++) {
                    loop_call(step, air, pass ? lit : none, wave, DRONE_BLOCK_FRAMES);
                    for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
                        if (pass)
                            same &= wave[i] == rang[call * DRONE_BLOCK_FRAMES + i];
                        else
                            rang[call * DRONE_BLOCK_FRAMES + i] = wave[i];
                    }
                }
            }
            for (i = 0, top = 0; i < 60u * DRONE_BLOCK_FRAMES; i++)
                top = abs(rang[i]) > top ? abs(rang[i]) : top;
            check("a bow lifted off a ringing string: FEEDBACK 127 adds nothing, sample for sample", same && top > 100);
        }

        /* back from off, the loop starts clear: what it held when it went off (its ring, its comb's line, its low-pass's states) does not come back as a click. So in the
         * first piece of the call it comes back in (32 frames, what the ring held before the call) the bow pushes the string as if the loop had stayed off: the string's two
         * lines after that piece are those of a string whose loop stayed off, to the bit (its sound shows the push only a bridge's way later) */
        {
            uint8_t on[DRONE_LOOP_NCTL] = { 96, 64, 60, 60, 64 }, off[DRONE_LOOP_NCTL] = { 0, 64, 60, 60, 64 };
            static drone_string_t stayed_off;
            int32_t wave[DRONE_BLOCK_FRAMES];
            uint32_t pass, call, step = drone_pitch_step(42, 64);
            for (pass = 0; pass < 2u; pass++) {
                loop_rest();
                for (call = 0; call < 140u; call++)         /* on for 100 calls, then off for 40 */
                    loop_call(step, bowing, call < 100u ? on : off, wave, DRONE_BLOCK_FRAMES);
                loop_call(step, bowing, pass ? on : off, wave, DRONE_FB_PIECE);
                if (!pass)
                    stayed_off = loop_string;
            }
            check("the loop back on after 40 calls off: in its first piece the string is pushed as if the loop had stayed off (no stale frames, no stale low-pass)",
                  !memcmp(loop_string.neck, stayed_off.neck, sizeof stayed_off.neck) && !memcmp(loop_string.bridge, stayed_off.bridge, sizeof stayed_off.bridge)
                  && loop_string.neck_at == stayed_off.neck_at);
            loop_call(step, bowing, on, wave, DRONE_BLOCK_FRAMES);
            check("and from its second piece the loop pushes the string again", memcmp(loop_string.neck, stayed_off.neck, sizeof stayed_off.neck) != 0);
        }
    }

    /* ---- a voice's own source, RUNGLER, METAL or FORMULA (rungler.h, metal.h, formula.h): a VCO of that wave plays the engine as it is, at the VCO's pitch, with the
     * voice's four SOURCE values; one a voice, the chain's first of its kind; a second one lets the sound through; from rest when its place is new ---- */
    {
        static const uint8_t wave_of[3] = { DRONE_RUNGLER, DRONE_METAL, DRONE_FORMULA };
        static const uint8_t value[DRONE_SOURCE_NCTL] = { 31, 87, 68, 64 };       /* the four at their start (drone_source_spec) */
        static drone_voice_controls_t one;
        static int32_t wave[DRONE_BLOCK_FRAMES], want[DRONE_BLOCK_FRAMES];
        static rungler_t rungler;
        static metal_t metal;
        static metal_call_frame_t metal_call[METAL_MOST_FRAMES];
        static formula_t formula;
        int32_t lfo_now[DRONE_LFOS] = { 0 }, banked_q8[DRONE_SLOTS + 1u][DRONE_BLOCK_NPARAM], string_q8[DRONE_STRING_NCTL] = { 0 }, loop_q8[DRONE_LOOP_NCTL] = { 0 };
        uint32_t w, call, i, k, step = drone_step_q8(42 * 256), ok;
        int32_t peak;
        check("the bank reaches the four SOURCE values over their whole range, each way, in their own place before the routes",
              drone_banked_reach[DRONE_BANKED_SOURCE + 0] == 127 && drone_banked_reach[DRONE_BANKED_SOURCE + 1] == 127 && drone_banked_reach[DRONE_BANKED_SOURCE + 2] == 127
              && drone_banked_reach[DRONE_BANKED_SOURCE + 3] == 127 && DRONE_BANKED_ROUTE == DRONE_BANKED_SOURCE + DRONE_SOURCE_NCTL && DRONE_SOURCE_NCTL == 4
              && DRONE_FORMULA == DRONE_STRING + DRONE_NSOURCE && DRONE_RUNGLER == DRONE_STRING + 1 && DRONE_METAL == DRONE_STRING + 2
              && value[0] == drone_source_spec[0].start && value[1] == drone_source_spec[1].start && value[2] == drone_source_spec[2].start
              && value[3] == drone_source_spec[3].start);
        check("FORMULA's clock is FREQ's phase step times 64 (a note of 125 Hz: 8000 steps of t a second), held at the largest step the engine takes",
              drone_formula_clock(step) == step * 64u && drone_formula_clock(0x03FFFFFFu) == 0xFFFFFFC0u && drone_formula_clock(0x04000000u) == 0xFFFFFFFFu
              && drone_formula_clock(drone_step_q8(127 * 256)) == 0xFFFFFFFFu);
        memset(banked_q8, 0, sizeof banked_q8);
        for (w = 0; w < 3u; w++) {
            uint32_t pass;
            for (pass = 0; pass < 3u; pass++) {         /* the VCO alone; with a second one after it; moved to the second place */
                drone_voice_t *v = &engine.voice[0];
                drone_init(&engine);
                memset(&one, 0, sizeof one);
                one.block[pass == 2u ? 1 : 0] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = wave_of[w], .param = { 42, 64 } };
                if (pass == 1u)
                    one.block[1] = one.block[0];
                if (pass == 2u)
                    one.block[0].type = DRONE_BLOCK_FX;     /* the sound goes through it */
                if (pass == 2u) {                   /* it plays a while in the first place, then moves to the second */
                    drone_voice_controls_t first = one;
                    first.block[0] = one.block[1];
                    first.block[1].type = DRONE_BLOCK_NONE;
                    for (call = 0; call < 10u; call++)
                        drone_chain(v, 0, &first, lfo_now, wave, DRONE_BLOCK_FRAMES, 0, 0, 0, 0, banked_q8, string_q8, loop_q8, value, &engine.side[0]);
                }
                rungler_rest(&rungler);
                metal_rest(&metal);
                formula_rest(&formula);
                for (call = 0, ok = 1, peak = 0; call < 40u; call++) {
                    memset(wave, 0, sizeof wave);
                    drone_chain(v, 0, &one, lfo_now, wave, DRONE_BLOCK_FRAMES, 0, 0, 0, 0, banked_q8, string_q8, loop_q8, value, &engine.side[0]);
                    if (w == 0u)
                        rungler_render(&rungler, step, value, want, DRONE_BLOCK_FRAMES);
                    else if (w == 1u)
                        metal_render(&metal, metal_call, step, value, want, DRONE_BLOCK_FRAMES);
                    else
                        formula_render(&formula, drone_formula_clock(step), value, want, DRONE_BLOCK_FRAMES);
                    for (i = 0; i < DRONE_BLOCK_FRAMES; i++) {
                        ok &= wave[i] == want[i];
                        peak = abs(wave[i]) > peak ? abs(wave[i]) : peak;
                    }
                }
                if (!ok)
                    printf("  source %u, pass %u: not the engine's samples\n", w, pass);
                check("a RUNGLER, METAL or FORMULA VCO: the engine's own samples at its pitch and the four values, from rest; "
                      "a second one lets the sound through; moved along the chain, it starts from rest", ok && peak > 1000);
            }
            {   /* the voice's rest (it has faded out): the next time it sounds, its source starts from rest */
                drone_voice_t *v = &engine.voice[0];
                drone_init(&engine);
                memset(&one, 0, sizeof one);
                one.block[0] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = wave_of[w], .param = { 42, 64 } };
                for (call = 0; call < 20u; call++)
                    drone_chain(v, 0, &one, lfo_now, wave, DRONE_BLOCK_FRAMES, 0, 0, 0, 0, banked_q8, string_q8, loop_q8, value, &engine.side[0]);
                drone_voice_rest(v, 0);
                memset(wave, 0, sizeof wave);
                drone_chain(v, 0, &one, lfo_now, wave, DRONE_BLOCK_FRAMES, 0, 0, 0, 0, banked_q8, string_q8, loop_q8, value, &engine.side[0]);
                rungler_rest(&rungler);
                metal_rest(&metal);
                formula_rest(&formula);
                if (w == 0u)
                    rungler_render(&rungler, step, value, want, DRONE_BLOCK_FRAMES);
                else if (w == 1u)
                    metal_render(&metal, metal_call, step, value, want, DRONE_BLOCK_FRAMES);
                else
                    formula_render(&formula, drone_formula_clock(step), value, want, DRONE_BLOCK_FRAMES);
                check("after the voice's rest, its source starts from rest again", !memcmp(wave, want, sizeof wave));
            }
            {   /* through drone_render: it sounds while on, and after it is off and faded out the voice is silent */
                drone_controls_t c = plain();
                c.voice[0].block[OSC] = (drone_block_controls_t){ .type = DRONE_BLOCK_VCO, .kind = wave_of[w], .param = { 42, 64 } };
                c.voice[0].param[DRONE_FADE] = 0;      /* the fastest fade */
                c.voice[0].on = 1;
                for (k = 0; k < DRONE_SOURCE_NCTL; k++)
                    c.voice[0].source[k] = value[k];
                drone_init(&engine);
                range_ok = 1;
                render(&c, SECOND / 2u);
                for (i = 0, peak = 0; i < SECOND / 2u; i++)
                    peak = abs(mono[i]) > peak ? abs(mono[i]) : peak;
                check("through drone_render, on: it sounds, within range", peak > 100000 && range_ok);
                c.voice[0].on = 0;
                render(&c, 8u * DRONE_BLOCK_FRAMES);
                render(&c, SECOND / 4u);
                for (i = 0, peak = 0; i < SECOND / 4u; i++)
                    peak = abs(mono[i]) > peak ? abs(mono[i]) : peak;
                check("off and faded out: silent, and the voice is at rest", peak == 0 && engine.voice[0].level_q16 == 0);
            }
        }
        {   /* the four values with the bank's LFOs: as the loop's, over the knob's whole range and no further than the room */
            int32_t knob_now[KNOB_FROM_END] = { 0 }, source_q8[DRONE_SOURCE_NCTL];
            uint32_t end, j;
            for (k = 0; k < DRONE_SOURCE_NCTL; k++)
                for (end = 0; end < 2u; end++) {
                    int32_t others_ok = 1;
                    memset(&one, 0, sizeof one);
                    one.source[k] = 40;
                    cable(one.banked_mod[DRONE_BANKED_SOURCE + k], KNOB_FROM_LFO + 3, 100);
                    knob_now[KNOB_FROM_LFO + 3] = end ? 32767 : -32767;
                    drone_source_values(&one, knob_now, source_q8);
                    for (j = 0; j < DRONE_SOURCE_NCTL; j++)
                        others_ok &= j == k || source_q8[j] == 0;
                    check("a SOURCE value: a bank LFO's amount of 100 at its top goes to the top of the knob, at its bottom to the bottom; the three others stay",
                          (end ? source_q8[k] > 126 * 256 && source_q8[k] <= 127 * 256 : source_q8[k] == 0) && others_ok);
                    one.bank_low[DRONE_BANKED_SOURCE + k] = -10;
                    one.bank_high[DRONE_BANKED_SOURCE + k] = 20;
                    drone_source_values(&one, knob_now, source_q8);
                    check("a SOURCE value: a room less than the knob's: the value stops at the room's end", source_q8[k] == (end ? 60 * 256 : 30 * 256));
                    cable(one.banked_mod[DRONE_BANKED_SOURCE + k], KNOB_FROM_LFO + 3, 50);
                    one.bank_low[DRONE_BANKED_SOURCE + k] = one.bank_high[DRONE_BANKED_SOURCE + k] = 0;
                    knob_now[KNOB_FROM_LFO + 3] = 32767;
                    drone_source_values(&one, knob_now, source_q8);
                    check("and an amount of 50 at the LFO's top: half the knob's range up, 40 + 63.5", source_q8[k] > 103 * 256 && source_q8[k] < 104 * 256);
                }
        }
    }

    mute_rest_tests();
    kick_tests();
    ends_rest_tests();
    duck_tests();
    gain_tests();
    band_low_tests();
    band_high_tests();
    dj_low_tests();
    kickseq_tests();
    seq_cables_tests();
    kick_hold_tests();
    kick_tail_tests();
    kick_phase_tests();
    stop_tests();
    bank_kept_tests();
    howl_tests();
    howl_pin_tests();
    fb_cable_tests();
    fb_cable_range_tests();
    howl_invert_tests();
    howl_low_last_tests();
    env_vca_tests();
    pd_tests();
    pd_mod_tests();
    sides_policy_tests();
    sides_tests();
    cables_tests();
    env_cable_law_tests();
    env_cable_order_tests();
    sides_runner_tests();
    knob_moved_tests();
    fine_tests();
#ifndef STAGE_NO_CLOCK
    stage_tests();
#endif
    puts(failed ? "drone_test: FAILED" : "drone_test: ok");
    return failed;
}

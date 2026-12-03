/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The KICK's engine: the Kick Craft page's kick (its makeCore) playing one fixed preset, in whole numbers. Four parts:
 * the CLICK (a swept sine and a burst of noise), the BODY (a swept sine, its attack and decay, a drive), the TEXTURE (the body and a
 * grain of noise through a gate, four echoes and two all-pass loops) and the RUMBLE (the kick through a DELAY on the tempo, four echoes,
 * two low-passes, a tanh, an LFO and a gate of one bar). Each part's MOD LEVEL fades it in on the knob's lower half and moves every
 * knob of the part from marker 2 to marker 3 on its upper half: one scalar s a part, and every value is a table over s made by
 * tools/kick_values.js from the page's own functions (app/kick_values.h). tests/kick_test.c measures it against the page.
 *
 * Why it costs little: the page runs at twice the rate with floats; this runs the click and the body at the FM-1's rate, the texture
 * at 1/KICK_TEXTURE_EVERY of it and the rumble at 1/KICK_RUMBLE_EVERY (their sound is under 2 kHz and 1 kHz: the input is the mean of
 * the frames between two of their steps, the output a straight line between two steps). The envelopes and the pitches are worked out
 * once in KICK_BLOCK frames, from tables (exp, the attack curves) and straight lines between. Their times run as phases, u += rate,
 * so a MOD LEVEL that moves changes how fast they run, not where they are: no jump. Signals are Q24 (2^24 is full scale) in int32.
 * The frame loop has only 32-bit products: the long one-poles and the echoes' ways back go through kick_mul (two products, the low
 * bits kept, toward 0 so that nothing sticks at -1); the few 64-bit products are once a call, each in kick_wide (bsp/docs/CPU.md).
 *
 * What is not the page's: the line lengths are rounded to the sub-rates; the LFO starts again at each hit (the page's sequencer hits on
 * its steps, where its LFO of 16 a bar is back at its start); the levels glide over a call instead of a jump; below 40 BPM the DELAY
 * is half of 1/8 bar (or a quarter...), its room is 1/8 bar at 40 BPM. */
#ifndef KICK_H
#define KICK_H

#include <stdint.h>

#ifndef KICK_RUMBLE_EVERY
#define KICK_RUMBLE_EVERY 8u        /* the rumble runs one frame in 8 */
#endif
#ifndef KICK_TEXTURE_EVERY
#define KICK_TEXTURE_EVERY 8u       /* the texture one frame in 8: its top is 2.75 kHz. One in 4 (5.5 kHz) was a little brighter and up to 2 dB louder on a
                                     * noisy texture, at twice the texture's cost; taken by ear on the page's TEXTURE RATE (2026-12-02) */
#endif
#include "kick_values.h"

enum { KICK_CLICK, KICK_BODY, KICK_TEXTURE, KICK_RUMBLE, KICK_PARTS };
#define KICK_MOD_TOP (127 * 256)
#define KICK_NO_HIT (-1)
#define KICK_MOD_HALF 16256         /* the knob at 63.5 in 1/256: marker 2, where the fade ends and s starts */
#define KICK_BLOCK 16u              /* the envelopes and the pitches: worked out once in 16 frames, a straight line between */
#define KICK_BLOCK_SHIFT 4
#define KICK_U_ONE (1u << 24)       /* u = 1: a time is over */
#define KICK_U_TOP (1u << 30)       /* u stops at 64: every exp is 0 long before */
#define KICK_ONE 8388608            /* 1 in Q23, the envelopes' format */
#define KICK_TEXTURE_SHIFT (KICK_TEXTURE_EVERY == 1u ? 0u : KICK_TEXTURE_EVERY == 2u ? 1u : KICK_TEXTURE_EVERY == 4u ? 2u : 3u)
/* a silence that rests the kick (drone.h): its output at 0 with no voice for the longest line of the engine, the DELAY's, in frames
 * (0.75 s, 6 times the texture's lines): what kick_hush sets to 0 has nothing left in it that would come out later */
#define KICK_QUIET_FRAMES (KICK_DELAY_ROOM * KICK_RUMBLE_EVERY)
#define KICK_RUMBLE_SHIFT (KICK_RUMBLE_EVERY == 1u ? 0u : KICK_RUMBLE_EVERY == 2u ? 1u : KICK_RUMBLE_EVERY == 4u ? 2u : 3u)

typedef struct {
    uint32_t on, n;                         /* it sounds; frames since its hit */
    uint32_t hold;                          /* the GATE: frames the body's decay waits, from kick_hold */
    uint32_t phase, step;                   /* the body's sine */
    uint32_t click_phase, click_step;       /* the click's sine */
    int32_t step_move, click_step_move;     /* each step's move a frame, to the block's end */
    uint32_t u_pitch, u_decay, u_attack;    /* the body's times as phases, Q24 */
    uint32_t u_sweep, u_click_attack, u_click, u_noise, u_gate_attack, u_gate;
    int32_t level, level_move;              /* the body's envelope, Q23 */
    int32_t click, click_move;              /* the click's level (its LEVEL, 1.4, its envelope), Q23 */
    int32_t noise_level, noise_move;        /* the noise's level, Q23 */
    int32_t gate, gate_move;                /* the texture's gate, Q23 */
    uint32_t seed, grain_seed;              /* the noise's and the texture's grain's random numbers, the page's */
    int32_t noise;                          /* the noise's low-pass, Q15 */
    int32_t fade;                           /* the voice before a hit: Q23, down to 0 in 2 ms */
} kick_voice_t;

/* a value that glides to its new one over a call: now, move and to in 1/256 of the value, so that what the division leaves is under
 * 1/256; the call's end puts it on `to` exactly (a part moved to 0 is at 0, and off) */
typedef struct { int32_t now, move, to; uint32_t count; } kick_glide_t;

typedef struct {
    kick_voice_t voice[2];                  /* [0] the hit now, [1] the hit before, fading */
    /* each call's values, from the tables at s */
    uint32_t body_note, click_note;
    int32_t body_oct, body_snap, click_oct, click_snap, noise_gain, noise_a;
    uint32_t depth16, decay16, attack16, sweep16, click_attack16, click16, gate_attack16, gate16, click_from, life;
    uint32_t body_row, texture_row;
    int32_t body_row_part, texture_row_part, open, low_a, high_a, texture_back[4];
    int32_t dark_a, rumble_back[4], echo_back, echo_mix, lfo_level;
    uint32_t lfo_from, rise_rate, late_length, delay_length, length, length7, open_scale, lfo_step;
    kick_glide_t body_level, click_level, g1, g2;                       /* a frame */
    kick_glide_t texture_level, texture_noise, texture_reverb, texture_low;      /* a texture step */
    kick_glide_t rumble_level, grit, rumble_reverb;                     /* a rumble step */
    /* the low cuts of the body and of the click, Q24: three stages each, and what came in the frame before */
    int32_t cut_y[6], cut_x[2];
    /* the sub-rates: what goes in (sums of frames), what comes out (a line between two steps) */
    uint32_t tick;
    int32_t texture_sum, grain_sum, rumble_sum, texture_out, texture_move, rumble_out, rumble_move;
    /* the texture */
    uint32_t texture_on, texture_at[4], pass_at[2];
    int32_t texture_gate, tex1, tex2, texture_damp[4], low1, low2, high1, high2;
    int32_t texture_line[KICK_TEXTURE_ROOM], pass_line[KICK_PASS_ROOM];
    /* the rumble */
    uint32_t rumble_on, rumble_quiet, rumble_at[4], delay_at, late_at, late_now, lfo_phase, since, since_on, u_rise;
    int32_t rumble_damp[4], dark1, dark2, dark_now, lfo_gain, rumble_gain;
    int32_t rumble_line[KICK_RUMBLE_ROOM], late_line[KICK_LATE_ROOM];
    int16_t delay_line[KICK_DELAY_ROOM];      /* Q13, the one long line: 16 bits */
    uint32_t fresh;                           /* 1 from rest: the first call takes its values with no glide */
    uint32_t hold_next;                       /* the GATE of the next hit, in frames (kick_hold) */
} kick_t;

/* the device has no C library here: plain loops clear the state */
static void kick_zero(void *at, uint32_t bytes)
{
    unsigned char *p = (unsigned char *)at;
    while (bytes--) *p++ = 0u;
}
static void kick_zero_words(int32_t *at, uint32_t count)
{
    while (count--) *at++ = 0;
}

static void kick_glide_to(kick_glide_t *g, int32_t to, uint32_t count, uint32_t fresh)
{
    g->to = to * 256;
    g->count = fresh ? 0u : count;
    if (fresh) g->now = g->to;
    g->move = g->count ? (g->to - g->now) / (int32_t)count : 0;
}
static void kick_glide_end(kick_glide_t *g)      /* at the call's end: on its target (a call with no step of it leaves it for the next) */
{
    if (g->count) g->now = g->to;
}
static int32_t kick_now(const kick_glide_t *g) { return g->now >> 8; }

/* v / 2^bits toward 0 with no divide (the compiler makes a divide of `/` at -Os): in a loop that feeds itself, a shift alone would
 * round down and leave -1 for ever */
static int32_t kick_down(int32_t v, uint32_t bits)
{
    return bits ? (v + (int32_t)((uint32_t)(v >> 31) >> (32u - bits))) >> bits : v;
}

/* a * b in 64 bits, alone in a function of its own (not inlined): a 64-bit multiply among 16-bit loads now and then leaves a
 * register one bit off on the FM-1 (bsp/docs/CPU.md). Only once a call, never in the frame loop */
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static int64_t kick_wide(int32_t a, int32_t b)
{
    return (int64_t)a * b;
}

/* v * c / 2^15 for |v| < 2^30 and 0 <= c <= 32768, toward 0: two products under 2^31, the low 15 bits of v kept */
static int32_t kick_mul(int32_t v, int32_t c)
{
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    int32_t r = (int32_t)((u >> 15) * (uint32_t)c + (((u & 32767u) * (uint32_t)c) >> 15));
    return v < 0 ? -r : r;
}

/* v * c / 2^15 for a small c (under 512), toward 0: one product; the low 9 bits of v are lost, under 2^-15 of full scale */
static int32_t kick_small(int32_t v, int32_t c)
{
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    int32_t r = (int32_t)(((u >> 9) * (uint32_t)c) >> 6);
    return v < 0 ? -r : r;
}

/* a table over s at s (Q16, 0 .. 65536), a straight line between its points */
static int32_t kick_at(const int32_t *t, uint32_t s)
{
    uint32_t i = s >> 10, part = s & 1023u;
    if (i >= KICK_S_POINTS - 1u) {
        i = KICK_S_POINTS - 2u;
        part = 1024u;
    }
    return t[i] + (int32_t)(kick_wide(t[i + 1u] - t[i], (int32_t)part) >> 10);
}
static uint32_t kick_at_u(const uint32_t *t, uint32_t s)
{
    uint32_t i = s >> 10, part = s & 1023u;
    if (i >= KICK_S_POINTS - 1u) {
        i = KICK_S_POINTS - 2u;
        part = 1024u;
    }
    return t[i] + (uint32_t)(int32_t)(kick_wide((int32_t)(t[i + 1u] - t[i]), (int32_t)part) >> 10);
}

static int32_t kick_sin(uint32_t phase)       /* sin(2 pi phase / 2^32), Q15 */
{
    uint32_t i = phase >> 23;
    int32_t a = kick_sine[i];
    return a + (((kick_sine[i + 1u] - a) * (int32_t)((phase >> 7) & 65535u)) >> 16);
}

static int32_t kick_tanh_of(int32_t v)        /* tanh of a Q15 value, Q15 */
{
    uint32_t u = (uint32_t)(v < 0 ? -v : v), i = u >> 9;
    int32_t r = i >= 384u ? 32767 : kick_tanh[i] + (((kick_tanh[i + 1u] - kick_tanh[i]) * (int32_t)(u & 511u)) >> 9);
    return v < 0 ? -r : r;
}

static int32_t kick_soft_of(int32_t v)        /* tanh(0.7 v) of a Q24 value, Q15: the mix's soft top */
{
    uint32_t u = (uint32_t)(v < 0 ? -v : v), i = u >> 18;
    int32_t r = i >= 640u ? 32767 : kick_soft[i] + (((kick_soft[i + 1u] - kick_soft[i]) * (int32_t)((u >> 9) & 511u)) >> 9);
    return v < 0 ? -r : r;
}

static int32_t kick_exp_of(uint32_t u)        /* exp(-u) of a Q24 u, Q30 */
{
    uint32_t i = u >> 19;
    if (i >= 512u) return 0;
    return kick_exp[i] - kick_mul(kick_exp[i] - kick_exp[i + 1u], (int32_t)((u >> 4) & 32767u));
}

static int32_t kick_rise(uint32_t u)          /* the page's rise(): (1 - exp(-5 u)) / 0.9933 for u < 1, Q15 */
{
    return (int32_t)((uint32_t)((KICK_ONE * 128 - kick_exp_of(u * 5u)) >> 15) * 32989u >> 15);
}

/* the page's fallAt(u, snap): (1 - snap) (1 - u)^2 (1 + 2u) for u < 1, plus snap exp(-5u); u Q24, snap and the result Q15 */
static uint32_t kick_fall(uint32_t u, int32_t snap)
{
    uint32_t round = 0u, sharp = 0u;
    if (u < KICK_U_ONE) {
        uint32_t w = 32768u - (u >> 9), w2 = (w * w) >> 15;
        round = (w2 * (32768u + 2u * (u >> 9))) >> 15;
    }
    if (u < (16u << 24) / 5u) sharp = (uint32_t)kick_exp_of(u * 5u) >> 15;
    return ((32768u - (uint32_t)snap) * round + (uint32_t)snap * sharp) >> 15;
}

/* a note's step raised by oct (Q12 octaves) times fall (Q15): note 2^(oct fall) */
static uint32_t kick_pitch(uint32_t note, int32_t oct, uint32_t fall)
{
    uint32_t e = ((uint32_t)oct * fall) >> 15, whole = e >> 12, j = (e & 4095u) >> 6, r = e & 63u;
    uint32_t m = (uint32_t)kick_exp2[j] + ((uint32_t)(kick_exp2[j + 1u] - kick_exp2[j]) * r >> 6);
    uint32_t step = (note >> 14) * m + (((note & 16383u) * m) >> 14);
    return whole >= 31u || step > (0x7fffffffu >> whole) ? 0x7fffffffu : step << whole;
}

/* an attack curve of the grid at u (Q24, under 1), between its rows for s */
static int32_t kick_bent(const int16_t grid[][KICK_BENT_COLS], uint32_t row, int32_t row_part, uint32_t u)
{
    uint32_t c = u >> 18;
    int32_t f = (int32_t)((u >> 3) & 32767u), a = grid[row][c] + (((grid[row][c + 1u] - grid[row][c]) * f) >> 15);
    if (row_part) {
        int32_t b = grid[row + 1u][c] + (((grid[row + 1u][c + 1u] - grid[row + 1u][c]) * f) >> 15);
        a += ((b - a) * row_part) >> 12;
    }
    return a;
}

static uint32_t kick_run(uint32_t u, uint32_t rate16)      /* a phase on by one block, stopped at KICK_U_TOP */
{
    u += rate16;
    return u > KICK_U_TOP ? KICK_U_TOP : u;
}

/* a voice's envelopes and pitches at its phases now: the body's level, the click's and the noise's level, the gate (all Q23), and
 * the two steps */
static void kick_voice_values(const kick_t *kick, const kick_voice_t *v, int32_t *level, int32_t *click, int32_t *noise, int32_t *gate,
    uint32_t *step, uint32_t *click_step)
{
    int32_t attack = v->u_attack < KICK_U_ONE ? kick_bent(kick_body_bent, kick->body_row, kick->body_row_part, v->u_attack) : 32768;
    int32_t env, open, amount = kick_now(&kick->click_level);
    *level = ((kick_exp_of(v->u_decay) >> 15) * attack) >> 7;
    *step = kick_pitch(kick->body_note, kick->body_oct, kick_fall(v->u_pitch, kick->body_snap));
    *click_step = kick_pitch(kick->click_note, kick->click_oct, kick_fall(v->u_sweep, kick->click_snap));
    if (kick->click_attack16 && v->u_click_attack < KICK_U_ONE) env = kick_rise(v->u_click_attack);      /* ATTACK, then SNAP */
    else env = kick_exp_of(v->u_click > kick->click_from ? v->u_click - kick->click_from : 0u) >> 15;
    *click = ((((amount * env) >> 15) * 45875) >> 15) * 256;      /* 1.4 in Q15 */
    *noise = (int32_t)(((uint32_t)((amount * kick->noise_gain) >> 12) * (uint32_t)(kick_exp_of(v->u_noise) >> 15)) >> 15) * 256;
    open = v->u_gate < KICK_U_ONE ? kick_bent(kick_texture_bent, kick->texture_row, kick->texture_row_part, v->u_gate) : 0;
    if (kick->gate_attack16 && v->u_gate_attack < KICK_U_ONE) open = (open * kick_rise(v->u_gate_attack)) >> 15;
    *gate = open * 256;
}

/* on by one block: the phases run, and each value moves a frame toward the block's end */
static void kick_voice_ahead(const kick_t *kick, kick_voice_t *v)
{
    int32_t level, click, noise, gate;
    uint32_t step, click_step;
    v->u_pitch = kick_run(v->u_pitch, kick->depth16);
    if (v->n >= v->hold) v->u_decay = kick_run(v->u_decay, kick->decay16);      /* the GATE: the body holds first */
    v->u_attack = kick_run(v->u_attack, kick->attack16);
    v->u_sweep = kick_run(v->u_sweep, kick->sweep16);
    v->u_click_attack = kick_run(v->u_click_attack, kick->click_attack16);
    v->u_click = kick_run(v->u_click, kick->click16);
    v->u_noise = kick_run(v->u_noise, (KICK_NOISE_RATE * KICK_BLOCK));
    v->u_gate_attack = kick_run(v->u_gate_attack, kick->gate_attack16);
    v->u_gate = kick_run(v->u_gate, kick->gate16);
    kick_voice_values(kick, v, &level, &click, &noise, &gate, &step, &click_step);
    v->level_move = kick_down(level - v->level, KICK_BLOCK_SHIFT);
    v->click_move = kick_down(click - v->click, KICK_BLOCK_SHIFT);
    v->noise_move = kick_down(noise - v->noise_level, KICK_BLOCK_SHIFT);
    v->gate_move = kick_down(gate - v->gate, KICK_BLOCK_SHIFT);
    v->step_move = kick_down((int32_t)(step - v->step), KICK_BLOCK_SHIFT);
    v->click_step_move = kick_down((int32_t)(click_step - v->click_step), KICK_BLOCK_SHIFT);
}

/* a hit: the voice before fades out, a new one starts; the rumble's gate and its LFO start again */
static void kick_hit(kick_t *kick)
{
    kick_voice_t *v = &kick->voice[0];
    if (v->on) {
        kick->voice[1] = *v;
        kick->voice[1].fade = KICK_ONE;
    }
    kick_zero(v, sizeof *v);
    v->on = 1u;
    v->hold = kick->hold_next;      /* the GATE is this hit's only */
    kick->hold_next = 0u;
    v->phase = KICK_BODY_PHASE;
    v->seed = 22222u;
    v->grain_seed = 77777u;
    kick_voice_values(kick, v, &v->level, &v->click, &v->noise_level, &v->gate, &v->step, &v->click_step);
    kick_voice_ahead(kick, v);
    kick->since = 0u;
    kick->since_on = 1u;
    kick->u_rise = 0u;
    kick->lfo_phase = 0u;
}

/* one frame of a voice: the body after its drive (b) and the click with its noise (c), Q15, and the texture's grain */
static void kick_voice_frame(const kick_t *kick, kick_voice_t *v, int32_t *b, int32_t *c, int32_t *grain)
{
    int32_t x, drive;
    if (v->n && (v->n & (KICK_BLOCK - 1u)) == 0u) kick_voice_ahead(kick, v);
    x = (kick_sin(v->phase) * (v->level >> 8)) >> 15;
    drive = (kick_tanh_of((x * kick_now(&kick->g1)) >> 12) * kick_now(&kick->g2)) >> 12;      /* a soft top, then the fold sin(pi / 2 v) */
    *b = kick_sin((uint32_t)drive << 15);
    v->phase += v->step;
    v->step += (uint32_t)v->step_move;
    v->level += v->level_move;
    *c = 0;
    if (v->click | v->click_move) *c = (kick_sin(v->click_phase) * (v->click >> 8)) >> 15;
    v->click_phase += v->click_step;
    v->click_step += (uint32_t)v->click_step_move;
    v->click += v->click_move;
    if (v->noise_level | v->noise_move) {
        int32_t white;
        v->seed = v->seed * 1664525u + 1013904223u;
        white = (int32_t)(v->seed >> 16) - 32768;
        v->noise += ((white - v->noise) * kick->noise_a) >> 14;
        *c += (v->noise * (v->noise_level >> 9)) >> 14;
        v->noise_level += v->noise_move;
    }
    v->grain_seed = v->grain_seed * 1664525u + 1013904223u;
    *grain = (int32_t)(v->grain_seed >> 16) - 32768;
    v->gate += v->gate_move;
    v->n++;
}

/* three 30 Hz low cuts in a row, Q24: y = keep (y + x - x before). What came into a stage the frame before is the stage before's y
 * then, so only the first stage keeps its x before: no loop, two stores fewer. With the same x in and each stage under 512, nothing
 * moves (kick_small takes nothing of it): the click's cuts, at rest between two clicks, cost a test */
static int32_t kick_cut3(int32_t *y, int32_t *x_was, int32_t x)
{
    int32_t was0 = y[0], was1 = y[1], w = was0 + x - *x_was;
    if (x == *x_was && (uint32_t)was0 + 511u < 1023u && (uint32_t)was1 + 511u < 1023u && (uint32_t)y[2] + 511u < 1023u) return y[2];
    *x_was = x;
    y[0] = w - kick_small(w, KICK_HP_A);
    w = was1 + y[0] - was0;
    y[1] = w - kick_small(w, KICK_HP_A);
    w = y[2] + y[1] - was1;
    y[2] = w - kick_small(w, KICK_HP_A);
    return y[2];
}


/* a part's s (Q16) and fade (Q15) from its MOD LEVEL */
static void kick_mod_split(int32_t mod, uint32_t *s, int32_t *fade)
{
    uint32_t m = (uint32_t)(mod < 0 ? 0 : mod > KICK_MOD_TOP ? KICK_MOD_TOP : mod);
    if (m <= KICK_MOD_HALF) {
        *s = 0u;
        *fade = (int32_t)((m * 33026u) >> 14);      /* 2^15 / 16256 in 1/2^14 */
        if (*fade > 32768) *fade = 32768;
    } else {
        *s = ((m - KICK_MOD_HALF) * 33026u) >> 13;
        if (*s > 65536u) *s = 65536u;
        *fade = 32768;
    }
}

static int32_t kick_level_at(uint32_t part, uint32_t s, int32_t fade)
{
    int32_t top = kick_at(kick_level[part], s), from = kick_level_from[part];
    return from + (int32_t)(kick_wide(top - from, fade) >> 15);
}

static void kick_rows(uint32_t s, uint32_t *row, int32_t *part)
{
    *row = s >> 12;
    *part = (int32_t)(s & 4095u);
    if (*row >= KICK_BENT_ROWS - 1u) {
        *row = KICK_BENT_ROWS - 1u;
        *part = 0;
    }
}

static void kick_texture_clear(kick_t *kick)
{
    kick_zero_words(kick->texture_line, KICK_TEXTURE_ROOM);
    kick_zero_words(kick->pass_line, KICK_PASS_ROOM);
    kick_zero_words(kick->texture_damp, 4u);
    kick->texture_gate = kick->tex1 = kick->tex2 = kick->low1 = kick->low2 = kick->high1 = kick->high2 = 0;
}

static void kick_rumble_clear(kick_t *kick)
{
    kick_zero_words(kick->rumble_line, KICK_RUMBLE_ROOM);
    kick_zero_words(kick->late_line, KICK_LATE_ROOM);
    kick_zero(kick->delay_line, sizeof kick->delay_line);
    kick_zero_words(kick->rumble_damp, 4u);
    kick->dark1 = kick->dark2 = 0;
}

/* each call: every value at the MOD LEVELs and the tempo; the levels and gains glide over the call */
static void kick_take(kick_t *kick, const int32_t mod_q8[KICK_PARTS], uint32_t tempo, uint32_t frames)
{
    uint32_t s[KICK_PARTS], k, texture_steps, rumble_steps, fresh = kick->fresh, life, halves = 0u;
    int32_t fade[KICK_PARTS], level[KICK_PARTS];
    for (k = 0u; k < KICK_PARTS; k++) {
        kick_mod_split(mod_q8[k], &s[k], &fade[k]);
        level[k] = kick_level_at(k, s[k], fade[k]);
    }
    /* the body */
    kick->body_note = kick_at_u(kick_body_note, s[KICK_BODY]);
    kick->body_oct = kick_at(kick_body_oct, s[KICK_BODY]);
    kick->body_snap = kick_at(kick_body_snap, s[KICK_BODY]);
    kick->depth16 = kick_at_u(kick_body_depth_rate, s[KICK_BODY]) * KICK_BLOCK;
    kick->decay16 = kick_at_u(kick_body_decay_rate, s[KICK_BODY]) * KICK_BLOCK;
    kick->attack16 = kick_at_u(kick_body_attack_rate, s[KICK_BODY]) * KICK_BLOCK;
    kick_rows(s[KICK_BODY], &kick->body_row, &kick->body_row_part);
    /* the click */
    kick->click_note = kick_at_u(kick_click_step, s[KICK_CLICK]);
    kick->click_oct = kick_at(kick_click_oct, s[KICK_CLICK]);
    kick->click_snap = kick_at(kick_click_snap, s[KICK_CLICK]);
    kick->sweep16 = kick_at_u(kick_click_sweep_rate, s[KICK_CLICK]) * KICK_BLOCK;
    kick->click_attack16 = kick_at_u(kick_click_attack_rate, s[KICK_CLICK]) * KICK_BLOCK;
    kick->click16 = kick_at_u(kick_click_decay_rate, s[KICK_CLICK]) * KICK_BLOCK;
    kick->click_from = kick_at_u(kick_click_decay_from, s[KICK_CLICK]);
    kick->noise_gain = kick_at(kick_click_noise_gain, s[KICK_CLICK]);
    kick->noise_a = kick_at(kick_click_noise_a, s[KICK_CLICK]);
    /* the texture */
    kick->gate_attack16 = kick_at_u(kick_texture_attack_rate, s[KICK_TEXTURE]) * KICK_BLOCK;
    kick->gate16 = kick_at_u(kick_texture_decay_rate, s[KICK_TEXTURE]) * KICK_BLOCK;
    kick_rows(s[KICK_TEXTURE], &kick->texture_row, &kick->texture_row_part);
    kick->open = kick_at(kick_texture_open, s[KICK_TEXTURE]);
    kick->low_a = kick_at(kick_texture_low_a, s[KICK_TEXTURE]);
    kick->high_a = kick_at(kick_texture_high_a, s[KICK_TEXTURE]);
    for (k = 0u; k < 4u; k++) kick->texture_back[k] = kick_at(kick_texture_back[k], s[KICK_TEXTURE]);
    /* the rumble */
    kick->dark_a = kick_at(kick_rumble_dark_a, s[KICK_RUMBLE]);
    for (k = 0u; k < 4u; k++) kick->rumble_back[k] = kick_at(kick_rumble_back[k], s[KICK_RUMBLE]);
    kick->echo_back = kick_at(kick_rumble_echo_back, s[KICK_RUMBLE]);
    kick->echo_mix = kick_at(kick_rumble_echo_mix, s[KICK_RUMBLE]);
    kick->lfo_level = kick_at(kick_rumble_lfo_level, s[KICK_RUMBLE]);
    kick->lfo_from = kick_at_u(kick_rumble_lfo_from, s[KICK_RUMBLE]);
    kick->rise_rate = kick_at_u(kick_rumble_attack_rate, s[KICK_RUMBLE]);
    kick->late_length = (uint32_t)(kick_wide(kick_at(kick_rumble_phase, s[KICK_RUMBLE]), kick_at(kick_body_period, s[KICK_BODY])) >> 20);
    if (kick->late_length > KICK_LATE_ROOM - 1u) kick->late_length = KICK_LATE_ROOM - 1u;
    if (fresh) kick->late_now = kick->late_length;
    /* the tempo: the DELAY (halved until its room holds it), LENGTH and its last 30 %, the LFO's step */
    tempo = tempo < 10u ? 10u : tempo > 300u ? 300u : tempo;
    while ((KICK_DELAY_BEATS >> halves) / (tempo * 16u) >= KICK_DELAY_ROOM) halves++;
    kick->delay_length = ((KICK_DELAY_BEATS >> halves) + tempo * 8u) / (tempo * 16u);
    kick->length = (KICK_LENGTH_BEATS + tempo / 2u) / tempo;
    kick->length7 = kick->length / 10u * 7u + kick->length % 10u * 7u / 10u;
    kick->open_scale = 0x80000000u / (kick->length - kick->length7);
    kick->lfo_step = (KICK_LFO_BEATS * tempo) >> 8;
    /* a voice lives as long as its longest part */
    life = kick_at_u(kick_body_life, s[KICK_BODY]);
    k = kick_at_u(kick_click_life, s[KICK_CLICK]);
    life = k > life ? k : life;
    k = level[KICK_TEXTURE] ? kick_at_u(kick_texture_life, s[KICK_TEXTURE]) : 0u;
    kick->life = (k > life ? k : life) + KICK_LIFE_MORE;
    /* the glides: a frame, or a step of the texture or of the rumble in this call */
    texture_steps = ((kick->tick & (KICK_TEXTURE_EVERY - 1u)) + frames) >> KICK_TEXTURE_SHIFT;
    rumble_steps = ((kick->tick & (KICK_RUMBLE_EVERY - 1u)) + frames) >> KICK_RUMBLE_SHIFT;
    kick_glide_to(&kick->body_level, level[KICK_BODY], frames, fresh);
    kick_glide_to(&kick->click_level, level[KICK_CLICK], frames, fresh);
    kick_glide_to(&kick->g1, kick_at(kick_body_g1, s[KICK_BODY]), frames, fresh);
    kick_glide_to(&kick->g2, kick_at(kick_body_g2, s[KICK_BODY]), frames, fresh);
    kick_glide_to(&kick->texture_level, level[KICK_TEXTURE], texture_steps, fresh);
    kick_glide_to(&kick->texture_noise, kick_at(kick_texture_noise, s[KICK_TEXTURE]), texture_steps, fresh);
    kick_glide_to(&kick->texture_reverb, kick_at(kick_texture_reverb, s[KICK_TEXTURE]), texture_steps, fresh);
    kick_glide_to(&kick->texture_low, kick_at(kick_texture_low_on, s[KICK_TEXTURE]), texture_steps, fresh);
    kick_glide_to(&kick->rumble_level, (int32_t)(kick_wide(level[KICK_RUMBLE], kick_at(kick_rumble_grit_scale, s[KICK_RUMBLE])) >> 15), rumble_steps, fresh);
    kick_glide_to(&kick->grit, kick_at(kick_rumble_grit, s[KICK_RUMBLE]), rumble_steps, fresh);
    kick_glide_to(&kick->rumble_reverb, kick_at(kick_rumble_reverb, s[KICK_RUMBLE]), rumble_steps, fresh);
    if (fresh) kick->dark_now = kick->dark_a * 256;
    /* a part at 0 that has glided to 0: off, and nothing of it rings when it comes back (the page clears it too) */
    if (!level[KICK_TEXTURE] && !kick->texture_level.now) {
        if (kick->texture_on) kick_texture_clear(kick);
        kick->texture_on = 0u;
    } else
        kick->texture_on = 1u;
    if (!level[KICK_RUMBLE] && !kick->rumble_level.now && kick->rumble_quiet >= KICK_LATE_ROOM) {      /* PHASE's line has let out its last */
        if (kick->rumble_on) kick_rumble_clear(kick);
        kick->rumble_on = 0u;
    } else
        kick->rumble_on = 1u;
    kick->fresh = 0u;
}

/* one step of the texture, from the mean of its frames: the gate (a low-pass and a level in one), four echoes, two all-pass loops,
 * LOW CUT, HIGH CUT, its level */
static void kick_texture_step(kick_t *kick)
{
    int32_t b = kick->texture_sum >> KICK_TEXTURE_SHIFT, grain = (kick->grain_sum * 512) >> KICK_TEXTURE_SHIFT, x = 0;
    kick->texture_sum = kick->grain_sum = 0;
    if (kick->texture_on) {
        int32_t in = b + kick_mul(grain, kick_now(&kick->texture_noise)) * 4, gate = kick->voice[0].on ? kick->voice[0].gate : 0, oct, a, gated, sum = 0;
        uint32_t k, i, at = 0u;
        kick->texture_gate += kick_mul(gate - kick->texture_gate, KICK_TEXTURE_SMOOTH);
        oct = ((kick->texture_gate >> 8) * kick->open) >> 15;      /* closed: 30 Hz; open: OPEN, as 30 Hz OPEN^gate */
        i = (uint32_t)oct >> 8;
        a = i >= 144u ? kick_texture_keep[144] : kick_texture_keep[i] + (((kick_texture_keep[i + 1u] - kick_texture_keep[i]) * (oct & 255)) >> 8);
        kick->tex1 += kick_mul(in - kick->tex1, a);
        kick->tex2 += kick_mul(kick->tex1 - kick->tex2, a);
        gated = kick_mul(kick->tex2, kick->texture_gate >> 8);
        for (k = 0u; k < 4u; k++) {
            int32_t *line = kick->texture_line + at, was = line[kick->texture_at[k]];
            kick->texture_damp[k] += kick_mul(was - kick->texture_damp[k], KICK_TEXTURE_DAMP);
            line[kick->texture_at[k]] = kick_down(gated, 2u) + kick_mul(kick->texture_damp[k], kick->texture_back[k]);
            kick->texture_at[k] = kick->texture_at[k] + 1u == kick_texture_lines[k] ? 0u : kick->texture_at[k] + 1u;
            sum += k & 1u ? -was : was;      /* one echo in two upside down, as the page */
            at += kick_texture_lines[k];
        }
        for (k = 0u, at = 0u; k < 2u; k++) {
            int32_t *line = kick->pass_line + at, was = line[kick->pass_at[k]], into = sum + kick_down(was, 1u);
            line[kick->pass_at[k]] = into;
            sum = was - kick_down(into, 1u);
            kick->pass_at[k] = kick->pass_at[k] + 1u == kick_pass_lines[k] ? 0u : kick->pass_at[k] + 1u;
            at += kick_pass_lines[k];
        }
        x = gated + kick_mul(sum, kick_now(&kick->texture_reverb));
        {      /* LOW CUT runs always; its share glides, so that turning it on or off is no step */
            int32_t cut;
            kick->low1 += kick_mul(x - kick->low1, kick->low_a);
            cut = x - kick->low1;
            kick->low2 += kick_mul(cut - kick->low2, kick->low_a);
            cut -= kick->low2;
            x += kick_mul(cut - x, kick_now(&kick->texture_low));
        }
        kick->high1 += kick_mul(x - kick->high1, kick->high_a);
        kick->high2 += kick_mul(kick->high1 - kick->high2, kick->high_a);
        x = kick_mul(kick->high2, kick_now(&kick->texture_level));
    }
    kick->texture_level.now += kick->texture_level.move;
    kick->texture_noise.now += kick->texture_noise.move;
    kick->texture_reverb.now += kick->texture_reverb.move;
    kick->texture_low.now += kick->texture_low.move;
    kick->texture_move = kick_down(x - kick->texture_out, KICK_TEXTURE_SHIFT);
}

/* one step of the rumble, from the mean of its frames: the LFO, the DELAY, four echoes, REVERB, DARK, the gate of ATTACK and LENGTH,
 * GRIT, its level, PHASE */
static void kick_rumble_step(kick_t *kick)
{
    int32_t in = kick->rumble_sum >> KICK_RUMBLE_SHIFT, r = 0;
    kick->rumble_sum = 0;
    if (kick->rumble_on) {
        int32_t wave = kick_sin(kick->lfo_phase + kick->lfo_from), feed = in, sum = 0, y;
        uint32_t k, at = 0u, to;
        kick->lfo_phase += kick->lfo_step;
        to = 32768u - (((uint32_t)kick->lfo_level * (uint32_t)(32768 - wave)) >> 16);      /* 1 - LFO LEVEL (0.5 - 0.5 wave) */
        kick->lfo_gain += kick_mul((int32_t)to * 256 - kick->lfo_gain, KICK_RUMBLE_SMOOTH);
        kick->dark_now += kick_mul(kick->dark_a * 256 - kick->dark_now, KICK_RUMBLE_SMOOTH);
        if (kick->echo_mix) {      /* DELAY: repeats of the kick before the reverb */
            uint32_t back = kick->delay_at >= kick->delay_length ? kick->delay_at - kick->delay_length : kick->delay_at + KICK_DELAY_ROOM - kick->delay_length;
            int32_t heard = kick->delay_line[back] * 2048, keep = kick_down(in + kick_mul(heard, kick->echo_back), 11u);
            kick->delay_line[kick->delay_at] = (int16_t)(keep > 32767 ? 32767 : keep < -32767 ? -32767 : keep);
            kick->delay_at = kick->delay_at + 1u == KICK_DELAY_ROOM ? 0u : kick->delay_at + 1u;
            feed = in + kick_mul(heard, kick->echo_mix);
        }
        for (k = 0u; k < 4u; k++) {
            int32_t *line = kick->rumble_line + at, was = line[kick->rumble_at[k]];
            kick->rumble_damp[k] += kick_mul(was - kick->rumble_damp[k], KICK_RUMBLE_DAMP);
            line[kick->rumble_at[k]] = kick_down(feed, 1u) + kick_mul(kick->rumble_damp[k], kick->rumble_back[k]);
            kick->rumble_at[k] = kick->rumble_at[k] + 1u == kick_rumble_lines[k] ? 0u : kick->rumble_at[k] + 1u;
            sum += k & 1u ? -was : was;
            at += kick_rumble_lines[k];
        }
        sum = feed + kick_mul(sum - feed, kick_now(&kick->rumble_reverb));
        kick->dark1 += kick_mul(sum - kick->dark1, kick->dark_now >> 8);
        kick->dark2 += kick_mul(kick->dark1 - kick->dark2, kick->dark_now >> 8);
        if (kick->since_on) {      /* up in its ATTACK, closed at LENGTH: its last 30 % is the way down */
            uint32_t open = kick->since >= kick->length ? 0u : kick->since > kick->length7 ? ((kick->length - kick->since) * kick->open_scale) >> 16 : 32768u;
            uint32_t rise = kick->u_rise < KICK_U_ONE ? (uint32_t)kick_rise(kick->u_rise) : 32768u;
            int32_t want = (int32_t)((rise * ((open * open) >> 15)) >> 15);
            kick->rumble_gain += kick_mul(want * 256 - kick->rumble_gain, KICK_RUMBLE_SMOOTH);
            kick->u_rise = kick->u_rise + kick->rise_rate > KICK_U_TOP ? KICK_U_TOP : kick->u_rise + kick->rise_rate;
            if (kick->since < 0xffffffffu) kick->since++;
        }
        y = kick_tanh_of((kick_mul(kick->dark2, kick_now(&kick->grit)) * 16) >> 9) * 512;      /* tanh(dark GRIT) */
        y = kick_mul(kick_mul(kick_mul(y, kick->rumble_gain >> 8), kick->lfo_gain >> 8), kick_now(&kick->rumble_level)) * 2;
        kick->late_line[kick->late_at] = y;
        kick->late_now += kick->late_now < kick->late_length ? 1u : kick->late_now > kick->late_length ? 0xffffffffu : 0u;      /* PHASE moves one step a step: its read point never jumps */
        r = kick->late_line[kick->late_at >= kick->late_now ? kick->late_at - kick->late_now : kick->late_at + KICK_LATE_ROOM - kick->late_now];
        kick->late_at = kick->late_at + 1u == KICK_LATE_ROOM ? 0u : kick->late_at + 1u;
    }
    kick->rumble_quiet = kick->rumble_level.now || kick->rumble_level.move ? 0u : kick->rumble_quiet < KICK_LATE_ROOM ? kick->rumble_quiet + 1u : KICK_LATE_ROOM;
    kick->rumble_level.now += kick->rumble_level.move;
    kick->grit.now += kick->grit.move;
    kick->rumble_reverb.now += kick->rumble_reverb.move;
    kick->rumble_move = kick_down(r - kick->rumble_out, KICK_RUMBLE_SHIFT);
}

/* no sound, nothing rings */
static void kick_rest(kick_t *kick)
{
    kick_zero(kick, sizeof *kick);
    kick->rumble_gain = KICK_ONE;      /* the page's rumbleGain starts at 1 */
    kick->lfo_gain = KICK_ONE;
    kick->fresh = 1u;
}

static void kick_glides_end(kick_t *kick)
{
    kick_glide_end(&kick->body_level);
    kick_glide_end(&kick->click_level);
    kick_glide_end(&kick->g1);
    kick_glide_end(&kick->g2);
    kick_glide_end(&kick->texture_level);
    kick_glide_end(&kick->texture_noise);
    kick_glide_end(&kick->texture_reverb);
    kick_glide_end(&kick->texture_low);
    kick_glide_end(&kick->rumble_level);
    kick_glide_end(&kick->grit);
    kick_glide_end(&kick->rumble_reverb);
}

/* The GATE: the next hit's body holds for `frames` frames before its DECAY runs: its level stays where its ATTACK and the first block of
 * its DECAY leave it, then it falls with its own DECAY, as with no gate but so much later; its pitch, the click and the texture's gate run
 * as ever, and the voice lives so much longer. It is the next hit's only: a hit takes it, and the one after has none unless it is set
 * again. 0, and after kick_rest: the kick with no gate, to the sample */
static void kick_hold(kick_t *kick, uint32_t frames)
{
    kick->hold_next = frames;
}

/* `frames` samples (at most 256) of the kick, mono, WRITTEN to out: 16-bit full scale held in int32, never past -32767 .. 32767.
 * mod_q8: the four parts' MOD LEVELs now, a knob's 0 .. 127 in 1/256 of a step (0 .. KICK_MOD_TOP), after their LFOs; taken once a
 * call, and the engine glides inside so that nothing clicks. tempo: BPM, 10 .. 300. hit_at: the frame of this call (0 .. frames - 1)
 * where a new hit starts, or KICK_NO_HIT (any negative; a frame past the call is its last). With every MOD LEVEL at 0 the kick is
 * silent; with no hit since kick_rest it is silent. */
static void kick_render(kick_t *kick, const int32_t mod_q8[KICK_PARTS], uint32_t tempo, int32_t hit_at, int32_t *out, uint32_t frames)
{
    uint32_t n;
    if (!frames) return;
    if (hit_at >= (int32_t)frames) hit_at = (int32_t)frames - 1;
    kick_take(kick, mod_q8, tempo, frames);
    for (n = 0u; n < frames; n++) {
        int32_t b = 0, c = 0, grain = 0, sum, sample;
        if ((int32_t)n == hit_at) kick_hit(kick);
        if (kick->voice[1].on) {      /* the voice before, the 2 ms after a hit */
            kick_voice_t *v = &kick->voice[1];
            kick_voice_frame(kick, v, &b, &c, &grain);
            v->fade -= KICK_FADE_STEP;
            if (v->fade <= 0) {
                v->on = 0u;
                b = c = grain = 0;
            } else {
                b = (b * (v->fade >> 8)) >> 15;
                c = (c * (v->fade >> 8)) >> 15;
                grain = (grain * (v->fade >> 8)) >> 15;
            }
        }
        if (kick->voice[0].on) {
            int32_t vb, vc, vg;
            kick_voice_t *v = &kick->voice[0];
            kick_voice_frame(kick, v, &vb, &vc, &vg);
            b += vb;
            c += vc;
            grain += vg;
            if (v->n > kick->life + v->hold) v->on = 0u;
        }
        b = kick_cut3(kick->cut_y, kick->cut_x, b * 512);
        c = kick_cut3(kick->cut_y + 3, kick->cut_x + 1, c * 512);
        kick->texture_sum += b;
        kick->grain_sum += grain;
        kick->rumble_sum += b + c;
        kick->tick++;
        if ((kick->tick & (KICK_TEXTURE_EVERY - 1u)) == 0u) kick_texture_step(kick);
        if ((kick->tick & (KICK_RUMBLE_EVERY - 1u)) == 0u) kick_rumble_step(kick);
        kick->texture_out += kick->texture_move;
        kick->rumble_out += kick->rumble_move;
        sum = kick_mul(b, kick_now(&kick->body_level)) + c + kick->texture_out;      /* the body's LEVEL is after what it feeds */
        sample = kick_soft_of(sum) + kick_down(kick->rumble_out, 9u);      /* the rumble after the soft top, as the page */
        out[n] = sample > 32767 ? 32767 : sample < -32767 ? -32767 : sample;
        kick->body_level.now += kick->body_level.move;
        kick->click_level.now += kick->click_level.move;
        kick->g1.now += kick->g1.move;
        kick->g2.now += kick->g2.move;
    }
    kick_glides_end(kick);
}

/* a hit still moves: a voice runs (its output can be 0, a MOD LEVEL at 0, and come back with the MOD LEVEL up), or a low cut still falls.
 * A low cut under 512 with nothing in (what came in last is 0: kick_cut3 keeps only that) stays where it is (kick_small takes nothing
 * of it): kick_idle can hold it */
static uint32_t kick_playing(const kick_t *kick)
{
    uint32_t j, falls = kick->cut_x[0] || kick->cut_x[1];
    for (j = 0u; j < 6u; j++) falls |= kick->cut_y[j] >= 512 || kick->cut_y[j] <= -512;
    return kick->voice[0].on | kick->voice[1].on | falls;
}

/* the kick at rest (drone.h). From a silence (no voice, its output at 0 for KICK_QUIET_FRAMES): the voices and the texture, which the
 * output shows, are set to 0 at once. The rumble is not: its gate can hide what its lines still hold, and the next hit opens the gate on
 * it; kick_idle runs it on. Nor are the low cuts: a silence leaves them stuck a little off 0 (kick_small takes nothing of under 512),
 * and that goes on into the rumble. What the texture keeps after a silence (kick_mul's low bits) is under 2 of the output's steps after
 * a hit (tests/kick_test.c). Muted (`all`), a hit may still sound: nothing of it is kept, the low cuts and the rumble's lines too; the
 * rumble's gate, its LFO and the values go on */
static void kick_hush(kick_t *kick, uint32_t all)
{
    kick_zero(kick->voice, sizeof kick->voice);
    kick->texture_sum = kick->grain_sum = kick->texture_out = kick->texture_move = 0;
    kick_texture_clear(kick);
    if (all) {
        kick_zero_words(kick->cut_y, 6u);
        kick_zero_words(kick->cut_x, 2u);
        kick->rumble_sum = kick->rumble_out = kick->rumble_move = 0;
        kick_rumble_clear(kick);
    }
}

/* a call of a hushed kick with no hit, WRITTEN to out as kick_render: its values and glides, the grid of the sub-rates, and the rumble,
 * which goes on with what the low cuts give with nothing in (each its own stuck value). The rest stays at 0 with nothing in, so it is
 * not run: a call costs the rumble's steps (one frame in KICK_RUMBLE_EVERY) and a frame loop of two adds */
static void kick_idle(kick_t *kick, const int32_t mod_q8[KICK_PARTS], uint32_t tempo, int32_t *out, uint32_t frames)
{
    int32_t stuck = kick->cut_y[2] + kick->cut_y[5];      /* kick_cut3's body and click, with 0 in */
    uint32_t n;
    if (!frames) return;
    kick_take(kick, mod_q8, tempo, frames);
    for (n = 0u; n < frames; n++) {
        kick->rumble_sum += stuck;
        if ((++kick->tick & (KICK_RUMBLE_EVERY - 1u)) == 0u) kick_rumble_step(kick);
        kick->rumble_out += kick->rumble_move;
        out[n] = kick_down(kick->rumble_out, 9u);      /* kick_render's, with the rest at 0 */
    }
    kick_glides_end(kick);
}

/* the body's phase step now (2^32 a cycle a frame), 0 when no hit sounds: for the tests and a picture */
static uint32_t kick_body_step(const kick_t *kick)
{
    return kick->voice[0].on ? kick->voice[0].step : 0u;
}

/* a MOD LEVEL's knob 0 .. 127 as 0 .. 100 for the screen */
static uint32_t kick_mod_percent(uint32_t knob)
{
    return ((knob > 127u ? 127u : knob) * 100u + 63u) / 127u;
}

#endif

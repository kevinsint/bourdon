/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The FORMULA voice's engine: one formula of a counter t makes all the sound. t steps up at the voice's clock (a phase
 * accumulator, 2^32 a step of t each frame), the low 8 bits of the formula of t, A and B are the sample, and it holds
 * between two steps. No oscillator, no filter, only a DC blocker and the output range. It gives the samples of the
 * Voice Lab page (voices/formula/engine.js) bit for bit: tests/formula_test.c checks that against tests/formula_golden.h.
 * All the formula math is uint32 and wraps: here the wrap is the sound. No 64-bit multiply or divide in a frame. */
#ifndef FORMULA_H
#define FORMULA_H

#include <stdint.h>

enum { FORMULA_WHICH, FORMULA_A, FORMULA_B, FORMULA_LOOP, FORMULA_NVALUE };
#define FORMULA_COUNT 16u
#define FORMULA_ZONES 16u           /* each knob has 16 zones: the formula, A, B and LOOP */
#define FORMULA_DC_SHIFT 10         /* the DC blocker's pole: the mean follows at 1 / 2^10 of the gap each frame (about 7 Hz) */
#define FORMULA_SCALE 180           /* (value - 128) * 180: +-23040, about 0.7 of a full sample */

typedef struct {
    uint32_t acc;                   /* the phase accumulator */
    uint32_t t;                     /* the counter */
    uint32_t step;                  /* the clock's step now, gliding over a call to the one asked */
    int32_t dcq;                    /* the DC blocker's mean, in 1/2^FORMULA_DC_SHIFT */
    uint32_t last;                  /* the last 8-bit value, for a picture */
    uint32_t fresh;                 /* 1 from rest: the first call takes the clock's step with no glide */
} formula_t;

/* The 16 formulas, once: the text for the screen and the code are in one line, so they cannot drift apart. The order is the page's.
 * A and B are 0 .. 15 and t is a uint32, so every shift is under 32 and every product wraps in 32 bits. */
#define FORMULA_LIST(X) \
    X(0, "t*(A+1)", t * (a + 1u)) \
    X(1, "t*(A+1)^t>>(B+1)", (t * (a + 1u)) ^ (t >> (b + 1u))) \
    X(2, "t*(1+(t>>A&B))", t * (1u + ((t >> a) & b))) \
    X(3, "t*(t>>A|t>>B)", t * ((t >> a) | (t >> b))) \
    X(4, "(t*5&t>>A)|(t*3&t>>B)", ((t * 5u) & (t >> a)) | ((t * 3u) & (t >> b))) \
    X(5, "(t&t>>A)*(B+1)", (t & (t >> a)) * (b + 1u)) \
    X(6, "t*(3+(t>>A&3))^t>>B", (t * (3u + ((t >> a) & 3u))) ^ (t >> b)) \
    X(7, "t*(t>>A&t>>B&15)", t * ((t >> a) & (t >> b) & 15u)) \
    X(8, "t*(t>>A)&t*(t>>B)", (t * (t >> a)) & (t * (t >> b))) \
    X(9, "(t*(t>>A)|t>>B)^t>>7", ((t * (t >> a)) | (t >> b)) ^ (t >> 7)) \
    X(10, "(t*t>>A)&(t>>B|t)", ((t * t) >> a) & ((t >> b) | t)) \
    X(11, "(t*t>>A)^t*(B+1)", ((t * t) >> a) ^ (t * (b + 1u))) \
    X(12, "(t*(t>>A)^t*(t>>B))+t", ((t * (t >> a)) ^ (t * (t >> b))) + t) \
    X(13, "(t*t*t>>A)^t>>B", ((t * t * t) >> a) ^ (t >> b)) \
    X(14, "(t^t>>(A+1))*(t>>B|1)", (t ^ (t >> (a + 1u))) * ((t >> b) | 1u)) \
    X(15, "t*(t^t>>(A+1))>>B", (t * (t ^ (t >> (a + 1u)))) >> b)

#define FORMULA_CODE(n, text, expr) \
    static uint32_t formula_at_##n(uint32_t t, uint32_t a, uint32_t b) { (void)a; (void)b; return (expr) & 255u; }
FORMULA_LIST(FORMULA_CODE)
#undef FORMULA_CODE

#define FORMULA_FUNCTION(n, text, expr) formula_at_##n,
static uint32_t (*const formula_functions[FORMULA_COUNT])(uint32_t, uint32_t, uint32_t) = { FORMULA_LIST(FORMULA_FUNCTION) };
#undef FORMULA_FUNCTION

#define FORMULA_TEXT(n, text, expr) text,
static const char *const formula_texts[FORMULA_COUNT] = { FORMULA_LIST(FORMULA_TEXT) };
#undef FORMULA_TEXT

/* LOOP's 16 zones: 256 steps .. 2^22 steps in powers of two, then 0 = endless */
static const uint32_t formula_loops[FORMULA_ZONES] = {
    256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u, 32768u, 65536u, 131072u, 262144u, 524288u, 1048576u, 2097152u, 4194304u, 0u
};

static uint32_t formula_zone(uint32_t value)    /* the zone of a knob 0 .. 127 */
{
    return ((value > 127u ? 127u : value) * FORMULA_ZONES) >> 7;
}

/* t at 0 and silent, as the page's rest() */
static void formula_rest(formula_t *voice)
{
    voice->acc = 0u;
    voice->t = 0u;
    voice->step = 0u;
    voice->dcq = 0;
    voice->last = 0u;
    voice->fresh = 1u;
}

/* clock_step: the counter's phase step (2^32 a step of t each frame; a uint32, so at most one step a frame, and the accumulator wraps once at most).
 * value: the FORMULA_NVALUE knobs, 0 .. 127. out: `frames` samples (at most 256), each within +-32767.
 * The clock glides over the call, in whole numbers: the gap to the new step is shared in `frames` parts of `quot` and the `rem` left over
 * (under `frames`) are added one by one, so the last frame is at clock_step exactly. The formula, A, B and LOOP change at once. */
static void formula_render(formula_t *voice, uint32_t clock_step, const uint8_t *value, int32_t *out, uint32_t frames)
{
    uint32_t (*const at)(uint32_t, uint32_t, uint32_t) = formula_functions[formula_zone(value[FORMULA_WHICH])];
    const uint32_t a = formula_zone(value[FORMULA_A]), b = formula_zone(value[FORMULA_B]), count = formula_loops[formula_zone(value[FORMULA_LOOP])];
    uint32_t down, gap, quot, rem, err = 0u, sum, n, held;
    if (voice->fresh) {
        voice->step = clock_step;
        voice->fresh = 0u;
    }
    down = clock_step < voice->step;
    gap = down ? voice->step - clock_step : clock_step - voice->step;
    quot = gap / frames;
    rem = gap - quot * frames;
    if (count != 0u && voice->t >= count) voice->t = 0u;        /* LOOP made shorter than t */
    held = at(voice->t, a, b);          /* a new FORMULA, A or B is heard at once; then the formula only where t steps: it holds between */
    for (n = 0u; n < frames; n++) {
        int32_t x, mean;
        voice->step = down ? voice->step - quot : voice->step + quot;
        err += rem;
        if (err >= frames) {
            err -= frames;
            voice->step = down ? voice->step - 1u : voice->step + 1u;
        }
        sum = voice->acc + voice->step;
        if (sum < voice->acc) {         /* the accumulator wrapped: t takes one step */
            voice->t++;
            if (count != 0u && voice->t >= count) voice->t = 0u;
            held = at(voice->t, a, b);
        }
        voice->acc = sum;
        voice->last = held;             /* the sample holds between steps */
        x = ((int32_t)held - 128) * FORMULA_SCALE;
        mean = voice->dcq >> FORMULA_DC_SHIFT;
        voice->dcq += x - mean;
        x -= mean;
        out[n] = x > 32767 ? 32767 : x < -32767 ? -32767 : x;
    }
}

/* the formula's own text as the page shows it, for the screen */
static const char *formula_text(uint32_t which)
{
    return formula_texts[which < FORMULA_COUNT ? which : FORMULA_COUNT - 1u];
}

/* what the screen shows: the formula's number, A and B (0 .. 15), and LOOP's count of steps (0 = endless) */
static int32_t formula_shown(uint32_t which_value, uint32_t value)
{
    const uint32_t zone = formula_zone(value);
    return (int32_t)(which_value == FORMULA_LOOP ? formula_loops[zone] : zone);
}

/* for a picture: the last 8-bit value, 0 .. 255 */
static uint32_t formula_last(const formula_t *voice)
{
    return voice->last;
}

#endif
